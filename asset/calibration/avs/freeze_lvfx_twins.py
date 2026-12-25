# -*- coding: utf-8 -*-
"""Creates or checks the .lvfx twins of the calibration .avs.

Every .avs gets an .lvfx with an identical base name: the translated chain
printed by AvsStandalone --dump (pure chainToJson — exactly the format that
loadChainFile reads). The frozen twins are the parser/translator test bench:
if the translation of an .avs changes, --verify reports it (intended for
fixes -> refreeze the twin after review, unintended = regression).

Usage:
  python freeze_lvfx_twins.py            # create missing twins
  python freeze_lvfx_twins.py --refreeze # refreeze all twins
  python freeze_lvfx_twins.py --verify   # diff the dump against the twins (CI mode)

Note: AvsStandalone needs a VISIBLE window (rule session 44) —
windows flash up briefly during the run.
"""
import json
import sys
from pathlib import Path

# Console to UTF-8: preset names contain non-ASCII, cp1252 would throw an
# exception on output and take the run down with it (finding S50).
for _stream in (sys.stdout, sys.stderr):
    if hasattr(_stream, "reconfigure"):
        _stream.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).parent
# Shared building blocks (S81): start without a console window
sys.path.insert(0, str(ROOT.parent))
import measurement_run  # noqa: E402
EXE = (ROOT / "../../../out/build/windows-ninja-release-clang/exec/AvsStandalone/"
       "bin/Release/AvsStandalone.exe").resolve()


def dump_chain(avs: Path) -> dict:
    """Load a preset, extract the [Chain] JSON from stdout."""
    proc = measurement_run.run(
        [str(EXE), str(avs), "--dump", "--auto", "--frames", "2",
         "--size", "320x240"],
        capture_output=True, text=True, encoding="utf-8", errors="replace",
        timeout=120)
    out = proc.stdout
    start = out.find("[Chain]")
    if start < 0:
        raise RuntimeError(f"{avs.name}: no [Chain] block in the dump\n{out}")
    start = out.index("\n", start) + 1
    end = out.find("[Standalone]", start)
    text = out[start:end if end > 0 else len(out)].strip()
    warnings = [ln for ln in out.splitlines()
                if ln.startswith("[Import]") and "ℹ" not in ln]
    for w in warnings:
        print(f"    WARNING {avs.name}: {w}")
    return json.loads(text)


def canonical(obj: dict) -> str:
    return json.dumps(obj, indent=2, sort_keys=True, ensure_ascii=False)


def main() -> int:
    refreeze = "--refreeze" in sys.argv
    verify = "--verify" in sys.argv
    if not EXE.exists():
        print(f"ERROR: AvsStandalone.exe is missing: {EXE}")
        return 2

    presets = sorted(ROOT.glob("s*/**/*.avs")) + sorted(ROOT.glob("matrix/**/*.avs"))
    if not presets:
        print("ERROR: no .avs found — run make_calibration_presets.py first")
        return 2

    failures = 0
    for avs in presets:
        twin = avs.with_suffix(".lvfx")
        rel = avs.relative_to(ROOT)
        if verify:
            if not twin.exists():
                print(f"  MISSING {rel.with_suffix('.lvfx')}")
                failures += 1
                continue
            current = canonical(dump_chain(avs))
            frozen = canonical(json.loads(twin.read_text(encoding="utf-8")))
            if current != frozen:
                print(f"  DIFF {rel} — translation deviates from the twin")
                failures += 1
            else:
                print(f"  ok   {rel}")
        else:
            if twin.exists() and not refreeze:
                print(f"  skipped (exists): {rel.with_suffix('.lvfx')}")
                continue
            chain = dump_chain(avs)
            twin.write_text(canonical(chain) + "\n", encoding="utf-8")
            print(f"  frozen: {rel.with_suffix('.lvfx')}")

    if verify:
        print(f"\n{'GREEN' if failures == 0 else 'RED'}: "
              f"{len(presets) - failures}/{len(presets)} twins match")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
