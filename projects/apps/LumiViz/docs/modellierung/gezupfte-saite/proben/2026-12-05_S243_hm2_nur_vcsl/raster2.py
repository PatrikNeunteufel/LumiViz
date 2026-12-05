import contextlib, io, math, pathlib, sys, warnings
warnings.simplefilter("ignore")
import numpy as np
sys.path.insert(0, str(pathlib.Path(__file__).parent))
with contextlib.redirect_stdout(io.StringIO()):
    import raster as R


def wert(*p, zus=False):
    a, b, lc = R.rechne(*p, zus=zus)
    e = np.concatenate([np.log2(a / R.mf), np.log2(b / R.ms)])
    return math.sqrt(np.nanmean(e ** 2)), lc


print("Form eta_A (Valette): eta_F, eta_A, eta_B -> Okt., Le Carrou")
E = []
for eF in (0.0, 2.5e-5, 5e-5, 1e-4, 1.5e-4, 2e-4):
    for eA in (0.1, 0.15, 0.2, 0.25, 0.3, 0.4):
        for eB in (6e-3, 8e-3, 1e-2, 1.2e-2, 1.5e-2):
            E.append((*wert(eF, eA, 0, eB), eF, eA, eB))
E.sort(key=lambda q: q[0])
for q in E[:4]:
    print("   frei  ", round(q[0], 3), q[2:], [round(v, 3) for v in q[1]])
for q in [q for q in E if q[1][1] <= 0.121][:5]:
    print("   LC <= 0,12", round(q[0], 3), q[2:], [round(v, 3) for v in q[1]])
print("Form Luft nach Woodhouse & Lynch-Aird (wie Darm und Nylon), eta_F, eta_B")
E = []
for eF in (0.0, 2.5e-5, 5e-5, 7.5e-5, 1e-4, 1.5e-4):
    for eB in (6e-3, 8e-3, 1e-2, 1.2e-2, 1.5e-2, 2e-2):
        E.append((*wert(eF, 0, 1, eB, zus=True), eF, eB))
E.sort(key=lambda q: q[0])
for q in E[:3]:
    print("   frei  ", round(q[0], 3), q[2:], [round(v, 3) for v in q[1]])
for q in [q for q in E if q[1][1] <= 0.121][:5]:
    print("   LC <= 0,12", round(q[0], 3), q[2:], [round(v, 3) for v in q[1]])
