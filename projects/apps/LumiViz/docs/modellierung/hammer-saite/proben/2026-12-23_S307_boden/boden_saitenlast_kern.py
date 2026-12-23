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
