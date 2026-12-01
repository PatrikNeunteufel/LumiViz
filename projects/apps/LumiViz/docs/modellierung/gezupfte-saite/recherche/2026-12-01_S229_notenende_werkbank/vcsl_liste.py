"""Listet aus dem Dateibaum der VCSL-Sammlung (GitHub-API, abgelegt unter abrufe/vcsl_tree.json)
die Ordner der gezupften Instrumente und Dateien, deren Name auf Loslassen oder Abdaempfen deutet.
Laedt nichts; liest nur die abgelegte JSON-Datei.

Aufruf: python vcsl_liste.py <vcsl_tree.json>
"""
import json
import re
import sys
from collections import Counter

baum = json.load(open(sys.argv[1], encoding="utf-8"))
print("abgeschnitten:", baum.get("truncated"))
pfade = [(e["path"], e.get("size", 0)) for e in baum["tree"] if e["type"] == "blob"]
muster = re.compile(r"harpsi|cembal|virginal|spinet|harp|guitar|lute|oud|mandol|banjo|ukul|zither|psalter", re.I)
ordner = Counter()
for p, g in pfade:
    if muster.search(p):
        ordner["/".join(p.split("/")[:-1])] += 1
for o, n in sorted(ordner.items()):
    print(f"{n:5d}  {o}")
print("--- Namen mit rel/damp/mute/stacc/stop/short/off/key ---")
hinweis = re.compile(r"rel(ease)?|damp|mute|stacc|stop|short|_off|keyup|key_up|noise", re.I)
for p, g in pfade:
    if muster.search(p) and hinweis.search(p.split("/")[-1]):
        print(f"{g:10d}  {p}")
