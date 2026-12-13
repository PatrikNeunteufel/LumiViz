"""Laedt Quellen roh nach abrufe/ und fuehrt abrufe/INDEX.md (Datei, URL, Zeit, Groesse, SHA-256).
Aufruf: python lade.py <name> <url> [<name> <url> ...]"""
import hashlib, os, sys, datetime, urllib.request

HIER = os.path.dirname(os.path.abspath(__file__))
ZIEL = os.path.join(HIER, "abrufe")
os.makedirs(ZIEL, exist_ok=True)
INDEX = os.path.join(ZIEL, "INDEX.md")
GRENZE = 20 * 1024 * 1024
UA = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120 Safari/537.36"

if not os.path.exists(INDEX):
    with open(INDEX, "w", encoding="utf-8") as f:
        f.write("# Abrufe des Laufs 43 (vom Lauf selbst, mit lade.py)\n\n| Datei | URL | Abrufzeit | Bytes | SHA-256 |\n|---|---|---|---|---|\n")

args = sys.argv[1:]
for name, url in zip(args[0::2], args[1::2]):
    zeit = datetime.datetime.now().strftime("%Y-%m-%d %H:%M")
    try:
        req = urllib.request.Request(url, headers={"User-Agent": UA, "Accept": "*/*"})
        with urllib.request.urlopen(req, timeout=60) as r:
            daten = r.read(GRENZE + 1)
            typ = r.headers.get("Content-Type", "")
    except Exception as e:
        print(f"FEHLER {name}: {e}")
        continue
    if len(daten) > GRENZE:
        print(f"ZU GROSS {name}: > 20 MB, nicht abgelegt")
        continue
    pfad = os.path.join(ZIEL, name)
    with open(pfad, "wb") as f:
        f.write(daten)
    h = hashlib.sha256(daten).hexdigest()
    with open(INDEX, "a", encoding="utf-8") as f:
        f.write(f"| `{name}` | {url} | {zeit} | {len(daten)} | `{h}` |\n")
    print(f"OK {name}: {len(daten)} Bytes, {typ}, {daten[:5]!r}")
