"""Gibt die ersten Textzeilen der ersten Seite(n) je PDF aus (fuer Autor/Jahr/Titel im Bericht)."""
import subprocess, sys

Q = "C:/Users/patri/source/repos/Visuals_Project/cmake/quellen/lippe-rohr/"
PDFS = [
    (Q + "Stevenson_2009_LipMotionBrass_PhD_Edinburgh.pdf", 1),
    (Q + "Bromage_2007_LipMotionArtificialMouth_PhD_Edinburgh.pdf", 1),
    (Q + "Logie_2012_PlayingCharacteristicsBrass_PhD_Edinburgh.pdf", 1),
    (Q + "Velut_2016_These_ControleRegimesCuivres_tel-01475123.pdf", 2),
    ("ergebnisse/2026-12-07_43_blech_tonbeginn/abrufe/Logie_etal_2010_ISMA_TransientsPlayability_ibew_DV01598.pdf", 1),
    ("ergebnisse/2026-12-07_43_blech_tonbeginn/abrufe/DAFx25_paper_25_AttackClarity.pdf", 1),
]
for pfad, seiten in PDFS:
    out = subprocess.run(["pdftotext", "-f", "1", "-l", str(seiten), pfad, "-"],
                         capture_output=True).stdout.decode("utf-8", "replace")
    zeilen = [z.strip() for z in out.splitlines() if z.strip()][:14]
    print("=====", pfad.rsplit("/", 1)[-1])
    print(" | ".join(zeilen))
