"""Umzug U3 (S182, Aufloesung_IC_Plan.md): die Doku von InstrumentsCalculation (IC) nach `docs/modellierung/…`.

    python tools/ic_docs_move_s182.py --trocken     # nur zeigen: Ziele, Links, ungeloeste Links
    python tools/ic_docs_move_s182.py               # kopieren und die Links richten

Quelle sind die in IC versionierten Markdown-Dateien (Stand `4409088`) ohne `rechnung/`, `hoertest/`,
`gemeinsam/vorbild-lumiviz/`, `gemeinsam/cloud-global/` und ohne die Begleitdateien unter `klassen/*/aufnahmen|daten/`
(die bringt U4). Ziele nach AU1 a und AU1-1 a, je in einem Unterordner `ic/`. Der Wortlaut bleibt; geaendert werden nur
relative Links: auf ein Dokument, das mitkommt oder in einem spaeteren Schritt kommt (U4 Begleitdateien, U5 Code nach
`harvest/`, U6 Hoerlisten), zeigt der Link auf den neuen Ort; auf eine Datei ausserhalb des Repos (PDF unter
`cmake\\quellen`, Klaenge unter `cmake\\samples`) wird der Link zu Text mit dem Ort in Backticks; auf etwas, das
entfaellt, zu Text mit Vermerk. In IC wird nichts geaendert. Ein Ziel, das es schon gibt, bricht ab.
"""

import argparse
import posixpath
import re
import subprocess
import sys
from pathlib import Path
from urllib.parse import quote, unquote

C = Path(__file__).resolve().parents[2]
R = C / "LumiViz"
IC = C / "InstrumentsCalculation"
MOD = "projects/apps/LumiViz/docs/modellierung"
ANB = f"{MOD}/anbindung-ic/ic"

FAMILY = {
    "Klasse 1 - Hammer-Saite": "hammer-saite", "Klasse 2 - Gezupfte Saite": "gezupfte-saite",
    "Klasse 3 - Bogen-Saite": "bogen-saite", "Klasse 4 - Platte und Stab": "platte-stab",
    "Klasse 5 - Membran": "membran", "Klasse 6 - Becken und Gong": "becken-gong",
    "Klasse 7 - Lippe und Rohr": "lippe-rohr", "Klasse 8 - Rohrblatt und Rohr": "rohrblatt-rohr",
    "Klasse 9 - Luftstrahl und Rohr": "luftstrahl-rohr", "Klasse 10 - Durchschlagende Zunge": "zunge",
    "Klasse 11 - Tonrad": "tonrad",
}
# AU1-1 a: die gemeinsamen Dokumente nach Thema
SHARED = {
    "koerper.md": "koerper", "recherche/2026-10-26_koerper_abstrahlung.md": "koerper",
    "rohr.md": "rohr", "recherche/2026-10-26_rohr_verfahren.md": "rohr",
    "recherche/2026-10-26_moden_und_waveguides_rohr.md": "rohr", "recherche/2026-10-26_aufnahmen_blaeser.md": "rohr",
    "messkette.md": "messung", "hoerschwellen.md": "messung", "recherche/2026-10-26_messkette_verfahren.md": "messung",
    "recherche/2026-10-26_aufnahmen_schlagwerk.md": "membran", "recherche/2026-10-26_spielweisen_schlagwerk.md": "membran",
    "recherche/2026-10-26_moden_und_waveguides_saite.md": "hammer-saite",
    "lehren-pruefung.md": "anbindung-ic", "recherche/2026-10-27_pruefung_lehren_k1-4.md": "anbindung-ic",
    "recherche/2026-10-27_pruefung_lehren_k5-8.md": "anbindung-ic", "recherche/2026-10-27_pruefung_lehren_k9-11_k0.md": "anbindung-ic",
    "README.md": "gemeinsam", "aufnahmen.md": "gemeinsam", "quellen.md": "gemeinsam", "offene-fragen.md": "gemeinsam",
}
SOURCES_LIST = C / "quellen" / "UMZUG_S182.tsv"
LINK = re.compile(r"(!?)\[([^\]]*)\]\(\s*(<[^>]+>|[^)\s]+)(\s+\"[^\"]*\")?\s*\)")


