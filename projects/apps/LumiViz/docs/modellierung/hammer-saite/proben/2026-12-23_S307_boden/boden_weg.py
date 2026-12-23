"""31i-8: der Weg Stegkraft -> Boden -> Hoerort ausserhalb der App. Stegkraft = Klang ohne Boden (LUMIVIZ_31I_OHNE_BODEN),
Antwort des Bodens aus den Moden der Koerperdatei (Gl. in InstrumentBody/Antwort.hpp), Lautheit nach BS.1770 (erste Sekunde).
Als Modul benutzt; allein gestartet prueft es die Rechnung gegen den Klang der App mit Boden."""
import json, statistics as st, sys, wave, struct
import numpy as np
from scipy.signal import lfilter
S = 'C:/Users/patri/AppData/Local/Temp/claude/s/759464710069/scratchpad/'
RATE = 48000
TASTEN = list(range(24, 97))


def lies(pfad):
    b = open(pfad, 'rb').read()
    i = 12; kan = 2
    while i < len(b):
        name, n = b[i:i + 4], struct.unpack('<I', b[i + 4:i + 8])[0]
        if name == b'fmt ': kan = struct.unpack('<H', b[i + 10:i + 12])[0]; rate = struct.unpack('<I', b[i + 12:i + 16])[0]
        if name == b'data':
            assert rate == RATE
            return np.frombuffer(b[i + 8:i + 8 + n], '<f4').reshape(-1, kan).astype(float)
        i += 8 + n + (n & 1)


def k_filter(x):
    x = lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585], x, axis=0)
    return lfilter([1, -2, 1], [1, -1.99004745483398, 0.99007225036621], x, axis=0)


def lufs(x):
    """x: Zeit x Kanaele; Leistung der ersten Sekunde, ueber die Kanaele summiert (wie der Messfall, ohne Gate)."""
    y = k_filter(x[:RATE])
    return -0.691 + 10 * np.log10((y ** 2).mean(axis=0).sum() + 1e-30)


class Boden:
    def __init__(self, pfad):
        d = json.load(open(pfad, encoding='utf-8'))
        M = d['modes']
        self.f = np.array([m['f'] for m in M]); self.eta = np.array([m['eta'] for m in M])
        self.steg = np.array([m['bridge'] for m in M]); self.punkte = d['bridgePoints']
        self.rad = np.array([[complex(*r) for r in m['radiation']] for m in M])

    def spalte(self, taste): return self.steg[:, self.punkte.index(taste)]

    def druck(self, kraft, taste, orte, eta=None, steg=None):
        """Druck je Hoerort (Zeit x Orte) aus der Kraft (Zeit)."""
        n = 1 << 19
        F = np.fft.rfft(kraft, n); w = 2 * np.pi * np.fft.rfftfreq(n, 1 / RATE)
        bis = np.searchsorted(w, 2 * np.pi * 9000)
        wn = 2 * np.pi * self.f; e = self.eta if eta is None else eta
        a = (self.spalte(taste) if steg is None else steg)[:, None] * self.rad[:, orte]
        H = np.zeros((len(w), len(orte)), complex)
        ww = w[1:bis]
        for i in range(0, len(ww), 4096):
            q = ww[i:i + 4096]
            H[1 + i:1 + i + len(q)] = (-(q ** 2)[:, None] / (wn ** 2 - (q ** 2)[:, None] + 1j * e * wn * q[:, None])) @ a
        return np.fft.irfft(F[:, None] * H, n, axis=0)[:3 * RATE]


def spruenge(v, tasten=TASTEN):
    r = sorted((abs(v[m] - (v[m - 1] + v[m + 1]) / 2), m) for m in tasten if m - 1 in v and m + 1 in v)
    return 'Median %.1f | 90 %% %.1f | groesster %4.1f (%s) | Spanne %.1f' % (
        st.median(x for x, _ in r), r[int(.9 * (len(r) - 1))][0], r[-1][0], ', '.join(str(m) for _, m in r[-4:][::-1]), max(v.values()) - min(v.values()))


if __name__ == '__main__':
    B = Boden('C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/asset/loop/instrument_bodies/steinway_d.lvinstbody')
    print('Moden', len(B.f), 'Orte', B.rad.shape[1])
    app, hier, ohne = {}, {}, {}
    for t in TASTEN:
        app[t] = lufs(lies(S + 'klang_mit/heute_%d.wav' % t))
        k = lies(S + 'klang_ohne/heute_%d.wav' % t)[:, 0]
        ohne[t] = lufs(k[:, None])
        hier[t] = lufs(B.druck(k, t, [0, 1]))
    d = np.array([app[t] - hier[t] for t in TASTEN])
    print('App minus Rechnung: Mittel %.2f, Streuung %.2f, groesste Abweichung %.2f an %d' % (d.mean(), d.std(), abs(d - d.mean()).max(), TASTEN[int(abs(d - d.mean()).argmax())]))
    for n, v in (('App', app), ('Rechnung', hier), ('ohne Boden', ohne)): print('%-11s' % n, spruenge(v))
