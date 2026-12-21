#include "RichTextInternal.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace Rich {

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) ++a;
    while (b > a && isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

std::vector<std::string> splitSpaces(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    int paren = 0;
    for (char c : s) {
        if (c == '(') paren++;
        if (c == ')') paren--;
        if (isspace((unsigned char)c) && paren <= 0) {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

bool parseLength(const std::string& token, Length& out) {
    if (token == "auto") {
        out.value = 0;
        out.unit = Unit::AUTO;
        return true;
    }
    const char* s = token.c_str();
    char* end = nullptr;
    const float v = strtof(s, &end);
    if (end == s) return false;
    const std::string unit = end;
    out.value = v;
    if (unit.empty()) out.unit = v == 0.0f ? Unit::PX : Unit::NONE;
    else if (unit == "em") out.unit = Unit::EM;
    else if (unit == "rem") out.unit = Unit::REM;
    else if (unit == "px") out.unit = Unit::PX;
    else if (unit == "pt") out.unit = Unit::PT;
    else if (unit == "%") out.unit = Unit::PERCENT;
    else if (unit == "ex" || unit == "ch") out.unit = Unit::EX;
    else if (unit == "pc") { out.unit = Unit::PT; out.value = v * 12.0f; }
    else if (unit == "in") { out.unit = Unit::PT; out.value = v * 72.0f; }
    else if (unit == "cm") { out.unit = Unit::PT; out.value = v * 28.35f; }
    else if (unit == "mm") { out.unit = Unit::PT; out.value = v * 2.835f; }
    else if (unit == "vw" || unit == "vh") { out.unit = Unit::PERCENT; }
    else return false;
    return true;
}

// font-size keywords as a factor of the normal size (unit NONE).
bool parseFontSize(const std::string& v, Declarations& d) {
    static const struct { const char* name; float factor; } kKeywords[] = {
        {"xx-small", 0.6f}, {"x-small", 0.75f}, {"small", 0.89f}, {"medium", 1.0f},
        {"large", 1.2f},    {"x-large", 1.5f},  {"xx-large", 2.0f}, {"xxx-large", 2.5f},
    };
    for (const auto& k : kKeywords) {
        if (v == k.name) {
            d.fontSize.value = k.factor;
            d.fontSize.unit = Unit::NONE;
            d.fontSizeRelativeKeyword = false;
            d.set |= Declarations::P_FONT_SIZE;
            return true;
        }
    }
    if (v == "smaller" || v == "larger") {
        d.fontSize.value = v == "smaller" ? 0.83f : 1.2f;
        d.fontSize.unit = Unit::NONE;
        d.fontSizeRelativeKeyword = true;
        d.set |= Declarations::P_FONT_SIZE;
        return true;
    }
    Length l;
    if (parseLength(v, l) && l.unit != Unit::AUTO && l.unit != Unit::NONE) {
        d.fontSize = l;
        d.fontSizeRelativeKeyword = false;
        d.set |= Declarations::P_FONT_SIZE;
        return true;
    }
    return false;
}

bool parseWeight(const std::string& v, bool& bold) {
    if (v == "bold" || v == "bolder") { bold = true; return true; }
    if (v == "normal" || v == "lighter") { bold = false; return true; }
    if (!v.empty() && isdigit((unsigned char)v[0])) {
        bold = atoi(v.c_str()) >= 600;
        return true;
    }
    return false;
}

void setBoxSides(const std::vector<std::string>& values, Length* top, Length* right, Length* bottom,
                 Length* left, Declarations& d, uint32_t pt, uint32_t pr, uint32_t pb, uint32_t pl) {
    Length l[4];
    const size_t n = std::min<size_t>(values.size(), 4);
    for (size_t i = 0; i < n; ++i) {
        if (!parseLength(values[i], l[i])) return;
    }
    if (n == 0) return;
    if (n == 1) l[1] = l[2] = l[3] = l[0];
    else if (n == 2) { l[2] = l[0]; l[3] = l[1]; }
    else if (n == 3) l[3] = l[1];
    *top = l[0];
    *right = l[1];
    *bottom = l[2];
    *left = l[3];
    d.set |= pt | pr | pb | pl;
}

bool parseListStyle(const std::string& v, ListStyle& out) {
    if (v == "none") out = ListStyle::NONE;
    else if (v == "disc") out = ListStyle::DISC;
    else if (v == "circle") out = ListStyle::CIRCLE;
    else if (v == "square") out = ListStyle::SQUARE;
    else if (v == "decimal" || v == "decimal-leading-zero") out = ListStyle::DECIMAL;
    else if (v == "lower-alpha" || v == "lower-latin") out = ListStyle::LOWER_ALPHA;
    else if (v == "upper-alpha" || v == "upper-latin") out = ListStyle::UPPER_ALPHA;
    else if (v == "lower-roman") out = ListStyle::LOWER_ROMAN;
    else if (v == "upper-roman") out = ListStyle::UPPER_ROMAN;
    else return false;
    return true;
}

void applyProperty(const std::string& name, const std::string& rawValue, Declarations& d) {
    std::string value = lower(trim(rawValue));
    const size_t important = value.find("!important");
    if (important != std::string::npos) value = trim(value.substr(0, important));
    if (value.empty() || value == "inherit" || value == "initial" || value == "unset") return;
    typedef Declarations D;

    if (name == "font-style") {
        d.italic = value == "italic" || value == "oblique" || value.compare(0, 7, "oblique") == 0;
        d.set |= D::P_ITALIC;
    } else if (name == "font-weight") {
        if (parseWeight(value, d.bold)) d.set |= D::P_BOLD;
    } else if (name == "font") {
        for (const std::string& t : splitSpaces(value)) {
            if (t == "italic" || t == "oblique") { d.italic = true; d.set |= D::P_ITALIC; }
            else if (t == "small-caps") { d.smallCaps = true; d.set |= D::P_SMALL_CAPS; }
            else if (parseWeight(t, d.bold) && t != "normal") d.set |= D::P_BOLD;
            else {
                const std::string size = t.substr(0, t.find('/'));
                if (!size.empty() && (isdigit((unsigned char)size[0]) || size[0] == '.' ||
                                      size.find("small") != std::string::npos ||
                                      size.find("large") != std::string::npos || size == "medium")) {
                    parseFontSize(size, d);
                }
            }
        }
    } else if (name == "font-size") {
        parseFontSize(value, d);
    } else if (name == "font-variant" || name == "font-variant-caps") {
        d.smallCaps = value.find("small-caps") != std::string::npos;
        d.set |= D::P_SMALL_CAPS;
    } else if (name == "text-align") {
        if (value == "center" || value == "-webkit-center") d.align = Align::CENTER;
        else if (value == "right" || value == "end") d.align = Align::RIGHT;
        else if (value == "justify") d.align = Align::JUSTIFY;
        else d.align = Align::LEFT;
        d.set |= D::P_ALIGN;
    } else if (name == "text-indent") {
        if (parseLength(value, d.indent)) d.set |= D::P_INDENT;
    } else if (name == "margin") {
        setBoxSides(splitSpaces(value), &d.marginTop, &d.marginRight, &d.marginBottom, &d.marginLeft, d,
                    D::P_MARGIN_TOP, D::P_MARGIN_RIGHT, D::P_MARGIN_BOTTOM, D::P_MARGIN_LEFT);
    } else if (name == "padding") {
        setBoxSides(splitSpaces(value), &d.paddingTop, &d.paddingRight, &d.paddingBottom, &d.paddingLeft, d,
                    D::P_PADDING_TOP, D::P_PADDING_RIGHT, D::P_PADDING_BOTTOM, D::P_PADDING_LEFT);
    } else if (name == "margin-left" || name == "margin-inline-start") {
        if (parseLength(value, d.marginLeft)) d.set |= D::P_MARGIN_LEFT;
    } else if (name == "margin-right" || name == "margin-inline-end") {
        if (parseLength(value, d.marginRight)) d.set |= D::P_MARGIN_RIGHT;
    } else if (name == "margin-top" || name == "margin-block-start") {
        if (parseLength(value, d.marginTop)) d.set |= D::P_MARGIN_TOP;
    } else if (name == "margin-bottom" || name == "margin-block-end") {
        if (parseLength(value, d.marginBottom)) d.set |= D::P_MARGIN_BOTTOM;
    } else if (name == "padding-left" || name == "padding-inline-start") {
        if (parseLength(value, d.paddingLeft)) d.set |= D::P_PADDING_LEFT;
    } else if (name == "padding-right" || name == "padding-inline-end") {
        if (parseLength(value, d.paddingRight)) d.set |= D::P_PADDING_RIGHT;
    } else if (name == "padding-top") {
        if (parseLength(value, d.paddingTop)) d.set |= D::P_PADDING_TOP;
    } else if (name == "padding-bottom") {
        if (parseLength(value, d.paddingBottom)) d.set |= D::P_PADDING_BOTTOM;
    } else if (name == "display") {
        if (value == "none") d.display = Display::NONE;
        else if (value == "inline" || value == "inline-block" || value == "inline-flex" ||
                 value == "inline-table" || value == "contents") d.display = Display::INLINE;
        else if (value == "list-item") d.display = Display::LIST_ITEM;
        else if (value == "table-row") d.display = Display::TABLE_ROW;
        else if (value == "table-cell") d.display = Display::TABLE_CELL;
        else d.display = Display::BLOCK;
        d.set |= D::P_DISPLAY;
    } else if (name == "page-break-before" || name == "break-before") {
        d.breakBefore = value == "always" || value == "page" || value == "left" || value == "right" ||
                        value == "recto" || value == "verso";
        d.set |= D::P_BREAK_BEFORE;
    } else if (name == "page-break-after" || name == "break-after") {
        d.breakAfter = value == "always" || value == "page" || value == "left" || value == "right" ||
                       value == "recto" || value == "verso";
        d.set |= D::P_BREAK_AFTER;
    } else if (name == "vertical-align") {
        d.valign = value == "super" ? VAlign::SUPER : (value == "sub" ? VAlign::SUB : VAlign::BASELINE);
        d.set |= D::P_VALIGN;
    } else if (name == "text-decoration" || name == "text-decoration-line") {
        d.decoration = 0;
        if (value.find("underline") != std::string::npos) d.decoration |= STYLE_UNDERLINE;
        if (value.find("line-through") != std::string::npos) d.decoration |= STYLE_STRIKE;
        d.set |= D::P_DECORATION;
    } else if (name == "text-transform") {
        d.transform = value == "uppercase" ? Transform::UPPER
                    : value == "lowercase" ? Transform::LOWER
                    : value == "capitalize" ? Transform::CAPITALIZE : Transform::NONE;
        d.set |= D::P_TRANSFORM;
    } else if (name == "white-space") {
        d.whiteSpace = (value == "pre" || value == "pre-wrap" || value == "break-spaces") ? WhiteSpace::PRE
                     : value == "pre-line" ? WhiteSpace::PRE_LINE : WhiteSpace::NORMAL;
        d.set |= D::P_WHITE_SPACE;
    } else if (name == "list-style-type") {
        if (parseListStyle(value, d.listStyle)) d.set |= D::P_LIST_STYLE;
    } else if (name == "list-style") {
        for (const std::string& t : splitSpaces(value)) {
            if (parseListStyle(t, d.listStyle)) d.set |= D::P_LIST_STYLE;
        }
    }
}

// --- Selectors ---------------------------------------------------------------

struct Compound {
    std::string tag; // "" = any
    std::string id;
    std::vector<std::string> classes;
};

struct Rule {
    std::vector<Compound> chain; // ancestors first, subject last
    uint32_t specificity = 0;
    uint32_t order = 0;
    Declarations decl;
};

bool parseCompound(const std::string& text, Compound& out) {
    size_t i = 0;
    auto readIdent = [&](std::string& into) {
        const size_t start = i;
        while (i < text.size() && (isalnum((unsigned char)text[i]) || text[i] == '-' || text[i] == '_' ||
                                   (unsigned char)text[i] >= 0x80 || text[i] == '\\')) {
            if (text[i] == '\\' && i + 1 < text.size()) ++i;
            ++i;
        }
        into = text.substr(start, i - start);
        into.erase(std::remove(into.begin(), into.end(), '\\'), into.end());
        return !into.empty();
    };
    if (i < text.size() && text[i] == '*') {
        ++i;
    } else if (i < text.size() && text[i] != '.' && text[i] != '#') {
        if (!readIdent(out.tag)) return false;
        out.tag = lower(out.tag);
        const size_t bar = out.tag.find('|');
        if (bar != std::string::npos) out.tag = out.tag.substr(bar + 1);
    }
    while (i < text.size()) {
        const char c = text[i++];
        std::string ident;
        if (c == '.') {
            if (!readIdent(ident)) return false;
            out.classes.push_back(ident);
        } else if (c == '#') {
            if (!readIdent(ident)) return false;
            out.id = ident;
        } else {
            return false; // pseudo-classes, attribute selectors: unsupported
        }
    }
    return true;
}

bool parseSelector(const std::string& selector, Rule& rule) {
    std::string text = selector;
    // Child combinators are matched like descendants.
    std::replace(text.begin(), text.end(), '>', ' ');
    if (text.find_first_of("+~[:") != std::string::npos) return false;
    const std::vector<std::string> parts = splitSpaces(text);
    if (parts.empty()) return false;
    uint32_t ids = 0, classes = 0, tags = 0;
    for (const std::string& part : parts) {
        Compound c;
        if (!parseCompound(part, c)) return false;
        ids += c.id.empty() ? 0 : 1;
        classes += (uint32_t)c.classes.size();
        tags += c.tag.empty() ? 0 : 1;
        rule.chain.push_back(c);
    }
    rule.specificity = (std::min<uint32_t>(ids, 255) << 16) | (std::min<uint32_t>(classes, 255) << 8) |
                       std::min<uint32_t>(tags, 255);
    return true;
}

bool compoundMatches(const Compound& c, const ElementInfo& e) {
    if (!c.tag.empty() && c.tag != e.tag) return false;
    if (!c.id.empty() && c.id != e.id) return false;
    for (const std::string& cls : c.classes) {
        if (std::find(e.classes.begin(), e.classes.end(), cls) == e.classes.end()) return false;
    }
    return true;
}

bool ruleMatches(const Rule& rule, const std::vector<const ElementInfo*>& stack) {
    if (stack.empty() || !compoundMatches(rule.chain.back(), *stack.back())) return false;
    int ancestor = (int)stack.size() - 2;
    for (int i = (int)rule.chain.size() - 2; i >= 0; --i) {
        while (ancestor >= 0 && !compoundMatches(rule.chain[i], *stack[ancestor])) --ancestor;
        if (ancestor < 0) return false;
        --ancestor;
    }
    return true;
}

} // namespace

void Declarations::merge(const Declarations& o) {
    typedef Declarations D;
    if (o.has(D::P_ITALIC)) italic = o.italic;
    if (o.has(D::P_BOLD)) bold = o.bold;
    if (o.has(D::P_ALIGN)) align = o.align;
    if (o.has(D::P_INDENT)) indent = o.indent;
    if (o.has(D::P_MARGIN_LEFT)) marginLeft = o.marginLeft;
    if (o.has(D::P_MARGIN_RIGHT)) marginRight = o.marginRight;
    if (o.has(D::P_MARGIN_TOP)) marginTop = o.marginTop;
    if (o.has(D::P_MARGIN_BOTTOM)) marginBottom = o.marginBottom;
    if (o.has(D::P_PADDING_LEFT)) paddingLeft = o.paddingLeft;
    if (o.has(D::P_PADDING_RIGHT)) paddingRight = o.paddingRight;
    if (o.has(D::P_PADDING_TOP)) paddingTop = o.paddingTop;
    if (o.has(D::P_PADDING_BOTTOM)) paddingBottom = o.paddingBottom;
    if (o.has(D::P_DISPLAY)) display = o.display;
    if (o.has(D::P_BREAK_BEFORE)) breakBefore = o.breakBefore;
    if (o.has(D::P_BREAK_AFTER)) breakAfter = o.breakAfter;
    if (o.has(D::P_SMALL_CAPS)) smallCaps = o.smallCaps;
    if (o.has(D::P_VALIGN)) valign = o.valign;
    if (o.has(D::P_DECORATION)) decoration = o.decoration;
    if (o.has(D::P_TRANSFORM)) transform = o.transform;
    if (o.has(D::P_FONT_SIZE)) {
        fontSize = o.fontSize;
        fontSizeRelativeKeyword = o.fontSizeRelativeKeyword;
    }
    if (o.has(D::P_WHITE_SPACE)) whiteSpace = o.whiteSpace;
    if (o.has(D::P_LIST_STYLE)) listStyle = o.listStyle;
    set |= o.set;
}

void parseDeclarations(const char* text, size_t len, Declarations& out) {
    size_t i = 0;
    while (i < len) {
        // Property name up to ':'; value up to ';' outside quotes/parens.
        const size_t nameStart = i;
        while (i < len && text[i] != ':' && text[i] != ';') ++i;
        if (i >= len || text[i] == ';') {
            ++i;
            continue;
        }
        const std::string name = lower(trim(std::string(text + nameStart, i - nameStart)));
        ++i;
        const size_t valueStart = i;
        char quote = 0;
        int paren = 0;
        while (i < len) {
            const char c = text[i];
            if (quote) {
                if (c == quote) quote = 0;
            } else if (c == '"' || c == '\'') {
                quote = c;
            } else if (c == '(') {
                ++paren;
            } else if (c == ')') {
                --paren;
            } else if (c == ';' && paren <= 0) {
                break;
            }
            ++i;
        }
        applyProperty(name, std::string(text + valueStart, i - valueStart), out);
        ++i;
    }
}

// --- StyleSheet --------------------------------------------------------------

struct StyleSheet::Impl {
    std::vector<Rule> rules;
    std::map<std::string, std::vector<int>> byClass, byId, byTag;
    std::vector<int> universal;
    uint32_t nextOrder = 0;

    void add(Rule&& rule) {
        const int index = (int)rules.size();
        const Compound& subject = rule.chain.back();
        if (!subject.id.empty()) byId[subject.id].push_back(index);
        else if (!subject.classes.empty()) byClass[subject.classes.front()].push_back(index);
        else if (!subject.tag.empty()) byTag[subject.tag].push_back(index);
        else universal.push_back(index);
        rules.push_back(std::move(rule));
    }

    void parseBlock(const std::string& css, size_t& i, int depth);
};

namespace {

// Skips a {...} block starting at css[i] == '{' (nested braces included).
void skipBraces(const std::string& css, size_t& i) {
    int level = 0;
    while (i < css.size()) {
        if (css[i] == '{') ++level;
        else if (css[i] == '}' && --level <= 0) {
            ++i;
            return;
        }
        ++i;
    }
}

} // namespace

void StyleSheet::Impl::parseBlock(const std::string& css, size_t& i, int depth) {
    while (i < css.size()) {
        while (i < css.size() && (isspace((unsigned char)css[i]) || css[i] == ';')) ++i;
        if (i >= css.size()) return;
        if (css[i] == '}') {
            ++i;
            return;
        }
        if (css[i] == '@') {
            const size_t start = i;
            while (i < css.size() && css[i] != '{' && css[i] != ';') ++i;
            const std::string prelude = lower(css.substr(start, i - start));
            if (i >= css.size() || css[i] == ';') {
                ++i; // @import, @charset, @namespace: handled elsewhere / ignored
                continue;
            }
            const bool media = prelude.compare(0, 6, "@media") == 0 || prelude.compare(0, 9, "@supports") == 0;
            const bool skip = !media || depth > 2 || prelude.find("amzn") != std::string::npos ||
                              prelude.find("kf8") != std::string::npos || prelude.find("mobi") != std::string::npos ||
                              prelude.find("print") != std::string::npos;
            if (skip) {
                skipBraces(css, i);
            } else {
                ++i;
                parseBlock(css, i, depth + 1);
            }
            continue;
        }
        const size_t selectorStart = i;
        while (i < css.size() && css[i] != '{' && css[i] != '}') ++i;
        if (i >= css.size() || css[i] == '}') continue;
        const std::string selectors = css.substr(selectorStart, i - selectorStart);
        ++i;
        const size_t bodyStart = i;
        while (i < css.size() && css[i] != '}') ++i;
        Declarations decl;
        parseDeclarations(css.data() + bodyStart, i - bodyStart, decl);
        if (i < css.size()) ++i;
        if (!decl.set) continue;
        const uint32_t order = nextOrder++;
        size_t from = 0;
        while (from <= selectors.size()) {
            size_t comma = selectors.find(',', from);
            if (comma == std::string::npos) comma = selectors.size();
            Rule rule;
            if (parseSelector(trim(selectors.substr(from, comma - from)), rule)) {
                rule.order = order;
                rule.decl = decl;
                add(std::move(rule));
            }
            from = comma + 1;
        }
    }
}

StyleSheet::StyleSheet() : m_impl(new Impl) {}
StyleSheet::~StyleSheet() { delete m_impl; }

size_t StyleSheet::ruleCount() const { return m_impl->rules.size(); }

void StyleSheet::parse(const char* css, size_t len) {
    // Comments out first; everything else is parsed from the clean copy.
    std::string clean;
    clean.reserve(len);
    for (size_t i = 0; i < len; ++i) {
        if (css[i] == '/' && i + 1 < len && css[i + 1] == '*') {
            static const char kClose[] = "*/";
            const char* end = std::search(css + i + 2, css + len, kClose, kClose + 2);
            if (end == css + len) break;
            i = (size_t)(end - css) + 1;
            clean.push_back(' ');
            continue;
        }
        clean.push_back(css[i]);
    }
    size_t i = 0;
    while (i < clean.size()) {
        m_impl->parseBlock(clean, i, 0);
    }
}

void matchRules(const StyleSheet& sheet, const std::vector<const ElementInfo*>& stack, Declarations& out) {
    if (stack.empty()) return;
    const StyleSheet::Impl& impl = *sheet.impl();
    const ElementInfo& e = *stack.back();
    std::vector<int> candidates(impl.universal);
    auto addList = [&](const std::map<std::string, std::vector<int>>& index, const std::string& key) {
        const auto it = index.find(key);
        if (it != index.end()) candidates.insert(candidates.end(), it->second.begin(), it->second.end());
    };
    addList(impl.byTag, e.tag);
    if (!e.id.empty()) addList(impl.byId, e.id);
    for (const std::string& cls : e.classes) addList(impl.byClass, cls);
    if (candidates.empty()) return;
    std::sort(candidates.begin(), candidates.end());
    candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());

    std::vector<const Rule*> matched;
    for (int index : candidates) {
        const Rule& rule = impl.rules[index];
        if (ruleMatches(rule, stack)) matched.push_back(&rule);
    }
    std::stable_sort(matched.begin(), matched.end(), [](const Rule* a, const Rule* b) {
        return a->specificity != b->specificity ? a->specificity < b->specificity : a->order < b->order;
    });
    for (const Rule* rule : matched) out.merge(rule->decl);
}

} // namespace Rich
