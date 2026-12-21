// Host-side checks for the EPUB chapter converter (XHTML + CSS -> styled
// text) in src/reader/RichText.cpp and src/reader/RichStyle.cpp.
//
//   g++ -std=c++11 -O1 -g -Iinclude -Isrc/reader -o test_rich_text
//       tools/test_rich_text.cpp src/reader/RichText.cpp src/reader/RichStyle.cpp && ./test_rich_text
// (one command line). Exits non-zero if a check fails.

#include "reader/RichText.h"
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

using namespace Rich;

static int failures = 0;
#define CHECK(cond, ...)                                     \
    do {                                                     \
        if (!(cond)) {                                       \
            ++failures;                                      \
            printf("FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); \
            printf(__VA_ARGS__);                             \
            printf("\n");                                    \
        }                                                    \
    } while (0)

static std::map<std::string, std::string> s_files;

static std::string convert(const std::string& html, Document& doc, const std::string& path = "OEBPS/ch1.xhtml") {
    ConvertOptions opt;
    opt.chapterPath = path;
    opt.loadFile = [](const std::string& p, std::string& out) {
        auto it = s_files.find(p);
        if (it == s_files.end()) return false;
        out = it->second;
        return true;
    };
    return convertXhtml(html.data(), html.size(), opt, doc);
}

static std::string wrap(const std::string& body, const std::string& head = "") {
    return "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<!DOCTYPE html>\n"
           "<html xmlns=\"http://www.w3.org/1999/xhtml\" xmlns:epub=\"http://www.idpf.org/2007/ops\">"
           "<head><title>Chapter Title</title>" + head + "</head><body>" + body + "</body></html>";
}

static const Run& runAt(const Document& doc, const std::string& text, const char* needle) {
    const size_t at = text.find(needle);
    static Run none;
    if (at == std::string::npos) return none;
    return doc.runs[doc.runAt(at)];
}

static const Block* blockAt(const Document& doc, const std::string& text, const char* needle) {
    const size_t at = text.find(needle);
    if (at == std::string::npos) return nullptr;
    const int b = doc.blockAt(at);
    return b < 0 ? nullptr : &doc.blocks[b];
}

static void testText() {
    Document doc;
    std::string t = convert(wrap("<style>p{color:red}</style><script>var x = '<p>';</script>"
                                 "<p>Caf&eacute; &hellip; &#233;&#x2014;&#8220;q&#8221; &amp; &lt;b&gt; &#150;</p>"
                                 "<!-- a > comment --><p><![CDATA[1 < 2]]></p>"),
                            doc);
    CHECK(t.find("Chapter Title") == std::string::npos, "head title leaked: %s", t.c_str());
    CHECK(t.find("color") == std::string::npos && t.find("var x") == std::string::npos, "style/script leaked: %s", t.c_str());
    CHECK(t.find("Caf\xC3\xA9 \xE2\x80\xA6 \xC3\xA9\xE2\x80\x94\xE2\x80\x9Cq\xE2\x80\x9D & <b> \xE2\x80\x93") == 0,
          "entities: %s", t.c_str());
    CHECK(t.find("comment") == std::string::npos, "comment leaked: %s", t.c_str());
    CHECK(t.find("\n1 < 2") != std::string::npos, "cdata: %s", t.c_str());

    t = convert(wrap("<p>  one\n   two  <i> three </i>four </p>\n\n<p>five</p>"), doc);
    CHECK(t == "one two three four\nfive", "whitespace: [%s]", t.c_str());
    CHECK(doc.blocks.size() == 2 && doc.blocks[1].offset == t.find("five"), "blocks: %zu", doc.blocks.size());

    t = convert(wrap("<p>a<br/>b<br/></p><p>c<br/><br/></p><p>d</p>"), doc);
    CHECK(t == "a\nb\nc\n\nd", "br: [%s]", t.c_str());
    CHECK(doc.blocks.size() == 3, "br blocks: %zu", doc.blocks.size());

    t = convert(wrap("<pre>\nline 1\n  indented\tx</pre>"), doc);
    CHECK(t == "line 1\n  indented    x", "pre: [%s]", t.c_str());
    CHECK(!doc.blocks.empty() && (doc.blocks[0].flags & BLOCK_PRE), "pre flag");

    // UTF-16 with BOM.
    const char utf16[] = "\xFF\xFE<\0p\0>\0\xE9\0<\0/\0p\0>\0";
    t = convertXhtml(utf16, sizeof(utf16) - 1, ConvertOptions(), doc);
    CHECK(t == "\xC3\xA9", "utf16: [%s]", t.c_str());
}

static void testStyles() {
    Document doc;
    std::string t = convert(wrap("<h1>Title</h1><p>plain <em>it</em> <strong>bo <i>bi</i></strong> "
                                 "x<sup>2</sup> <span class=\"sc\">Caps</span> <u>u</u></p>",
                                 "<style>.sc{font-variant:small-caps}</style>"),
                            doc);
    CHECK(runAt(doc, t, "Title").flags & STYLE_BOLD, "h1 bold");
    CHECK(runAt(doc, t, "Title").size > SIZE_NORMAL, "h1 size %d", runAt(doc, t, "Title").size);
    CHECK(blockAt(doc, t, "Title") && (blockAt(doc, t, "Title")->flags & BLOCK_KEEP_WITH_NEXT), "keep with next");
    CHECK(runAt(doc, t, "plain").flags == 0 && runAt(doc, t, "plain").size == SIZE_NORMAL, "plain");
    CHECK(runAt(doc, t, "it bo").flags == STYLE_ITALIC, "italic");
    CHECK(runAt(doc, t, "bo").flags == STYLE_BOLD, "bold");
    CHECK(runAt(doc, t, "bi").flags == (STYLE_BOLD | STYLE_ITALIC), "bold italic");
    CHECK(runAt(doc, t, "2").flags & STYLE_SUPER, "sup");
    CHECK(runAt(doc, t, "Caps").flags & STYLE_SMALL_CAPS, "small caps");
    CHECK(runAt(doc, t, "u").flags & STYLE_UNDERLINE, "underline");
    const size_t beforeU = t.rfind(" u");
    CHECK(beforeU != std::string::npos && !(doc.runs[doc.runAt(beforeU)].flags & STYLE_UNDERLINE),
          "the space before an underlined word is not underlined");

    s_files["OEBPS/css/base.css"] = "p { margin: 0 }";
    s_files["OEBPS/css/book.css"] =
        "@import url(\"base.css\");\n/* comment */\n"
        "p { text-indent: 1.5em; text-align: justify }\n"
        "p.first, .noindent { text-indent: 0 }\n"
        "div.poem p { margin-left: 2em; text-align: left }\n"
        ".chapter-title { font-size: 150%; font-weight: bold; text-align: center; page-break-before: always }\n"
        "span.hide { display: none }\n"
        "@media amzn-kf8 { p { text-indent: 9em } }\n"
        "@font-face { font-family: x; src: url(x.ttf) }\n"
        ".up { text-transform: uppercase }\n"
        "@media screen { body { margin-left: 10%; margin-right: 10% } }\n";
    t = convert(wrap("<p class=\"chapter-title\">One</p><p class=\"first\">First para</p><p>Second</p>"
                     "<div class=\"poem\"><p>Verse</p></div><p>Gone<span class=\"hide\">HIDDEN</span>"
                     " <span class=\"up\">loud \xC3\xA9</span></p><p style=\"text-align:right;font-style:italic\">Sig</p>",
                     "<link rel=\"stylesheet\" type=\"text/css\" href=\"css/book.css\"/>"),
                doc);
    const Block* title = blockAt(doc, t, "One");
    CHECK(title && title->align == Align::CENTER && (title->flags & BLOCK_PAGE_BREAK_BEFORE), "chapter title block");
    CHECK(runAt(doc, t, "One").size == 24 && (runAt(doc, t, "One").flags & STYLE_BOLD), "chapter title run %d", runAt(doc, t, "One").size);
    const Block* first = blockAt(doc, t, "First");
    CHECK(first && first->firstIndent == 0 && first->align == Align::JUSTIFY && first->spaceBefore == 0, "first para");
    CHECK(first && first->indentLeft == 0 && first->indentRight == 0, "body margins are ignored");
    const Block* second = blockAt(doc, t, "Second");
    CHECK(second && second->firstIndent == 24, "indent %d", second ? second->firstIndent : -1);
    const Block* verse = blockAt(doc, t, "Verse");
    CHECK(verse && verse->indentLeft == 32 && verse->align == Align::LEFT, "descendant rule");
    CHECK(t.find("HIDDEN") == std::string::npos, "display none: %s", t.c_str());
    CHECK(t.find("LOUD \xC3\x89") != std::string::npos, "uppercase: %s", t.c_str());
    const Block* sig = blockAt(doc, t, "Sig");
    CHECK(sig && sig->align == Align::RIGHT && runAt(doc, t, "Sig").flags == STYLE_ITALIC, "inline style");
}

static void testStructure() {
    Document doc;
    std::string t = convert(wrap("<ul><li>apple</li><li>pear<ul><li>inner</li></ul></li></ul>"
                                 "<ol start=\"3\"><li>three</li><li><p>four</p></li></ol>"
                                 "<ol style=\"list-style-type:upper-roman\"><li>I one</li></ol>"
                                 "<blockquote><p>quoted</p></blockquote><hr/>"
                                 "<table><tr><th>H1</th><th>H2</th></tr><tr><td>a</td><td>b</td></tr></table>"
                                 "<dl><dt>term</dt><dd>def</dd></dl><p><q>hi</q></p>"),
                            doc);
    CHECK(t.find("\xE2\x80\xA2 apple") == 0, "bullet: %s", t.c_str());
    CHECK(t.find("\xE2\x80\x93 inner") != std::string::npos, "nested marker: %s", t.c_str());
    CHECK(t.find("3. three\n4. four") != std::string::npos, "ordered: %s", t.c_str());
    CHECK(t.find("I. I one") != std::string::npos, "roman: %s", t.c_str());
    const Block* apple = blockAt(doc, t, "\xE2\x80\xA2 apple");
    CHECK(apple && apple->markerLen == 4 && apple->indentLeft > 0, "marker len");
    const Block* inner = blockAt(doc, t, "inner");
    CHECK(inner && apple && inner->indentLeft > apple->indentLeft, "nested indent");
    const Block* quoted = blockAt(doc, t, "quoted");
    CHECK(quoted && quoted->indentLeft == 24 && quoted->indentRight == 24, "blockquote");
    bool rule = false;
    for (const Block& b : doc.blocks) rule |= b.kind == BlockKind::RULE;
    CHECK(rule, "hr");
    CHECK(t.find("H1 | H2\na | b") != std::string::npos, "table: %s", t.c_str());
    CHECK(runAt(doc, t, "H1").flags & STYLE_BOLD, "th bold");
    const Block* dd = blockAt(doc, t, "def");
    CHECK(dd && dd->indentLeft > 0 && (runAt(doc, t, "term").flags & STYLE_BOLD), "dl");
    CHECK(t.find("\xE2\x80\x9Chi\xE2\x80\x9D") != std::string::npos, "q");
}

static void testImagesAndLinks() {
    Document doc;
    std::string t = convert(wrap("<p>Before <img src=\"../images/pic%201.jpg\" alt=\"A pic\"/> after</p>"
                                 "<div><svg xmlns:xlink=\"http://www.w3.org/1999/xlink\"><image xlink:href=\"../images/full.png\"/>"
                                 "<text>svg text</text></svg></div>"
                                 "<img src=\"http://example.com/x.png\" alt=\"remote\"/><img src=\"px.gif\" width=\"1\" height=\"1\"/>"
                                 "<p id=\"p1\">See <a href=\"ch2.xhtml#sec\">section</a>, a note<a epub:type=\"noteref\" href=\"#fn1\">1</a>"
                                 " and <a href=\"#fn2\"><sup>2</sup></a> and <a href=\"https://example.com\">web</a>.</p>"
                                 "<aside epub:type=\"footnote\" id=\"fn1\"><p>The note text.</p></aside>"
                                 "<p id=\"fn2\">2. Visible note.</p><p>end<a id=\"tail\"/></p>"),
                            doc, "OEBPS/text/ch1.xhtml");
    CHECK(doc.images.size() == 2, "images: %zu", doc.images.size());
    if (doc.images.size() == 2) {
        CHECK(doc.images[0].path == "OEBPS/images/pic 1.jpg" && doc.images[0].alt == "A pic", "img path %s", doc.images[0].path.c_str());
        CHECK(doc.images[1].path == "OEBPS/images/full.png", "svg image %s", doc.images[1].path.c_str());
    }
    CHECK(t.find("Before\n\xEF\xBF\xBC\nafter") == 0, "image block: [%s]", t.c_str());
    CHECK(t.find("svg text") == std::string::npos, "svg text: %s", t.c_str());
    CHECK(t.find("remote") != std::string::npos, "remote alt: %s", t.c_str());
    int imageBlocks = 0;
    for (const Block& b : doc.blocks) imageBlocks += b.kind == BlockKind::IMAGE;
    CHECK(imageBlocks == 2, "image blocks %d", imageBlocks);

    CHECK(doc.links.size() == 3, "links: %zu", doc.links.size());
    if (doc.links.size() == 3) {
        CHECK(doc.links[0].target == "OEBPS/text/ch2.xhtml#sec" && !doc.links[0].noteRef, "link0 %s", doc.links[0].target.c_str());
        CHECK(doc.links[1].target == "OEBPS/text/ch1.xhtml#fn1" && doc.links[1].noteRef, "link1 %s", doc.links[1].target.c_str());
        CHECK(doc.links[2].noteRef, "sup link is a note ref");
    }
    CHECK(runAt(doc, t, "section").link == 0 && runAt(doc, t, "web").link == -1, "link runs");
    CHECK(t.find("The note text") == std::string::npos, "aside hidden: %s", t.c_str());
    const Anchor* fn1 = doc.findAnchor("fn1");
    CHECK(fn1 && fn1->hidden && fn1->note &&
          doc.hiddenText.substr(fn1->start, fn1->end - fn1->start) == "The note text.", "hidden note [%s]", doc.hiddenText.c_str());
    const Anchor* fn2 = doc.findAnchor("fn2");
    CHECK(fn2 && !fn2->hidden && t.substr(fn2->start, fn2->end - fn2->start) == "2. Visible note.", "visible note");
    const Anchor* p1 = doc.findAnchor("p1");
    CHECK(p1 && p1->start == t.find("See"), "anchor start at block: %u vs %zu", p1 ? p1->start : 0, t.find("See"));
    const Anchor* tail = doc.findAnchor("tail");
    CHECK(tail && tail->start == t.size(), "empty anchor");
}

static void testHelpers() {
    CHECK(resolveHref("a/b/c.xhtml", "../d.xhtml#x") == "a/d.xhtml#x", "%s", resolveHref("a/b/c.xhtml", "../d.xhtml#x").c_str());
    CHECK(resolveHref("a/c.xhtml", "#top") == "a/c.xhtml#top", "fragment only");
    CHECK(resolveHref("a/c.xhtml", "#caf%C3%A9") == "a/c.xhtml#caf\xc3\xa9", "decoded fragment");
    CHECK(resolveHref("a/c.xhtml", "mailto:x@y") == "", "external");
    CHECK(resolveHref("c.xhtml", "./img/../p.png") == "p.png", "dots");
    CHECK(decodeEntity("eacute") == "\xC3\xA9" && decodeEntity("bogus").empty() && decodeEntity("#x1F600") == "\xF0\x9F\x98\x80",
          "entities");
    CHECK(toUpper(0xE9) == 0xC9 && toLower(0x416) == 0x436 && toUpper('a') == 'A', "case");

    // Converting garbage must not crash or hang.
    const char* garbage[] = {"<", "<p", "<p class=\"x", "&", "&#;", "<!--", "<![CDATA[", "</p></div>", "<a/><b><i></b>x",
                             "<!DOCTYPE [ <!ENTITY x \"y\"> ]><p>ok</p>", "\xC3", "<ul><li>x<li>y</ul>"};
    for (const char* g : garbage) {
        Document doc;
        convert(g, doc);
    }
    Document doc;
    std::string t = convert("<!DOCTYPE html [ <!ENTITY x \"y\"> ]><p>ok</p>", doc);
    CHECK(t == "ok", "doctype subset: [%s]", t.c_str());
}

int main() {
    testText();
    testStyles();
    testStructure();
    testImagesAndLinks();
    testHelpers();
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("All rich text checks passed\n");
    return 0;
}
