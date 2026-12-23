"""31i-8: erste Ordnung gegen die gekoppelte Loesung. Saite aus ihren Moden (starrer Steg, Anschlag bei 0,12 L), exakt:
F = F_starr / (1 + Z(s) Y(s)), Z(s) = N Z0 2 f1 sum_k [1/(s+a+jw_k) + 1/(s+a-jw_k)]; gerechnet auf s = sigma + jw (kein Umlauf der FFT)."""
import sys
sys.path.insert(0, 'C:/Users/patri/AppData/Local/Temp/claude/s/759464710069/scratchpad')
from boden_rueck import *
B = Boden(R + 'instrument_bodies/steinway_d.lvinstbody'); r = Rueck(B, B.eta)
N = 1 << 17; SIG = 4.0; zeit = np.arange(N) / RATE  # 2,7 s
w = 2 * np.pi * np.fft.rfftfreq(N, 1 / RATE); bis = np.searchsorted(w, 2 * np.pi * 3000); s = SIG + 1j * w[:bis]


def druck_s(F, t):
    wn = 2 * np.pi * B.f; a = B.spalte(t)[:, None] * B.rad; H = np.zeros((len(w), 2), complex); Y = np.zeros(bis, complex)
    for i in range(0, bis, 2048):
        q = s[i:i + 2048, None]; G = 1 / (wn ** 2 + q ** 2 + B.eta * wn * q)
        H[i:i + 2048] = (q ** 2 * G) @ a; Y[i:i + 2048] = (q * G) @ (B.spalte(t) ** 2)
    return H, Y


for t in (int(x) for x in sys.argv[1:]):
    f1, z, b, a0 = saite(t); ks = [k for k in range(1, 40) if k * f1 < 2500]
    fk = np.array([k * f1 * np.sqrt((1 + b * k * k) / (1 + b)) for k in ks]); amp = np.sin(np.pi * 0.12 * np.array(ks)) / (1 + (fk / 800) ** 2)
    kraft = sum(a * np.exp(-a0 * zeit) * np.sin(2 * np.pi * f * zeit) for a, f in zip(amp, fk))
    kraft *= np.minimum(1, zeit / 0.002)
    H, Y = druck_s(None, t)
    Z = 2 * f1 * z * sum(1 / (s + a0 + 2j * np.pi * f) + 1 / (s + a0 - 2j * np.pi * f) for f in fk)
    F = np.fft.rfft(kraft * np.exp(-SIG * zeit)); F[bis:] = 0
    aus = lambda X: np.fft.irfft(X[:, None] * H, N, axis=0) * np.exp(SIG * zeit)[:, None]
    X = F.copy(); X[:bis] = F[:bis] / (1 + Z * Y)
    erste = sum(a * np.exp(-(a0 + d) * zeit) * np.sin(2 * np.pi * f * zeit) for a, f, d in zip(amp, fk, [2 * f1 * z * r.re_y(t, f) for f in fk])) * np.minimum(1, zeit / 0.002)
    E = np.fft.rfft(erste * np.exp(-SIG * zeit)); E[bis:] = 0
    l0, le, l1 = lufs(aus(F)), lufs(aus(X)), lufs(aus(E))
    print('%d  starr %.1f | erste Ordnung %+.1f | exakt %+.1f LU' % (t, l0, l1 - l0, le - l0), flush=True)
