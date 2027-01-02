"""S331 (38-6): noise and fluctuation of the flutes on the test bench against the recordings, both through the same program.

    python 2027-01-01_S331_atem_anpassen.py <breath.exe> <atem.exe> <recordings.tsv> <work folder> noise <inst> <k,k,...> <q,q,...> [keys=8] [small=0.05] [far=1]
    python ...                                                                                    slow <inst> [keys=8] [seeds=4]
    python ...                                                                                    check <inst> <set for pp> <set for mf> <set for ff>   (one set at recorder and organ)
Lists: environment FLUTE_LISTS = <list flute>;<list alto>;<table recorder>;<list shakuhachi>
breath.exe = 2027-01-01_S331_atem_floeten.cpp, atem.exe = ../../rohrblatt-rohr/proben/2026-12-30_S326_atem.cpp, recordings.tsv = its output for the list of
2027-01-01_S327_ziele_liste.py. An octave counts in a collection as in 2026-12-30_S326_atem_ziele.py: 6 dB above the floor of the recording, in a third of the tones.
noise: every pair k, q is computed with one small `force`; the distance to the recordings is taken out per dynamic (the noise grows with it), what is left is the error.
"""
import collections
import importlib.util
import math
import os
import pathlib
import shutil
import statistics as st
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
REED = HERE.parents[1] / "rohrblatt-rohr" / "proben"


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, file)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


z = load("z", REED / "2026-12-30_S326_atem_ziele.py")
NAME = {"flute": "flute", "alto": "altoflute", "recorder": "recorder", "organ": "organ8", "shakuhachi": "flute"}  # no dynamics recorded at the shakuhachi: as the flute
DYN = {"pp": "0", "mf": "0.5", "ff": "1", "x": "0"}
BAND = ("125", "250", "500", "1k", "2k", "4k", "8k")


def lists():
    a = os.environ["FLUTE_LISTS"].split(";")
    return {"flute": a[0], "alto": a[1], "recorder": a[2], "shakuhachi": a[3], "organ": "-"}


def dynamics(inst):
    return ("x",) if inst in ("recorder", "organ") else ("pp", "mf", "ff")


def render(breath, atem, work, jobs):
    """{name of the job: medians as in `ziele`, number of tones}"""
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    subprocess.run([breath, "render", work, *jobs], check=True)
    p = subprocess.run([atem, "aufnahmen", f"{work}/list.tsv", "10"], capture_output=True, text=True, check=True)
    d = collections.defaultdict(list)
    for q in p.stdout.splitlines():
        w = q.split("\t")
        d[w[0]].append([float("nan") if "nan" in x else float(x) for x in w[4:]])
    shutil.rmtree(work, ignore_errors=True)
    return {k: ([st.median(x[i] for x in v) for i in (2, 3, 4)], [st.median(x[i] for x in v) for i in (5, 6, 7)], [st.median(x[8 + b] for x in v) for b in range(7)], len(v)) for k, v in d.items()}


def goals(rec, inst, dyn, slow=False):
    """The collections that count: without vibrato for the fluctuation, except at the alto flute, which has nothing else."""
    out = []
    for (i, s, source), v in z.ziele(rec).items():
        if i != NAME[inst] and not (inst == "organ" and i == "organq") or s != dyn:
            continue
        if slow and source.endswith("_vib") and inst != "alto":
            continue
        out.append((source, v))
    return out


def apart(model, goal):
    return [(b, model[b] - v[2][b]) for _, v in goal for b in range(1, 7) if v[2][b] is not None]


def show(name, m, goal):
    line = lambda c, d, g: "cent " + "/".join(f"{x:.1f}" for x in c) + "  dB " + "/".join(f"{x:.2f}" for x in d) + "  noise " + " ".join("  -" if x is None else f"{x:3.0f}" for x in g)
    print(f"{name:24} {line(*m[:3])}  ({m[3]})")
    for source, v in goal:
        print(f"   {source:21} {line(*v[:3])}  ({v[3]})")


