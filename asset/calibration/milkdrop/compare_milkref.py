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
RANDOM_LUMIVIZ = False
# --fortsetzen (S81): vorhandene Bilder mit passender Begleitdatei uebernehmen
CONTINUE_RUN = False

OK_MAE = 0.08
FINDING_MAE = 0.15


# „Tot" heisst hier WIRKLICH schwarz, nicht „dunkel". Die erste Fassung nahm
# lumaMax < 0.05 und modalFrac > 0.995 — damit stand `Starfield` mit MAE 0.002
# als BEFUND in der Liste, weil die eine Seite knapp unter und die andere knapp
# ueber der Schwelle lag (S75). Ein Urteil an einer Schwellenkante ist kein
# Urteil. Ein echter „eine Seite zeichnet nicht"-Befund braucht deshalb ZWEI
# Bedingungen: die eine Seite praktisch schwarz UND die andere deutlich hell.
DEAD_MAX = 0.02
ALIVE_MAX = 0.20
# Anlauf der Referenz (S81): Mittel unter diesem Anteil einer spaeteren,
# hellen Marke — siehe urteil_bilden()
START_UP_SHARE = 0.10


def is_dead(m: dict) -> bool:
    """Bild ohne verwertbaren Inhalt — praktisch schwarz."""
    return m["lumaMax"] < DEAD_MAX


def key_figures(img: np.ndarray) -> dict:
    lum = 0.2126 * img[..., 0] + 0.7152 * img[..., 1] + 0.0722 * img[..., 2]
    quant = (img * 15).astype(np.uint8).reshape(-1, 3)
    _, counts = np.unique(quant, axis=0, return_counts=True)
    return {
        "lumaMean": float(lum.mean()),
        "lumaMax": float(lum.max()),
        "modalFrac": float(counts.max() / quant.shape[0]),
    }


def build_ref_root(target_path: Path) -> Path:
    """`<ziel>/data` + `<ziel>/textures` + `<ziel>/presets` anlegen.

    Der Original-Kern sucht seine Datendatei unter `<presetordner>/../data/`
    und bricht sonst mit `FEHLER: PluginInitialize` ab (Wegleitung 2.5).
    `sprites/` und `textures/` kommen mit, weil MilkdropRef
    `m_szMilkdrop2Path` auf den Grosseltern-Ordner des Presets setzt.
    """
    target_path.mkdir(parents=True, exist_ok=True)
    for part in ("data", "textures", "sprites"):
        source = ASSET / part
        if source.is_dir() and not (target_path / part).exists():
            shutil.copytree(source, target_path / part)
    presets = target_path / "presets"
    presets.mkdir(exist_ok=True)
    return presets


# --- Grafikkarte und Shader-Stufen (S81) -------------------------------------------------
# Referenz und Pruefling laufen auf DERSELBEN Karte; jeder Start prueft das an
# seiner Log-Zeile. Erwartet wird die Kennung aus measurement_run.KARTEN — Vorgabe
# 4090 (Eintrag dauerhaft gesetzt), `--karte 610m` stellt beide Exes fuer den
# Lauf um. Die Sonden starten die Referenz ueber ref_starten() und sind damit
# ebenfalls abgesichert.
EXPECTED_CARD = measurement_run.CARDS["4090"][0]
MD2_PS = {0: "keine", 2: "ps_2_0", 3: "ps_2_x", 4: "ps_3_0", 5: "ps_4_0"}
CARDS_SEEN: dict[str, set] = {}   # Werkzeug -> gesehene Adapter (Bericht)
LAST_REF_SHADERS: dict | None = None  # Shader-Befund des letzten Referenzlaufs
LAST_REF_ADAPTER = ""
# Karten, die ps_3_0 zusammen mit vs_1_1 still NICHT zeichnen (der Kern
# kompiliert Vertex-Shader immer als vs_1_1, plugin.cpp:3350). Die Stufen
# selbst sehen dort unauffaellig aus (Karte ps_3_0, Shader uebersetzt) — nur
# das Bild bleibt schwarz. Belegt S81: Radeon 610M (Helix, Beauty,
# Starfield-edit), die 4090 zeichnet sie.
PS3_WITH_VS11_BLACK = ("610M",)


class CardError(RuntimeError):
    """Ein Werkzeug lief auf der falschen Karte — der ganze Lauf ist ungueltig."""


