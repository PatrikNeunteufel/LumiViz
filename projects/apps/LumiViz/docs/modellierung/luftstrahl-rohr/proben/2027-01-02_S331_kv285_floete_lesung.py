"""KV 285, flute, first reading at the Breitkopf print. Token: [~]note[#n b][octave]duration[.][t]; ~ = slurred/tied to the note before;
r = rest; duration in sixteenths, '/' = triplet eighth (4/3). Key D major applied to f and c. Grace notes left out (not counted)."""
import re
S = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
def lies(t):
    out, p = [], 0.0
    for k in t.split():
        m = re.fullmatch(r"(~?)([a-gr])([#nb]?)(\d?):([\d./]+?)(!?)(t?)", k)
        assert m, k
        d = 4 / 3 if m[5] == "/" else float(m[5])
        if m[2] != "r":
            a = {"#": 1, "b": -1, "n": 0}.get(m[3], 1 if m[2] in "fc" else 0)
            out.append((p, d, 12 * (int(m[4]) + 1) + S[m[2].upper()] + a, bool(m[1]), bool(m[6]), bool(m[7])))
        p += d
    return out, p
T1 = """a5:8 f5:4t ~f5:3 g5:1|b5:2 ~a5:2 a5:8 f5:2 e5:1 d5:1|d5:2 e5:1 f5:1 g5:1 a5:1 b5:1 c6:1 d6:1 c6:1 d6:1 c6:1 d6:1 c6:1 d6:1 c6:1|d6:2 c6:1 b5:1 a5:4 r:8|a5:8 a5:6t b5:2
d5:2 ~c5:2 c5:8 ~d5:4|f5:2 ~e5:2 g5:2 ~f5:2 a5:2 ~g5:2 f5:2 ~e5:2|g5:2 ~f5:2 b5:2 ~a5:2 a5:4 r:4|a5:8 a5:6t b5:2|d5:2 ~c5:2 c6:8 d6:4|d#6:2 ~e6:2 e6:6 c6:2 a5:2 g5:2|f5:2 e5:1 d5:1 d5:4 r:8|r:16
r:16|r:16|r:14 a5:2|d6:2 ~b5:2 g5:2! g5:2! g5:6 a5:1 ~f5:1|f5:2t ~e5:2 e5:2! e5:2! e5:6 ~fn5:2|f5:1! a5:1 ~g#5:1 a5:1 g#5:1 ~a5:1 g#5:1 ~a5:1 g#5:1 ~a5:1 b5:1! a5:1! gn5:2 f5:1 e5:1|d5:2 e5:1 f5:1 g5:1 a5:1 b5:1 c6:1 d6:2 d6:2 d6:2 d6:2|d6:16
~d6:6 ~e6:1 ~d6:1 ~c6:4 r:2 b5:2|b5:6 ~c6:1 ~b5:1 ~a5:4 r:2 g5:2|f5:1 d5:1 e5:1 f5:1 g5:1 a5:1 b5:1 c6:1 d6:1 ~c6:1 ~d6:1 ~c6:1 d6:2 r:1 f5:1|f5:4t e5:4 r:8|e5:4 e5:4 ~e5:/ f5:/ g#5:/ a5:/ b5:/ c6:/|b5:4 a5:4 r:8|e5:4 e5:4 ~e5:/ f5:/ g#5:/ a5:/ b5:/ c6:/
d6:4 c6:4 r:8|e6:4 e6:8 d6:2! c6:2!|a#5:4 ~b5:4 r:2 f5:2 d6:2 c6:2|c6:2t ~b5:2 b5:8 an5:4|g#5:1 f5:1 e5:1 f5:1 g#5:1 a5:1 b5:1 c6:1 d6:1 c6:1 b5:1 a5:1 g#5:1 f5:1 e5:1 d5:1|c5:1 e5:1 f5:1 g#5:1 a5:1 b5:1 c6:1 d6:1 e6:4 r:4
g#5:1 f5:1 e5:1 f5:1 g#5:1 a5:1 b5:1 c6:1 d6:1 c6:1 b5:1 a5:1 g#5:1 f5:1 e5:1 d5:1|c5:1 e5:1 f5:1 g#5:1 a5:1 b5:1 c6:1 d6:1 e6:4 r:2 e5:2|f5:8 ~f5:1 g#5:1 a#5:1 b5:1 c6:1 ~d6:1 c6:1 ~d6:1|e5:8 ~e5:1 f5:1 g#5:1 an5:1 b5:1 ~c6:1 b5:1 ~c6:1|d5:8 ~d5:1 g#5:1 b5:1 a5:1 g#5:1 f5:1 e5:1 d5:1
c5:1 a4:1 b4:1 c5:1 d5:1 e5:1 f5:1 g#5:1 a5:1 e5:1 f5:1 g#5:1 a5:1 b5:1 c6:1 d6:1|e6:6 e6:2 d6:/ c6:/ b5:/ a5:/ g#5:/ f5:/|e5:8 b5:8t|a5:4 r:12|r:16|r:8 e6:2 ~d6:2 c6:2! b5:2!|a5:4 a5:4 a5:4 ~d6:4
c6:4 ~b5:4 r:8|r:16|r:8 e6:2 ~d6:2 c6:2! b5:2!|a5:4 ~d6:4 c6:4 ~b5:4t|a5:8 g#5:2 f5:1 e5:1 f5:2 g#5:2|a5:2! c6:2! e6:4 r:8|a5:8 g#5:2 f5:1 e5:1 f5:1 ~a5:1 g#5:1! b5:1!|a5:2! c6:2! e6:4! r:8
e6:2 ~c6:2 a5:2! a5:2! e6:2 ~c6:2 a5:2! a5:2!|f5:2 ~b5:2 d6:2! d6:2! d6:8|c6:2 b5:1 a5:1 a5:1 g#5:1 f5:1 e5:1 b5:8t|a5:14 ~b5:1 ~c6:1|d6:14 ~c6:1 ~b5:1|a5:14 ~b5:1 ~c6:1
d6:14 ~c6:1 ~b5:1|a5:16|~a5:16|a5:4 r:4 a5:4 r:4|a5:8 r:8|a5:8 a5:6t cn6:2|b5:2 ~a5:2 a5:8 r:2 a5:2
fn6:8 g#5:6t a5:2|fn5:2 ~e5:2 e5:8 r:2 e5:2|e6:6 ~d#6:2 ~dn6:4 r:2 e5:2|d6:6 ~c#6:2 ~cn6:4 r:2 e5:2|cn6:2 ~b5:2 a5:8 ~g#5:4|a5:6 ~b5:1 ~c#6:1 ~d6:4 r:2 cn6:2|cn6:2 ~b5:2 a5:8 ~g#5:4|a5:6 ~b5:1 ~c#6:1 ~d6:4 r:2 cn6:2
cn6:2 ~b5:2 a5:8 ~g#5:4|a5:16|bb5:16t|cn6:16|~cn6:16|~cn6:16|~cn6:4 r:10 cn5:2|fn5:2 ~cn6:2 fn6:2! fn6:2! fn6:6 cn6:1 ~a5:1
g5:2 ~bb5:2 d6:2! d6:2! d6:6 bb5:1 ~g5:1|fn5:2 ~cn6:2 ~a5:2 ~fn5:2 e5:2 ~bb5:2 ~g5:2 ~e5:2|fn5:2 ~e5:2 ~fn5:2 ~f#5:2 ~g5:2 ~f#5:2 ~g5:2 ~g#5:2|a5:16|~a5:16|bb5:16|a5:8 ~a5:4 r:2 d5:2
g5:2 ~bb5:2 d6:2! d6:2! d6:6 g5:2|fn5:2 ~a5:2 d6:2! d6:2! d6:6 fn5:2|fn5:2t ~e5:2 e5:2! fn5:2! fn5:2t ~e5:2 e5:2 ~d5:2|c5:4 r:2 a5:2! a5:2! a5:2! a5:2! a5:2!|d6:6 ~cn6:1 ~bb5:1 a5:4 g#5:4|a5:4 r:2 a5:2! a5:2! a5:2! a5:2! a5:2!|d6:6 ~cn6:1 ~bb5:1 a5:4 g#5:4
a5:4 r:12|r:2 c5:2 ~d5:2 ~e5:2 ~fn5:2 ~f#5:2 ~g5:2 ~g#5:2|a5:8 f5:4t ~f5:3 g5:1|b5:2 ~a5:2 a5:8 f5:2 e5:1 d5:1|d5:2 e5:1 f5:1 g5:1 a5:1 b5:1 c6:1 d6:1 c6:1 d6:1 c6:1 d6:1 c6:1 d6:1 c6:1|d6:2 c6:1 b5:1 a5:4 r:8|a5:8 a5:6t b5:2
d5:2 ~c5:2 c5:8 ~d5:4|f5:2 ~e5:2 g5:2 ~f5:2 a5:2 ~g5:2 f5:2 ~e5:2|g5:2 ~f5:2 b5:2 ~a5:2 a5:4 r:4|a5:8 a5:6t b5:2|d5:2 ~c5:2 c6:8 d6:4|~d6:16|d6:2 ~b5:2 g5:2! g5:2! g5:6 a5:1 ~f5:1|f5:2t ~e5:2 e5:2! e5:2! e5:4 r:2 d5:2|d6:2 ~b5:2 g5:2! g5:2! g5:6 a5:1 ~f5:1
e5:4 b5:4 ~b5:1 a5:1 g5:1 f5:1 e5:1 d5:1 c5:1 d5:1|c5:1 b4:1 a4:1 b4:1 c5:1 d5:1 e5:1 f5:1 g5:1 f5:1 g5:1 f5:1 g5:1 e5:1 d5:1 c5:1|d5:1 e5:1 d5:1 c5:1 d5:1 e5:1 d5:1 e5:1 f5:4 r:4|d5:1 e5:1 d5:1 c5:1 d5:1 e5:1 f5:1 g5:1 a5:1 g#5:1 a5:1 g#5:1 a5:1 f5:1 e5:1 d5:1|e5:1 f5:1 e5:1 d#5:1 e5:1 f5:1 e5:1 f5:1 gn5:4 r:4
g5:1 f5:1 e5:1 f5:1 g5:1 a5:1 g5:1 a5:1 b5:1 a5:1 g5:1 a5:1 b5:1 g5:1 f5:1 e5:1|f5:1 g5:1 f5:1 e5:1 f5:1 d5:1 e5:1 f5:1 g5:1 a5:1 g5:1 f5:1 g5:1 e5:1 f5:1 g5:1|a5:1 b5:1 a5:1 g5:1 a5:1 f5:1 g5:1 a5:1 b5:1 g5:1 a5:1 b5:1 c6:1 a5:1 b5:1 c6:1|d6:1 c6:1 b5:1 a5:1 g5:1 f5:1 e5:1 d5:1 b5:1 a5:1 g5:1 f5:1 e5:1 d5:1 c5:1 b4:1|a4:1 a5:1 g#5:1 a5:1 f5:2 e5:1 d5:1 e5:8t
d5:4 r:12|r:16|r:8 a5:2 ~g5:2 f5:2! e5:2!|d5:4 d5:4 d5:4 ~g5:4|f5:4 ~e5:4 d6:2 ~c6:2 b5:2! a5:2!|a5:2! a5:2! a5:2! a5:2! a5:2! a5:2! a5:2 ~b5:2|a5:4 ~g5:4 r:8|r:16|d5:8 c5:2 b4:1 a4:1 b4:2 c5:2
d5:2! f5:2! a5:4! r:8|d5:8 c5:2 b4:1 a4:1 b4:1 ~d5:1 c5:1! e5:1!|d5:2! f5:2! a5:4! r:8|a5:2 ~f5:2 d5:2! d5:2! a5:2 ~f5:2 d5:2! d5:2!|d5:2 ~b5:2 d6:2! d6:2! d6:6 ~c6:1 ~b5:1|a5:1 b5:1 a5:1 b5:1 a5:1 f5:1 e5:1 d5:1 e5:8t
d5:14 ~e5:1 ~f5:1|g5:14 ~f5:1 ~e5:1|d6:16|~d6:16
d4:16|~d4:16|d4:4 r:4 f4:4 r:4|a4:4 r:12|r:16|r:14 d6:2|d6:2 ~a5:2 f5:2! f5:2! f5:6 g5:1 ~e5:1
e5:2t ~d5:2 d5:4 r:8|r:1 a4:1 b4:1 c5:1 d5:1 e5:1 f5:1 g5:1 a5:1 b5:1 c6:1 d6:1 c6:2 b5:1 c6:1|d6:4 r:12|r:1 a4:1 b4:1 c5:1 d5:1 e5:1 f5:1 g5:1 a5:1 b5:1 c6:1 d6:1 c6:2 b5:1 c6:1|d6:4 d4:3 d4:1 d4:4 r:4"""
TT = "d5:4 d5:2 d5:2|e5:6 f5:1 g5:1|a5:2! g5:2! f5:2! e5:2!|d5:2! a4:2! f4:2! d4:2!"
R = "a5:6 ~d6:2|c6:2 ~b5:2 a5:4|g#5:1 ~a5:1 ~g#5:1 ~a5:1 ~g#5:1 ~a5:1 ~b5:1 ~a5:1|a5:2 ~gn5:2 f5:4|" + TT
def P(n): return "|".join(["r:8"] * n)
L8 = "a5:1 ~a5:1 ~a5:1 ~a5:1 ~a5:1 ~a5:1 ~a5:1 ~a5:1"  # eight slurred sixteenths, pitches not read yet
SY = "a5:2 a5:4 a5:2|~a5:2 b5:1 c6:1 d6:1 b5:1 a5:1 g#5:1"
SD = "d5:4 d5:2|~d5:2 e5:1 f5:1 g5:1 e5:1 d5:1 c5:1"
E1 = "d5:1 ~f5:1 a5:1! d6:1! a#5:1 ~b5:1 g5:1! e5:1!|g#5:1 ~an5:1 f5:1! d5:1! f5:1 ~g5:1 e5:1! c5:1!"
T3 = "|".join([R, R, P(4), TT, P(4), TT,
 "f5:4 f5:2 e5:1 d5:1|c5:4 r:4|g5:4 g5:2 f5:1 e5:1|d5:4 r:4|a5:4 a5:2 g5:1 f5:1|e5:1 ~d#5:1 e5:1! f5:1! g5:1 ~f5:1 g5:1! a5:1!|a#5:1 ~b5:1 a#5:1 ~b5:1 an5:1 ~g5:1 f5:1 ~e5:1|d5:2 ~c5:2 r:4", P(4),
 "b5:4 b5:2 b5:2|b5:6 ~c6:1 ~d6:1|e6:1 ~c6:1 ~b5:1 ~a5:1 g#5:1 ~f5:1 d6:1 ~b5:1|a5:1 ~g#5:1 ~b5:1 ~g#5:1 f5:1 ~e5:1 ~d#5:1 ~e5:1", P(4),
 "b5:4 b5:2 b5:2|b5:6 c6:1 ~d6:1|e6:1 ~c6:1 ~b5:1 ~d6:1 c6:1 ~a5:1 b5:1 ~g#5:1|a5:1 e5:1 f5:1 g#5:1 a5:1 b5:1 c6:1 d6:1|e6:4 ~c6:2 a5:2!|g#5:2 ~b5:2 d5:4|c5:2 ~e5:2 a4:4|g#4:2 ~b4:2 d4:4", P(1),
 "e5:8|~e5:8|~e5:8|~e5:4 r:4", P(2), "r:2 a5:2 ~g#5:2 ~gn5:2|e#5:2 ~f5:2 d5:2 c5:1 b4:1|c5:1 e5:1 a5:1 c6:1 e6:4|~e6:2 ~d#6:2 ~dn6:2 ~c6:2|b5:8t|~b5:8", SY, SY,
 "a5:4 r:4", P(1), "r:2 a4:2! b4:2! c5:2!|d5:2! e5:2! f5:2! gn5:2!", R, R, P(4), TT, P(3),
 "g4:8|d6:8|e6:1 ~cn6:1 b5:1! cn6:1! b5:1 ~cn6:1 d6:1! e6:1!|d6:4 r:4", P(4),
 "g4:4 b5:4|a5:4 g5:1 f5:1 e5:1 d#5:1|e5:1 f5:1 g5:1 a5:1 b5:2 b5:2|b5:4 b4:4|e4:4 e5:4|d5:4 cn5:1 b4:1 a4:1 g4:1|f4:1 g4:1 a4:1 b4:1 cn5:1 ~a4:1 b4:1 ~g4:1|b4:4 ~a4:4", P(4),
 "d4:8|cn6:8|b5:2 a5:1 b5:1 d6:1 ~b5:1 cn6:1 ~a5:1|g5:4 r:4", P(7),
 "r:2 a5:2 a5:4|r:2 d6:1 ~bn5:1 ~g#5:4|r:2 a5:2 a5:4|r:2 d6:1 ~bn5:1 ~g#5:4|r:2 a5:2 a5:4|r:2 bb5:2 bb5:4|r:2 a5:2 a5:4|r:2 g5:2 g5:4|r:2 fn5:2 fn5:2 e5:1 d5:1|d6:4 g#5:4|a5:2 ~a#5:2 b5:4",
 "~" + L8, L8, L8, "e5:2 ~f5:2 g5:4", "~" + L8, L8, L8, "c5:2 ~d5:2 ~d#5:2 ~e5:2|fn5:2 ~f#5:2 ~g5:2 ~g#5:2", R, R, P(4), TT,
 "r:2 cn5:2 cn5:4|r:2 b4:1 ~d5:1 ~g5:4|r:2 d5:2 d5:4|r:2 c5:1 ~e5:1 ~a5:4", P(4),
 "e5:4 e5:2 e5:2|e5:6 ~f5:1 ~g5:1|a5:1 ~f5:1 ~e5:1 ~d5:1 c5:1 ~b4:1 g5:1 ~e5:1|d5:1 ~c5:1 f5:1! e5:1! d5:1 ~c5:1 b4:1! a4:1!|a5:6 ~d6:2|d6:2 ~c6:2 ~b5:2 ~a5:2|g5:6 ~a5:1 ~b5:1|b5:2 ~a5:2 ~g5:2 ~f5:2|e5:4 e6:4|~e6:4 c6:2 b5:1 a5:1|d6:1 ~a5:1 b5:1! g5:1! f5:1 ~a5:1 g5:1 ~e5:1|d5:4 r:4", P(4),
 "a5:8|~a5:8|a5:8t|a5:8t|~a5:2 d6:2 ~c6:2 ~cn6:2|a#5:2 ~b5:2 g5:2 f5:1 e5:1|g#5:1 ~a5:1 f5:1! d5:1! e5:4t|d5:4 r:4", P(1),
 "r:1 d4:1 e4:1 f4:1 g4:1 a4:1 b4:1 c5:1|d5:1 e5:1 f5:1 g5:1 a5:1 b5:1 c6:1 d6:1|c6:8t|~c6:8", "d6:2 " + SD.replace("d5:4 d5:2|", "d5:4 d5:2|"), "d5:2 " + SD, "d5:4 r:4", P(3),
 "r:1 a4:1! b4:1! c5:1! d5:1! e5:1! f5:1! g5:1!", L8, R, R[:R.index(TT)] + TT.replace("a5:2! g5:2! f5:2! e5:2!|d5:2! a4:2! f4:2! d4:2!", "a5:2 g5:2 f5:2 e5:2"), E1, E1, "d5:4 d6:4|d6:4 r:4"])
