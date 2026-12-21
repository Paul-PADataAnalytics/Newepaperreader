// XHTML chapter -> Rich::Document (see include/reader/RichText.h).
//
// A single forward pass over the markup with a tolerant tokenizer: books
// are supposed to be well-formed XHTML, but many are not quite, and a
// chapter must never fail to show because of a stray '<' or an unclosed
// tag. Styles come from a built-in sheet of HTML defaults followed by the
// book's own stylesheets (the supported subset is listed in RichStyle.cpp).

#include "RichTextInternal.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <set>

namespace Rich {

namespace {

struct EntityEntry {
    const char* name;
    uint32_t cp;
};

// HTML 4 named entities (plus &apos;), sorted for binary search.
const EntityEntry kEntities[] = {
    {"AElig", 0xC6}, {"Aacute", 0xC1}, {"Acirc", 0xC2}, {"Agrave", 0xC0}, {"Alpha", 0x391},
    {"Aring", 0xC5}, {"Atilde", 0xC3}, {"Auml", 0xC4}, {"Beta", 0x392}, {"Ccedil", 0xC7},
    {"Chi", 0x3A7}, {"Dagger", 0x2021}, {"Delta", 0x394}, {"ETH", 0xD0}, {"Eacute", 0xC9},
    {"Ecirc", 0xCA}, {"Egrave", 0xC8}, {"Epsilon", 0x395}, {"Eta", 0x397}, {"Euml", 0xCB},
    {"Gamma", 0x393}, {"Iacute", 0xCD}, {"Icirc", 0xCE}, {"Igrave", 0xCC}, {"Iota", 0x399},
    {"Iuml", 0xCF}, {"Kappa", 0x39A}, {"Lambda", 0x39B}, {"Mu", 0x39C}, {"Ntilde", 0xD1},
    {"Nu", 0x39D}, {"OElig", 0x152}, {"Oacute", 0xD3}, {"Ocirc", 0xD4}, {"Ograve", 0xD2},
    {"Omega", 0x3A9}, {"Omicron", 0x39F}, {"Oslash", 0xD8}, {"Otilde", 0xD5}, {"Ouml", 0xD6},
    {"Phi", 0x3A6}, {"Pi", 0x3A0}, {"Prime", 0x2033}, {"Psi", 0x3A8}, {"Rho", 0x3A1},
    {"Scaron", 0x160}, {"Sigma", 0x3A3}, {"THORN", 0xDE}, {"Tau", 0x3A4}, {"Theta", 0x398},
    {"Uacute", 0xDA}, {"Ucirc", 0xDB}, {"Ugrave", 0xD9}, {"Upsilon", 0x3A5}, {"Uuml", 0xDC},
    {"Xi", 0x39E}, {"Yacute", 0xDD}, {"Yuml", 0x178}, {"Zeta", 0x396}, {"aacute", 0xE1},
    {"acirc", 0xE2}, {"acute", 0xB4}, {"aelig", 0xE6}, {"agrave", 0xE0}, {"alefsym", 0x2135},
    {"alpha", 0x3B1}, {"amp", 0x26}, {"and", 0x2227}, {"ang", 0x2220}, {"apos", 0x27},
    {"aring", 0xE5}, {"asymp", 0x2248}, {"atilde", 0xE3}, {"auml", 0xE4}, {"bdquo", 0x201E},
    {"beta", 0x3B2}, {"brvbar", 0xA6}, {"bull", 0x2022}, {"cap", 0x2229}, {"ccedil", 0xE7},
    {"cedil", 0xB8}, {"cent", 0xA2}, {"chi", 0x3C7}, {"circ", 0x2C6}, {"clubs", 0x2663},
    {"cong", 0x2245}, {"copy", 0xA9}, {"crarr", 0x21B5}, {"cup", 0x222A}, {"curren", 0xA4},
    {"dArr", 0x21D3}, {"dagger", 0x2020}, {"darr", 0x2193}, {"deg", 0xB0}, {"delta", 0x3B4},
    {"diams", 0x2666}, {"divide", 0xF7}, {"eacute", 0xE9}, {"ecirc", 0xEA}, {"egrave", 0xE8},
    {"empty", 0x2205}, {"emsp", 0x2003}, {"ensp", 0x2002}, {"epsilon", 0x3B5}, {"equiv", 0x2261},
    {"eta", 0x3B7}, {"eth", 0xF0}, {"euml", 0xEB}, {"euro", 0x20AC}, {"exist", 0x2203},
    {"fnof", 0x192}, {"forall", 0x2200}, {"frac12", 0xBD}, {"frac14", 0xBC}, {"frac34", 0xBE},
    {"frasl", 0x2044}, {"gamma", 0x3B3}, {"ge", 0x2265}, {"gt", 0x3E}, {"hArr", 0x21D4},
    {"harr", 0x2194}, {"hearts", 0x2665}, {"hellip", 0x2026}, {"iacute", 0xED}, {"icirc", 0xEE},
    {"iexcl", 0xA1}, {"igrave", 0xEC}, {"image", 0x2111}, {"infin", 0x221E}, {"int", 0x222B},
    {"iota", 0x3B9}, {"iquest", 0xBF}, {"isin", 0x2208}, {"iuml", 0xEF}, {"kappa", 0x3BA},
    {"lArr", 0x21D0}, {"lambda", 0x3BB}, {"lang", 0x2329}, {"laquo", 0xAB}, {"larr", 0x2190},
    {"lceil", 0x2308}, {"ldquo", 0x201C}, {"le", 0x2264}, {"lfloor", 0x230A}, {"lowast", 0x2217},
    {"loz", 0x25CA}, {"lrm", 0x200E}, {"lsaquo", 0x2039}, {"lsquo", 0x2018}, {"lt", 0x3C},
    {"macr", 0xAF}, {"mdash", 0x2014}, {"micro", 0xB5}, {"middot", 0xB7}, {"minus", 0x2212},
    {"mu", 0x3BC}, {"nabla", 0x2207}, {"nbsp", 0xA0}, {"ndash", 0x2013}, {"ne", 0x2260},
    {"ni", 0x220B}, {"not", 0xAC}, {"notin", 0x2209}, {"nsub", 0x2284}, {"ntilde", 0xF1},
    {"nu", 0x3BD}, {"oacute", 0xF3}, {"ocirc", 0xF4}, {"oelig", 0x153}, {"ograve", 0xF2},
    {"oline", 0x203E}, {"omega", 0x3C9}, {"omicron", 0x3BF}, {"oplus", 0x2295}, {"or", 0x2228},
    {"ordf", 0xAA}, {"ordm", 0xBA}, {"oslash", 0xF8}, {"otilde", 0xF5}, {"otimes", 0x2297},
    {"ouml", 0xF6}, {"para", 0xB6}, {"part", 0x2202}, {"permil", 0x2030}, {"perp", 0x22A5},
    {"phi", 0x3C6}, {"pi", 0x3C0}, {"piv", 0x3D6}, {"plusmn", 0xB1}, {"pound", 0xA3},
    {"prime", 0x2032}, {"prod", 0x220F}, {"prop", 0x221D}, {"psi", 0x3C8}, {"quot", 0x22},
    {"rArr", 0x21D2}, {"radic", 0x221A}, {"rang", 0x232A}, {"raquo", 0xBB}, {"rarr", 0x2192},
    {"rceil", 0x2309}, {"rdquo", 0x201D}, {"real", 0x211C}, {"reg", 0xAE}, {"rfloor", 0x230B},
    {"rho", 0x3C1}, {"rlm", 0x200F}, {"rsaquo", 0x203A}, {"rsquo", 0x2019}, {"sbquo", 0x201A},
    {"scaron", 0x161}, {"sdot", 0x22C5}, {"sect", 0xA7}, {"shy", 0xAD}, {"sigma", 0x3C3},
    {"sigmaf", 0x3C2}, {"sim", 0x223C}, {"spades", 0x2660}, {"sub", 0x2282}, {"sube", 0x2286},
    {"sum", 0x2211}, {"sup", 0x2283}, {"sup1", 0xB9}, {"sup2", 0xB2}, {"sup3", 0xB3},
    {"supe", 0x2287}, {"szlig", 0xDF}, {"tau", 0x3C4}, {"there4", 0x2234}, {"theta", 0x3B8},
    {"thetasym", 0x3D1}, {"thinsp", 0x2009}, {"thorn", 0xFE}, {"tilde", 0x2DC}, {"times", 0xD7},
    {"trade", 0x2122}, {"uArr", 0x21D1}, {"uacute", 0xFA}, {"uarr", 0x2191}, {"ucirc", 0xFB},
    {"ugrave", 0xF9}, {"uml", 0xA8}, {"upsih", 0x3D2}, {"upsilon", 0x3C5}, {"uuml", 0xFC},
    {"weierp", 0x2118}, {"xi", 0x3BE}, {"yacute", 0xFD}, {"yen", 0xA5}, {"yuml", 0xFF},
    {"zeta", 0x3B6}, {"zwj", 0x200D}, {"zwnj", 0x200C},
};

// Numeric references 128-159 are Windows-1252 in practice.
const uint16_t kCp1252[32] = {
    0x20AC, 0x81,   0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
    0x2039, 0x0152, 0x8D,   0x017D, 0x8F,   0x90,   0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D,   0x017E, 0x0178,
};

// Defaults for HTML elements (a browser's user-agent sheet, cut down).
const char kDefaultCss[] =
    "html,body,div,p,blockquote,ul,ol,dl,dt,dd,h1,h2,h3,h4,h5,h6,pre,hr,table,section,article,"
    "aside,header,footer,nav,figure,figcaption,address,center,main,caption,details,summary,hgroup,"
    "tbody,thead,tfoot,form,fieldset,legend{display:block}"
    "li{display:list-item}tr{display:table-row}td,th{display:table-cell}"
    "head,script,style,title,template,noscript,rp,object,video,audio,iframe,canvas,button,input,"
    "select,textarea,map{display:none}"
    "p{margin-top:0.5em;margin-bottom:0.5em}"
    "h1{font-size:1.6em;font-weight:bold;margin-top:1em;margin-bottom:0.6em}"
    "h2{font-size:1.4em;font-weight:bold;margin-top:1em;margin-bottom:0.5em}"
    "h3{font-size:1.2em;font-weight:bold;margin-top:0.9em;margin-bottom:0.5em}"
    "h4{font-size:1.1em;font-weight:bold;margin-top:0.8em;margin-bottom:0.4em}"
    "h5{font-weight:bold;margin-top:0.8em;margin-bottom:0.4em}"
    "h6{font-size:0.9em;font-weight:bold;margin-top:0.8em;margin-bottom:0.4em}"
    "blockquote{margin:0.6em 1.5em}"
    "ul,ol{margin-top:0.5em;margin-bottom:0.5em;padding-left:1.6em}"
    "li ul,li ol{margin-top:0;margin-bottom:0}"
    "ul{list-style-type:disc}ol{list-style-type:decimal}ul ul{list-style-type:circle}"
    "dl{margin-top:0.5em;margin-bottom:0.5em}dt{font-weight:bold}dd{margin-left:1.6em}"
    "pre{white-space:pre;margin-top:0.5em;margin-bottom:0.5em}"
    "b,strong,th{font-weight:bold}i,em,cite,var,dfn,address{font-style:italic}"
    "u,ins{text-decoration:underline}s,strike,del{text-decoration:line-through}"
    "sup{vertical-align:super;font-size:0.7em}sub{vertical-align:sub;font-size:0.7em}"
    "small{font-size:0.85em}big{font-size:1.2em}center{text-align:center}"
    "figure{margin-top:0.5em;margin-bottom:0.5em}"
    "figcaption,caption{text-align:center;font-size:0.9em}"
    "hr{margin-top:0.5em;margin-bottom:0.5em}rt{font-size:0.6em}";

const StyleSheet& defaultSheet() {
    static StyleSheet* sheet = nullptr;
    if (!sheet) {
        sheet = new StyleSheet();
        sheet->parse(kDefaultCss, sizeof(kDefaultCss) - 1);
    }
    return *sheet;
}

const char kNbsp[] = "\xC2\xA0";
const char kObject[] = "\xEF\xBF\xBC";

bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }

std::string lower(std::string s) {
    for (char& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

bool startsWithNoCase(const char* s, size_t len, const char* prefix) {
    const size_t n = strlen(prefix);
    if (len < n) return false;
    for (size_t i = 0; i < n; ++i) {
        if (tolower((unsigned char)s[i]) != prefix[i]) return false;
    }
    return true;
}

size_t findNoCase(const char* s, size_t len, size_t from, const char* needle) {
    const size_t n = strlen(needle);
    for (size_t i = from; i + n <= len; ++i) {
        if (startsWithNoCase(s + i, len - i, needle)) return i;
    }
    return std::string::npos;
}

size_t findBytes(const char* s, size_t len, size_t from, const char* needle) {
    const size_t n = strlen(needle);
    if (n == 0 || len < n) return std::string::npos;
    const char* end = s + len;
    const char* at = std::search(s + from, end, needle, needle + n);
    return at == end ? std::string::npos : (size_t)(at - s);
}

bool hasWord(const std::string& list, const char* word) {
    const size_t n = strlen(word);
    size_t at = list.find(word);
    while (at != std::string::npos) {
        const bool startOk = at == 0 || isSpace(list[at - 1]) || list[at - 1] == ':';
        const bool endOk = at + n == list.size() || isSpace(list[at + n]);
        if (startOk && endOk) return true;
        at = list.find(word, at + 1);
    }
    return false;
}

std::string decodeEntities(const std::string& s) {
    if (s.find('&') == std::string::npos) return s;
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '&') {
            const size_t semi = s.find(';', i + 1);
            if (semi != std::string::npos && semi - i <= 32) {
                const std::string decoded = decodeEntity(s.substr(i + 1, semi - i - 1));
                if (!decoded.empty()) {
                    out += decoded;
                    i = semi;
                    continue;
                }
            }
        }
        out.push_back(s[i]);
    }
    return out;
}

std::string utf16ToUtf8(const unsigned char* data, size_t len, bool bigEndian) {
    std::string out;
    out.reserve(len);
    for (size_t i = 0; i + 1 < len; i += 2) {
        uint32_t unit = bigEndian ? (data[i] << 8 | data[i + 1]) : (data[i + 1] << 8 | data[i]);
        if (unit >= 0xD800 && unit < 0xDC00 && i + 3 < len) {
            const uint32_t low = bigEndian ? (data[i + 2] << 8 | data[i + 3]) : (data[i + 3] << 8 | data[i + 2]);
            if (low >= 0xDC00 && low < 0xE000) {
                unit = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
                i += 2;
            }
        }
        appendUtf8(out, unit);
    }
    return out;
}

std::string percentDecode(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size() && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2])) {
            out.push_back((char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16));
            i += 2;
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

struct Attribute {
    std::string name; // lower case
    std::string value;
};

struct Tag {
    std::string name; // lower case, namespace prefix removed
    bool closing = false;
    bool selfClosing = false;
    std::vector<Attribute> attrs;
    size_t end = 0; // index just past '>'

    const std::string* attr(const char* n) const {
        for (const Attribute& a : attrs) {
            if (a.name == n) return &a.value;
        }
        return nullptr;
    }
    std::string get(const char* n) const {
        const std::string* v = attr(n);
        return v ? *v : std::string();
    }
};

// Parses the tag starting at s[i] == '<'. False if this isn't a tag.
bool parseTag(const char* s, size_t len, size_t i, Tag& tag) {
    size_t p = i + 1;
    if (p < len && s[p] == '/') {
        tag.closing = true;
        ++p;
    }
    const size_t nameStart = p;
    while (p < len && !isSpace(s[p]) && s[p] != '>' && s[p] != '/') ++p;
    if (p == nameStart || !(isalpha((unsigned char)s[nameStart]) || s[nameStart] == '_')) return false;
    tag.name = lower(std::string(s + nameStart, p - nameStart));
    const size_t colon = tag.name.find(':');
    if (colon != std::string::npos) tag.name = tag.name.substr(colon + 1);
    while (p < len) {
        while (p < len && isSpace(s[p])) ++p;
        if (p >= len) break;
        if (s[p] == '>') {
            tag.end = p + 1;
            return true;
        }
        if (s[p] == '/') {
            tag.selfClosing = true;
            ++p;
            continue;
        }
        const size_t an = p;
        while (p < len && !isSpace(s[p]) && s[p] != '=' && s[p] != '>' && !(s[p] == '/' && p + 1 < len && s[p + 1] == '>')) ++p;
        Attribute a;
        a.name = lower(std::string(s + an, p - an));
        while (p < len && isSpace(s[p])) ++p;
        if (p < len && s[p] == '=') {
            ++p;
            while (p < len && isSpace(s[p])) ++p;
            if (p < len && (s[p] == '"' || s[p] == '\'')) {
                const char q = s[p++];
                const size_t vs = p;
                while (p < len && s[p] != q) ++p;
                a.value = decodeEntities(std::string(s + vs, p - vs));
                if (p < len) ++p;
            } else {
                const size_t vs = p;
                while (p < len && !isSpace(s[p]) && s[p] != '>') ++p;
                a.value = decodeEntities(std::string(s + vs, p - vs));
            }
        }
        if (!a.name.empty()) tag.attrs.push_back(a);
        if (p == an) ++p; // never stall on an unexpected character
    }
    tag.end = len;
    return true;
}

bool isVoid(const std::string& t) {
    static const char* const kVoid[] = {"br", "img", "hr", "wbr", "meta", "link", "input", "col", "area",
                                         "base", "source", "embed", "param", "track", "keygen"};
    for (const char* v : kVoid) {
        if (t == v) return true;
    }
    return false;
}

std::string romanNumeral(int n) {
    static const struct { int value; const char* text; } kRoman[] = {
        {1000, "m"}, {900, "cm"}, {500, "d"}, {400, "cd"}, {100, "c"}, {90, "xc"},
        {50, "l"},   {40, "xl"},  {10, "x"},  {9, "ix"},   {5, "v"},   {4, "iv"}, {1, "i"},
    };
    if (n <= 0 || n >= 4000) return std::to_string(n);
    std::string out;
    for (const auto& r : kRoman) {
        while (n >= r.value) {
            out += r.text;
            n -= r.value;
        }
    }
    return out;
}

std::string alphaNumeral(int n) {
    if (n <= 0) return std::to_string(n);
    std::string out;
    while (n > 0) {
        --n;
        out.insert(out.begin(), (char)('a' + n % 26));
        n /= 26;
    }
    return out;
}

std::string listMarker(ListStyle style, int number) {
    switch (style) {
    case ListStyle::NONE: return "";
    case ListStyle::DISC:
    case ListStyle::SQUARE: return "\xE2\x80\xA2 "; // bullet
    case ListStyle::CIRCLE: return "\xE2\x80\x93 "; // en dash: Roboto has no white bullet
    case ListStyle::DECIMAL: return std::to_string(number) + ". ";
    case ListStyle::LOWER_ALPHA: return alphaNumeral(number) + ". ";
    case ListStyle::UPPER_ALPHA: {
        std::string s = alphaNumeral(number);
        for (char& c : s) c = (char)toupper((unsigned char)c);
        return s + ". ";
    }
    case ListStyle::LOWER_ROMAN: return romanNumeral(number) + ". ";
    case ListStyle::UPPER_ROMAN: {
        std::string s = romanNumeral(number);
        for (char& c : s) c = (char)toupper((unsigned char)c);
        return s + ". ";
    }
    }
    return "";
}

int clampInt(float v, int lo, int hi) {
    const int i = (int)std::lround(v);
    return i < lo ? lo : (i > hi ? hi : i);
}

// --- Converter -----------------------------------------------------------------

struct Style {
    bool italic = false;
    bool bold = false;
    bool smallCaps = false;
    uint8_t decoration = 0;
    Transform transform = Transform::NONE;
    float size = 1.0f;
    VAlign valign = VAlign::BASELINE;
    Align align = Align::LEFT;
    float indentEm = 0.0f;
    WhiteSpace whiteSpace = WhiteSpace::NORMAL;
    ListStyle listStyle = ListStyle::DISC;
    int link = -1;
    float leftEm = 0.0f;
    float rightEm = 0.0f;
    bool suppress = false; // text inside <svg>
};

struct SavedFlow {
    bool inPara = false;
    bool spacePending = false;
    Style spaceStyle; // a collapsed space keeps the style where it appeared
    int pendingBr = 0;
    float pendingSpaceEm = 0.0f;
    bool pendingBreak = false;
    std::vector<int> pendingAnchors;
};

struct Elem {
    ElementInfo info;
    Style style;
    bool block = false;
    bool heading = false;
    float marginBottomEm = 0.0f;
    bool breakAfter = false;
    bool isList = false;
    int counter = 1;
    bool listItem = false;
    bool markerPending = false;
    std::string marker;
    bool row = false;
    int cellCount = 0;
    bool hiddenNote = false;
    SavedFlow saved;
    int anchor = -1;
    const char* closeText = nullptr; // emitted at the end tag (q, rt)
};

class Converter {
public:
    Converter(const ConvertOptions& options, Document& doc) : m_opt(options), m_doc(doc) {}

    std::string run(const char* html, size_t len);

private:
    const ConvertOptions& m_opt;
    Document& m_doc;
    const StyleSheet* m_author = nullptr;
    std::shared_ptr<StyleSheet> m_ownedAuthor;
    std::string m_out;
    std::vector<Elem> m_stack;
    Style m_rootStyle;
    int m_hiddenDepth = 0;
    SavedFlow m_flow;

    const Style& style() const { return m_stack.empty() ? m_rootStyle : m_stack.back().style; }
    std::string& target() { return m_hiddenDepth > 0 ? m_doc.hiddenText : m_out; }
    bool recording() const { return m_hiddenDepth == 0 && !m_opt.plainText; }

    void loadStyles(const char* html, size_t len);
    void loadCss(const std::string& path, std::string& css, std::set<std::string>& seen, int depth);

    size_t skipElement(const char* s, size_t len, size_t from, const std::string& name);
    bool openElement(const Tag& tag);
    void closeElement(const std::string& name);
    void popElement();
    void handleVoid(const Tag& tag);
    void handleImage(const std::string& src, const std::string& alt, const Tag& tag);

    void startParagraph();
    void endParagraph();
    void ensureRun(const Style& s);
    void emitCodepoint(uint32_t cp);
    void emitText(const char* text);
    void appendStyled(uint32_t cp, const Style& s);
    int addAnchor(const std::string& id, bool note);
    float toEm(const Length& l, float fontSize) const;
};

float Converter::toEm(const Length& l, float fontSize) const {
    switch (l.unit) {
    case Unit::EM: return l.value * fontSize;
    case Unit::REM: return l.value;
    case Unit::PX: return l.value / 16.0f;
    case Unit::PT: return l.value / 12.0f;
    case Unit::PERCENT: return l.value * 0.2f; // ~20em wide pages
    case Unit::EX: return l.value * 0.5f * fontSize;
    case Unit::NONE: return l.value == 0.0f ? 0.0f : l.value / 16.0f;
    case Unit::AUTO: return 0.0f;
    }
    return 0.0f;
}

void Converter::loadCss(const std::string& path, std::string& css, std::set<std::string>& seen, int depth) {
    if (depth > 3 || !m_opt.loadFile || !seen.insert(path).second) return;
    std::string text;
    if (!m_opt.loadFile(path, text)) return;
    if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB) text.erase(0, 3);
    // @import rules come first in a sheet; load them before its own rules.
    size_t at = 0;
    while ((at = text.find("@import", at)) != std::string::npos) {
        const size_t semi = text.find(';', at);
        if (semi == std::string::npos) break;
        std::string spec = text.substr(at + 7, semi - at - 7);
        const size_t url = spec.find("url(");
        if (url != std::string::npos) spec = spec.substr(url + 4, spec.find(')', url) - url - 4);
        std::string target;
        for (char c : spec) {
            if (c != '"' && c != '\'' && !isSpace(c)) target.push_back(c);
            else if (!target.empty() && isSpace(c)) break;
        }
        if (!target.empty()) loadCss(resolveHref(path, target), css, seen, depth + 1);
        text.erase(at, semi + 1 - at);
    }
    css += text;
    css += "\n";
}