def check_card(who: str, adapter: str | None) -> None:
    if adapter is None:
        raise CardError(f"{who}: keine Adapter-Zeile im Log — Karte unbekannt")
    CARDS_SEEN.setdefault(who, set()).add(adapter.strip())
    if EXPECTED_CARD not in adapter:
        raise CardError(
            f"{who} lief auf '{adapter.strip()}', erwartet '{EXPECTED_CARD}' "
            "— GPU-Eintrag (UserGpuPreferences) pruefen; Store-Python?")


def start_ref(arguments: list, **kw) -> subprocess.CompletedProcess:
    """MilkdropRef starten (ohne Konsole) und die Karte pruefen. Einzige
    Startstelle der Referenz — der Harness und die Sonden nutzen sie."""
    measurement_run.check_python()
    kw.setdefault("capture_output", True)
    kw.setdefault("text", True)
    kw.setdefault("encoding", "utf-8")
    kw.setdefault("errors", "replace")
    proc = measurement_run.run([str(REF_EXE)] + [str(a) for a in arguments], **kw)
    m = re.search(r"\[MilkdropRef\] Adapter: (.*)", proc.stdout or "")
    check_card("MilkdropRef", m.group(1) if m else None)
    global LAST_REF_ADAPTER
    LAST_REF_ADAPTER = m.group(1).strip()
    return proc


def read_shaders(stdout: str) -> dict | None:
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
    for part, ok in (("warp", m.group(5)), ("comp", m.group(6))):
        if ok != "ok" and ((warp if part == "warp" else comp) > 0):
            problem.append(f"{part}-Shader fehlt")
    if max(warp, comp) >= 4 and any(k in LAST_REF_ADAPTER for k in PS3_WITH_VS11_BLACK):
        problem.append(f"ps_3_0 mit vs_1_1 zeichnet auf '{LAST_REF_ADAPTER}' nicht "
                       "(--karte 4090)")
    return {"karte": karte, "max": mx, "warp": warp, "comp": comp,
            "text": f"w{warp}/c{comp} ≤{mx} (Karte {karte})",
            "problem": "; ".join(problem)}


def run_ref(milk: Path, frames: int, size: str, out: Path, refroot: Path,
            pattern: str, silence: bool, timeout: int,
            seed: int = 0) -> Path:
    """MilkdropRef rendern (eigener Prozess); liefert den BMP-Pfad."""
    target_presets = build_ref_root(refroot)
    duplicate = target_presets / milk.name
    if not duplicate.exists() or duplicate.stat().st_mtime < milk.stat().st_mtime:
        shutil.copy2(milk, duplicate)
    extra = ["--audio-muster", pattern] if pattern != "klassisch" else []
    if silence:
        extra.append("--silence")
    extra += ["--saat", hex(seed)]
    # S80: gleicher Zufall wie LumiViz (Rausch-Texturen, rand_preset/rot_*,
    # EEL-rand-Strom ab Prozessstart) — sonst misst der Vergleich den Wuerfel
    if RANDOM_LUMIVIZ:
        extra.append("--zufall-lumiviz")
    out.mkdir(parents=True, exist_ok=True)
    global LAST_REF_SHADERS
    bmp = out / f"{milk.stem}_ref.bmp"
    companion = out / f"{milk.stem}_ref.json"
    # --fortsetzen (S81): schon gerenderte Marke uebernehmen — aber nur, wenn
    # ihre Begleitdatei dieselbe Karte nennt (sonst waere es ein Kartenmix)
    if CONTINUE_RUN and bmp.exists() and companion.exists():
        info = json.loads(companion.read_text(encoding="utf-8"))
        if EXPECTED_CARD in info.get("adapter", ""):
            CARDS_SEEN.setdefault("MilkdropRef", set()).add(info["adapter"])
            LAST_REF_SHADERS = info.get("shader")
            buffer = tuple(info["puffer"]) if info.get("puffer") else None
            return bmp, info.get("stumm", False), buffer
    proc = start_ref(
        [duplicate, "--frames", frames, "--size", size, "--out", out] + extra,
        timeout=timeout)
    LAST_REF_SHADERS = read_shaders(proc.stdout)
    if not bmp.exists():
        raise RuntimeError(f"MilkdropRef rc={proc.returncode}, BMP is missing\n"
                           f"{proc.stdout}{proc.stderr}")
    # Regel 8: die Referenz ist selbst ein Messgeraet. Konnte sie das Preset
    # nicht laden, faellt der Kern in seinen Preset-Browser und zeichnet ein
    # Verzeichnis-Overlay — jede Zahl dagegen waere Unsinn (Befund S75).
    muted = "PRESET-NICHT-GELADEN" in (proc.stdout or "")
    # Puffergroesse der Referenz mitlesen. Weicht sie von unserer ab, ergibt
    # DERSELBE Seed verschiedene Startbilder — und weil MilkDrop rueckkoppelt,
    # zieht sich das durch alle Frames: ein Scheinbefund ueber jedes Preset
    # (Frage Patrik, S75). Der Aufrufer bricht dann den Saat-Vergleich ab.
    buffer = None
    m = re.search(r"Feedback-Puffer: (\d+)x(\d+)", proc.stdout or "")
    if m:
        buffer = (int(m.group(1)), int(m.group(2)))
    # Begleitdatei fuer --fortsetzen: was sonst nur im Log stand
    companion.write_text(json.dumps({
        "adapter": LAST_REF_ADAPTER, "shader": LAST_REF_SHADERS,
        "stumm": muted, "puffer": list(buffer) if buffer else None}),
        encoding="utf-8")
    return bmp, muted, buffer


