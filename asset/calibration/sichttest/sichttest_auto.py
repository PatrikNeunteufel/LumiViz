# -*- coding: utf-8 -*-
"""Automatische Stichproben zum Sichttest-Protokoll S79/S80 (Teile B und D).

Was ein Mensch im Protokoll mit „Skript eintragen, hinsehen" prueft, rechnet
dieses Skript nach: es baut je Stichprobe eine kleine `.lvfx`-Kette, rendert
sie mit `AvsStandalone` (deterministisches Audio, fester Beat alle 30 Frames)
als Bildserie und urteilt an Zahlen. Zu jeder Stichprobe entsteht ein
Kontaktbogen (Bildserie nebeneinander, bei Vergleichen Variante ueber
Kontrolle) — das Urteil faellt an den Zahlen, der Bogen ist zum Ansehen.

Die UI-Seite (Palette, Drag & Drop, Editor-Farben — Teile A und C) pruefen die
Unit-Tests `test_PaletteUi.cpp`; dieses Skript deckt nur, was ein Bild braucht.

Aufruf:   python sichttest_auto.py [kennung ...]     # Vorgabe: alle
Ausgabe:  out/sichttest_auto/  (Ketten, Bilder, Kontaktboegen, report.md)

Grenze: das synthetische Signal ist kein Musikstueck. „Reagiert auf Bass"
heisst hier: das Bild aendert sich mit dem Signal, gegen eine Kontrolle ohne
Skript. Ob es SCHOEN reagiert, bleibt ein Urteil am Kontaktbogen.
"""
from __future__ import annotations

import json
import os
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable

import numpy as np
from PIL import Image, ImageDraw

for _s in (sys.stdout, sys.stderr):
    if hasattr(_s, "reconfigure"):
        _s.reconfigure(encoding="utf-8", errors="replace")

HERE = Path(__file__).parent
REPO = (HERE / "../../..").resolve()
sys.path.insert(0, str(HERE.parent / "fields"))
sys.path.insert(0, str(HERE.parent))  # messlauf: Start ohne Konsole (S81)
import measurement_run  # noqa: E402
import lvfx_lib as L  # noqa: E402

EXE = (REPO / "out/build/windows-ninja-release-clang/exec/AvsStandalone/bin/"
       "Release/AvsStandalone.exe")
TESTS = (REPO / "out/build/windows-ninja-release-clang/exec/LumiViz.IntegrationTests/bin/"
         "Release/LumiViz.IntegrationTests.exe")
OUT = REPO / "out/sichttest_auto"
SIZE = "320x240"
BEAT = 30  # Beat-Periode in Frames (wie die Feld-Sonden)

# Milkdrop-Knoten der blanken Pipeline — aus Patriks Kette S80 (`202609_g_milk`)
# ohne Shape: genau das, was „New Effect Chain + Milkdrop einfuegen" erzeugt.
_MILK_TEMPLATE = REPO / "asset/effectchain/202609_g_milk.lvfx"


def milk_node(**preset_changes) -> dict:
    doc = json.loads(_MILK_TEMPLATE.read_text(encoding="utf-8"))
    n = doc["root"]["children"][0]
    n["preset"]["preset"]["shapes"] = []
    n["preset"]["preset"].update(preset_changes)
    return n


# --------------------------------------------------------------------- Messen
def load(p: Path) -> np.ndarray:
    return np.asarray(Image.open(p).convert("RGB"), dtype=np.float64) / 255.0


def luma(img: np.ndarray) -> np.ndarray:
    return 0.2126 * img[..., 0] + 0.7152 * img[..., 1] + 0.0722 * img[..., 2]


def mae(a: np.ndarray, b: np.ndarray) -> float:
    return float(np.abs(a - b).mean())


# --------------------------------------------------------------------- Rendern
def render(name: str, doc: dict, frames: int, every: int) -> list[Path]:
    """Kette schreiben, rendern, Bildserie (aufsteigend) zurueckgeben."""
    folder = OUT / name
    folder.mkdir(parents=True, exist_ok=True)
    for old in folder.glob("*.png"):
        old.unlink()
    lvfx = folder / f"{name}.lvfx"
    L.write(lvfx, doc)
    env = dict(os.environ, QT_ENABLE_HIGHDPI_SCALING="0")
    proc = measurement_run.run(
        [str(EXE), str(lvfx), "--auto", "--frames", str(frames), "--save-every",
         str(every), "--beat-period", str(BEAT), "--size", SIZE, "--out", str(folder)],
        capture_output=True, text=True, encoding="utf-8", errors="replace",
        timeout=300, env=env)
    images = sorted(folder.glob(f"{name}_lvfx_f*.png"))
    if not images:
        raise RuntimeError(f"no images for {name}\n{proc.stdout[-800:]}{proc.stderr[-800:]}")
    return images


