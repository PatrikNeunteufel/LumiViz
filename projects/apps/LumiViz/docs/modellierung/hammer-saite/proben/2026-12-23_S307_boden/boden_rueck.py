"""31i-8: Rueckwirkung des Bodens auf die Saite, erste Ordnung. Je Teilton k verliert die Saite ueber den Steg
  alpha_b = 2 f1 N Z0 Re Y(f_k),  Z0 = 2 mu L f1 (Saite), Y = Punktmobilitaet am Stegpunkt aus den Moden.
Die gemessenen Abklingzeiten enthalten den mittleren Verlust schon (UF8 a): gerechnet wird nur die Abweichung vom Mittel
ueber die Nachbartasten, d_alpha = alpha_b - alpha_b_mittel, nach unten hoechstens bis zum halben Verlust der Saite.
Die Kraft wird je Teilton im Band getrennt und mit exp(-d_alpha t) versehen. Frequenzverschiebung nicht gerechnet."""
import sys
sys.path.insert(0, 'C:/Users/patri/AppData/Local/Temp/claude/s/759464710069/scratchpad')
from boden_weg import *
from concurrent.futures import ThreadPoolExecutor
R = 'C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/asset/loop/'
CP = [s for s in json.load(open(R + 'instruments/grand_piano.lvinst', encoding='utf-8'))['layers'] if 'coreParams' in s][0]['coreParams']


def kurve(name, t, stufig=False):
    p = CP[name]['points']; x = [a for a, _ in p]; y = [b for _, b in p]
    return y[max(i for i, a in enumerate(x) if a <= t)] if stufig else float(np.interp(t, x, y))


def saite(t):
    f1 = 440 * 2 ** ((t - 69) / 12); n = kurve('strings', t, True)
    # Bass- und Diskantsteg: zwischen 40 und 41 springt die Laenge, die Kurve traegt beide Punkte
    return f1, n * 2 * kurve('stringMass', t) * 1e-3 * kurve('stringLength', t) * f1, kurve('inharmonicity', t), 6.91 / kurve('decay', t)


class Rueck:
    def __init__(self, B, eta): self.B, self.eta = B, eta

    def re_y(self, t, f):
        B = self.B; w = 2 * np.pi * f; wn = 2 * np.pi * B.f
        return float((B.spalte(t) ** 2 * (1j * w / (wn ** 2 - w ** 2 + 1j * self.eta * wn * w))).real.sum())

    def mittel(self, t, f):
        return np.mean([self.re_y(m, f * 2 ** (d / 12)) for m in range(max(21, t - 3), min(108, t + 3) + 1) for d in range(-6, 7)])

    def d_alpha(self, t, voll=False):
        f1, z, b, a0 = saite(t); aus = []
        for k in range(1, 25):
            f = k * f1 * np.sqrt((1 + b * k * k) / (1 + b))
            if f > 4500: break
            g = 2 * f1 * z
            d = g * self.re_y(t, f) - (0 if voll else g * self.mittel(t, f))
            aus.append((f, max(d, -0.5 * a0)))
        return aus

    def kraft(self, k, t, voll=False):
        n = 1 << 18; F = np.fft.rfft(k, n); fr = np.fft.rfftfreq(n, 1 / RATE); zeit = np.arange(len(k)) / RATE
        aus = k.copy(); f1 = saite(t)[0]
        for f, d in self.d_alpha(t, voll):
            if abs(d) < 0.05: continue
            x = np.clip((abs(fr - f) / f1 - 0.3) / 0.2, 0, 1); band = np.cos(np.pi / 2 * x) ** 2
            teil = np.fft.irfft(F * band, n)[:len(k)]
            aus += teil * (np.exp(-d * zeit) - 1)
        return aus


def raster3(v): return {m: v[m] for m in range(24, 97, 3)}


def bericht(name, v):
    r = raster3(v); d = sorted((abs(r[m] - (r[m - 3] + r[m + 3]) / 2), m) for m in range(27, 94, 3))
    print('%-34s' % name, spruenge(v), '| je 3: Median %.1f, groesster %.1f (%d)' % (st.median(x for x, _ in d), d[-1][0], d[-1][1]), flush=True)


def rechne(B, KR, orte=(0, 1), eta=None, rueck=None, voll=False):
    e = B.eta if eta is None else eta; R_ = Rueck(B, e) if rueck else None
    def eine(t): return lufs(B.druck(R_.kraft(KR[t], t, voll) if R_ else KR[t], t, list(orte), e))
    with ThreadPoolExecutor(6) as p: return dict(zip(TASTEN, p.map(eine, TASTEN)))


if __name__ == '__main__':
    B = Boden(R + 'instrument_bodies/steinway_d.lvinstbody')
    KR = {t: lies(S + 'klang_ohne/heute_%d.wav' % t)[:, 0] for t in TASTEN}
    r = Rueck(B, B.eta)
    for t in (39, 40, 49, 52, 61, 75):
        print(t, 'Z %.1f kg/s, Saite %.2f 1/s, d_alpha' % (saite(t)[1], saite(t)[3]), ['%.0f:%.1f' % x for x in r.d_alpha(t)[:4]], 'Mittel %.1f' % (2 * saite(t)[0] * saite(t)[1] * r.mittel(t, r.d_alpha(t)[0][0])))
    ege = np.maximum(B.eta, 0.023)
    teil = sys.argv[1:]
    if 'a' in teil: bericht('heute', rechne(B, KR)); bericht('Rueckwirkung', rechne(B, KR, rueck=True))
    if 'b' in teil: bericht('Rueckwirkung, voller Verlust', rechne(B, KR, rueck=True, voll=True)); bericht('Verlust 2,3 % (Ege)', rechne(B, KR, eta=ege))
    if 'c' in teil: bericht('Verlust 2,3 % + Rueckwirkung', rechne(B, KR, eta=ege, rueck=True)); bericht('Verlust 3 % + Rueckwirkung', rechne(B, KR, eta=np.maximum(B.eta, .03), rueck=True))
