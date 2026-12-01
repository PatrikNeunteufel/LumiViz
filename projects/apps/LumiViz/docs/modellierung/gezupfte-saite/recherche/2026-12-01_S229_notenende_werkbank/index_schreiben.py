"""Schreibt abrufe/INDEX.md fuer die vom Lauf selbst mit curl gelesenen Dateien (Datei, URL, Zeit, Groesse, SHA-256).

Aufruf: python index_schreiben.py <abrufe-ordner>
"""
import hashlib
import os
import sys
from datetime import datetime

URLS = {
    "Laurson_etal_2001_RealisticPlayingGuitar_CMJ25.pdf": "https://aaltodoc.aalto.fi/server/api/core/bitstreams/768dbe9c-526c-414a-b2ce-0742574b8064/content",
    "Laurson_Valimaki_Penttinen_2010_IdiomaticGuitar_DAFx10.pdf": "https://dafx10.iem.at/proceedings/papers/LaursonValimakiPenttinen_DAFx10_P20.pdf",
    "aalto_aguitar.html": "http://legacy.spa.aalto.fi/research/asp/aguitar/",
    "Erkut_etal_2000_ParameterExtractionClassicalGuitar_AES108.pdf": "http://lib.tkk.fi/Diss/2002/isbn9512261901/article5.pdf (kein PDF: HTML-Seite geliefert)",
    "zenodo_38949.json": "https://zenodo.org/api/records/38949",
    "Pakarinen_2005_FlageoletTones_EUSIPCO.pdf": "https://zenodo.org/api/records/38949/files/cr1264.pdf/content",
    "BHS_oJ_HarpsichordBuilding_Voicing.pdf": "https://www.harpsichord.org.uk/wp-content/uploads/2015/04/voicing.pdf",
    "zhi_damper_felt.html": "https://zhi.net/cloth-and-felt/p/damper-felt-dkjzd-kzkp7",
    "lautenwerk_sorli_maintaining.html": "http://www.lautenwerk.com/maintaining_sorli_harpsichords.htm",
    "hal_chadefaux_suche.json": "https://api.archives-ouvertes.fr/search/?q=authLastName_s:Chadefaux&fl=title_s,uri_s,files_s,docType_s,producedDateY_i&rows=40&wt=json",
    "Chadefaux_2012_InteractionMusicienHarpe_These.pdf": "https://theses.hal.science/tel-00828314/file/These_DChadefaux.pdf",
    "Zollner_2020_PhysicsElectricGuitar_Kap7-7-5_FingerHandCapoDamping.pdf": "https://gitec-forum-eng.de/wp-content/uploads/2019/08/poteg-7-7-5-finger-hand-capo-damping.pdf",
    "musicmark_harp_b4.html": "https://www.musicmark.org.uk/a-common-approach/harp/area-b/pos-4/b4/",
    "composingforharp_muffling.pdf": "https://composingforharp.com/wp-content/uploads/2014/09/muffling.pdf",
    "hugill_harp_techniques.html": "https://andrewhugill.com/manuals/harps/techniques.html",
    "Bilbao_etal_2024_RealTimeGuitarSynthesis_DAFx24.pdf": "https://dafx.de/paper-archive/2024/papers/DAFx24_paper_50.pdf",
    "Bilbao_Torin_2014_StringBarrierFretboard_DAFx14.pdf": "https://www.dafx14.fau.de/papers/dafx14_stefan_bilbao_numerical_simulation_of_s.pdf",
    "vcsl_tree.json": "https://api.github.com/repos/sgossner/VCSL/git/trees/master?recursive=1",
    "lutelist_msg42044.html": "https://www.mail-archive.com/lute@cs.dartmouth.edu/msg42044.html",
    "lutelist_msg42045.html": "https://www.mail-archive.com/lute@cs.dartmouth.edu/msg42045.html",
}

ordner = sys.argv[1]
zeilen = ["# Abrufe des Laufs 2026-11-30_37_notenende_abdaempfen", "",
          "Vom Lauf selbst mit `curl` gelesen (Abrufzeit = Dateizeit, lokal).", "",
          "| Datei | URL | Abrufzeit | Bytes | SHA-256 |", "|---|---|---|---|---|"]
for name, url in URLS.items():
    pfad = os.path.join(ordner, name)
    if not os.path.exists(pfad):
        zeilen.append(f"| {name} | {url} | – | fehlt | – |")
        continue
    daten = open(pfad, "rb").read()
    zeit = datetime.fromtimestamp(os.path.getmtime(pfad)).strftime("%Y-%m-%d %H:%M")
    zeilen.append(f"| `{name}` | {url} | {zeit} | {len(daten)} | `{hashlib.sha256(daten).hexdigest()}` |")
open(os.path.join(ordner, "INDEX.md"), "w", encoding="utf-8").write("\n".join(zeilen) + "\n")
print("\n".join(zeilen))
