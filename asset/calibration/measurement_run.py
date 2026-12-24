# -*- coding: utf-8 -*-
"""Gemeinsame Bausteine der Referenzlaeufe (S81) — MilkDrop und AVS.

1. **Start ohne Konsolenfenster.** Die Skripte laufen oft aus einer Umgebung
   ohne eigene Konsole (Claude-Shell, geplante Aufgaben). Dann gibt Windows
   JEDEM gestarteten Konsolenprogramm (MilkdropRef, AvsRef, die Standalones)
   ein neues, sichtbares Konsolenfenster — am Standardort, unabhaengig von
   `LUMIVIZ_REF_BILDSCHIRM`. Die Ausgabe fangen die Skripte ohnehin ab; die
   Fenster zeigen nichts. `run()` startet deshalb IMMER mit
   `CREATE_NO_WINDOW`. Die Renderfenster (GUI) bleiben sichtbar.

2. **Formate.** Mehrere Frame-Marken trennen Phasenversatz von echtem
   Fehler; mehrere FORMATE trennen Fehler im Umgang mit dem Seitenverhaeltnis
   von allen anderen (Befund S81: Custom-Waves ohne `m_fInvAspectY` —
   quadratisch 0,003, 4:3 0,122). Die Aspekt-Reihe haelt die **Pixelzahl**
   ungefaehr gleich (~307 000 wie 640×480), damit sich nur die Form aendert,
   nicht die Groesse; alle Kanten sind Vielfache von 16 (der MilkDrop-Kern
   rundet seinen Puffer sonst, z. B. 734 → 736). Groesse ist eine EIGENE
   Achse: `monitor` = die physische Aufloesung des Monitors aus
   `LUMIVIZ_REF_BILDSCHIRM` — dort zeigen sich Fehler, die an festen
   Pixelmassen haengen (Versatz, Blur-Radius, Punktgroesse, Rundung krummer
   Kanten).
"""
from __future__ import annotations

import contextlib
import os
import subprocess
import sys

# Ohne Konsole starten (nur Windows kennt das Flag)
WITHOUT_CONSOLE = ({"creationflags": subprocess.CREATE_NO_WINDOW}
                if os.name == "nt" else {})


def run(cmd, **kw) -> subprocess.CompletedProcess:
    """`subprocess.run` ohne Konsolenfenster — fuer JEDEN Werkzeugstart."""
    flags = kw.pop("creationflags", 0)
    return subprocess.run(cmd, creationflags=flags | WITHOUT_CONSOLE.get("creationflags", 0),
                          **kw)


# --- Grafikkarte (S81) ------------------------------------------------------------------
# Referenz UND Pruefling laufen auf DERSELBEN Karte (Vorgabe Patrik). Anlass:
# der MilkDrop-Kern paart ps_3_0 mit vs_1_1; die Radeon 610M zeichnet solche
# Presets gar nicht (Helix, Beauty, Starfield-edit — „stumm" seit S75), die
# 4090 schon. Standard ist die 4090; `610m` bei Bedarf.
#   Name -> (Kennung im Adapternamen, Windows-GpuPreference)
CARDS = {
    "4090": ("4090", 2),   # Hohe Leistung
    "610m": ("610M", 1),   # Energiesparen
}
GPU_KEY = r"Software\Microsoft\DirectX\UserGpuPreferences"


def check_python() -> None:
    """Die Store-Fassung von Python reicht den GPU-Eintrag NICHT an gestartete
    Prozesse weiter (Paket-Kontext, S81) — die Karte waere dann Zufall."""
    if "WindowsApps" in sys.executable:
        raise SystemExit(
            "ERROR: Store Python (" + sys.executable + ") does not pass the GPU choice "
            "on to the tools. Start with the normal Python, "
            r"z. B. C:\Users\patri\AppData\Local\Programs\Python\Python312\python.exe")


def gpu_entry(exe: str) -> str | None:
    """Aktueller UserGpuPreferences-Wert fuer `exe` (None = kein Eintrag)."""
    import winreg
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, GPU_KEY) as k:
            return winreg.QueryValueEx(k, exe)[0]
    except OSError:
        return None


