import sys
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ordner = sys.argv[1]
ziel = sys.argv[2]
fig, ax = plt.subplots(8, 2, figsize=(16, 22), sharex=True)
for zeile, n in enumerate(range(2, 10)):
    for spalte, mal in enumerate(["1.5", "3"]):
        a = ax[zeile, spalte]
        for filt, farbe in (("2048", "tab:red"), ("8192", "tab:blue")):
            d = np.loadtxt(f"{ordner}/alphorn_n{n}_{mal}A_{filt}.csv", delimiter=",", skiprows=1)
            a.plot(d[:, 0], d[:, 1], lw=0.4, color=farbe, label=filt)
        a.set_title(f"Spitze {n}, {mal} x A", fontsize=9)
        a.grid(alpha=0.3)
        if zeile == 0 and spalte == 0:
            a.legend(fontsize=8)
        for g in (0.25, 0.40, 0.55, 0.70):
            a.axvline(g, color="gray", lw=0.5, ls=":")
ax[-1, 0].set_xlabel("s")
ax[-1, 1].set_xlabel("s")
fig.tight_layout()
fig.savefig(ziel, dpi=70)
