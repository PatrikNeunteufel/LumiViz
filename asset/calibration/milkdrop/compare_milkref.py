# -*- coding: utf-8 -*-
"""Diff-Harness MilkDrop: MilkdropRef (Original-Kern) vs. MilkdropStandalone.

Aufgabe 1 des Kalibrier-Plans (`docs/visuals/Kalibrier_Plan_Mitgelieferte_Presets.md`).
Gegenstueck zu `compare_avsref.py` fuer den MilkDrop-Zweig.

Warum ein eigenes Werkzeug — zwei Fehler machten alle bisherigen Stapelzahlen
zu blossen Richtwerten:

1. **Ein Prozess je Preset.** `--auto <ordner>` rendert alle Presets in EINEM
   Prozess, und MilkDrop-Presets erben das Bild des Vorgaengers (Original-
   Verhalten, kein Fehler). Im Stapel zeigte `Helix` ein Herz aus dem
   alphabetisch davor laufenden `Dancing Hearts` (Befund Patrik, S73). Dieses
   Werkzeug startet **beide** Seiten je Preset neu.
2. **Mehrere Frame-Marken.** MilkDrop ist ein Rueckkopplungssystem: eine
   winzige Abweichung in Frame 3 kann bis Frame 120 ein voellig anderes
   Standbild ergeben, obwohl beide Seiten das Preset korrekt zeigen. Ein
   Einzelframe vermischt echten Fehler und Phasenversatz. Gemessen wird
   deshalb bei 10/30/120 (`--frames`); frueh wiegt schwerer.

`compare_ref.py` bleibt daneben bestehen — es wertet Screenshots eines
Triage-Laufs aus und rendert selbst nichts.

Aufruf:
  python compare_milkref.py                          # die 19 mitgelieferten
  python compare_milkref.py pfad/preset.milk ...     # einzelne Presets
  python compare_milkref.py --presets DIR            # ganzer Ordner
  python compare_milkref.py --frames 10,30,120 --size 640x480 --out DIR
  python compare_milkref.py --formate aspekt,monitor   # Formate nebeneinander (S81)

Hinweise:
- Die Referenz braucht die MilkDrop-Ordnerstruktur (`<wurzel>/data/include.fx`
  neben `<wurzel>/presets/`, Werkzeug-Wegleitung 2.5). Dieses Skript baut sie
  im Ausgabeverzeichnis selbst auf.
- Die Standalones rendern im GUI-Thread — Fenster blitzen auf und muessen
  stehen bleiben (Wegleitung 2.6).
- `--audio-datei` ist gesperrt: die Referenz erzeugt ihr Audio selbst
  (Wegleitung 2.7). Mehr Dynamik gibt es ueber `--audio-muster musik`.
- **Pixelgleichheit ist hier nicht zu haben** (D3D9 gegen GL, und der
  Original-Kern taktet an der WANDUHR). Das Urteil faellt an der Montage; die
  Zahlen ordnen ein.
"""
import argparse
import json
import time
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

for _stream in (sys.stdout, sys.stderr):
    if hasattr(_stream, "reconfigure"):
        _stream.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).parent
REPO = (ROOT / "../../..").resolve()
# Gemeinsame Bausteine (S81): Start ohne Konsolenfenster, Formate
sys.path.insert(0, str(ROOT.parent))
import measurement_run  # noqa: E402
LUMI_EXE = (REPO / "out/build/windows-ninja-release-clang/exec/"
            "MilkdropStandalone/bin/Release/MilkdropStandalone.exe").resolve()
REF_EXE = (REPO / "tools/MilkdropRef/build/Release/MilkdropRef.exe").resolve()
ASSET = (REPO / "asset/Milkdrop3").resolve()
DEFAULT_PRESETS = (REPO / "asset/presets/milkdrop").resolve()

# Schwellen. Bewusst grosszuegiger als bei AVS: dort stehen zwei
# Software-Rasterizer nebeneinander, hier D3D9 gegen OpenGL — schon
# Texturfilterung und Rundung trennen die Seiten sichtbar, ohne dass ein
# Port-Fehler vorliegt.
# --zufall-lumiviz (S80): wird von main() gesetzt, run_ref reicht es weiter
ZUFALL_LUMIVIZ = False
# --fortsetzen (S81): vorhandene Bilder mit passender Begleitdatei uebernehmen
FORTSETZEN = False

OK_MAE = 0.08
BEFUND_MAE = 0.15


# „Tot" heisst hier WIRKLICH schwarz, nicht „dunkel". Die erste Fassung nahm
# lumaMax < 0.05 und modalFrac > 0.995 — damit stand `Starfield` mit MAE 0.002
# als BEFUND in der Liste, weil die eine Seite knapp unter und die andere knapp
# ueber der Schwelle lag (S75). Ein Urteil an einer Schwellenkante ist kein
# Urteil. Ein echter „eine Seite zeichnet nicht"-Befund braucht deshalb ZWEI
# Bedingungen: die eine Seite praktisch schwarz UND die andere deutlich hell.
TOT_MAX = 0.02
LEBT_MAX = 0.20
# Anlauf der Referenz (S81): Mittel unter diesem Anteil einer spaeteren,
# hellen Marke — siehe urteil_bilden()
ANLAUF_ANTEIL = 0.10


def ist_tot(m: dict) -> bool:
    """Bild ohne verwertbaren Inhalt — praktisch schwarz."""
    return m["lumaMax"] < TOT_MAX


def kennzahlen(img: np.ndarray) -> dict:
    lum = 0.2126 * img[..., 0] + 0.7152 * img[..., 1] + 0.0722 * img[..., 2]
    quant = (img * 15).astype(np.uint8).reshape(-1, 3)
    _, counts = np.unique(quant, axis=0, return_counts=True)
    return {
        "lumaMean": float(lum.mean()),
        "lumaMax": float(lum.max()),
        "modalFrac": float(counts.max() / quant.shape[0]),
    }


