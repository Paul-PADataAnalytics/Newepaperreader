#!/usr/bin/env python3
"""Generate the Rich Feature Test EPUB for simulator and device testing."""

import argparse
import io
import zipfile
from pathlib import Path

from PIL import Image, ImageDraw


CSS = """
body { font-family: serif; }
p { text-indent: 1.5em; margin: 0; text-align: justify; }
p.noindent { text-indent: 0; }
.chapter-title { text-align: center; font-size: 1.5em; font-weight: bold; margin: 1em 0; page-break-before: always; }
.sc { font-variant: small-caps; }
.center { text-align: center; text-indent: 0; }
.right { text-align: right; }
div.poem p { margin-left: 2em; text-indent: 0; text-align: left; font-style: italic; }
.hidden { display: none; }
"""

PARAGRAPH = (
    "It was the best of times, it was the worst of times, it was the age of wisdom, it was the age of "
    "foolishness, it was the epoch of belief, it was the incredulity of the season of Light. "
)

CHAPTER_ONE = f"""
<h1 class="chapter-title" id="c1">Chapter One</h1>
<p class="noindent"><span class="sc">The opening line</span> of this book has <i>italic</i>, <b>bold</b>, <b><i>bold italic</i></b>,
<u>underlined</u> and <s>struck</s> words, H<sub>2</sub>O and E=mc<sup>2</sup>, caf&#233; &amp; na&#239;ve &#8230; &#8220;quotes&#8221; &#8212; dashes &#8211; and &#x2122;.
A footnote marker<a epub:type="noteref" href="#fn1">1</a> and an endnote<a href="notes.xhtml#en1"><sup>2</sup></a>.</p>
<p>{PARAGRAPH}{PARAGRAPH}</p>
<p>Here is an <a href="chapter2.xhtml#sec2">internal link to section two</a>. Soft&#173;hyphen&#173;ated extra&#173;ordinarily long com&#173;pound words.<span class="hidden">HIDDEN TEXT</span></p>
<aside epub:type="footnote" id="fn1"><p>This is the footnote text, shown in a pop-up rather than in the page.</p></aside>
<h2>A list and a quote</h2>
<ul><li>First bullet item</li><li>Second bullet, long enough to wrap onto a second line so the hanging indent shows.</li>
<li>Nested:<ul><li>inner item</li></ul></li></ul>
<ol><li>Numbered one</li><li>Numbered two</li></ol>
<blockquote><p class="noindent">A block quotation is indented on both sides and set apart from the text around it.</p></blockquote>
<hr/>
<div class="poem"><p>The quiet trail is long and steep,</p><p>And still I have a pace to keep.</p></div>
<p class="center">* * *</p>
<p class="right">&#8212; Right aligned signature</p>
<table><tr><th>Name</th><th>Value</th></tr><tr><td>Alpha</td><td>1</td></tr></table>
<p class="center"><img src="../images/art.png" alt="A transparent PNG"/></p>
<p>{PARAGRAPH}</p>
<pre>  preformatted   text
    keeps   its spaces</pre>
"""

CHAPTER_TWO = f"""
<h1 class="chapter-title">Chapter Two</h1>
<p class="noindent">{PARAGRAPH}</p>
<div><img src="../images/full.jpg" alt="A full page picture"/></div>
<h2 id="sec2">Section Two</h2>
<p class="noindent">The link landed here. {PARAGRAPH}</p>
<p class="noindent"><a href="popup.xhtml">Open the answer page</a></p>
"""

NOTES = """
<h1 class="chapter-title">Notes</h1>
<p id="en1">2. This is an endnote in another file.</p>
"""

CONTENTS = """
<nav epub:type="toc" id="toc">
<h1>Contents</h1>
<ol>
  <li><a href="chapter1.xhtml">Chapter One</a></li>
  <li><a href="chapter2.xhtml">Chapter Two</a>
    <ol><li><a href="chapter2.xhtml#sec2">Section Two</a></li></ol>
  </li>
  <li><a href="notes.xhtml">Notes</a></li>
</ol>
</nav>
"""

