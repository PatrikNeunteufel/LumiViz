"""R3 at the running program: is every text of the interface German?

    python tools/lang/german.py <snapshot en> <snapshot de>

Both folders come from the cases "Lang snapshot" (test_LangSnapshotUi.cpp), the second one taken with
`LUMIVIZ_LANG_SNAPSHOT_LANGUAGE=de`. Reported are

- table texts that were shown in German and have no entry (missing_*.txt),
- texts that read the same in both, and
- widgets that exist in only one of them: a language must not change what there is,

unless the text is listed in same_ok.txt. Exit 0 = clean, 2 = findings.
"""
from __future__ import annotations

import argparse
import re
import sys
from collections import Counter
from pathlib import Path

from ts import listed

SAME_OK = Path(__file__).with_name("same_ok.txt")
# Names of files, places, keys and numbers: nothing to translate.
NO_TEXT = re.compile(r"""^(?:
    [\W\d_]*                                                            # numbers and signs
  | .*\.(?:lv\w+|mid|midi|wav|mp3|flac|avs|milk\d?|png|jpe?g|svg|json|fs|exe|txt|md)(?:\W.*)?   # files
  | <\w+>.*                                                             # <repo>/…, <home>/…
  | (?:(?:Ctrl|Shift|Alt|Meta)\+)+\S+ | F\d{1,2} | Space | Del | Esc     # keys
  | [A-G][#b♯♭]?-?\d(?:\s*\(\d+\))?                                      # tones
  | [-−+±]?[\d.,]+(?:e[-+]\d+)?\s*(?:…\s*[-−+]?[\d.,]+(?:e[-+]\d+)?\s*)?(?:per\ [\d.]+\s*)?[^\W\d_]{0,5}[%°′″²³/\w^]*(?:\ \S{1,4})?    # a value with its unit
  | \#[0-9A-F]{6}                                                        # colors
  | \{\w+\}                                                              # placeholders of a file name
  | \d+\ ·\ [A-G]\S{1,3}                                                  # a string and its tone
)$""", re.VERBOSE | re.DOTALL)
# What a widget holds that is no text of the program: fonts of the system, names of data files.
NO_WIDGET = re.compile(r"(?:enabled|hidden|visible|checked|shortcut|editable|readOnly)#\d+$|matchTarget|matchTable|QFontComboBox|QComboBoxListView#0 item|effectBrowser|audioBrowser|knotenPreset|drumTrackSound|midiTrackName|lyricsAlt|muteKnopf|muteProfilListe|DockOverlay|\bid\b")

# Where German words are longer something else lies under a point, or a bar for scrolling appears: no difference in what there is.
NO_PLACE = re.compile(r"@(?:upper|lower|middle)[\w ]* menu/|qt_menubar_ext_button|QMenuBar#0/QMenu#0/|QScrollBar|qt_scrollarea_\wcontainer")


def read(folder: Path) -> dict[tuple[str, str], str]:
    out: dict[tuple[str, str], str] = {}
    count: Counter = Counter()
    for file in sorted(folder.glob("ui_*.txt")):
        for line in file.read_text("utf-8").splitlines():
            key, _, value = line.partition("\t")
            count[file.name, key] += 1
            out[file.name, f"{key}#{count[file.name, key]}"] = value
    return out


def texts_and_places(english: Path, german: Path, ok: set[str]) -> tuple[dict[str, str], list[str], int]:
    """(text -> where it is not German, places that only one of the two has, number of places)"""
    en, de = read(english), read(german)
    if not en or not de:
        raise SystemExit("no snapshot in one of the folders")
    places = [f"only in English: {f}: {k}: {en[f, k][:80]}" for f, k in sorted(en.keys() - de.keys()) if not NO_PLACE.search(k)]
    places += [f"only in German: {f}: {k}: {de[f, k][:80]}" for f, k in sorted(de.keys() - en.keys()) if not NO_PLACE.search(k)]
    texts: dict[str, str] = {}
    for file in sorted(german.glob("missing_*.txt")):
        for line in file.read_text("utf-8").splitlines():
            text = line.partition("\t")[2]
            if not NO_TEXT.match(text):
                texts.setdefault(text, f"no entry ({file.stem})")
    for (file, key), value in en.items():
        if de.get((file, key)) == value and not NO_TEXT.match(value) and not NO_WIDGET.search(key):
            texts.setdefault(value, f"the same: {file}: {key}")
    ok = {t.replace("\n", "\\n") for t in ok}
    return {t: w for t, w in texts.items() if t not in ok and t.strip() not in ok}, places, len(en)


def differences(english: Path, german: Path, ok: set[str]) -> list[str]:
    texts, places, _ = texts_and_places(english, german, ok)
    return places + [f"{w}: {t!r}" for t, w in texts.items()]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("english", type=Path)
    ap.add_argument("german", type=Path)
    ap.add_argument("--limit", type=int, default=80)
    ap.add_argument("--texts", action="store_true", help="only the texts, for same_ok.txt")
    a = ap.parse_args()
    left, problems, count = texts_and_places(a.english, a.german, listed(SAME_OK))
    if a.texts:
        print("\n".join(left))
        return 0
    problems += [f"{w}: {t!r}" for t, w in left.items()]
    for p in problems[: a.limit]:
        print(p[:300])
    if len(problems) > a.limit:
        print(f"… and {len(problems) - a.limit} more")
    print(f"{count} places, {len(problems)} findings: {'PASS' if not problems else 'FAIL'}")
    return 2 if problems else 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