def refwurzel_bauen(ziel: Path) -> Path:
    """`<ziel>/data` + `<ziel>/textures` + `<ziel>/presets` anlegen.

    Der Original-Kern sucht seine Datendatei unter `<presetordner>/../data/`
    und bricht sonst mit `FEHLER: PluginInitialize` ab (Wegleitung 2.5).
    `sprites/` und `textures/` kommen mit, weil MilkdropRef
    `m_szMilkdrop2Path` auf den Grosseltern-Ordner des Presets setzt.
    """
    ziel.mkdir(parents=True, exist_ok=True)
    for teil in ("data", "textures", "sprites"):
        quelle = ASSET / teil
        if quelle.is_dir() and not (ziel / teil).exists():
            shutil.copytree(quelle, ziel / teil)
    presets = ziel / "presets"
    presets.mkdir(exist_ok=True)
    return presets


# --- Grafikkarte und Shader-Stufen (S81) -------------------------------------------------
# Referenz und Pruefling laufen auf DERSELBEN Karte; jeder Start prueft das an
# seiner Log-Zeile. Erwartet wird die Kennung aus measurement_run.KARTEN — Vorgabe
# 4090 (Eintrag dauerhaft gesetzt), `--karte 610m` stellt beide Exes fuer den
# Lauf um. Die Sonden starten die Referenz ueber ref_starten() und sind damit
# ebenfalls abgesichert.
ERWARTETE_KARTE = measurement_run.KARTEN["4090"][0]
MD2_PS = {0: "keine", 2: "ps_2_0", 3: "ps_2_x", 4: "ps_3_0", 5: "ps_4_0"}
KARTEN_GESEHEN: dict[str, set] = {}   # Werkzeug -> gesehene Adapter (Bericht)
LETZTE_REF_SHADER: dict | None = None  # Shader-Befund des letzten Referenzlaufs
LETZTER_REF_ADAPTER = ""
# Karten, die ps_3_0 zusammen mit vs_1_1 still NICHT zeichnen (der Kern
# kompiliert Vertex-Shader immer als vs_1_1, plugin.cpp:3350). Die Stufen
# selbst sehen dort unauffaellig aus (Karte ps_3_0, Shader uebersetzt) — nur
# das Bild bleibt schwarz. Belegt S81: Radeon 610M (Helix, Beauty,
# Starfield-edit), die 4090 zeichnet sie.
PS3_MIT_VS11_SCHWARZ = ("610M",)


class KartenFehler(RuntimeError):
    """Ein Werkzeug lief auf der falschen Karte — der ganze Lauf ist ungueltig."""


def karte_pruefen(wer: str, adapter: str | None) -> None:
    if adapter is None:
        raise KartenFehler(f"{wer}: keine Adapter-Zeile im Log — Karte unbekannt")
    KARTEN_GESEHEN.setdefault(wer, set()).add(adapter.strip())
    if ERWARTETE_KARTE not in adapter:
        raise KartenFehler(
            f"{wer} lief auf '{adapter.strip()}', erwartet '{ERWARTETE_KARTE}' "
            "— GPU-Eintrag (UserGpuPreferences) pruefen; Store-Python?")


def ref_starten(argumente: list, **kw) -> subprocess.CompletedProcess:
    """MilkdropRef starten (ohne Konsole) und die Karte pruefen. Einzige
    Startstelle der Referenz — der Harness und die Sonden nutzen sie."""
    measurement_run.pruefe_python()
    kw.setdefault("capture_output", True)
    kw.setdefault("text", True)
    kw.setdefault("encoding", "utf-8")
    kw.setdefault("errors", "replace")
    proc = measurement_run.run([str(REF_EXE)] + [str(a) for a in argumente], **kw)
    m = re.search(r"\[MilkdropRef\] Adapter: (.*)", proc.stdout or "")
    karte_pruefen("MilkdropRef", m.group(1) if m else None)
    global LETZTER_REF_ADAPTER
    LETZTER_REF_ADAPTER = m.group(1).strip()
    return proc


def shader_lesen(stdout: str) -> dict | None:
    """„Shader: karte K, max M, Preset warp W comp C, warp ok comp ok" →
    Stufen und Befund. `problem` ist gesetzt, wenn das Preset mehr verlangt,
    als der Kern nutzt oder die Karte kann, oder ein Shader fehlt — dann
    zeichnet die Referenz nicht das Original, und es gibt kein Urteil."""
    m = re.search(r"Shader: karte (\d+), max (\d+), Preset warp (\d+) comp (\d+), "
                  r"warp (\w+) comp (\w+)", stdout or "")
    if not m:
        return None
    karte, mx, warp, comp = (int(m.group(i)) for i in range(1, 5))
    problem = []
    if max(warp, comp) > mx:
        problem.append(f"Preset {MD2_PS.get(max(warp, comp))} > genutzt {MD2_PS.get(mx)}")
    if mx > karte:
        problem.append(f"genutzt {MD2_PS.get(mx)} > Karte {MD2_PS.get(karte)}")
    for teil, ok in (("warp", m.group(5)), ("comp", m.group(6))):
        if ok != "ok" and ((warp if teil == "warp" else comp) > 0):
            problem.append(f"{teil}-Shader fehlt")
    if max(warp, comp) >= 4 and any(k in LETZTER_REF_ADAPTER for k in PS3_MIT_VS11_SCHWARZ):
        problem.append(f"ps_3_0 mit vs_1_1 zeichnet auf '{LETZTER_REF_ADAPTER}' nicht "
                       "(--karte 4090)")
    return {"karte": karte, "max": mx, "warp": warp, "comp": comp,
            "text": f"w{warp}/c{comp} ≤{mx} (Karte {karte})",
            "problem": "; ".join(problem)}


