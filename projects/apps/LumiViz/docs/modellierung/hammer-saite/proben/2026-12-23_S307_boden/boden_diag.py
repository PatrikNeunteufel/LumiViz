"""31i-8: welcher Teilton und welche Mode die lauten und leisen Tasten tragen; Fassungen des Wegs."""
import sys
sys.path.insert(0, 'C:/Users/patri/AppData/Local/Temp/claude/s/759464710069/scratchpad')
from boden_weg import *
from concurrent.futures import ThreadPoolExecutor
B = Boden('C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/asset/loop/instrument_bodies/steinway_d.lvinstbody')
KR = {t: lies(S + 'klang_ohne/heute_%d.wav' % t)[:, 0] for t in TASTEN}


def staerkster(t):
    y = k_filter(B.druck(KR[t], t, [0, 1])[:RATE]); P = (np.abs(np.fft.rfft(y, axis=0)) ** 2).sum(1); P /= P.sum()
    f0 = 440 * 2 ** ((t - 69) / 12); teile = []
    for k in range(1, 20):
        a, b = int(f0 * (k - .4)), int(f0 * (k + .4)); teile.append((P[a:b].sum(), k, a + int(P[a:b].argmax())))
    teile.sort(reverse=True)
    aus = []
    for p, k, f in teile[:2]:
        h = B.spalte(t)[:, None] * B.rad * f * f / (B.f ** 2 - f ** 2 + 1j * B.eta * B.f * f)[:, None]
        n = int((np.abs(h) ** 2).sum(1).argmax()); ant = np.abs(h[n]).max() / np.abs(h.sum(0)).max()
        aus.append('k%d %4d Hz %3.0f %% | Mode %.1f Hz (Q %.0f, Anteil %.1f)' % (k, f, 100 * p, B.f[n], 1 / B.eta[n], ant))
    return '%3d %6.1f ' % (t, lufs(B.druck(KR[t], t, [0, 1]))) + '  ||  '.join(aus)


def reihe(**kw):
    orte = kw.pop('orte', [0, 1]); eta = kw.pop('eta', None); steg = kw.pop('steg', None)
    def eine(t): return lufs(B.druck(KR[t], t, orte, eta, steg(t) if steg else None))
    with ThreadPoolExecutor(6) as p: return dict(zip(TASTEN, p.map(eine, TASTEN)))


if __name__ == '__main__':
    print('Moden bis 100/200/400/800 Hz:', [int((B.f < g).sum()) for g in (100, 200, 400, 800)], '| Q bei 40, 80, 160, 320, 640, 1280, 2560:',
          [round(1 / B.eta[abs(B.f - g).argmin()]) for g in (40, 80, 160, 320, 640, 1280, 2560)])
    for t in (28, 38, 39, 40, 41, 42, 47, 48, 49, 50, 51, 52, 53, 60, 61, 62, 74, 75, 76): print(staerkster(t))
    mittel = lambda t: np.sqrt(np.mean([B.spalte(m) ** 2 for m in range(t - 3, t + 4) if m in B.punkte], axis=0)) * np.sign(B.spalte(t))
    for n, kw in (('heute', {}), ('links allein', dict(orte=[0])), ('rechts allein', dict(orte=[1])), ('Verlust x2', dict(eta=B.eta * 2)), ('Verlust x4', dict(eta=B.eta * 4)),
                  ('Steg ueber 7 Tasten gemittelt', dict(steg=mittel))):
        print('%-30s' % n, spruenge(reihe(**kw)), flush=True)
