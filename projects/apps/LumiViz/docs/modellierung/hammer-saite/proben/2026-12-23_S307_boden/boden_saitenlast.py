"""31i-8: der bespannte Boden. Jede Saite haengt am Steg; ueber die Frequenz gemittelt ist Re Z ihrer Eingangsimpedanz die
Wellenimpedanz Z0 (unabhaengig von ihrer Daempfung). Eine Bodenmode n (Masse 1) verliert daran zusaetzlich
  d_alpha_n = 1/2 sum_i N_i Z0_i phi_n(i)^2,  d_eta_n = 2 d_alpha_n / w_n.   Kein angepasster Wert."""
import sys
sys.path.insert(0, 'C:/Users/patri/AppData/Local/Temp/claude/s/759464710069/scratchpad')
from boden_rueck import *
import boden_rueck as br
B = Boden(R + 'instrument_bodies/steinway_d.lvinstbody')
ALLE = list(range(21, 109))
Z0 = np.array([saite(t)[1] for t in ALLE])
last = np.array([B.spalte(t) for t in ALLE])  # Saiten x Moden
wn = 2 * np.pi * B.f
eta_s = B.eta + (Z0[:, None] * last ** 2).sum(0) / wn
if __name__ == '__main__':
    if sys.argv[1] == 'm':
        from boden_mob import mob
    if sys.argv[1] == 'z':
        print('Summe N Z0 aller Saiten %.0f kg/s' % Z0.sum())
        for a, b in ((30, 100), (100, 200), (200, 400), (400, 800), (800, 1600), (1600, 5000)):
            m = (B.f >= a) & (B.f < b); print('%4d-%4d Hz: eta blank %.3f, bespannt %.3f, Faktor Median %.1f (10 %% %.1f, 90 %% %.1f), Senkung der Spitze %.1f dB' % (
                a, b, B.eta[m].mean(), eta_s[m].mean(), np.median(eta_s[m] / B.eta[m]), *np.percentile(eta_s[m] / B.eta[m], [10, 90]), 20 * np.log10(np.median(eta_s[m] / B.eta[m]))))
        sys.argv = ['x', 'q', 'heute', 'n']
        f = np.geomspace(50, 1000, 3000); w = 2 * np.pi * f; lin = np.gradient(f)
        for n, e in (('blank', B.eta), ('bespannt', eta_s)):
            G = 1j * w[:, None] / (wn ** 2 - w[:, None] ** 2 + 1j * e * wn * w[:, None])
            Y = np.array([abs(G @ (B.spalte(t) ** 2)) for t in np.linspace(21, 83, 15).round().astype(int)])
            print('%-9s Mittel |Y| 50-1000 Hz %.2f e-3 s/kg, Maximum %.1f dB re 1e-3' % (n, 1e3 * ((Y * lin).sum(1) / lin.sum()).mean(), 20 * np.log10(Y.max(1) / 1e-3).mean()))
    else:
        welche, mit = sys.argv[1], sys.argv[2] == 'r'
        KR = {t: lies(S + 'klang_ohne/%s_%d.wav' % (welche, t))[:, 0] for t in TASTEN}
        if welche == 'suche': br.CP = [s for s in json.load(open(S + 'suche30/grand_piano_31i.lvinst', encoding='utf-8'))['layers'] if 'coreParams' in s][0]['coreParams']
        bericht('%s, bespannt%s' % (welche, ' + Rueck' if mit else ''), rechne(B, KR, eta=eta_s, rueck=mit))