OPF = """<?xml version="1.0" encoding="utf-8"?>
<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="id">
  <metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
    <dc:identifier id="id">urn:uuid:f2f73e5a-8559-4ca4-be8a-df4e74039afb</dc:identifier>
    <dc:title>Rich Feature Test</dc:title>
    <dc:creator>Test Author</dc:creator>
    <dc:language>en</dc:language>
    <meta property="dcterms:modified">2026-01-01T00:00:00Z</meta>
  </metadata>
  <manifest>
    <item id="nav" href="text/nav.xhtml" media-type="application/xhtml+xml" properties="nav"/>
    <item id="css" href="css/style.css" media-type="text/css"/>
    <item id="c1" href="text/chapter1.xhtml" media-type="application/xhtml+xml"/>
    <item id="popup" href="text/popup.xhtml" media-type="application/xhtml+xml"/>
    <item id="c2" href="text/chapter2.xhtml" media-type="application/xhtml+xml"/>
    <item id="notes" href="text/notes.xhtml" media-type="application/xhtml+xml"/>
    <item id="art" href="images/art.png" media-type="image/png"/>
    <item id="full" href="images/full.jpg" media-type="image/jpeg"/>
  </manifest>
  <spine>
    <itemref idref="c1"/>
    <itemref idref="popup" linear="no"/>
    <itemref idref="c2"/>
    <itemref idref="notes"/>
  </spine>
</package>
"""

CONTAINER = """<?xml version="1.0" encoding="utf-8"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
  <rootfiles>
    <rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/>
  </rootfiles>
</container>
"""


def page(title, body):
    return f"""<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE html>
<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops" lang="en" xml:lang="en">
<head><title>{title}</title><link rel="stylesheet" href="../css/style.css"/></head>
<body>{body}</body>
</html>
"""


def image_bytes():
    png = Image.new("LA", (300, 200), (0, 0))
    draw = ImageDraw.Draw(png)
    draw.ellipse((20, 20, 280, 180), fill=(40, 255))
    draw.text((110, 90), "PNG", fill=(255, 255))
    png_data = io.BytesIO()
    png.save(png_data, "PNG")

    jpg = Image.new("RGB", (800, 1100), (230, 230, 230))
    draw = ImageDraw.Draw(jpg)
    for i in range(0, 800, 40):
        draw.line((i, 0, 800 - i, 1100), fill=(i // 4, 80, 160), width=6)
    jpg_data = io.BytesIO()
    jpg.save(jpg_data, "JPEG", quality=80)
    return png_data.getvalue(), jpg_data.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "output", type=Path, nargs="?",
        default=Path(__file__).resolve().parents[1] / "tests/fixtures/rich-feature-test.epub",
    )
    args = parser.parse_args()
    png, jpg = image_bytes()
    files = (
        ("META-INF/container.xml", CONTAINER),
        ("OEBPS/content.opf", OPF),
        ("OEBPS/css/style.css", CSS),
        ("OEBPS/text/nav.xhtml", page("Contents", CONTENTS)),
        ("OEBPS/text/chapter1.xhtml", page("Chapter One", CHAPTER_ONE)),
        ("OEBPS/text/popup.xhtml", page("Answers", "<p>Non-linear page.</p>")),
        ("OEBPS/text/chapter2.xhtml", page("Chapter Two", CHAPTER_TWO)),
        ("OEBPS/text/notes.xhtml", page("Notes", NOTES)),
    )
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.output, "w") as epub:
        epub.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip")
        for name, content in files:
            epub.writestr(zipfile.ZipInfo(name), content, zipfile.ZIP_DEFLATED)
        epub.writestr(zipfile.ZipInfo("OEBPS/images/art.png"), png)
        epub.writestr(zipfile.ZipInfo("OEBPS/images/full.jpg"), jpg)


if __name__ == "__main__":
    main()
