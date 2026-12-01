"""Laedt eine URL roh nach abrufe/<name>, haengt eine Zeile an abrufe/INDEX.md an.
Aufruf: python holen.py <url> <dateiname>"""
import hashlib
import pathlib
import sys
import time
import urllib.request

ABRUFE = pathlib.Path(__file__).parent / "abrufe"
ABRUFE.mkdir(exist_ok=True)
url, name = sys.argv[1], sys.argv[2]
ziel = ABRUFE / name
req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0 (research client)"})
try:
    with urllib.request.urlopen(req, timeout=60) as r:
        daten = r.read(20 * 1024 * 1024 + 1)
        typ = r.headers.get("Content-Type", "")
        status = r.status
except Exception as e:  # noqa: BLE001
    print("FEHLER", url, e)
    sys.exit(2)
if len(daten) > 20 * 1024 * 1024:
    print("zu gross, nicht abgelegt")
    sys.exit(3)
ziel.write_bytes(daten)
sha = hashlib.sha256(daten).hexdigest()
zeit = time.strftime("%Y-%m-%d %H:%M:%S")
idx = ABRUFE / "INDEX.md"
if not idx.exists():
    idx.write_text("# Abrufe (Lauf 2026-11-30_38)\n\n| Datei | URL | Abrufzeit | Bytes | SHA-256 |\n|---|---|---|---|---|\n", encoding="utf-8")
with idx.open("a", encoding="utf-8") as f:
    f.write(f"| {name} | {url} | {zeit} | {len(daten)} | {sha} |\n")
print(status, typ, len(daten), "->", ziel, "anfang:", daten[:8])
