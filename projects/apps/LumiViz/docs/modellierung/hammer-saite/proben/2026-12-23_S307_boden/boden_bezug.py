"""31i-8: Rueckwirkung am bespannten Boden mit drei Bezuegen fuer den Verlust, der in den gemessenen Abklingzeiten schon steckt:
mittel (Mittel der Nachbartasten), median (ihr Median), nur_mehr (ueber dem Median, nie weniger Verlust als gemessen)."""
import sys
sys.path.insert(0, 'C:/Users/patri/AppData/Local/Temp/claude/s/759464710069/scratchpad')
from boden_saitenlast_kern import *
welche, art = sys.argv[1], sys.argv[2]
if welche == 'suche': br.CP = [s for s in json.load(open(S + 'suche30/grand_piano_31i.lvinst', encoding='utf-8'))['layers'] if 'coreParams' in s][0]['coreParams']
def med(self, t, f): return np.median([self.re_y(m, f * 2 ** (d / 12)) for m in range(max(21, t - 3), min(108, t + 3) + 1) for d in range(-6, 7)])
if art != 'mittel': Rueck.mittel = med
alt = Rueck.d_alpha
if art == 'nur_mehr': Rueck.d_alpha = lambda self, t, voll=False: [(f, max(d, 0.0)) for f, d in alt(self, t, voll)]
e = np.where(B.f < 1200, np.maximum(eta_s, .023), eta_s)
KR = {t: lies(S + 'klang_ohne/%s_%d.wav' % (welche, t))[:, 0] for t in TASTEN}
bericht('%s %s' % (welche, art), rechne(B, KR, eta=e, rueck=True))
r = Rueck(B, e); D = {t: r.d_alpha(t)[:2] for t in TASTEN}
for k in (0, 1):
    q = np.array([saite(t)[3] / (saite(t)[3] + D[t][k][1]) for t in TASTEN])
    print('   Teilton %d, Abklingzeit mal: 10 %% %.2f | Median %.2f | 90 %% %.2f | unter der Haelfte %d, ueber 1,5 %d von %d' % (k + 1, *np.percentile(q, [10, 50, 90]), (q < .5).sum(), (q > 1.5).sum(), len(q)))