def set_gpu_entry(exe: str, number_value: str | None) -> None:
    """Eintrag setzen (`"GpuPreference=2;"`) oder mit None loeschen."""
    import winreg
    with winreg.CreateKey(winreg.HKEY_CURRENT_USER, GPU_KEY) as k:
        if number_value is None:
            with contextlib.suppress(OSError):
                winreg.DeleteValue(k, exe)
        else:
            winreg.SetValueEx(k, exe, 0, winreg.REG_SZ, number_value)


@contextlib.contextmanager
def keep_awake():
    """Standby verhindern, solange der Block laeuft (S81) — wie ein
    Videoplayer, ueber SetThreadExecutionState; endet mit dem Block bzw. dem
    Prozess. Vorsorge: ein Messlauf soll nicht in den Standby fallen. (Der
    Absturz vom 29.09. 16:21 war KEIN Standby-Fall — kein Kernel-Power-506
    davor, Standby erst nach 60 min; er geschah im Betrieb unter Last.)"""
    if os.name != "nt":
        yield
        return
    import ctypes
    es_continuous, es_system_required = 0x80000000, 0x00000001
    ctypes.windll.kernel32.SetThreadExecutionState(es_continuous | es_system_required)
    try:
        yield
    finally:
        ctypes.windll.kernel32.SetThreadExecutionState(es_continuous)


# CPU-Werte aus LibreHardwareMonitor (S81): dessen Webserver liefert
# /data.json, wenn er laeuft (Options → Remote Web Server, als Administrator
# gestartet — sonst fehlen die CPU-Sensoren). Spalte → SensorId.
LHM_URL = "http://localhost:8085/data.json"
LHM_SENSORS = {
    "cpu_tctl_C": "/amdcpu/0/temperature/2",
    "cpu_package_W": "/amdcpu/0/power/0",
    "cpu_last_pct": "/amdcpu/0/load/0",
    "gpu_hotspot_C": "/gpu-nvidia/0/temperature/2",
    # S82: je CCD — Tctl zeigt nur den heisseren (Kernwahl `kerne()`)
    "ccd1_C": "/amdcpu/0/temperature/3",
    "ccd2_C": "/amdcpu/0/temperature/4",
}
LHM_COLUMNS = list(LHM_SENSORS)


def lhm_values() -> list[str]:
    """Aktuelle LHM-Werte in LHM_SPALTEN-Reihenfolge; leer, wenn LHM fehlt."""
    import json
    import urllib.request
    try:
        with urllib.request.urlopen(LHM_URL, timeout=2) as response:
            data = json.load(response)
    except Exception:  # noqa: BLE001 — LHM laeuft nicht: Spalten bleiben leer
        return [""] * len(LHM_COLUMNS)
    found: dict[str, str] = {}

    def walk(nodes):
        sid = nodes.get("SensorId")
        if sid:
            found[sid] = str(nodes.get("Value", "")).split(" ")[0].replace(",", ".")
        for kind in nodes.get("Children", []):
            walk(kind)

    walk(data)
    return [found.get(sid, "") for sid in LHM_SENSORS.values()]


@contextlib.contextmanager
def gpu_log(target_path):
    """NVIDIA-Karte je Sekunde mitschreiben (S81), solange der Block laeuft.

    Anlass: Absturz mitten im Kalibrierlauf (29.09. 16:21, Kernel-Power 41
    ohne Bugcheck — hart abgeschaltet, kein Protokoll). Windows fuehrt keinen
    Temperaturverlauf; diese CSV ueberlebt einen Absturz bis zur letzten
    Zeile. Ohne nvidia-smi: stiller Verzicht."""
    import shutil as _sh
    import threading
    exe = _sh.which("nvidia-smi")
    if not exe:
        yield False
        return
    # Je Sekunde EINE Abfrage, Zeile sofort auf die Platte (flush + fsync) —
    # `nvidia-smi -l -f` puffert und verliert beim Beenden bzw. Absturz alles
    field_list = ("timestamp,temperature.gpu,power.draw,clocks.gr,utilization.gpu,"
              "pstate,clocks_throttle_reasons.active")
    stop = threading.Event()

    def write_out():
        with open(target_path, "w", encoding="utf-8") as f:
            f.write(field_list + "," + ",".join(LHM_COLUMNS) + "\n")
            while not stop.is_set():
                with contextlib.suppress(Exception):
                    row = subprocess.run(
                        [exe, f"--query-gpu={field_list}", "--format=csv,noheader"],
                        capture_output=True, text=True, timeout=5,
                        **WITHOUT_CONSOLE).stdout.strip()
                    if row:
                        f.write(row + "," + ",".join(lhm_values()) + "\n")
                        f.flush()
                        os.fsync(f.fileno())
                stop.wait(1.0)

    thread = threading.Thread(target=write_out, daemon=True)
    thread.start()
    try:
        yield True
    finally:
        stop.set()
        thread.join(timeout=10)


