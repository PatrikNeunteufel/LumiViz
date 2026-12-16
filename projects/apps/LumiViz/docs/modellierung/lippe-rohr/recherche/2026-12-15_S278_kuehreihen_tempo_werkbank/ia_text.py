"""Lädt die OCR-Textdatei (_djvu.txt) von Internet-Archive-Einträgen nach abrufe/ und sucht Begriffe darin.
Aufruf: python ia_text.py <identifier> [<identifier> ...]"""
import json
import pathlib
import re
import sys
import urllib.request

ZIEL = pathlib.Path(__file__).parent / "abrufe"
MUSTER = re.compile(r"Loba|W[äa]nder|M\.\s?M\.|Metronom|Mälzel|Kuhrei|Kühre|langsam|Tempo|getragen|Andante|Adagio|Moderato|Allegr", re.I)


def holen(url):
    with urllib.request.urlopen(url, timeout=60) as r:
        return r.read()


for ident in sys.argv[1:]:
    try:
        meta = json.loads(holen(f"https://archive.org/metadata/{ident}"))
        txt = [f["name"] for f in meta.get("files", []) if f["name"].endswith("_djvu.txt")]
        if not txt:
            print(ident, "kein _djvu.txt")
            continue
        daten = holen(f"https://archive.org/download/{ident}/{txt[0]}")
        datei = ZIEL / f"IA_{ident}_djvu.txt"
        datei.write_bytes(daten)
        print(f"== {ident} -> {datei.name} ({len(daten)} B)")
        for nr, zeile in enumerate(daten.decode("utf-8", "replace").splitlines(), 1):
            if MUSTER.search(zeile):
                print(f"  {nr}: {zeile.strip()[:120]}")
    except Exception as e:  # Lauf soll je Eintrag weitermachen
        print(ident, "Fehler:", e)
