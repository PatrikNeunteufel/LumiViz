"""S231, VG1 b — Suche des Lautenbauplans gegen die ganze Kurve aus Woodhouse 2021 Abb. 1 (LK1 a, LK2 a, LK3 a).

Aufruf (vom Projekt-Root):
    python -X utf8 -B <dieses Skript> suche <arbeitsordner> [--generationen N] [--groesse P] [--prozesse K] [--samen S]
                                            [--holz-fest]   (Holz wie heute: Kipppunkt von LK2 a, zweite Suche S231)
                                            [--rand]        (dazu die Drehfeder des Randes: LK4 a, dritte Suche S231)
    Fuer `fall` mit Rand: 13 Werte (der letzte lg der Drehfeder in N); mit 12 Werten ist der Rand eingespannt.
    python -X utf8 -B <dieses Skript> fall <arbeitsordner> <x1,x2,...>          (eine Fassung rechnen und berichten)

Die Basis ist die eingefrorene Kopie `2026-12-02_S231_laute_suche/make_laute_basis.py` (Stand des Repos zu Beginn der
Suche), nicht `asset/loop/instrument_bodies/make_laute.py`.

Zielgroessen (LK1 a), am Messpunkt der Quelle (Mittel der Stegpunkte von Chor 1 und 2) mit der Last der gedaempften
Saiten 2,47 N s/m:
  1. je Terzband 100-1000 Hz das Mittel Modell minus Messung <= 3 dB (die ganze Kurve, `..._laute_abb1_kurve.txt`);
  2. die vier Spitzen 132 / 277 / 341 / 476 Hz in Lage 5 % und Hoehe +-6 dB (KQ11 a);
  3. die Breite bei -3 dB der Spitzen 132 / 341 / 476 Hz auf +-30 % (gemessen 5,8 / 20,9 / 14,0 Hz).
Die Schaerfe einer Fassung ist die groesste Ueberschreitung, je Ziel in Einheiten seiner Schranke (<= 1: alles haelt).

Suchraum (LK2 a): Decke, Balken (Hoehe in der Mitte, an den Enden, Anteil des zweiten, Lage der zwei untersten),
Stegleiste (Masse, Hoehe), Anteil der Rose offen, Querwerte des Holzes E_y, G_xy, G_yz zwischen Sitka (Abdallah u. a.
2026 Tab. 1) und Fichte (Chabassier u. a. 2013 Tab. I); je Fassung dazu die Daempfung alpha = b f + c und die Guete
der Luft (LK3 a: Muendungsmodell, Guete 8 ... 60) — diese drei ohne neue Koerperrechnung, ueber
eta = (1 - Luftanteil) alpha / (2 pi f) + Luftanteil / Guete (wie `InstrumentBody`).
Moden bis 1,5 kHz, Netz fuer 1,5 kHz, ohne statistischen Teil; die beste Fassung danach am Netz fuer 5 kHz gegenpruefen.
"""
import importlib.util
import json
import math
import os
import pathlib
import subprocess
import sys

import numpy as np
from scipy.optimize import differential_evolution, minimize

ROOT = pathlib.Path.cwd()
HIER = pathlib.Path(__file__).resolve().parent
BASIS = HIER / "2026-12-02_S231_laute_suche" / "make_laute_basis.py"
TOOL = ROOT / "out/build/windows-ninja-release-clang/exec/InstrumentBodyTool/bin/Release/InstrumentBodyTool.exe"
KURVE = HIER / "2026-11-13_S197_laute_abb1_kurve.txt"
SAITEN = 2.47
ZIELE = [(132.2, -28.0), (277.1, -17.4), (340.6, -19.6), (475.6, -11.8)]
BREITE = {132.2: 5.8, 340.6: 20.9, 475.6: 14.0}

