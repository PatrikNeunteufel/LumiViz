# S312 (36-3): die drei Reibgesetze Punkt fuer Punkt gegen die Messung Zenodo 17782538 (Cello-G-Saite, starre Enden, Roboterarm).
# Eingabe: <ziel>_v1.npz bis _v4.npz aus "…_zenodo_verdichten.py" und der gebaute Pruefstand.
# Je Ordner: Bogengeschwindigkeit und Beschleunigung aus dem gemessenen Verlauf, je Punkt beta und die gemittelte gemessene Kraft.
# Die Messung und die Rechnung laufen durch dieselbe Regime-Erkennung (Fenster des gehaltenen Teils) und dieselbe Einsatz-Messung
# (Stegkraft des ganzen Strichs, vom Beginn der Bogenbewegung an).
# Saite der Rechnung: G2 nach van Walstijn u. a. 2026 Tab. 1 (die gemessene Saite ist Typ B, T2, Nennton 98 Hz: nicht dieselbe).
# Aufruf: python 2026-12-26_S312_zenodo_vergleich.py <ziel> <pruefstand.exe> <arbeitsordner> [fs]
import importlib.util
import os
import subprocess
import sys

import numpy as np

hier = os.path.dirname(os.path.abspath(__file__))


def lade(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(hier, f"2026-12-26_S312_{name}.py"))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


regime = lade("regime")
einsatz = lade("einsatz")
Z0, F0 = 1.17469, 97.9023
GESETZE = ("klassisch", "rekonstruiert", "thermisch")


def gruppe(k):
    return "H" if k == "H" else ("S" if k == "S" else "x")


def grundton(x, rate):
    r = regime.autokorrelation(x, int(rate / 60))
    a = int(rate / 130)
    return rate / (a + int(np.argmax(r[a:])))


def main():
    ziel, exe, arbeit = sys.argv[1], sys.argv[2], sys.argv[3]
    fs = float(sys.argv[4]) if len(sys.argv) > 4 else 48000.0
    for ordner in ("v1", "v2", "v3", "v4"):
        pfad = f"{ziel}_{ordner}.npz"
        if not os.path.exists(pfad):
            continue
        d = np.load(pfad)
        beta, kraft, vb, steg, ganz, vlauf = d["beta"], d["kraft"], d["vb"], d["steg"], d["ganz"], d["vlauf"]
        n = len(beta)
        vziel = float(np.median(vb))
        # Verlauf des Bogens (100 Hz): Beginn, Beschleunigung zwischen 10 % und 90 % der Zielgeschwindigkeit
        vm = np.median(vlauf, axis=0)
        i10 = int(np.argmax(vm > 0.1 * vziel))
        i90 = int(np.argmax(vm > 0.9 * vziel))
        beschl = 0.8 * vziel / max(0.01, (i90 - i10) / 100.0)
        beginn = max(0.0, i10 / 100.0 - 0.1 * vziel / beschl)
        ende = float(np.median(d["fenster"][:, 1])) / 50000.0
        dauer = ende - beginn
        # Messung klassifizieren
        km = np.array([regime.klassifiziere(steg[i].astype(float), 50000.0, F0, beta[i], vb[i], Z0) for i in range(n)])
        hm = km == "H"
        f_gem = np.median([grundton(steg[i].astype(float), 50000.0) for i in np.where(hm)[0][:40]]) if hm.any() else float("nan")
        print(f"== {ordner}: {n} Punkte, Bogen {vziel:.4f} m/s, Beschleunigung {beschl:.2f} m/s^2, Beginn {beginn:.2f} s, gehalten bis {ende:.2f} s; "
              f"beta {beta.min():.3f} bis {beta.max():.3f}, Kraft {kraft.min():.2f} bis {kraft.max():.2f} N; Messung: Helmholtz {100 * hm.mean():.1f} %, "
              f"S {100 * np.mean(km == 'S'):.1f} %, Grundton der Helmholtz-Punkte {f_gem:.2f} Hz", flush=True)
        # Einsatz der Messung (ganz: 10 kHz), vom Beginn der Bogenbewegung
        a0 = int(beginn * 10000)
        em = np.full(n, np.nan)
        for i in np.where(hm)[0]:
            e = einsatz.einsatz(ganz[i, a0 : int(ende * 10000)].astype(float), 10000.0, F0, beta[i], vb[i], Z0)
            if e is not None:
                em[i] = e
        liste = os.path.join(arbeit, f"zen_{ordner}_punkte.txt")
        with open(liste, "w", encoding="ascii") as f:
            for i in range(n):
                f.write(f"{beta[i]:.6f} {max(0.01, kraft[i]):.6f} {max(0.005, vb[i]):.6f} {beschl:.4f} {dauer:.4f}\n")
        for g in GESETZE:
            aus = os.path.join(arbeit, f"zen_{ordner}_{g}")
            subprocess.run([exe, "punkte", "saite=G2", f"fs={fs:.0f}", f"gesetz={g}", f"liste={liste}", "fenster=0.4", "ganz=1", "ganzrate=12000",
                            "threads=10", f"aus={aus}"], check=True, stdout=subprocess.DEVNULL)
            with open(aus + ".tsv", encoding="utf-8") as f:
                kopf = dict(p.split("=") for p in f.readline().strip("# \n").split())
            nf, ng, rate = int(kopf["nfenster"]), int(kopf["nganz"]), float(kopf["ganzrate"])
            ss = np.fromfile(aus + "_steg.f32", dtype=np.float32).reshape(n, nf)
            sg = np.fromfile(aus + "_ganz.f32", dtype=np.float32).reshape(n, ng)
            ks = np.array([regime.klassifiziere(ss[i].astype(float), fs, F0, beta[i], vb[i], Z0) for i in range(n)])
            hs = ks == "H"
            gm = np.array([gruppe(k) for k in km])
            gs = np.array([gruppe(k) for k in ks])
            es = np.full(n, np.nan)
            for i in np.where(hs & hm)[0]:
                e = einsatz.einsatz(sg[i, : int(dauer * rate)].astype(float), rate, F0, beta[i], vb[i], Z0)
                if e is not None:
                    es[i] = e
            beide = np.isfinite(em) & np.isfinite(es)
            jac = (hm & hs).sum() / max(1, (hm | hs).sum())
            print(f"  {g:13s}: gleiche Gruppe {100 * np.mean(gm == gs):5.1f} %; Helmholtz ja/nein gleich {100 * np.mean(hm == hs):5.1f} %; "
                  f"Helmholtz Rechnung {100 * hs.mean():5.1f} % (Jaccard {jac:.2f}); nur Messung {int((hm & ~hs).sum())}, nur Rechnung {int((~hm & hs).sum())}; "
                  f"Einsatz an {int(beide.sum())} gemeinsamen Punkten: Messung Median {np.nanmedian(em[beide]) * 1e3 if beide.any() else float('nan'):.0f} ms, "
                  f"Rechnung {np.nanmedian(es[beide]) * 1e3 if beide.any() else float('nan'):.0f} ms", flush=True)
            np.savez(aus + "_klassen.npz", beta=beta, kraft=kraft, messung=km, rechnung=ks, einsatz_messung=em, einsatz_rechnung=es)


if __name__ == "__main__":
    main()
