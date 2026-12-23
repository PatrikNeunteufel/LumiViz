"""31i-8: Punktmobilitaet unseres Bodens an 15 Stegpunkten (50-1000 Hz) gegen Plath 2019; Sprunglauf mit staerkerem Verlust."""
import sys
sys.path.insert(0, 'C:/Users/patri/AppData/Local/Temp/claude/s/759464710069/scratchpad')
from boden_rueck import *
B = Boden(R + 'instrument_bodies/steinway_d.lvinstbody')


def mob(eta):
    f = np.geomspace(50, 1000, 3000); w = 2 * np.pi * f; wn = 2 * np.pi * B.f
    G = 1j * w[:, None] / (wn ** 2 - w[:, None] ** 2 + 1j * eta * wn * w[:, None]); Y = []
    for t in np.linspace(21, 83, 15).round().astype(int): Y.append(abs(G @ (B.spalte(t) ** 2)))
    Y = np.array(Y); lin = np.gradient(f)
    m = (Y * lin).sum(1) / lin.sum()
    sp = 20 * np.log10(np.percentile(Y, 95, axis=1) / np.median(Y, axis=1))
    return 'Mittel |Y| %.2f e-3 s/kg (Tasten %.2f..%.2f), 95 %%-Spitze ueber Median %.1f dB, Maximum %.1f dB' % (1e3 * m.mean(), 1e3 * m.min(), 1e3 * m.max(), sp.mean(), 20 * np.log10(Y.max(1) / 1e-3).mean())


if sys.argv[1] == 'm':
    for n, e in (('heute', B.eta), ('2,3 %', np.maximum(B.eta, .023)), ('x2', B.eta * 2), ('x3', B.eta * 3)): print('%-6s' % n, mob(e))
else:
    KR = {t: lies(S + 'klang_ohne/%s_%d.wav' % (sys.argv[2], t))[:, 0] for t in TASTEN}
    if sys.argv[2] == 'suche':
        import boden_rueck as br
        br.CP = [s for s in json.load(open(S + 'suche30/grand_piano_31i.lvinst', encoding='utf-8'))['layers'] if 'coreParams' in s][0]['coreParams']
    x = float(sys.argv[1]); bericht('%s Verlust x%g%s' % (sys.argv[2], x, ' + Rueck' if sys.argv[3] == 'r' else ''), rechne(B, KR, eta=B.eta * x, rueck=sys.argv[3] == 'r'))