# Name, untere, obere Grenze, heute
RAUM = [
    ("dicke_mm", 1.4, 3.0, 1.8),
    ("balken_mm", 8.0, 20.0, 14.0),
    ("balken_ende_mm", 2.0, 8.0, 5.0),
    ("zweiter_anteil", 0.4, 1.0, 0.7),
    ("lage1_mm", -15.0, 15.0, 0.0),
    ("lage2_mm", -15.0, 15.0, 0.0),
    ("steg_g", 4.0, 25.0, 7.0),
    ("steg_hoehe_mm", 4.0, 14.0, 6.0),
    ("rose_offen", 0.5, 1.0, 0.85),
    ("ey_gpa", 0.65, 0.80, 0.80),
    ("gxy_gpa", 0.63, 0.66, 0.63),
    ("gyz_gpa", 0.030, 0.042, 0.030),
    # LK4 a (S231, dritte Suche): der Rand als Drehfeder, ein Wert fuer den ganzen Rand, lg(N). Ab 10^9 N aendert sich
    # nichts mehr, der eingespannte Rand ist es aber nicht (Deckenmode 358 gegen 366 Hz an der besten Fassung der zweiten
    # Suche) — den eingespannten Fall deckt die zweite Suche ab
    ("rand_lg_n", 4.0, 9.0, 9.0),
]

_ml = None


def basis():
    global _ml
    if _ml is None:
        spec = importlib.util.spec_from_file_location("ml", BASIS)
        _ml = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(_ml)
    return _ml


def plan_aus(x):
    ml = basis()
    p = dict(zip([r[0] for r in RAUM], x))
    ml.DICKE = p["dicke_mm"]
    h = p["balken_mm"]
    balken = [(128.0 + p["lage1_mm"], h), (190.0 + p["lage2_mm"], h * p["zweiter_anteil"])]
    balken += [(y, h) for y, _ in [(228.0, 0), (287.4, 0), (347.0, 0), (392.0, 0), (432.0, 0)]]
    ml.BALKEN = balken
    ml.BALKEN_ENDE = min(p["balken_ende_mm"], h * p["zweiter_anteil"] - 0.5)
    ml.ROSE_OFFEN = p["rose_offen"]
    ml.STEG_MASSE = p["steg_g"] / 1000.0
    ml.STEG_DICHTE = ml.STEG_MASSE / (p["steg_hoehe_mm"] / 1000.0 * ml.STEG_LAENGE / 1000.0 * ml.STEG_BREITE / 1000.0)
    plan = ml.baue(json.load(open(ROOT / ml.UMRISS, encoding="utf-8-sig")))
    holz = plan["materials"][0]
    holz["ey"], holz["gxy"], holz["gyz"] = p["ey_gpa"] * 1e9, p["gxy_gpa"] * 1e9, p["gyz_gpa"] * 1e9
    if "rand_lg_n" in p:
        plan["rim"] = {"support": "elastic", "rotationalStiffness": 10.0 ** p["rand_lg_n"],
                       "source": "search S231 (LK4 a): one rotational spring for the whole rim", "sections": []}
    return plan


_MESS = None


def messung():
    global _MESS
    if _MESS is None:
        m = np.array([[float(v) for v in z.split()[:2]] for z in open(KURVE, encoding="utf-8") if z[0] != "#"])
        m = m[np.argsort(m[:, 0])]
        sel = (m[:, 0] >= 100.0) & (m[:, 0] <= 1000.0)
        f, d = m[sel, 0], m[sel, 1]
        band = np.floor(np.log2(f / 100.0) * 3).astype(int)
        _MESS = (f, d, band, np.unique(band))
    return _MESS


F_FEIN = np.arange(110.0, 560.0, 0.1)


def kurve(f, fn, phi2, eta):
    om = 2 * np.pi * f[:, None]
    omn = 2 * np.pi * fn[None, :]
    s = (1j * om * phi2[None, :] / (omn * omn * (1 + 1j * eta[None, :]) - om * om)).sum(axis=1)
    s /= 1.0 + SAITEN * s
    return 20 * np.log10(np.abs(s))


