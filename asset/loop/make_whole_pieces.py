"""Die ganzen Stuecke unter `modelled_instruments/full/` (Teilplan GS, docs/audio/Spielweisen_Konzept.md §5), mit dem
gemeinsamen Schreiber `whole_piece.py`. Die Nocturne schreibt weiter `make_grand_piano_loops.py`.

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

**`prelude_op28_4_demo`, `prelude_op28_15_demo`** (CH5 a, CH6 a, S264): Chopin, Préludes Op. 28 Nr. 4 und Nr. 15,
auf `grand_piano` — Daten `chopin_preludes.py` (B&H 1878–80, gegen die Erstausgabe 1839 geprueft).

**`nihavend_pesrev_demo`** (GS-6, S264): Osmân Bey, *Nihâvend Peşrev*, auf `oud` mit Conga und Bongo — Daten
`nihavend_pesrev.py` (CMO1-I/11.54, CC BY-SA 4.0; der Loop unter derselben Lizenz, GS8 a).

**`etude_op10_4_demo`** (CH3 a, ET1 a, S264): Chopin, Etude Op. 10 Nr. 4, auf `grand_piano` — Daten
`etude_op10_4.py` (Breitkopf & Haertel 1880, gemeinfrei).

**`maple_leaf_rag_demo`, `entertainer_demo`** (GS-3, S261): Joplin auf `honky_tonk_piano` — Daten `maple_leaf_rag.py`,
`the_entertainer.py` (Mutopia, gegen die Erstausgaben Stark 1899 / 1902 geprueft). Dynamik nach der Tafel des
Fluegels (DY2 a), Pedal nach GS10 a, Tempo fest nach GS9-2 a.

Aufruf: python make_whole_pieces.py (schreibt ins Repo).

**Danach fuer die Stuecke des Blechs** (Arban, Guilmant, Kuehreihen; 6E-1 a, S284): die Atemzeichen setzt der C++-Teil,
der das Flussgesetz des Kerns kennt — aus dem Projekt-Root
``LUMIVIZ_BLECH_GANZE_ATEM_SCHREIBEN=1 LumiViz.IntegrationTests --test-case="*34m-10f-6e*"`` (*Breathe from notes* mit 4 l,
*Lungs* an, *Spread* an). Ohne diesen Schritt wird der Fall rot.
"""

import math
from pathlib import Path

import capricho_arabe
import chopin_preludes
import nocturne_cis_moll
import arban_fantaisie_brillante
import ballade_op23
import etude_op10_4
import faure_impromptu_op86
import guilmant_morceau_op88
import kuehreihen_appenzeller
import maple_leaf_rag
import nihavend_pesrev
import the_entertainer
import touchiat_remel_maia
from whole_piece import Satz, Stueck, spuren
from make_examples import als_text
from make_grand_piano_loops import NOCTURNE_AKZENT_DB, NOCTURNE_STUFEN


def lungen(massstab):
    """34m-10f-3 (LV1 a, FS1-1 a): die Lunge eines Blech-Musters — aus (Vorgabe 4 l), der Massstab der Dynamik des Stuecks:
    die Stufen sind die Tafel mal `massstab` (AR4 a, GL1 a, KH3 a), der Fluss liest den Pegel durch ihn geteilt."""
    return {"on": False, "capacity": 4.0, "dynamicScale": massstab}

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
        "tempo": stueck.tempo(76),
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
        "tempo": stueck.tempo(80),
        "swing": 0.0, "volume": TOUCHIA_LAUTSTAERKE, "limiter": TOUCHIA_LIMITER,
        "tags": {"title": "Touchiat Remel Maïa", "artist": "Traditional (Yafil, Rouanet)", "genre": "World"},
        "patterns": [oud, trommel],
        "channels": [{"name": "Oud", "enabled": True, "clips": [{"pattern": "Oud", "start": 0, "repeat": 1}],
                      "gain": TOUCHIA_GAIN_DB},
                     {"name": "Drums", "enabled": True, "clips": [{"pattern": "Drums", "start": 0, "repeat": 1}],
                      "gain": TOUCHIA_GAIN_DB}],
    }


# GS-3 (S261): die Rags auf `honky_tonk_piano` (GS1 a / b). Dynamik nach der Tafel des Fluegels (DY2 a) aus den
# Erstausgaben (Stark 1899 / 1902, Befund GS-3), Akzente der Ausgabe (^, v, fz) mit `akzent_db` wie die Nocturne.
# Pedal nach GS10 a: nieder ein Zweiunddreissigstel nach jedem Bass des Grundschlags (Schritt 0 und 4), hoch ein
# Viertelschritt vor dem naechsten (Bass und Nachschlag verbunden, Baesse getrennt); die Ausgaben tragen kein *Ped.*.
# Im Schlusstakt bleibt das Pedal unten (Schlussakkord). 8 Schlaege je Loop-Takt (vier 2/4-Takte), weil ein Muster
# hoechstens 64 Takte hat (`kTakteMax`).
RAG_SCHLAEGE = 8
RAG_PEDAL = [(0.5, 1), (3.75, 0), (4.5, 1), (7.75, 0)]


def rag_satz(auftakt):
    return Satz(takt=8, auftakt=auftakt, stufen=NOCTURNE_STUFEN, vorgabe="f", stimmen={"rh": 1, "lh": 2},
                akzent_db=NOCTURNE_AKZENT_DB, gabel_db=4.0, pedalregeln={"rag": RAG_PEDAL, "schluss": [(0.5, 1)]})


# Pegel nach LV1 a (GS-7, S261): bei 0,35 lag die Spitze ueber zwei Durchlaeufe bei -0,774 dBFS (Maple Leaf) und
# +2,394 dBFS (Entertainer: Akzente und fz auf f), also 0,33 und 0,23
RAG_LAUTSTAERKE = {"maple_leaf_rag": 0.33, "the_entertainer": 0.23}
RAG_GAIN_DB = 0.0
RAG_LIMITER = True


