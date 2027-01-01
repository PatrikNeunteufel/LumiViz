"""Alto flute, shakuhachi, organ pipe and the alto recorder at 440 Hz: bores and fingerings (38-2).

Usage: python 2027-01-01_S327_bohrungen_rest.py [<folder Musikmuseet_CL417_Altblockfloete>]

All in the played air of the library (26.85 C). Deviations are resonances against equal temperament at a' = 440 Hz; the player and the
jet add their part later (38-3, 38-4).
"""
import importlib.util
import math
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).parent


def probe(name):
    spec = importlib.util.spec_from_file_location(name, HERE / f"2027-01-01_S327_{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


G = probe("griffe")
M = G.M
AIR = M.Air(26.85)
hz = lambda key: 440 * 2 ** ((key - 69) / 12)
line = lambda keys, cents: " ".join(f"{k}:{c:+.0f}" for k, c in zip(keys, cents))


def alto_flute():
    s = 4 / 3
    points, holes = M.flute_table()
    points = [(x * s, r * s) for x, r in points]
    holes = [dict(h, x=h["x"] * s, b=h["b"] * s, h=h["h"] * s, pad=tuple(v * s for v in h["pad"])) for h in holes]
    flute, cents = M.Flute(AIR, points, holes), []
    for key, fingers in G.FLUTE.items():
        op = G.open_holes(fingers)
        total = lambda f: M.lips(AIR, 2 * np.pi * f, M.mouth_hole(AIR, 2 * np.pi * f, flute.down(f, op), s), scale=s)
        cents.append(M.resonance(total, hz(key - 5), 150)[1])
    print("alto flute, everything times 4/3, sounding keys:", line([k - 5 for k in G.FLUTE], cents))
    M.summary("alto flute", cents)


def lips_per_key():
    """The length of the pipe for lips and face that puts the resonance of the flute on the key; 6.0 mm is that of Wolfe et al. 2001."""
    points, holes = M.flute_table()
    flute = M.Flute(AIR, points, holes)
    print("\nflute: length of the lip pipe (mm) for 0 cents, and cents per mm at 6 mm")
    for key in range(60, 97, 3):
        op = G.open_holes(G.FLUTE[key])

        def at(l, near):
            """Cents of the same resonance, followed from `near`."""
            z = lambda f: M.lips(AIR, 2 * np.pi * f, M.mouth_hole(AIR, 2 * np.pi * f, flute.down(f, op)), l / 1e3)
            return near + M.resonance(z, hz(key) * 2 ** (near / 1200), 50, 2)[1]
        six = at(6.0, at(6.0, at(6.0, float(np.clip(M.resonance(lambda f: M.lips(AIR, 2 * np.pi * f, M.mouth_hole(AIR, 2 * np.pi * f, flute.down(f, op))), hz(key), 150)[1], -60, 60)))))
        slope, l, c = (at(6.5, six) - at(5.5, six)), 6.0, six
        while abs(c) > 0.5 and 0.5 < l < 14:
            step = float(np.clip(-c / slope, -0.5, 0.5))
            l += step
            c = at(l, c + slope * step)
        print(f"  {key}: {l:4.1f} mm  {slope:+5.1f}")


def shakuhachi():
    """The mouth as a mass of 46 mm of the bore (38-2)."""
    points = [((540 - x) / 1e3, d / 2e3) for x, d in reversed(M.SHAKU_BORE)]
    holes = [dict(x=(540 - x) / 1e3, b=d / 2e3, h=h / 1e3) for x, d, h in reversed(M.SHAKU_HOLES)]
    r0 = points[0][1]

    def total(grip, de, half=None):
        """grip: hole 1 (foot) to 5 (thumb); h = half open."""
        hs = [dict(h, b=h["b"] * (0.5 if g == "h" else 1)) for h, g in zip(holes, reversed(grip))]
        flute = M.Flute(AIR, points, hs)
        return lambda f: flute.down(f, [g in "Oh" for g in reversed(grip)]) + 2j * np.pi * f * AIR.rho * de / (math.pi * r0 ** 2)
    print("\nshakuhachi: one mouth for all fingerings; cents against the played frequencies per register (mean, spread), 23 C")
    for mass in (False, True):
        for l in (0.0380, 0.0406, 0.0430, 0.0460):
            rows = []
            for celsius, table in ((23.0, {n: v[2] for n, v in M.SHAKU.items()}), (26.9, M.SHAKU_MEASURED)):
                air, register = M.Air(celsius), [[], [], [], []]
                for name, goals in table.items():
                    grip = M.SHAKU[name][0]
                    body = M.Flute(air, points, holes)
                    k = lambda f: 2 * np.pi * f / air.c
                    z = lambda f: body.down(f, [g == "O" for g in reversed(grip)]) + 1j * air.rho * air.c / (math.pi * r0 ** 2) * (k(f) * l if mass else np.tan(k(f) * l))
                    for n, goal in enumerate(goals):
                        if goal not in (1475, 887):  # the two that are far off with every mouth
                            register[min(n, 3)].append(M.resonance(z, goal)[1])
                rows.append(register)
            speaker = [c for r in rows[1] for c in r]
            print(f"  {'mass' if mass else 'pipe'} {1e3 * l:.1f} mm: " + "  ".join(f"{np.mean(r):+4.0f} ({np.std(r):3.0f})" for r in rows[0])
                  + f"   loudspeaker {np.mean(speaker):+4.0f} ({np.std(speaker):3.0f})")
    print("resonances below 2400 Hz with the mass of 46 mm, as key and cents")
    for grip in ("XXXXX", "hXXXX", "OXXXX", "OhXXX", "OOXXX", "XXOXX", "OOhXX", "OOOXX", "OOOOX", "XXXOX", "OOXOO", "OOOOO", "XXOOO", "XXXXO", "XOXOO", "OOOXO"):
        row = []
        for f in M.minima(total(grip, 46e-3), 2400):
            k = 69 + 12 * math.log2(M.resonance(total(grip, 46e-3), f, 40)[0] / 440)
            row.append(f"{round(k)}{100 * (k - round(k)):+.0f}")
        print(f"  {grip}  " + "  ".join(row))
    f0 = M.resonance(total("OOXXX", 46e-3), hz(67), 150)[0]
    print("  head: end correction for -100 / -200 cents at G4:",
          " / ".join(f"{1e3 * d:.0f} mm ({1200 * math.log2(M.resonance(total('OOXXX', d), f0 * 2 ** (-c / 1200), 120)[0] / f0):+.0f})" for c, d in ((100, 73e-3), (200, 103e-3))))


def organ():
    print("\norgan pipe: the two principals of Castellengo 1999, key from the length; normal scale 155.5 mm at 8' C, half at 16 semitones")
    for d, l, b, w in ((28.0, 291.0, 20.5, 5.0), (26.0, 225.5, 20.0, 4.0)):
        r = d / 2e3
        slit = 4 * AIR.rho / (math.pi * b / 1e3) * math.log(0.5 * math.tan(math.pi * w / (4 * b)) + 0.5 / math.tan(math.pi * w / (4 * b)))
        mass = slit + AIR.rho / (math.pi * r * r) * 0.82 * r  # Verge, Ernoult & Fabre eq. (11), without ears
        flute = M.Flute(AIR, [(0, r), (l / 1e3, r)], [])
        f0, _, q = M.resonance(lambda f: flute.down(f, []) + 2j * np.pi * f * mass, AIR.c / (2 * (l / 1e3 + 0.05)), 250)
        key = 69 + 12 * math.log2(f0 / 440)
        normal = 155.5 * 2 ** (-(key - 36) / 16)
        print(f"  d {d:.0f} x {l} mm: mouth as length {1e3 * mass * math.pi * r * r / AIR.rho:.0f} mm, {f0:.0f} Hz = key {key:.1f}, Q {q:.0f}; normal scale {normal:.1f} mm, "
              f"so {16 * math.log2(d / normal):+.1f} semitones; mouth {b / (math.pi * d):.3f} of the girth, cut-up {w / b:.2f}")
    print("  key: diameter, mouth width, cut-up, length (mm) at - 4 semitones, mouth 0.24 of the girth, cut-up 0.32; partials of the resonances in cents against the harmonics")
    for key in (36, 48, 60, 72, 84, 96):
        d = 155.5 * 2 ** (-(key + 4 - 36) / 16)
        b, r = 0.24 * math.pi * d, d / 2e3
        w = 0.32 * b
        slit = 4 * AIR.rho / (math.pi * b / 1e3) * math.log(0.5 * math.tan(math.pi * w / (4 * b)) + 0.5 / math.tan(math.pi * w / (4 * b)))
        mass = slit + AIR.rho / (math.pi * r * r) * 0.82 * r
        l = AIR.c / (2 * hz(key)) - 0.6133 * r - mass * math.pi * r * r / AIR.rho
        for _ in range(4):
            flute = M.Flute(AIR, [(0, r), (l, r)], [])
            total = lambda f: flute.down(f, []) + 2j * np.pi * f * mass
            f0, c, q = M.resonance(total, hz(key), 100)
            l *= 2 ** (c / 1200)
        higher = [M.resonance(total, n * hz(key), 100)[1] for n in (2, 3, 4)]
        print(f"  {key}: {d:6.1f} {b:6.1f} {w:5.1f} {1e3 * l:7.1f}   Q {q:3.0f}   " + " ".join(f"{h:+.0f}" for h in higher))


def recorder(folder):
    """The Poerschmann recorder at 440 Hz: every dimension times 415 / 440, or only the lengths; prints only deviations, no dimensions (FL4-1 a)."""
    rows = [z.split("\t") for z in (pathlib.Path(folder) / "2026-12-31_S327_altblockfloete_masse_cl417.tsv").read_text("utf-8").splitlines() if not z.startswith("#")]
    bore = [(float(r[2]) / 1e3, float(r[5]) / 2e3) for r in rows if r[0] == "bohrung" and r[1] != "ende"]
    head = {r[1]: float(r[5]) / 1e3 for r in rows if r[0] == "kopf"}
    o = head["kernspalt_ende_x"]
    end = next(float(r[2]) / 1e3 for r in rows if r[:2] == ["bohrung", "ende"])
    window = M.load(HERE / "2026-12-31_S327_fenster_und_bak.py").inertance
    grips = {}
    for z in (pathlib.Path(folder) / "2026-12-31_S327_altblockfloete_stimmung_cl417.tsv").read_text("utf-8").splitlines():
        if not z.startswith(("#", "note")):
            grips.setdefault(int(z.split("\t")[1]), z.split("\t")[4])
    print("\nalto recorder: resonance against the key; the original against a' = 415 Hz")
    of_original = None
    for label, along, across, pitch in (("original", 1.0, 1.0, 415 / 440), ("every dimension", 415 / 440, 415 / 440, 1.0), ("only lengths", 415 / 440, 1.0, 1.0)):
        points = [(x * along, r * across) for x, r in [(0.0, bore[0][1])] + [(x - o, r) for x, r in bore if x > o] + [(end - o, bore[-1][1])]]
        holes = [dict(x=(float(r[2]) / 1e3 - o) * along, b=float(r[5]) / 2e3 * across, h=float(r[6]) / 1e3 * across, finger=True) for r in rows if r[0] == "loch"]
        mass = sum(window(math.radians(15), 5.6e-3 * across, bore[0][1] * across, head["fenster_breite"] * across, head["fenster_laenge_W"] * across)) * AIR.rho / 1.2
        cents, quality = [], []
        for key, grip in grips.items():
            hs = [dict(h) for h in holes]
            if "Ø" in grip:
                hs[0]["b"] = 1.5e-3 * across
            flute = M.Flute(AIR, points, hs)
            r = M.resonance(lambda f: flute.down(f, [str(i) not in grip for i in range(8)]) + 2j * np.pi * f * mass, hz(key) * pitch, 250)
            cents.append(r[1])
            quality.append(r[2])
        of_original = of_original or cents
        d = np.array(cents) - of_original
        print(f"  {label}: {line(grips, cents)}")
        M.summary(label, cents)
        print(f"    against the original: mean {d.mean():+.1f}, spread {d.std():.1f}, from {d.min():+.0f} to {d.max():+.0f}; Q {np.mean(quality):.1f}")


if __name__ == "__main__":
    alto_flute()
    lips_per_key()
    shakuhachi()
    organ()
    if len(sys.argv) > 1:
        recorder(sys.argv[1])
