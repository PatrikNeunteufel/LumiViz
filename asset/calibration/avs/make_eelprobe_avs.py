# -*- coding: utf-8 -*-
"""Test bench: does EVERY EEL function in LumiViz return the same value as in AVS? (S74)

Usage:
  python make_eelprobe_avs.py <target folder>
  python compare_avsref.py <target folder>/*.avs --frames 2 --size 320x240 --beat-period 30 --out <out>

Why
---
A single wrong function value skews a whole preset without showing where it
comes from. In S74 exactly one function (`atan`) rendered a preset completely
black — on the REFERENCE side, due to linker damage in the JIT. Such cases
are only found by measuring all functions individually instead of
suspecting them in presets.

All 40 functions that AVS knows are covered: 33 from the ns-eel core table
(`nseel-compiler.c` fnTable1) and 7 that AVS registers itself
(`avs_eelif.cpp:215-222`).

Method
------
Per function one SuperScope with `n` points running from left to right —
each point samples the function at a different position of its domain. A
difference at ANY position thus becomes visible, not only at one
sample point.

The function value is normalized to 0..1 and then encoded **across three channels**:

    red = v · green = frac(v·256) · blue = frac(v·65536)

This yields about 24 bits instead of the 8 bits of a single channel — a resolution
of about 1e-7 instead of 1/255. The encoding itself uses only `*`, `-` and `floor`, so
that it does not become the object of measurement itself.

Not comparable (with the reason in the entry): `rim` (random),
`setmousepos` (side effect without a return value), `getkbmouse` (input device).
These are generated anyway — they must at least run without crashing.
"""
import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from make_grid_avs import SIG, superscope_entry   # noqa: E402

