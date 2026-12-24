"""Rueckprojektion einer Uebertragung auf den Scan (Teilplan GS-5, S255; GS11 a): zeichnet die gelesenen Noten eines
ganzen Stuecks Takt fuer Takt dorthin, wo sie im Notenbild stehen muessten — die Lage aus den Notenlinien, die Zeit aus
den Zeitschlitzen, die Audiveris je Takt gefunden hat. Ein Kopf ohne gruenen Kasten ist ein fehlender Ton, ein Kasten
ohne Kopf eine falsche Lesung. Eine Gegenprobe gegen das Notenbild, nicht gegen die eigene Lesung.

    python asset/loop/check_image_bars.py <buch.omr> <sheet> <datenmodul.py> <erster takt der seite> <zielordner>
        [<schritte je viertel>] [<schluessel je system: G,F>]

Das Datenmodul traegt `TAKTE` wie `nocturne_op9_2.py` (je Takt `rh`, `lh` = (Anfang, Dauer, [Tonnamen], ...));
Tonnamen mit Schreibweise (`Fb5`, `Bbb4`), denn die Lage folgt dem Buchstaben, nicht dem Klang. `rh` steht im oberen,
`lh` im unteren System; ein Eintrag mit fuenftem Feld `"oben"` / `"unten"` steht im anderen. Gezeichnet wird je Ton
ein gruener Kasten mit dem Namen, die Bilder je System in drei Teilen nach `<zielordner>/p<system>_<teil>.png`.
Braucht Pillow.
"""

import importlib.util
import io
import re
import sys
import zipfile
from fractions import Fraction

from PIL import Image, ImageDraw

STUFEN = "CDEFGAB"
# Mittellinie je Schluessel: (Buchstabe, Oktave)
MITTE = {"G": ("B", 4), "F": ("D", 3), "C": ("C", 4)}


def lage_von(ton, schluessel):
    """Lage auf dem System (0 = Mittellinie, negativ nach oben) aus dem Buchstaben und der Oktave."""
    buchstabe = ton[0]
    oktave = int(re.sub(r"^[A-G][b#]*", "", ton))
    mb, mo = MITTE[schluessel]
    stufe = STUFEN.index(buchstabe) + 7 * oktave
    mitte = STUFEN.index(mb) + 7 * mo
    return mitte - stufe


def linie_y(punkte, x):
    for (x0, y0), (x1, y1) in zip(punkte, punkte[1:]):
        if x0 <= x <= x1:
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0)
    return punkte[0][1] if x < punkte[0][0] else punkte[-1][1]


def lies_seite(buch, nr):
    z = zipfile.ZipFile(buch)
    bild = Image.open(io.BytesIO(z.read(f"sheet#{nr}/BINARY.png"))).convert("RGB")
    xml = z.read(f"sheet#{nr}/sheet#{nr}.xml").decode("utf-8")
    systeme = []
    for sm in re.finditer(r"<system id=\"\d+\"[^>]*>(.*?)</system>", xml, re.S):
        inhalt = sm.group(1)
        stapel = []
        for st in re.finditer(r'<stack id="\d+" left="(\d+)" right="(\d+)"[^>]*?duration="([\d/]+)"[^>]*>(.*?)</stack>',
                              inhalt, re.S):
            links, rechts, dauer = int(st.group(1)), int(st.group(2)), Fraction(st.group(3))
            schlitze = [(Fraction(t), links + int(x)) for x, t in
                        re.findall(r'<slot id="\d+" x-offset="(\d+)" time-offset="([\d/]+)"', st.group(4))]
            stapel.append((links, rechts, dauer, schlitze))
        notensysteme = []
        for sf in re.finditer(r'<staff id="\d+"[^>]*>\s*<lines>(.*?)</lines>', inhalt, re.S):
            linien = [[(float(x), float(y)) for x, y in re.findall(r'<point x="([\d.]+)" y="([\d.]+)"/>', l)]
                      for l in re.findall(r"<line [^>]*>(.*?)</line>", sf.group(1), re.S)]
            notensysteme.append(linien)
        systeme.append((stapel, notensysteme))
    return bild, systeme


