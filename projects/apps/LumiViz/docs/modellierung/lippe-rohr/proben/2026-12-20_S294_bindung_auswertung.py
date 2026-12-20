"""Auswertung der Probe 2026-12-20_S294_bindung_probe (34m-10h): je Lauf Pegel und Tonhoehe ueber den Wechsel.

    python 2026-12-20_S294_bindung_auswertung.py <ordner> [--md <datei.md>] [--bild <ordner> <filter>] [--kurz]

Je Lauf (Datei <name>.f32: abgestrahlter Druck und Kesseldruck im Wechsel, float32, 48 kHz; Zeile in index_<instrument>.tsv):
  Mulde     tiefster Pegel des abgestrahlten Schalls nach dem Wechsel gegen den leiseren der beiden Dauertoene, dB
            (gleitender Effektivwert ueber zwei Perioden des tieferen Tons, wenigstens 10 ms)
  u-10/u-20 so lange liegt der Pegel mehr als 10 bzw. 20 dB unter dem leiseren Dauerton, ms
  Zeit      Uebergangszeit nach Logie 2012 §3.3.2: zwischen dem Verlassen der ersten und dem Erreichen der zweiten stehenden
            Tonhoehe (je ±25 Cent), ms; Tonhoehe aus dem Kesseldruck (Autokorrelation ueber vier Perioden, alle 2 ms)
  steht     ab dem Wechsel bis der Pegel in ±3 dB des zweiten Dauertons bleibt, ms
  an        ab dem Wechsel bis die zweite Tonhoehe steht (±25 Cent, bleibend), ms
  Spitze    groesster Betrag des abgestrahlten Drucks in den 60 ms nach dem Wechsel gegen den groessten der Dauertoene, dB
  Sprung    groesster Schritt von Takt zu Takt um den Wechsel (−50 … +100 ms) gegen den groessten der Dauertoene, dB (Knack)
  Ziel      Tonhoehe am Ende gegen den Zielton der zweiten Note, Cent ("!" = ein anderer Naturton oder kein Ton)
"""
import sys, os, math
import numpy as np


def lies_index(ordner):
    zeilen = []
    for n in sorted(os.listdir(ordner)):
        if n.startswith("index_") and n.endswith(".tsv"):
            for z in open(os.path.join(ordner, n), encoding="utf-8"):
                t = z.rstrip("\n").split("\t")
                if len(t) < 19:
                    continue
                zeilen.append(dict(datei=t[0], inst=t[1], n1=int(t[2]), n2=int(t[3]), e=float(t[4]), fassung=t[5], ab=float(t[6]),
                                   dauer=float(t[7]), rate=int(float(t[8])), f1=float(t[9]), f2=float(t[10]), p1=float(t[11]),
                                   p2=float(t[12]), z1=float(t[13]), z2=float(t[14]), l1=float(t[15]), l2=float(t[16]),
                                   begrenzt=int(t[17]), abw=float(t[18])))
    return zeilen


