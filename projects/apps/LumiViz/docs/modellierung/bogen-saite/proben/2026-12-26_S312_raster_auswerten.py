# S312 (36-3): ein Raster des Pruefstands (beta x Kraft) klassifizieren und als Text und Bild ablegen.
# Aufruf: python 2026-12-26_S312_raster_auswerten.py <praefix> [<bild.png>]
# Eingabe: <praefix>.tsv und <praefix>_steg.f32 aus "pruefstand raster".
import importlib.util
import os
import sys

import numpy as np

hier = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location("regime", os.path.join(hier, "2026-12-26_S312_regime.py"))
regime = importlib.util.module_from_spec(spec)
spec.loader.exec_module(regime)


def lies(praefix):
    with open(praefix + ".tsv", encoding="utf-8") as f:
        kopf = dict(p.split("=") for p in f.readline().strip("# \n").split())
        f.readline()
        zeilen = [z.split("\t") for z in f.read().strip().split("\n")]
    nb = max(int(z[0]) for z in zeilen) + 1
    nk = max(int(z[1]) for z in zeilen) + 1
    betas = np.zeros(nb)
    kraefte = np.zeros(nk)
    for z in zeilen:
        betas[int(z[0])] = float(z[2])
        kraefte[int(z[1])] = float(z[3])
    nf = int(kopf["nfenster"])
    steg = np.fromfile(praefix + "_steg.f32", dtype=np.float32).reshape(nb, nk, nf)
    return kopf, betas, kraefte, steg


def klassen(praefix):
    kopf, betas, kraefte, steg = lies(praefix)
    fs, f0, z0, vb = float(kopf["fs"]), float(kopf["f0"]), float(kopf["Z0"]), float(kopf["vb"])
    k = np.empty((len(betas), len(kraefte)), dtype="<U1")
    for ib, b in enumerate(betas):
        for ik in range(len(kraefte)):
            k[ib, ik] = regime.klassifiziere(steg[ib, ik], fs, f0, b, vb, z0)
    return kopf, betas, kraefte, k


def als_text(betas, kraefte, k):
    zeilen = []
    for ik in range(len(kraefte) - 1, -1, -1):
        zeilen.append(f"{kraefte[ik]:7.3f}  " + " ".join(k[ib, ik] for ib in range(len(betas))))
    zeilen.append("  beta   " + " ".join(f"{b:.2f}"[-1] for b in betas))
    return "\n".join(zeilen)


def main():
    praefix = sys.argv[1]
    kopf, betas, kraefte, k = klassen(praefix)
    print("#", " ".join(f"{a}={b}" for a, b in kopf.items()))
    print(als_text(betas, kraefte, k))
    np.savez(praefix + "_klassen.npz", betas=betas, kraefte=kraefte, klassen=k)
    if len(sys.argv) > 2:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        zeichen = {"H": ("s", "none", "k"), "S": ("*", "k", "k"), "M": ("x", "k", "k"), "R": ("+", "k", "k"), "A": ("v", "none", "k"),
                   "K": (".", "k", "k"), "U": ("o", "none", "0.5")}
        fig, ax = plt.subplots(figsize=(6, 5.5))
        for ib, b in enumerate(betas):
            for ik, kr in enumerate(kraefte):
                m, fc, ec = zeichen[k[ib, ik]]
                ax.plot(b, kr, m, mfc=fc, mec=ec, ms=5, mew=1)
        bb = np.array([betas[0], betas[-1]])
        if kopf.get("saite") == "D3":
            ax.plot(bb, 0.00086 / bb ** 2, "r-", lw=2)
            ax.plot(bb, 0.13 / bb, "r-", lw=2)
        ax.set_xscale("log")
        ax.set_yscale("log")
        ax.set_ylim(kraefte[0] * 0.9, kraefte[-1] * 1.1)
        ax.set_xlabel("beta")
        ax.set_ylabel("Bogenkraft (N)")
        ax.set_title(os.path.basename(praefix))
        fig.tight_layout()
        fig.savefig(sys.argv[2], dpi=90)


if __name__ == "__main__":
    main()
