"""31i-8: die Loesungswege mit beiden Kurvensaetzen und die Folgen fuer das Abklingen."""
import sys
sys.path.insert(0, 'C:/Users/patri/AppData/Local/Temp/claude/s/759464710069/scratchpad')
import boden_rueck as br
from boden_rueck import *
B = Boden(R + 'instrument_bodies/steinway_d.lvinstbody')
teil = sys.argv[1]
if teil in ('s1', 's2'):
    br.CP = [s for s in json.load(open(S + 'suche30/grand_piano_31i.lvinst', encoding='utf-8'))['layers'] if 'coreParams' in s][0]['coreParams']
    KR = {t: lies(S + 'klang_ohne/suche_%d.wav' % t)[:, 0] for t in TASTEN}
    if teil == 's1': bericht('Suche', rechne(B, KR)); bericht('Suche + Rueckwirkung', rechne(B, KR, rueck=True))
    else: bericht('Suche + 2,3 % + Rueckwirkung', rechne(B, KR, eta=np.maximum(B.eta, .023), rueck=True))
elif teil == 'g':  # heute: Rueckwirkung mit glatter Abklingkurve (Median ueber drei Stuetzstellen) nur fuer die Grenze
    p = br.CP['decay']['points']; print('decay 66-84:', [x for x in p if 63 <= x[0] <= 87])
    for name, eta in (('heute', B.eta), ('2,3 %', np.maximum(B.eta, .023))):
        r = Rueck(B, eta); v = []
        for t in range(24, 97):
            a0 = saite(t)[3]; d = r.d_alpha(t)[:4]
            v += [(a0 / (a0 + x), t, k + 1) for k, (_, x) in enumerate(d)]
        for k in (1, 2, 3, 4):
            q = sorted(a for a, _, m in v if m == k)
            print(name, 'Teilton', k, 'Abklingzeit mal: 10 %% %.2f | Median %.2f | 90 %% %.2f | unter der Haelfte: %d von %d Tasten' % (q[7], q[36], q[65], sum(x < .5 for x in q), len(q)))