def run_ref(milk: Path, frames: int, size: str, out: Path, refroot: Path,
            muster: str, silence: bool, timeout: int,
            seed: int = 0) -> Path:
    """MilkdropRef rendern (eigener Prozess); liefert den BMP-Pfad."""
    ziel_presets = refwurzel_bauen(refroot)
    kopie = ziel_presets / milk.name
    if not kopie.exists() or kopie.stat().st_mtime < milk.stat().st_mtime:
        shutil.copy2(milk, kopie)
    extra = ["--audio-muster", muster] if muster != "klassisch" else []
    if silence:
        extra.append("--silence")
    extra += ["--saat", hex(seed)]
    # S80: gleicher Zufall wie LumiViz (Rausch-Texturen, rand_preset/rot_*,
    # EEL-rand-Strom ab Prozessstart) — sonst misst der Vergleich den Wuerfel
    if ZUFALL_LUMIVIZ:
        extra.append("--zufall-lumiviz")
    out.mkdir(parents=True, exist_ok=True)
    global LETZTE_REF_SHADER
    bmp = out / f"{milk.stem}_ref.bmp"
    begleit = out / f"{milk.stem}_ref.json"
    # --fortsetzen (S81): schon gerenderte Marke uebernehmen — aber nur, wenn
    # ihre Begleitdatei dieselbe Karte nennt (sonst waere es ein Kartenmix)
    if FORTSETZEN and bmp.exists() and begleit.exists():
        info = json.loads(begleit.read_text(encoding="utf-8"))
        if ERWARTETE_KARTE in info.get("adapter", ""):
            KARTEN_GESEHEN.setdefault("MilkdropRef", set()).add(info["adapter"])
            LETZTE_REF_SHADER = info.get("shader")
            puffer = tuple(info["puffer"]) if info.get("puffer") else None
            return bmp, info.get("stumm", False), puffer
    proc = ref_starten(
        [kopie, "--frames", frames, "--size", size, "--out", out] + extra,
        timeout=timeout)
    LETZTE_REF_SHADER = shader_lesen(proc.stdout)
    if not bmp.exists():
        raise RuntimeError(f"MilkdropRef rc={proc.returncode}, BMP fehlt\n"
                           f"{proc.stdout}{proc.stderr}")
    # Regel 8: die Referenz ist selbst ein Messgeraet. Konnte sie das Preset
    # nicht laden, faellt der Kern in seinen Preset-Browser und zeichnet ein
    # Verzeichnis-Overlay — jede Zahl dagegen waere Unsinn (Befund S75).
    stumm = "PRESET-NICHT-GELADEN" in (proc.stdout or "")
    # Puffergroesse der Referenz mitlesen. Weicht sie von unserer ab, ergibt
    # DERSELBE Seed verschiedene Startbilder — und weil MilkDrop rueckkoppelt,
    # zieht sich das durch alle Frames: ein Scheinbefund ueber jedes Preset
    # (Frage Patrik, S75). Der Aufrufer bricht dann den Saat-Vergleich ab.
    puffer = None
    m = re.search(r"Feedback-Puffer: (\d+)x(\d+)", proc.stdout or "")
    if m:
        puffer = (int(m.group(1)), int(m.group(2)))
    # Begleitdatei fuer --fortsetzen: was sonst nur im Log stand
    begleit.write_text(json.dumps({
        "adapter": LETZTER_REF_ADAPTER, "shader": LETZTE_REF_SHADER,
        "stumm": stumm, "puffer": list(puffer) if puffer else None}),
        encoding="utf-8")
    return bmp, stumm, puffer


def run_lumi(milk: Path, frames: int, size: str, out: Path, muster: str,
             silence: bool, timeout: int, seed: int = 0) -> Path:
    """MilkdropStandalone rendern (eigener Prozess); liefert den PNG-Pfad.

    `seed` steuert die Kaltstart-Saat — DERSELBE Wert geht an `MilkdropRef
    --saat`, damit beide Seiten im selben Startzustand beginnen. 0 = saatlos,
    also der Kaltstart des Originals (das nullt den Puffer im ersten Frame
    ausdruecklich, `milkdropfs.cpp`).
    """
    env = dict(os.environ)
    env["QT_ENABLE_HIGHDPI_SCALING"] = "0"  # logische == physische Pixel
    saat_args = []
    if seed == 0:
        env["LUMIVIZ_MILKDROP_NOSEED"] = "1"
    else:
        # ACHTUNG: der Standalone setzt `LUMIVIZ_MILKDROP_NOSEED` SELBST,
        # solange `--seed` fehlt (main.cpp: saatlos ist sein Vertrag seit S64).
        # Eine Env-Variable allein bleibt deshalb wirkungslos — erst das Flag
        # schaltet die Saat frei, den Startwert waehlt dann die Variable.
        # (S75: ohne das Flag waren drei „verschiedene" Seeds bit-identisch.)
        env.pop("LUMIVIZ_MILKDROP_NOSEED", None)
        env["LUMIVIZ_MILKDROP_SEED"] = hex(seed)
        saat_args = ["--seed"]
    extra = ["--audio-muster", muster] if muster != "klassisch" else []
    if silence:
        extra.append("--silence")
    out.mkdir(parents=True, exist_ok=True)
    png = out / f"{milk.stem}_auto.png"
    begleit = out / f"{milk.stem}_auto.json"
    if FORTSETZEN and png.exists() and begleit.exists():
        info = json.loads(begleit.read_text(encoding="utf-8"))
        if ERWARTETE_KARTE in info.get("renderer", ""):
            KARTEN_GESEHEN.setdefault("MilkdropStandalone", set()).add(info["renderer"])
            return png
    # --fps-grenze 60 (S81): der Pruefling ist sonst an den 240-Hz-Schirm
    # gekoppelt — viermal mehr Last ohne Nutzen; das Bild haengt nur an der
    # Bildnummer. Die Referenz taktet ohnehin auf 60 (max_fps_w).
    proc = measurement_run.run(
        [str(LUMI_EXE), str(milk), "--auto", "--frames", str(frames),
         "--size", size, "--out", str(out), "--fps-grenze", "60"]
        + extra + saat_args,
        capture_output=True, text=True, encoding="utf-8", errors="replace",
        timeout=timeout, env=env)
    # Gleiche Karte wie die Referenz (S81): „GL initialisiert: <Version> | <Renderer>"
    m = re.search(r"GL initialisiert: .*\| (.*)", proc.stdout or "")
    karte_pruefen("MilkdropStandalone", m.group(1) if m else None)
    if not png.exists():
        raise RuntimeError(f"MilkdropStandalone rc={proc.returncode}, PNG fehlt\n"
                           f"{proc.stdout}{proc.stderr}")
    begleit.write_text(json.dumps({"renderer": m.group(1).strip()}), encoding="utf-8")
    return png


