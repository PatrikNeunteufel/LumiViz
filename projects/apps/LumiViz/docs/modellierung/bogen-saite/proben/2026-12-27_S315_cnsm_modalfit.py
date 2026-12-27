# S315 (36-5): Modalfit der Stegadmittanz der drei CNSM-Violinen (Zenodo 18696786, CC BY 4.0).
#   Y(w) e^(i w tau) = Summe phi_j^2 * i w / (w_j^2 - w^2 + 2 i s_j w) + i w k      (phi in 1/sqrt(kg), k = Rest der hoeheren Moden)
# Das Residuum ist ein Quadrat, der Fit ist also von selbst passiv. Die Laufzeit tau der Messkette ist eine freie Groesse je Reihe.
# Start: Gipfel von Re Y (jede Mode ist dort eine Glocke); danach je Runde Moden dort dazu, wo der Fehler am groessten ist.
# Gegenprobe mit "probe": ein erfundener Koerper mit bekannten Moden, Laufzeit 1,2 ms und 0,5 dB Rauschen.
# Aufruf: python 2026-12-27_S315_cnsm_modalfit.py <CNSM-Ordner> <zielordner> [probe]
import json
import os
import pathlib
import sys
import time
from concurrent.futures import ProcessPoolExecutor

os.environ.setdefault("OPENBLAS_NUM_THREADS", "2")
import numpy as np
from scipy.optimize import least_squares
from scipy.signal import find_peaks

VON, BIS = 180.0, 6000.0
RASTER = np.arange(0, 7000, 1.5625)
BAENDER = [(180, 400), (400, 700), (700, 1500), (1500, 3000), (3000, 6000)]


def lies(wurzel, violine, phase):
    K = []
    for datei in sorted((pathlib.Path(wurzel) / "admittances" / f"Phase {phase}" / violine).glob("measurement_*.csv")):
        d = np.loadtxt(datei, delimiter=",", skiprows=1)
        K.append(np.interp(RASTER, d[:, 0], d[:, 1]) + 1j * np.interp(RASTER, d[:, 0], d[:, 2]))
    return np.array(K)


