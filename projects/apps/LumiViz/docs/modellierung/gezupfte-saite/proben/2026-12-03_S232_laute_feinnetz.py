"""S232, LK5 a — die Fassung der dritten Suche S231 am Netz des Koerpers (5 kHz) und eine enge Nachsuche dort.

Befund: am Netz fuer 1,5 kHz (Suche S231) hat die Fassung die Schaerfe 1,524, am Netz fuer 5 kHz 2,43 — die zweite Mode
des Paars um 480 Hz liegt 0,8 % tiefer (489,4 statt 493,3 Hz) und die Breite bei 476 Hz waechst von +46 auf +73 %.

Aufruf (vom Projekt-Root):
    python -X utf8 -B <dieses Skript> fall <ordner> [<x1,...,x13>]        (eine Fassung am Netz fuer 5 kHz berichten;
                                                                          ohne Werte die aus suche3_beste.txt)
    python -X utf8 -B <dieses Skript> nachsuche <ordner> [--anteil A] [--generationen N] [--groesse P] [--prozesse K]
        Differentialevolution um die Fassung der dritten Suche, je freie Groesse +-A (Vorgabe 0,1) ihrer Spanne aus
        `RAUM` des Geruests S231, Holz fest, Rand frei; Moden bis 1,5 kHz am Netz fuer 5 kHz (`--mesh-to 5000`).
Messkette, Zielgroessen und Daempfung (alpha = b f + c, Guete der Luft je Fassung angepasst) wie im Geruest S231.
"""
import importlib.util
import json
import os
import pathlib
import subprocess
import sys

import numpy as np
from scipy.optimize import differential_evolution

ROOT = pathlib.Path.cwd()
HIER = pathlib.Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("su", HIER / "2026-12-02_S231_laute_suche.py")
su = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(su)
BESTE = HIER / "2026-12-02_S231_laute_suche" / "suche3_beste.txt"


def rechne(x, ordner, name):
    plan = ordner / f"{name}.lvinstbodyplan"
    plan.write_text(json.dumps(su.plan_aus(x), indent=1) + "\n", encoding="utf-8", newline="\n")
    koerper = plan.with_suffix(".lvinstbody")
    r = subprocess.run([str(su.TOOL), str(plan), "--to", "1500", "--mesh-to", "5000", "--statistics-to", "0",
                        "--out", str(koerper)], capture_output=True, text=True)
    if r.returncode:
        return None
    moden = json.load(open(koerper, encoding="utf-8"))["modes"]
    fn = np.array([m["f"] for m in moden])
    phi2 = np.array([(0.5 * (m["bridge"][6] + m["bridge"][7])) ** 2 for m in moden])
    luft = np.array([m.get("airShare", 0.0) for m in moden])
    return fn, phi2, luft


class Ziel:
    def __init__(self, ordner):
        self.ordner = ordner

    def __call__(self, x):
        x = su.voll(x, True, True)
        m = rechne(x, self.ordner, f"p{os.getpid()}")
        if m is None:
            return 50.0
        s, *_ = su.beste_daempfung(*m)
        with open(self.ordner / "verlauf.tsv", "a", encoding="utf-8") as fh:
            fh.write(f"{s:.4f}\t" + "\t".join(f"{v:.6g}" for v in x) + "\n")
        return s


def bericht(x, ordner):
    m = rechne(x, ordner, "fall")
    s, b, c, q = su.beste_daempfung(*m)
    mittel, sp, br = su.ziele(m[0], m[1], su.eta_aus(m[0], m[2], b, c, q))
    print("Fassung: " + ", ".join(f"{k} {v:.6g}" for k, v in zip([r[0] for r in su.RAUM], x)))
    print(f"Daempfung b {b:.5f} c {c:.3f} 1/s, Guete der Luft {q:.2f}; Schaerfe {s:.3f} (Netz 5 kHz)")
    print("Baender 100-1000 Hz (dB): " + " ".join(f"{v:+.2f}" for v in mittel))
    print("Spitzen: " + "  ".join(f"{z[0]:.0f} Hz {a:+.2f} % {d:+.2f} dB" for z, (a, d) in zip(su.ZIELE, sp)))
    print("Breiten 132 / 341 / 476 Hz: " + " ".join(f"{v:+.1f} %" for v in br))
    print("Moden bis 700 Hz: " + " ".join(f"{f:.1f}" for f in m[0] if f <= 700))


def main():
    a = sys.argv[1:]
    ordner = pathlib.Path(a[1])
    ordner.mkdir(parents=True, exist_ok=True)
    start = [float(v) for v in BESTE.read_text(encoding="utf-8").strip().split(",")]
    if a[0] == "fall":
        bericht([float(v) for v in a[2].split(",")] if len(a) > 2 else start, ordner)
        return
    opt = {k: a[a.index(k) + 1] for k in ("--anteil", "--generationen", "--groesse", "--prozesse") if k in a}
    anteil = float(opt.get("--anteil", 0.1))
    gesucht = su.frei(True, True)
    x0 = [v for (n, *_), v in zip(su.RAUM, start) if n in [g[0] for g in gesucht]]
    grenzen = [(max(lo, v - anteil * (hi - lo)), min(hi, v + anteil * (hi - lo))) for (_, lo, hi, _), v in zip(gesucht, x0)]
    x0 = [min(max(v, lo + 1e-9 * (hi - lo)), hi - 1e-9 * (hi - lo)) for v, (lo, hi) in zip(x0, grenzen)]
    from multiprocessing import Pool
    with Pool(int(opt.get("--prozesse", 6))) as pool:
        r = differential_evolution(Ziel(ordner), grenzen, maxiter=int(opt.get("--generationen", 10)),
                                   popsize=int(opt.get("--groesse", 8)), seed=1, workers=pool.map, updating="deferred",
                                   polish=False, tol=0.0, init="sobol", x0=x0)
    print(f"beste Schaerfe {r.fun:.3f} nach {r.nfev} Rechnungen (Netz 5 kHz, +-{anteil} der Spanne)")
    x = su.voll(r.x, True, True)
    (ordner / "beste.txt").write_text(",".join(f"{v:.6g}" for v in x) + "\n", encoding="utf-8")
    bericht(x, ordner)


if __name__ == "__main__":
    main()
