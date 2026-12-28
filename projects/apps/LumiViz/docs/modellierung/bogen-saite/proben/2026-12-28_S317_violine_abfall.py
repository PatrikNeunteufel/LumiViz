"""S317, 36-5: der Abfall der Violine ueber 4 kHz (BO12-1 a), mit und ohne abgetrennte runde Ecke der Saite, und was er am Koerper aendert.

Aufruf: python -X utf8 -B <diese Datei> messen <TU-Note-Ordner> <Iowa-Ordner>
        python -X utf8 -B <diese Datei> koerper <CNSM-Ordner> <Ziel> <Name> <4-5 kHz> <5-6> <6-8> <8-10> <ab 10>
messen:  beide Aufnahmen mit derselben Zerlegung (Zahl je Ton + Wert je Band + Ecke(n)), dB gegen 3 bis 4 kHz.
koerper: make_violin.py mit diesem Abfall in eine Kopie; gibt je Violine die Lautheit ueber den Umfang aus.
"""
import importlib.util
import os
import pathlib
import sys
from concurrent.futures import ProcessPoolExecutor

os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")

import numpy as np

HERE = pathlib.Path(__file__).parent
BANDS = [190, 300, 500, 750, 1000, 1500, 2000, 2500, 3000, 4000, 5000, 6000, 8000, 10000, 13000, 16000]
AT = BANDS.index(3000)


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, HERE / file)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def tone(job):
    """Teiltoene eines Einzeltons von TU-Note: Lage aus der Segmentliste, Grundton am Kamm (wie S315)."""
    from scipy.io import wavfile
    wav, seg, nominal = job
    rate, x = wavfile.read(wav)
    marks = {z.split()[1]: float(z.split()[0]) for z in pathlib.Path(seg).read_text().splitlines() if z.strip()}
    a, b = marks.get("C", 0.5), marks.get("D", len(x) / rate)
    mid, half = 0.5 * (a + b), min(1.0, 0.4 * (b - a))
    y = x[int((mid - half) * rate):int((mid + half) * rate)].astype(float) / 32768
    p = np.abs(np.fft.rfft(y * np.hanning(len(y)))) ** 2
    df = rate / len(y)
    trial = nominal * 2 ** (np.linspace(-60, 60, 121) / 1200)
    f0 = trial[int(np.argmax([sum(np.log(p[int(round(n * t / df)) - 1:int(round(n * t / df)) + 2].max() + 1e-20) for n in range(1, 9)) for t in trial]))]
    rows = []
    for k in range(1, int(16000 / f0) + 1):
        c = k * f0
        w = max(3 * df, min(0.012 * c, 0.3 * f0))
        i, j = int((c - w) / df), int((c + w) / df) + 2
        floor = np.median(p[max(int((c - 0.5 * f0) / df), 1):int((c + 0.5 * f0) / df) + 1]) * (j - i)
        if p[i:j].sum() > 4 * floor:
            rows.append((pathlib.Path(wav).name, c, 10 * np.log10(p[i:j].sum()) + 20 * np.log10(k), 69 + 12 * np.log2(f0 / 440), k))
    return rows


def iowa_notes(path):
    return load("h", "2026-12-28_S317_iowa_hochton.py").notes(pathlib.Path(path))


def without_corner(e, rows):
    """Wie S315: nur Zahl je Ton und Wert je Band."""
    return e.fit([(*r[:4], 1) for r in rows])[0]


def measure(tu, iowa):
    e = load("e", "2026-12-28_S317_cello_abstrahlung_ecke.py")
    e.EDGES, e.NB, e.REF = np.array(BANDS), len(BANDS) - 1, slice(4, 8)
    listing = [z.split() for z in (tu / "File_Lists" / "list_Single.txt").read_text().splitlines()[1:] if z.strip()]
    wavs = {p.name: p for p in (tu / "WAV" / "SingleSounds").rglob("*.wav")}
    segs = {p.name: p for p in (tu / "Segments" / "SingleSounds").rglob("*.txt")}
    print("dB gegen 3-4 kHz, Band ab Hz".ljust(34) + "".join(f"{b:7d}" for b in BANDS[:-1]))
    with ProcessPoolExecutor(8) as pool:
        for dyn in ("ff", "mf"):
            jobs = []
            for r in listing:
                name = r[0].replace("DPA", "BuK")
                if r[5] == dyn and name + ".wav" in wavs:
                    jobs.append((str(wavs[name + ".wav"]), str(segs.get(name + ".txt") or segs[r[0] + ".txt"]), float(r[6])))
            files = [p for p in sorted((iowa / "Violin").glob("*.aif")) if f".arco.{dyn}." in p.name]
            sets = {"TU-Note": [z for rows in pool.map(tone, jobs) for z in rows],
                    "Iowa": [z for out in pool.map(iowa_notes, map(str, files)) for z in out[4]]}
            for name, rows in sets.items():
                for label, band in (("ohne Ecke (S315)", without_corner(e, rows)), ("Ecke abgetrennt", e.fit(rows)[0])):
                    print(f"{name} {dyn} {label}".ljust(34) + "".join(f"{x:7.1f}" for x in band - band[AT]))
                print("   Ziehungsfehler".ljust(34) + "".join(f"{x:7.1f}" for x in e.bootstrap(rows, 15)))


def bodies(job):
    folder, target, key, fall = job
    sys.path.insert(0, str(HERE.parents[6] / "asset" / "loop" / "instrument_bodies"))
    import make_violin as v
    v.FALL = [(band, d) for (band, _), d in zip(v.FALL, fall)]
    v.FALL_FROM_10K = fall[4]
    name, check, _ = v.make((pathlib.Path(folder), pathlib.Path(target), key))
    L = check["loudnessOverRangeLu"]
    return f"{name:18s} Spanne {L['span']:.1f}  groesster {L['largestJump']:.1f}  mittlerer {L['meanJump']:.1f} LU  Anteil hoechstens {check['radiation']['largestRadiatedShare']}"


if __name__ == "__main__":
    if sys.argv[1] == "messen":
        measure(pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]))
    else:
        sys.path.insert(0, str(HERE.parents[6] / "asset" / "loop" / "instrument_bodies"))
        import make_violin
        target = pathlib.Path(sys.argv[3]) / sys.argv[4]
        target.mkdir(parents=True, exist_ok=True)
        fall = [float(x) for x in sys.argv[5:10]]
        with ProcessPoolExecutor(3) as pool:
            for text in pool.map(bodies, [(sys.argv[2], str(target), k, fall) for k in make_violin.VIOLINS]):
                print(sys.argv[4], text, flush=True)
