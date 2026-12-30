"""S326 (37-7e): Schwankung und Geraeusch des Kerns an die Aufnahmen anpassen.
    atem_anpassen.py <atem.exe> <atem_aufnahmen.tsv> geraeusch <instrument> [K,K,...] [Q,Q,...]
    atem_anpassen.py <atem.exe> <atem_aufnahmen.tsv> schwankung
    atem_anpassen.py <atem.exe> <atem_aufnahmen.tsv> pruefe <instrument>:<staerke>:<satz> ...
Geraeusch: das Gitter rechnet mit einem kleinen eps, der Abstand wird je Staerke in dB verschoben (das Geraeusch waechst mit eps);
Fehler = Effektivwert der dB-Abstaende ueber die Oktaven 250 Hz bis 4 kHz, die bei der Sammlung zaehlen."""
import collections, importlib.util, math, pathlib, statistics as st, subprocess, sys


def laden(name, datei):
    spec = importlib.util.spec_from_file_location(name, pathlib.Path(__file__).with_name(datei))
    m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
    return m


z = laden("z", "2026-12-30_S326_atem_ziele.py")
KURZ = {"clarinet": "clarinet", "soprano_saxophone": "soprano", "alto_saxophone": "alto", "tenor_saxophone": "tenor", "oboe": "oboe", "bassoon": "bassoon"}
ST = {"0": ("pp",), "0.5": ("mf", "vl2"), "1": ("ff", "vl3")}
EPS = 0.002


def modell(exe, saetze, saaten=1):
    p = subprocess.run([exe, "modell", "12", str(saaten), *saetze], capture_output=True, text=True)
    if p.returncode: sys.exit(p.stderr)
    d = collections.defaultdict(list)
    for q in p.stdout.splitlines():
        w = q.split("\t")
        if w[4] != "daneben": d[w[0]].append([float(x) if "nan" not in x else math.nan for x in w[4:]])
    return {k: ([st.median(x[i] for x in v) for i in (2, 3, 4)], [st.median(x[i] for x in v) for i in (5, 6, 7)], [st.median(x[8 + b] for x in v) for b in range(7)], len(v)) for k, v in d.items()}


def ziel_von(ziel, inst, s):
    return [v for k, v in ziel.items() if k[0] == KURZ[inst] and k[1] in ST[s]]


def abstaende(g, ziele):
    return [g[b] - q[2][b] for q in ziele for b in range(1, 6) if q[2][b] is not None]


if __name__ == "__main__":
    exe, ziel, was, rest = sys.argv[1], z.ziele(sys.argv[2]), sys.argv[3], sys.argv[4:]
    if was == "geraeusch":
        inst = rest[0]
        ks = rest[1].split(",") if len(rest) > 1 else ["6", "12", "24", "48"]
        qs = rest[2].split(",") if len(rest) > 2 else ["0.5", "1", "2", "4"]
        name = lambda s, k, q: f"{inst}:{s}:eps={EPS},k={k},q={q}"
        m = modell(exe, [name(s, k, q) for s in ST for k in ks for q in qs if ziel_von(ziel, inst, s)])
        aus = []
        for k in ks:
            for q in qs:
                quadrate, eps, form = [], [], []
                for s in ST:
                    zi = ziel_von(ziel, inst, s)
                    if not zi: continue
                    a = abstaende(m[name(s, k, q)][2], zi); mitte = st.mean(a)
                    quadrate += [(x - mitte) ** 2 for x in a]
                    eps.append(EPS * 10 ** (-mitte / 20)); form.append([round(x - mitte) for x in m[name(s, k, q)][2]])
                aus.append((math.sqrt(st.mean(quadrate)), k, q, eps, form))
        for f, k, q, eps, form in sorted(aus)[:4]:
            print(f"{inst} K {k} Q {q} Fehler {f:.1f} dB eps " + " / ".join(f"{e:.4f}" for e in eps), form)
    elif was == "schwankung":
        saetze = [f"{i}:{s}:cent=2,strength=0.03,corner=0.5" for i in KURZ for s in ST]
        m = modell(exe, saetze, 6)
        w = laden("w", "2026-12-30_S326_atem_schwankung.py")
        ecken = [.2, .3, .4, .5, .7, 1, 1.5, 2]
        B = {(fc, T): w.np.log(w.baender(fc, 10.01, T)) for fc in ecken for T in (2.2, 6.0)}
        eins = w.baender(0.5, 10.01, 2.2)
        for k in saetze:
            i, s, _ = k.split(":")
            q = [(w.FENSTER.get(e[2], 6.0), v) for e, v in ziel.items() if e[0] == KURZ[i] and e[1] in ST[s]]
            je = math.sqrt(m[k][1][1] / eins[1] * m[k][1][2] / eins[2]) / 0.03  # dB je Staerke, an 2-20 Hz
            text = "ohne Messung"
            if q:
                fehler, fc, (cent, dB) = min((w.passe(q, B, fc) for fc in ecken), key=lambda x: x[0])
                text = f"Ecke {fc} Hz, Cent {cent:.2f}, dB {dB:.2f} -> strength {dB / je:.4f}, Fehler {fehler:.1f}"
            print(f"{i} {s}: {je:.1f} dB je Staerke; {text}")
    else:
        m = modell(exe, rest, 4)
        for k in rest:
            i, s, _ = k.split(":"); c, d, g, n = m[k]
            print(f"{i} {s}: Cent " + "/".join(f"{x:.1f}" for x in c) + " dB " + "/".join(f"{x:.2f}" for x in d) + " Geraeusch " + " ".join(f"{x:.0f}" for x in g) + f" ({n})")
            for q in ziel_von(ziel, i, s): print("      gemessen: Cent " + "/".join(f"{x:.1f}" for x in q[0]) + " dB " + "/".join(f"{x:.2f}" for x in q[1]) + " Geraeusch " + " ".join("-" if x is None else f"{x:.0f}" for x in q[2]))
