"""Index der externen Ablagen (S182): was unter `cmake/samples`, `cmake/quellen` und `cmake/hoerproben` liegt — auf der
Systemplatte und im Archiv auf der Wechselplatte —, auch wenn das Archiv nicht eingesteckt ist.

    python tools/archive_index.py [--archiv <Laufwerk>]     z. B.  --archiv E

Je Ablage zwei Abschnitte: **Systemplatte** (`…\\Visuals_Project\\cmake\\<ablage>`) und **Wechselplatte**
(seit S224 `<Laufwerk>:\\archive\\LumiViz\\samples` und `<Laufwerk>:\\archive\\LumiViz\\quellen`; gesucht werden in
dieser Reihenfolge auch die frueheren Orte `<Laufwerk>:\\samples` und `<Laufwerk>:\\samples\\quellen` (S189) bzw.
`<Laufwerk>:\\quellen`; ohne Angabe wird D: bis Z: gesucht). Ein Ordner `quellen` direkt in der Ablage der Samples ist das
Archiv der Quellen (bis S224) und zaehlt nicht zu den Samples. Ist ein Ort nicht da, bleibt sein Abschnitt aus dem
vorigen Index stehen (mit dem Datum, an dem er geschrieben wurde). Schreibt
`projects/apps/LumiViz/docs/archiv/Index_samples.md`, `Index_quellen.md` und `Index_hoerproben.md`.

Samples: je Quelle (ein Ordner mit `HERKUNFT.md`, sonst die Ordner der ersten Ebene) Zahl und Groesse der Dateien,
Endungen, die erste Ueberschrift und die Zeilen zu Lizenz und Herkunft aus `HERKUNFT.md`/`README.md`. Hoerproben (seit
S263, HP2 a, eine eigene Ablage; vorher `samples\\Hoerproben`): `<gruppe>\\<liste>` (AU3) je Liste mit Zustand —
**abgeschlossen**, wenn eine `abgeschlossen.pass` darin liegt (erst dann darf sie ins Archiv); **bleibt**, wenn eine
`BLEIBT.md` darin liegt (Arbeitsvorlage mit festen Verweisen, nicht verschieben; S275, TI1 a). Quellen: je Datei Name
und Groesse, nach Ordner; eine `NOTIZ.md` im Ordner wird mit ihrer ersten Zeile genannt. Liest nur, schreibt nur die
drei Index-Dateien.
"""

import argparse
import datetime
import re
import string
from collections import Counter
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
CMAKE = REPO.parent
TARGET = REPO / "projects" / "apps" / "LumiViz" / "docs" / "archiv"
COMPANIONS = ("HERKUNFT.md", "README.md", "readme.txt", "Readme.txt")
CHARACTERISTIC = re.compile(r"lizenz|license|licence|herkunft|quelle|source|url|doi|zenodo|cc[- ]by|cc0|public domain", re.I)
WITHOUT = {"README.md"}  # die Beschreibung der Ablage selbst
SOURCES_IN_SAMPLES = "quellen"  # S189 bis S224: das Archiv der Quellen lag unter dem der Samples
# wo eine Ablage auf der Wechselplatte liegt, in dieser Reihenfolge gesucht (S224: unter `archive\LumiViz`)
ARCHIVE = {"samples": ("archive/LumiViz/samples", "samples"),
          "quellen": ("archive/LumiViz/quellen", "samples/" + SOURCES_IN_SAMPLES, "quellen"),
          "hoerproben": ("archive/LumiViz/hoerproben",)}

HEADER = {
    "samples": ["# Index: Samples und Messdaten", "",
                "> Ablage `…\\Visuals_Project\\cmake\\samples`, aus Platzmangel archiviert auf der Wechselplatte",
                "> (`<Laufwerk>:\\archive\\LumiViz\\samples` seit S224, vorher `<Laufwerk>:\\samples`; der Buchstabe kann",
                "> wechseln). **Vor Gebrauch Patrik bitten, sie verfügbar zu",
                "> machen.** Lizenz und Herkunft je Quelle stehen in deren `HERKUNFT.md`; hier nur die Zeilen dazu. Die",
                "> Hörproben haben seit S263 eine eigene Ablage (`Index_hoerproben.md`). Erzeugt von",
                "> `tools/archiv_index.py`."],
    "hoerproben": ["# Index: Hörproben", "",
                   "> Ablage `…\\Visuals_Project\\cmake\\hoerproben` — gerechnete Hörproben mit ihrer Liste",
                   "> (`<LumiViz|IC>\\<liste>\\`, AU3; seit S263, HP2 a, vorher `…\\cmake\\samples\\Hoerproben`). Sie bleiben auf",
                   "> der Systemplatte, bis ihr Test abgeschlossen ist (`abgeschlossen.pass`), dann archiviert auf der",
                   "> Wechselplatte unter `<Laufwerk>:\\archive\\LumiViz\\hoerproben` (der Buchstabe kann wechseln), mit dem",
                   "> Werkzeug `_werkzeug\\Hoertest`. **Vor Gebrauch Patrik bitten, sie verfügbar zu machen.** Erzeugt von",
                   "> `tools/archiv_index.py`."],
    "quellen": ["# Index: fremde Dokumente", "",
                "> Ablage `…\\Visuals_Project\\cmake\\quellen` — Paper, Bücher, Noten und andere Dokumente, die aus",
                "> urheberrechtlichen Gründen nicht ins Repo gehören; archiviert auf der Wechselplatte unter",
                "> `<Laufwerk>:\\archive\\LumiViz\\quellen` (seit S224; S189 bis S224 `<Laufwerk>:\\samples\\quellen`, davor",
                "> `<Laufwerk>:\\quellen`; der Buchstabe kann wechseln).",
                "> **Vor Gebrauch Patrik bitten, sie verfügbar zu machen.** Zitiert wird in den Berichten unter",
                "> `docs/modellierung/` mit Seite. Erzeugt von `tools/archiv_index.py`."],
}
PLACES = (("system", "Systemplatte"), ("wechsel", "Wechselplatte"))


