"""S311 (36-2): Schwellen der Klasse 3 gegen die echten Instrumente - wie viele Aufnahmen hielten eine Schwelle selbst?

    python schwellen_proben.py <praefix der tabellen>
"""
import contextlib
import importlib.util
import io
import math
import sys
from collections import defaultdict
from pathlib import Path

spec = importlib.util.spec_from_file_location("aus", Path(__file__).with_name("2026-12-26_S311_ziele_auswerten.py"))
A = importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):
    spec.loader.exec_module(A)
med, q, f = A.med, A.q, A.f


def reihen(inst, staerken, ohne=()):
    aus = []
    for i in inst:
        for qu in A.QUELLEN:
            for s in staerken:
                l = {k: v for k, v in A.je_taste(A.teil(A.arco, qu, i, s), "lufs_max").items() if k not in ohne}
                k = A.kenn(l)
                if k:
                    aus.append((qu, i, s, k))
    return aus


print("# Schwellen gegen die echten Instrumente (S311)\n\n## Lautheit gestrichen\n\n| Gruppe | Schwelle | halten |\n|---|---|---|")
for name, inst, st, ohne in (("Violine, Viola, Cello mf und ff", A.INST[:3], ("mf", "ff"), ()), ("Violine, Viola, Cello pp und mp", A.INST[:3], ("pp", "mp"), ()),
                             ("Kontrabass", A.INST[3:], ("pp", "mf", "ff"), ()), ("Kontrabass ohne Taste 44", A.INST[3:], ("pp", "mf", "ff"), (44,))):
    r = reihen(inst, st, ohne)
    for sp, gr, mi in ((15, 12, 3), (18, 15, 4), (22, 12, 4), (22, 17, 4), (24, 20, 4)):
        print(f"| {name} | {sp} / {gr} / {mi} | {sum(k[0] <= sp and k[1] <= gr and k[2] <= mi for *_, k in r)} von {len(r)} |")
print("\nKontrabass ohne Taste 44:", "; ".join(f"{a} {s} {f(k[0])} / {f(k[1])} / {f(k[2])}" for a, _, s, k in reihen(["bass"], ("pp", "mf", "ff"), (44,))))

print("\n## Klangfarbe: eine Sammlung gegen die andere\n\nGruppe = Saite x Staerke, Unterschied der Mediane ueber die gemeinsamen Tasten. Anteil der Gruppen, die halten; dann Anteil der einzelnen Tasten.\n")
T = [1, 2, 3, 4, 5, 6, 8, 10]
gruppen, tasten = [], []
for i in A.INST:
    for a, b in [("iowa", "tinysol")] + ([("iowa", "tunote"), ("tinysol", "tunote")] if i == "violin" else []):
        g = defaultdict(list)
        for z in A.arco:
            if z["instrument"] == i and z["quelle"] in (a, b) and math.isfinite(z["f0"]):
                g[(z["quelle"], z["staerke"], z["saite"], z["midi"])].append(z)
        sa = defaultdict(list)
        for (qu, s, st, m), v in g.items():
            if qu == a and (b, s, st, m) in g:
                w = g[(b, s, st, m)]
                d = {k: med([z[f"h{k}"] for z in v]) - med([z[f"h{k}"] for z in w]) for k in T}
                d["sp"] = math.log2(med([z["schwerpunkt_hz"] for z in v]) / med([z["schwerpunkt_hz"] for z in w]))
                sa[(s, st)].append(d), tasten.append(d)
        gruppen += [{k: med([d[k] for d in x]) for k in x[0]} for x in sa.values() if len(x) >= 4]


def haelt(d, unten, oben, sp, aus):
    r = sum(abs(d[k]) > (unten if k <= 4 else oben) for k in T if math.isfinite(d[k]))
    return r <= aus and abs(d["sp"]) <= math.log2(sp)


print(f"{len(gruppen)} Gruppen, {len(tasten)} Tasten\n\n| H1–H4 | H5–H10 | Schwerpunkt | Teiltoene daneben erlaubt | Gruppen | Tasten |\n|---|---|---|---|---|---|")
for unten, oben, sp, aus in ((2, 2, 1.1, 0), (3, 6, 1.3, 0), (3, 6, 1.3, 1), (4, 8, 1.4, 0), (4, 8, 1.4, 1), (6, 10, 1.5, 1)):
    print(f"| {unten} | {oben} | {f(sp)} | {aus} | " + " | ".join(f"{100 * sum(haelt(d, unten, oben, sp, aus) for d in x) / len(x):.0f} %" for x in (gruppen, tasten)) + " |")

print("\n## Ansatz: Anteil der Toene, an denen die Tonhoehe rechtzeitig steht\n\n| Sammlung | Instrument | Staerke | bis 50 ms | bis 90 ms | bis 90 ms oder 18 Perioden | Zahl |\n|---|---|---|---|---|---|---|")
for i in A.INST:
    for qu in A.QUELLEN:
        for s in ("mf", "ff"):
            x = [z for z in A.teil(A.arco, qu, i, s) if isinstance(z["ansatz_ton_s"], float) and math.isfinite(z["ansatz_ton_s"]) and z["ansatz_schwelle_db"] < -25]
            if len(x) >= 10:
                p = lambda b: f"{100 * sum(b(z) for z in x) / len(x):.0f} %"
                print(f"| {qu} | {A.NAME[i]} | {s} | {p(lambda z: z['ansatz_ton_s'] <= .05)} | {p(lambda z: z['ansatz_ton_s'] <= .09)} | {p(lambda z: z['ansatz_ton_s'] <= max(.09, 18 / z['f0']))} | {len(x)} |")
