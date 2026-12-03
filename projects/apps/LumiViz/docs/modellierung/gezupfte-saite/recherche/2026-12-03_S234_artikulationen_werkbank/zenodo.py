"""Liest Zenodo-Datensätze über die API, legt das JSON unter abrufe/ ab und gibt die Felder aus.

Aufruf: python zenodo.py <record-id> [<record-id> ...]
"""
import hashlib
import html
import json
import re
import sys
import urllib.request
from datetime import datetime
from pathlib import Path

ABRUFE = Path(__file__).resolve().parent / "abrufe"
ABRUFE.mkdir(exist_ok=True)

for rid in sys.argv[1:]:
    url = f"https://zenodo.org/api/records/{rid}"
    ziel = ABRUFE / f"zenodo_{rid}.json"
    if ziel.exists():
        daten = ziel.read_bytes()
    else:
        req = urllib.request.Request(url, headers={"User-Agent": "research-client", "Accept": "application/json"})
        with urllib.request.urlopen(req, timeout=60) as r:
            daten = r.read()
        ziel.write_bytes(daten)
        with (ABRUFE / "INDEX.md").open("a", encoding="utf-8") as f:
            f.write(f"| {ziel.name} | {url} | {datetime.now().isoformat(timespec='seconds')} | {len(daten)} | "
                    f"{hashlib.sha256(daten).hexdigest()} |\n")
    d = json.loads(daten)
    md = d.get("metadata", {})
    print("=" * 70)
    print("Record", rid, "| DOI", d.get("doi"), "|", md.get("publication_date"))
    print("Titel:", md.get("title"))
    print("Autoren:", "; ".join(c.get("name", "") for c in md.get("creators", [])))
    print("Lizenz:", md.get("license"))
    print("Zugang:", md.get("access_right"))
    files = d.get("files", [])
    gesamt = sum(f.get("size", 0) for f in files)
    print(f"Dateien: {len(files)}, gesamt {gesamt/1e9:.2f} GB")
    for f in files[:12]:
        print("  ", f.get("key"), f"{f.get('size', 0)/1e6:.1f} MB")
    beschr = re.sub(r"<[^>]+>", " ", md.get("description", ""))
    beschr = re.sub(r"\s+", " ", html.unescape(beschr))
    print("Beschreibung:", beschr[:2500])