# --- Kerne (S82) ------------------------------------------------------------------------
# Windows legt die (leichte, fast einfaedige) Last der Werkzeuge auf die
# Vorzugskerne von CCD1; der laeuft an der Regelgrenze (97–99 °C), CCD2 bleibt
# bei 66–70 °C, und Tctl meldet den heisseren. `kerne("ccd2")` beschraenkt den
# Harness-Prozess — gestartete Werkzeuge ERBEN die Affinitaet (CreateProcess).
# Die CCDs kommen aus den L3-Caches (je CCD einer), nicht aus festen Nummern.
CORES_CHOICE = ("alle", "ccd1", "ccd2")


def ccd_masks() -> list[int]:
    """Affinitaetsmasken der L3-Caches (Prozessorgruppe 0), aufsteigend —
    auf dem Ryzen 9 7945HX = [CCD1, CCD2]. Leer ausserhalb von Windows."""
    if os.name != "nt":
        return []
    import ctypes
    import struct
    k32 = ctypes.windll.kernel32
    relation_cache = 2
    length = ctypes.c_uint32(0)
    k32.GetLogicalProcessorInformationEx(relation_cache, None, ctypes.byref(length))
    buffer = ctypes.create_string_buffer(length.value)
    if not k32.GetLogicalProcessorInformationEx(relation_cache, buffer,
                                                ctypes.byref(length)):
        return []
    data, pos, masks = buffer.raw, 0, []
    while pos < length.value:
        _, image_size = struct.unpack_from("<II", data, pos)
        # CACHE_RELATIONSHIP: Level @+8 · GroupMask.Mask @+40 · Group @+48
        velocity_level = data[pos + 8]
        mask, group = struct.unpack_from("<QH", data, pos + 40)
        if velocity_level == 3 and group == 0:
            masks.append(mask)
        pos += image_size
    return sorted(masks)


def mask_text(mask: int) -> str:
    """Maske → „16–31" (zusammenhaengend) bzw. Liste."""
    bits = [i for i in range(64) if mask >> i & 1]
    if bits and bits == list(range(bits[0], bits[-1] + 1)):
        return f"{bits[0]}–{bits[-1]}"
    return ",".join(map(str, bits))


@contextlib.contextmanager
def kerne(name: str):
    """Harness (und damit alle Werkzeuge) fuer die Dauer des Blocks auf
    `name` beschraenken; liefert die Beschreibung fuer Log und Bericht."""
    if name not in CORES_CHOICE:
        raise ValueError(f"unknown core choice '{name}' (bekannt: {', '.join(CORES_CHOICE)})")
    if name == "alle" or os.name != "nt":
        yield "alle (Windows verteilt)"
        return
    masks = ccd_masks()
    number = int(name[-1])
    if len(masks) < number:
        raise SystemExit(f"ERROR: --kerne {name}, but only {len(masks)} L3 cache(s) found")
    import ctypes
    k32 = ctypes.windll.kernel32
    k32.GetCurrentProcess.restype = ctypes.c_void_p
    self = ctypes.c_void_p(k32.GetCurrentProcess())
    old, system = ctypes.c_size_t(), ctypes.c_size_t()
    k32.GetProcessAffinityMask(self, ctypes.byref(old), ctypes.byref(system))
    fresh = masks[number - 1]
    if not k32.SetProcessAffinityMask(self, ctypes.c_size_t(fresh)):
        raise SystemExit(f"ERROR: affinity {name} ({mask_text(fresh)}) cannot be set")
    try:
        yield f"{name} (Prozessoren {mask_text(fresh)})"
    finally:
        k32.SetProcessAffinityMask(self, old)