def fitte(f, Y, runden=7):
    w = 2 * np.pi * f
    g = 1 / np.abs(Y)

    def modell(p, n):
        wj, s, phi, k, tau = 2 * np.pi * p[:n], np.exp(p[n:2 * n]), p[2 * n:3 * n], p[-2], p[-1] * 1e-3
        N = wj ** 2 - w[:, None] ** 2 + 2j * s * w[:, None]
        B = 1j * w[:, None] / N
        v = np.exp(-1j * w * tau)
        return wj, s, phi, N, B, v, (B @ phi ** 2 + 1j * w * k * 1e-6) * v

    def res(p):
        d = (modell(p, (len(p) - 2) // 3)[-1] - Y) * g
        return np.concatenate([d.real, d.imag])

    def jac(p):
        n = (len(p) - 2) // 3
        wj, s, phi, N, B, v, M = modell(p, n)
        gv = (g * v)[:, None]
        J = np.concatenate([gv * (-B / N * 2 * wj * 2 * np.pi * phi ** 2), gv * (-B / N * 2j * w[:, None] * s * phi ** 2),
                            gv * B * 2 * phi, (gv[:, 0] * 1j * w * 1e-6)[:, None], (g * M * -1j * w * 1e-3)[:, None]], axis=1)
        return np.concatenate([J.real, J.imag])

    tau = 1.2
    Z = (Y * np.exp(1j * w * tau * 1e-3)).real
    i, _ = find_peaks(10 * np.log10(np.maximum(Z, 1e-7)), prominence=1.0)
    f0 = f[i]
    s0 = np.pi * f0 / 40
    p = np.concatenate([f0, np.log(s0), np.sqrt(np.maximum(Z[i], 1e-7) * 2 * s0), [0.0, tau]])
    for runde in range(runden):
        n = (len(p) - 2) // 3
        lo = np.concatenate([np.full(n, VON * 0.8), np.log(np.pi * p[:n] / 300), np.full(n, -np.inf), [0.0, 0.8]])
        hi = np.concatenate([np.full(n, BIS * 1.1), np.log(np.pi * p[:n] / 6), np.full(n, np.inf), [np.inf, 1.6]])
        l = least_squares(res, np.clip(p, lo + 1e-9, hi - 1e-9), jac=jac, bounds=(lo, hi), x_scale="jac", max_nfev=25)
        p = l.x
        if runde == runden - 1:
            break
        # Moden ohne Beitrag fallen weg, neue kommen an die groessten Fehlerstellen (mindestens 1,2 Halbwertsbreiten entfernt)
        beitrag = p[2 * n:3 * n] ** 2 / (2 * np.exp(p[n:2 * n]))
        ort = np.interp(p[:n], f, np.abs(Y))
        bleibt = beitrag / ort > 0.03
        q = [p[:n][bleibt], p[n:2 * n][bleibt], np.abs(p[2 * n:3 * n][bleibt])]
        d = np.abs(l.fun[:len(f)] + 1j * l.fun[len(f):])
        glatt = np.convolve(d, np.ones(7) / 7, mode="same")
        neu = [k for k in find_peaks(glatt, height=0.10, distance=8)[0]
               if np.min(np.abs(q[0] - f[k]), initial=1e9) > 1.2 * f[k] / 80]
        neu = sorted(neu, key=lambda k: -glatt[k])[:12]
        s = np.log(np.pi * f[neu] / 50)
        q = [np.append(q[0], f[neu]), np.append(q[1], s), np.append(q[2], np.sqrt(0.15 * np.abs(Y[neu]) * 2 * np.exp(s)))]
        p = np.concatenate(q + [p[-2:]])
    n = (len(p) - 2) // 3
    o = np.argsort(p[:n])
    return p[:n][o], np.exp(p[n:2 * n][o]), np.abs(p[2 * n:3 * n][o]), p[-2], p[-1], modell(p, n)[-1]


def rechne(auftrag):
    name, wurzel, violine, phase = auftrag
    t = time.time()
    if violine is None:
        rng = np.random.default_rng(3)
        fj = np.concatenate([[270, 400, 450, 530, 700, 800, 920], np.arange(1030, 9000, 60) + rng.uniform(-20, 20, 133)])
        qj, phi = rng.uniform(20, 60, len(fj)), np.abs(rng.normal(size=len(fj))) * 3 + 0.5
        w = 2 * np.pi * RASTER[:, None]
        rein = (1j * w / ((2 * np.pi * fj) ** 2 - w ** 2 + 2j * np.pi * fj / qj * w)) @ phi ** 2 * np.exp(-1j * w[:, 0] * 1.2e-3)
        K = np.array([rein * (1 + 0.04 * (rng.normal(size=len(rein)) + 1j * rng.normal(size=len(rein)))) for _ in range(4)])
    else:
        K = lies(wurzel, violine, phase)
    m = (RASTER >= VON) & (RASTER <= BIS)
    f, Y = RASTER[m], K.mean(axis=0)[m]
    fj_, s, phi_, k, tau, M = fitte(f, Y)
    zeilen = [f"== {name}: {len(fj_)} Moden, Laufzeit {tau:.3f} ms, Rest k {k:.2f}e-6 s^2/kg, {time.time() - t:.0f} s"]
    for a, b in BAENDER:
        q = (f >= a) & (f < b)
        db = 20 * np.log10(np.abs(M[q]) / np.abs(Y[q]))
        streu = 20 * np.log10(np.abs(K[:, m][:, q]) / np.abs(Y[q]))
        zeilen.append(f"   {a:4d}-{b:4d} Hz: Fit gegen Mittel {np.sqrt(np.mean(db ** 2)):.2f} dB, Messungen gegen Mittel "
                      f"{np.sqrt(np.mean(streu ** 2)):.2f} dB, Moden {np.sum((fj_ >= a) & (fj_ < b))}, "
                      f"Guete Median {np.median(np.pi * fj_[(fj_ >= a) & (fj_ < b)] / s[(fj_ >= a) & (fj_ < b)]):.0f}")
    zeilen.append("   " + ", ".join(f"{a:.1f} Hz Q {np.pi * a / b:.0f} phi {c:.2f}" for a, b, c in zip(fj_, s, phi_) if a < 1100))
    if violine is None:
        zeilen.append("   WAHR " + ", ".join(f"{a:.1f} Hz Q {b:.0f} phi {c:.2f}" for a, b, c in zip(fj, qj, phi) if a < 1100))
    daten = {"f": fj_.tolist(), "s": s.tolist(), "phi": phi_.tolist(), "k": k, "tauMs": tau}
    return name, zeilen, daten


if __name__ == "__main__":
    wurzel, ziel = sys.argv[1], pathlib.Path(sys.argv[2])
    auftraege = [("Gegenprobe", wurzel, None, 0)]
    if "probe" not in sys.argv[3:]:
        auftraege += [(f"{v} P{p}", wurzel, v, p) for v in ("Klimke", "Levaggi", "Stoppani") for p in (1, 2)]
    with ProcessPoolExecutor(4) as pool:
        ergebnis = {}
        for name, zeilen, daten in pool.map(rechne, auftraege):
            print("\n".join(zeilen), flush=True)
            ergebnis[name] = daten
    ziel.mkdir(parents=True, exist_ok=True)
    (ziel / "cnsm_moden.json").write_text(json.dumps(ergebnis, indent=1), encoding="utf-8")