// Collects the <link rel=stylesheet> and <style> sheets of the <head> and
// builds (or reuses) the combined author sheet.
void Converter::loadStyles(const char* html, size_t len) {
    if (m_opt.ignoreBookStyles || m_opt.plainText) return;
    size_t headEnd = findNoCase(html, len, 0, "<body");
    if (headEnd == std::string::npos) headEnd = std::min(len, (size_t)65536);
    std::vector<std::string> links;
    std::string inlineCss;
    size_t i = 0;
    while ((i = findBytes(html, headEnd, i, "<")) != std::string::npos) {
        if (startsWithNoCase(html + i, headEnd - i, "<!--")) {
            const size_t end = findBytes(html, headEnd, i + 4, "-->");
            if (end == std::string::npos) break;
            i = end + 3;
            continue;
        }
        Tag tag;
        if (!parseTag(html, headEnd, i, tag) || tag.closing) {
            ++i;
            continue;
        }
        if (tag.name == "link") {
            const std::string rel = lower(tag.get("rel"));
            if (hasWord(rel, "stylesheet") && !hasWord(rel, "alternate")) {
                const std::string href = resolveHref(m_opt.chapterPath, tag.get("href"));
                if (!href.empty()) links.push_back(href.substr(0, href.find('#')));
            }
        } else if (tag.name == "style") {
            const size_t end = findNoCase(html, headEnd, tag.end, "</style");
            if (end == std::string::npos) break;
            inlineCss.append(html + tag.end, end - tag.end);
            inlineCss += "\n";
            i = end;
            continue;
        }
        i = tag.end > i ? tag.end : i + 1;
    }
    if (links.empty() && inlineCss.empty()) return;

    std::string key;
    for (const std::string& l : links) key += l + "\n";
    key += "|" + inlineCss;
    if (m_opt.sheetCache) {
        for (const auto& entry : *m_opt.sheetCache) {
            if (entry.first == key) {
                m_author = entry.second.get();
                return;
            }
        }
    }
    std::string css;
    std::set<std::string> seen;
    for (const std::string& l : links) loadCss(l, css, seen, 0);
    css += inlineCss;
    std::shared_ptr<StyleSheet> sheet(new StyleSheet());
    sheet->parse(css);
    m_author = sheet.get();
    if (m_opt.sheetCache) {
        if (m_opt.sheetCache->size() >= 8) m_opt.sheetCache->erase(m_opt.sheetCache->begin());
        m_opt.sheetCache->push_back(std::make_pair(key, sheet));
    } else {
        m_ownedAuthor = sheet;
    }
}