def load_rgb(path: Path) -> np.ndarray:
    return np.asarray(Image.open(path).convert("RGB"), dtype=np.float64) / 255.0


def montage(ref: np.ndarray, lumi: np.ndarray, out_png: Path) -> None:
    """ref | lumiviz | absdiff (Diff 4x verstaerkt)."""
    diff = np.clip(np.abs(ref - lumi) * 4.0, 0.0, 1.0)
    gap = np.ones((ref.shape[0], 4, 3)) * 0.5
    Image.fromarray(
        (np.concatenate([ref, gap, lumi, gap, diff], axis=1) * 255)
        .astype(np.uint8)).save(out_png)


def urteil_bilden(marken: list[dict]) -> tuple[str, str]:
    """Urteil je Preset aus den Frame-Marken. Liefert (Urteil, Begruendung).

    Die FRUEHESTE Marke wiegt am schwersten: dort ist der Phasenversatz noch
    klein, ein echter Fehler aber schon da (Kalibrier-Plan 0.2).
    """
    if not marken:
        return "FEHLER", "keine Marke gemessen"
    frueh = marken[0]
    # Die Referenz konnte das Preset nicht laden -> es gibt nichts zu messen.
    if any(m["ref_stumm"] for m in marken):
        return "REF-STUMM", ("MilkdropRef hat das Preset nicht geladen — "
                             "kein Referenzbild, kein Urteil")
    # S81: verlangt das Preset mehr Shader-Stufe, als der Kern nutzt oder die
    # Karte kann (oder fehlt ein Shader), zeichnet die Referenz nicht das
    # Original — Helix & Co. blieben so auf der 610M schwarz
    for m in marken:
        sh = m.get("ref_shader")
        if sh and sh["problem"]:
            return "REF-SHADER", f"Referenz-Shader: {sh['problem']} — kein Urteil"
    # Zeigt KEINE Seite etwas, prueft die Probe nichts. Das ist ausdruecklich
    # kein Bestehen: ein untauglicher Pruefstand sieht aus wie ein gruener.
    if all(m["tot_ref"] and m["tot_lumi"] for m in marken):
        return "BEIDE-STUMM", ("beide Seiten zeichnen nichts — kein Urteil "
                               "moeglich, Preset oder Anregung pruefen")
    # Eine Seite tot, die andere nicht — das ist immer ein Befund, unabhaengig
    # von der Metrik: ein schwarzes gegen ein gezeichnetes Bild kann eine
    # kleine MAE haben (Regel 5 der Kalibrier-Regeln).
    # ANLAUF: der Original-Kern braucht Frames, bis ueberhaupt etwas im Bild
    # steht — bei `Starfield` ist er in Frame 10 noch schwarz und liefert ab
    # Frame 30 MAE 0.005. Eine Marke, in der die Referenz noch gar nicht
    # zeichnet, ist keine Messung, sondern ihre Warmlaufphase; sie als Befund
    # zu fuehren, macht aus dem Prueflauf eine Liste von Scheinfunden (S75:
    # 0/19 OK im ersten Durchgang). Verworfen wird nur, wenn eine SPAETERE
    # Marke zeigt, dass die Referenz danach zeichnet — bleibt sie durchgehend
    # stumm, ist der Unterschied echt.
    # S81 geschaerft: nicht nur „tot" (lumaMax < TOT_MAX) zaehlt als Anlauf,
    # sondern auch FAST schwarz — `Playaround` 4:3 f10: mean 0,0000, max
    # 0,023, knapp ueber TOT_MAX, danach mean 0,33. Anlauf heisst: die
    # Referenz ist hier nicht hell UND ihr Mittel liegt unter ANLAUF_ANTEIL
    # einer SPAETEREN hellen Marke. Twisted (f10 30 % von f30) und Rock The
    # House (42 %) zeichnen dagegen schon — dort bleibt die Marke Messung.
    ausgewertet = []
    for i, m in enumerate(marken):
        if not m["hell_ref"] and any(
                x["hell_ref"] and m["ref_mean"] < ANLAUF_ANTEIL * x["ref_mean"]
                for x in marken[i + 1:]):
            continue  # Anlauf der Referenz
        ausgewertet.append(m)
    if not ausgewertet:
        return "PRUEFEN", "nur Anlaufphase gemessen — spaeter messen"
    verworfen = len(marken) - len(ausgewertet)
    anlauf = (f" (Frame {marken[0]['frames']} verworfen: Anlauf der Referenz)"
              if verworfen else "")
    marken, frueh = ausgewertet, ausgewertet[0]

    for m in marken:
        if m["tot_ref"] and m["hell_lumi"]:
            return "BEFUND", (f"bei Frame {m['frames']} zeichnet die Referenz "
                              f"nicht, wir schon{anlauf}")
        if m["tot_lumi"] and m["hell_ref"]:
            return "BEFUND", (f"bei Frame {m['frames']} zeichnet LumiViz "
                              f"nicht, die Referenz schon{anlauf}")
    if frueh["mae"] > BEFUND_MAE:
        return "BEFUND", (f"schon Frame {frueh['frames']}: "
                          f"MAE {frueh['mae']:.3f}{anlauf}")
    if all(m["mae"] <= OK_MAE for m in marken):
        return "OK", anlauf.strip()
    if frueh["mae"] <= OK_MAE:
        return "PRUEFEN", (f"Frame {frueh['frames']} gruen "
                           f"({frueh['mae']:.3f}), spaeter nicht — "
                           f"Phasenversatz oder echter Fehler, Montage ansehen"
                           f"{anlauf}")
    return "PRUEFEN", f"Frame {frueh['frames']}: MAE {frueh['mae']:.3f}{anlauf}"