def image_size(n):
    for unit in ("B", "KB", "MB", "GB", "TB"):
        if n < 1024 or unit == "TB":
            return f"{n:.0f} {unit}" if unit == "B" else f"{n:.1f} {unit}"
        n /= 1024


def files(folder, without=None):
    """Alle Dateien unter `ordner`; `ohne` ein Unterordner, der nicht mitzaehlt."""
    return [p for p in folder.rglob("*") if p.is_file() and (without is None or without not in p.parents)]


def summary(folder, without=None):
    fs = files(folder, without)
    extensions = Counter((p.suffix.lower() or "(ohne)") for p in fs)
    return len(fs), sum(p.stat().st_size for p in fs), ", ".join(f"{e} {n}" for e, n in extensions.most_common(5))


def companion_lines(folder):
    rows = []
    for name in COMPANIONS:
        p = folder / name
        if not p.is_file():
            continue
        text = p.read_text(encoding="utf-8", errors="replace").splitlines()
        header = next((z.strip("# ").strip() for z in text if z.strip()), "")
        if header:
            rows.append(f"{name}: {header[:140]}")
        for z in text:
            z = z.strip().lstrip("-*> ").strip()
            if z and CHARACTERISTIC.search(z) and not z.startswith("#") and len(rows) < 6:
                rows.append(z[:160])
        break
    return rows


def samples_entries(root_node):
    """Quellen: Ordner mit HERKUNFT.md; ohne solche ein Ordner der ersten Ebene als Ganzes (ohne das Archiv der
    Quellen)."""
    result = []
    for top in sorted(p for p in root_node.iterdir()
                       if p.is_dir() and not p.name.startswith("$") and p.name != SOURCES_IN_SAMPLES):
        with_ = sorted(top.rglob("HERKUNFT.md"))
        if with_:
            result.extend(h.parent for h in with_)
            result.extend(sorted(p for p in top.iterdir()
                              if p.is_dir() and not any(p == h.parent or p in h.parents for h in with_)))
        else:
            result.append(top)
    return result


def listening_samples_section(root_node):
    """Je Liste `<gruppe>/<liste>` Zahl der Klaenge, Groesse und Zustand; dazu die Dateien direkt in der Ablage."""
    z = []
    for group in sorted(p for p in root_node.iterdir() if p.is_dir()):
        for list_ in sorted(p for p in group.iterdir() if p.is_dir()):
            wavs = [p for p in list_.rglob("*") if p.is_file() and p.suffix.lower() == ".wav"]
            if not wavs and group.name != "_werkzeug":
                continue
            state = ("Werkzeug" if group.name == "_werkzeug"
                       else "**bleibt** (`BLEIBT.md`)" if (list_ / "BLEIBT.md").is_file()
                       else "**abgeschlossen**" if (list_ / "abgeschlossen.pass").is_file() else "offen")
            z.append(f"| `{group.name}/{list_.name}` | {len(wavs)} | {image_size(summary(list_)[1])} | {state} |")
    n_all, b_all, _ = summary(root_node)
    result = [f"**Gesamt:** {n_all} Dateien, {image_size(b_all)}.", ""]
    if z:
        result += ["| Liste | Klänge | Größe | Zustand |", "|---|---|---|---|"] + z + [""]
    else:
        result += ["*(keine Listen)*", ""]
    lose = sorted(p for p in root_node.iterdir() if p.is_file() and p.name not in WITHOUT)
    if lose:
        result += ["### Dateien direkt in der Ablage", ""] + [f"- `{p.name}` ({image_size(p.stat().st_size)})" for p in lose] + [""]
    return result


