"""Groesse, Aenderungszeit und SHA-256 aller Dateien unter abrufe/ (ausser INDEX.md) als Markdown-Tabellenzeilen."""
import datetime
import hashlib
import pathlib

ordner = pathlib.Path(__file__).resolve().parent / "abrufe"
for p in sorted(ordner.iterdir()):
    if p.name == "INDEX.md" or not p.is_file():
        continue
    h = hashlib.sha256(p.read_bytes()).hexdigest()
    t = datetime.datetime.fromtimestamp(p.stat().st_mtime).strftime("%Y-%m-%d %H:%M")
    print(f"| `{p.name}` | {p.stat().st_size} | {t} | `{h}` |")