def rag_demo(daten, auftakt, titel, name):
    schluss = max(daten.TAKTE)
    takte = {t: {**v, "ped": v["ped"] or ("schluss" if t == schluss else "rag")} for t, v in daten.TAKTE.items()}
    stueck = Stueck(takte, rag_satz(auftakt))
    noten = stueck.noten()
    takte_loop = math.ceil(max(n[0] + n[1] for n in noten) / (4 * RAG_SCHLAEGE))
    muster_ = {
        "name": "Piano", "kind": "instrument", "bars": takte_loop, "instrument": "honky_tonk_piano", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": noten, "voices": ["Right hand", "Left hand"],
        "lanes": spuren(stueck.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": daten.TEMPO, "beatsPerBar": RAG_SCHLAEGE, "stepsPerBeat": 4,
        "swing": 0.0, "volume": RAG_LAUTSTAERKE[name], "limiter": RAG_LIMITER, "tempo": stueck.tempo(daten.TEMPO),
        "tags": {"title": titel, "artist": "Scott Joplin", "genre": "Ragtime"},
        "patterns": [muster_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": RAG_GAIN_DB}],
    }


def maple_leaf_rag_demo():
    """*Maple Leaf Rag* (Stark 1899), Achtel-Auftakt (Schritt 6 von Takt 0), ♩ = 122 nach GS9-2 a."""
    return rag_demo(maple_leaf_rag, 6, "Maple Leaf Rag", "maple_leaf_rag")


def entertainer_demo():
    """*The Entertainer* (Stark 1902), ohne Auftakt, ♩ = 106 nach GS9-2 a; *Repeat 8va* in den Daten."""
    return rag_demo(the_entertainer, 0, "The Entertainer", "the_entertainer")


# GS-4 (S262): Tárrega, *Capricho árabe*, auf `classical_guitar_6d` (GS-4-1 a). Die Daten in Sechzehnteln, der Loop
# mit 16 Schritten je Schlag (Vorschlaege und Doppelvorschlaege auf eigenen Schritten, sonst fasst die Planung sie mit
# der Hauptnote zu einem Anschlag zusammen und die Bindung faellt weg); 8 Schlaege je Loop-Takt (zwei 4/4-Takte), ein
# Muster hat hoechstens 64 Takte. Die Einleitung (Takte 1–12) im 3/4: `takte` 3/4 eines 4/4-Takts, der freie Lauf in
# Takt 11 einen ganzen. Saiten ohne Kreis im Barré aus der Lage (CA1 a: die Planung legte 236 von 334 anders).
# Tempo nach CA2-1 a (S263): keine gedruckte Zahl (Orfeo Tracio 2087 nur „Andantino.“), die Mitte der Aufnahmen der
# Schueler Fortea (≈ 87, eine 78er-Seite) und Robledo (≈ 56, mit Fermaten und Stille) als Mittel ueber 281 Viertel
# (Bericht 50, `docs/modellierung/gezupfte-saite/recherche/2026-12-11_S263_tarrega_tempo_werkbank.md`); neu vorlegen,
# wenn IMSLP #24145 oder #266946 eine Metronomzahl tragen (CA2-2 a).
CAPRICHO_SCHLAEGE = 8
CAPRICHO_FEIN = 4
CAPRICHO_TEMPO = 72  # CA2-1 a
# CA3 a (S262): die Abstaende der Iowa-Gitarre (GS7-4 a) geteilt durch den Faktor des Modells der Gitarre in D, 0,705 LU
# je dB (Median ueber acht Lagen, Messfall `LUMIVIZ_CA3_MESSUNG`); Akzent und Gabel 4 dB / 0,705
STUFEN_GITARRE = {"ppp": -23.8, "pp": -20.0, "p": -14.9, "mp": -11.1, "mf": -7.4, "f": -3.7, "ff": 0}
CAPRICHO_SATZ = Satz(takt=16, auftakt=0, stufen=STUFEN_GITARRE, vorgabe="mf", stimmen={"o": 1, "m": 2, "u": 3},
                     akzent_db=5.7, gabel_db=5.7, saiten_geschrieben=("E5", "B4", "G4", "D4", "A3", "D3"),
                     oktaven_tiefer=1, feinheit=CAPRICHO_FEIN, saite_aus_barre=True)
# Pegel nach LV1 a (S262): bei 0,5 lag die Spitze ueber zwei Durchlaeufe bei -11,225 dBFS; die Lautstaerke geht nur
# bis 1 (-5,2 dBFS), den Rest traegt der Fader; S263 bei ♩ = 72 mit 3,9 dB -2,032 dBFS, also 4,8 dB
CAPRICHO_LAUTSTAERKE = 1.0
CAPRICHO_GAIN_DB = 4.8
CAPRICHO_LIMITER = True


def capricho_arabe_demo():
    """*Capricho árabe* (Antich y Tena, A. y T. 357), 73 Takte ohne Wiederholung; Tempo fest (CA2-1 a), die
    Tempoangaben (acel., rit., a tempo, Fermaten) stehen in `anm` fuer die Tempo-Spur (TP1 a)."""
    takte = {}
    for t, v in capricho_arabe.TAKTE.items():
        takt = dict(v)
        if t <= 12:  # Einleitung im 3/4
            takt["takte"] = takt.get("takte", 1) * 3 / 4
        takte[t] = takt
    stueck = Stueck(takte, CAPRICHO_SATZ)
    noten = stueck.noten()
    takte_loop = math.ceil(max(n[0] + n[1] for n in noten) / (CAPRICHO_SCHLAEGE * 4 * CAPRICHO_FEIN))
    muster_ = {
        "name": "Guitar", "kind": "instrument", "bars": takte_loop, "instrument": "classical_guitar_6d", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": noten, "voices": ["Melody", "Middle", "Bass"], "lanes": spuren(),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": CAPRICHO_TEMPO, "beatsPerBar": CAPRICHO_SCHLAEGE,
        "tempo": stueck.tempo(CAPRICHO_TEMPO),
        "stepsPerBeat": 4 * CAPRICHO_FEIN, "swing": 0.0, "volume": CAPRICHO_LAUTSTAERKE, "limiter": CAPRICHO_LIMITER,
        "tags": {"title": "Capricho árabe", "artist": "Francisco Tárrega", "genre": "Classical"},
        "patterns": [muster_],
        "channels": [{"name": "Guitar", "enabled": True, "clips": [{"pattern": "Guitar", "start": 0, "repeat": 1}],
                      "gain": CAPRICHO_GAIN_DB}],
    }


# CH3 a / ET1 a (S263–S264): Chopin, Etude Op. 10 Nr. 4, auf `grand_piano` — Daten `etude_op10_4.py` (B&H 1880, je Seite
# ein Agent, zusammengefuehrt in S264). Presto 𝅗𝅥 = 88, also ♩ = 176 (CH2 a: kein Tempowechsel); 8 Schlaege je Loop-Takt
# (zwei 4/4-Takte), ein Muster hat hoechstens 64 Takte. Auftakt ein Viertel (Schritt 12 von Takt 0). Dynamik nach der
# Tafel des Fluegels (DY2 a), fff wie ff (0 dB ist die Obergrenze); sf als Akzent. Pedal nur, wo die Ausgabe es setzt
# (Ped. in Takt 79 bis zum Stern nach dem Schluss, N3 a).
ETUDE_SCHLAEGE = 8
ETUDE_TEMPO = 176
ETUDE_SATZ = Satz(takt=16, auftakt=12, stufen={**NOCTURNE_STUFEN, "fff": 0}, vorgabe="f", stimmen={"rh": 1, "lh": 2},
                  akzent_db=NOCTURNE_AKZENT_DB, gabel_db=4.0)
# Pegel nach LV1 a (S264): bei 0,35 lag die Spitze ueber zwei Durchlaeufe bei +3,248 dBFS, bei 0,2133 also -1,05 dBFS
ETUDE_LAUTSTAERKE = 0.2133
ETUDE_GAIN_DB = 0.0
ETUDE_LIMITER = True


def etude_op10_4_demo():
    """Etude Op. 10 Nr. 4 (B&H 1880), 82 Takte und Auftakt ohne Wiederholung; Tempo fest."""
    stueck = Stueck(etude_op10_4.TAKTE, ETUDE_SATZ)
    noten = stueck.noten()
    takte_loop = math.ceil(max(n[0] + n[1] for n in noten) / (4 * ETUDE_SCHLAEGE))
    muster_ = {
        "name": "Piano", "kind": "instrument", "bars": takte_loop, "instrument": "grand_piano", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": noten, "voices": ["Right hand", "Left hand"],
        "lanes": spuren(stueck.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": ETUDE_TEMPO, "beatsPerBar": ETUDE_SCHLAEGE, "stepsPerBeat": 4,
        "tempo": stueck.tempo(ETUDE_TEMPO),
        "swing": 0.0, "volume": ETUDE_LAUTSTAERKE, "limiter": ETUDE_LIMITER,
        "tags": {"title": "Étude Op. 10 No. 4", "artist": "Frédéric Chopin", "genre": "Classical"},
        "patterns": [muster_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": ETUDE_GAIN_DB}],
    }


# GS-6 (S263–S264): Tanburi Büyük Osmân Bey, Nihâvend Peşrev (Devr-i kebîr), auf `oud` — Daten `nihavend_pesrev.py`
# (CMO1-I/11.54, CC BY-SA 4.0; der Loop steht unter derselben Lizenz, GS8 a). Wie die Touchia: die Melodie eine Oktave
# tiefer (geschrieben eine Oktave hoeher als gespielt), Tafel der Oud (GS7-4-1 a), Vorgabe f (die Ausgabe hat keine
# Dynamik); die Folge der Hâne mit Wiederholungen ausgeschrieben (`FOLGE`, 128 Partiturtakte = 32 Umlaeufe). Ein
# Loop-Takt = ein Umlauf des Usûl: 14 Halbe, 8 Sechzehntel je Halbe (die Ausgabe zaehlt „14, 1 = 𝅗𝅥“). Usûl nach der
# Zeile der Ausgabe (`USUL`) in jedem Umlauf: Düm auf der Conga (Mitte), Tek auf dem Bongo (Rand) — PS2-1 a (S264, nach
# Gehoer: Probe 4 wie die Touchia, GS5-1 a).
PESREV_SCHLAEGE = 14
# PS1-1 a (S264): ♩ = 80 nach Rauf Yekta 1922 (Lavignac, Encyclopédie I/5, S. 3049: Péchrev im Devr-i kebîr, 2e forme,
# 14/2, „(𝅗𝅥 = 40)“), uebertragen — fuer dieses Stueck selbst keine Zahl; Usûl-Zeile Yektas deckt sich in den
# Grundschlaegen mit `USUL` (Bericht 51 der Werkbank)
PESREV_TEMPO = 40  # Halbe je Minute
PESREV_SATZ = Satz(takt=32, auftakt=0, stufen=STUFEN_OUD, vorgabe="f", stimmen={"rh": 1}, akzent_db=5.4, gabel_db=5.4)
PESREV_DUEM, PESREV_TEK = 0.8, 0.55
# Pegel nach LV1 a (S264): bei 0,5 lag die Spitze ueber zwei Durchlaeufe bei -1,170 dBFS, bei 0,5069 also -1,05 dBFS
PESREV_LAUTSTAERKE = 0.5069
PESREV_GAIN_DB = 0.0
PESREV_LIMITER = True


def nihavend_pesrev_demo():
    """*Nihâvend Peşrev* (CMO1-I/11.54), vier Hâne mit Teslîm, je wiederholt mit erstem und zweitem Schluss."""
    takte = {}
    for i, k in enumerate(nihavend_pesrev.FOLGE, start=1):
        takt = dict(nihavend_pesrev.TAKTE[k])
        takt["8va"] = {"rh": -1}
        takte[i] = takt
    stueck = Stueck(takte, PESREV_SATZ)
    noten = stueck.noten()
    schritte = round(stueck.ende)
    umlauf = nihavend_pesrev.UMLAUF
    assert schritte % umlauf == 0, f"die Folge geht nicht in Umlaeufen auf: {schritte}"
    umlaeufe = schritte // umlauf
    duem, tek = [0.0] * schritte, [0.0] * schritte
    for u in range(umlaeufe):
        for s in nihavend_pesrev.USUL["duem"]:
            duem[u * umlauf + s] = PESREV_DUEM
        for s in nihavend_pesrev.USUL["tek"]:
            tek[u * umlauf + s] = PESREV_TEK

    def spur(name, instrument, note, schlag, volumen):
        return {"name": name, "sound": "", "volume": volumen, "pan": 0.0, "mute": False, "instrument": instrument,
                "note": note, "length": 1000, "coreTracks": {"stroke": schlag}}

    oud = {"name": "Oud", "kind": "instrument", "bars": umlaeufe, "instrument": "oud", "volume": 0.8, "pan": 0.0,
           "mute": False, "notes": noten, "voices": ["Melody"], "lanes": spuren()}
    trommel = {"name": "Drums", "kind": "drumkit", "bars": umlaeufe,
               "tracks": [spur("Duem", "conga", 63, 1, 0.638), spur("Tek", "bongo", 60, 2, 0.637)], "rows": [duem, tek]}
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": PESREV_TEMPO, "beatsPerBar": PESREV_SCHLAEGE, "stepsPerBeat": 8,
        "swing": 0.0, "volume": PESREV_LAUTSTAERKE, "limiter": PESREV_LIMITER,
        "tags": {"title": "Nihâvend Peşrev", "artist": "Tanburi Büyük Osmân Bey", "genre": "World"},
        "patterns": [oud, trommel],
        "channels": [{"name": "Oud", "enabled": True, "clips": [{"pattern": "Oud", "start": 0, "repeat": 1}],
                      "gain": PESREV_GAIN_DB},
                     {"name": "Drums", "enabled": True, "clips": [{"pattern": "Drums", "start": 0, "repeat": 1}],
                      "gain": PESREV_GAIN_DB}],
    }


# CH5 a / CH6 a (S264): Chopin, Préludes Op. 28 Nr. 4 und Nr. 15, auf `grand_piano` — Daten `chopin_preludes.py`
# (Gesamtausgabe B&H Band VI, gegen die Erstausgabe 1839 geprueft). Beide im Tempo durchgehend: *stretto*, *smorz.*,
# *slentando*, *ritenuto* und Fermaten stehen unter `anm` fuer die Tempo-Spur (TP1 a). Tempo vorlaeufig ♩ = 50 (Nr. 4,
# Viertel im Alla breve) und ♩ = 60 (Nr. 15), belegt nach Auftrag 52 der Werkbank (CH6 a). Tafel des Fluegels (DY2 a),
# Vorgabe p, sf als Akzent; Pedal nach der Ausgabe (N3 a). 8 Schlaege je Loop-Takt (zwei Takte).
PRELUDE_SCHLAEGE = 8
PRELUDE_TEMPO = {4: 59, 15: 75}  # CH6-1 a, CH6-2 a (S265): nach Cortot, Bericht 52
PRELUDE_AUFTAKT = {4: 12, 15: 0}
# Pegel nach LV1 a (S264): bei 0,35 lag die Spitze ueber zwei Durchlaeufe bei -9,151 (Nr. 4) und -6,514 dBFS (Nr. 15),
# also 0,8894 und 0,6565 fuer -1,05 dBFS (bei ♩ = 50 / 60). Neu gemessen S265 bei ♩ = 59 / 75 mit 0,8894 / 0,6565:
# +0,416 und -0,635 dBFS, also 0,7513 und 0,6259 fuer -1,05 dBFS. SPT-6a (S267): Nr. 15 mit der Tempo-Spur (Mittelteil
# ♩ = 87) bei 0,6259 -1,496 dBFS, also 0,6588; Maple Leaf mit der Spur bei 0,33 -1,249 dBFS (bleibt, zwei Stellen).
# SPT-6b (S267): Nr. 4 mit der Agogik bei 0,7513 -0,247 dBFS, also 0,6849; Nr. 15 bleibt (-1,051).
# MS1-3 a (S302, 31e-2 Mitschwingen): Nr. 15 bei 0,6588 -0,43 dBFS, also 0,6131.
PRELUDE_LAUTSTAERKE = {4: 0.6849, 15: 0.6131}
PRELUDE_GAIN_DB = 0.0
PRELUDE_LIMITER = True


def prelude_demo(nr, takte, titel):
    satz = Satz(takt=16, auftakt=PRELUDE_AUFTAKT[nr], stufen={**NOCTURNE_STUFEN, "fff": 0}, vorgabe="p",
                stimmen={"rh": 1, "lh": 2}, akzent_db=NOCTURNE_AKZENT_DB, gabel_db=4.0)
    stueck = Stueck(takte, satz)
    noten = stueck.noten()
    takte_loop = math.ceil(max(n[0] + n[1] for n in noten) / (4 * PRELUDE_SCHLAEGE))
    muster_ = {
        "name": "Piano", "kind": "instrument", "bars": takte_loop, "instrument": "grand_piano", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": noten, "voices": ["Right hand", "Left hand"],
        "lanes": spuren(stueck.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": PRELUDE_TEMPO[nr], "beatsPerBar": PRELUDE_SCHLAEGE,
        "stepsPerBeat": 4, "swing": 0.0, "volume": PRELUDE_LAUTSTAERKE[nr], "limiter": PRELUDE_LIMITER,
        "tempo": stueck.tempo(PRELUDE_TEMPO[nr]),
        "tags": {"title": titel, "artist": "Frédéric Chopin", "genre": "Classical"},
        "patterns": [muster_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": PRELUDE_GAIN_DB}],
    }


def prelude_op28_4_demo():
    """Prélude e-Moll Op. 28 Nr. 4 (Largo), 25 Takte und Auftakt."""
    return prelude_demo(4, chopin_preludes.TAKTE_4, "Prélude Op. 28 No. 4")


def prelude_op28_15_demo():
    """Prélude Des-Dur Op. 28 Nr. 15 (Sostenuto)."""
    return prelude_demo(15, chopin_preludes.TAKTE_15, "Prélude Op. 28 No. 15")


# BA1 a / BA2 a (S268): Chopin, Nocturne cis-Moll (Lento con gran espressione, op. posth.), auf `grand_piano` — Daten
# `nocturne_cis_moll.py` (Benicke 1875). Tempo ♩ = 61 (S302, BA4 a): Median von drei Aufnahmen ueber Takt 5–20 (56,5 /
# 61,0 / 68,7; Bericht 54 mit Gegenprobe), keine gedruckte Zahl gefunden; die Ausgabe traegt nur „Lento con gran espressione“, die Tempoworte (poco piu mosso,
# rallent., Adagio, a tempo, rall.) und Fermaten stehen unter `tempo` fuer die Tempo-Spur. Tafel des Fluegels (DY2 a),
# Vorgabe p, Akzent wie Nocturne; Pedal nach der Ausgabe (N3 a, gedruckt nur in den Takten 5, 6, 21). Die Takte 33–43
# im 3/4 belegen je 0,75 Partiturtakte (`takte`). 8 Schlaege je Loop-Takt wie die Préludes.
NOCTURNE_CIS_TEMPO = 61  # gemessen (S302)
NOCTURNE_CIS_LAUTSTAERKE = 0.6105  # LV1 a (S302, mit der Tempo-Spur): bei 0,7984 lag die Spitze bei +1,280 dBFS
NOCTURNE_CIS_GAIN_DB = 0.0
NOCTURNE_CIS_LIMITER = True


def nocturne_cis_moll_demo():
    """Nocturne cis-Moll op. posth. (Lento con gran espressione), 64 Takte."""
    satz = Satz(takt=16, auftakt=0, stufen={**NOCTURNE_STUFEN, "fff": 0}, vorgabe="p",
                stimmen={"rh": 1, "lh": 2}, akzent_db=NOCTURNE_AKZENT_DB, gabel_db=4.0)
    stueck = Stueck(nocturne_cis_moll.TAKTE, satz)
    noten = stueck.noten()
    takte_loop = math.ceil(max(n[0] + n[1] for n in noten) / (4 * PRELUDE_SCHLAEGE))
    muster_ = {
        "name": "Piano", "kind": "instrument", "bars": takte_loop, "instrument": "grand_piano", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": noten, "voices": ["Right hand", "Left hand"],
        "lanes": spuren(stueck.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": NOCTURNE_CIS_TEMPO, "beatsPerBar": PRELUDE_SCHLAEGE,
        "stepsPerBeat": 4, "swing": 0.0, "volume": NOCTURNE_CIS_LAUTSTAERKE, "limiter": NOCTURNE_CIS_LIMITER,
        "tempo": stueck.tempo(NOCTURNE_CIS_TEMPO),
        "tags": {"title": "Nocturne in C-sharp minor, Op. posth.", "artist": "Frédéric Chopin", "genre": "Classical"},
        "patterns": [muster_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": NOCTURNE_CIS_GAIN_DB}],
    }


# BA1 a / BA2 a / BA3 a (S268): Chopin, Ballade Nr. 1 g-Moll Op. 23, auf `grand_piano` — Daten `ballade_op23.py`
# (Gesamtausgabe B&H 1878, wo der Scan grob ist nach der Erstausgabe 1836). Tempo je Abschnitt an drei Aufnahmen gemessen
# (S302, BA4 a: Bericht 54 mit Gegenprobe), als Tempo-Spur aus `bpm` in den Daten, das Feld BPM ist das Largo; Largo, Moderato, meno mosso, animato,
# Presto con fuoco und die uebrigen Worte stehen unter `tempo` fuer die Tempo-Spur. Tafel des Fluegels (DY2 a), Vorgabe p,
# fff wie ff; Pedal nach der Ausgabe (N3 a). 6/4-Takte belegen 1,5 Partiturtakte (`takte`); 12 Schlaege je Loop-Takt.
BALLADE_TEMPO = 57  # Largo, gemessen (S302)
BALLADE_SCHLAEGE = 12
BALLADE_LAUTSTAERKE = 0.2091  # LV1 a (S302, mit der Tempo-Spur): bei 0,1924 lag die Spitze bei -1,776 dBFS
BALLADE_GAIN_DB = 0.0
BALLADE_LIMITER = True


def ballade_op23_demo():
    """Ballade Nr. 1 g-Moll Op. 23, 264 Takte."""
    satz = Satz(takt=16, auftakt=0, stufen={**NOCTURNE_STUFEN, "fff": 0}, vorgabe="p",
                stimmen={"rh": 1, "lh": 2}, akzent_db=NOCTURNE_AKZENT_DB, gabel_db=4.0)
    stueck = Stueck(ballade_op23.TAKTE, satz)
    noten = stueck.noten()
    takte_loop = math.ceil(max(n[0] + n[1] for n in noten) / (4 * BALLADE_SCHLAEGE))
    muster_ = {
        "name": "Piano", "kind": "instrument", "bars": takte_loop, "instrument": "grand_piano", "volume": 0.8,
        "pan": 0.0, "mute": False, "notes": noten, "voices": ["Right hand", "Left hand"],
        "lanes": spuren(stueck.pedal()),
    }
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": BALLADE_TEMPO, "beatsPerBar": BALLADE_SCHLAEGE,
        "stepsPerBeat": 4, "swing": 0.0, "volume": BALLADE_LAUTSTAERKE, "limiter": BALLADE_LIMITER,
        "tempo": stueck.tempo(BALLADE_TEMPO),
        "tags": {"title": "Ballade No. 1 in G minor, Op. 23", "artist": "Frédéric Chopin", "genre": "Classical"},
        "patterns": [muster_],
        "channels": [{"name": "Piano", "enabled": True, "clips": [{"pattern": "Piano", "start": 0, "repeat": 1}],
                      "gain": BALLADE_GAIN_DB}],
    }


# 34m-10b (S276, GSB3 a, G1 a, G2 a): Guilmant, *Morceau symphonique* op. 88, Posaune und Klavier — Daten
# `guilmant_morceau_op88.py` (Durand 1902). Die Posaune auf `trombone` mit der Dynamiktafel je Taste nach DT2 a: pp und
# mf aus der Iowa-Aufnahme 1997 relativ zu ff an derselben Taste, ueber fuenf Nachbartasten gemittelt, p und f in der
# Mitte (Schreiber und Messung `docs/modellierung/lippe-rohr/proben/2026-12-15_S276_dynamiktafel_posaune.py`,
# `…_iowa_posaune_pp_mf_ff.md`); am Blech ist die Stufe der Pegel am Dauerton (BD1 a–BD3 a). Das Klavier auf
# `grand_piano` mit der Tafel des Fluegels (DY2 a), Pedal wie gedruckt (N3 a). Tempo nach `TEMPO` der Daten als
# Tempo-Spur (♩ = 63 / 104); Fermaten und Kadenz stehen in `anm`. 16 Schlaege je Loop-Takt (vier 4/4-Takte), die
# 3/4-Takte belegen 0,75 Partiturtakte.
STUFEN_POSAUNE = {
    34: {"pp": -20.2, "p": -14.8, "mf": -9.4, "f": -4.7, "ff": 0.0},
    41: {"pp": -20.6, "p": -14.8, "mf": -9.1, "f": -4.5, "ff": 0.0},
    42: {"pp": -21.1, "p": -15.1, "mf": -9.2, "f": -4.6, "ff": 0.0},
    43: {"pp": -21.9, "p": -15.4, "mf": -9.0, "f": -4.5, "ff": 0.0},
    44: {"pp": -21.9, "p": -15.4, "mf": -8.8, "f": -4.4, "ff": 0.0},
    45: {"pp": -21.7, "p": -15.2, "mf": -8.8, "f": -4.4, "ff": 0.0},
    46: {"pp": -21.8, "p": -15.3, "mf": -8.7, "f": -4.4, "ff": 0.0},
    47: {"pp": -21.3, "p": -15.0, "mf": -8.7, "f": -4.3, "ff": 0.0},
    48: {"pp": -21.5, "p": -15.1, "mf": -8.7, "f": -4.4, "ff": 0.0},
    49: {"pp": -22.4, "p": -15.7, "mf": -9.1, "f": -4.6, "ff": 0.0},
    50: {"pp": -22.9, "p": -16.2, "mf": -9.5, "f": -4.7, "ff": 0.0},
    51: {"pp": -23.2, "p": -16.5, "mf": -9.8, "f": -4.9, "ff": 0.0},
    52: {"pp": -23.5, "p": -16.8, "mf": -10.0, "f": -5.0, "ff": 0.0},
    53: {"pp": -23.6, "p": -16.7, "mf": -9.9, "f": -4.9, "ff": 0.0},
    54: {"pp": -23.7, "p": -16.8, "mf": -10.0, "f": -5.0, "ff": 0.0},
    55: {"pp": -24.0, "p": -17.0, "mf": -10.0, "f": -5.0, "ff": 0.0},
    56: {"pp": -24.2, "p": -17.0, "mf": -9.9, "f": -5.0, "ff": 0.0},
    57: {"pp": -24.7, "p": -17.1, "mf": -9.5, "f": -4.8, "ff": 0.0},
    58: {"pp": -24.3, "p": -16.8, "mf": -9.2, "f": -4.6, "ff": 0.0},
    59: {"pp": -24.3, "p": -16.6, "mf": -8.9, "f": -4.4, "ff": 0.0},
    60: {"pp": -24.2, "p": -16.5, "mf": -8.8, "f": -4.4, "ff": 0.0},
    61: {"pp": -23.8, "p": -16.2, "mf": -8.7, "f": -4.3, "ff": 0.0},
    62: {"pp": -23.9, "p": -16.4, "mf": -8.8, "f": -4.4, "ff": 0.0},
    63: {"pp": -23.4, "p": -16.2, "mf": -8.9, "f": -4.5, "ff": 0.0},
    64: {"pp": -22.3, "p": -15.4, "mf": -8.6, "f": -4.3, "ff": 0.0},
    65: {"pp": -21.1, "p": -14.7, "mf": -8.4, "f": -4.2, "ff": 0.0},
    66: {"pp": -20.3, "p": -14.2, "mf": -8.2, "f": -4.1, "ff": 0.0},
    67: {"pp": -19.0, "p": -13.4, "mf": -7.7, "f": -3.9, "ff": 0.0},
    68: {"pp": -18.5, "p": -13.0, "mf": -7.6, "f": -3.8, "ff": 0.0},
    69: {"pp": -18.0, "p": -12.7, "mf": -7.4, "f": -3.7, "ff": 0.0},
    70: {"pp": -17.6, "p": -12.4, "mf": -7.2, "f": -3.6, "ff": 0.0},
    71: {"pp": -17.4, "p": -12.3, "mf": -7.1, "f": -3.6, "ff": 0.0},
    72: {"pp": -17.1, "p": -12.1, "mf": -7.2, "f": -3.6, "ff": 0.0},
    73: {"pp": -17.1, "p": -12.1, "mf": -7.2, "f": -3.6, "ff": 0.0},
    74: {"pp": -17.1, "p": -12.1, "mf": -7.2, "f": -3.6, "ff": 0.0},
}
# Agogik nach AG4 a / AG6 a (Tafel fuer Stuecke ohne Messung), als ♩-Werte, weil der Guilmant zwischen 63 und 104
# wechselt (`agogik` bezieht sich auf das Feld BPM des Loops): Fermate ueber einer Note Dauer × 1,28, ueber einer Pause
# keine Dehnung; *Rall.* Rampe auf 0,60 (q = 3). Takt 36 *Rall.* ueber die letzten vier Viertel der Kadenz (Lage im Druck
# am Ende der Kadenz), danach a tempo; Takt 107–108 *Rall.* (Klavier „Rall.“, Posaune Takt 107) bis zum Ende von 108,
# Takt 109 im erreichten Tempo. *Con calma* (81/83), *Calmato* (97/104) und *Più mosso* (130) ohne Zahl bleiben im
# Grundtempo (AG5 a). Eintraege wie `bpm` in `whole_piece.py`: (Schritt, ♩) Sprung, (Schritt, ♩, q) Rampe bis hier.
GUILMANT_AGOGIK = {
    36: [(0, 63 / 1.28), (8, 63), (63, 63)],
    37: [(0, 63 * 0.6, 3), (0, 63)],
    38: [(0, 63 / 1.28), (12, 63)],
    107: [(0, 104)],
    109: [(0, 104 * 0.6, 3), (8, 104 * 0.6 / 1.28)],
    119: [(0, 63 / 1.28)],
    159: [(0, 104 / 1.28)],
}
GUILMANT_SCHLAEGE = 16
# GL1 a (S276): im Stueck beide Tafeln (Posaune DT2 a, Klavier DY2 a) und der Akzent des Klaviers mal 0,5, die Posaune
# +14 dB im Kanal. Gerechnet (`docs/modellierung/lippe-rohr/proben/2026-12-15_S276_guilmant_lautheit.md`): mit den vollen
# Tafeln LRA 21,8 LU und die Posaune im Median 10,9 dB unter dem Klavier; so LRA 14,9 LU, die Posaune 3,8 dB darueber.
GUILMANT_DYNAMIK = 0.5
# S293 (34m-10g-3): mit Rechenfassung 4 und +14 dB lag die Posaune im Median nur +1,7 dB ueber dem Klavier; +16 dB haelt GL1 a (+3,7)
GUILMANT_POSAUNE_DB = 16.0
# LV1 a (S276): bei 0,5 lag die Spitze ueber zwei Durchlaeufe bei +4,109 dBFS, bei 0,2714 also bei -1,2 dBFS; S277
# (34m-10c, Rechenfassung 3: die Posaune im ff an den hohen Tasten lauter) bei 0,2714 −0,161 dBFS, bei 0,2408 −1,2 dBFS; S293
# (34m-10g-3, Rechenfassung 4, Posaune +16 dB) bei 0,2408 +0,592 dBFS, bei 0,1959 −1,2 dBFS; S302 (MS1-3 a, 31e-2
# Mitschwingen) bei 0,1959 −0,23 dBFS, bei 0,1782 −1,05 dBFS
GUILMANT_LAUTSTAERKE = 0.1782
GUILMANT_GAIN_DB = 0.0
GUILMANT_LIMITER = True


def klavier_pedal(ped, unten):
    """„Ped.“ / „*“ eines Takts als Pedal-Punkte (Anfang, 1|0); `unten`: das Pedal ist vom Takt davor getreten. Ein
    „Ped.“ bei getretenem Pedal ist ein Wechsel: auf am Zeichen, wieder nieder einen Viertel-Schritt spaeter.
    Zurueck die Punkte und ob das Pedal am Ende unten ist."""
    punkte = []
    for schritt, zeichen in sorted(ped, key=lambda p: p[0]):
        if zeichen == "Ped.":
            punkte += [(schritt, 0), (schritt + 0.25, 1)] if unten else [(schritt, 1)]
            unten = True
        elif zeichen == "*":
            punkte.append((schritt, 0))
            unten = False
    return punkte, unten


def guilmant_demo():
    """Morceau symphonique op. 88, 159 Takte, Posaune und Klavier."""
    tempo = guilmant_morceau_op88.TEMPO
    posaune_takte = {t: {**v, "bpm": ([(0, tempo[t])] if t in tempo else []) + GUILMANT_AGOGIK.get(t, [])}
                     for t, v in guilmant_morceau_op88.TAKTE.items()}
    # das Pedal eines Takts haengt am Pedal davor (ein „Ped.“ bei getretenem Pedal ist ein Wechsel)
    klavier_takte, unten = {}, False
    for t, v in sorted(guilmant_morceau_op88.KLAVIER.items()):
        punkte, unten = klavier_pedal(v.get("ped", []), unten)
        klavier_takte[t] = {**v, "takte": guilmant_morceau_op88.TAKTE[t]["takte"], "ped": punkte}
    f = GUILMANT_DYNAMIK
    posaune_tafel = {t: {z: db * f for z, db in v.items()} for t, v in STUFEN_POSAUNE.items()}
    posaune = Stueck(posaune_takte, Satz(takt=16, auftakt=0, stufen=posaune_tafel[60], vorgabe="p", stimmen={"tb": 1},
                                         stufen_je_taste=posaune_tafel, bogen_an="tb"))
    klavier = Stueck(klavier_takte, Satz(takt=16, auftakt=0, stufen={z: db * f for z, db in NOCTURNE_STUFEN.items()},
                                         vorgabe="p", stimmen={"rh": 1, "rh2": 2, "lh": 3, "lh2": 4},
                                         akzent_db=NOCTURNE_AKZENT_DB * f))
    noten_p, noten_k = posaune.noten(), klavier.noten()
    takte = math.ceil(max(n[0] + n[1] for n in noten_p + noten_k) / (4 * GUILMANT_SCHLAEGE))
    muster_p = {"name": "Trombone", "kind": "instrument", "bars": takte, "instrument": "trombone", "volume": 0.8,
                "pan": -0.15, "mute": False, "notes": noten_p, "voices": ["Trombone"], "lanes": spuren(), "lungs": lungen(f)}
    muster_k = {"name": "Piano", "kind": "instrument", "bars": takte, "instrument": "grand_piano", "volume": 0.8,
                "pan": 0.1, "mute": False, "notes": noten_k,
                "voices": ["Right hand", "Right hand 2", "Left hand", "Left hand 2"], "lanes": spuren(klavier.pedal())}
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": guilmant_morceau_op88.TEMPO[1], "beatsPerBar": GUILMANT_SCHLAEGE,
        "stepsPerBeat": 4, "swing": 0.0, "volume": GUILMANT_LAUTSTAERKE, "limiter": GUILMANT_LIMITER,
        "tempo": posaune.tempo(guilmant_morceau_op88.TEMPO[1]),
        "tags": {"title": "Morceau symphonique, Op. 88", "artist": "Alexandre Guilmant", "genre": "Classical"},
        "patterns": [muster_p, muster_k],
        "channels": [{"name": n, "enabled": True, "clips": [{"pattern": n, "start": 0, "repeat": 1}],
                      "gain": GUILMANT_GAIN_DB + (GUILMANT_POSAUNE_DB if n == "Trombone" else 0.0)}
                     for n in ("Trombone", "Piano")],
    }


# 34m-10b (S276, GSB2 a, AR1 a–AR3-1 a): Arban, *Fantaisie brillante*, Cornet und Klavier — Daten
# `arban_fantaisie_brillante.py` (Richault 1861; die Stimme klingend, `FORM` mit allen Fin / D.C. / al Coda). Das Cornet
# auf `trumpet` mit der Dynamiktafel je Taste nach AR3-1 a: der Abstand pp–ff je Taste aus der TU-Trompete (Weinzierl
# u. a.; die Iowa-Trompete taugt nicht, mf = ff), ueber fuenf Nachbartasten gemittelt, mf bei 0,61 des Wegs pp -> ff
# wie an der Iowa-Posaune, p und f in der Mitte (Schreiber und Messung
# `docs/modellierung/lippe-rohr/proben/2026-12-15_S276_dynamiktafel_trompete.py`, `…_trompete_dynamik.md`).
STUFEN_TROMPETE = {
    54: {"pp": -25.6, "p": -17.8, "mf": -10.0, "f": -5.0, "ff": 0.0},
    55: {"pp": -24.5, "p": -17.0, "mf": -9.6, "f": -4.8, "ff": 0.0},
    56: {"pp": -24.0, "p": -16.7, "mf": -9.4, "f": -4.7, "ff": 0.0},
    57: {"pp": -22.9, "p": -15.9, "mf": -8.9, "f": -4.5, "ff": 0.0},
    58: {"pp": -22.7, "p": -15.8, "mf": -8.9, "f": -4.4, "ff": 0.0},
    59: {"pp": -22.2, "p": -15.4, "mf": -8.7, "f": -4.3, "ff": 0.0},
    60: {"pp": -22.8, "p": -15.9, "mf": -8.9, "f": -4.5, "ff": 0.0},
    61: {"pp": -24.1, "p": -16.7, "mf": -9.4, "f": -4.7, "ff": 0.0},
    62: {"pp": -24.6, "p": -17.1, "mf": -9.6, "f": -4.8, "ff": 0.0},
    63: {"pp": -26.0, "p": -18.1, "mf": -10.1, "f": -5.1, "ff": 0.0},
    64: {"pp": -26.6, "p": -18.5, "mf": -10.4, "f": -5.2, "ff": 0.0},
    65: {"pp": -26.8, "p": -18.6, "mf": -10.5, "f": -5.2, "ff": 0.0},
    66: {"pp": -26.1, "p": -18.1, "mf": -10.2, "f": -5.1, "ff": 0.0},
    67: {"pp": -25.5, "p": -17.7, "mf": -9.9, "f": -5.0, "ff": 0.0},
    68: {"pp": -25.2, "p": -17.5, "mf": -9.8, "f": -4.9, "ff": 0.0},
    69: {"pp": -24.8, "p": -17.2, "mf": -9.7, "f": -4.8, "ff": 0.0},
    70: {"pp": -24.5, "p": -17.0, "mf": -9.6, "f": -4.8, "ff": 0.0},
    71: {"pp": -24.3, "p": -16.9, "mf": -9.5, "f": -4.7, "ff": 0.0},
    72: {"pp": -24.1, "p": -16.8, "mf": -9.4, "f": -4.7, "ff": 0.0},
    73: {"pp": -23.1, "p": -16.0, "mf": -9.0, "f": -4.5, "ff": 0.0},
    74: {"pp": -23.0, "p": -16.0, "mf": -9.0, "f": -4.5, "ff": 0.0},
    75: {"pp": -22.7, "p": -15.8, "mf": -8.8, "f": -4.4, "ff": 0.0},
    76: {"pp": -22.5, "p": -15.7, "mf": -8.8, "f": -4.4, "ff": 0.0},
    77: {"pp": -21.6, "p": -15.0, "mf": -8.4, "f": -4.2, "ff": 0.0},
    78: {"pp": -20.7, "p": -14.4, "mf": -8.1, "f": -4.0, "ff": 0.0},
    79: {"pp": -18.8, "p": -13.0, "mf": -7.3, "f": -3.7, "ff": 0.0},
    80: {"pp": -17.2, "p": -11.9, "mf": -6.7, "f": -3.3, "ff": 0.0},
    81: {"pp": -15.8, "p": -11.0, "mf": -6.2, "f": -3.1, "ff": 0.0},
    82: {"pp": -15.3, "p": -10.6, "mf": -6.0, "f": -3.0, "ff": 0.0},
}
# Tempo je Teil nach AR2 a (`docs/modellierung/lippe-rohr/recherche/2026-12-15_S276_arban_tempo.md`: die Erstausgabe ohne
# Zahl, die Zahlen nach der Bearbeitung Hunsberger fuer Marsalis, Alfred 2011): notierter Takt, ab dem ♩ gilt
ARBAN_TEMPO = {1: 120, 9: 96, 59: 104, 77: 108, 104: 112, 114: 156, 131: 112, 141: 96, 158: 120}
# *rall.* / *ritard.* (AG6 a): Rampe auf 0,60 (q = 3) ueber so viele gespielte Takte ab dem notierten, danach das Tempo
# des Teils; die Fermate des Schlusstakts als Dauer × 1,28 (AG4 a)
ARBAN_RALL = {23: 1, 66: 2, 75: 2, 102: 2, 126: 1, 130: 1}
ARBAN_SCHLAEGE = 16
# AR4 a (S277): im Stueck beide Tafeln (Trompete AR3-1 a, Klavier DY2 a) und der Akzent des Klaviers mal 0,5, die
# Trompete +12 dB im Kanal. Gerechnet (`docs/modellierung/lippe-rohr/proben/2026-12-15_S277_arban_lautheit.md`): mit
# Kanal 0 dB lag die Trompete im Median 7,7 dB unter dem Klavier; so 4,3 dB darueber (10 %: -4,4), LRA 10,5 LU — die
# Balance des Guilmant nach GL1 a (+3,8 / -3,5)
ARBAN_DYNAMIK = 0.5
ARBAN_TROMPETE_DB = 12.0
# LV1 a (S277): bei 0,5 lag die Spitze ueber zwei Durchlaeufe bei +6,472 dBFS, bei 0,2067 also bei -1,2 dBFS
ARBAN_LAUTSTAERKE = 0.2067
ARBAN_LIMITER = True


def arban_tempo_takt(t):
    return ARBAN_TEMPO[max(k for k in ARBAN_TEMPO if k <= t)]


def arban_demo():
    """Fantaisie brillante, 162 notierte Takte, gespielt nach `FORM` (193 Takte), Trompete und Klavier."""
    daten = arban_fantaisie_brillante
    form = daten.FORM
    bpm = {i: [] for i in range(1, len(form) + 1)}
    for i, t in enumerate(form, start=1):
        tempo = arban_tempo_takt(t)
        if i == 1 or arban_tempo_takt(form[i - 2]) != tempo:
            bpm[i].append((0, tempo))
        if t in ARBAN_RALL:
            bpm[i].append((0, tempo))
            j = i + ARBAN_RALL[t]
            if j in bpm:
                bpm[j] = [(0, tempo * 0.6, 3), (0, arban_tempo_takt(form[j - 1]))] + bpm[j]
    bpm[len(form)].append((0, arban_tempo_takt(form[-1]) / 1.28))
    trompete_takte, klavier_takte, unten = {}, {}, False
    for i, t in enumerate(form, start=1):
        trompete_takte[i] = {**daten.TAKTE[t], "bpm": bpm[i]}
        punkte, unten = klavier_pedal(daten.KLAVIER[t].get("ped", []), unten)
        klavier_takte[i] = {**daten.KLAVIER[t], "takte": daten.TAKTE[t]["takte"], "ped": punkte}
    f = ARBAN_DYNAMIK
    tafel = {t: {z: db * f for z, db in v.items()} for t, v in STUFEN_TROMPETE.items()}
    trompete = Stueck(trompete_takte, Satz(takt=16, auftakt=0, stufen=tafel[70], vorgabe="mf", stimmen={"tb": 1},
                                           stufen_je_taste=tafel, bogen_an="tb"))
    klavier = Stueck(klavier_takte, Satz(takt=16, auftakt=0, stufen={z: db * f for z, db in NOCTURNE_STUFEN.items()},
                                         vorgabe="mf", stimmen={"rh": 1, "rh2": 2, "lh": 3, "lh2": 4},
                                         akzent_db=NOCTURNE_AKZENT_DB * f))
    noten_t, noten_k = trompete.noten(), klavier.noten()
    takte = math.ceil(max(n[0] + n[1] for n in noten_t + noten_k) / (4 * ARBAN_SCHLAEGE))
    muster_t = {"name": "Trumpet", "kind": "instrument", "bars": takte, "instrument": "trumpet", "volume": 0.8,
                "pan": -0.15, "mute": False, "notes": noten_t, "voices": ["Trumpet"], "lanes": spuren(), "lungs": lungen(f)}
    muster_k = {"name": "Piano", "kind": "instrument", "bars": takte, "instrument": "grand_piano", "volume": 0.8,
                "pan": 0.1, "mute": False, "notes": noten_k,
                "voices": ["Right hand", "Right hand 2", "Left hand", "Left hand 2"], "lanes": spuren(klavier.pedal())}
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": ARBAN_TEMPO[1], "beatsPerBar": ARBAN_SCHLAEGE,
        "stepsPerBeat": 4, "swing": 0.0, "volume": ARBAN_LAUTSTAERKE, "limiter": ARBAN_LIMITER,
        "tempo": trompete.tempo(ARBAN_TEMPO[1]),
        "tags": {"title": "Fantaisie brillante", "artist": "Jean-Baptiste Arban", "genre": "Classical"},
        "patterns": [muster_t, muster_k],
        "channels": [{"name": n, "enabled": True, "clips": [{"pattern": n, "start": 0, "repeat": 1}],
                      "gain": ARBAN_TROMPETE_DB if n == "Trumpet" else 0.0}
                     for n in ("Trumpet", "Piano")],
    }


# 34m-10b (S277, GSB4 a, GSB4-1 a, KH1 a, KH2 a): *Kuehreihen der Appenzeller* Nr. 9 mit Hubers Begleitung fuer
# Gitarre und Klavier — Daten `kuehreihen_appenzeller.py` (Bern 1826, wie gedruckt in G-Dur). Alles einen Halbton
# tiefer (GSB4-1 a): Gitarre und Klavier gleichstufig, die Gitarre dazu eine Oktave (sie klingt unter der Schrift); die
# Singstimme Ton fuer Ton auf den Naturton gleicher Nummer des Alphorns in Fis (LR10 a, LR19 a) — das Fa (C5 / Cis5)
# ist der 11., E5 der 13. Naturton; ein Ton ausserhalb bricht den Schreiber ab.
KUEH_NATURTON = {62: 6, 67: 8, 69: 9, 71: 10, 72: 11, 73: 11, 74: 12, 76: 13, 77: 14, 78: 15, 79: 16}
ALPHORN_TASTE = {6: 61, 7: 64, 8: 66, 9: 68, 10: 70, 11: 72, 12: 73, 13: 74, 14: 76, 15: 77, 16: 78}
# Tempo nach KH6 a (S278): ♩ = 76 durchgehend als Annahme — Huber druckt kein Tempo und keinen Wechsel; Tarenne 1813
# (Fassung „von 1750“, Tobler 1903 S. 139) „Andante con moto“; keine Zahl belegt (Recherche S277 / KH4 a, Auftrag 55
# der Werkbank, `docs/modellierung/lippe-rohr/recherche/2026-12-15_S278_kuehreihen_tempo_werkbank.md`). Das Achtel
# bleibt ueber alle Taktarten gleich. Fermate ueber einer Note: Dauer × 1,28
# (AG4 a).
KUEH_TEMPO = 76
KUEH_SCHLAEGE = 16  # Schlaege je Takt des Loops (ein Muster traegt hoechstens 64 Takte; wie Guilmant und Arban)
# Gedruckt ist keine Dynamik: alles mf. Die Tafeln × 0,5 wie GL1 a / AR4 a; fuer das Alphorn ohne gemessene Tafel das
# mf der Trompete (AR3-1 a, Median der Tasten −9,6 dB). KH3 a (S277): Alphorn +12 dB, Gitarre und Klavier 0 dB
# (`docs/modellierung/lippe-rohr/proben/2026-12-15_S277_kuehreihen_lautheit.md`: Alphorn − Begleitung +4,2 / +1,7 /
# +8,3 dB, die Balance von GL1 a und AR4 a; Gitarre − Klavier −0,8 dB).
KUEH_DYNAMIK = 0.5
KUEH_ALPHORN_MF = -9.6
# S293 (34m-10g-3): mit Rechenfassung 4 und +12 dB lag das Alphorn im Median +5,8 dB ueber der Begleitung; +10 dB haelt KH3 a (+3,8)
KUEH_ALPHORN_DB = 10.0
KUEH_GITARRE_DB = 0.0
# LV1 a (S277): bei 0,5 lag die Spitze ueber zwei Durchlaeufe bei −2,350 dBFS, bei 0,5708 also bei −1,2 dBFS; S279
# (34m-10d, Schwankung und Geraeusch am Alphorn, RZ8 a) bei 0,5708 −0,828 dBFS, bei 0,5468 −1,2 dBFS; S284 (6E-1 a, mit
# Atmung, Lippe und Streuung) bei 0,5468 −0,265 dBFS, bei 0,491 also −1,2 dBFS (wie die Fassung mit Atmung aus S283)
# S293 (34m-10g-3, Rechenfassung 4, Alphorn +10 dB) bei 0,491 −1,863 dBFS, bei 0,5299 −1,2 dBFS; S297 (34m-10h-5, gebunden nach
# den Silben, drei Toene berichtigt) bei 0,5299 −2,164 dBFS, bei 0,5921 −1,2 dBFS
KUEH_LAUTSTAERKE = 0.5921
KUEH_LIMITER = True


def kuehreihen_demo():
    """Kuehreihen der Appenzeller, 124 Takte, Alphorn, Gitarre und Klavier."""
    daten = kuehreihen_appenzeller.TAKTE
    takte = {}
    for t, v in daten.items():
        bpm = [(0, KUEH_TEMPO)] if t > 1 and "fermate" in daten[t - 1] else []
        if "fermate" in v:
            bpm.append((v["fermate"], round(KUEH_TEMPO / 1.28, 4)))
        takte[t] = {**v, "bpm": bpm, "dyn": []}
    f = KUEH_DYNAMIK
    alphorn = Stueck(takte, Satz(takt=16, auftakt=0, stufen={"mf": KUEH_ALPHORN_MF * f}, vorgabe="mf",
                                 stimmen={"st": 1}, bogen_an="st"))
    gitarre = Stueck(takte, Satz(takt=16, auftakt=0, stufen={z: db * f for z, db in STUFEN_GITARRE.items()},
                                 vorgabe="mf", stimmen={"git": 1, "git2": 2}))
    klavier = Stueck(takte, Satz(takt=16, auftakt=0, stufen={z: db * f for z, db in NOCTURNE_STUFEN.items()},
                                 vorgabe="mf", stimmen={"rh": 1, "rh2": 2, "lh": 3, "lh2": 4},
                                 akzent_db=NOCTURNE_AKZENT_DB * f))
    noten_a = alphorn.noten()
    for n in noten_a:
        if n[2] not in KUEH_NATURTON:
            raise ValueError(f"Kuehreihen: {n[2]} an Schritt {n[0]} ist kein Naturton des Alphorns")
        n[2] = ALPHORN_TASTE[KUEH_NATURTON[n[2]]]
    noten_g = [[*n[:2], n[2] - 13, *n[3:]] for n in gitarre.noten()]
    noten_k = [[*n[:2], n[2] - 1, *n[3:]] for n in klavier.noten()]
    takte_loop = math.ceil(max(n[0] + n[1] for n in noten_a + noten_g + noten_k) / (4 * KUEH_SCHLAEGE))
    muster = [
        {"name": "Alphorn", "kind": "instrument", "bars": takte_loop, "instrument": "alphorn", "volume": 0.8,
         "pan": 0.0, "mute": False, "notes": noten_a, "voices": ["Alphorn"], "lanes": spuren(), "lungs": lungen(f)},
        {"name": "Guitar", "kind": "instrument", "bars": takte_loop, "instrument": "classical_guitar", "volume": 0.8,
         "pan": -0.25, "mute": False, "notes": noten_g, "voices": ["Guitar", "Guitar 2"], "lanes": spuren()},
        {"name": "Piano", "kind": "instrument", "bars": takte_loop, "instrument": "grand_piano", "volume": 0.8,
         "pan": 0.25, "mute": False, "notes": noten_k,
         "voices": ["Right hand", "Right hand 2", "Left hand", "Left hand 2"], "lanes": spuren()},
    ]
    gain = {"Alphorn": KUEH_ALPHORN_DB, "Guitar": KUEH_GITARRE_DB, "Piano": 0.0}
    return {
        "format": "lumiviz-loop", "version": 14, "bpm": KUEH_TEMPO, "beatsPerBar": KUEH_SCHLAEGE,
        "stepsPerBeat": 4, "swing": 0.0, "volume": KUEH_LAUTSTAERKE, "limiter": KUEH_LIMITER,
        "tempo": alphorn.tempo(KUEH_TEMPO),
        "tags": {"title": "Kuehreihen der Appenzeller", "artist": "Swiss traditional, arr. Ferdinand Huber",
                 "genre": "Folk"},
        "patterns": muster,
        "channels": [{"name": n, "enabled": True, "clips": [{"pattern": n, "start": 0, "repeat": 1}], "gain": gain[n]}
                     for n in ("Alphorn", "Guitar", "Piano")],
    }


LOOPS = {"modelled_instruments/full/impromptu_op86_demo": impromptu_op86_demo,
         "modelled_instruments/full/touchiat_remel_maia_demo": touchiat_remel_maia_demo,
         "modelled_instruments/full/maple_leaf_rag_demo": maple_leaf_rag_demo,
         "modelled_instruments/full/entertainer_demo": entertainer_demo,
         "modelled_instruments/full/capricho_arabe_demo": capricho_arabe_demo,
         "modelled_instruments/full/etude_op10_4_demo": etude_op10_4_demo,
         "modelled_instruments/full/nihavend_pesrev_demo": nihavend_pesrev_demo,
         "modelled_instruments/full/prelude_op28_4_demo": prelude_op28_4_demo,
         "modelled_instruments/full/prelude_op28_15_demo": prelude_op28_15_demo,
         "modelled_instruments/full/nocturne_cis_moll_demo": nocturne_cis_moll_demo,
         "modelled_instruments/full/ballade_op23_demo": ballade_op23_demo,
         "modelled_instruments/full/guilmant_morceau_op88_demo": guilmant_demo,
         "modelled_instruments/full/arban_fantaisie_brillante_demo": arban_demo,
         "modelled_instruments/full/kuehreihen_appenzeller_demo": kuehreihen_demo}


def main():
    for name, bau in LOOPS.items():
        ziel = HIER / (name + ".lvloop")
        ziel.parent.mkdir(parents=True, exist_ok=True)
        daten = bau()
        daten.setdefault("tempo", [])  # die Tempo-Spur immer geschrieben (SPT-6a); ohne `bpm` in den Daten leer
        ziel.write_text(als_text(daten), encoding="utf-8", newline="\n")
    print(len(LOOPS), "ganze(s) Stueck(e)")


if __name__ == "__main__":
    main()
