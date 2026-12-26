# S312 (36-3): die Saite des Pruefstands ohne Bogen am gerechneten Ton messen.
# Eingabe: <praefix>_punkt.f32 aus "pruefstand zupf" (Schnelle am Anregungspunkt nach einem Kraftstoss).
# Je Teilton: Frequenz und Abklingrate durch komplexe Demodulation, gegen die Formel
#   f_n = n f0 sqrt(1 + B n^2),  Q_n = (T + EI k^2) / (T (etaF + etaA/omega) + EI etaB k^2).
# Aufruf: python 2026-12-26_S312_saite_messen.py <praefix> <fs> <saite D3|G2> [torsion]
import sys
import numpy as np

SAITEN = {
    # T, m, EI, etaF, etaB, etaA, L, fT1, QT
    "D3": dict(T=111.0, m=2.7e-3, EI=3.0e-4, etaF=23e-5, etaB=12.5e-2, etaA=0.11, L=None, f0=146.8, fT1=758.0, QT=45.0),
    "G2": dict(T=161.0, m=11503.0 * np.pi * 0.487e-3 ** 2, EI=6.5e-4, etaF=7.0e-4, etaB=0.25, etaA=0.02, L=0.7, f0=None,
               fT1=np.sqrt(2.9e-4 / 4.2e-10) / 1.4, QT=30.0),
}


def formel(s, n):
    L = s["L"] if s["L"] else np.sqrt(s["T"] / s["m"]) / (2.0 * s["f0"])
    k = n * np.pi / L
    om = np.sqrt((s["T"] * k * k + s["EI"] * k ** 4) / s["m"])
    q = (s["T"] + s["EI"] * k * k) / (s["T"] * (s["etaF"] + s["etaA"] / om) + s["EI"] * s["etaB"] * k * k)
    return om / (2.0 * np.pi), q


def messe(x, fs, f, q_erwartet):
    t = np.arange(len(x)) / fs
    z = x * np.exp(-2j * np.pi * f * t)
    # Tiefpass: zweimal gleitendes Mittel ueber ganze Perioden des Abstands zum Nachbarteilton (rund 4 Perioden von f0)
    breite = int(round(fs / 30.0))
    kern = np.ones(breite) / breite
    z = np.convolve(np.convolve(z, kern, mode="same"), kern, mode="same")
    tau = q_erwartet / (np.pi * f)
    a = int(0.1 * fs)
    b = int(min(len(x) - 0.1 * fs, a + max(0.3, 2.0 * tau) * fs))
    if b - a < 0.2 * fs:
        return None
    seg = z[a:b]
    ts = t[a:b]
    amp = np.abs(seg)
    if amp.min() <= 0:
        return None
    p = np.polyfit(ts, np.log(amp), 1)
    ph = np.unwrap(np.angle(seg))
    pf = np.polyfit(ts, ph, 1)
    f_gem = f + pf[0] / (2.0 * np.pi)
    sigma = -p[0]
    return f_gem, np.pi * f_gem / sigma


def main():
    praefix, fs, name = sys.argv[1], float(sys.argv[2]), sys.argv[3]
    torsion = len(sys.argv) > 4 and sys.argv[4] == "torsion"
    s = SAITEN[name]
    x = np.fromfile(praefix + "_punkt.f32", dtype=np.float32).astype(np.float64)
    print(f"{name}, fs {fs:.0f}, {len(x) / fs:.1f} s, {'Torsion' if torsion else 'quer'}")
    print("  n   f Formel   f gemessen     Cent   Q Formel  Q gemessen   Fehler")
    for n in [1, 2, 3, 4, 5, 7, 10, 15, 20, 30]:
        if torsion:
            f, q = n * s["fT1"], s["QT"]
        else:
            f, q = formel(s, n)
        r = messe(x, fs, f, q)
        if r is None:
            print(f"{n:3d} {f:10.3f}   (zu kurz)")
            continue
        fg, qg = r
        print(f"{n:3d} {f:10.3f} {fg:12.3f} {1200 * np.log2(fg / f):+8.3f} {q:10.1f} {qg:11.1f} {100 * (qg / q - 1):+7.2f} %")


if __name__ == "__main__":
    main()
