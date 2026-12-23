"""Zwischenform: Gewicht^(zu^m), zu = 1 - Stufe/16; je Stufe ein Lauf, daraus nur diese Stufe."""
import importlib.util, math, sys, io, contextlib
from concurrent.futures import ThreadPoolExecutor
q = open(__file__.replace('zwischenform', 'halbpedal'), encoding='utf-8').read().split('faelle =')[0]
exec(q)
auf = [(n, b, m, s) for n in (2.5, 3.0) for b in (1.0, 1.25) for m in (1.0, 2.0) for s in ZIEL]
with ThreadPoolExecutor(3) as ex:
    erg = list(ex.map(lambda a: lauf((a[0], a[1], (1 - a[3] / 16) ** a[2]))[1][a[3]], auf))
w = {}
for a, e in zip(auf, erg):
    w.setdefault(a[:3], {})[a[3]] = e
for k, v in w.items():
    f = [[abs(math.log(v[s][i] / ZIEL[s][i])) for s in ZIEL] for i in (0, 1)]
    print('N %.1f B %.2f m %.0f' % k, '| Mittel %.2f / %.2f, groesster %.2f / %.2f |' % (*(math.exp(sum(x) / 7) for x in f), *(math.exp(max(x)) for x in f)),
          ' '.join('%d:%.2f/%.2f' % (s, *v[s]) for s in v))