def streuung(bilder: dict, saaten: list, marken: list, idx: int) -> float:
    """Wie stark aendert sich EINE Seite, wenn nur der Startwert wechselt.

    @param idx  0 = Referenz, 1 = LumiViz.
    """
    werte = []
    for n in marken:
        vorhanden = [bilder[(s, n)][idx] for s in saaten if (s, n) in bilder]
        for a, b in zip(vorhanden, vorhanden[1:]):
            werte.append(float(np.abs(a - b).mean()))
    return max(werte) if werte else 0.0


def gesamturteil(je_saat: dict, bilder: dict, saaten: list,
                 marken: list) -> tuple:
    """Fasst die Seed-Laeufe zusammen — inkl. der Frage nach Startabhaengigkeit.

    Der Kern der Seed-Reihe (Vorgabe Patrik, S75): ein einzelner Startwert
    beantwortet nur „stimmen die Bilder bei diesem einen Rauschmuster". Erst
    mehrere zeigen, **ob das Preset ueberhaupt ein stabiles Bild hat**. Streut
    eine Seite ueber die Startwerte staerker, als die beiden Renderer
    voneinander abweichen, misst man Startzustand statt Renderpfad — dann ist
    das Preset schlicht nicht pixelvergleichbar (die Dunkelklasse aus S67,
    hier gemessen statt vermutet).
    """
    if not je_saat:
        return "FEHLER", "nichts gemessen"
    urteile = [je_saat[s][0] for s in saaten if s in je_saat]

    if len(saaten) > 1:
        str_ref = streuung(bilder, saaten, marken, 0)
        str_lumi = streuung(bilder, saaten, marken, 1)
        unterschied = max(
            (w["mae"] for s in je_saat for w in je_saat[s][2]), default=0.0)
        if max(str_ref, str_lumi) > max(unterschied, OK_MAE):
            return "STARTABHAENGIG", (
                f"Streuung ueber die Startwerte (Ref {str_ref:.3f} / "
                f"LumiViz {str_lumi:.3f}) uebertrifft den Unterschied der "
                f"Renderer ({unterschied:.3f}) — kein Treue-Urteil moeglich")

    # Sonst das schlechteste Einzelurteil, mit dem Startwert, der es ausloest.
    rang = ["FEHLER", "REF-STUMM", "REF-SHADER", "BEFUND", "PRUEFEN",
            "BEIDE-STUMM", "OK"]
    schlecht = min(urteile, key=lambda u: rang.index(u) if u in rang else 0)
    for s in saaten:
        if s in je_saat and je_saat[s][0] == schlecht:
            grund = je_saat[s][1]
            zusatz = f" [Saat 0x{s:X}]" if len(saaten) > 1 else ""
            return schlecht, (grund + zusatz if grund else zusatz.strip())
    return schlecht, ""


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("presets", nargs="*", type=Path)
    ap.add_argument("--presets", dest="preset_dir", type=Path, default=None,
                    help="ganzen Ordner vergleichen (Vorgabe: die 19 "
                         "mitgelieferten aus asset/presets/milkdrop)")
    ap.add_argument("--frames", default="10,30,120",
                    help="Frame-Marken je Preset (Komma). Frueh wiegt schwerer: "
                         "dort ist der Phasenversatz noch klein")
    ap.add_argument("--size", default="640x480")
    ap.add_argument("--formate", default=None,
                    help="S81: denselben Vergleich in mehreren Formaten, dazu "
                         "formate.md mit Format-Urteil (FORMATABHAENGIG). "
                         "Bausteine, Komma: aspekt (1:1, 4:3, 16:9, 3,4:1, "
                         "3:4 hoch bei ~gleicher Pixelzahl), monitor (physische "
                         "Groesse des Monitors aus LUMIVIZ_REF_BILDSCHIRM), "
                         "monitor:DISPLAYn, WxH. Ersetzt --size")
    ap.add_argument("--audio-muster", default="klassisch",
                    choices=["klassisch", "musik"],
                    help="synthetisches Signal; beide Seiten binden dieselbe "
                         "SynthAudio.hpp ein, der Vergleich bleibt gueltig")
    ap.add_argument("--silence", action="store_true",
                    help="Null-Signal (Hunger-Test: was zeichnet ein Preset "
                         "ohne Ton)")
    # S81: MilkdropRef speist die Saat jetzt VOR dem ersten Warp ein (vorher
    # einen Frame zu spaet); gesaete Laeufe sind damit vergleichbar. Vorbehalt:
    # die Anzeige der Referenz tastet ihren Puffer um 1 px gestreckt und
    # bilinear ab — scharfes Saat-Rauschen erscheint dort weichgezeichnet
    # (Saat-Sonde: MAE ~0,2 bei identischem Puffer). Fruehe Marken gesaeter
    # Laeufe deshalb an der Montage beurteilen.
    ap.add_argument("--saaten", default="0,0x5EED63",
                    help="Startwerte des Feedback-Puffers (Komma), auf BEIDEN "
                         "Seiten gesetzt. 0 = saatlos (Kaltstart des "
                         "Originals), 0x5EED63 = App-Vorgabe. Mehr Werte "
                         "zeigen, ob ein Preset ueberhaupt ein "
                         "startzustands-unabhaengiges Bild hat")
    ap.add_argument("--timeout", type=int, default=180, help="Sekunden je Lauf")
    ap.add_argument("--zufall-lumiviz", action="store_true",
                    help="Referenz wuerfelt wie LumiViz (MilkdropRef --zufall-lumiviz, "
                         "S80): Rausch-Texturen, rand_preset/rot_*, EEL-rand ab "
                         "Prozessstart. Macht Presets mit Zufall erst vergleichbar")
    ap.add_argument("--out", type=Path, default=REPO / "out/milkref_compare")
    ap.add_argument("--fortsetzen", action="store_true",
                    help="S81: abgebrochenen Lauf mit derselben --out fortsetzen — "
                         "Marken, deren Bilder samt Begleitdatei (gleiche Karte) "
                         "schon da sind, werden uebernommen statt neu gerendert")
    ap.add_argument("--karte", default="4090", choices=sorted(measurement_run.KARTEN),
                    help="S81: Grafikkarte fuer Referenz UND Pruefling (beide "
                         "gleich). 4090 = Vorgabe; 610m bei Bedarf — der Lauf "
                         "stellt beide Exes um und danach zurueck. Auf der 610M "
                         "zeichnet der Kern ps_3_0-Presets nicht (REF-SHADER "
                         "bzw. schwarz)")
    ap.add_argument("--kerne", default="alle", choices=measurement_run.KERNE_WAHL,
                    help="S82: Referenz UND Pruefling auf einen CCD beschraenken "
                         "(Affinitaet, von den Werkzeugen geerbt). ccd2 = den "
                         "kuehlen CCD nutzen — Windows legt die Last sonst auf "
                         "die Vorzugskerne von CCD1. Vorgabe: alle")
    args = ap.parse_args()
    global ZUFALL_LUMIVIZ, FORTSETZEN
    ZUFALL_LUMIVIZ = args.zufall_lumiviz
    FORTSETZEN = args.fortsetzen

    for exe, name in ((REF_EXE, "MilkdropRef (tools/MilkdropRef, -A Win32)"),
                      (LUMI_EXE, "MilkdropStandalone (build-ninja-release-clang)")):
        if not exe.exists():
            print(f"FEHLER: {name} fehlt: {exe}")
            return 2

    presets = [p for p in args.presets if p.suffix.lower() == ".milk"]
    for p in args.presets:
        if p.is_dir():
            presets += sorted(p.rglob("*.milk"))
    if not presets:
        quelle = args.preset_dir or DEFAULT_PRESETS
        # rekursiv: die mitgelieferten liegen in einem Sammlungs-Unterordner
        presets = sorted(Path(quelle).rglob("*.milk"))
    if not presets:
        print("FEHLER: keine .milk-Presets gefunden")
        return 2

    marken = [int(f) for f in str(args.frames).split(",") if f.strip()]
    saaten = [int(s, 0) for s in str(args.saaten).split(",") if s.strip()]
    out: Path = args.out.resolve()

    # Karte (S81): beide Exes fuer den Lauf auf dieselbe Karte stellen, danach
    # den vorherigen Eintrag wiederherstellen; jeder Start prueft seinen
    # Adapter. Falsche Karte = ganzer Lauf ungueltig → Abbruch statt Zahlen.
    measurement_run.pruefe_python()
    global ERWARTETE_KARTE
    try:
        out.mkdir(parents=True, exist_ok=True)
        # Je Start eine eigene Datei — nvidia-smi ueberschreibt sonst den Verlauf
        # eines abgebrochenen Laufs, sobald --fortsetzen startet
        protokoll_datei = out / f"gpu_protokoll_{time.strftime('%Y%m%d_%H%M%S')}.csv"
        with measurement_run.karte(args.karte, [REF_EXE, LUMI_EXE]) as kennung, \
                measurement_run.kerne(args.kerne) as kerne_text, \
                measurement_run.wach_halten(), \
                measurement_run.gpu_protokoll(protokoll_datei) as protokoll:
            ERWARTETE_KARTE = kennung
            print(f"Karte: {args.karte} (Referenz und Pruefling) — Kerne: {kerne_text}"
                  + (f" — GPU-Protokoll: {protokoll_datei.name}" if protokoll else ""),
                  flush=True)
            return vergleichen(presets, marken, saaten, args, out)
    except KartenFehler as e:
        print(f"ABBRUCH: {e}", flush=True)
        return 3


