# -*- coding: utf-8 -*-
"""Module matrix run (S47): all matrix/ presets through the AvsRef comparison,
ALWAYS in at least two sizes (default 320x240 + 740x460),
deterministic beat.

Usage:
  python run_matrix.py                 # whole matrix
  python run_matrix.py 29 43           # only effect folders starting with these
  python run_matrix.py --frames 120
  python run_matrix.py --formate aspekt,monitor   # formats instead of the two sizes (S81)

Result: out/matrix_compare/report.md — one line per preset with the
metrics of ALL sizes/formats; verdict = worst format, plus the
format verdict (FORMATABHAENGIG as in compare_avsref.py). Montages are stored
per size under out/matrix_compare/<size>/montage/.
"""
import argparse
import sys
from pathlib import Path

import compare_avsref as ca

ROOT = Path(__file__).parent
SIZES = ("320x240", "740x460")   # Rule S46: ALWAYS two sizes


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("prefixes", nargs="*",
                    help="only matrix/ folders with this prefix (e.g. 29)")
    ap.add_argument("--frames", type=int, default=120)
    ap.add_argument("--beat-period", type=int, default=20)
    ap.add_argument("--formate", default=None,
                    help="S81: these formats instead of the two default sizes "
                         "(building blocks as in compare_avsref.py: aspekt, monitor, "
                         "monitor:DISPLAYn, WxH; asset/calibration/messlauf.py)")
    ap.add_argument("--out", type=Path,
                    default=ROOT / "../../../out/matrix_compare")
    args = ap.parse_args()

    presets = sorted((ROOT / "matrix").glob("*/*.avs"))
    if args.prefixes:
        presets = [p for p in presets
                   if any(p.parent.name.startswith(pre) for pre in args.prefixes)]
    if not presets:
        print("ERROR: no matrix presets — run make_matrix_presets.py first")
        return 2

    sizes = list(SIZES)
    if args.formate:
        try:
            sizes = [g for _label, g in ca.measurement_run.resolve_formats(args.formate)]
        except ValueError as e:
            print(f"ERROR: {e}")
            return 2
        if len(sizes) < 2:
            print("ERROR: --formate needs at least two formats "
                  "(rule S46: never only one size)")
            return 2

    out: Path = args.out.resolve()
    rows = []
    failures = 0
    for avs in presets:
        rel = f"{avs.parent.name}/{avs.name}"
        per_size = {}
        for size in sizes:
            sdir = out / size
            (sdir / "ref").mkdir(parents=True, exist_ok=True)
            (sdir / "lumi").mkdir(exist_ok=True)
            (sdir / "montage").mkdir(exist_ok=True)
            try:
                # Render via the ASCII-safe path (AvsRef is ANSI, see
                # compare_avsref.ascii_safe); the original name stays in the report.
                src = ca.ascii_safe(avs, out / "_ascii")
                ref = ca.load_rgb(ca.run_ref(src, args.frames, size,
                                             sdir / "ref", args.beat_period))
                lumi = ca.load_rgb(ca.run_lumi(src, args.frames, size,
                                               sdir / "lumi", args.beat_period))
                # S81: both sides must deliver EXACTLY the format
                ca.check_size(ref, size, "AvsRef")
                ca.check_size(lumi, size, "AvsStandalone")
                d = ca.compare(ref, lumi)
                # Area verdict (S59): the mean metric lies for thin
                # content — the never-ported Dot Fountain measured 0.002,
                # because both images were predominantly black (S53/S57).
                # Therefore additionally: how do the LUMINOUS areas
                # differ? `amount` = relative deviation of the pixel count,
                # `coverage` = intersection/union (0 = somewhere else entirely).
                ref_an = ca.luma(ref) > (8.0 / 255.0)
                lumi_an = ca.luma(lumi) > (8.0 / 255.0)
                n_ref = int(ref_an.sum())
                n_lumi = int(lumi_an.sum())
                d["menge"] = (abs(n_ref - n_lumi) / max(n_ref, 1)
                              if max(n_ref, n_lumi) > 0 else 0.0)
                union_count = int((ref_an | lumi_an).sum())
                d["deckung"] = (int((ref_an & lumi_an).sum()) / union_count
                                if union_count > 0 else 1.0)
                ca.montage(ref, lumi, sdir / "montage" / f"{avs.stem}_{avs.parent.name}.png")
                per_size[size] = d
            except Exception as e:  # noqa: BLE001 — carry on per preset
                per_size[size] = None
                print(f"  ERROR  {rel} @{size}: {e}")
        if any(v is None for v in per_size.values()):
            failures += 1
            rows.append((rel, per_size, "FEHLER", "–"))
            continue
        # Format verdict (S81), same logic as compare_avsref.formatbericht
        maes = [v["mae"] for v in per_size.values()]
        if min(maes) <= ca.OK_MAE and max(maes) > ca.FINDING_MAE:
            format_verdict = "FORMATABHAENGIG"
        else:
            format_verdict = f"Spanne {max(maes) - min(maes):.3f}"
        worst_dmean = max(v["d_mean"] for v in per_size.values())
        worst_mae = max(v["mae"] for v in per_size.values())
        worst_dml = max(v["d_maxluma"] for v in per_size.values())
        worst_amount = max(v["menge"] for v in per_size.values())
        worst_coverage = min(v["deckung"] for v in per_size.values())
        # Thresholds of the area check deliberately coarse (rand() effects
        # shift individual pixels): amount ±25 %, coverage >= 0.5. The
        # unported Dot Fountain would have measured amount ~0.8 / coverage ~0.1
        # here — the line was nevertheless "green" with 0.002 MAE.
        verdict = ("OK" if (worst_dmean <= 0.02 and worst_dml <= 0.10
                           and worst_mae <= 0.03 and worst_amount <= 0.25
                           and worst_coverage >= 0.5) else "PRUEFEN")
        rows.append((rel, per_size, verdict, format_verdict))
        parts = " · ".join(
            f"{s}: dMean={v['d_mean']:.3f} MAE={v['mae']:.3f}"
            for s, v in per_size.items())
        print(f"  {verdict:7s} {rel}  {parts}  amount={worst_amount:.2f} "
              f"coverage={worst_coverage:.2f}  {format_verdict}")

    report = out / "report.md"
    with report.open("w", encoding="utf-8") as f:
        f.write(f"# Modul-Matrix — {args.frames} Frames, Beat alle "
                f"{args.beat_period}, Groessen {' + '.join(sizes)}\n\n")
        f.write("| Preset | " + " | ".join(
            f"{s} dMean/dMaxLuma/MAE" for s in sizes)
            + " | Urteil | Format-Urteil |\n")
        f.write("|---|" + "---|" * (len(sizes) + 2) + "\n")
        for rel, per_size, verdict, format_verdict in rows:
            cells = []
            for s in sizes:
                v = per_size.get(s)
                cells.append("–" if v is None else
                             f"{v['d_mean']:.3f} / {v['d_maxluma']:.3f} / "
                             f"{v['mae']:.3f}")
            f.write(f"| {rel} | " + " | ".join(cells)
                    + f" | {verdict} | {format_verdict} |\n")
        f.write("\nMontagen: `<size>/montage/` — Urteil = schlechteste "
                "Groesse. rand()-Effekte (Scatter/Grain/Starfield/Particle) "
                "sind nicht bit-stabil: dort zaehlt die Montage.\n"
                f"Format-Urteil: FORMATABHAENGIG = MAE <= {ca.OK_MAE} in "
                f"einem, > {ca.FINDING_MAE} in einem anderen Format.\n")
    print(f"\nReport: {report}")
    dependent_count = sum(1 for r in rows if r[3] == "FORMATABHAENGIG")
    print(f"{dependent_count} format-dependent")
    ok = sum(1 for r in rows if r[2] == "OK")
    print(f"{ok}/{len(rows)} OK, {len(rows) - ok} to check"
          f" (davon {failures} errors)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
