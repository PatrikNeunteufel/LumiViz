"""Liest MusicXML (`.musicxml`, `.xml` oder `.mxl`) und gibt die Noten je Takt in der Form der ganzen Stuecke aus
(Teilplan GS-5, S255; Entscheid GS11 a: Notenerkennung mit Audiveris als zweite Lesung neben dem Scan). Nur die
Standardbibliothek.

    python asset/loop/musicxml_takte.py <datei> <schritte je Viertel> [<stimme je Notensystem: rh,lh>]

Schreibt wie `midi_takte.py` ein Modul `TAKTE = {takt: dict(<stimme>=[(anfang, dauer, [toene]), ...], ped=[],
dyn=[])}`. Die Stimme ist das Notensystem (`staff` 1, 2, ... -> die Namen aus dem dritten Argument). Takte nach ihrer
Zahl in der Datei; ein Auftakt (`implicit="yes"`) wird Takt 0. Gleichzeitige Toene gleicher Dauer in einem System
werden ein Akkord; uebergebundene Noten (`tie`) zu einer zusammengezogen, auch ueber den Taktstrich (die Note bleibt
im Takt ihres Anfangs). Vorschlaege (`grace`) ohne Dauer werden mit `# Vorschlag` als Kommentar ausgegeben, nicht als
Note — ihre Zeit regelt die Uebertragung von Hand (wie VZ1 a / VZ2 a der Nocturne).
"""

import sys
import zipfile
import xml.etree.ElementTree as ET
from collections import defaultdict

ALTER = {-2: "bb", -1: "b", 0: "", 1: "#", 2: "##"}


def wurzel(pfad):
    if pfad.lower().endswith(".mxl"):
        with zipfile.ZipFile(pfad) as z:
            container = ET.fromstring(z.read("META-INF/container.xml"))
            ziel = container.find(".//rootfile").get("full-path")
            return ET.fromstring(z.read(ziel))
    return ET.parse(pfad).getroot()


def tonname(note):
    p = note.find("pitch")
    alter = int(float(p.findtext("alter", "0")))
    return f"{p.findtext('step')}{ALTER[alter]}{p.findtext('octave')}"


def zahl(x):
    return int(x) if abs(x - round(x)) < 1e-9 else round(x, 6)


def lies(pfad, je_viertel, stimmen):
    root = wurzel(pfad)
    takte = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
    vorschlaege = defaultdict(list)
    offen = {}  # (system, ton) -> (takt, stimme, anfang) einer uebergebundenen Note
    dauern = {}  # (takt, stimme, anfang, ton) -> Dauer in Schritten
    for part in root.findall("part"):
        teilung = 1
        nummer_takt = 0
        for measure in part.findall("measure"):
            implizit = measure.get("implicit") == "yes"
            t = 0 if (implizit and nummer_takt == 0) else (nummer_takt + 1 if nummer_takt or not implizit else 1)
            nummer_takt = t
            zeit = 0.0  # in Schritten ab Taktbeginn
            letzter_anfang = 0.0
            for e in measure:
                if e.tag == "attributes" and e.find("divisions") is not None:
                    teilung = int(e.findtext("divisions"))
                elif e.tag == "backup":
                    zeit -= int(e.findtext("duration")) / teilung * je_viertel
                elif e.tag == "forward":
                    zeit += int(e.findtext("duration")) / teilung * je_viertel
                elif e.tag == "note":
                    system = int(e.findtext("staff", "1"))
                    stimme = stimmen[system - 1] if system <= len(stimmen) else f"system{system}"
                    if e.find("grace") is not None:
                        if e.find("pitch") is not None:
                            vorschlaege[t].append((zahl(zeit), stimme, tonname(e)))
                        continue
                    dauer = int(e.findtext("duration", "0")) / teilung * je_viertel
                    akkord = e.find("chord") is not None
                    anfang = letzter_anfang if akkord else zeit
                    if not akkord:
                        letzter_anfang = zeit
                        zeit += dauer
                    if e.find("rest") is not None:
                        continue
                    ton = tonname(e)
                    ties = {x.get("type") for x in e.findall("tie")}
                    schluessel = (system, ton)
                    if "stop" in ties and schluessel in offen:
                        k = offen[schluessel]
                        dauern[k] += dauer
                        if "start" not in ties:
                            del offen[schluessel]
                        continue
                    k = (t, stimme, anfang, ton)
                    dauern[k] = dauern.get(k, 0.0) + dauer
                    if "start" in ties:
                        offen[schluessel] = k
    for (t, stimme, anfang, ton), dauer in dauern.items():
        takte[t][stimme][(zahl(anfang), zahl(dauer))].append(ton)
    return takte, vorschlaege


def main():
    pfad, je_viertel = sys.argv[1], int(sys.argv[2])
    stimmen = sys.argv[3].split(",") if len(sys.argv) > 3 else ["rh", "lh"]
    takte, vorschlaege = lies(pfad, je_viertel, stimmen)
    name = pfad.replace(chr(92), "/").split("/")[-1]
    print(f'"""Aus {name} gelesen von musicxml_takte.py: {je_viertel} Schritte je Viertel, Systeme {stimmen}."""')
    print()
    print("TAKTE = {")
    for t in sorted(takte):
        felder = []
        for stimme in sorted(takte[t]):
            eintraege = ", ".join(f"({a}, {d}, {sorted(hs)})" for (a, d), hs in sorted(takte[t][stimme].items()))
            felder.append(f"{stimme}=[{eintraege}]")
        for ort, stimme, ton in vorschlaege.get(t, []):
            print(f"    # Vorschlag Takt {t} bei {ort} ({stimme}): {ton}")
        print(f"    {t}: dict({', '.join(felder)}, ped=[], dyn=[]),")
    print("}")


if __name__ == "__main__":
    main()
