"""Build preview images of the file icons (session 100).

Usage (plain Python with Pillow):

    python asset/img/logo/icons/build_previews.py

Stores for every `.ico` in this folder a PNG with an edge length of 64 px in
`projects/apps/LumiViz/docs/bilder/handbuch/icons/<name>.png`. They exist there
ONCE: the user manual (§ file types and their icons) and the README in
this folder show the same files. Markdown views do not display `.ico`
reliably — hence PNG.

Run again after every new or changed icon.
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
        warnings.simplefilter("ignore")  # the handmade icons report a deviating size
        image = Image.open(ico)
        image.size = max(image.info["sizes"])  # the largest size step contained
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
