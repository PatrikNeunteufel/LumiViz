"""Thermoelastischer Verlust (Zener) fuer die Taskin-Draehte und Biegeanteil mit Einspannung.

Formeln (Quellen im Bericht):
  Delta = E alpha^2 T / (rho c)                       Brif 1999 Gl. (20); Heptonstall u. a. Gl. (5) (dort ohne ^2 gedruckt)
  f_r   = 2.16 kappa / (rho c d^2)                    Heptonstall u. a. Gl. (6)  (Brif Gl. (21): 2.6 statt 2.16)
  eta_TE(f) = Delta (f/f_r) / (1 + (f/f_r)^2)         Brif Gl. (19); Barton T1200418 S. 4
  D_n   = 2a/L (1 + a (n pi)^2 / (2L)),  a = sqrt(EI/T)   Barton T1200418 S. 4  (= 2a/L + n^2 B)
Ausgabe: Markdown-Tabellen auf stdout.
"""
import math

T_K = 293.0
# Werkstoffe: E [Pa], rho, c [J/kgK], kappa [W/mK], alpha [1/K]
WERKSTOFF = {
    # Aurubis PNA 223 CuZn15 (am Bild geprueft)
    "Messing rot (CuZn15)": dict(E=122e9, rho=8750, c=380, k=159, a=18.7e-6),
    # Aurubis PNA 226 CuZn30 (pdftotext, gleiche Tabelle wie CuZn15)
    "Messing gelb (CuZn30)": dict(E=110e9, rho=8530, c=377, k=121, a=20.0e-6),
    # Heptonstall u. a. Tab. 3 (Musikdraht, Kohlenstoffstahl)
    "Stahl-Musikdraht (Tab. 3)": dict(E=212e9, rho=7800, c=486, k=49, a=11e-6),
    # Eisen: LumiViz-Werte E 170 GPa, rho 7800; thermisch wie Tab. 3, kappa 49 (Annahme, Untergrenze)
    "Eisen (E 170, kappa 49)": dict(E=170e9, rho=7800, c=486, k=49, a=11e-6),
    # Eisen mit hoeherer Waermeleitung (Annahme reines Eisen, nicht belegt)
    "Eisen (E 170, kappa 80)": dict(E=170e9, rho=7800, c=486, k=80, a=11e-6),
}
LUMI = {"Messing rot (CuZn15)": (8700, 115e9), "Messing gelb (CuZn30)": (8500, 110e9),
        "Eisen (E 170, kappa 49)": (7800, 170e9), "Eisen (E 170, kappa 80)": (7800, 170e9)}

kTaskin = [(29, 1765), (36, 1681), (41, 1443), (48, 1178), (53, 982), (60, 711), (65, 535), (72, 357), (77, 268),
           (84, 186), (89, 148)]
kDraht = [(31, 0.620, "r"), (33, 0.572, "r"), (36, 0.518, "r"), (38, 0.463, "r"), (40, 0.463, "g"), (43, 0.410, "g"),
          (45, 0.377, "g"), (47, 0.339, "g"), (51, 0.339, "e"), (56, 0.300, "e"), (64, 0.269, "e"), (75, 0.244, "e"),
          (89, 0.213, "e")]
NAMEN = "C C# D D# E F F# G G# A A# H".split()


def hz(t):
    return 440.0 * 2 ** ((t - 69) / 12)


def laenge(t):
    j = 0
    while j + 2 < len(kTaskin) and kTaskin[j + 1][0] <= t:
        j += 1
    (t0, l0), (t1, l1) = kTaskin[j], kTaskin[j + 1]
    s = (t - t0) / (t1 - t0)
    return math.exp((1 - s) * math.log(l0) + s * math.log(l1)) / 1000


def delta_fr(w, d):
    delta = w["E"] * w["a"] ** 2 * T_K / (w["rho"] * w["c"])
    fr = 2.16 * w["k"] / (w["rho"] * w["c"] * d * d)
    return delta, fr


def eta_te(delta, fr, f):
    x = f / fr
    return delta * x / (1 + x * x)


def name(t):
    return f"{NAMEN[t % 12]}{t // 12 - 1}"


print("## Tabelle Z1 - Delta und f_r je Werkstoff und Durchmesser\n")
print("| Werkstoff | d mm | Delta | Spitze Delta/2 | f_r Hz (2,16) | f_r Hz (2,6) |")
print("|---|---|---|---|---|---|")
for wn, w in WERKSTOFF.items():
    for d_mm in (0.62, 0.46, 0.34, 0.27, 0.213, 0.18):
        de, fr = delta_fr(w, d_mm / 1000)
        print(f"| {wn} | {d_mm:.3f} | {de:.2e} | {de/2:.2e} | {fr:.0f} | {fr*2.6/2.16:.0f} |")

print("\n## Tabelle Z2 - je Drahtstufe des Taskin: eta_TE an Teilton 1, 5, 20; Biegeanteil D_n\n")
print("| bis Taste | Ton | f0 Hz | L m | d mm | Werkstoff | T N | f_r Hz | eta_TE(f1) | eta_TE(f5) | eta_TE(f20) | "
      "max eta_TE | 2a/L | n^2B (n=1) | n^2B (n=20) |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
wahl = {"r": "Messing rot (CuZn15)", "g": "Messing gelb (CuZn30)", "e": "Eisen (E 170, kappa 49)"}
for taste, d_mm, w_k in kDraht:
    wn = wahl[w_k]
    w = WERKSTOFF[wn]
    rho_l, e_l = LUMI[wn]
    d = d_mm / 1000
    f0, L = hz(taste), laenge(taste)
    m = rho_l * math.pi * d * d / 4
    T = 4 * L * L * f0 * f0 * m
    EI = e_l * math.pi * d ** 4 / 64
    a = math.sqrt(EI / T)
    B = math.pi ** 2 * EI / (T * L * L)
    de, fr = delta_fr(w, d)
    e1, e5, e20 = (eta_te(de, fr, n * f0 * math.sqrt(1 + B * n * n)) for n in (1, 5, 20))
    print(f"| {taste} | {name(taste)} | {f0:.1f} | {L:.3f} | {d_mm:.3f} | {wn} | {T:.0f} | {fr:.0f} | {e1:.1e} | "
          f"{e5:.1e} | {e20:.1e} | {de/2:.1e} | {2*a/L:.1e} | {B:.1e} | {400*B:.1e} |")

# Gegenprobe mit Heptonstall Tab. 4: vorhergesagte f_r fuer d = 465, 457, 197 um
print("\n## Gegenprobe Heptonstall Tab. 4 (vorhergesagt dort: 129, 134, 719 Hz; Delta 2,0e-3)\n")
w = WERKSTOFF["Stahl-Musikdraht (Tab. 3)"]
for d_um in (465, 457, 197):
    de, fr = delta_fr(w, d_um * 1e-6)
    print(f"- d = {d_um} um: Delta = {de:.2e}, f_r = {fr:.0f} Hz")