def vergleichen(presets: list, marken: list, saaten: list, args, out: Path) -> int:
    """Ein Format (`--size`) oder mehrere (`--formate`) — Rueckgabe = Exit-Code."""
    if not args.formate:
        _, fehler = lauf(presets, args.size, marken, saaten, args, out)
        return 1 if fehler else 0

    # --formate (S81): derselbe Vergleich je Format, danach EIN Bericht, der
    # die Formate nebeneinanderstellt (measurement_run.py erklaert die Reihe)
    try:
        formate = measurement_run.formate_aufloesen(args.formate)
    except ValueError as e:
        print(f"FEHLER: {e}")
        return 2
    ergebnisse = {}
    fehler = 0
    for bez, groesse in formate:
        print(f"\n=== Format {bez} ({groesse})", flush=True)
        zeilen, f = lauf(presets, groesse, marken, saaten, args, out / groesse)
        fehler += f
        ergebnisse[groesse] = {z[0]: z for z in zeilen}
    formatbericht(presets, formate, ergebnisse, saaten, out)
    return 1 if fehler else 0


def fruehe_mae(je_saat: dict, saaten: list) -> float | None:
    """MAE der fruehesten Marke beim ersten Startwert (None = nicht gemessen)."""
    for s in saaten:
        if s in je_saat and je_saat[s][2]:
            return je_saat[s][2][0]["mae"]
    return None


