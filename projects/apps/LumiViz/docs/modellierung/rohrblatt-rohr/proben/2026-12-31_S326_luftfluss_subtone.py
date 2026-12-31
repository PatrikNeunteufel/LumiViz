# The flow of a subtone against two laws (37-8e). Argument: the output of 2026-12-31_S326_luftfluss_spielweisen with an argument (ways of playing).
import math, sys, statistics as s
F = sys.argv[1]
d, n = {}, None
for l in open(F, encoding='utf8'):
    p = l.split('|')[0].split()
    if len(p) == 1: n = p[0]; d[n] = []
    elif len(p) == 7: d[n].append([float(x) for x in p])
def flow(a, x):
    x *= 2
    return a[1] * (a[2] / a[1]) ** x if x < 1 else a[2] * (a[3] / a[2]) ** (x - 1)
for n, v in d.items():
    A = [math.log(a[4] / flow(a, .15)) for a in v] + [math.log(a[6] / flow(a, .3)) for a in v]
    B = [math.log(a[4] / a[2]) for a in v] + [math.log(a[6] / a[3]) for a in v]
    k = len(v)
    for name, X in (('A', A), ('B', B)):
        m = s.median(X)
        e = sorted(abs(x - m) for x in X)
        print(n, name, 'share mf %.2f ff %.2f all %.3f | median error %.0f %% 90 %% %.0f %%' % (math.exp(s.median(X[:k])), math.exp(s.median(X[k:])), math.exp(m), 100 * (math.exp(e[k]) - 1), 100 * (math.exp(e[int(1.8 * k)]) - 1)))
