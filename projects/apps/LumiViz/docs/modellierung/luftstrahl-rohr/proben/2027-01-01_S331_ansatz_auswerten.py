"""S331 (38-6): medians of the onset measurement (2027-01-01_S331_ansatz.cpp) per instrument, register, dynamic and source.

    python 2027-01-01_S331_ansatz_auswerten.py <onset.tsv> [<onset.tsv> ...]
"""
import collections
import math
import statistics as st
import sys

NAMES = "rise t2 t3 o2 o3 r20 r10 r3 held peak low high hlow hhigh".split()
FROM = {"altoflute": (69, 81), "recorder": (79, 999), "organ8": (48, 72), "organq": (48, 72)}  # the others 74, 86
ORDER = {"pp": 0, "mf": 1, "ff": 2, "x": 3}

d = collections.defaultdict(list)
for name in sys.argv[1:]:
    for z in open(name, encoding="utf-8"):
        w = z.rstrip().split("\t")
        if w[0] == "source" or len(w) < 19 or w[2] not in ORDER:
            continue
        a, b = FROM.get(w[1], (74, 86))
        d[w[1], 1 + (int(w[3]) >= a) + (int(w[3]) >= b), w[2], w[0]].append([float(x) for x in w[5:]])

print("instrument reg dyn source            n | " + " ".join(f"{n:>6}" for n in NAMES))
for k in sorted(d, key=lambda k: (k[0], k[1], ORDER[k[2]], k[3])):
    row = []
    for i in range(len(NAMES)):
        q = [x[i] for x in d[k] if not math.isnan(x[i])]
        row.append(f"{st.median(q):6.1f}" if q else "     -")
    print(f"{k[0]:11}{k[1]} {k[2]:2} {k[3]:16}{len(d[k]):4} | " + " ".join(row))