if __name__ == "__main__":
    breath, atem, rec, work, what, inst = sys.argv[1:7]
    rest = [a for a in sys.argv[7:] if not a.startswith(("keys=", "small=", "seeds=", "far="))]
    opt = dict(a.split("=") for a in sys.argv[7:] if a.startswith(("keys=", "small=", "seeds=", "far=")))
    file, keys = lists()[inst], opt.get("keys", "8")
    if what == "noise":
        eps = float(opt.get("small", 0.05))
        ks, qs = rest[0].split(","), rest[1].split(",")
        name = lambda s, k, q: f"{s}_{k}_{q}"
        m = render(breath, atem, work, [f"{name(s, k, q)}|{inst}|{file}|{DYN[s]}|far={opt.get('far', 0)},force={eps},k={k},q={q},keys={keys},seconds=2.5" for s in dynamics(inst) for k in ks for q in qs])
        out = []
        for k in ks:
            for q in qs:
                square, values, form = [], [], []
                for s in dynamics(inst):
                    a = apart(m[name(s, k, q)][2], goals(rec, inst, s))
                    middle = st.mean(x for _, x in a)
                    square += [(x - middle) ** 2 for _, x in a]
                    values.append(eps * 10 ** (-middle / 20))
                    form.append(" ".join(f"{x - middle:.0f}" for x in m[name(s, k, q)][2][1:]))
                out.append((math.sqrt(st.mean(square)), k, q, values, form))
        for e, k, q, v, form in sorted(out)[:8]:
            print(f"{inst} k {k} q {q}: error {e:.1f} dB, force " + " / ".join(f"{x:.4f}" for x in v) + "   250..8k: " + " | ".join(form))
        for s in dynamics(inst):
            for source, v in goals(rec, inst, s):
                print(f"   {s} {source:12} " + " ".join("-" if x is None else f"{x:.0f}" for x in v[2][1:]))
    elif what == "slow":
        w = load("w", REED / "2026-12-30_S326_atem_schwankung.py")
        corners = [.2, .3, .4, .5, .7, 1, 1.5, 2, 3]
        B = {(fc, T): w.np.log(w.baender(fc, 10.01, T)) for fc in corners for T in (2.2, 6.0)}
        one = w.baender(0.5, 10.01, 2.2)
        test = 0.03
        m = render(breath, atem, work, [f"{s}|{inst}|{file}|{DYN[s]}|strength={test},corner=0.5,keys={keys},seeds={opt.get('seeds', '4')}" for s in dynamics(inst)])
        for s in dynamics(inst):
            g = m[s]
            per = math.sqrt(g[1][1] / one[1] * g[1][2] / one[2]) / test   # dB per unit of strength, at 2 to 20 Hz
            cents = math.sqrt(g[0][1] / one[1] * g[0][2] / one[2]) / test  # the pitch that comes along
            goal = [(w.FENSTER.get(source, 6.0), v) for source, v in goals(rec, inst, s, True)]
            error, fc, (cent, dB) = min((w.passe(goal, B, fc) for fc in corners), key=lambda x: x[0])
            print(f"{inst} {s}: {per:.1f} dB and {cents:.0f} cents per unit of strength; corner {fc} Hz, wanted {cent:.2f} cents, {dB:.2f} dB -> strength {dB / per:.4f} (brings {dB / per * cents:.1f} cents along), error {error:.1f}")
    else:
        sets = dict(zip(dynamics(inst), rest))
        m = render(breath, atem, work, [f"{s}|{inst}|{file}|{DYN[s]}|{v},keys={keys},seeds={opt.get('seeds', '4')}" for s, v in sets.items()])
        for s in sets:
            goal = goals(rec, inst, s)
            show(f"{inst} {s}", m[s], goal)
            slow = goals(rec, inst, s, True)
            ratio = lambda part, i: m[s][part][i] / math.exp(st.mean(math.log(v[part][i]) for _, v in slow))
            a = apart(m[s][2], goal)
            print("   against the mean of the collections: cent x" + " ".join(f"{ratio(0, i):.2f}" for i in range(3)) + "  dB x" + " ".join(f"{ratio(1, i):.2f}" for i in range(3))
                  + "  noise " + " ".join(f"{BAND[b]} {st.mean(x for c, x in a if c == b):+.0f}" for b in range(1, 7) if any(c == b for c, _ in a)))