int Converter::addAnchor(const std::string& id, bool note) {
    if (id.empty()) return -1;
    Anchor a;
    a.id = id;
    a.hidden = m_hiddenDepth > 0;
    a.note = note;
    a.start = a.end = (uint32_t)target().size();
    m_doc.anchors.push_back(a);
    const int index = (int)m_doc.anchors.size() - 1;
    if (!m_flow.inPara) m_flow.pendingAnchors.push_back(index);
    return index;
}

void Converter::ensureRun(const Style& s) {
    if (!recording()) return;
    Run r;
    r.offset = (uint32_t)m_out.size();
    r.flags = (s.bold ? STYLE_BOLD : 0) | (s.italic ? STYLE_ITALIC : 0) | s.decoration |
              (s.smallCaps ? STYLE_SMALL_CAPS : 0) |
              (s.valign == VAlign::SUPER ? STYLE_SUPER : 0) | (s.valign == VAlign::SUB ? STYLE_SUB : 0);
    int size = clampInt(s.size * SIZE_NORMAL, 8, 48);
    if (std::abs(size - SIZE_NORMAL) <= 1) size = SIZE_NORMAL;
    r.size = (uint8_t)size;
    r.link = (int16_t)s.link;
    if (!m_doc.runs.empty()) {
        Run& last = m_doc.runs.back();
        if (last.flags == r.flags && last.size == r.size && last.link == r.link) return;
        if (last.offset == r.offset) {
            last = r;
            // Merge with the run before if this undid a change.
            if (m_doc.runs.size() > 1) {
                const Run& prev = m_doc.runs[m_doc.runs.size() - 2];
                if (prev.flags == r.flags && prev.size == r.size && prev.link == r.link) m_doc.runs.pop_back();
            }
            return;
        }
    }
    m_doc.runs.push_back(r);
}

