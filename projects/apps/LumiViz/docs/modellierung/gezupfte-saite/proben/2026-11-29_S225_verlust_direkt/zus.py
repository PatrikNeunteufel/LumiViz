import re, sys
for f in ("wh", "wc"):
    d = {}
    for z in open(sys.argv[1] + f"/{f}.txt"):
        m = re.match(r"(harfe|cembalo) (\d+) (.*)", z)
        if not m:
            print("?", z.strip()[:200]); continue
        for x in m[3].split(" | "):
            g = re.match(r"([\d.]+): ([\d.]+) Cent M (\d+) glatt ([+-][\d.]+) LU ([+-][\d.]+) dB, genau ([+-][\d.]+) LU ([+-][\d.]+) dB", x.strip())
            if g: d.setdefault(g[1], []).append((int(m[2]),) + tuple(float(g[i]) for i in range(2, 8)))
            else: print("?", m[2], x)
    for c, l in d.items():
        a = lambda i: max(l, key=lambda x: abs(x[i]))
        print(f, c, "n", len(l), "glatt LU max", a(3)[0], a(3)[3], "dB max", a(4)[0], a(4)[4], "genau LU", a(5)[0], a(5)[5], "dB", a(6)[0], a(6)[6],
              "| >0,05 LU:", [(x[0], x[3]) for x in l if abs(x[3]) > .05], "| >0,3 dB:", [(x[0], x[4]) for x in l if abs(x[4]) > .3],
              "| genau >0,1:", len([x for x in l if abs(x[5]) > .1]), "| M", int(sum(x[2] for x in l)))