def run_lumi(milk: Path, frames: int, size: str, out: Path, pattern: str,
             silence: bool, timeout: int, seed: int = 0) -> Path:
    """MilkdropStandalone rendern (eigener Prozess); liefert den PNG-Pfad.

    `seed` steuert die Kaltstart-Saat — DERSELBE Wert geht an `MilkdropRef
    --saat`, damit beide Seiten im selben Startzustand beginnen. 0 = saatlos,
    also der Kaltstart des Originals (das nullt den Puffer im ersten Frame
    ausdruecklich, `milkdropfs.cpp`).
    """
    env = dict(os.environ)
    env["QT_ENABLE_HIGHDPI_SCALING"] = "0"  # logische == physische Pixel
    seed_args = []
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
        seed_args = ["--seed"]
    extra = ["--audio-muster", pattern] if pattern != "klassisch" else []
    if silence:
        extra.append("--silence")
    out.mkdir(parents=True, exist_ok=True)
    png = out / f"{milk.stem}_auto.png"
    companion = out / f"{milk.stem}_auto.json"
    if CONTINUE_RUN and png.exists() and companion.exists():
        info = json.loads(companion.read_text(encoding="utf-8"))
        if EXPECTED_CARD in info.get("renderer", ""):
            CARDS_SEEN.setdefault("MilkdropStandalone", set()).add(info["renderer"])
            return png
    # --fps-grenze 60 (S81): der Pruefling ist sonst an den 240-Hz-Schirm
    # gekoppelt — viermal mehr Last ohne Nutzen; das Bild haengt nur an der
    # Bildnummer. Die Referenz taktet ohnehin auf 60 (max_fps_w).
    proc = measurement_run.run(
        [str(LUMI_EXE), str(milk), "--auto", "--frames", str(frames),
         "--size", size, "--out", str(out), "--fps-grenze", "60"]
        + extra + seed_args,
        capture_output=True, text=True, encoding="utf-8", errors="replace",
        timeout=timeout, env=env)
    # Gleiche Karte wie die Referenz (S81): „GL initialisiert: <Version> | <Renderer>"
    m = re.search(r"GL initialisiert: .*\| (.*)", proc.stdout or "")
    check_card("MilkdropStandalone", m.group(1) if m else None)
    if not png.exists():
        raise RuntimeError(f"MilkdropStandalone rc={proc.returncode}, PNG is missing\n"
                           f"{proc.stdout}{proc.stderr}")
    companion.write_text(json.dumps({"renderer": m.group(1).strip()}), encoding="utf-8")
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


