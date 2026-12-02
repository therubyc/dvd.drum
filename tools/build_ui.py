#!/usr/bin/env python3
"""Builds plugin/ui/index.html (the plugin's front panel) from plugin/ui/src.

The output is pure ASCII: every other character is written as an HTML entity (in markup) or a
\\uXXXX escape (in the script), so no web view can get the text encoding wrong.
Usage: python3 tools/build_ui.py
"""
import pathlib
import re

root = pathlib.Path(__file__).resolve().parent.parent
src = root / "plugin" / "ui" / "src"


def js_ascii(text):
    return "".join(c if ord(c) < 128 else "\\u%04x" % ord(c) for c in text)


def html_ascii(text):
    return "".join(c if ord(c) < 128 else "&#%d;" % ord(c) for c in text)


shell = (src / "shell.html").read_text(encoding="utf-8")
script = "\n".join((src / f).read_text(encoding="utf-8") for f in ("draw.js", "art.js", "model.js", "app.js"))
before, after = shell.split("/*@@DRAW@@*/\n/*@@APP@@*/")
out = html_ascii(before) + js_ascii(script) + html_ascii(after)
assert re.fullmatch(r"[\x00-\x7f]*", out)
(root / "plugin" / "ui" / "index.html").write_text(out, encoding="ascii")
print("wrote plugin/ui/index.html (%d bytes)" % len(out))