def ic_files():
    return subprocess.run(["git", "-C", str(IC), "ls-files"], capture_output=True, text=True, encoding="utf-8").stdout.splitlines()


def pdf_targets():
    """IC-Pfad eines PDF -> Ort unter cmake\\quellen (aus U1)."""
    result = {}
    for z in SOURCES_LIST.read_text(encoding="utf-8").splitlines()[1:]:
        h, target_path, source, _ = (z.split("\t") + [""])[:4]
        q = Path(source)
        if IC in q.parents:
            result[q.relative_to(IC).as_posix()] = "…\\cmake\\quellen\\" + target_path.replace("/", "\\")
    return result


PDF = None


def target_path(p):
    """IC-Pfad (Datei oder Ordner, POSIX, ohne fuehrendes /) -> ("repo", Pfad im LumiViz-Repo) | ("extern", Ort) |
    ("weg", Grund) | None (keine Regel)."""
    global PDF
    PDF = PDF if PDF is not None else pdf_targets()
    p = p.rstrip("/")
    if p in PDF:
        return ("extern", PDF[p])
    parts = p.split("/") if p else []
    if not parts:
        return ("repo", f"{ANB}")
    header = parts[0]
    if header == "klassen":
        if len(parts) == 1:
            return ("repo", MOD)
        slug = FAMILY.get(parts[1])
        if slug is None:
            return None
        rest = parts[2:]
        if rest[:1] in (["aufnahmen"], ["daten"]):  # U4: Begleitdateien
            return ("repo", "/".join([MOD, slug] + rest))
        if rest[:1] == ["quellen"]:
            return ("extern", "…\\cmake\\quellen\\" + slug + ("\\" + "\\".join(rest[1:]) if rest[1:] else ""))
        return ("repo", "/".join([MOD, slug, "ic"] + rest))
    if header == "gemeinsam":
        rest = "/".join(parts[1:])
        if rest in SHARED:
            return ("repo", f"{MOD}/{SHARED[rest]}/ic/{rest}")
        if rest in ("", "recherche"):
            return ("repo", f"{MOD}/gemeinsam/ic" + ("/recherche" if rest else ""))
        if rest.startswith("quellen"):
            return ("extern", "…\\cmake\\quellen")
        if rest.startswith(("vorbild-lumiviz", "cloud-global")):
            return ("weg", "Kopie fuer die Cloud-Sitzung, entfaellt mit der Aufloesung (S182)")
        return None
    if header == "rechnung":  # U5
        return ("repo", "harvest/instruments-calculation/" + p)
    if header == "hoertest":  # U6, AU3/AU3-1
        if len(parts) >= 3 and parts[1] == "listen":
            if len(parts) >= 4 and parts[3] == "klaenge":
                return ("extern", "…\\cmake\\samples\\Hoerproben\\IC\\" + "\\".join(parts[2:]))
            return ("repo", "hoertest/listen/ic/" + "/".join(parts[2:]))
        return ("extern", "…\\cmake\\samples\\Hoerproben\\IC")
    if header == "pruefungen":
        return ("repo", f"{ANB}/" + p)
    if header == ".claude" and len(parts) >= 2 and parts[1] == "journal":
        return ("repo", f"{ANB}/journal" + ("/" + "/".join(parts[2:]) if parts[2:] else ""))
    if header == "dld":
        return ("extern", "…\\cmake\\quellen")
    if len(parts) == 1 and p.endswith(".md"):
        return ("repo", f"{ANB}/" + ("IC_CLAUDE.md" if p == "CLAUDE.md" else p))
    if p in (".gitignore", ".gitattributes") or header in (".claude", ".vs"):
        return ("weg", "Einstellung des IC-Repos, entfaellt")
    return None


