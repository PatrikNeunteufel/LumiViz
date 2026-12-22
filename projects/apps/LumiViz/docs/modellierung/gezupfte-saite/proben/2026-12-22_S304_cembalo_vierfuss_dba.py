"""S304, 31g — die Kraft des 4' gegen Fletcher & Beebe 2010 (S. 132-133) in deren Einheit dB(A).

Aufruf (vom Projekt-Root): python -X utf8 -B <dieses Skript> <harpsichord_4fuss.lvinstbody> [<Prozesse>]
Rechenweg und Koerper wie `2026-12-22_S304_cembalo_register.py`. Je Taste der Effektivwert ueber die ersten 0,4 s nach
A-Bewertung (IEC 61672), ueber die Tasten in der Leistung gemittelt wie eine Tonleiter. Ziel: 4' -2 dB, 8'+4' +2 dB gegen 8'.
"""
import importlib.util
import multiprocessing as mp
import pathlib
import sys

spec = importlib.util.spec_from_file_location("reg", pathlib.Path(__file__).resolve().parent / "2026-12-22_S304_cembalo_register.py")
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
np, ps, r = g.np, g.ps, g.r
KRAFT = [0.0, -4.9, -6.4, -8.0]


def lade(datei):
    g.lade(datei)


def dba(x):
    x = x[:, None] if x.ndim == 1 else x
    n = int(0.4 * 48000)
    X = np.fft.rfft(x[:n], axis=0)
    f = np.fft.rfftfreq(n, 1 / 48000)
    f2 = f * f
    a = 1.2589 * 12194 ** 2 * f2 ** 2 / ((f2 + 20.6 ** 2) * np.sqrt((f2 + 107.7 ** 2) * (f2 + 737.9 ** 2)) * (f2 + 12194 ** 2))
    return float((np.abs(X * a[:, None]) ** 2).sum())


def rechne(taste):
    p8, p4 = g.KP["tasten"].index(taste), g.KP["tasten"].index(taste + 100)
    Y, H = ps.koerper_matrix(g.KP, g.W, g.TAN, [p8, p4])
    v = g.vier(taste)
    acht = ps.zeit(r.ton_viele([g.acht(taste)], Y[:, :2, :2], H[:, :2], g.W))
    vier = ps.zeit(r.ton_viele([v], Y[:, 2:, 2:], H[:, 2:], g.W))
    # linear in der Auslenkung: beide Saiten haengen am Boden, je eine gezupft
    a = ps.zeit(r.ton_viele([g.acht(taste), g.stumm(v)], Y, H, g.W))
    b = ps.zeit(r.ton_viele([g.stumm(g.acht(taste)), v], Y, H, g.W))
    return [dba(acht)] + [z for db in KRAFT for z in (dba(vier) * 10 ** (db / 10), dba(a + b * 10 ** (db / 20)))]


if __name__ == "__main__":
    with mp.Pool(int(sys.argv[2]) if len(sys.argv) > 2 else 5, initializer=lade, initargs=(sys.argv[1],)) as pool:
        m = np.array(pool.map(rechne, range(29, 90, 4), chunksize=1))
    for name, wahl in (("alle Tasten 29-89", slice(None)), ("Tasten 45-77", slice(4, 13))):
        s = 10 * np.log10(m[wahl].mean(axis=0))
        print(name)
        for i, db in enumerate(KRAFT):
            print(f"  Kraft 4' {db:+4.1f} dB: 4' {s[1 + 2 * i] - s[0]:+4.1f} dB(A), 8'+4' {s[2 + 2 * i] - s[0]:+4.1f} dB(A) gegen 8'")