def form_verdict(markers: list[dict]) -> tuple[str, str]:
    """Urteil je Preset aus den Frame-Marken. Liefert (Urteil, Begruendung).

    Die FRUEHESTE Marke wiegt am schwersten: dort ist der Phasenversatz noch
    klein, ein echter Fehler aber schon da (Kalibrier-Plan 0.2).
    """
    if not markers:
        return "FEHLER", "keine Marke gemessen"
    early = markers[0]
    # Die Referenz konnte das Preset nicht laden -> es gibt nichts zu messen.
    if any(m["ref_stumm"] for m in markers):
        return "REF-STUMM", ("MilkdropRef hat das Preset nicht geladen — "
                             "kein Referenzbild, kein Urteil")
    # S81: verlangt das Preset mehr Shader-Stufe, als der Kern nutzt oder die
    # Karte kann (oder fehlt ein Shader), zeichnet die Referenz nicht das
    # Original — Helix & Co. blieben so auf der 610M schwarz
    for m in markers:
        sh = m.get("ref_shader")
        if sh and sh["problem"]:
            return "REF-SHADER", f"Referenz-Shader: {sh['problem']} — kein Urteil"
    # Zeigt KEINE Seite etwas, prueft die Probe nichts. Das ist ausdruecklich
    # kein Bestehen: ein untauglicher Pruefstand sieht aus wie ein gruener.
    if all(m["tot_ref"] and m["tot_lumi"] for m in markers):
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
    evaluated = []
    for i, m in enumerate(markers):
        if not m["hell_ref"] and any(
                x["hell_ref"] and m["ref_mean"] < START_UP_SHARE * x["ref_mean"]
                for x in markers[i + 1:]):
            continue  # Anlauf der Referenz
        evaluated.append(m)
    if not evaluated:
        return "PRUEFEN", "nur Anlaufphase gemessen — spaeter messen"
    discarded = len(markers) - len(evaluated)
    start_up = (f" (Frame {markers[0]['frames']} verworfen: Anlauf der Referenz)"
              if discarded else "")
    markers, early = evaluated, evaluated[0]

    for m in markers:
        if m["tot_ref"] and m["hell_lumi"]:
            return "BEFUND", (f"bei Frame {m['frames']} zeichnet die Referenz "
                              f"nicht, wir schon{start_up}")
        if m["tot_lumi"] and m["hell_ref"]:
            return "BEFUND", (f"bei Frame {m['frames']} zeichnet LumiViz "
                              f"nicht, die Referenz schon{start_up}")
    if early["mae"] > FINDING_MAE:
        return "BEFUND", (f"schon Frame {early['frames']}: "
                          f"MAE {early['mae']:.3f}{start_up}")
    if all(m["mae"] <= OK_MAE for m in markers):
        return "OK", start_up.strip()
    if early["mae"] <= OK_MAE:
        return "PRUEFEN", (f"Frame {early['frames']} gruen "
                           f"({early['mae']:.3f}), spaeter nicht — "
                           f"Phasenversatz oder echter Fehler, Montage ansehen"
                           f"{start_up}")
    return "PRUEFEN", f"Frame {early['frames']}: MAE {early['mae']:.3f}{start_up}"


def spread(images: dict, saaten: list, markers: list, idx: int) -> float:
    """Wie stark aendert sich EINE Seite, wenn nur der Startwert wechselt.

    @param idx  0 = Referenz, 1 = LumiViz.
    """
    value_list = []
    for n in markers:
        present = [images[(s, n)][idx] for s in saaten if (s, n) in images]
        for a, b in zip(present, present[1:]):
            value_list.append(float(np.abs(a - b).mean()))
    return max(value_list) if value_list else 0.0