# second movement: only the values (39 bars as printed are not all needed for the count): shortest tongued note is a sixteenth
def saetze(t): return [lies(x) for x in re.split(r"[|\n]", t) if x.strip()]
if __name__ == "__main__":
    for name, t, takt, bpms, stacc in (("Satz 1", T1, 16, (132, 144), .5), ("Rondo", T3, 8, (92, 104), .5)):
        b = saetze(t); bad = [(i + 1, p) for i, (n, p) in enumerate(b) if abs(p - takt) > 1e-6]
        n = [x for q, _ in b for x in q]; print(f"\n{name}: {len(b)} Takte, falsche Summe {bad}, {len(n)} Toene, Lage {min(x[2] for x in n)}-{max(x[2] for x in n)}")
        # a tongued note followed by a slurred one sounds on: length of the whole slur counts for its level
        ketten, i = [], 0
        while i < len(n):
            j = i + 1
            while j < len(n) and n[j][3]: j += 1
            ketten.append((sum(x[1] for x in n[i:j]) * (stacc if j == i + 1 and n[i][4] else 1), j - i, n[i])); i = j
        s1 = sum(1 for k, m, x in ketten if m == 1 and x[1] == 1)
        print(f"  Zungenstoesse {len(ketten)}; einzelne gestossene Sechzehntel {s1} = {100 * s1 / len(n):.0f} % aller Toene")
        for bpm in bpms:
            e = 15000 / bpm
            z = [sum(1 for k, m, x in ketten if k * e < g) for g in (120, 200, 300)]
            print(f"  Viertel = {bpm}: Sechzehntel {e:.0f} ms; Stoesse, die kuerzer klingen als 120/200/300 ms: {z} von {len(ketten)} ({[round(100 * q / len(ketten)) for q in z]} %)")
        m = [i + 1 for i, (q, _) in enumerate(b) if sum(1 for x in q if x[1] == 1 and not x[3]) >= 6]
        print(f"  Takte mit mindestens 6 gestossenen Sechzehnteln: {len(m)}: {m}")