def x_zur_zeit(stapel, zeit):
    """Zeit in Vierteln ab Taktbeginn -> x im Bild, linear zwischen den Zeitschlitzen, am Ende zum Taktstrich."""
    links, rechts, dauer, schlitze = stapel
    t = Fraction(zeit).limit_denominator(96) / 4  # in Ganzen wie Audiveris
    punkte = sorted(schlitze) + [(dauer, rechts - 25)]
    if not schlitze:
        punkte = [(Fraction(0), links + 40), (dauer, rechts - 25)]
    if t <= punkte[0][0]:
        return punkte[0][1]
    for (t0, x0), (t1, x1) in zip(punkte, punkte[1:]):
        if t0 <= t <= t1:
            return x0 + (x1 - x0) * float((t - t0) / (t1 - t0))
    return punkte[-1][1]


def y_der_lage(linien, x, lage):
    ys = [linie_y(l, x) for l in linien]  # oben nach unten, Lagen -4, -2, 0, 2, 4
    mitte, halb = ys[2], (ys[4] - ys[0]) / 8
    return mitte + lage * halb


def schluessel_der_seite(buch, nr):
    """Je staff-id die Schluessel mit ihrer Lage in x (G_CLEF, F_CLEF, C_CLEF -> G, F, C), nach x geordnet."""
    xml = zipfile.ZipFile(buch).read(f"sheet#{nr}/sheet#{nr}.xml").decode("utf-8")
    alle = {}
    for form, staff, x in re.findall(r'<clef [^>]*shape="([A-Z_]+)"[^>]*staff="(\d+)"[^>]*>\s*<bounds x="(\d+)"', xml):
        alle.setdefault(int(staff), []).append((int(x), form[0]))
    return {s: sorted(l) for s, l in alle.items()}


def schluessel_bei(liste, x, vorgabe):
    """Der Schluessel, der an `x` gilt: der letzte davor, sonst der erste des Systems."""
    if not liste:
        return vorgabe
    davor = [f for xx, f in liste if xx < x]
    return davor[-1] if davor else liste[0][1]


def koepfe_der_seite(buch, nr):
    """Die erkannten Koepfe: (staff-id, lage, x-mitte, y-mitte)."""
    xml = zipfile.ZipFile(buch).read(f"sheet#{nr}/sheet#{nr}.xml").decode("utf-8")
    return [(int(s), int(p), int(x) + int(w) / 2, int(y) + int(h) / 2) for p, s, x, y, w, h in re.findall(
        r'<head pitch="(-?\d+)" shape="[A-Z_]+"[^>]*staff="(\d+)"[^>]*>\s*<bounds x="(\d+)" y="(\d+)" w="(\d+)" h="(\d+)"',
        xml)]