# Per entry: (preparation, result expression, normalization to 0..1, remark)
# `i` runs 0..1 over the points. `t` is the argument, `r` the result.
PROBES = {
    # --- Core table nseel-compiler.c fnTable1 --------------------------------------
    "sin":      ("t=i*6.28318-3.14159", "sin(t)",           "(r+1)/2",        ""),
    "cos":      ("t=i*6.28318-3.14159", "cos(t)",           "(r+1)/2",        ""),
    "tan":      ("t=i*2-1",             "tan(t)",           "(r+2)/4",        "Pole gemieden"),
    "asin":     ("t=i*2-1",             "asin(t)",          "(r+1.5708)/3.14159", ""),
    "acos":     ("t=i*2-1",             "acos(t)",          "r/3.14159",      ""),
    "atan":     ("t=i*20-10",           "atan(t)",          "(r+1.5708)/3.14159", "S74-Befund"),
    "atan2":    ("t=i*2-1",             "atan2(t,0.5)",     "(r+3.14159)/6.28318", ""),
    "sqr":      ("t=i*2-1",             "sqr(t)",           "r",              ""),
    "sqrt":     ("t=i*4",               "sqrt(t)",          "r/2",            ""),
    "pow":      ("t=i*2",               "pow(t,3)",         "r/8",            ""),
    "exp":      ("t=i*4-2",             "exp(t)",           "r/7.4",          ""),
    "log":      ("t=i*9.9+0.1",         "log(t)",           "(r+2.303)/4.606", "S74-Befund"),
    "log10":    ("t=i*99+1",            "log10(t)",         "r/2",            ""),
    "abs":      ("t=i*2-1",             "abs(t)",           "r",              ""),
    "min":      ("t=i*2-1",             "min(t,0.25)",      "(r+1)/2",        ""),
    "max":      ("t=i*2-1",             "max(t,0.25)",      "(r+1)/2",        ""),
    "sigmoid":  ("t=i*8-4",             "sigmoid(t,1)",     "(r+1)/2",        ""),
    "sign":     ("t=i*2-1",             "sign(t)",          "(r+1)/2",        ""),
    "band":     ("t=i*2-1",             "band(t,1)",        "r",              ""),
    "bor":      ("t=i*2-1",             "bor(t,0)",         "r",              ""),
    "bnot":     ("t=i*2-1",             "bnot(t)",          "r",              ""),
    "equal":    ("t=floor(i*4)/4",      "equal(t,0.5)",     "r",              ""),
    "below":    ("t=i*2-1",             "below(t,0.25)",    "r",              ""),
    "above":    ("t=i*2-1",             "above(t,0.25)",    "r",              ""),
    "floor":    ("t=i*10-5",            "floor(t)",         "(r+5)/10",       ""),
    "ceil":     ("t=i*10-5",            "ceil(t)",          "(r+5)/10",       ""),
    "invsqrt":  ("t=i*4+0.25",          "invsqrt(t)",       "r/2",
                 "NAEHERUNG (Bit-Trick + 1 Newton) — kleine Abweichung erwartet"),
    "if":       ("t=i*2-1",             "if(above(t,0),t,0-t)", "r",          ""),
    "assign":   ("t=i*2-1;q=0",         "assign(q,t)",      "(r+1)/2",        ""),
    # AVS-LEGAL form: NO assignment inside the argument. The first version used
    # `exec2(q=t*2,q+1)` — the AVS parser rejects that, the reference computed
    # nothing at all, and the probe measured the grammar instead of the function (S74).
    "exec2":    ("t=i*2-1",             "exec2(t,t*0.5)",      "(r+1)/2",     ""),
    "exec3":    ("t=i*2-1",             "exec3(t,t*2,t*0.25)", "(r+1)/2",     ""),
    "loop":     ("t=i*2-1",             "exec2(loop(4,t),t)",  "(r+1)/2",
                 "NUR mit wirkungslosem Rumpf pruefbar: AVS laesst im "
                 "Schleifenrumpf keine Zuweisung zu, und ohne Zuweisung kann "
                 "`loop` nichts ansammeln — die Funktion ist in AVS-EEL "
                 "praktisch unbenutzbar"),
    "rand":     ("t=i",                 "rand(2)*0",        "r",
                 "ZUFALL — Wert nicht vergleichbar, hier auf 0 gezwungen; "
                 "geprueft wird nur, dass beide Seiten laufen"),
    # --- Registered by AVS, avs_eelif.cpp:215-222 ----------------------------------
    "getosc":   ("t=i",                 "getosc(t,0.1,0)",  "(r+1)/2",
                 "haengt am synthetischen Audio — beide Seiten erzeugen es gleich"),
    "getspec":  ("t=i",                 "getspec(t,0.1,0)", "r",
                 "haengt am synthetischen Audio"),
    "gettime":  ("t=0",                 "gettime(0)*0",     "r",
                 "WANDUHR — mit *0 neutralisiert; --tick-hz macht sie zur Frame-Uhr"),
    "getkbmouse": ("t=i",               "getkbmouse(1)",    "(r+1)/2",
                   "EINGABEGERAET — ohne Maus/Tastatur auf beiden Seiten 0"),
    "setmousepos": ("t=i",              "exec2(setmousepos(0,0),t)", "(r+1)/2",
                    "SEITENEFFEKT ohne sinnvollen Rueckgabewert — geprueft wird "
                    "nur, dass der Aufruf nicht stoert"),
    "megabuf":  ("t=i;q=0",             "exec2(assign(megabuf(8),t),megabuf(8))", "r",
                 "Speicherzugriff"),
    "gmegabuf": ("t=i;q=0",             "exec2(assign(gmegabuf(8),t),gmegabuf(8))", "r",
                 "globaler Speicher"),
}


def probe_code(preparation: str, expression: str, norm: str, points: int) -> tuple:
    """SuperScope that samples the function across the image width.

    Horizontal pass (x from -1 to 1, y fixed), so that each column shows a
    different position of the domain. The color carries the value.
    """
    init = f"n={points}"
    point = (f"{preparation};"
             f"r={expression};"
             f"v={norm};"
             "v=if(below(v,0),0,if(above(v,1),1,v));"
             "x=i*2-1;y=0;"
             "red=v;"
             "g2=v*256;green=g2-floor(g2);"
             "b2=v*65536;blue=b2-floor(b2)")
    return point, "", "", init


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("target", type=Path)
    ap.add_argument("--points", type=int, default=320,
                    help="sampling points per function (default 320 = one per column)")
    args = ap.parse_args()

    args.target.mkdir(parents=True, exist_ok=True)
    for name, (vorb, expression, norm, remark) in sorted(PROBES.items()):
        point, frame, beat, init = probe_code(vorb, expression, norm, args.points)
        entry = superscope_entry(point, frame, beat, init, drawmode=0)  # Points
        (args.target / f"eel_{name}.avs").write_bytes(SIG + b"\x00" + entry)
        if remark:
            print(f"  eel_{name:<12} {remark}")
    print(f"{len(PROBES)} function probes -> {args.target}")
    print("Expected: all ~0 against AvsRef. Exceptions are named above.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
