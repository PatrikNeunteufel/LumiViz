"""Umzug U1 (S182, Aufloesung_IC_Plan.md): fremde Dokumente aus LumiViz und IC nach `…\\cmake\\quellen\\<thema>\\`.

    python tools/sources_move_s182.py kopiere     # kopieren, je Datei SHA-256 pruefen, Liste schreiben
    python tools/sources_move_s182.py loesche     # die Quellen in LumiViz loeschen (nur, wenn das Ziel gleich ist)

`kopiere` schreibt `…\\cmake\\quellen\\UMZUG_S182.tsv` (sha256, Ziel relativ zu `quellen`, Quelle, Vermerk) — die
Grundlage fuer U2 (Links richten). Doppelte (gleiche Bytes) kommen einmal an, die weiteren Quellen stehen mit Vermerk
`doppelt`. Ein Ziel, das schon mit anderem Inhalt existiert, bricht ab. In IC wird nie etwas geloescht (nur lesen bis
zur Archivierung). Namen bleiben, wie sie sind.
"""

import hashlib
import shutil
import sys
from pathlib import Path

C = Path(__file__).resolve().parents[2]
R = C / "LumiViz"
IC = C / "InstrumentsCalculation"
TARGET = C / "quellen"
LIST = TARGET / "UMZUG_S182.tsv"
MOD = R / "projects/apps/LumiViz/docs/modellierung"

FAMILY = {"Klasse 1 - Hammer-Saite": "hammer-saite", "Klasse 2 - Gezupfte Saite": "gezupfte-saite",
          "Klasse 3 - Bogen-Saite": "bogen-saite", "Klasse 7 - Lippe und Rohr": "lippe-rohr",
          "Klasse 8 - Rohrblatt und Rohr": "rohrblatt-rohr"}
IC_DLD = {  # nach dem Titel der ersten Seite (pdftotext, S182)
    "1611.01025v1.pdf": "lippe-rohr",            # Resch et al.: trumpet mouthpiece shank, 3D
    "2207.05395v3.pdf": "lippe-rohr",            # Mattéoli et al.: ghost notes in tubas, euphoniums, saxhorns
    "2506.16220v3.pdf": "rohrblatt-rohr",        # modal parameters, saxophone intonation
    "Ernoult et al. - 2021 - Full waveform inversion for bore reconstruction of.pdf": "rohr",
    "Gabrielli.pdf": "hammer-saite",             # Gabrielli et al.: Clavinet, waveguide (andere Fassung als Klasse 1)
    "Hendrie DA thesis 07.pdf": "lippe-rohr",    # bore reconstruction, brass (IC Klasse 7 quellen.md)
    "oboes_paper_revised_submitted.pdf": "rohrblatt-rohr",
    "real-time-emulation-of-the-clavinet.pdf": "hammer-saite",
}
SHARED = {"Weinzierl": "koerper", "Mores": "gezupfte-saite"}


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def plan():
    """(Quelle, Ziel-Ordner, loeschbar) — loeschbar nur, was in LumiViz liegt."""
    result = []
    for q in sorted(MOD.glob("*/quellen")):
        result += [(p, q.parent.name, True) for p in sorted(q.iterdir()) if p.is_file()]
    for p in sorted((R / "dld").glob("*")):
        result.append((p, "noten/imslp" if p.name.startswith("IMSLP") else "hammer-saite", True))
    result += [(p, "noten/tabs", True) for p in sorted((R / "asset/free_Tabs").glob("*")) if p.is_file()]
    for k, thema in FAMILY.items():
        result += [(p, thema, False) for p in sorted((IC / "klassen" / k / "quellen").glob("*")) if p.is_file() and p.name != "SHA256SUMS"]
    for p in sorted((IC / "gemeinsam/quellen").glob("*")):
        result.append((p, next(t for n, t in SHARED.items() if p.name.startswith(n)), False))
    for p in sorted((IC / "dld").glob("*")):
        result.append((p, IC_DLD.get(p.name), False))  # None: ein Doppel, das schon kommt (geprueft unten)
    return result


def copy():
    arrived = {}  # sha -> Ziel
    rows = ["sha256\tziel\tquelle\tvermerk"]
    for source, thema, _ in plan():
        h = sha(source)
        if h in arrived:
            rows.append(f"{h}\t{arrived[h]}\t{source}\tdoppelt")
            continue
        if thema is None:
            raise SystemExit(f"no assignment and no duplicate: {source}")
        target_path = TARGET / thema / source.name
        if target_path.exists() and sha(target_path) != h:
            raise SystemExit(f"Target exists with different content: {target_path}")
        target_path.parent.mkdir(parents=True, exist_ok=True)
        if not target_path.exists():
            shutil.copy2(source, target_path)
        if sha(target_path) != h:
            raise SystemExit(f"Checksum differs: {target_path}")
        rel = target_path.relative_to(TARGET).as_posix()
        arrived[h] = rel
        rows.append(f"{h}\t{rel}\t{source}\t")
    LIST.write_text("\n".join(rows) + "\n", encoding="utf-8", newline="\n")
    n = sum(1 for z in rows[1:] if not z.endswith("doppelt"))
    print(f"{len(rows) - 1} sources, {n} files arrived, {len(rows) - 1 - n} duplicate; list {LIST}")


def delete_kit():
    rows = LIST.read_text(encoding="utf-8").splitlines()[1:]
    way = 0
    for z in rows:
        h, rel, source, _ = (z.split("\t") + [""])[:4]
        q = Path(source)
        if R not in q.parents or not q.exists():
            continue
        if sha(TARGET / rel) != h or sha(q) != h:
            raise SystemExit(f"not equal, nothing deleted from: {q}")
        q.unlink()
        way += 1
    for empty in list(MOD.glob("*/quellen")) + [R / "dld", R / "asset/free_Tabs"]:
        if empty.is_dir() and not any(empty.iterdir()):
            empty.rmdir()
    print(f"{way} files deleted in LumiViz")


if __name__ == "__main__":
    {"kopiere": copy, "loesche": delete_kit}[sys.argv[1]]()
