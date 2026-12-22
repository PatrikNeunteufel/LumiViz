"""S304, 31g — Register des Cembalos: Zupfpunkt und Kraft des 4', zweites 8', mitschwingende Register.

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> <harpsichord_4fuss.lvinstbody> [<Prozesse>]

Setzt `2026-11-16_S200_cembalo_register.py` fort (Rechenweg `ton_viele`, Koerper aus `2026-11-16_S200_cembalo_4fuss_plan.py`
und InstrumentBodyTool --to 5000). Neu gegen S200:
- Kraft des 8' nach KQ30 a: 1,07 N an C4, -2,8 dB je Oktave (S200: 2 N ueberall).
- Zupfpunkt des 4' nach Fletcher & Beebe 2010 Abb. 8.4 (Ruckers-Nachbau; abgelesen, Bericht S202 Abschnitt 5a): der Anteil des
  8' derselben Taste am Taskin mal dem Verhaeltnis der Anteile 4' / 8' dort. „alt" ist die Regel aus S200.
- Kraft des 4': gleich dem 8' und -4,9 dB (Di Veroli 2012, an der Taste gewogen, ein Instrument).
- Mitschwingen: ein abgeschaltetes Register zupft nicht, seine Springer heben mit der Taste trotzdem die Daempfer.
Ziele: 4' gegen 8' rund -2 dB, 8' + 4' gegen 8' rund +2 dB (Fletcher & Beebe 2010 S. 132-133: 70 / 68 / 72 dB(A)).
Schreibt nichts.
"""
import importlib.util
import multiprocessing as mp
import os
import pathlib
import sys

os.environ.setdefault("OPENBLAS_NUM_THREADS", "2")
import numpy as np  # noqa: E402

HIER = pathlib.Path(__file__).resolve()
spec = importlib.util.spec_from_file_location("register_s200", HIER.parent / "2026-11-16_S200_cembalo_register.py")
r = importlib.util.module_from_spec(spec)
spec.loader.exec_module(r)
ps = r.ps

FB = [(36, 0.09 / 0.10), (48, 0.11 / 0.12), (60, 0.15 / 0.15), (72, 0.28 / 0.25), (84, 0.48 / 0.35)]
SPALTEN = ["8' I", "8' II +", "8' II -", "8'+8'", "4' alt", "4' FB", "4' FB -4,9", "8'+4'", "8'+8'+4'", "8' I, II+4' schwingen mit"]


def kraft(taste):
    return 1.07 * 10 ** (-2.8 / 20 * (taste - 60) / 12)


def acht(taste, plus=0.0, cent=0.0):
    s = r.acht(taste, plus, cent)
    s["d"] *= kraft(taste) / ps.CEMBALO_KRAFT
    return s


def vier(taste, alt=False, db=0.0):
    s = r.vier(taste)
    L, T = s["L"], s["sa"]["T"]
    if alt:
        zupf = L - s["xp"]
    else:
        _, L8, xp8, *_ = ps.cembalo_taste(taste)
        zupf = L * min((L8 - xp8) / L8 * float(np.interp(taste, [f[0] for f in FB], [f[1] for f in FB])), 0.5)
    F = kraft(taste) * 10 ** (db / 20)
    s["xp"], s["d"] = L - zupf, F * zupf * (L - zupf) / (T * L)
    return s


def stumm(s):
    return {**s, "d": 0.0}


def lade(datei):
    global KP, W, TAN
    ps.KOERPER = pathlib.Path(datei).resolve().parent
    KP = ps.lade_koerper(pathlib.Path(datei).stem)
    W = ps.frequenzen()
    TAN = ps.richtung_tan(KP["f"])


def rechne(taste):
    p8, p4 = KP["tasten"].index(taste), KP["tasten"].index(taste + 100)
    Y, H = ps.koerper_matrix(KP, W, TAN, [p8, p8, p4])
    a, b = acht(taste, 0.0, 1.0), acht(taste, r.REIHE, -1.0)
    v = vier(taste, db=-4.9)

    def laut(saiten, orte):
        idx = [k for o in orte for k in (2 * o, 2 * o + 1)]
        x = ps.zeit(r.ton_viele(saiten, Y[:, idx][:, :, idx], H[:, idx], W))
        return ps.momentary_max(x)

    return taste, [laut([acht(taste)], [0]), laut([acht(taste, r.REIHE)], [0]), laut([acht(taste, -r.REIHE)], [0]), laut([a, b], [0, 1]),
                   laut([vier(taste, alt=True)], [2]), laut([vier(taste)], [2]), laut([v], [2]), laut([acht(taste), v], [0, 2]),
                   laut([a, b, v], [0, 1, 2]), laut([a, stumm(b), stumm(v)], [0, 1, 2])]


if __name__ == "__main__":
    datei, prozesse = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 5
    with mp.Pool(prozesse, initializer=lade, initargs=(datei,)) as pool:
        zeilen = sorted(pool.imap_unordered(rechne, range(29, 90, 4)))
    print("Lautheit (Momentary-Maximum, LUFS)\nTaste | " + " | ".join(SPALTEN))
    for taste, l in zeilen:
        print(f"{taste:3d} | " + " | ".join(f"{x:6.1f}" for x in l))
    m = np.array([l for _, l in zeilen])
    print("\nSpalte: Median gegen 8' I (kleinster, groesster); Spanne ueber den Umfang")
    for i, n in enumerate(SPALTEN):
        d = m[:, i] - m[:, 0]
        print(f"{n:26s} {np.median(d):+5.1f} LU ({d.min():+5.1f} … {d.max():+5.1f}); Spanne {np.ptp(m[:, i]):4.1f} LU")
    for t in (29, 41, 53, 65, 77, 89):
        v, w8 = vier(t, db=-4.9), acht(t)
        print(f"Taste {t}: 4' Zupf {1000 * (v['L'] - v['xp']):.0f} mm von {1000 * v['L']:.0f}, Auslenkung {1000 * v['d']:.2f} mm | 8' Zupf "
              f"{1000 * (w8['L'] - w8['xp']):.0f} mm von {1000 * w8['L']:.0f}, Auslenkung {1000 * w8['d']:.2f} mm")