def frame_number(p: Path) -> int:
    return int(p.stem.rsplit("_f", 1)[1])


def contact_sheet(rows: list[tuple[str, list[Path]]], target_path: Path) -> None:
    """Je Zeile eine Bildserie; links der Zeilenname, oben die Framenummern."""
    if not rows:
        return
    w, h = Image.open(rows[0][1][0]).size
    k = 0.5
    tw, th = int(w * k), int(h * k)
    columns = max(len(z[1]) for z in rows)
    rim = 90
    bow = Image.new("RGB", (rim + columns * (tw + 4), 16 + len(rows) * (th + 4)),
                      (40, 40, 40))
    d = ImageDraw.Draw(bow)
    for i, p in enumerate(rows[0][1]):
        d.text((rim + i * (tw + 4), 2), f"f{frame_number(p)}", fill=(200, 200, 200))
    for r, (title, images) in enumerate(rows):
        y = 16 + r * (th + 4)
        d.text((4, y + th // 2 - 6), title, fill=(230, 230, 230))
        for i, p in enumerate(images):
            bow.paste(Image.open(p).convert("RGB").resize((tw, th)),
                        (rim + i * (tw + 4), y))
    bow.save(target_path)


# ------------------------------------------------------------------ Stichproben
@dataclass
class Result:
    id_: str
    was: str
    ok: bool
    numbers: str
    bow: str = ""


@dataclass
class SpotCheck:
    id_: str
    was: str
    check: Callable[["Stichprobe"], Result]
    extra: dict = field(default_factory=dict)


def comparison(id_: str, was: str, variant: dict, control: dict,
              frames: int = 91, every: int = 15, threshold: float = 0.01) -> Result:
    """Variante gegen Kontrolle: wirkt das Skript? (MAE in mindestens einem Frame)"""
    bv = render(f"{id_}_variante", variant, frames, every)
    bk = render(f"{id_}_kontrolle", control, frames, every)
    value_list = [mae(load(a), load(b)) for a, b in zip(bv, bk)]
    bow = OUT / f"{id_}.png"
    contact_sheet([("Skript", bv), ("Kontrolle", bk)], bow)
    return Result(id_, was, max(value_list) > threshold,
                    "MAE je Frame " + " ".join(f"{x:.3f}" for x in value_list), bow.name)


def image_series(id_: str, doc: dict, frames: int, every: int) -> tuple[list[Path], Path]:
    images = render(id_, doc, frames, every)
    bow = OUT / f"{id_}.png"
    contact_sheet([(id_, images)], bow)
    return images, bow


def b1(_: SpotCheck) -> Result:
    doc = L.chain(L.node("clear", "Clear", color=0, frameCode="color_r=sin(time)*0.5+0.5"))
    images, bow = image_series("B1", doc, 241, 20)
    average = [load(p).reshape(-1, 3).mean(axis=0) for p in images]
    rot = [m[0] for m in average]
    gb = max(max(m[1], m[2]) for m in average)
    ok = (max(rot) - min(rot)) > 0.5 and gb < 0.01
    return Result("B1", "Clear: color_r pulsiert, G/B bleiben", ok,
                    f"Rot {min(rot):.2f}..{max(rot):.2f}, G/B max {gb:.3f}", bow.name)


def b2(_: SpotCheck) -> Result:
    doc = L.chain(L.node("clear", "Clear", color=0,
                         frameCode="color_r=1; color_g=0; color_b=bass"))
    images, bow = image_series("B2", doc, 91, 5)
    average = [load(p).reshape(-1, 3).mean(axis=0) for p in images]
    rot = min(m[0] for m in average)
    green = max(m[1] for m in average)
    blue = [m[2] for m in average]
    ok = rot > 0.99 and green < 0.01 and max(blue) - min(blue) > 0.05
    return Result("B2", "Clear: Rot fest, Blau folgt dem Bass", ok,
                    f"Rot min {rot:.2f}, Gruen max {green:.3f}, "
                    f"Blau {min(blue):.2f}..{max(blue):.2f}", bow.name)


def b3(_: SpotCheck) -> Result:
    return comparison("B3", "Fractal 2D: colorscale folgt dem Bass",
                     L.chain(L.node("fractal2D", frameCode="colorscale=1+bass*3")),
                     L.chain(L.node("fractal2D", frameCode="colorscale=1")))


def b4(_: SpotCheck) -> Result:
    return comparison("B4", "Fractal 2D: colorphase springt am Beat",
                     L.chain(L.node("fractal2D", beatCode="colorphase=colorphase+0.25")),
                     L.chain(L.node("fractal2D")))


def b5(_: SpotCheck) -> Result:
    # `octaves` ist ganzzahlig. Das synthetische Signal liefert bass ≈ 0,16–0,27;
    # mit der Protokoll-Formel `2+bass*6` bleibt das stets unter 3, also bei 2
    # wie die Kontrolle (erster Lauf S80: MAE 0). Mit *20 landet es bei 5–7.
    return comparison("B5", "Domain Warp: octaves folgt dem Bass",
                     L.chain(L.node("domainWarp", frameCode="octaves=2+bass*20")),
                     L.chain(L.node("domainWarp", frameCode="octaves=2")))


_SHADER = ("uniform float zoom;\n"
           "void mainImage(out vec4 fragColor, in vec2 fragCoord)\n{\n"
           "    vec2 uv = fragCoord / iResolution.xy * zoom;\n"
           "    fragColor = vec4(fract(uv * 4.0), 0.5, 1.0);\n}\n")


def b6(_: SpotCheck) -> Result:
    r = comparison("B6", "Shadertoy: eigenes Uniform zoom folgt dem Bass",
                  L.chain(L.node("shadertoy", code=_SHADER, frameCode="zoom=1+bass*2")),
                  L.chain(L.node("shadertoy", code=_SHADER, frameCode="zoom=1")))
    # Ohne Skript steht zoom auf 0: uv = 0 -> das ganze Bild eine Farbe
    without = render("B6_ohne_skript", L.chain(L.node("shadertoy", code=_SHADER)), 31, 30)
    spread = float(load(without[-1]).reshape(-1, 3).std(axis=0).max())
    r.ok = r.ok and spread < 0.01
    r.numbers += f" · ohne Skript flach (Streuung {spread:.4f})"
    return r


def _hostgroup(**script) -> dict:
    kind = L.node("superScope", "Kind", pointCount=128, colors=[0xFFFFFF],
                  pointCode="x=cos(i*6.28)*0.5; y=sin(i*6.28)*0.5; "
                            "red=1; green=1; blue=1", renderMode=1, lineWidth=6)
    return L.chain(L.node("clear", "Grund", color=0, blend=0),
                   # crossfadeSeconds=0: eine Gruppe blendet beim Laden sonst
                   # 2 s ein und mischt solange mit EIGENER Deckkraft —
                   # `outadjustalpha` greift erst danach (erster Lauf S80:
                   # Variante und Kontrolle bitgleich, beide nur Einblendung)
                   L.node("hostgroup", "Host Group", children=[kind],
                          blendOut=10, outAdjustAlpha=128, crossfadeSeconds=0,
                          **script))


def b7_b8(_: SpotCheck) -> Result:
    bv = render("B78_variante", _hostgroup(beatCode="outadjustalpha=255",
                                            frameCode="outadjustalpha=outadjustalpha*0.9"),
                 61, 1)
    bk = render("B78_kontrolle", _hostgroup(), 61, 1)
    hv = [float(luma(load(p)).max()) for p in bv]
    hk = [float(luma(load(p)).max()) for p in bk]
    beat_i = int(np.argmax(hv))
    after = hv[min(beat_i + 10, len(hv) - 1)]
    ok = hv[beat_i] > 0.9 and after < hv[beat_i] * 0.6 and (max(hk) - min(hk)) < 0.02
    selection = list(range(max(0, beat_i - 2), min(len(bv), beat_i + 16), 3))
    bow = OUT / "B78.png"
    contact_sheet([("Skript", [bv[i] for i in selection]),
                  ("Kontrolle", [bk[i] for i in selection])], bow)
    return Result("B7/B8", "Host Group: Beat blitzt auf 255, Frame blendet aus", ok,
                    f"Spitze {hv[beat_i]:.2f} bei f{frame_number(bv[beat_i])}, "
                    f"+10 Frames {after:.2f}; Kontrolle {min(hk):.2f}..{max(hk):.2f}",
                    bow.name)


def d1(_: SpotCheck) -> Result:
    images, bow = image_series("D1", L.chain(), 61, 30)
    bright = max(float(luma(load(p)).max()) for p in images)
    return Result("D1", "Neue Kette: schwarz", bright < 0.01, f"Luma max {bright:.3f}",
                    bow.name)


def d2(_: SpotCheck) -> Result:
    images, bow = image_series("D2", L.chain(milk_node()), 121, 30)
    bright = max(float(luma(load(p)).max()) for p in images)
    return Result("D2", "Kette + Milkdrop: bleibt schwarz", bright < 0.01,
                    f"Luma max {bright:.3f}", bow.name)


def d3(_: SpotCheck) -> Result:
    r = comparison("D3", "Milkdrop: Basis-Wave an zeichnet, aus nicht",
                  L.chain(milk_node(basicWaveEnabled=True)),
                  L.chain(milk_node(basicWaveEnabled=False)), frames=61, every=15)
    result = render("D3_aus", L.chain(milk_node(basicWaveEnabled=False)), 61, 60)
    bright = float(luma(load(result[-1])).max())
    r.ok = r.ok and bright < 0.01
    r.numbers += f" · aus: Luma max {bright:.3f}"
    return r


def d4(_: SpotCheck) -> Result:
    # Duenne Linien: der Bildmittelwert sagt wenig (MAE ~0,003), die Spitze alles.
    an = milk_node()
    an["debugMotionVectors"] = True
    bv = render("D4_an", L.chain(an), 31, 15)
    bk = render("D4_aus", L.chain(milk_node()), 31, 15)
    hv = max(float(luma(load(p)).max()) for p in bv)
    hk = max(float(luma(load(p)).max()) for p in bk)
    bow = OUT / "D4.png"
    contact_sheet([("an", bv), ("aus", bk)], bow)
    return Result("D4", "Milkdrop: Motion-Vector-Overlay an/aus", hv > 0.5 and hk < 0.01,
                    f"Luma max an {hv:.2f}, aus {hk:.3f}", bow.name)


def d7(_: SpotCheck) -> Result:
    """Keine Drift, kein Weichzeichnen — die Drift-Sonde als Kette (S80).

    Patriks Kette selbst taugt nicht als Messung: ihre Shape wandert gewollt
    mit dem Audio. Deshalb derselbe Knoten mit einer weissen Shape, die nur in
    den Frames 1-3 leuchtet (Zaehler ueber q1). Danach muss ihr Nachbild
    stehen: Schwerpunkt fest, Energie erhalten (vor dem Fix: 0,5 px je Frame
    nach oben links, -29 % bis Frame 120). Patriks Kette laeuft als Bogen mit.
    """
    nodes = milk_node(perFrame="cnt=cnt+1;\nq1=cnt;")
    template_value = json.loads(_MILK_TEMPLATE.read_text(encoding="utf-8"))
    shape = dict(template_value["root"]["children"][0]["preset"]["preset"]["shapes"][0])
    shape.update(x=0.5, y=0.5, r=1, g=1, b=1, r2=1, g2=1, b2=1, a=1, a2=1, borderA=0,
                 frameCode="a=below(q1,3.5);\na2=a;")
    nodes["preset"]["preset"]["shapes"] = [shape]
    images = render("D7", L.chain(nodes), 121, 30)

    def mass(p: Path) -> tuple[float, float, float]:
        lum = luma(load(p))
        s = float(lum.sum())
        ys, xs = np.mgrid[0:lum.shape[0], 0:lum.shape[1]]
        return s, float((lum * xs).sum() / s), float((lum * ys).sum() / s)

    s0, x0, y0 = mass(images[1])   # f31: Blitz vorbei
    s1, x1, y1 = mass(images[-1])  # f121
    way = float(np.hypot(x1 - x0, y1 - y0))
    loss = 1.0 - s1 / s0 if s0 > 0 else 1.0
    patrik, _ = image_series("D7_patrik", template_value, 121, 30)
    bow = OUT / "D7.png"
    contact_sheet([("Sonde", images), ("Patrik", patrik)], bow)
    return Result("D7", "Keine Drift, kein Weichzeichnen (Shape-Blitz steht)",
                    s0 > 0 and way <= 1.0 and loss <= 0.05,
                    f"f31→f121: Wanderung {way:.2f} px, Energieverlust {loss * 100:.1f} %",
                    bow.name)


def g1(_: SpotCheck) -> Result:
    """Gestaltung (S80): Richtungen von Linear-/Radial-Drift und Skript-Steuerung.

    Eine Shape blitzt rechts der Mitte auf (Frames 1-3); danach wandert ihr
    Nachbild je Einstellung 30 Frames lang. Gemessen am Schwerpunkt (Bild-y
    waechst nach unten).
    """
    template_value = json.loads(_MILK_TEMPLATE.read_text(encoding="utf-8"))
    shape0 = template_value["root"]["children"][0]["preset"]["preset"]["shapes"][0]

    def chain_items(per_frame: str = "", **layout) -> dict:
        k = milk_node(perFrame="cnt=cnt+1;\nq1=cnt;\n" + per_frame)
        shape = dict(shape0)
        shape.update(x=0.75, y=0.5, r=1, g=1, b=1, r2=1, g2=1, b2=1, a=1, a2=1,
                     borderA=0, rad=0.05, frameCode="a=below(q1,3.5);\na2=a;")
        k["preset"]["preset"]["shapes"] = [shape]
        k["preset"]["preset"].update(layout)
        return L.chain(k)

    def way(images: list[Path]) -> tuple[float, float]:
        def sp(p: Path) -> tuple[float, float]:
            lum = luma(load(p))
            s = lum.sum()
            ys, xs = np.mgrid[0:lum.shape[0], 0:lum.shape[1]]
            return float((lum * xs).sum() / s), float((lum * ys).sum() / s)
        (x0, y0), (x1, y1) = sp(images[1]), sp(images[-1])
        return x1 - x0, y1 - y0

    lin = dict(gestaltLinAn=True, gestaltLinStaerke=1.0)
    rad = dict(gestaltRadAn=True, gestaltRadStaerke=1.0)
    # (Name, Einstellung, per_frame, Pruefung auf (dx, dy_bild))
    cases = [
        ("aus", {}, "", lambda dx, dy: abs(dx) < 0.5 and abs(dy) < 0.5),
        ("lin 0°", dict(lin, gestaltLinRichtung=0.0), "", lambda dx, dy: dx > 25 and abs(dy) < 1),
        ("lin 90°", dict(lin, gestaltLinRichtung=90.0), "", lambda dx, dy: dy < -25 and abs(dx) < 1),
        ("rad 0°", dict(rad, gestaltRadWinkel=0.0), "", lambda dx, dy: dx > 25 and abs(dy) < 1),
        ("rad 90°", dict(rad, gestaltRadWinkel=90.0), "", lambda dx, dy: dy < -20 and dx < 0),
        ("rad 180°", dict(rad, gestaltRadWinkel=180.0), "", lambda dx, dy: dx < -25 and abs(dy) < 1),
        ("Skript π", dict(lin, gestaltLinRichtung=0.0), "drift_dir = 3.14159265;",
         lambda dx, dy: dx < -25 and abs(dy) < 1),
    ]
    rows, parts, ok = [], [], True
    for i, (name, g, pf, check_log) in enumerate(cases):
        images = render(f"G1_{i}", chain_items(pf, **g), 41, 10)
        dx, dy = way(images)
        good = check_log(dx, dy)
        ok = ok and good
        parts.append(f"{name}: {dx:+.0f}/{-dy:+.0f}{'' if good else ' ❌'}")
        rows.append((name, images))
    bow = OUT / "G1.png"
    contact_sheet(rows, bow)
    return Result("G1", "Gestaltung: Richtungen (Weg x/y in px, y nach oben)", ok,
                    " · ".join(parts), bow.name)


SPOT_CHECKS = [
    SpotCheck("B1", "", b1), SpotCheck("B2", "", b2), SpotCheck("B3", "", b3),
    SpotCheck("B4", "", b4), SpotCheck("B5", "", b5), SpotCheck("B6", "", b6),
    SpotCheck("B7", "", b7_b8), SpotCheck("D1", "", d1), SpotCheck("D2", "", d2),
    SpotCheck("D3", "", d3), SpotCheck("D4", "", d4), SpotCheck("D7", "", d7),
    SpotCheck("G1", "", g1),
]


def ui_tests() -> list[Result]:
    """Die UI-Tests der Teile A und C (`test_PaletteUi`) — damit der Bericht
    den GANZEN automatischen Stand zeigt, nicht nur die Bild-Stichproben.
    Screenshots der Widgets landen dabei in `OUT/ui/`."""
    import re
    import xml.etree.ElementTree as ET
    if not TESTS.exists():
        return [Result("A/C", "(UI-Tests)", False, f"{TESTS.name} fehlt — bauen")]
    xml = OUT / "ui_tests.xml"
    env = dict(os.environ, LUMIVIZ_UI_SCHNAPPSCHUSS=str(OUT / "ui"))
    measurement_run.run([str(TESTS), "-tc=PaletteUi*", "-r=junit", f"--out={xml}"],
                   capture_output=True, text=True, encoding="utf-8", errors="replace",
                   timeout=600, env=env)
    if not xml.exists():
        return [Result("A/C", "(UI-Tests)", False, "kein Testbericht entstanden")]
    out = []
    for tc in ET.parse(xml).getroot().iter("testcase"):
        name = tc.get("name", "")
        # „PaletteUi A12: …" = Kettenbaum allein, „PaletteUi Panel A12: …" =
        # echtes Panel mit Host (zaehlt an der Kette) — beide behalten ihr Etikett
        m = re.match(r"PaletteUi ([^:]*):\s*(.*)", name)
        point, was = (m.group(1), m.group(2)) if m else (name, "")
        if not point.startswith("Panel") and point[:3] in ("A12", "A13", "A14", "A16"):
            point = "Baum " + point
        error_text = list(tc.iter("failure")) + list(tc.iter("error"))
        count = f"{len(error_text)} Fehler: " + error_text[0].get("message", "")[:120] if error_text else ""
        out.append(Result(point, was, not error_text, count))
    return out


def main() -> int:
    if not EXE.exists():
        print(f"ERROR: {EXE} is missing — build Release-clang")
        return 2
    choice = {a.upper() for a in sys.argv[1:]}
    OUT.mkdir(parents=True, exist_ok=True)
    ui = [] if choice else ui_tests()
    for e in ui:
        print(f"  {'OK  ' if e.ok else 'FAIL'} {e.id_:6s} {e.was} {e.numbers}", flush=True)
    results = []
    for s in SPOT_CHECKS:
        if choice and s.id_ not in choice:
            continue
        try:
            e = s.check(s)
        except Exception as ex:  # noqa: BLE001 — je Stichprobe weiter
            e = Result(s.id_, "(Fehler)", False, str(ex).splitlines()[0])
        results.append(e)
        print(f"  {'OK  ' if e.ok else 'FAIL'} {e.id_:6s} {e.was} — {e.numbers}", flush=True)
    with (OUT / "report.md").open("w", encoding="utf-8") as f:
        f.write("# Sichttest S79/S80 — automatischer Stand\n\n")
        f.write("Protokoll mit Handrest: `projects/apps/LumiViz/docs/"
                "Sichttest_Protokoll_S79.md`.\n\n")
        if ui:
            f.write(f"## Teile A und C — UI-Tests (`test_PaletteUi`)\n\n"
                    f"Offscreen, Palette und echtes MultiEffectPanel mit Host. "
                    f"Widget-Screenshots: `ui/`.\n\n")
            f.write("| Punkt | Was | Urteil | Meldung |\n|---|---|---|---|\n")
            for e in ui:
                f.write(f"| {e.id_} | {e.was} | {'✅' if e.ok else '❌'} | {e.numbers} |\n")
            f.write("\n")
        f.write("## Teile B und D — Ketten-Stichproben\n\n")
        f.write(f"`AvsStandalone`, {SIZE}, Beat alle {BEAT} Frames, synthetisches Signal.\n\n")
        f.write("| Punkt | Was | Urteil | Zahlen | Kontaktbogen |\n|---|---|---|---|---|\n")
        for e in results:
            f.write(f"| {e.id_} | {e.was} | {'✅' if e.ok else '❌'} | {e.numbers} | "
                    f"{e.bow} |\n")
    all_ = ui + results
    failures = sum(not e.ok for e in all_)
    print(f"\n{len(all_) - failures}/{len(all_)} passed "
          f"(UI {len(ui)}, spot checks {len(results)}) — {OUT / 'report.md'}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
