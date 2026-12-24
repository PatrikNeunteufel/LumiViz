# -*- coding: utf-8 -*-
"""Shared building blocks of the reference runs (S81) — MilkDrop and AVS.

1. **Start without a console window.** The scripts often run from an environment
   without a console of its own (Claude shell, scheduled tasks). Windows then gives
   EVERY console program started (MilkdropRef, AvsRef, the standalones)
   a new, visible console window — at the default place, regardless of
   `LUMIVIZ_REF_BILDSCHIRM`. The scripts capture the output anyway; the
   windows show nothing. `run()` therefore ALWAYS starts with
   `CREATE_NO_WINDOW`. The render windows (GUI) stay visible.

2. **Formats.** Several frame markers separate a phase offset from a real
   error; several FORMATS separate errors in handling the aspect ratio
   from all others (finding S81: custom waves without `m_fInvAspectY` —
   square 0.003, 4:3 0.122). The aspect series keeps the **pixel count**
   roughly the same (~307,000 like 640×480), so that only the shape changes,
   not the size; all edges are multiples of 16 (otherwise the MilkDrop core
   rounds its buffer, e.g. 734 → 736). Size is an axis of its OWN:
   `monitor` = the physical resolution of the monitor from
   `LUMIVIZ_REF_BILDSCHIRM` — that is where errors show up that depend on fixed
   pixel dimensions (offset, blur radius, point size, rounding of odd
   edges).
"""
from __future__ import annotations

import contextlib
import os
import subprocess
import sys

# Start without a console (only Windows knows the flag)
WITHOUT_CONSOLE = ({"creationflags": subprocess.CREATE_NO_WINDOW}
                if os.name == "nt" else {})


def run(cmd, **kw) -> subprocess.CompletedProcess:
    """`subprocess.run` without a console window — for EVERY tool start."""
    flags = kw.pop("creationflags", 0)
    return subprocess.run(cmd, creationflags=flags | WITHOUT_CONSOLE.get("creationflags", 0),
                          **kw)


# --- Graphics card (S81) ---------------------------------------------------------------
# Reference AND program under test run on the SAME card (Patrik's requirement). Cause:
# the MilkDrop core pairs ps_3_0 with vs_1_1; the Radeon 610M does not draw such
# presets at all (Helix, Beauty, Starfield-edit — "silent" since S75), the
# 4090 does. The default is the 4090; `610m` on demand.
#   Name -> (id within the adapter name, Windows GpuPreference)
CARDS = {
    "4090": ("4090", 2),   # High performance
    "610m": ("610M", 1),   # Power saving
}
GPU_KEY = r"Software\Microsoft\DirectX\UserGpuPreferences"


def check_python() -> None:
    """The Store version of Python does NOT pass the GPU entry on to started
    processes (package context, S81) — the card would then be random."""
    if "WindowsApps" in sys.executable:
        raise SystemExit(
            "ERROR: Store Python (" + sys.executable + ") does not pass the GPU choice "
            "on to the tools. Start with the normal Python, "
            r"z. B. C:\Users\patri\AppData\Local\Programs\Python\Python312\python.exe")


def gpu_entry(exe: str) -> str | None:
    """Current UserGpuPreferences value for `exe` (None = no entry)."""
    import winreg
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, GPU_KEY) as k:
            return winreg.QueryValueEx(k, exe)[0]
    except OSError:
        return None


def set_gpu_entry(exe: str, number_value: str | None) -> None:
    """Set the entry (`"GpuPreference=2;"`) or delete it with None."""
    import winreg
    with winreg.CreateKey(winreg.HKEY_CURRENT_USER, GPU_KEY) as k:
        if number_value is None:
            with contextlib.suppress(OSError):
                winreg.DeleteValue(k, exe)
        else:
            winreg.SetValueEx(k, exe, 0, winreg.REG_SZ, number_value)


@contextlib.contextmanager
def keep_awake():
    """Prevent standby while the block is running (S81) — like a
    video player, through SetThreadExecutionState; ends with the block or the
    process. A precaution: a measurement run must not fall into standby. (The
    crash of 29.09. 16:21 was NOT a standby case — no Kernel-Power 506
    before it, standby only after 60 min; it happened in operation under load.)"""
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


