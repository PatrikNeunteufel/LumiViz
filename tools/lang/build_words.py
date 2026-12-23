"""Rebuild words_de.txt, the list of German words the audit looks for.

    python tools/lang/build_words.py

Collects every word of the sources and of the documentation, asks the Windows spell
checker which of them are German and not English, adds the words of the glossary
(shortened stems like "saite" in "saitenlast" are no words of a dictionary) and writes
the result. The list is committed: the audit then gives the same answer on every
machine. Rebuild it only on purpose, before the conversion starts.
"""
from __future__ import annotations

import re
import subprocess
import sys
import tempfile
from pathlib import Path

import germanwords
import lexer

DOCS = lexer.REPO / "projects/apps/LumiViz/docs"
GLOSSARY = DOCS / "core-services/Englische_Codebasis_Glossar.md"


def corpus() -> set[str]:
    words: set[str] = set()
    for name in lexer.tracked_files():
        words |= germanwords.split_words(lexer.read_source(name)) | germanwords.split_words(name)
    for path in DOCS.rglob("*.md"):
        words |= germanwords.split_words(path.read_text("utf-8", errors="ignore"))
    return words


def glossary() -> set[str]:
    """First column of the tables: the German word, where the English one differs."""
    words: set[str] = set()
    for line in GLOSSARY.read_text("utf-8").splitlines():
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if line.startswith("|") and len(cells) >= 2 and not cells[0].startswith(("--", ":-")):
            german = germanwords.split_words(re.sub(r"\(.*?\)", "", cells[0]))
            words |= german - germanwords.split_words(cells[1])
    return words


def main() -> int:
    words = sorted(corpus())
    with tempfile.TemporaryDirectory() as tmp:
        source, target = Path(tmp) / "words.txt", Path(tmp) / "german.txt"
        source.write_text("\n".join(words), "utf-8")
        subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                        str(Path(__file__).with_name("spell_words.ps1")),
                        "-InFile", str(source), "-OutFile", str(target)], check=True)
        german = set(target.read_text("utf-8").split())
    extra = glossary() - german
    result = sorted((german | extra) - germanwords.NOT_GERMAN)
    germanwords.WORD_FILE.write_text("\n".join(result) + "\n", "utf-8", newline="\n")
    print(f"{len(words)} words checked, {len(german)} German, {len(extra)} more from the glossary "
          f"-> {germanwords.WORD_FILE}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
