"""Alto flute: Boehm's design of the flute in G against the Pearl PF-661 stretched by 4:3 (a fourth lower).

Boehm's positions: Miller's edition of "The Flute and Flute-Playing" (1922) p. 126, as printed in Redcay (UNT) p. 59, Table III, from the
face of the cork; minus 20.5 mm to the middle of the mouth hole (that they count from the cork is taken over from his flute in C).
"""
import pathlib

HERE = pathlib.Path(__file__).parent
CORK = 20.5
# hole of the Pearl flute, tone of the alto flute that sounds from the same hole, Boehm's length of the air column (mm)
BOEHM = [("C", "G4", 374.50), ("B", "F#4", 400.81), ("A#", "F4", 428.68), ("A", "E4", 458.22), ("G#", "D#4", 489.51), ("G", "D4", 522.66),
         ("F#", "C#4", 557.78), ("F", "C4", 595.00), ("E", "B3", 634.42), ("D#", "A#3", 676.19), ("D", "A3", 720.44), ("C#", "G#3", 767.32)]
rows = [z.split("\t") for z in (HERE.parent / "recherche/2026-12-31_S327_querfloete_masse_dickens_2007.tsv").read_text("utf-8").splitlines()]
holes = {r[1]: (float(r[2]), 2 * float(r[4])) for r in rows if r[0] == "loch"}  # the later C# (foot) replaces the small one near the head
worst = 0.0
print("tone   Boehm   Pearl x 4/3   difference (mm)   hole x 4/3")
for hole, tone, length in BOEHM:
    x, d = holes[hole]
    diff = x * 4 / 3 - (length - CORK)
    worst = max(worst, abs(diff))
    print(f"{tone:5s} {length - CORK:7.1f} {x * 4 / 3:10.1f} {diff:+13.1f} {d * 4 / 3:16.1f}")
print(f"largest difference {worst:.1f} mm; bore 19.0 x 4/3 = {19 * 4 / 3:.1f} (Boehm 26), cork 17.5 x 4/3 = {17.5 * 4 / 3:.1f} (Boehm 20.5), holes 19.3 (Boehm)")
