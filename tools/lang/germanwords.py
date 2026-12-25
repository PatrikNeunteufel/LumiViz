"""Decide whether a text or an identifier is German."""
from __future__ import annotations

import re
from functools import lru_cache
from pathlib import Path

WORD_FILE = Path(__file__).with_name("words_de.txt")

# Shorter words say nothing about the language ("an", "am", "in", "so").
MIN_LENGTH = 3

# Valid German for the spell checker, but used here as names, English technical
# terms or abbreviations. Extend when the audit reports a word wrongly.
NOT_GERMAN = frozenset("""
    analyze autostart bytecount callback catalog center centers codestart color colorpicker colors
    combobox databroker designerhost exitcode filesubtype fileversion frametype hyperterminal
    linkstatus microcontrollers modeling nullmodem pagestyle pingpong poller preset presets
    productversion reportaccent reportlab samplerate sargs shadowings startbyte startup statusbar
    ins tag statusbyte subheaders subparsers textcolor timeoutsafe timet tripple userprofile
    arnoux heric kanada patriks ralfs spezi vith
""".split())

# Up to four letters the spell checker accepts too many abbreviations ("args", "cts",
# "attr"), and it takes some German words for English ("und", "der"). These words
# decide instead of the generated list.
SHORT_LENGTH = 4
SHORT_GERMAN = frozenset("""
    aber akku allg alle alt alte auch auf aufs aus bau baut bei beim bis blau bzw dach dank darf
    das dass dazu dem den denn der des doch drei dumm dünn eben echt ecke eher ein eine eins
    ende eng etwa evtl fach fakt fast fehl feld fest fett form frei früh fünf fuer für fuß ganz
    geht gelb gem gern ggf gibt grau groß grob gut gute habe halb hat hebt hier hin hoch hohe
    ich ihm ihn ihr ihre inkl ins ist jahr jede jene jetzt kalt kann kauf kaum kein klar kurz
    lang laut leer legt lief liest links luft man maß mehr mit nach nahe naht name neu neue
    neun nicht nie nimm noch null nun nur oben oder ohne paar plus pro rand raum rein roh rohe
    rot rote ruft ruhe ruht rund satz sehr seit setz sich sie sind soll spur statt stil such
    tag tage tief tiefe tür typ typs ueb uhr und uns unten viel vier voll vom von vor vorn
    wahl wann war warum was weg wege weil weit wenn wer werk wert wie wir wird wo wort
    zahl zehn zeit ziel zieht zu zug zum zur zwar zwei
""".split()) - frozenset("ende form name null plus pro links war wort man neun fast gem rein "
                         "was alle".split())

# German words of this project that the generated list lacks, because the spell checker takes them
# for English, too, or knows them only in compounds.
PROJECT_GERMAN = frozenset("""
    abstrahl acht anders ansatz arbeit atem aufgabe ausblend baue begleit bild bund bundlos cembalo chor davor
    dekodierer eckrippe erbe ersatz erst farb fein feste fester formel fremd fund galerie geber gilt glatt griffe
    gross haupt hell hoer holz huell kabel kam kamm karte kern kinder klassen kling knick kopf kreis lade lage
    lauf lege leiter lese lies lineal loch maus mindest mischart modell modus mund netz oeffnungs ort orte papp
    pfad quadrate quer quinte rausch richt rohr saat schon schutz schwarz seiten sicht spalt spektrum spiel
    springe stab stahl steg stern stimm stoss streicher takt teil terz thema tonform tonkern traeger ventil
    vierfuss violine wand weiss wieder wort wunsch zellen ziehbar ziffer zupf
""".split())

_WORD = re.compile(r"[A-Za-zÄÖÜäöüß]+")
_CAMEL = re.compile(r"(?<=[a-zäöüß])(?=[A-ZÄÖÜ])|(?<=[A-ZÄÖÜ])(?=[A-ZÄÖÜ][a-zäöüß])")
_UMLAUT = re.compile(r"[äöüß]")
_MNEMONIC = re.compile(r"(?<!&)&(?=[^\W\d_])")      # "Zuletzt gela&den": the key of a menu entry


def split_words(text: str) -> set[str]:
    """Lower-case words of a text; camelCase and snake_case are taken apart."""
    words = set()
    for run in _WORD.findall(text):
        for part in _CAMEL.split(run):
            if len(part) >= MIN_LENGTH:
                words.add(part.lower())
    return words


@lru_cache(maxsize=1)
def german_vocabulary() -> frozenset[str]:
    generated = {w for w in WORD_FILE.read_text("utf-8").split() if len(w) > SHORT_LENGTH}
    return frozenset(generated | SHORT_GERMAN | PROJECT_GERMAN) - NOT_GERMAN


def german_words(text: str) -> set[str]:
    """Words of the text that are German. An umlaut or sharp s is enough on its own."""
    vocabulary = german_vocabulary()
    text = _MNEMONIC.sub("", text)
    return {w for w in split_words(text)
            if (w in vocabulary or _UMLAUT.search(w)) and w not in NOT_GERMAN}


def is_german(text: str) -> bool:
    return bool(german_words(text))
