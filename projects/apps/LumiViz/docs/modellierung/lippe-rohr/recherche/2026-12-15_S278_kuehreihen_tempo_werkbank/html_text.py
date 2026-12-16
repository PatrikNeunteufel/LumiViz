"""Gibt den sichtbaren Text einer abgelegten HTML-Datei aus, dazu alle Links auf Audiodateien.
Aufruf: python html_text.py <datei.html> [<max_zeichen>]"""
import html
import re
import sys

roh = open(sys.argv[1], encoding="utf-8", errors="replace").read()
grenze = int(sys.argv[2]) if len(sys.argv) > 2 else 4000
for url in sorted(set(re.findall(r"""["']([^"']+\.(?:mp3|ogg|wav|flac|m4a)[^"']*)["']""", roh, re.I))):
    print("AUDIO:", url)
ohne = re.sub(r"(?is)<(script|style)[^>]*>.*?</\1>", " ", roh)
text = html.unescape(re.sub(r"(?s)<[^>]+>", " ", ohne))
text = re.sub(r"\s+", " ", text).strip()
print(text[:grenze])