def files_to_take(files):
    """Die Dokumente von U3: Markdown in IC, ohne Code, Hoertest, Cloud-Kopien und Begleitdateien (U4)."""
    for d in files:
        if not d.endswith(".md"):
            continue
        if d.startswith(("rechnung/", "hoertest/", "gemeinsam/vorbild-lumiviz/", "gemeinsam/cloud-global/")):
            continue
        if re.match(r"klassen/[^/]+/(aufnahmen|daten)/", d):
            continue
        yield d


def sanitize(text, source, target_rel, missing):
    """Die relativen Links in `text` (Datei `quelle` in IC, kuenftig `ziel_rel` im Repo) richten."""
    def replace_tags(m):
        image, word, raw, title = m.group(1), m.group(2), m.group(3), m.group(4) or ""
        file_path = raw[1:-1] if raw.startswith("<") else raw
        if re.match(r"^[a-z]+:", file_path) or file_path.startswith("#"):
            return m.group(0)
        file_path, _, anchor = file_path.partition("#")
        filled = posixpath.normpath(posixpath.join(posixpath.dirname(source), unquote(file_path)))
        if filled.startswith("../"):  # ausserhalb von IC: nach LumiViz oder sonst unter cmake
            except_ = posixpath.normpath(posixpath.join("InstrumentsCalculation", filled))
            if except_.startswith("LumiViz/"):
                fresh = posixpath.relpath(except_[len("LumiViz/"):], posixpath.dirname(target_rel))
                return f"{image}[{word}]({quote(fresh)}{'#' + anchor if anchor else ''}{title})"
            return f"{word} (`…\\cmake\\{except_.replace('/', chr(92))}`)"
        z = target_path(filled)
        if z is None or (z[0] == "repo" and not (IC / filled).exists() and not filled.startswith(("rechnung", "hoertest"))):
            missing.append((source, file_path))
            return m.group(0)
        art, place = z
        if art == "repo":
            fresh = posixpath.relpath(place, posixpath.dirname(target_rel))
            return f"{image}[{word}]({quote(fresh)}{'#' + anchor if anchor else ''}{title})"
        if art == "extern":
            return f"{word} (`{place}`)"
        return f"{word} (*{place}*)"
    return LINK.sub(replace_tags, text)


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--trocken", action="store_true")
    trocken = a.parse_args().trocken
    files = ic_files()
    plan, missing, sanitized = [], [], 0
    for d in files_to_take(files):
        z = target_path(d)
        if z is None or z[0] != "repo":
            raise SystemExit(f"no rule for {d}: {z}")
        plan.append((d, z[1]))
    targets = [z for _, z in plan]
    if len(set(targets)) != len(targets):
        raise SystemExit("two sources, one target")
    for d, z in plan:
        if (R / z).exists():
            raise SystemExit(f"Target already exists: {z}")
    for d, z in plan:
        raw = (IC / d).read_bytes()
        bom = raw.startswith(b"\xef\xbb\xbf")
        text = raw.decode("utf-8-sig")
        fresh = sanitize(text, d, z, missing)
        sanitized += sum(1 for x, y in zip(LINK.findall(text), LINK.findall(fresh)) if x != y)
        if not trocken:
            target_p = R / z
            target_p.parent.mkdir(parents=True, exist_ok=True)
            target_p.write_bytes((b"\xef\xbb\xbf" if bom else b"") + fresh.encode("utf-8"))
    je = {}
    for _, z in plan:
        je.setdefault(posixpath.dirname(z).replace(MOD + "/", ""), 0)
        je[posixpath.dirname(z).replace(MOD + "/", "")] += 1
    for o, n in sorted(je.items()):
        print(f"{n:4}  {o}")
    print(f"{len(plan)} documents, {sanitized} links changed, {len(missing)} links without target")
    for q, p in missing:
        print(f"  WITHOUT TARGET: {q} -> {p}")
    if trocken:
        print("(dry run — nothing written)")


if __name__ == "__main__":
    main()