def ziele(fn, phi2, eta):
    """(Baender, Spitzen [(Lage %, Hoehe dB)], Breiten [%])."""
    f, d, band, baender = messung()
    diff = kurve(f, fn, phi2, eta) - d
    mittel = np.array([diff[band == b].mean() for b in baender])
    y = kurve(F_FEIN, fn, phi2, eta)
    sp, br = [], []
    for zf, zd in ZIELE:
        k = np.where(np.abs(F_FEIN / zf - 1) <= 0.10)[0]
        i = k[np.argmax(y[k])]
        # eine Spitze, kein Rand des Fensters
        if i in (k[0], k[-1]):
            sp.append((100.0, 100.0))
            if zf in BREITE:
                br.append(1000.0)
            continue
        sp.append((100 * (F_FEIN[i] / zf - 1), y[i] - zd))
        if zf in BREITE:
            l, r = i, i
            while l > 0 and y[l] > y[i] - 3: l -= 1
            while r < len(F_FEIN) - 1 and y[r] > y[i] - 3: r += 1
            br.append(100 * ((F_FEIN[r] - F_FEIN[l]) / BREITE[zf] - 1))
    return mittel, sp, br


def schaerfe(mittel, sp, br):
    return max(np.max(np.abs(mittel)) / 3.0, max(abs(a) / 5.0 for a, _ in sp), max(abs(b) / 6.0 for _, b in sp),
               max(abs(c) / 30.0 for c in br))


def eta_aus(fn, luft, b, c, q):
    return (1 - luft) * (b * fn + c) / (2 * np.pi * fn) + luft / q


def beste_daempfung(fn, phi2, luft):
    """b, c, Guete: kleinste Schaerfe (Gitter, dann Nelder-Mead)."""
    def s(v):
        b, c, lq = v
        if b < 0 or c < 0 or not (math.log(8) <= lq <= math.log(60)):
            return 1e9
        return schaerfe(*ziele(fn, phi2, eta_aus(fn, luft, b, c, math.exp(lq))))
    starts = [(b, c, math.log(q)) for b in (0.0, 0.1) for c in (10.0, 40.0) for q in (15.0, 30.0)]
    start = min(starts, key=s)
    r = minimize(s, start, method="Nelder-Mead", options={"xatol": 1e-3, "fatol": 1e-4, "maxiter": 300})
    b, c, lq = r.x
    return r.fun, b, c, math.exp(lq)


def rechne(x, ordner, name):
    plan = ordner / f"{name}.lvinstbodyplan"
    plan.write_text(json.dumps(plan_aus(x), indent=1) + "\n", encoding="utf-8", newline="\n")
    koerper = plan.with_suffix(".lvinstbody")
    r = subprocess.run([str(TOOL), str(plan), "--to", "1500", "--statistics-to", "0", "--out", str(koerper)], capture_output=True, text=True)
    if r.returncode:
        return None
    moden = json.load(open(koerper, encoding="utf-8"))["modes"]
    fn = np.array([m["f"] for m in moden])
    phi2 = np.array([(0.5 * (m["bridge"][6] + m["bridge"][7])) ** 2 for m in moden])
    luft = np.array([m.get("airShare", 0.0) for m in moden])
    return fn, phi2, luft


HOLZ = ("ey_gpa", "gxy_gpa", "gyz_gpa")


def raum(rand):
    """Der Raum ohne (erste und zweite Suche) oder mit dem Rand (`--rand`, LK4 a)."""
    return [r for r in RAUM if rand or r[0] != "rand_lg_n"]


def frei(holz_fest, rand=False):
    """Die freien Groessen: mit `--holz-fest` (Kipppunkt von LK2 a, S231) ohne die Querwerte des Holzes."""
    return [r for r in raum(rand) if not (holz_fest and r[0] in HOLZ)]