def formatbericht(presets: list, formate: list, ergebnisse: dict, saaten: list,
                  out: Path) -> None:
    """Formate nebeneinander: Urteil + frueheste MAE je Format, dazu das
    Format-Urteil. FORMATABHAENGIG = in mindestens einem Format gruen
    (<= OK_MAE), in einem anderen ein Befund (> BEFUND_MAE) — der Fehler
    haengt an Form oder Groesse, nicht am Preset allein."""
    zeilen_md = []
    abh = 0
    for milk in presets:
        zellen, maes, puffer = [], [], []
        for _bez, groesse in formate:
            z = ergebnisse.get(groesse, {}).get(milk.stem)
            if z is None:
                zellen.append("–")
                continue
            _stem, je_saat, urteil, _grund = z
            mae = fruehe_mae(je_saat, saaten)
            zellen.append(f"{urteil} {mae:.3f}" if mae is not None else urteil)
            if mae is not None and urteil not in ("FEHLER", "REF-STUMM", "REF-SHADER",
                                                  "BEIDE-STUMM"):
                maes.append(mae)
            for s in saaten:
                for w in (je_saat[s][2] if s in je_saat else []):
                    pr = w.get("puffer_ref")
                    if pr and tuple(pr) != tuple(w["puffer_lumi"]):
                        puffer.append(f"{groesse}: Ref-Puffer {pr[0]}x{pr[1]}")
        if len(maes) >= 2 and min(maes) <= OK_MAE and max(maes) > BEFUND_MAE:
            fu, abh = "FORMATABHAENGIG", abh + 1
        elif len(maes) >= 2:
            fu = f"Spanne {max(maes) - min(maes):.3f}"
        else:
            fu = "–"
        hinweis = "; ".join(sorted(set(puffer)))
        zeilen_md.append(f"| {milk.stem} | " + " | ".join(zellen)
                         + f" | {fu} | {hinweis} |")
        print(f"  {fu:16s} {milk.stem}  " + " · ".join(zellen), flush=True)
    bericht = out / "formate.md"
    with bericht.open("w", encoding="utf-8") as f:
        f.write("# MilkdropRef-Vergleich über Formate\n\n")
        f.write("Je Zelle: Urteil des Einzellaufs und MAE der frühesten Marke "
                "(erster Startwert). **FORMATABHAENGIG** = in einem Format grün "
                f"(≤ {OK_MAE}), in einem anderen Befund (> {BEFUND_MAE}): der "
                "Fehler hängt an Form oder Größe. Einzelberichte je Format in "
                "den Unterordnern.\n\n")
        f.write("| Preset | " + " | ".join(f"{b} ({g})" for b, g in formate)
                + " | Format-Urteil | Puffer |\n")
        f.write("|---" * (len(formate) + 3) + "|\n")
        f.write("\n".join(zeilen_md) + "\n")
    print(f"\nFormat-Bericht: {bericht} — {abh} formatabhaengig")


