"""Bericht 53 robust: mittleres Tempo ueber die bezeichnete Strecke gegen dieselbe Strecke in Nachbartakten ohne Angabe;
daraus das Endtempo w einer Rampe nach Friberg & Sundberg (q = 1, 2, 3) mit gleicher Dauer."""
import csv, sys, pathlib, statistics

W = pathlib.Path(sys.argv[1])


def lies(name):
    z = {}
    with open(W / name, encoding="utf-8") as f:
        for r in csv.DictReader(f, delimiter="\t"):
            if r["Zeit_s"] in ("", "-", "—") or "verworfen" in r["Sicherheit"] or "nicht" in r["Sicherheit"]:
                continue
            try:
                z[(int(r["Takt"]), float(r["Zaehlzeit"]))] = float(r["Zeit_s"])
            except ValueError:
                pass
    return z


def dauer(z, a, b):
    return z[b] - z[a] if a in z and b in z else None


def zaehl(a, b, je):
    return (b[0] - a[0]) * je + (b[1] - a[1])


def mittel_rampe(w, q, n=4000):
    """mittleres Tempo (Zaehlzeiten / Zeit) einer Rampe 1 -> w relativ zum Anfang."""
    s = 0.0
    for i in range(n):
        x = (i + 0.5) / n
        s += 1.0 / (1.0 + (w ** q - 1.0) * x) ** (1.0 / q)
    return n / s


def w_aus_mittel(m, q):
    lo, hi = 0.05, 3.0
    for _ in range(80):
        mid = (lo + hi) / 2
        if mittel_rampe(mid, q) < m:
            lo = mid
        else:
            hi = mid
    return (lo + hi) / 2


# Stelle: (Dateien, Zaehlzeiten je Takt, Strecke (a, b), Bezugsstrecken [(a, b), ...], Art)
# Art "rampe": Rampe ueber die Strecke von 1 auf w; "fest": festes Tempo ueber die Strecke (Faktor = Mittel)
N = ["schlaege_noct_cortot_1930.tsv", "schlaege_noct_godowsky_1913.tsv", "schlaege_noct_moiseiwitsch_C3197.tsv"]
P4 = ["schlaege_p4_cortot_Cc8157.tsv", "schlaege_p4_cortot_CR2046.tsv", "schlaege_p4_cortot_1933.tsv"]
P15 = ["schlaege_p15_cortot_1926.tsv", "schlaege_p15_cortot_1933.tsv"]
ET = ["schlaege_et_backhaus_1929.tsv", "schlaege_et_cortot_1933.tsv", "schlaege_et_cortot_1942.tsv"]
STELLEN = {
    "Nocturne T10 poco ritard. (ganzer Takt)": (N, 12, ((10, 1), (11, 1)), [((8, 1), (9, 1)), ((9, 1), (10, 1))], "rampe"),
    "Nocturne T12 2. Haelfte poco rallent.": (N, 12, ((12, 7), (13, 1)), [((11, 7), (12, 1)), ((13, 7), (14, 1)), ((9, 7), (10, 1))], "rampe"),
    "Nocturne T20 2. Haelfte poco rall.": (N, 12, ((20, 7), (21, 1)), [((19, 7), (20, 1)), ((21, 7), (22, 1)), ((17, 7), (18, 1))], "rampe"),
    "Nocturne T30 Schlag 4 stretto": (N, 12, ((30, 10), (31, 10)), [((29, 10), (30, 10)), ((28, 10), (29, 10))], "rampe"),
    "Nocturne T33 Tempo I": (["schlaege_noct_moiseiwitsch_C3197.tsv"], 12, ((33, 1), (34, 1)), [((1, 1), (31, 1))], "fest"),
    "Praelude 4 T16 stretto (T16)": (P4, 4, ((16, 1), (17, 1)), [((5, 1), (12, 1))], "rampe"),
    "Praelude 4 T14-16 (Steigerung)": (P4, 4, ((14, 1), (17, 1)), [((5, 1), (12, 1))], "fest"),
    "Praelude 4 T17 nach dem stretto": (P4, 4, ((17, 1), (18, 1)), [((5, 1), (12, 1))], "fest"),
    "Praelude 4 T21-22 smorz.": (P4, 4, ((21, 1), (23, 1)), [((18, 1), (21, 1))], "rampe"),
    "Praelude 4 T23 Halbe + Fermatenpause": (P4, 4, ((23, 1), (24, 1)), [((21, 1), (23, 1))], "fest"),
    "Praelude 4 T24 (vorletzter Takt)": (P4, 4, ((24, 1), (25, 1)), [((21, 1), (23, 1))], "fest"),
    "Praelude 15 T79-80 smorzando": (P15, 4, ((79, 1), (81, 1)), [((77, 1), (79, 1))], "rampe"),
    "Praelude 15 T81-82.3 slentando": (P15, 4, ((81, 1), (82, 3)), [((77, 1), (79, 1))], "fest"),
    "Praelude 15 T83-86 nach slentando": (P15, 4, ((83, 1), (86, 1)), [((77, 1), (79, 1))], "fest"),
    "Praelude 15 T88 ritenuto": (P15, 4, ((88, 1), (89, 1)), [((83, 1), (86, 1))], "rampe"),
    "Etude T80-82 Schluss": (ET, 4, ((80, 1), (82, 1)), [((76, 1), (79, 1))], "rampe"),
    "Etude T81-82 Schluss": (ET, 4, ((81, 1), (82, 1)), [((76, 1), (79, 1))], "rampe"),
}

for titel, (namen, je, strecke, bezug, art) in STELLEN.items():
    werte = []
    teile = []
    for n in namen:
        z = lies(n)
        d = dauer(z, *strecke)
        bez = [(zaehl(a, b, je), dauer(z, a, b)) for a, b in bezug]
        bez = [(k, dd) for k, dd in bez if dd]
        if d is None or not bez:
            teile.append(f"{n.split('_')[2][:9]}: -")
            continue
        v_bezug = sum(k for k, _ in bez) / sum(dd for _, dd in bez)
        m = zaehl(*strecke, je) / d / v_bezug
        werte.append(m)
        teile.append(f"{n.split('_')[2][:9]}: {m:.3f}")
    if not werte:
        print(f"{titel}: keine Werte")
        continue
    med = statistics.median(werte)
    zus = f"Mittel/Bezug Median {med:.3f}"
    if art == "rampe":
        zus += "  ->  w(q=1) %.3f  w(q=2) %.3f  w(q=3) %.3f" % tuple(w_aus_mittel(med, q) for q in (1, 2, 3))
    print(f"{titel}\n    {' | '.join(teile)}\n    {zus}")
