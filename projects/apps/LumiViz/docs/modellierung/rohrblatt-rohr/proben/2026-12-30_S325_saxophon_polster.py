"""RO11: absorption of the pads with all holes in place, against the Q of the five alto curves and the heights of tenor and soprano.

Usage: python 2026-12-30_S325_saxophon_polster.py <2026-12-30_S325_saxophon_wege.py> <folder with UNSW_Imped*Sax.xlsx> <folder with the svg pages>
"""
import importlib.util, io, contextlib, pathlib, sys
from concurrent.futures import ProcessPoolExecutor
import numpy as np
W = sys.argv[1]
spec = importlib.util.spec_from_file_location("wege", W)
w = importlib.util.module_from_spec(spec); spec.loader.exec_module(w)
PADS = (0.0, 0.006, 0.008, 0.010, 0.012, 0.014, 0.018)

def job(kind):
    with contextlib.redirect_stdout(io.StringIO()):
        s = w.built(kind)
    out = []
    if kind == "alto":
        curves = w.alto_curves(pathlib.Path(sys.argv[3]))
        f = np.arange(80, 1500, 0.5)
        for s.pad in PADS:
            e, first = [], []
            for label, m in curves.items():
                n = label.split()[0]
                p = w.R.peaks(f, s.z(f, w.OPEN[n], volume=0.0, start=s.neck + 0.002 if "Petersen" in label else 0.0), len(m))
                e += [20 * np.log10(a[2] / b[2]) for a, b in list(zip(p, m))[: 2 if "Petersen" in label else 3]]
                first.append("%d/%d" % (p[0][2], m[0][2]))
            out.append("alto %.3f  Q against measured, dB: mean %+.1f rms %.1f   first mode %s" % (s.pad, np.mean(e), np.sqrt(np.mean(np.square(e))), " ".join(first)))
    else:
        ref = w.measured(sys.argv[2], *{"soprano": ("UNSW_ImpedSopranoSax", s, 150), "tenor": ("UNSW_ImpedTenorSax", s, 80)}[kind])
        for s.pad in PADS:
            t = w.table(s)
            d = np.array([[20 * np.log10(t[n][i] / ref[n][i]) for i in (3, 4, 5)] for n in t if n in ref])
            q = np.array([20 * np.log10(t[n][6] / ref[n][6]) for n in t if n in ref])
            out.append("%s %.3f  heights dB mean %s rms %s   Q of mode 1 mean %+.1f rms %.1f" % (kind, s.pad, np.round(d.mean(0), 1), np.round(np.sqrt((d ** 2).mean(0)), 1), q.mean(), np.sqrt((q ** 2).mean())))
    return "\n".join(out)

if __name__ == "__main__":
    with ProcessPoolExecutor(3) as pool:
        print("\n".join(pool.map(job, ["alto", "tenor", "soprano"])))
