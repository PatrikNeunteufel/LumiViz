"""31i-8: bespannter Boden mit Rueckwirkung, Verlust bis 1200 Hz mindestens 2,3 % (Ege u. a. 2013, bespanntes Klavier)."""
import sys
sys.path.insert(0, 'C:/Users/patri/AppData/Local/Temp/claude/s/759464710069/scratchpad')
from boden_saitenlast_kern import *
welche, mit = sys.argv[1], sys.argv[2] == 'r'
KR = {t: lies(S + 'klang_ohne/%s_%d.wav' % (welche, t))[:, 0] for t in TASTEN}
if welche == 'suche': br.CP = [s for s in json.load(open(S + 'suche30/grand_piano_31i.lvinst', encoding='utf-8'))['layers'] if 'coreParams' in s][0]['coreParams']
e = np.where(B.f < 1200, np.maximum(eta_s, .023), eta_s)
v = rechne(B, KR, eta=e, rueck=mit)
bericht('%s, bespannt + Ege%s' % (welche, ' + Rueck' if mit else ''), v)
if mit: print('   ', ' '.join('%d:%.1f' % (t, v[t] - v[60]) for t in (39, 40, 41, 48, 49, 50, 60, 61, 62, 74, 75, 76)))
