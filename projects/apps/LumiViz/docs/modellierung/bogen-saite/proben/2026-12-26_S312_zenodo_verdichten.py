# S312 (36-3): die Messdaten Zenodo 17782538 (Lampis, Chatziioannou, Scavone; CC BY 4.0) in einem Durchlauf lesen und je
# Messpunkt verdichten. Das Archiv ist ein einziger Block (73,5 GB entpackt): es wird nicht entpackt, sondern mit
# "7z x -so" gestreamt; die Dateigrenzen kommen aus der Liste ("7z l <archiv> > liste.txt").
# Je Ordner v1 bis v4 entsteht <ziel>_<ordner>.npz mit
#   beta[n], fenster[n,2] (Takte des gehaltenen Teils aus timestamp_N.csv), kraft[n] und vb[n] (Mittel im Fenster),
#   steg[n, 20000] (Stegkraft im Fenster, 50 kHz, float32), ganz[n, m] (Stegkraft des ganzen Strichs, auf 10 kHz gemittelt),
#   vlauf[n, k] (Bogengeschwindigkeit, auf 100 Hz gemittelt), flauf[n, k] (Bogenkraft, 100 Hz), nummer[n].
# Spalten von whole_N.csv: Bogenkraft N, Bogengeschwindigkeit m/s, Stegkraft N, Sattelkraft N; 50 kHz.
# Aufruf: python 2026-12-26_S312_zenodo_verdichten.py <liste.txt> <archiv.7z> <ziel>
import re
import subprocess
import sys
import time

import numpy as np

RATE = 50000
NF = 20000


def main():
    liste, archiv, ziel = sys.argv[1], sys.argv[2], sys.argv[3]
    dateien = []
    for z in open(liste, encoding="utf-8", errors="replace"):
        m = re.match(r"^\d{4}-\d\d-\d\d \d\d:\d\d:\d\d \.{4}A\s+(\d+)\s+(?:\d+\s+)?(\S.*)$", z.rstrip())
        if m:
            dateien.append((m.group(2).replace("\\", "/"), int(m.group(1))))
    p = subprocess.Popen([r"C:\Program Files\7-Zip\7z.exe", "x", "-so", archiv], stdout=subprocess.PIPE, bufsize=1 << 22)
    t0 = time.time()
    ordner_jetzt, daten = None, None

    def schliesse():
        if daten is None:
            return
        nummern = sorted(daten["whole"].keys())
        n = len(nummern)
        m_ganz = max(len(daten["whole"][k][1]) for k in nummern)
        m_lauf = max(len(daten["whole"][k][2]) for k in nummern)
        steg = np.zeros((n, NF), dtype=np.float32)
        ganz = np.zeros((n, m_ganz), dtype=np.float32)
        vlauf = np.zeros((n, m_lauf), dtype=np.float32)
        flauf = np.zeros((n, m_lauf), dtype=np.float32)
        beta, kraft, vb = np.zeros(n), np.zeros(n), np.zeros(n)
        fenster = np.zeros((n, 2), dtype=np.int64)
        for i, k in enumerate(nummern):
            s, g, v, f, kr, vv = daten["whole"][k]
            steg[i, : len(s)] = s
            ganz[i, : len(g)] = g
            vlauf[i, : len(v)] = v
            flauf[i, : len(f)] = f
            kraft[i], vb[i] = kr, vv
            beta[i] = daten["beta"].get(k, np.nan)
            fenster[i] = daten["timestamp"].get(k, (0, 0))
        np.savez(f"{ziel}_{ordner_jetzt}.npz", beta=beta, kraft=kraft, vb=vb, fenster=fenster, steg=steg, ganz=ganz, vlauf=vlauf,
                 flauf=flauf, nummer=np.array(nummern))
        print(f"{ordner_jetzt}: {n} Punkte, vb Median {np.median(vb):.4f} m/s, Kraft {kraft.min():.3f} bis {kraft.max():.3f} N, "
              f"beta {np.nanmin(beta):.4f} bis {np.nanmax(beta):.4f}; {time.time() - t0:.0f} s", flush=True)

    for name, groesse in dateien:
        roh = p.stdout.read(groesse)
        if len(roh) != groesse:
            print("Strom zu kurz bei", name, flush=True)
            break
        teile = name.split("/")
        ordner, datei = teile[-2], teile[-1]
        if ordner != ordner_jetzt:
            schliesse()
            ordner_jetzt, daten = ordner, {"beta": {}, "timestamp": {}, "whole": {}}
        art, nr = re.match(r"([a-z]+)_(\d+)\.csv", datei).groups()
        nr = int(nr)
        if art == "beta":
            daten["beta"][nr] = float(roh.decode("ascii").strip())
        elif art == "timestamp":
            a, b = roh.decode("ascii").strip().split(",")
            daten["timestamp"][nr] = (int(float(a)), int(float(b)))
        else:
            x = np.loadtxt(roh.decode("ascii").splitlines(), delimiter=",", dtype=np.float32)
            a, b = daten["timestamp"].get(nr, (len(x) - NF, len(x)))
            a = max(0, min(a, len(x) - 1))
            b = max(a + 1, min(b, len(x)))
            s = x[a:b, 2][:NF]
            m5 = (len(x) // 5) * 5
            g = x[:m5, 2].reshape(-1, 5).mean(axis=1)
            m500 = (len(x) // 500) * 500
            v = x[:m500, 1].reshape(-1, 500).mean(axis=1)
            f = x[:m500, 0].reshape(-1, 500).mean(axis=1)
            daten["whole"][nr] = (s, g, v, f, float(x[a:b, 0].mean()), float(x[a:b, 1].mean()))
    schliesse()
    p.kill()
    print("fertig nach", round(time.time() - t0), "s", flush=True)


if __name__ == "__main__":
    main()