void Converter::appendStyled(uint32_t cp, const Style& s) {
    ensureRun(s);
    appendUtf8(target(), cp);
}

void Converter::startParagraph() {
    std::string& t = target();
    if (!t.empty()) t.push_back('\n');
    m_flow.inPara = true;
    m_flow.spacePending = false;
    for (int a : m_flow.pendingAnchors) {
        m_doc.anchors[a].start = m_doc.anchors[a].end = (uint32_t)t.size();
    }
    m_flow.pendingAnchors.clear();
    const float spaceEm = m_flow.pendingSpaceEm;
    const bool pageBreak = m_flow.pendingBreak;
    m_flow.pendingSpaceEm = 0.0f;
    m_flow.pendingBreak = false;

    // Block properties come from the innermost block element; a pending
    // list marker from the nearest list item inside the nearest list.
    const Elem* blk = nullptr;
    Elem* item = nullptr;
    bool listSeen = false;
    for (int i = (int)m_stack.size() - 1; i >= 0; --i) {
        Elem& e = m_stack[i];
        if (!blk && e.block) blk = &e;
        if (!listSeen && !item && e.listItem && e.markerPending) item = &e;
        if (e.isList) listSeen = true;
    }
    const Style& s = blk ? blk->style : m_rootStyle;
    std::string marker;
    if (item) {
        item->markerPending = false;
        marker = item->marker;
    }
    if (!recording()) {
        if (!marker.empty()) t += marker;
        return;
    }
    Block b;
    b.offset = (uint32_t)t.size();
    b.align = s.align;
    b.indentLeft = (int16_t)clampInt(s.leftEm * 16.0f, 0, 12 * 16);
    b.indentRight = (int16_t)clampInt(s.rightEm * 16.0f, 0, 8 * 16);
    b.firstIndent = (int16_t)clampInt(s.indentEm * 16.0f, -6 * 16, 8 * 16);
    b.spaceBefore = (uint16_t)clampInt(spaceEm * 16.0f, 0, 4 * 16);
    if (s.whiteSpace == WhiteSpace::PRE) b.flags |= BLOCK_PRE;
    if (pageBreak) b.flags |= BLOCK_PAGE_BREAK_BEFORE;
    if (blk && blk->heading) b.flags |= BLOCK_KEEP_WITH_NEXT;
    if (!marker.empty()) {
        b.markerLen = (uint8_t)std::min<size_t>(marker.size(), 32);
        b.firstIndent = 0;
        b.align = b.align == Align::JUSTIFY ? Align::JUSTIFY : Align::LEFT;
    }
    m_doc.blocks.push_back(b);
    if (!marker.empty()) {
        Style markerStyle = item->style;
        markerStyle.link = -1;
        markerStyle.decoration = 0;
        markerStyle.valign = VAlign::BASELINE;
        ensureRun(markerStyle);
        t.append(marker, 0, b.markerLen);
    }
}