def lauf(presets: list, size: str, marken: list, saaten: list, args,
         out: Path) -> tuple[list, int]:
    """EIN Vergleichslauf in EINEM Format; schreibt report.md.

    @return (zeilen, fehler) — zeilen = [(stem, je_saat, urteil, grund)].
    """
    # Die Referenzwurzel (Kopie von data/textures/sprites) teilen sich alle
    # Formate — sie haengt nicht an der Groesse
    refroot = args.out.resolve() / "_refwurzel"
    (out / "montage").mkdir(parents=True, exist_ok=True)

    zeilen = []
    fehler = 0
    for milk in presets:
        je_saat = {}       # seed -> (urteil, grund, werte)
        bilder = {}        # (seed, marke) -> (ref_img, lumi_img)
        urteil, grund = "FEHLER", ""
        try:
            for seed in saaten:
                werte = []
                for n in marken:
                    ref_bmp, ref_stumm, ref_puffer = run_ref(
                        milk, n, size, out / f"ref_s{seed:x}_f{n}",
                        refroot, args.audio_muster, args.silence,
                        args.timeout, seed)
                    ref_img = load_rgb(ref_bmp)
                    lumi_img = load_rgb(run_lumi(
                        milk, n, size, out / f"lumi_s{seed:x}_f{n}",
                        args.audio_muster, args.silence, args.timeout, seed))
                    if ref_img.shape != lumi_img.shape:
                        raise RuntimeError(
                            f"Groessen ungleich: ref{ref_img.shape} vs "
                            f"lumi{lumi_img.shape} — DPI-Skalierung?")
                    # Saat nur gueltig, wenn BEIDE Feedback-Puffer gleich gross
                    # sind — sonst ergibt derselbe Seed verschiedene
                    # Startbilder und jedes Preset meldet einen Scheinbefund.
                    if seed != 0 and ref_puffer is not None:
                        unser = (lumi_img.shape[1], lumi_img.shape[0])
                        if ref_puffer != unser:
                            raise RuntimeError(
                                f"Feedback-Puffer ungleich: Referenz "
                                f"{ref_puffer[0]}x{ref_puffer[1]} vs "
                                f"{unser[0]}x{unser[1]} — mit Saat nicht "
                                "vergleichbar")
                    kr, kl = kennzahlen(ref_img), kennzahlen(lumi_img)
                    werte.append({
                        "frames": n,
                        "mae": float(np.abs(ref_img - lumi_img).mean()),
                        "d_mean": float(abs(kr["lumaMean"] - kl["lumaMean"])),
                        "tot_ref": ist_tot(kr),
                        "tot_lumi": ist_tot(kl),
                        "hell_ref": kr["lumaMax"] > LEBT_MAX,
                        "hell_lumi": kl["lumaMax"] > LEBT_MAX,
                        "ref_mean": kr["lumaMean"],
                        "ref_stumm": ref_stumm,
                        "ref_shader": LETZTE_REF_SHADER,
                        # S81: der Kern rundet krumme Kanten (734 -> 736);
                        # der Format-Bericht nennt das je Format
                        "puffer_ref": ref_puffer,
                        "puffer_lumi": (lumi_img.shape[1], lumi_img.shape[0]),
                    })
                    bilder[(seed, n)] = (ref_img, lumi_img)
                    montage(ref_img, lumi_img,
                            out / "montage" / f"{milk.stem}_s{seed:x}_f{n}.png")
                je_saat[seed] = urteil_bilden(werte) + (werte,)
            urteil, grund = gesamturteil(je_saat, bilder, saaten, marken)
        except KartenFehler:
            raise  # falsche Karte: nicht je Preset weitermachen, ganzer Lauf ungueltig
        except Exception as e:  # noqa: BLE001 — je Preset weitermachen
            fehler += 1
            urteil, grund = "FEHLER", str(e).splitlines()[0]
        zeilen.append((milk.stem, je_saat, urteil, grund))
        zahlen = " · ".join(
            f"s{seed:x}:" + ",".join(f"{w['mae']:.3f}" for w in je_saat[seed][2])
            for seed in saaten if seed in je_saat)
        print(f"  {urteil:14s} {milk.stem}  {zahlen}"
              f"{'  — ' + grund if grund else ''}")

    report = out / "report.md"
    with report.open("w", encoding="utf-8") as f:
        f.write(f"# MilkdropRef-Vergleich — Marken {marken}, {size}, "
                f"Muster {args.audio_muster}\n\n")
        f.write("Ein Prozess je Preset, Marke und Startwert (Aufgabe 1 des "
                "Kalibrier-Plans). Urteil an der Montage, Zahlen ordnen ein.\n\n")
        f.write("Startwerte: " + ", ".join(f"`0x{s:X}`" for s in saaten)
                + " — auf BEIDEN Seiten gesetzt (`--saat` bzw. "
                  "`LUMIVIZ_MILKDROP_SEED`). `0x0` ist der Kaltstart des "
                  "Originals: der Kern nullt den Feedback-Puffer im ersten "
                  "Frame ausdruecklich.\n\n")
        f.write("`STARTABHAENGIG` heisst: das Bild haengt staerker am "
                "Startzustand als die Renderer voneinander abweichen — dort "
                "ist kein Treue-Urteil zu holen.\n\n")
        # S81: Karte beider Seiten (geprueft) und Shader-Stufen der Referenz
        f.write(f"Karte `{args.karte}` — gesehen: " + "; ".join(
            f"{wer}: {', '.join(sorted(a))}" for wer, a in sorted(KARTEN_GESEHEN.items()))
            + ". Shader-Spalte: Preset-Stufen warp/comp ≤ vom Kern genutzt "
              "(Karte kann) — 2 = ps_2_0, 3 = ps_2_x, 4 = ps_3_0. "
              "`REF-SHADER` = die Referenz zeichnet nicht das Original.\n\n")
        kopf = [f"MAE 0x{s:X} f{n}" for s in saaten for n in marken]
        f.write("| Preset | " + " | ".join(kopf) + " | Shader Ref | Urteil | Anmerkung |\n")
        f.write("|---" * (len(kopf) + 4) + "|\n")
        for stem, je_saat, urteil, grund in zeilen:
            spalten = []
            shader = "–"
            for s in saaten:
                maes = ({w["frames"]: w["mae"] for w in je_saat[s][2]}
                        if s in je_saat else {})
                spalten += [f"{maes[n]:.3f}" if n in maes else "–"
                            for n in marken]
                for w in (je_saat[s][2] if s in je_saat else []):
                    if w.get("ref_shader"):
                        shader = w["ref_shader"]["text"]
            f.write(f"| {stem} | " + " | ".join(spalten)
                    + f" | {shader} | {urteil} | {grund} |\n")
        f.write("\nMontagen (ref | lumiviz | 4x-Diff): `montage/`\n")
    print(f"\nReport: {report}")
    ok = sum(1 for z in zeilen if z[2] == "OK")
    befunde = sum(1 for z in zeilen if z[2] == "BEFUND")
    stumm = sum(1 for z in zeilen if z[2] in ("REF-STUMM", "REF-SHADER", "BEIDE-STUMM"))
    print(f"{ok}/{len(zeilen)} OK, {befunde} Befunde, {stumm} ohne Urteil "
          f"(stumm), {fehler} Fehler")
    return zeilen, fehler


if __name__ == "__main__":
    sys.exit(main())