@contextlib.contextmanager
def karte(name: str, exes: list[str]):
    """Alle `exes` fuer die Dauer des Laufs auf die Karte `name` stellen und
    danach den vorherigen Stand wiederherstellen. Die Windows-Pfade muessen
    exakt stimmen (Backslashes, absoluter Pfad) — der Eintrag ist der Pfad."""
    if name not in CARDS:
        raise ValueError(f"unknown card '{name}' (bekannt: {', '.join(CARDS)})")
    paths = [str(os.path.abspath(e)).replace("/", "\\") for e in exes]
    previous = {p: gpu_entry(p) for p in paths}
    for p in paths:
        set_gpu_entry(p, f"GpuPreference={CARDS[name][1]};")
    try:
        yield CARDS[name][0]
    finally:
        for p, old in previous.items():
            set_gpu_entry(p, old)


# Aspekt-Reihe: ~gleiche Pixelzahl, Kanten Vielfache von 16. Reihenfolge =
# Berichtsspalten; das erste Format ist die quadratische Kontrolle.
ASPECT_FORMATS = [
    ("1:1", "560x560"),
    ("4:3", "640x480"),
    ("16:9", "736x416"),
    ("3,4:1", "1024x304"),   # Streifen wie DISPLAY2 (2560×734)
    ("3:4 hoch", "480x640"),
]


def monitor_size(name: str | None = None) -> str | None:
    """Physische Aufloesung „WxH" des Monitors `name` (Vorgabe:
    `LUMIVIZ_REF_BILDSCHIRM`; Geraetename `DISPLAYn` oder Index)."""
    name = name or os.environ.get("LUMIVIZ_REF_BILDSCHIRM", "")
    if os.name != "nt" or not name:
        return None
    import ctypes
    from ctypes import wintypes
    user32 = ctypes.windll.user32
    try:  # physische Pixel, nicht die DPI-virtualisierten
        user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
    except (AttributeError, OSError):
        pass

    class Info(ctypes.Structure):
        _fields_ = [("cb", wintypes.DWORD), ("mon", wintypes.RECT),
                    ("arbeit", wintypes.RECT), ("flags", wintypes.DWORD),
                    ("geraet", ctypes.c_wchar * 32)]

    list_ = []
    proto = ctypes.WINFUNCTYPE(ctypes.c_int, wintypes.HMONITOR, wintypes.HDC,
                               ctypes.POINTER(wintypes.RECT), wintypes.LPARAM)

    def collect(h, _dc, _r, _l):
        i = Info()
        i.cb = ctypes.sizeof(Info)
        if user32.GetMonitorInfoW(h, ctypes.byref(i)):
            list_.append((i.device.replace("\\\\.\\", "").upper(),
                          i.mon.right - i.mon.left, i.mon.bottom - i.mon.top))
        return 1

    user32.EnumDisplayMonitors(None, None, proto(collect), 0)
    wish = name.upper().replace("\\\\.\\", "")
    for device, w, h in list_:
        if device == wish:
            return f"{w}x{h}"
    if wish.isdigit() and int(wish) < len(list_):
        _, w, h = list_[int(wish)]
        return f"{w}x{h}"
    return None


def resolve_formats(text: str) -> list[tuple[str, str]]:
    """`--formate`-Wert → [(Bezeichnung, "WxH")].

    Bausteine (Komma-getrennt, frei kombinierbar):
    - `aspekt`  — die Aspekt-Reihe oben
    - `monitor` — physische Groesse des Monitors aus LUMIVIZ_REF_BILDSCHIRM
    - `monitor:DISPLAY1` — physische Groesse eines bestimmten Monitors
    - `WxH`     — ein festes Format
    """
    formats: list[tuple[str, str]] = []
    for part in (t.strip() for t in text.split(",") if t.strip()):
        low = part.lower()
        if low == "aspekt":
            formats += ASPECT_FORMATS
        elif low.startswith("monitor"):
            name = part.split(":", 1)[1] if ":" in part else None
            image_size = monitor_size(name)
            if image_size is None:
                raise ValueError(f"--formate {part}: monitor not found "
                                 "(LUMIVIZ_REF_BILDSCHIRM set?)")
            formats.append((f"Monitor {name or os.environ.get('LUMIVIZ_REF_BILDSCHIRM')}",
                            image_size))
        elif "x" in low:
            formats.append((part, part))
        else:
            raise ValueError(f"--formate: unknown building block '{part}'")
    # Doppelte Formate nur einmal messen
    seen, unique = set(), []
    for label, image_size in formats:
        if image_size not in seen:
            seen.add(image_size)
            unique.append((label, image_size))
    return unique
