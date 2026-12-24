"""Vorschaubilder der Datei-Icons bauen (Session 100).

Aufruf (normales Python mit Pillow):

    python asset/img/logo/icons/build_previews.py

Legt zu jeder `.ico` in diesem Ordner ein PNG mit 64 px Kantenlaenge nach
`projects/apps/LumiViz/docs/bilder/handbuch/icons/<name>.png`. Dort liegen sie
EINMAL: das Benutzerhandbuch (§ Dateitypen und ihre Icons) und die README in
diesem Ordner zeigen dieselben Dateien. Markdown-Ansichten stellen `.ico`
nicht verlaesslich dar — darum PNG.

Nach jedem neuen oder geaenderten Icon noch einmal laufen lassen.
"""
import pathlib
import sys
import warnings

from PIL import Image

FOLDER = pathlib.Path(__file__).parent
TARGET = FOLDER.parents[3] / "projects" / "apps" / "LumiViz" / "docs" / "bilder" / "handbuch" / "icons"
EDGE = 64


def preview(ico: pathlib.Path) -> Image.Image:
    with warnings.catch_warnings():
        warnings.simplefilter("ignore")  # die Handarbeit-Icons melden eine abweichende Groesse
        image = Image.open(ico)
        image.size = max(image.info["sizes"])  # die groesste enthaltene Stufe
        image.load()
    image = image.convert("RGBA")
    f = EDGE / max(image.size)
    tiny = image.resize((max(1, round(image.width * f)), max(1, round(image.height * f))), Image.LANCZOS)
    out = Image.new("RGBA", (EDGE, EDGE), (0, 0, 0, 0))
    out.alpha_composite(tiny, ((EDGE - tiny.width) // 2, (EDGE - tiny.height) // 2))
    return out


def main() -> int:
    TARGET.mkdir(parents=True, exist_ok=True)
    for ico in sorted(FOLDER.glob("*.ico")):
        preview(ico).save(TARGET / (ico.stem + ".png"))
        print(f"{ico.stem}.png")
    return 0


if __name__ == "__main__":
    sys.exit(main())