def huelle(x, rate, fenster_s, schritt_s=0.001):
    w = max(8, int(fenster_s * rate))
    s = np.concatenate(([0.0], np.cumsum(x.astype(np.float64) ** 2)))
    schritt = int(schritt_s * rate)
    mitten = np.arange(w // 2, len(x) - w // 2, schritt)
    e = (s[mitten + w // 2] - s[mitten - w // 2]) / w
    return mitten / rate, 10.0 * np.log10(e + 1e-30)


def tonhoehe(x, rate, fmin, fmax, schritt_s=0.002):
    """Autokorrelation je Rahmen (vier Perioden von fmin), erster Gipfel ueber 0,8 des hoechsten; 0 = kein Ton."""
    w = int(4.0 * rate / fmin)
    lag_min, lag_max = int(rate / fmax), int(rate / fmin) + 2
    schritt = int(schritt_s * rate)
    zeiten, hz = [], []
    n_fft = 1 << int(math.ceil(math.log2(2 * w)))
    for a in range(0, len(x) - w, schritt):
        s = x[a:a + w].astype(np.float64)
        s = s - s.mean()
        en = float(np.dot(s, s))
        zeiten.append((a + w / 2) / rate)
        if en <= 1e-20:
            hz.append(0.0)
            continue
        f = np.fft.rfft(s, n_fft)
        r = np.fft.irfft(f * np.conj(f))[:lag_max + 2]
        # auf die Ueberlappung normiert
        norm = r[0] * (w - np.arange(len(r))) / w
        c = r / np.maximum(norm, 1e-30)
        k = np.arange(lag_min, lag_max)
        gipfel = k[(c[k] > c[k - 1]) & (c[k] >= c[k + 1])]
        if len(gipfel) == 0 or c[gipfel].max() < 0.5:
            hz.append(0.0)
            continue
        erster = gipfel[c[gipfel] >= 0.8 * c[gipfel].max()][0]
        y0, y1, y2 = c[erster - 1], c[erster], c[erster + 1]
        nenner = y0 - 2 * y1 + y2
        d = 0.5 * (y0 - y2) / nenner if nenner != 0 else 0.0
        hz.append(rate / (erster + d))
    return np.array(zeiten), np.array(hz)


def cent(a, b):
    return 1200.0 * math.log2(a / b) if a > 0 and b > 0 else float("nan")


def miss(ordner, z):
    roh = np.fromfile(os.path.join(ordner, z["datei"]), dtype=np.float32)
    aus, kessel = roh[0::2], roh[1::2]
    rate, ab, dauer = z["rate"], z["ab"], z["dauer"]
    ftief = min(z["f1"], z["f2"])
    t, db = huelle(aus, rate, max(0.010, 2.0 / ftief))

    def pegel(von, bis):
        a, b = int(von * rate), int(bis * rate)
        return 10.0 * math.log10(float(np.mean(aus[a:b].astype(np.float64) ** 2)) + 1e-30)

    a1, a2 = pegel(ab - 0.3, ab - 0.02), pegel(dauer - 0.3, dauer - 0.02)
    bezug = min(a1, a2)
    nach = (t >= ab - 0.05) & (t <= min(dauer - 0.05, ab + 1.2))
    rel = db[nach] - bezug
    r = dict(a1=a1, a2=a2, mulde=float(rel.min()), u10=float(np.sum(rel < -10.0)), u20=float(np.sum(rel < -20.0)))
    # bis der Pegel in ±3 dB des zweiten Dauertons bleibt
    aussen = np.where((t >= ab) & (np.abs(db - a2) > 3.0) & (t <= dauer - 0.05))[0]
    r["steht"] = (t[aussen[-1]] - ab) * 1e3 if len(aussen) else 0.0

    def spitze(von, bis):
        return float(np.max(np.abs(aus[int(von * rate):int(bis * rate)]))) + 1e-30

    def sprung(von, bis):
        return float(np.max(np.abs(np.diff(aus[int(von * rate):int(bis * rate)].astype(np.float64))))) + 1e-30

    r["sprung"] = 20.0 * math.log10(sprung(ab - 0.05, ab + 0.1) / max(sprung(ab - 0.3, ab - 0.06), sprung(dauer - 0.3, dauer - 0.02)))
    r["spitze"] = 20.0 * math.log10(spitze(ab, ab + 0.06) / max(spitze(ab - 0.3, ab - 0.02), spitze(dauer - 0.3, dauer - 0.02)))
    tt, hz = tonhoehe(kessel, rate, 0.45 * ftief, 2.6 * max(z["f1"], z["f2"]))
    vor = hz[(tt >= ab - 0.3) & (tt <= ab - 0.03)]
    end = hz[(tt >= dauer - 0.3) & (tt <= dauer - 0.03)]
    h1 = float(np.median(vor[vor > 0])) if np.any(vor > 0) else 0.0
    h2 = float(np.median(end[end > 0])) if np.sum(end > 0) > len(end) // 2 else 0.0
    r["h1"], r["h2"] = h1, h2
    r["ziel"] = cent(h2, z["f2"]) if h2 > 0 else float("nan")
    r["start"] = cent(h1, z["f1"]) if h1 > 0 else float("nan")
    zeit = float("nan")
    r["an"] = float("nan")
    if h1 > 0 and h2 > 0:
        c1 = np.array([abs(cent(x, h1)) if x > 0 else 1e9 for x in hz])
        c2 = np.array([abs(cent(x, h2)) if x > 0 else 1e9 for x in hz])
        fenster = tt >= ab - 0.15
        weg = np.where(fenster & (c1 > 25.0))[0]
        nicht = np.where((tt <= dauer - 0.03) & (c2 > 25.0))[0]
        spaet = nicht[tt[nicht] >= ab - 0.15] if abs(cent(h2, h1)) > 25.0 else np.array([], dtype=int)
        r["an"] = max(0.0, (tt[min(spaet[-1] + 1, len(tt) - 1)] - ab) * 1e3) if len(spaet) else 0.0
        if len(weg):
            verlassen = tt[weg[0]]
            angekommen = tt[min(nicht[-1] + 1, len(tt) - 1)] if len(nicht) else verlassen
            zeit = (angekommen - verlassen) * 1e3
            r["verlassen"] = (verlassen - ab) * 1e3
            r["angekommen"] = (angekommen - ab) * 1e3
        elif abs(cent(h2, h1)) <= 25.0:
            zeit = 0.0
    r["zeit"] = zeit
    r["spur"] = (t, db - bezug, tt, hz)
    return r


def main():
    ordner = sys.argv[1]
    md = sys.argv[sys.argv.index("--md") + 1] if "--md" in sys.argv else None
    kurz = "--kurz" in sys.argv
    bild = None
    if "--bild" in sys.argv:
        i = sys.argv.index("--bild")
        bild = (sys.argv[i + 1], sys.argv[i + 2])
    zeilen = lies_index(ordner)
    aus = []
    je = {}
    for z in zeilen:
        r = miss(ordner, z)
        je[(z["inst"], z["n1"], z["n2"], z["e"], z["fassung"])] = (z, r)
    fassungen = []
    for z in zeilen:
        if z["fassung"] not in fassungen:
            fassungen.append(z["fassung"])
    for inst in ("trombone", "trumpet", "alphorn"):
        paare = []
        for z in zeilen:
            if z["inst"] == inst and (z["n1"], z["n2"]) not in paare:
                paare.append((z["n1"], z["n2"]))
        if not paare:
            continue
        es = sorted({z["e"] for z in zeilen if z["inst"] == inst})
        aus.append(f"\n## {inst}\n")
        if not kurz:
            aus.append("| Paar | e | Fassung | Mulde dB | u-10 ms | u-20 ms | Zeit ms | an ms | steht ms | Spitze dB | Sprung dB | Ziel Cent | Pegel 2−1 dB |")
            aus.append("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
            for p in paare:
                for e in es:
                    for f in fassungen:
                        if (inst, p[0], p[1], e, f) not in je:
                            continue
                        z, r = je[(inst, p[0], p[1], e, f)]
                        falsch = "!" if not (abs(r["ziel"]) <= 50.0) else ""
                        aus.append(f"| {p[0]}→{p[1]} | {e:.1f} | {f} | {r['mulde']:.1f} | {r['u10']:.0f} | {r['u20']:.0f} | {r['zeit']:.0f} | {r['an']:.0f} | "
                                   f"{r['steht']:.0f} | {r['spitze']:+.1f} | {r['sprung']:+.1f} | {r['ziel']:+.0f}{falsch} | {r['a2'] - r['a1']:+.1f} |")
        # Uebersicht je Fassung
        aus.append(f"\n### {inst}: Uebersicht je Fassung und Richtung ({len(paare)} Paare mal {len(es)} Staerken)\n")
        aus.append("| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |")
        aus.append("|---|---|---|---|---|---|---|---|---|---|")
        for f, richtung in [(f, ri) for f in fassungen for ri in ("auf", "ab")]:
            rs = [je[k][1] for k in je if k[0] == inst and k[4] == f and ((k[2] > k[1]) == (richtung == "auf"))]
            if not rs:
                continue
            f = f + " " + richtung
            gut = [r for r in rs if abs(r["ziel"]) <= 50.0]
            falsch = len(rs) - len(gut)
            if not gut:
                aus.append(f"| {f} | {len(rs)} | {falsch} | – | – | – | – | – | – | – |")
                continue
            m = np.array([r["mulde"] for r in gut])
            u10 = np.array([r["u10"] for r in gut])
            ab = sum(1 for r in gut if r["u20"] > 20.0)
            zt = np.array([r["an"] for r in gut if not math.isnan(r["an"])])
            st = np.array([r["steht"] for r in gut])
            sp = max(r["spitze"] for r in gut)
            sg = max(r["sprung"] for r in gut)
            aus.append(f"| {f} | {len(rs)} | {falsch} | {np.median(m):.1f} / {m.min():.1f} | {ab} | {np.median(u10):.0f} / {u10.max():.0f} | "
                       f"{np.median(zt):.0f} / {np.percentile(zt, 90):.0f} / {zt.max():.0f} | {np.median(st):.0f} / {np.percentile(st, 90):.0f} | {sp:+.1f} | {sg:+.1f} |")
    text = "\n".join(aus)
    if md:
        open(md, "w", encoding="utf-8", newline="\n").write(text + "\n")
    else:
        sys.stdout.reconfigure(encoding="utf-8")
        print(text)
    if bild:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        os.makedirs(bild[0], exist_ok=True)
        gruppen = {}
        for k, (z, r) in je.items():
            name = f"{k[0]}_{k[1]}_{k[2]}_e{k[3]:.1f}"
            if bild[1] in name or bild[1] == "alle":
                gruppen.setdefault(name, []).append((z, r))
        for name, liste in gruppen.items():
            fig, ax = plt.subplots(2, 1, figsize=(10, 6), sharex=True)
            for z, r in liste:
                t, db, tt, hz = r["spur"]
                ax[0].plot((t - z["ab"]) * 1e3, db, label=z["fassung"], lw=1)
                ax[1].plot((tt - z["ab"]) * 1e3, np.where(hz > 0, hz, np.nan), lw=1)
            z = liste[0][0]
            ax[1].axhline(z["f1"], color="gray", ls=":")
            ax[1].axhline(z["f2"], color="gray", ls=":")
            ax[0].set_ylim(-50, 12)
            ax[0].set_xlim(-100, 600)
            ax[0].set_ylabel("Pegel gegen den leiseren Dauerton, dB")
            ax[1].set_ylabel("Tonhoehe im Kessel, Hz")
            ax[1].set_xlabel("ms nach dem Wechsel")
            ax[0].legend(fontsize=7, ncol=3)
            ax[0].set_title(name)
            ax[0].grid(alpha=0.3)
            ax[1].grid(alpha=0.3)
            fig.tight_layout()
            fig.savefig(os.path.join(bild[0], name + ".png"), dpi=90)
            plt.close(fig)


if __name__ == "__main__":
    main()