def voll(x, holz_fest, rand=False):
    """Ein Punkt der freien Groessen als Punkt des Raums (festes Holz: der Wert von heute, Sitka nach Abdallah)."""
    it = iter(x)
    return [h if (holz_fest and n in HOLZ) else next(it) for n, _, _, h in raum(rand)]


class Ziel:
    def __init__(self, ordner, holz_fest=False, rand=False):
        self.ordner = ordner
        self.holz_fest = holz_fest
        self.rand = rand

    def __call__(self, x):
        x = voll(x, self.holz_fest, self.rand)
        name = f"p{os.getpid()}"
        m = rechne(x, self.ordner, name)
        if m is None:
            return 50.0
        s, *_ = beste_daempfung(*m)
        with open(self.ordner / "verlauf.tsv", "a", encoding="utf-8") as fh:
            fh.write(f"{s:.4f}\t" + "\t".join(f"{v:.6g}" for v in x) + "\n")
        return s


def bericht(x, ordner, name="fall"):
    m = rechne(x, ordner, name)
    s, b, c, q = beste_daempfung(*m)
    mittel, sp, br = ziele(m[0], m[1], eta_aus(m[0], m[2], b, c, q))
    p = dict(zip([r[0] for r in RAUM], x))
    print("Fassung: " + ", ".join(f"{k} {v:.4g}" for k, v in p.items()))
    print(f"Daempfung b {b:.4f} c {c:.2f} 1/s, Guete der Luft {q:.1f}; Schaerfe {s:.3f}")
    print("Baender 100-1000 Hz (dB): " + " ".join(f"{v:+.1f}" for v in mittel))
    print("Spitzen: " + "  ".join(f"{z[0]:.0f} Hz {a:+.1f} % {d:+.1f} dB" for z, (a, d) in zip(ZIELE, sp)))
    print("Breiten 132 / 341 / 476 Hz: " + " ".join(f"{v:+.0f} %" for v in br))
    print("Moden bis 700 Hz: " + " ".join(f"{f:.1f}" for f in m[0] if f <= 700))


def main():
    a = sys.argv[1:]
    ordner = pathlib.Path(a[1])
    ordner.mkdir(parents=True, exist_ok=True)
    if a[0] == "fall":
        bericht([float(v) for v in a[2].split(",")], ordner)
        return
    opt = {k: a[a.index(k) + 1] for k in ("--generationen", "--groesse", "--prozesse", "--samen") if k in a}
    fest, rand = "--holz-fest" in a, "--rand" in a
    gesucht = frei(fest, rand)
    from multiprocessing import Pool
    with Pool(int(opt.get("--prozesse", 6))) as pool:
        r = differential_evolution(Ziel(ordner, fest, rand), [(lo, hi) for _, lo, hi, _ in gesucht], maxiter=int(opt.get("--generationen", 25)),
                                   popsize=int(opt.get("--groesse", 10)), seed=int(opt.get("--samen", 1)), workers=pool.map,
                                   updating="deferred", polish=False, tol=0.0, init="sobol",
                                   # der heutige Plan als Start; am Rand um 1e-9 der Spanne nach innen (scipy rechnet x0 auf
                                   # [0, 1] um, und 0,80 an der Grenze 0,65 ... 0,80 wird dabei 1,0000000000000002)
                                   x0=[min(max(h, lo + 1e-9 * (hi - lo)), hi - 1e-9 * (hi - lo)) for _, lo, hi, h in gesucht])
    print(f"beste Schaerfe {r.fun:.3f} nach {r.nfev} Rechnungen" + (" (Holz fest)" if fest else "") + (" (Rand frei)" if rand else ""))
    x = voll(r.x, fest, rand)
    (ordner / "beste.txt").write_text(",".join(f"{v:.6g}" for v in x) + "\n", encoding="utf-8")
    bericht(x, ordner, "beste")


if __name__ == "__main__":
    main()