def main():
    buch, nr, modul, erster, ziel = sys.argv[1:6]
    je_viertel = int(sys.argv[6]) if len(sys.argv) > 6 else 4
    schluessel = (sys.argv[7] if len(sys.argv) > 7 else "G,F").split(",")
    spec = importlib.util.spec_from_file_location("daten", modul)
    daten = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(daten)
    bild, systeme = lies_seite(buch, nr)
    erkannt = koepfe_der_seite(buch, nr)
    schluessel_je_staff = schluessel_der_seite(buch, nr)
    d = ImageDraw.Draw(bild)
    takt = int(erster)
    grenzen = []
    gelesen = []  # (takt, staff-id, lage, x, ton)
    staff_basis = 0
    for stapel_liste, notensysteme in systeme:
        staff_ids = (staff_basis + 1, staff_basis + 2)
        staff_basis += len(notensysteme)
        oben_y = min(min(p[1] for p in notensysteme[0][0]), 99999)
        unten_y = max(p[1] for p in notensysteme[-1][-1])
        grenzen.append((oben_y, unten_y))
        for stapel in stapel_liste:
            d.text((stapel[0] + 6, oben_y - 70), str(takt), fill=(0, 0, 230))
            # Einsaetze der Lesung der Reihe nach auf die Zeitschlitze von Audiveris: dessen Zeiten sind in Figuren ohne
            # erkannte Pausen falsch, die Lage der Schlitze stimmt. Bei ungleicher Zahl nach der Zeit, rot vermerkt.
            einsaetze = sorted({e[0] for s_, es in daten.TAKTE.get(takt, {}).items() if s_ in ("rh", "lh") for e in es})
            schlitz_x = sorted(x for _, x in stapel[3])
            nach_ordnung = len(einsaetze) == len(schlitz_x)
            if not nach_ordnung and einsaetze:
                d.text((stapel[0] + 6, oben_y - 45),
                       f"Einsaetze {len(einsaetze)} / Schlitze {len(schlitz_x)}", fill=(230, 0, 0))
            for stimme, eintraege in daten.TAKTE.get(takt, {}).items():
                if stimme not in ("rh", "lh"):
                    continue
                for e in eintraege:
                    anfang, dauer, toene = e[:3]
                    ort = e[4] if len(e) > 4 else None
                    index = 0 if stimme == "rh" else 1
                    if ort == "oben":
                        index = 0
                    elif ort == "unten":
                        index = 1
                    x = (schlitz_x[einsaetze.index(anfang)] if nach_ordnung
                         else x_zur_zeit(stapel, anfang / je_viertel))
                    for ton in toene:
                        linien = notensysteme[index]
                        sl = schluessel_bei(schluessel_je_staff.get(staff_ids[index]), x, schluessel[index])
                        y = y_der_lage(linien, x, lage_von(ton, sl))
                        # Eine Lage ist eine halbe Linienweite; die Marke ist so hoch wie eine Viertellinie, sonst
                        # deckt sie auch einen Kopf eine Lage daneben (Befund S255, Takt 11).
                        viertel = (linie_y(linien[4], x) - linie_y(linien[0], x)) / 16
                        d.line((x - 26, y, x + 26, y), fill=(0, 190, 0), width=3)
                        d.rectangle((x - 26, y - viertel, x + 26, y + viertel), outline=(0, 140, 0), width=1)
                        d.text((x + 28, y - 8), ton, fill=(0, 140, 0))
                        gelesen.append((takt, staff_ids[index], lage_von(ton, sl), x, ton, stapel, y))
            takt += 1
    # Abgleich mit den erkannten Koepfen: gleiche Lage im selben System, x innerhalb einer Kopfbreite und etwas
    # (versetzte Koepfe in Sekunden). Uebrig bleibt, was nur eine der beiden Lesungen hat.
    offen_e = list(erkannt)
    nur_lesung = []
    for t, sid, lage, x, ton, stapel, y in gelesen:
        # im selben Takt (Stapel), gleiche Lage im selben System; der naechste in x. Die x der Lesung stimmen in
        # Figuren nur ungefaehr (Zeitschlitze ohne erkannte Pausen), die Lage ist die Probe.
        treffer = [k for k in offen_e if k[0] == sid and k[1] == lage and stapel[0] - 10 <= k[2] <= stapel[1] + 10]
        if treffer:
            offen_e.remove(min(treffer, key=lambda k: abs(k[2] - x)))
        else:
            nur_lesung.append((t, ton, round(x), round(y)))
    # Takt eines erkannten Kopfs: das System aus der staff-id (zwei je System), der Takt aus den Stapeln darin
    erster_takt_je_system, t0 = [], int(erster)
    for stapel_liste, _ in systeme:
        erster_takt_je_system.append(t0)
        t0 += len(stapel_liste)
    nur_erkannt = []
    for sid, lage, x, y in offen_e:
        i_sys = (sid - 1) // 2
        t_ = None
        if i_sys < len(systeme):
            for k, stapel in enumerate(systeme[i_sys][0]):
                if stapel[0] <= x <= stapel[1]:
                    t_ = erster_takt_je_system[i_sys] + k
        nur_erkannt.append((t_, sid, lage, round(x), round(y)))
        d.ellipse((x - 20, y - 16, x + 20, y + 16), outline=(230, 0, 0), width=3)
    for t, ton, x, y in nur_lesung:
        print(f"nur Lesung: Takt {t} {ton} x={x} y={y}")
    for t, sid, lage, x, y in nur_erkannt:
        print(f"nur erkannt: Takt {t} System {sid} Lage {lage} x={x} y={y}")
    print(f"gelesen {len(gelesen)}, erkannt {len(erkannt)}, nur Lesung {len(nur_lesung)}, nur erkannt {len(nur_erkannt)}")
    for i, (a, b) in enumerate(grenzen, 1):
        teil = bild.crop((0, int(a) - 160, bild.size[0], int(b) + 160))
        W = teil.size[0]
        for j, (x0, x1) in enumerate([(0.04, 0.38), (0.34, 0.68), (0.64, 0.98)], 1):
            teil.crop((int(x0 * W), 0, int(x1 * W), teil.size[1])).save(f"{ziel}/p{i}_{j}.png")
    print("Takte", erster, "bis", takt - 1)


if __name__ == "__main__":
    main()
