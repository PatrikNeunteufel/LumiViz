"""Y-Sonden auswerten — am Bild, nicht an der MAE (S130).

Die Sonden zeichnen wenig (ein Verlauf, ein kleines Quadrat): ein gespiegeltes
Quadrat ergibt eine winzige MAE, das Vergleichsskript meldet dann „OK“. Dieses
Skript liest die Montagen von `compare_milkref.py` (Referenz | LumiViz | Diff)
und urteilt je Sonde:

- Verlauf (`Y_comp`, `Y_warp*` ausser `_samp`): Rot im oberen und unteren
  Zehntel, Referenz gegen LumiViz.
- Quadrat (`Y_dy`, `Y_warp_samp`, `Y_comp_samp`, `Y_shape_*`): Schwerpunkt des
  Rots (x, y; 0 = links/oben), Referenz gegen LumiViz.

Aufruf (nach dem Lauf, den die README nennt):

    python asset/calibration/milkdrop/ysonde/yprobe_evaluate.py out/ysonde --size 640x480

Rueckgabe 0, wenn alle Sonden stimmen, sonst 1.
"""
import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image

LIMIT = 0.03  # erlaubte Abweichung (Anteil der Bildhoehe/-breite bzw. Rotwert)


def field_list(montage: Path, breadth: int):
    """Die drei Felder der Montage: Referenz, LumiViz (Diff wird nicht gebraucht)."""
    a = np.asarray(Image.open(montage).convert("RGB"), dtype=np.float64) / 255.0
    gap = (a.shape[1] - 3 * breadth) // 2
    return a[:, :breadth], a[:, breadth + gap:2 * breadth + gap]


def top_bottom(image):
    z = max(1, image.shape[0] // 10)
    return image[:z, :, 0].mean(), image[-z:, :, 0].mean()


def centroid(image):
    rot = np.clip(image[:, :, 0] - np.maximum(image[:, :, 1], image[:, :, 2]), 0.0, None)
    sum_ = rot.sum()
    if sum_ <= 0.0:
        return None
    ys, xs = np.mgrid[0:image.shape[0], 0:image.shape[1]]
    return (xs * rot).sum() / sum_ / image.shape[1], (ys * rot).sum() / sum_ / image.shape[0]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("lauf", type=Path, help="output folder of compare_milkref.py (--out)")
    ap.add_argument("--size", default="640x480")
    ap.add_argument("--frame", type=int, default=30)
    ap.add_argument("--saat", default="0")
    args = ap.parse_args()
    breadth = int(args.size.split("x")[0])
    montages = sorted((args.lauf / "montage").glob(f"Y_*_s{args.saat}_f{args.frame}.png"))
    if not montages:
        print(f"no montages in {args.lauf / 'montage'} (Frame {args.frame}, seed {args.saat})")
        return 1
    error_text = 0
    for m in montages:
        name = m.name.split(f"_s{args.saat}_")[0]
        ref, lumi = field_list(m, breadth)
        if name in ("Y_dy", "Y_warp_samp", "Y_comp_samp") or name.startswith("Y_shape"):
            r, l = centroid(ref), centroid(lumi)
            if r is None or l is None:
                print(f"  ?? {name}: no red (reference {r}, LumiViz {l})")
                error_text += 1
                continue
            ok = abs(r[0] - l[0]) <= LIMIT and abs(r[1] - l[1]) <= LIMIT
            print(f"  {'OK' if ok else 'FINDING'} {name}: centroid reference ({r[0]:.3f}, {r[1]:.3f}), "
                  f"LumiViz ({l[0]:.3f}, {l[1]:.3f})")
        else:
            r, l = top_bottom(ref), top_bottom(lumi)
            ok = abs(r[0] - l[0]) <= LIMIT and abs(r[1] - l[1]) <= LIMIT
            print(f"  {'OK' if ok else 'FINDING'} {name}: red top/bottom reference {r[0]:.3f}/{r[1]:.3f}, "
                  f"LumiViz {l[0]:.3f}/{l[1]:.3f}")
        error_text += 0 if ok else 1
    print(f"{len(montages) - error_text}/{len(montages)} match")
    return 0 if error_text == 0 else 1


sys.exit(main())
