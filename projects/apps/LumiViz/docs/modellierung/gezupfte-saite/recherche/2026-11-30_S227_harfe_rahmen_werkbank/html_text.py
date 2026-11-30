"""Text aus einer abgelegten HTML-Datei: Tags, Skripte und Stile entfernen; optional nur Absaetze mit Begriffen.

Aufruf: python html_text.py <datei.html> [begriff ...] [--max N]
"""
import html
import re
import sys

args = sys.argv[1:]
maxlen = 20000
if "--max" in args:
    i = args.index("--max")
    maxlen = int(args[i + 1])
    del args[i:i + 2]
pfad, begriffe = args[0], [b.lower() for b in args[1:]]
roh = open(pfad, encoding="utf-8", errors="replace").read()
roh = re.sub(r"(?is)<(script|style|noscript)[^>]*>.*?</\1>", " ", roh)
roh = re.sub(r"(?i)<br\s*/?>|</p>|</h\d>|</li>|</div>|</tr>", "\n", roh)
text = html.unescape(re.sub(r"<[^>]+>", " ", roh))
zeilen = [re.sub(r"[ \t]+", " ", z).strip() for z in text.split("\n")]
zeilen = [z for z in zeilen if z]
if begriffe:
    zeilen = [z for z in zeilen if any(b in z.lower() for b in begriffe)]
print("\n".join(zeilen)[:maxlen])