def total_verdict(per_seed: dict, images: dict, saaten: list,
                 markers: list) -> tuple:
    """Fasst die Seed-Laeufe zusammen — inkl. der Frage nach Startabhaengigkeit.

    Der Kern der Seed-Reihe (Vorgabe Patrik, S75): ein einzelner Startwert
    beantwortet nur „stimmen die Bilder bei diesem einen Rauschmuster". Erst
    mehrere zeigen, **ob das Preset ueberhaupt ein stabiles Bild hat**. Streut
    eine Seite ueber die Startwerte staerker, als die beiden Renderer
    voneinander abweichen, misst man Startzustand statt Renderpfad — dann ist
    das Preset schlicht nicht pixelvergleichbar (die Dunkelklasse aus S67,
    hier gemessen statt vermutet).
    """
    if not per_seed:
        return "FEHLER", "nichts gemessen"
    judge = [per_seed[s][0] for s in saaten if s in per_seed]

    if len(saaten) > 1:
        str_ref = spread(images, saaten, markers, 0)
        str_lumi = spread(images, saaten, markers, 1)
        difference = max(
            (w["mae"] for s in per_seed for w in per_seed[s][2]), default=0.0)
        if max(str_ref, str_lumi) > max(difference, OK_MAE):
            return "STARTABHAENGIG", (
                f"Streuung ueber die Startwerte (Ref {str_ref:.3f} / "
                f"LumiViz {str_lumi:.3f}) uebertrifft den Unterschied der "
                f"Renderer ({difference:.3f}) — kein Treue-Urteil moeglich")

    # Sonst das schlechteste Einzelurteil, mit dem Startwert, der es ausloest.
    rank = ["FEHLER", "REF-STUMM", "REF-SHADER", "BEFUND", "PRUEFEN",
            "BEIDE-STUMM", "OK"]
    worst = min(judge, key=lambda u: rank.index(u) if u in rank else 0)
    for s in saaten:
        if s in per_seed and per_seed[s][0] == worst:
            reason = per_seed[s][1]
            extra_part = f" [Saat 0x{s:X}]" if len(saaten) > 1 else ""
            return worst, (reason + extra_part if reason else extra_part.strip())
    return worst, ""


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("presets", nargs="*", type=Path)
    ap.add_argument("--presets", dest="preset_dir", type=Path, default=None,
                    help="compare a whole folder (default: the 19 "
                         "bundled ones from asset/presets/milkdrop)")
    ap.add_argument("--frames", default="10,30,120",
                    help="frame marks per preset (comma). Early ones weigh more: "
                         "the phase offset is still small there")
    ap.add_argument("--size", default="640x480")
    ap.add_argument("--formate", default=None,
                    help="S81: the same comparison in several formats, plus "
                         "formate.md with a format verdict (FORMATABHAENGIG). "
                         "Building blocks, comma: aspekt (1:1, 4:3, 16:9, 3.4:1, "
                         "3:4 portrait at ~equal pixel count), monitor (physical "
                         "size of the monitor from LUMIVIZ_REF_BILDSCHIRM), "
                         "monitor:DISPLAYn, WxH. Replaces --size")
    ap.add_argument("--audio-muster", default="klassisch",
                    choices=["klassisch", "musik"],
                    help="synthetic signal; both sides include the same "
                         "SynthAudio.hpp, the comparison stays valid")
    ap.add_argument("--silence", action="store_true",
                    help="null signal (starvation test: what does a preset draw "
                         "without sound)")
    # S81: MilkdropRef speist die Saat jetzt VOR dem ersten Warp ein (vorher
    # einen Frame zu spaet); gesaete Laeufe sind damit vergleichbar. Vorbehalt:
    # die Anzeige der Referenz tastet ihren Puffer um 1 px gestreckt und
    # bilinear ab — scharfes Saat-Rauschen erscheint dort weichgezeichnet
    # (Saat-Sonde: MAE ~0,2 bei identischem Puffer). Fruehe Marken gesaeter
    # Laeufe deshalb an der Montage beurteilen.
    ap.add_argument("--saaten", default="0,0x5EED63",
                    help="start values of the feedback buffer (comma), set on BOTH "
                         "sides. 0 = without seed (cold start of the "
                         "original), 0x5EED63 = app default. More values "
                         "show whether a preset has an image at all that is "
                         "independent of the start state")
    ap.add_argument("--timeout", type=int, default=180, help="seconds per run")
    ap.add_argument("--zufall-lumiviz", action="store_true",
                    help="reference draws random numbers like LumiViz (MilkdropRef --zufall-lumiviz, "
                         "S80): noise textures, rand_preset/rot_*, EEL rand from "
                         "process start. Only this makes presets with randomness comparable")
    ap.add_argument("--out", type=Path, default=REPO / "out/milkref_compare")
    ap.add_argument("--fortsetzen", action="store_true",
                    help="S81: resume a cancelled run with the same --out — "
                         "marks whose images including the companion file (same card) "
                         "already exist are taken over instead of rendered again")
    ap.add_argument("--karte", default="4090", choices=sorted(measurement_run.CARDS),
                    help="S81: graphics card for reference AND test subject (both "
                         "the same). 4090 = default; 610m if needed — the run "
                         "switches both exes over and back afterwards. On the 610M "
                         "the core does not draw ps_3_0 presets (REF-SHADER "
                         "or black)")
    ap.add_argument("--kerne", default="alle", choices=measurement_run.CORES_CHOICE,
                    help="S82: restrict reference AND test subject to one CCD "
                         "(affinity, inherited by the tools). ccd2 = use the "
                         "cool CCD — otherwise Windows puts the load on "
                         "the preferred cores of CCD1. Default: alle")
    args = ap.parse_args()
    global RANDOM_LUMIVIZ, CONTINUE_RUN
    RANDOM_LUMIVIZ = args.zufall_lumiviz
    CONTINUE_RUN = args.fortsetzen

    for exe, name in ((REF_EXE, "MilkdropRef (tools/MilkdropRef, -A Win32)"),
                      (LUMI_EXE, "MilkdropStandalone (build-ninja-release-clang)")):
        if not exe.exists():
            print(f"ERROR: {name} is missing: {exe}")
            return 2

    presets = [p for p in args.presets if p.suffix.lower() == ".milk"]
    for p in args.presets:
        if p.is_dir():
            presets += sorted(p.rglob("*.milk"))
    if not presets:
        source = args.preset_dir or DEFAULT_PRESETS
        # rekursiv: die mitgelieferten liegen in einem Sammlungs-Unterordner
        presets = sorted(Path(source).rglob("*.milk"))
    if not presets:
        print("ERROR: no .milk presets found")
        return 2

    markers = [int(f) for f in str(args.frames).split(",") if f.strip()]
    saaten = [int(s, 0) for s in str(args.saaten).split(",") if s.strip()]
    out: Path = args.out.resolve()

    # Karte (S81): beide Exes fuer den Lauf auf dieselbe Karte stellen, danach
    # den vorherigen Eintrag wiederherstellen; jeder Start prueft seinen
    # Adapter. Falsche Karte = ganzer Lauf ungueltig → Abbruch statt Zahlen.
    measurement_run.check_python()
    global EXPECTED_CARD
    try:
        out.mkdir(parents=True, exist_ok=True)
        # Je Start eine eigene Datei — nvidia-smi ueberschreibt sonst den Verlauf
        # eines abgebrochenen Laufs, sobald --fortsetzen startet
        log_file = out / f"gpu_protokoll_{time.strftime('%Y%m%d_%H%M%S')}.csv"
        with measurement_run.karte(args.karte, [REF_EXE, LUMI_EXE]) as id_, \
                measurement_run.kerne(args.kerne) as cores_text, \
                measurement_run.keep_awake(), \
                measurement_run.gpu_log(log_file) as log:
            EXPECTED_CARD = id_
            print(f"Card: {args.karte} (reference and test subject) — cores: {cores_text}"
                  + (f" — GPU log: {log_file.name}" if log else ""),
                  flush=True)
            return compare(presets, markers, saaten, args, out)
    except CardError as e:
        print(f"CANCELLED: {e}", flush=True)
        return 3


