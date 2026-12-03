"""Holt eine URL roh, legt sie unter abrufe/<name> ab, ergaenzt abrufe/INDEX.md und
gibt (bei HTML) den Text um Suchbegriffe aus.

Aufruf: python hole.py <url> <dateiname> [begriff ...] [--kontext N] [--alles]
"""
import hashlib
import html as htmlmod
import re
import sys
import urllib.request
from datetime import datetime
from pathlib import Path

HIER = Path(__file__).resolve().parent
ABRUFE = HIER / "abrufe"
ABRUFE.mkdir(exist_ok=True)


def text_aus_html(roh: str) -> str:
    roh = re.sub(r"(?is)<(script|style)[^>]*>.*?</\1>", " ", roh)
    roh = re.sub(r"(?i)<br\s*/?>|</p>|</tr>|</li>|</h\d>|</div>", "\n", roh)
    roh = re.sub(r"(?s)<[^>]+>", " ", roh)
    roh = htmlmod.unescape(roh)
    roh = re.sub(r"[ \t\r\f\v]+", " ", roh)
    roh = re.sub(r"\n\s*\n+", "\n", roh)
    return roh


def main() -> int:
    args = sys.argv[1:]
    kontext = 300
    alles = False
    if "--kontext" in args:
        i = args.index("--kontext")
        kontext = int(args[i + 1])
        del args[i:i + 2]
    if "--alles" in args:
        alles = True
        args.remove("--alles")
    url, name, begriffe = args[0], args[1], args[2:]
    ziel = ABRUFE / name
    if ziel.exists():
        daten = ziel.read_bytes()
        print(f"(schon abgelegt: {ziel.name}, {len(daten)} Bytes)")
    else:
        req = urllib.request.Request(url, headers={
            "User-Agent": "Mozilla/5.0 (Windows NT 10.0; Win64; x64) research-client",
            "Accept": "*/*"})
        with urllib.request.urlopen(req, timeout=60) as r:
            daten = r.read(20 * 1024 * 1024 + 1)
        if len(daten) > 20 * 1024 * 1024:
            print("ZU GROSS (>20 MB), nicht abgelegt")
            return 2
        ziel.write_bytes(daten)
        sha = hashlib.sha256(daten).hexdigest()
        idx = ABRUFE / "INDEX.md"
        if not idx.exists():
            idx.write_text("| Datei | URL | Abrufzeit | Größe (Bytes) | SHA-256 |\n|---|---|---|---|---|\n",
                           encoding="utf-8")
        with idx.open("a", encoding="utf-8") as f:
            f.write(f"| {name} | {url} | {datetime.now().isoformat(timespec='seconds')} | {len(daten)} | {sha} |\n")
        print(f"abgelegt: {ziel} ({len(daten)} Bytes)")
    if daten[:5] == b"%PDF-":
        print("PDF — mit pdf_suche.py weiter")
        return 0
    text = text_aus_html(daten.decode("utf-8", errors="replace"))
    if alles or not begriffe:
        print(text[:20000])
        return 0
    for b in begriffe:
        treffer = [m.start() for m in re.finditer(re.escape(b), text, re.I)]
        print(f"\n=== {b}: {len(treffer)} Treffer")
        letzte = -10**9
        for t in treffer[:8]:
            if t - letzte < kontext:
                continue
            letzte = t
            print("...", text[max(0, t - kontext):t + kontext].replace("\n", " / "), "...")
    return 0


if __name__ == "__main__":
    sys.exit(main())
