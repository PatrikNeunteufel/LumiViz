"""Die ganzen Stuecke unter `modelled_instruments/full/` (Teilplan GS, docs/audio/Spielweisen_Konzept.md §5), mit dem
gemeinsamen Schreiber `ganzes_stueck.py`. Die Nocturne schreibt weiter `make_fluegel_loops.py`.

**`impromptu_op86_demo`** (GS-5-9, S259): Faure, *Impromptu* op. 86, auf `concert_harp` — Daten
`faure_impromptu_op86.py` (Durand 1904). Pedal-Spur nach GS12 a / GS12-1 a (Anfang Des-Dur, die gedruckten Wechsel aus
`ped`, die ergaenzten aus `ERGAENZT`), *Let ring* an jeder Note nach GS14 a (die Ausgabe traegt kein Daempfzeichen,
GS-5-6), Flageoletts in klingender Hoehe nach GS13 a. Tempo fest ♩ = 76 nach GS17 a (wie N4 a): die Tempoangaben stehen
je Takt in den Daten (`tempo=`; Meno mosso Takt 38, Allegro con moto Takt 95, Molto slargando Takt 186, Fermaten …) und
werden mit der Tempo-Spur (TP1 a) eingetragen. Dynamik mit der Tafel der Harfe nach GS18-1 a und GS18-2 a (DY2 a, zwischen mf und f
nach der Lautheit berichtigt). 12 Schlaege je Loop-Takt (vier 3/4-Takte), weil ein Muster hoechstens 64
Takte hat (`kTakteMax`); ab Takt 186 tragen die 4/4-Takte 16 Schritte (`takte` = 4/3 in den Daten).

**`touchiat_remel_maia_demo`** (GS-6, S260): *Touchiat Remel Maïa*, Yafil / Rouanet Nr. 23 (gemeinfrei), auf `oud` —
Daten `touchiat_remel_maia.py`. Die rechte Hand eine Oktave tiefer (GS7-2 a, GS7-3 a), Wiederholungen nach `FOLGE`
(221 Takte), Tafel der Oud nach GS7-4 a / GS7-4-1 a, der Begleitrhythmus der Ausgabe auf Conga (Doum) und Bongo (Tek)
nach GS5-1 a. Tempo fest ♪ = 160.

Aufruf: python make_ganze_stuecke.py (schreibt ins Repo).
"""

import math
from pathlib import Path

import faure_impromptu_op86
import touchiat_remel_maia
from ganzes_stueck import Satz, Stueck, spuren
from make_examples import als_text

HIER = Path(__file__).resolve().parent

# GS18-1 a, GS18-2 a / GS18-2-1 a (S259): die Tafel des Fluegels (DY2 a), zwischen mf und f um die an der
# VCSL-Konzertharfe gemessene Lautheit berichtigt — hoechste Momentan-Lautheit (400 ms, K-Bewertung) f gegen mf, Median
# ueber 18 Paare 6,2 LU (der Teiltonfit aus ZD1 a gab 9,6 dB und spreizte den Faure beim Hoeren zu weit); pp -> ff
# 21,2 dB bleibt unter der Obergrenze 34 dB (Spielgrenzen pp / ff, Weinzierl u. a. 2018, Tab. I und Bericht 47 der
# Werkbank). Die Stufe wirkt an der Harfe linear (ZD1-1 a), ein dB der Tafel ist ein dB am Ausgang.
STUFEN_HARFE = {"ppp": -24.2, "pp": -21.2, "p": -17.2, "mp": -14.2, "mf": -10.2, "f": -4, "ff": 0}

FAURE_SCHLAEGE = 12  # je Loop-Takt: vier 3/4-Takte
FAURE_SATZ = Satz(takt=12, auftakt=0, stufen=STUFEN_HARFE, vorgabe="ff", stimmen={"rh": 1, "lh": 2}, let_ring=True)
# Pegel nach LV1 a (GS-7, S259): bei 0,35 lag die Spitze ueber zwei Durchlaeufe bei -3,153 dBFS, bei 0,44 also
# -1,165 dBFS; der Begrenzer bleibt an wie bei jedem Loop, arbeitet aber nicht
FAURE_LAUTSTAERKE = 0.44
FAURE_GAIN_DB = 0.0
FAURE_LIMITER = True


def impromptu_op86_demo():
    stueck = Stueck(faure_impromptu_op86.TAKTE, FAURE_SATZ)
    noten = stueck.noten()
    pedale = stueck.harfenpedale(faure_impromptu_op86.DES_DUR, faure_impromptu_op86.ERGAENZT)
    fehlt = stueck.unspielbar(pedale)
    assert not fehlt, f"unter der Pedal-Spur nicht spielbar: {fehlt[:10]}"
    takte = math.ceil(max(n[0] + n[1] for n in noten) / (4 * FAURE_SCHLAEGE))
    muster_ = {
        "name": "Harp", "kind": "instrument", "bars": takte, "instrument": "concert_harp", "volume": 0.8, "pan": 0.0,
        "mute": False, "notes": noten, "voices": ["Right hand", "Left hand"], "lanes": spuren(switches=pedale),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": 76, "beatsPerBar": FAURE_SCHLAEGE, "stepsPerBeat": 4, "swing": 0.0,
        "volume": FAURE_LAUTSTAERKE, "limiter": FAURE_LIMITER,
        "tags": {"title": "Impromptu Op. 86", "artist": "Gabriel Fauré", "genre": "Classical"},
        "patterns": [muster_],
        "channels": [{"name": "Harp", "enabled": True, "clips": [{"pattern": "Harp", "start": 0, "repeat": 1}],
                      "gain": FAURE_GAIN_DB}],
    }


