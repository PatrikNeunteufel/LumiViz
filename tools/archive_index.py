"""Index of the external stores (S182): what lies under `cmake/samples`, `cmake/quellen` and `cmake/hoerproben` — on the
system drive and in the archive on the removable drive — even when the archive is not plugged in.

    python tools/archive_index.py [--archive <drive>]     e.g.  --archive E

Two sections per store: **system drive** (`…\\Visuals_Project\\cmake\\<store>`) and **removable drive**
(since S224 `<drive>:\\archive\\LumiViz\\samples` and `<drive>:\\archive\\LumiViz\\quellen`; the earlier places
`<drive>:\\samples` and `<drive>:\\samples\\quellen` (S189) or `<drive>:\\quellen` are searched as well, in
this order; without the option D: to Z: is searched). A folder `quellen` directly in the store of the samples is the
archive of the sources (until S224) and does not count as samples. If a place is not there, its section from the
previous index stays (with the date on which it was written). Writes
`projects/apps/LumiViz/docs/archiv/Index_samples.md`, `Index_quellen.md` and `Index_hoerproben.md`.

Samples: per source (a folder with `HERKUNFT.md`, otherwise the folders of the first level) number and size of the files,
extensions, the first heading and the lines on licence and origin from `HERKUNFT.md`/`README.md`. Audio probes (since
S263, HP2 a, a store of their own; before that `samples\\Hoerproben`): `<group>\\<list>` (AU3) per list with its state —
**abgeschlossen** (finished) when it holds an `abgeschlossen.pass` (only then may it go to the archive); **bleibt** (stays)
when it holds a `BLEIBT.md` (working template with fixed links, do not move; S275, TI1 a). Sources: per file name
and size, by folder; a `NOTIZ.md` in the folder is named with its first line. Only reads, writes only the
three index files.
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
WITHOUT = {"README.md"}  # the description of the store itself
SOURCES_IN_SAMPLES = "quellen"  # S189 to S224: the archive of the sources lay under that of the samples
# where a store lies on the removable drive, searched in this order (S224: under `archive\LumiViz`)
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
    """All files under `folder`; `without` is a subfolder that does not count."""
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
    """Sources: folders with HERKUNFT.md; without any, a folder of the first level as a whole (without the archive of the
    sources)."""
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
    """Per list `<group>/<list>` the number of sounds, size and state; plus the files directly in the store."""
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
    per = {}
    for p in fs:
        per.setdefault(p.parent, []).append(p)
    for folder in sorted(per):
        z += [f"### {folder.relative_to(root_node).as_posix() or '.'}", ""]
        memo = folder / "NOTIZ.md"
        if memo.is_file():
            first = next((l.strip("# ").strip() for l in memo.read_text(encoding="utf-8", errors="replace").splitlines() if l.strip()), "")
            z += [f"> {first}", ""]
        z += [f"- `{p.name}` ({image_size(p.stat().st_size)})" for p in sorted(per[folder]) if p.name != "NOTIZ.md"] + [""]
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
    a.add_argument("--archive", help="drive letter of the removable disk (without: search D to Z)")
    args = a.parse_args()
    TARGET.mkdir(parents=True, exist_ok=True)
    this_day = datetime.date.today().isoformat()
    for name, build in (("samples", samples_section), ("quellen", sources_section),
                      ("hoerproben", listening_samples_section)):
        file = TARGET / f"Index_{name}.md"
        previous = file.read_text(encoding="utf-8") if file.is_file() else ""
        z = HEADER[name] + [""]
        for place, title in PLACES:
            root_node = roots(name, args.archive)[place]
            z.append(marker(place, "ANFANG"))
            if root_node is not None:
                z += [f"## {title}: `{root_node}`", "", f"*Stand {this_day}.*", ""] + build(root_node)
                print(f"{name} / {title}: {root_node}")
            else:
                old = old_section(previous, place)
                z += old if old else [f"## {title}", "", "*(nicht eingesteckt und noch nie indexiert)*", ""]
                print(f"{name} / {title}: not there — {'previous section stays' if old else 'empty'}")
            while z and z[-1] == "":
                z.pop()  # the same whether freshly written or taken from the previous index
            z.append(marker(place, "ENDE"))
            z.append("")
        file.write_text("\n".join(z).rstrip("\n") + "\n", encoding="utf-8", newline="\n")
        print(f"  -> {file.relative_to(REPO).as_posix()}")


if __name__ == "__main__":
    main()