def samples_section(root_node):
    z = []
    entries = samples_entries(root_node)
    n_all, b_all, _ = summary(root_node, without=root_node / SOURCES_IN_SAMPLES)
    z += [f"**Gesamt:** {n_all} Dateien, {image_size(b_all)}"
          + (" (ohne das Archiv der Quellen in `quellen`)." if (root_node / SOURCES_IN_SAMPLES).is_dir() else "."), ""]
    if entries:
        z += ["| Quelle | Dateien | Größe | Endungen |", "|---|---|---|---|"]
        for e in entries:
            n, b, end = summary(e)
            z.append(f"| `{e.relative_to(root_node).as_posix()}` | {n} | {image_size(b)} | {end} |")
        z.append("")
    for e in entries:
        z += [f"### {e.relative_to(root_node).as_posix()}", ""]
        rows = companion_lines(e)
        z += [f"- {zl}" for zl in rows] or ["- *(keine HERKUNFT.md/README — Herkunft nicht vermerkt)*"]
        below = sorted(p for p in e.iterdir() if p.is_dir())
        if below:
            z.append("- Unterordner: " + ", ".join(f"`{u.name}` ({summary(u)[0]})" for u in below[:12])
                     + (f", … ({len(below)} insgesamt)" if len(below) > 12 else ""))
        z.append("")
    lose = sorted(p for p in root_node.iterdir() if p.is_file() and p.name not in WITHOUT)
    if lose:
        z += ["### Dateien direkt in der Ablage", ""] + [f"- `{p.name}` ({image_size(p.stat().st_size)})" for p in lose] + [""]
    return z


def sources_section(root_node):
    fs = [p for p in files(root_node) if p.relative_to(root_node).as_posix() not in WITHOUT]
    if not fs:
        return ["*(leer)*", ""]
    z = [f"**Gesamt:** {len(fs)} Dateien, {image_size(sum(p.stat().st_size for p in fs))}.", ""]
    je = {}
    for p in fs:
        je.setdefault(p.parent, []).append(p)
    for folder in sorted(je):
        z += [f"### {folder.relative_to(root_node).as_posix() or '.'}", ""]
        memo = folder / "NOTIZ.md"
        if memo.is_file():
            first = next((l.strip("# ").strip() for l in memo.read_text(encoding="utf-8", errors="replace").splitlines() if l.strip()), "")
            z += [f"> {first}", ""]
        z += [f"- `{p.name}` ({image_size(p.stat().st_size)})" for p in sorted(je[folder]) if p.name != "NOTIZ.md"] + [""]
    return z


def marker(place, part):
    return f"<!-- {place.upper()}:{part} -->"


def old_section(text, place):
    a, e = marker(place, "ANFANG"), marker(place, "ENDE")
    if a in text and e in text:
        return text[text.index(a) + len(a):text.index(e)].strip("\n").splitlines()
    return None


def roots(name, drive):
    system = CMAKE / name
    changes = None
    for lw in ([drive] if drive else string.ascii_uppercase[3:]):
        for part in ARCHIVE[name]:
            p = Path(f"{lw}:/") / part
            if p.is_dir() and any(p.iterdir()):
                changes = p
                break
        if changes is not None:
            break
    return {"system": system if system.is_dir() else None, "wechsel": changes}


def main():
    a = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    a.add_argument("--archiv", help="drive letter of the removable disk (without: search D to Z)")
    args = a.parse_args()
    TARGET.mkdir(parents=True, exist_ok=True)
    this_day = datetime.date.today().isoformat()
    for name, build in (("samples", samples_section), ("quellen", sources_section),
                      ("hoerproben", listening_samples_section)):
        file = TARGET / f"Index_{name}.md"
        previous = file.read_text(encoding="utf-8") if file.is_file() else ""
        z = HEADER[name] + [""]
        for place, title in PLACES:
            root_node = roots(name, args.archiv)[place]
            z.append(marker(place, "ANFANG"))
            if root_node is not None:
                z += [f"## {title}: `{root_node}`", "", f"*Stand {this_day}.*", ""] + build(root_node)
                print(f"{name} / {title}: {root_node}")
            else:
                old = old_section(previous, place)
                z += old if old else [f"## {title}", "", "*(nicht eingesteckt und noch nie indexiert)*", ""]
                print(f"{name} / {title}: not there — {'previous section stays' if old else 'empty'}")
            while z and z[-1] == "":
                z.pop()  # gleich, ob frisch geschrieben oder aus dem vorigen Index uebernommen
            z.append(marker(place, "ENDE"))
            z.append("")
        file.write_text("\n".join(z).rstrip("\n") + "\n", encoding="utf-8", newline="\n")
        print(f"  -> {file.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