# GS7-4 a / GS7-4-1 a (S260): die Abstaende der Iowa-Gitarre (hoechste Momentan-Lautheit: ff-mf 5,2, mf-pp 9,1 LU),
# geweitet um 1 / 0,736 — das Modell der Oud gibt je dB Stufe 0,74 LU (Neigung des Zupfs um 1 kHz, GZ6 a)
STUFEN_OUD = {"ppp": -22.8, "pp": -19.2, "p": -14.3, "mp": -10.6, "mf": -7.1, "f": -3.5, "ff": 0}
TOUCHIA_SCHLAEGE = 8  # je Loop-Takt vier 4/8-Takte (je 2 Viertel), ein Muster hat hoechstens 64 Takte
TOUCHIA_SATZ = Satz(takt=8, auftakt=0, stufen=STUFEN_OUD, vorgabe="f", stimmen={"rh": 1}, akzent_db=5.4, gabel_db=5.4)
# GS5-1 a (S260, nach Gehoer): Doum auf der Conga (Mitte), Tek auf dem Bongo (Rand), wie die Hoerprobe 4
TOUCHIA_DOUM, TOUCHIA_TEK = 0.8, 0.55
# Pegel nach LV1 a (GS-7, S260): bei 0,5 lag die Spitze bei 1,064, bei 0,41 also bei 0,873 = -1,18 dBFS
TOUCHIA_LAUTSTAERKE = 0.41
TOUCHIA_GAIN_DB = 0.0
TOUCHIA_LIMITER = True


def touchiat_remel_maia_demo():
    """GS7-2 a: die rechte Hand eine Oktave tiefer (GS7-3 a, Oud bis E5), Wiederholungen nach `FOLGE` ausgeschrieben;
    der Begleitrhythmus der Ausgabe auf Conga und Bongo in jedem Takt mit Mass (nicht im freien Schlusstakt).
    Tempo fest ♪ = 160 (♩ = 80) nach der Ausgabe; *più vivo* (Takt 157) und das Schluss-*rall.* stehen in den Daten
    (`tempo=`) fuer die Tempo-Spur (TP1 a)."""
    takte, frei = {}, set()
    for i, k in enumerate(touchiat_remel_maia.FOLGE, start=1):
        takt = dict(touchiat_remel_maia.TAKTE[k])
        takt["8va"] = {"rh": -1}
        takte[i] = takt
        if "takte" in takt:
            frei.add(i)
    stueck = Stueck(takte, TOUCHIA_SATZ)
    noten = stueck.noten()
    schritte = round(stueck.ende)  # der freie Schlusstakt traegt 25/4 Takte = 50 Schritte
    tief, hoch = [0.0] * schritte, [0.0] * schritte
    for i in takte:
        if i in frei:
            continue
        anfang = round(stueck.stelle(i, 0))
        for s in touchiat_remel_maia.RHYTHMUS["tief"]:
            tief[anfang + s] = TOUCHIA_DOUM
        for s in touchiat_remel_maia.RHYTHMUS["hoch"]:
            hoch[anfang + s] = TOUCHIA_TEK
    takte_loop = math.ceil(schritte / (4 * TOUCHIA_SCHLAEGE))
    laenge = takte_loop * 4 * TOUCHIA_SCHLAEGE
    tief += [0.0] * (laenge - schritte)
    hoch += [0.0] * (laenge - schritte)

    def spur(name, instrument, note, schlag, volumen):
        return {"name": name, "sound": "", "volume": volumen, "pan": 0.0, "mute": False, "instrument": instrument,
                "note": note, "length": 1000, "coreTracks": {"stroke": schlag}}

    oud = {"name": "Oud", "kind": "instrument", "bars": takte_loop, "instrument": "oud", "volume": 0.8, "pan": 0.0,
           "mute": False, "notes": noten, "voices": ["Melody"], "lanes": spuren()}
    trommel = {"name": "Drums", "kind": "drumkit", "bars": takte_loop,
               "tracks": [spur("Doum", "conga", 63, 1, 0.638), spur("Tek", "bongo", 60, 2, 0.637)], "rows": [tief, hoch]}
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": 80, "beatsPerBar": TOUCHIA_SCHLAEGE, "stepsPerBeat": 4,
        "swing": 0.0, "volume": TOUCHIA_LAUTSTAERKE, "limiter": TOUCHIA_LIMITER,
        "tags": {"title": "Touchiat Remel Maïa", "artist": "Traditional (Yafil, Rouanet)", "genre": "World"},
        "patterns": [oud, trommel],
        "channels": [{"name": "Oud", "enabled": True, "clips": [{"pattern": "Oud", "start": 0, "repeat": 1}],
                      "gain": TOUCHIA_GAIN_DB},
                     {"name": "Drums", "enabled": True, "clips": [{"pattern": "Drums", "start": 0, "repeat": 1}],
                      "gain": TOUCHIA_GAIN_DB}],
    }


LOOPS = {"modelled_instruments/full/impromptu_op86_demo": impromptu_op86_demo,
         "modelled_instruments/full/touchiat_remel_maia_demo": touchiat_remel_maia_demo}


def main():
    for name, bau in LOOPS.items():
        ziel = HIER / (name + ".lvloop")
        ziel.parent.mkdir(parents=True, exist_ok=True)
        ziel.write_text(als_text(bau()), encoding="utf-8", newline="\n")
    print(len(LOOPS), "ganze(s) Stueck(e)")


if __name__ == "__main__":
    main()
