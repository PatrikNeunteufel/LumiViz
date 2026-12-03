"""pdftotext je PDF nach txt/<name>.txt, jede Seite mit Marke '=== PDF-Seite n ==='.

Aufruf: python zu_text.py <pdf> [<pdf> ...]
"""
import subprocess
import sys
from pathlib import Path

ZIEL = Path(__file__).resolve().parent / "txt"
ZIEL.mkdir(exist_ok=True)

for pdf in sys.argv[1:]:
    p = Path(pdf)
    aus = ZIEL / (p.stem + ".txt")
    if aus.exists():
        print("schon da:", aus.name)
        continue
    r = subprocess.run(["pdftotext", "-layout", "-enc", "UTF-8", str(p), "-"],
                       capture_output=True)
    text = r.stdout.decode("utf-8", errors="replace")
    seiten = text.split("\f")
    with aus.open("w", encoding="utf-8") as f:
        for i, s in enumerate(seiten, 1):
            f.write(f"\n=== PDF-Seite {i} ===\n{s}")
    print(aus.name, len(seiten), "Seiten")