void Converter::endParagraph() {
    if (!m_flow.inPara) {
        if (m_flow.pendingBr == 0) return;
        // <br> on its own between blocks: an empty line.
        startParagraph();
        ensureRun(style());
        target() += kNbsp;
        --m_flow.pendingBr;
    }
    std::string& t = target();
    // A trailing <br> doesn't add a line; further ones do.
    for (; m_flow.pendingBr > 1; --m_flow.pendingBr) t.push_back('\n');
    m_flow.pendingBr = 0;
    m_flow.inPara = false;
    m_flow.spacePending = false;
}

void Converter::emitCodepoint(uint32_t cp) {
    const Style& s = style();
    if (s.suppress) return;
    if (cp < 0x80 && isSpace((char)cp)) {
        if (s.whiteSpace == WhiteSpace::PRE) {
            if (cp == '\r') return;
            if (!m_flow.inPara) {
                startParagraph();
                if (cp == '\n') return; // a newline right after <pre> is dropped
            }
            if (cp == '\n') {
                for (; m_flow.pendingBr > 0; --m_flow.pendingBr) target().push_back('\n');
                target().push_back('\n');
                return;
            }
            ensureRun(s);
            target() += cp == '\t' ? "    " : " ";
            return;
        }
        if (s.whiteSpace == WhiteSpace::PRE_LINE && cp == '\n' && m_flow.inPara) {
            ++m_flow.pendingBr;
            return;
        }
        if (m_flow.inPara && !m_flow.spacePending) {
            m_flow.spacePending = true;
            m_flow.spaceStyle = s;
        }
        return;
    }
    if (!m_flow.inPara) startParagraph();
    std::string& t = target();
    if (m_flow.pendingBr > 0) {
        for (; m_flow.pendingBr > 0; --m_flow.pendingBr) t.push_back('\n');
        m_flow.spacePending = false;
    }
    if (m_flow.spacePending) {
        m_flow.spacePending = false;
        if (!t.empty() && t.back() != '\n' && t.back() != ' ') {
            Style spaceStyle = m_flow.spaceStyle;
            spaceStyle.valign = VAlign::BASELINE;
            appendStyled(' ', spaceStyle);
        }
    }
    switch (s.transform) {
    case Transform::UPPER: cp = toUpper(cp); break;
    case Transform::LOWER: cp = toLower(cp); break;
    case Transform::CAPITALIZE:
        if (t.empty() || t.back() == ' ' || t.back() == '\n') cp = toUpper(cp);
        break;
    case Transform::NONE: break;
    }
    appendStyled(cp, s);
}

void Converter::emitText(const char* text) {
    const size_t len = strlen(text);
    size_t i = 0;
    while (i < len) emitCodepoint(nextCodepoint(text, len, i));
}

void Converter::handleImage(const std::string& src, const std::string& alt, const Tag& tag) {
    const std::string w = tag.get("width"), h = tag.get("height");
    if ((!w.empty() && atoi(w.c_str()) > 0 && atoi(w.c_str()) <= 2) ||
        (!h.empty() && atoi(h.c_str()) > 0 && atoi(h.c_str()) <= 2)) {
        return; // tracking pixels and spacers
    }
    std::string path = resolveHref(m_opt.chapterPath, src);
    path = path.substr(0, path.find('#'));
    if (!recording() || path.empty()) {
        if (!alt.empty()) {
            Style saved = m_stack.empty() ? m_rootStyle : m_stack.back().style;
            const bool suppressed = saved.suppress;
            if (!m_stack.empty()) m_stack.back().style.suppress = false;
            m_rootStyle.suppress = false;
            emitText(alt.c_str());
            if (!m_stack.empty()) m_stack.back().style.suppress = suppressed;
        }
        return;
    }
    endParagraph();
    std::string& t = m_out;
    if (!t.empty()) t.push_back('\n');
    for (int a : m_flow.pendingAnchors) m_doc.anchors[a].start = m_doc.anchors[a].end = (uint32_t)t.size();
    m_flow.pendingAnchors.clear();
    const Elem* blk = nullptr;
    for (int i = (int)m_stack.size() - 1; i >= 0 && !blk; --i) {
        if (m_stack[i].block) blk = &m_stack[i];
    }
    Image image;
    image.path = path;
    image.alt = alt;
    m_doc.images.push_back(image);
    Block b;
    b.offset = (uint32_t)t.size();
    b.kind = BlockKind::IMAGE;
    b.align = Align::CENTER;
    if (blk && (blk->style.align == Align::LEFT || blk->style.align == Align::RIGHT) &&
        (blk->style.leftEm > 0.0f || blk->style.rightEm > 0.0f)) {
        b.align = blk->style.align;
    }
    b.indentLeft = (int16_t)clampInt((blk ? blk->style.leftEm : 0.0f) * 16.0f, 0, 12 * 16);
    b.indentRight = (int16_t)clampInt((blk ? blk->style.rightEm : 0.0f) * 16.0f, 0, 8 * 16);
    b.spaceBefore = (uint16_t)clampInt(m_flow.pendingSpaceEm * 16.0f, 0, 4 * 16);
    if (m_flow.pendingBreak) b.flags |= BLOCK_PAGE_BREAK_BEFORE;
    b.image = (int16_t)std::min<size_t>(m_doc.images.size() - 1, 32767);
    m_doc.blocks.push_back(b);
    Style plain;
    ensureRun(plain);
    t += kObject;
    m_flow.pendingSpaceEm = 0.0f;
    m_flow.pendingBreak = false;
}

void Converter::handleVoid(const Tag& tag) {
    const std::string& n = tag.name;
    if (n == "br") {
        if (!style().suppress) ++m_flow.pendingBr;
    } else if (n == "wbr") {
        if (m_flow.inPara) {
            ensureRun(style());
            appendUtf8(target(), 0x200B);
        }
    } else if (n == "img") {
        handleImage(tag.get("src"), tag.get("alt"), tag);
    } else if (n == "hr") {
        endParagraph();
        if (!recording()) return;
        if (!m_out.empty()) m_out.push_back('\n');
        for (int a : m_flow.pendingAnchors) m_doc.anchors[a].start = m_doc.anchors[a].end = (uint32_t)m_out.size();
        m_flow.pendingAnchors.clear();
        Block b;
        b.offset = (uint32_t)m_out.size();
        b.kind = BlockKind::RULE;
        b.align = Align::CENTER;
        b.spaceBefore = (uint16_t)clampInt(std::max(m_flow.pendingSpaceEm, 0.5f) * 16.0f, 0, 4 * 16);
        if (m_flow.pendingBreak) b.flags |= BLOCK_PAGE_BREAK_BEFORE;
        m_doc.blocks.push_back(b);
        Style plain;
        ensureRun(plain);
        m_out += kObject;
        m_flow.pendingSpaceEm = 0.5f;
        m_flow.pendingBreak = false;
    }
}