def compare(presets: list, markers: list, saaten: list, args, out: Path) -> int:
    """Ein Format (`--size`) oder mehrere (`--formate`) — Rueckgabe = Exit-Code."""
    if not args.formate:
        _, error_text = run_name(presets, args.size, markers, saaten, args, out)
        return 1 if error_text else 0

    # --formate (S81): derselbe Vergleich je Format, danach EIN Bericht, der
    # die Formate nebeneinanderstellt (measurement_run.py erklaert die Reihe)
    try:
        formate = measurement_run.resolve_formats(args.formate)
    except ValueError as e:
        print(f"ERROR: {e}")
        return 2
    results = {}
    error_text = 0
    for label, image_size in formate:
        print(f"\n=== Format {label} ({image_size})", flush=True)
        rows, f = run_name(presets, image_size, markers, saaten, args, out / image_size)
        error_text += f
        results[image_size] = {z[0]: z for z in rows}
    format_report(presets, formate, results, saaten, out)
    return 1 if error_text else 0


def early_mae(per_seed: dict, saaten: list) -> float | None:
    """MAE der fruehesten Marke beim ersten Startwert (None = nicht gemessen)."""
    for s in saaten:
        if s in per_seed and per_seed[s][2]:
            return per_seed[s][2][0]["mae"]
    return None