# CPU values from LibreHardwareMonitor (S81): its web server serves
# /data.json when it is running (Options → Remote Web Server, started as
# administrator — otherwise the CPU sensors are missing). Column → SensorId.
LHM_URL = "http://localhost:8085/data.json"
LHM_SENSORS = {
    "cpu_tctl_C": "/amdcpu/0/temperature/2",
    "cpu_package_W": "/amdcpu/0/power/0",
    "cpu_last_pct": "/amdcpu/0/load/0",
    "gpu_hotspot_C": "/gpu-nvidia/0/temperature/2",
    # S82: per CCD — Tctl only shows the hotter one (core selection `cores()`)
    "ccd1_C": "/amdcpu/0/temperature/3",
    "ccd2_C": "/amdcpu/0/temperature/4",
}
LHM_COLUMNS = list(LHM_SENSORS)


def lhm_values() -> list[str]:
    """Current LHM values in the order of LHM_COLUMNS; empty if LHM is missing."""
    import json
    import urllib.request
    try:
        with urllib.request.urlopen(LHM_URL, timeout=2) as response:
            data = json.load(response)
    except Exception:  # noqa: BLE001 — LHM is not running: columns stay empty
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
    """Log the NVIDIA card every second (S81) while the block is running.

    Cause: a crash in the middle of the calibration run (29.09. 16:21, Kernel-Power 41
    without a bugcheck — hard power-off, no log). Windows keeps no
    temperature history; this CSV survives a crash up to the last
    line. Without nvidia-smi: silently skipped."""
    import shutil as _sh
    import threading
    exe = _sh.which("nvidia-smi")
    if not exe:
        yield False
        return
    # ONE query per second, the line goes to disk immediately (flush + fsync) —
    # `nvidia-smi -l -f` buffers and loses everything on exit or crash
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


# --- Cores (S82) -----------------------------------------------------------------------
# Windows puts the (light, almost single-threaded) load of the tools on the
# preferred cores of CCD1; that one runs at the throttling limit (97–99 °C), CCD2 stays
# at 66–70 °C, and Tctl reports the hotter one. `cores("ccd2")` restricts the
# harness process — started tools INHERIT the affinity (CreateProcess).
# The CCDs come from the L3 caches (one per CCD), not from fixed numbers.
CORES_CHOICE = ("alle", "ccd1", "ccd2")


def ccd_masks() -> list[int]:
    """Affinity masks of the L3 caches (processor group 0), ascending —
    on the Ryzen 9 7945HX = [CCD1, CCD2]. Empty outside Windows."""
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
    """Mask → "16–31" (contiguous) or a list."""
    bits = [i for i in range(64) if mask >> i & 1]
    if bits and bits == list(range(bits[0], bits[-1] + 1)):
        return f"{bits[0]}–{bits[-1]}"
    return ",".join(map(str, bits))


@contextlib.contextmanager
def kerne(name: str):
    """Restrict the harness (and with it all tools) to `name` for the duration
    of the block; returns the description for log and report."""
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
    """Set all `exes` to the card `name` for the duration of the run and
    restore the previous state afterwards. The Windows paths must
    match exactly (backslashes, absolute path) — the path is the entry."""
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


# Aspect series: ~same pixel count, edges multiples of 16. Order =
# report columns; the first format is the square control.
ASPECT_FORMATS = [
    ("1:1", "560x560"),
    ("4:3", "640x480"),
    ("16:9", "736x416"),
    ("3,4:1", "1024x304"),   # Strip like DISPLAY2 (2560×734)
    ("3:4 hoch", "480x640"),
]


def monitor_size(name: str | None = None) -> str | None:
    """Physical resolution "WxH" of the monitor `name` (default:
    `LUMIVIZ_REF_BILDSCHIRM`; device name `DISPLAYn` or index)."""
    name = name or os.environ.get("LUMIVIZ_REF_BILDSCHIRM", "")
    if os.name != "nt" or not name:
        return None
    import ctypes
    from ctypes import wintypes
    user32 = ctypes.windll.user32
    try:  # physical pixels, not the DPI-virtualized ones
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
    """`--formate` value → [(label, "WxH")].

    Building blocks (comma-separated, freely combinable):
    - `aspekt`  — the aspect series above
    - `monitor` — physical size of the monitor from LUMIVIZ_REF_BILDSCHIRM
    - `monitor:DISPLAY1` — physical size of a particular monitor
    - `WxH`     — a fixed format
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
    # Measure duplicate formats only once
    seen, unique = set(), []
    for label, image_size in formats:
        if image_size not in seen:
            seen.add(image_size)
            unique.append((label, image_size))
    return unique