// Index just past the end tag matching an element whose start tag ended at
// `from` (or the end of the text).
size_t Converter::skipElement(const char* s, size_t len, size_t from, const std::string& name) {
    if (name == "script" || name == "style" || name == "textarea" || name == "title") {
        const std::string close = "</" + name;
        const size_t at = findNoCase(s, len, from, close.c_str());
        if (at == std::string::npos) return len;
        const size_t gt = findBytes(s, len, at, ">");
        return gt == std::string::npos ? len : gt + 1;
    }
    int depth = 1;
    size_t i = from;
    while ((i = findBytes(s, len, i, "<")) != std::string::npos) {
        if (startsWithNoCase(s + i, len - i, "<!--")) {
            const size_t end = findBytes(s, len, i + 4, "-->");
            if (end == std::string::npos) return len;
            i = end + 3;
            continue;
        }
        Tag tag;
        if (!parseTag(s, len, i, tag)) {
            ++i;
            continue;
        }
        if (tag.name == name) {
            if (tag.closing) {
                if (--depth == 0) return tag.end;
            } else if (!tag.selfClosing) {
                ++depth;
            }
        }
        i = tag.end > i ? tag.end : i + 1;
    }
    return len;
}

bool Converter::openElement(const Tag& tag) {
    Elem e;
    e.info.tag = tag.name;
    e.info.id = tag.get("id");
    {
        const std::string cls = tag.get("class");
        size_t p = 0;
        while (p < cls.size()) {
            while (p < cls.size() && isSpace(cls[p])) ++p;
            const size_t start = p;
            while (p < cls.size() && !isSpace(cls[p])) ++p;
            if (p > start) e.info.classes.push_back(cls.substr(start, p - start));
        }
    }
    const Style& parent = style();
    std::vector<const ElementInfo*> chain;
    chain.reserve(m_stack.size() + 1);
    for (const Elem& el : m_stack) chain.push_back(&el.info);
    chain.push_back(&e.info);
    Declarations d;
    matchRules(defaultSheet(), chain, d);
    if (m_author) matchRules(*m_author, chain, d);
    const std::string* inlineStyle = tag.attr("style");
    if (inlineStyle && !m_opt.ignoreBookStyles && !m_opt.plainText) {
        Declarations inl;
        parseDeclarations(inlineStyle->data(), inlineStyle->size(), inl);
        d.merge(inl);
    }
    const std::string align = lower(tag.get("align"));
    if (!align.empty() && tag.name != "img" && tag.name != "table") {
        d.align = align == "center" ? Align::CENTER : align == "right" ? Align::RIGHT
                : align == "justify" ? Align::JUSTIFY : Align::LEFT;
        d.set |= Declarations::P_ALIGN;
    }

    const std::string types = lower(tag.get("epub:type") + " " + tag.get("role"));
    const bool note = hasWord(types, "footnote") || hasWord(types, "endnote") || hasWord(types, "rearnote") ||
                      hasWord(types, "note") || hasWord(types, "doc-footnote") || hasWord(types, "doc-endnote");
    const Display display = d.has(Declarations::P_DISPLAY) ? d.display : Display::INLINE;
    const bool pageBreakMarker = hasWord(types, "pagebreak") || hasWord(types, "doc-pagebreak");
    if (display == Display::NONE || tag.attr("hidden") || pageBreakMarker) {
        if (!e.info.id.empty() && m_hiddenDepth == 0) addAnchor(e.info.id, false);
        return false;
    }
    if (tag.name == "math") {
        const std::string alt = tag.get("alttext");
        if (!alt.empty()) {
            emitText(alt.c_str());
            return false;
        }
    }

    Style s = parent;
    if (d.has(Declarations::P_FONT_SIZE) && tag.name != "html" && tag.name != "body") {
        const Length& l = d.fontSize;
        float size = s.size;
        switch (l.unit) {
        case Unit::NONE: size = d.fontSizeRelativeKeyword ? s.size * l.value : l.value; break;
        case Unit::EM: size = s.size * l.value; break;
        case Unit::PERCENT: size = s.size * l.value / 100.0f; break;
        case Unit::REM: size = l.value; break;
        case Unit::PX: size = l.value / 16.0f; break;
        case Unit::PT: size = l.value / 12.0f; break;
        case Unit::EX: size = s.size * l.value * 0.5f; break;
        case Unit::AUTO: break;
        }
        s.size = std::max(0.5f, std::min(3.0f, size));
    }
    if (d.has(Declarations::P_ITALIC)) s.italic = d.italic;
    if (d.has(Declarations::P_BOLD)) s.bold = d.bold;
    if (d.has(Declarations::P_SMALL_CAPS)) s.smallCaps = d.smallCaps;
    if (d.has(Declarations::P_DECORATION)) s.decoration |= d.decoration;
    if (d.has(Declarations::P_TRANSFORM)) s.transform = d.transform;
    if (d.has(Declarations::P_WHITE_SPACE)) s.whiteSpace = d.whiteSpace;
    if (d.has(Declarations::P_LIST_STYLE)) s.listStyle = d.listStyle;
    if (d.has(Declarations::P_ALIGN)) s.align = d.align;
    if (d.has(Declarations::P_INDENT)) s.indentEm = toEm(d.indent, s.size);
    if (d.has(Declarations::P_VALIGN) && d.valign != VAlign::BASELINE) s.valign = d.valign;
    if (tag.name == "svg") s.suppress = true;

    e.block = display == Display::BLOCK || display == Display::LIST_ITEM || display == Display::TABLE_ROW;
    if (e.block) {
        endParagraph();
        // The reader draws its own page margins; book-wide body margins
        // (often 10% each side) would only narrow the small screen.
        if (tag.name == "html" || tag.name == "body") {
            d.marginLeft = d.marginRight = d.marginTop = d.marginBottom = Length();
            d.paddingLeft = d.paddingRight = d.paddingTop = d.paddingBottom = Length();
        }
        s.leftEm = std::max(0.0f, std::min(12.0f, parent.leftEm + toEm(d.marginLeft, s.size) + toEm(d.paddingLeft, s.size)));
        s.rightEm = std::max(0.0f, std::min(8.0f, parent.rightEm + toEm(d.marginRight, s.size) + toEm(d.paddingRight, s.size)));
        const float top = toEm(d.marginTop, s.size) + toEm(d.paddingTop, s.size);
        m_flow.pendingSpaceEm = std::max(m_flow.pendingSpaceEm, std::min(4.0f, top));
        e.marginBottomEm = std::min(4.0f, std::max(0.0f, toEm(d.marginBottom, s.size) + toEm(d.paddingBottom, s.size)));
        if (d.breakBefore) m_flow.pendingBreak = true;
        e.breakAfter = d.breakAfter;
        e.heading = tag.name.size() == 2 && tag.name[0] == 'h' && tag.name[1] >= '1' && tag.name[1] <= '6';
        e.row = display == Display::TABLE_ROW;
    }
    if (tag.name == "ul" || tag.name == "ol") {
        e.isList = true;
        const std::string start = tag.get("start");
        if (tag.name == "ol" && !start.empty()) e.counter = atoi(start.c_str());
    }
    if (display == Display::LIST_ITEM) {
        Elem* list = nullptr;
        for (int i = (int)m_stack.size() - 1; i >= 0 && !list; --i) {
            if (m_stack[i].isList) list = &m_stack[i];
        }
        const std::string value = tag.get("value");
        int number = 1;
        if (list) {
            if (!value.empty()) list->counter = atoi(value.c_str());
            number = list->counter++;
        }
        e.listItem = true;
        e.marker = listMarker(s.listStyle, number);
        e.markerPending = !e.marker.empty();
    }
    if (display == Display::TABLE_CELL) {
        for (int i = (int)m_stack.size() - 1; i >= 0; --i) {
            if (m_stack[i].row) {
                if (m_stack[i].cellCount++ > 0 && m_flow.inPara) {
                    m_flow.spacePending = true;
                    m_flow.spaceStyle = parent;
                    emitCodepoint('|');
                    m_flow.spacePending = true;
                    m_flow.spaceStyle = parent;
                }
                break;
            }
            if (m_stack[i].block) break;
        }
    }
    if (tag.name == "a") {
        const std::string* href = tag.attr("href");
        if (href && !href->empty()) {
            const std::string target = resolveHref(m_opt.chapterPath, *href);
            if (!target.empty() && recording()) {
                Link link;
                link.target = target;
                link.noteRef = hasWord(types, "noteref") || hasWord(types, "doc-noteref") ||
                               s.valign == VAlign::SUPER;
                m_doc.links.push_back(link);
                s.link = (int)m_doc.links.size() - 1;
            }
        }
        if (e.info.id.empty()) e.info.id = tag.get("name");
    }
    if (tag.name == "sup" && parent.link >= 0 && parent.link < (int)m_doc.links.size()) {
        // A link around <sup> (<a><sup>1</sup></a>) is a note reference too.
        m_doc.links[parent.link].noteRef = true;
    }

    if (tag.name == "aside" && note && !m_opt.plainText) {
        endParagraph();
        e.hiddenNote = true;
        e.saved = m_flow;
        m_flow = SavedFlow();
        ++m_hiddenDepth;
        if (!m_doc.hiddenText.empty()) m_doc.hiddenText.push_back('\n');
    }
    e.style = s;
    m_stack.push_back(e);
    if (!e.info.id.empty()) m_stack.back().anchor = addAnchor(e.info.id, note);

    if (tag.name == "q") {
        emitCodepoint(0x201C);
        m_stack.back().closeText = "\xE2\x80\x9D";
    } else if (tag.name == "rt") {
        emitCodepoint('(');
        m_stack.back().closeText = ")";
    }
    return true;
}

