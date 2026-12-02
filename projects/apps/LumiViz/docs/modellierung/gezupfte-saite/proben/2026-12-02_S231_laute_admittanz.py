"""Stegadmittanz der mitgelieferten Laute wie im Test 'Luftraum die mitgelieferte Laute' (KQ11 a):
Mittel der Stegpunkte 7 und 8 (Chor 1 und 2), Last der gedaempften Saiten 2,47 N s/m.
Zusaetzlich am Stegpunkt der Taste 57 (Chor 3, auf dem Taste 59 gegriffen wird) ohne Mittel."""
import cmath, json, math, sys

with open(sys.argv[1], encoding="utf-8") as fh:
    k = json.load(fh)
moden = k["modes"]
punkte = k["bridgePoints"]
SAITEN = 2.47


def admittanz(hz, phi_von):
    om = 2 * math.pi * hz
    y = 0j
    for m in moden:
        phi = phi_von(m["bridge"])
        omn = 2 * math.pi * m["f"]
        y += 1j * om * phi * phi / (omn * omn * complex(1.0, m["eta"]) - om * om)
    y /= 1.0 + SAITEN * y
    return 20 * math.log10(abs(y))


chor12 = lambda b: 0.5 * (b[6] + b[7])
p57 = punkte.index(57)
chor3 = lambda b: b[p57]

# Gegenprobe: die vier Spitzen des Tests
for ziel_hz, ziel_db in ((132.2, -28.0), (277.1, -17.4), (340.6, -19.6), (475.6, -11.8)):
    best = max(((admittanz(ziel_hz * (0.92 + i * 0.0005), chor12), ziel_hz * (0.92 + i * 0.0005)) for i in range(321)))
    print(f"Spitze {ziel_hz:6.1f} Hz / {ziel_db:6.1f} dB: Modell {best[1]:6.1f} Hz / {best[0]:6.1f} dB")

print()
print("Moden 200-320 Hz (f, eta, Formwert Chor 1/2, Formwert Taste 57):")
for m in moden:
    if 200 <= m["f"] <= 320:
        print(f"  {m['f']:7.1f}  {m['eta']:.4f}  {chor12(m['bridge']):8.3f}  {chor3(m['bridge']):8.3f}")
print()
print("  Hz    Chor1/2 dB   Taste57 dB")
for hz in [float(a) for a in sys.argv[2:]] or (200, 210, 220, 230, 235, 240, 245, 247, 250, 255, 260, 265, 270, 275, 280, 290, 300):
    print(f"{hz:7.1f}  {admittanz(hz, chor12):9.1f}  {admittanz(hz, chor3):9.1f}")