def format_report(presets: list, formate: list, results: dict, saaten: list,
                  out: Path) -> None:
    """Formate nebeneinander: Urteil + frueheste MAE je Format, dazu das
    Format-Urteil. FORMATABHAENGIG = in mindestens einem Format gruen
    (<= OK_MAE), in einem anderen ein Befund (> BEFUND_MAE) — der Fehler
    haengt an Form oder Groesse, nicht am Preset allein."""
    rows_md = []
    dependent_count = 0
    for milk in presets:
        cells, maes, buffer = [], [], []
        for _label, image_size in formate:
            z = results.get(image_size, {}).get(milk.stem)
            if z is None:
                cells.append("–")
                continue
            _stem, per_seed, verdict, _reason = z
            mae = early_mae(per_seed, saaten)
            cells.append(f"{verdict} {mae:.3f}" if mae is not None else verdict)
            if mae is not None and verdict not in ("FEHLER", "REF-STUMM", "REF-SHADER",
                                                  "BEIDE-STUMM"):
                maes.append(mae)
            for s in saaten:
                for w in (per_seed[s][2] if s in per_seed else []):
                    pr = w.get("puffer_ref")
                    if pr and tuple(pr) != tuple(w["puffer_lumi"]):
                        buffer.append(f"{image_size}: Ref-Puffer {pr[0]}x{pr[1]}")
        if len(maes) >= 2 and min(maes) <= OK_MAE and max(maes) > FINDING_MAE:
            fu, dependent_count = "FORMATABHAENGIG", dependent_count + 1
        elif len(maes) >= 2:
            fu = f"Spanne {max(maes) - min(maes):.3f}"
        else:
            fu = "–"
        hint = "; ".join(sorted(set(buffer)))
        rows_md.append(f"| {milk.stem} | " + " | ".join(cells)
                         + f" | {fu} | {hint} |")
        print(f"  {fu:16s} {milk.stem}  " + " · ".join(cells), flush=True)
    report_text = out / "formate.md"
    with report_text.open("w", encoding="utf-8") as f:
        f.write("# MilkdropRef-Vergleich über Formate\n\n")
        f.write("Je Zelle: Urteil des Einzellaufs und MAE der frühesten Marke "
                "(erster Startwert). **FORMATABHAENGIG** = in einem Format grün "
                f"(≤ {OK_MAE}), in einem anderen Befund (> {FINDING_MAE}): der "
                "Fehler hängt an Form oder Größe. Einzelberichte je Format in "
                "den Unterordnern.\n\n")
        f.write("| Preset | " + " | ".join(f"{b} ({g})" for b, g in formate)
                + " | Format-Urteil | Puffer |\n")
        f.write("|---" * (len(formate) + 3) + "|\n")
        f.write("\n".join(rows_md) + "\n")
    print(f"\nFormat report: {report_text} — {dependent_count} format-dependent")