void Converter::popElement() {
    Elem& e = m_stack.back();
    if (e.closeText) emitText(e.closeText);
    if (e.block) {
        endParagraph();
        m_flow.pendingSpaceEm = std::max(m_flow.pendingSpaceEm, e.marginBottomEm);
        if (e.breakAfter) m_flow.pendingBreak = true;
    }
    if (e.anchor >= 0) {
        Anchor& a = m_doc.anchors[e.anchor];
        a.end = std::max(a.start, (uint32_t)target().size());
    }
    if (e.hiddenNote) {
        endParagraph();
        m_flow = e.saved;
        --m_hiddenDepth;
    }
    m_stack.pop_back();
}

void Converter::closeElement(const std::string& name) {
    for (int i = (int)m_stack.size() - 1; i >= 0; --i) {
        if (m_stack[i].info.tag == name) {
            while ((int)m_stack.size() > i) popElement();
            return;
        }
    }
}

std::string Converter::run(const char* html, size_t len) {
    std::string converted;
    if (len >= 2 && (unsigned char)html[0] == 0xFF && (unsigned char)html[1] == 0xFE) {
        converted = utf16ToUtf8((const unsigned char*)html + 2, len - 2, false);
    } else if (len >= 2 && (unsigned char)html[0] == 0xFE && (unsigned char)html[1] == 0xFF) {
        converted = utf16ToUtf8((const unsigned char*)html + 2, len - 2, true);
    }
    if (!converted.empty()) {
        html = converted.data();
        len = converted.size();
    } else if (len >= 3 && (unsigned char)html[0] == 0xEF && (unsigned char)html[1] == 0xBB &&
               (unsigned char)html[2] == 0xBF) {
        html += 3;
        len -= 3;
    }
    m_doc.clear();
    m_out.reserve(len / 2);
    loadStyles(html, len);

    size_t i = 0;
    while (i < len) {
        const char c = html[i];
        if (c == '<') {
            const char* s = html + i;
            const size_t rest = len - i;
            if (startsWithNoCase(s, rest, "<!--")) {
                const size_t end = findBytes(html, len, i + 4, "-->");
                i = end == std::string::npos ? len : end + 3;
                continue;
            }
            if (startsWithNoCase(s, rest, "<![cdata[")) {
                const size_t end = findBytes(html, len, i + 9, "]]>");
                const size_t stop = end == std::string::npos ? len : end;
                size_t p = i + 9;
                while (p < stop) emitCodepoint(nextCodepoint(html, stop, p));
                i = end == std::string::npos ? len : end + 3;
                continue;
            }
            if (rest > 1 && (s[1] == '!' || s[1] == '?')) {
                // DOCTYPE (possibly with an internal subset) or processing instruction.
                size_t p = i + 2;
                int bracket = 0;
                while (p < len && (html[p] != '>' || bracket > 0)) {
                    if (html[p] == '[') ++bracket;
                    else if (html[p] == ']') --bracket;
                    ++p;
                }
                i = p + 1;
                continue;
            }
            Tag tag;
            if (!parseTag(html, len, i, tag)) {
                emitCodepoint('<');
                ++i;
                continue;
            }
            i = tag.end;
            if (tag.closing) {
                closeElement(tag.name);
                continue;
            }
            if (isVoid(tag.name)) {
                if (tag.name != "br" && tag.name != "wbr" && tag.name != "hr") {
                    if (!tag.get("id").empty()) addAnchor(tag.get("id"), false);
                }
                handleVoid(tag);
                continue;
            }
            if (tag.name == "image") {
                // SVG <image>: usually a full-page picture wrapped in <svg>.
                std::string href = tag.get("xlink:href");
                if (href.empty()) href = tag.get("href");
                if (!href.empty()) handleImage(href, tag.get("alt"), tag);
                if (!tag.selfClosing) i = skipElement(html, len, i, tag.name);
                continue;
            }
            if (!openElement(tag)) {
                if (!tag.selfClosing) i = skipElement(html, len, i, tag.name);
                continue;
            }
            if (tag.selfClosing) popElement();
            continue;
        }
        if (c == '&') {
            const size_t semi = findBytes(html, std::min(len, i + 34), i + 1, ";");
            if (semi != std::string::npos) {
                const std::string decoded = decodeEntity(std::string(html + i + 1, semi - i - 1));
                if (!decoded.empty()) {
                    size_t p = 0;
                    while (p < decoded.size()) emitCodepoint(nextCodepoint(decoded.data(), decoded.size(), p));
                    i = semi + 1;
                    continue;
                }
            }
        }
        emitCodepoint(nextCodepoint(html, len, i));
    }
    while (!m_stack.empty()) popElement();
    endParagraph();

    // Tidy the end: no trailing line breaks, nothing pointing past the text.
    while (!m_out.empty() && (m_out.back() == '\n' || m_out.back() == ' ')) m_out.pop_back();
    const uint32_t size = (uint32_t)m_out.size();
    while (!m_doc.blocks.empty() && m_doc.blocks.back().offset >= size) m_doc.blocks.pop_back();
    while (!m_doc.runs.empty() && m_doc.runs.back().offset >= size) m_doc.runs.pop_back();
    if (m_doc.runs.empty() || m_doc.runs.front().offset != 0) {
        m_doc.runs.insert(m_doc.runs.begin(), Run());
    }
    for (Anchor& a : m_doc.anchors) {
        const uint32_t limit = a.hidden ? (uint32_t)m_doc.hiddenText.size() : size;
        a.start = std::min(a.start, limit);
        a.end = std::min(std::max(a.end, a.start), limit);
    }
    if (m_opt.plainText) {
        m_doc.runs.clear();
        m_doc.blocks.clear();
    }
    return std::move(m_out);
}

} // namespace