def run_name(presets: list, size: str, markers: list, saaten: list, args,
         out: Path) -> tuple[list, int]:
    """EIN Vergleichslauf in EINEM Format; schreibt report.md.

    @return (zeilen, fehler) — zeilen = [(stem, je_saat, urteil, grund)].
    """
    # Die Referenzwurzel (Kopie von data/textures/sprites) teilen sich alle
    # Formate — sie haengt nicht an der Groesse
    refroot = args.out.resolve() / "_refwurzel"
    (out / "montage").mkdir(parents=True, exist_ok=True)

    rows = []
    error_text = 0
    for milk in presets:
        per_seed = {}       # seed -> (urteil, grund, werte)
        images = {}        # (seed, marke) -> (ref_img, lumi_img)
        verdict, reason = "FEHLER", ""
        try:
            for seed in saaten:
                value_list = []
                for n in markers:
                    ref_bmp, ref_muted, ref_buffer = run_ref(
                        milk, n, size, out / f"ref_s{seed:x}_f{n}",
                        refroot, args.audio_muster, args.silence,
                        args.timeout, seed)
                    ref_img = load_rgb(ref_bmp)
                    lumi_img = load_rgb(run_lumi(
                        milk, n, size, out / f"lumi_s{seed:x}_f{n}",
                        args.audio_muster, args.silence, args.timeout, seed))
                    if ref_img.shape != lumi_img.shape:
                        raise RuntimeError(
                            f"Sizes differ: ref{ref_img.shape} vs "
                            f"lumi{lumi_img.shape} — DPI scaling?")
                    # Saat nur gueltig, wenn BEIDE Feedback-Puffer gleich gross
                    # sind — sonst ergibt derselbe Seed verschiedene
                    # Startbilder und jedes Preset meldet einen Scheinbefund.
                    if seed != 0 and ref_buffer is not None:
                        ours = (lumi_img.shape[1], lumi_img.shape[0])
                        if ref_buffer != ours:
                            raise RuntimeError(
                                f"Feedback buffers differ: reference "
                                f"{ref_buffer[0]}x{ref_buffer[1]} vs "
                                f"{ours[0]}x{ours[1]} — not comparable "
                                "with a seed")
                    kr, kl = key_figures(ref_img), key_figures(lumi_img)
                    value_list.append({
                        "frames": n,
                        "mae": float(np.abs(ref_img - lumi_img).mean()),
                        "d_mean": float(abs(kr["lumaMean"] - kl["lumaMean"])),
                        "tot_ref": is_dead(kr),
                        "tot_lumi": is_dead(kl),
                        "hell_ref": kr["lumaMax"] > ALIVE_MAX,
                        "hell_lumi": kl["lumaMax"] > ALIVE_MAX,
                        "ref_mean": kr["lumaMean"],
                        "ref_stumm": ref_muted,
                        "ref_shader": LAST_REF_SHADERS,
                        # S81: der Kern rundet krumme Kanten (734 -> 736);
                        # der Format-Bericht nennt das je Format
                        "puffer_ref": ref_buffer,
                        "puffer_lumi": (lumi_img.shape[1], lumi_img.shape[0]),
                    })
                    images[(seed, n)] = (ref_img, lumi_img)
                    montage(ref_img, lumi_img,
                            out / "montage" / f"{milk.stem}_s{seed:x}_f{n}.png")
                per_seed[seed] = form_verdict(value_list) + (value_list,)
            verdict, reason = total_verdict(per_seed, images, saaten, markers)
        except CardError:
            raise  # falsche Karte: nicht je Preset weitermachen, ganzer Lauf ungueltig
        except Exception as e:  # noqa: BLE001 — je Preset weitermachen
            error_text += 1
            verdict, reason = "FEHLER", str(e).splitlines()[0]
        rows.append((milk.stem, per_seed, verdict, reason))
        numbers = " · ".join(
            f"s{seed:x}:" + ",".join(f"{w['mae']:.3f}" for w in per_seed[seed][2])
            for seed in saaten if seed in per_seed)
        print(f"  {verdict:14s} {milk.stem}  {numbers}"
              f"{'  — ' + reason if reason else ''}")

    report = out / "report.md"
    with report.open("w", encoding="utf-8") as f:
        f.write(f"# MilkdropRef-Vergleich — Marken {markers}, {size}, "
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
            f"{who}: {', '.join(sorted(a))}" for who, a in sorted(CARDS_SEEN.items()))
            + ". Shader-Spalte: Preset-Stufen warp/comp ≤ vom Kern genutzt "
              "(Karte kann) — 2 = ps_2_0, 3 = ps_2_x, 4 = ps_3_0. "
              "`REF-SHADER` = die Referenz zeichnet nicht das Original.\n\n")
        header = [f"MAE 0x{s:X} f{n}" for s in saaten for n in markers]
        f.write("| Preset | " + " | ".join(header) + " | Shader Ref | Urteil | Anmerkung |\n")
        f.write("|---" * (len(header) + 4) + "|\n")
        for stem, per_seed, verdict, reason in rows:
            columns = []
            shader = "–"
            for s in saaten:
                maes = ({w["frames"]: w["mae"] for w in per_seed[s][2]}
                        if s in per_seed else {})
                columns += [f"{maes[n]:.3f}" if n in maes else "–"
                            for n in markers]
                for w in (per_seed[s][2] if s in per_seed else []):
                    if w.get("ref_shader"):
                        shader = w["ref_shader"]["text"]
            f.write(f"| {stem} | " + " | ".join(columns)
                    + f" | {shader} | {verdict} | {reason} |\n")
        f.write("\nMontagen (ref | lumiviz | 4x-Diff): `montage/`\n")
    print(f"\nReport: {report}")
    ok = sum(1 for z in rows if z[2] == "OK")
    findings = sum(1 for z in rows if z[2] == "BEFUND")
    muted = sum(1 for z in rows if z[2] in ("REF-STUMM", "REF-SHADER", "BEIDE-STUMM"))
    print(f"{ok}/{len(rows)} OK, {findings} findings, {muted} without verdict "
          f"(silent), {error_text} errors")
    return rows, error_text


if __name__ == "__main__":
    sys.exit(main())