// --- Public helpers -------------------------------------------------------------

void appendUtf8(std::string& out, uint32_t cp) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp < 0xE000)) cp = 0xFFFD;
    if (cp < 0x80) {
        out.push_back((char)cp);
    } else if (cp < 0x800) {
        out.push_back((char)(0xC0 | (cp >> 6)));
        out.push_back((char)(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back((char)(0xE0 | (cp >> 12)));
        out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back((char)(0x80 | (cp & 0x3F)));
    } else {
        out.push_back((char)(0xF0 | (cp >> 18)));
        out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back((char)(0x80 | (cp & 0x3F)));
    }
}

uint32_t nextCodepoint(const char* text, size_t len, size_t& i) {
    if (i >= len) return 0;
    const unsigned char c = (unsigned char)text[i];
    int extra = 0;
    uint32_t cp = 0;
    if (c < 0x80) {
        ++i;
        return c;
    } else if ((c & 0xE0) == 0xC0) {
        extra = 1;
        cp = c & 0x1F;
    } else if ((c & 0xF0) == 0xE0) {
        extra = 2;
        cp = c & 0x0F;
    } else if ((c & 0xF8) == 0xF0) {
        extra = 3;
        cp = c & 0x07;
    } else {
        ++i;
        return 0xFFFD;
    }
    if (i + extra >= len) {
        i = len;
        return 0xFFFD;
    }
    for (int k = 1; k <= extra; ++k) {
        const unsigned char b = (unsigned char)text[i + k];
        if ((b & 0xC0) != 0x80) {
            ++i;
            return 0xFFFD;
        }
        cp = (cp << 6) | (b & 0x3F);
    }
    i += extra + 1;
    return cp;
}

uint32_t toUpper(uint32_t cp) {
    if (cp >= 'a' && cp <= 'z') return cp - 32;
    if (cp < 0xB5) return cp;
    if (cp == 0xB5) return 0x39C;
    if ((cp >= 0xE0 && cp <= 0xFE && cp != 0xF7)) return cp - 32;
    if (cp == 0xFF) return 0x178;
    if ((cp >= 0x100 && cp <= 0x137) || (cp >= 0x14A && cp <= 0x177)) return cp & ~1u;
    if ((cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17E)) return (cp & 1) ? cp : cp - 1;
    if (cp == 0x3C2) return 0x3A3;
    if (cp >= 0x3B1 && cp <= 0x3C9) return cp - 32;
    if (cp >= 0x430 && cp <= 0x44F) return cp - 32;
    if (cp >= 0x450 && cp <= 0x45F) return cp - 80;
    return cp;
}

uint32_t toLower(uint32_t cp) {
    if (cp >= 'A' && cp <= 'Z') return cp + 32;
    if (cp < 0xC0) return cp;
    if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) return cp + 32;
    if (cp == 0x178) return 0xFF;
    if ((cp >= 0x100 && cp <= 0x137) || (cp >= 0x14A && cp <= 0x177)) return cp | 1u;
    if ((cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17E)) return (cp & 1) ? cp + 1 : cp;
    if (cp >= 0x391 && cp <= 0x3A9 && cp != 0x3A2) return cp + 32;
    if (cp >= 0x410 && cp <= 0x42F) return cp + 32;
    if (cp >= 0x400 && cp <= 0x40F) return cp + 80;
    return cp;
}

std::string decodeEntity(const std::string& entity) {
    std::string out;
    if (entity.size() > 1 && entity[0] == '#') {
        const bool hex = entity[1] == 'x' || entity[1] == 'X';
        const char* digits = entity.c_str() + (hex ? 2 : 1);
        if (!*digits) return out;
        char* end = nullptr;
        unsigned long cp = strtoul(digits, &end, hex ? 16 : 10);
        if (!end || *end || cp == 0) return out;
        if (cp >= 0x80 && cp <= 0x9F) cp = kCp1252[cp - 0x80];
        appendUtf8(out, (uint32_t)cp);
        return out;
    }
    size_t lo = 0, hi = sizeof(kEntities) / sizeof(kEntities[0]);
    while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        const int cmp = strcmp(kEntities[mid].name, entity.c_str());
        if (cmp == 0) {
            appendUtf8(out, kEntities[mid].cp);
            return out;
        }
        if (cmp < 0) lo = mid + 1;
        else hi = mid;
    }
    return out;
}

std::string resolveHref(const std::string& fromFile, const std::string& href) {
    std::string h = href;
    while (!h.empty() && isSpace(h.front())) h.erase(h.begin());
    while (!h.empty() && isSpace(h.back())) h.pop_back();
    if (h.empty()) return "";
    // Anything with a scheme (http:, mailto:, data:...) is external.
    const size_t colon = h.find(':');
    if (colon != std::string::npos && h.find_first_of("/?#") > colon) return "";
    const size_t hash = h.find('#');
    const std::string fragment = hash == std::string::npos ? "" : "#" + percentDecode(h.substr(hash + 1));
    std::string relative = percentDecode(h.substr(0, std::min(hash, h.find('?'))));
    std::string combined;
    if (relative.empty()) {
        combined = fromFile;
    } else if (relative[0] == '/') {
        combined = relative.substr(1);
    } else {
        const size_t slash = fromFile.find_last_of('/');
        combined = (slash == std::string::npos ? "" : fromFile.substr(0, slash + 1)) + relative;
    }
    std::vector<std::string> parts;
    size_t p = 0;
    while (p <= combined.size()) {
        size_t next = combined.find('/', p);
        if (next == std::string::npos) next = combined.size();
        const std::string part = combined.substr(p, next - p);
        if (part == "..") {
            if (!parts.empty()) parts.pop_back();
        } else if (!part.empty() && part != ".") {
            parts.push_back(part);
        }
        p = next + 1;
    }
    std::string result;
    for (const std::string& part : parts) {
        if (!result.empty()) result += '/';
        result += part;
    }
    return result + fragment;
}

void Document::clear() {
    runs.clear();
    blocks.clear();
    links.clear();
    images.clear();
    anchors.clear();
    hiddenText.clear();
}

int Document::runAt(size_t offset) const {
    int lo = 0, hi = (int)runs.size() - 1, best = -1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (runs[mid].offset <= offset) {
            best = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return best;
}

int Document::blockAt(size_t offset) const {
    int lo = 0, hi = (int)blocks.size() - 1, best = -1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (blocks[mid].offset <= offset) {
            best = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return best;
}

const Anchor* Document::findAnchor(const std::string& id) const {
    for (const Anchor& a : anchors) {
        if (a.id == id) return &a;
    }
    return nullptr;
}

std::string convertXhtml(const char* html, size_t len, const ConvertOptions& options, Document& doc) {
    if (!html) {
        doc.clear();
        return "";
    }
    Converter converter(options, doc);
    return converter.run(html, len);
}

} // namespace Rich
