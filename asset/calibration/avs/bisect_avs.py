# -*- coding: utf-8 -*-
"""Preset bisection (S46): cumulative partial presets from any .avs.

Usage:
  python bisect_avs.py <preset.avs> <target folder>            # top level + 1st list
  python bisect_avs.py <preset.avs> <target folder> 1,2        # list at the index path
  python bisect_avs.py <preset.avs> <target folder> --solo     # EVERY node on its OWN
  python bisect_avs.py <preset.avs> <target> --solo --raster raster.avs

Creates stage_t<k>.avs (top-level prefixes), stage_l<k>.avs (first list with
only the first k children) or stage_p<k>.avs (path mode). Then run the stages
through compare_avsref.py -> first diverging stage = culprit.

SOLO MODE (--solo, instruction from Patrik S74: "check all of them separately before
you test combinations"): creates solo_t<k>.avs / solo_l<k>.avs with EXACTLY ONE
node. The cumulative stages answer "where does it start to diverge" —
but they answer it wrongly as soon as an earlier node already deviates on its
own and the metric swallows that. Exactly this happened with `10_the ring`:
stage t01 (SuperScope alone) reported MAE 0.001, although the reference is
BLACK there and we draw a line — a 1-pixel line does not move the mean.
The jump only appeared at t02 and pointed to the wrong module. Single
measurement first, then combinations. CAUTION:
stages that cut off a buffer cycle (BufferSave at the end of the list)
cannot be judged in isolation. Format: entries [id:int32][len:int32][blob];
lists (id=-2) carry a mode byte (0x80 -> +int32 mode, then extended bytes
incl. the "+4 fucked up" rule) before the child entries (r_list.cpp load_config).
"""
import struct
import sys
from pathlib import Path

SIG = b"Nullsoft AVS Preset 0.2\x1a"
DLLRENDERBASE = 16384


def parse_entries(data, pos, end):
    """Returns a list of (id, raw_bytes_of_the_whole_entry, blob_start, blob_end)."""
    entries = []
    while pos + 8 <= end:
        eid = struct.unpack_from("<i", data, pos)[0]
        hdr = pos + 4
        if eid >= DLLRENDERBASE:
            hdr += 32  # APE-Id-String
        length = struct.unpack_from("<i", data, hdr)[0]
        blob_start = hdr + 4
        blob_end = blob_start + length
        if length < 0 or blob_end > end:
            break
        entries.append((eid, data[pos:blob_end], blob_start, blob_end))
        pos = blob_end
    return entries


def list_children(data, blob_start, blob_end):
    """Splits a list blob into (prefix_bytes, child_entries)."""
    # Exactly r_list.cpp::load_config: ext = extsize+5; 6 fields while
    # rel<ext, then 2 fields while rel<ext-4 ("+4 cause we fucked up").
    pos = blob_start
    b0 = data[pos]
    pos += 1
    if b0 & 0x80:
        mode = struct.unpack_from("<i", data, pos)[0]
        pos += 4
        ext = ((mode >> 24) & 0xFF) + 5
        rel = 5
        for _ in range(6):
            if rel < ext:
                rel += 4
        for _ in range(2):
            if rel < ext - 4:
                rel += 4
        pos = blob_start + rel
    prefix = data[blob_start:pos]
    return prefix, parse_entries(data, pos, blob_end)


def build_list_entry(prefix, child_blobs):
    body = prefix + b"".join(child_blobs)
    return struct.pack("<i", -2) + struct.pack("<i", len(body)) + body


def bisect_path(data, root_mode, top, path, out):
    """Bisects the children of the list at the index path (e.g. [1, 2]):
    the outer structure stays, the target list gets only the first k children."""
    # Descend to the target, remembering (prefix_entries, list_prefix, kids) per level
    levels = []
    entries = top
    for idx in path:
        eid, raw, bs, be = entries[idx]
        assert eid == -2, f"Pfad-Index {idx} ist keine Liste (id={eid})"
        lp, kids = list_children(data, bs, be)
        levels.append((entries, idx, lp))
        entries = kids
    target_kids = entries
    print(f"Target list @{path}: {len(target_kids)} Kinder: "
          f"{[k[0] for k in target_kids]}")
    for k in range(1, len(target_kids) + 1):
        # Build the target list with k children, then wrap it backwards
        inner = build_list_entry(levels[-1][2], [c[1] for c in target_kids[:k]])
        for entries_lvl, idx, lp in reversed(levels[:-1]):
            siblings = [e[1] for e in entries_lvl[:idx]] + [inner]
            inner = build_list_entry(lp, siblings)
        top_entries, top_idx, _ = levels[0]
        if len(levels) == 1:
            body = b"".join(e[1] for e in top[:top_idx]) + inner
        else:
            body = b"".join(e[1] for e in top[:levels[0][1]]) + inner
        (out / f"stage_p{k:02d}.avs").write_bytes(SIG + root_mode + body)


def solo_stages(data, root_mode, top, out, grid=b""):
    """ONE preset per node, containing only that node.

    Top-level nodes go into the root preset unchanged. Children of the first
    list stay in THEIR list (with its prefix) — otherwise one would measure the
    change of blend context along with the node.

    `grid` (raw bytes of the entries from make_grid_avs.py) supplies the source.
    Without it a transform node cannot be measured: on the black starting
    surface both renderers deliver black, and the comparison reports
    0.000 — which only means "nothing to see", not "checked". In the
    single-node run of S74 this affected the majority of all nodes (instruction
    from Patrik: a predefined grid for transform nodes).

    **The grid belongs INSIDE the list, not before it.** Verified on the running
    pair (S74): placed before the list, it is no longer visible in the
    result — both renderers deliver black, the list clears the surface beneath
    it. Only as the first CHILD of the same list is the source in the same
    blend context as the node to be measured. Top-level nodes correspondingly
    get it placed before them at root level.
    """
    names = []
    for idx, (eid, raw, bs, be) in enumerate(top):
        if eid == -2:
            continue  # Lists are covered through their children
        (out / f"solo_t{idx + 1:02d}.avs").write_bytes(SIG + root_mode + grid + raw)
        names.append((f"solo_t{idx + 1:02d}", eid))
    for idx, (eid, raw, bs, be) in enumerate(top):
        if eid != -2:
            continue
        lp, kids = list_children(data, bs, be)
        for k, (kid_id, kid_raw, _, _) in enumerate(kids):
            le = build_list_entry(lp, ([grid] if grid else []) + [kid_raw])
            (out / f"solo_l{k + 1:02d}.avs").write_bytes(SIG + root_mode + le)
            names.append((f"solo_l{k + 1:02d}", kid_id))
        break
    for name, eid in names:
        print(f"  {name}.avs  <- effect id {eid}")
    return names


def main():
    src = Path(sys.argv[1])
    out = Path(sys.argv[2])
    argv = sys.argv[3:]
    solo = "--solo" in argv
    grid = b""
    if "--raster" in argv:
        i = argv.index("--raster")
        rdata = Path(argv[i + 1]).read_bytes()
        assert rdata.startswith(SIG), "Raster ist kein .avs"
        grid = rdata[len(SIG) + 1:]   # Strip signature + root mode byte
        del argv[i:i + 2]
    rest = [a for a in argv if not a.startswith("--")]
    path = [int(x) for x in rest[0].split(",")] if rest else None
    out.mkdir(parents=True, exist_ok=True)
    data = src.read_bytes()
    assert data.startswith(SIG)
    root_mode = data[len(SIG):len(SIG) + 1]
    top = parse_entries(data, len(SIG) + 1, len(data))
    print(f"Top-Level: {len(top)} Entries: {[e[0] for e in top]}")
    if solo:
        solo_stages(data, root_mode, top, out, grid)
        print("ok ->", out)
        return
    if path is not None:
        bisect_path(data, root_mode, top, path, out)
        print("ok ->", out)
        return

    # Stages T: top-level prefixes
    for k in range(1, len(top) + 1):
        body = b"".join(e[1] for e in top[:k])
        (out / f"stage_t{k:02d}.avs").write_bytes(SIG + root_mode + body)

    # Stages L: first list (id -2) with only k children, plus everything before it
    for idx, (eid, raw, bs, be) in enumerate(top):
        if eid == -2:
            prefix_entries = b"".join(e[1] for e in top[:idx])
            lp, kids = list_children(data, bs, be)
            print(f"List at top index {idx}: {len(kids)} Kinder: "
                  f"{[k[0] for k in kids]}")
            for k in range(1, len(kids) + 1):
                le = build_list_entry(lp, [c[1] for c in kids[:k]])
                (out / f"stage_l{k:02d}.avs").write_bytes(
                    SIG + root_mode + prefix_entries + le)
            break
    print("ok ->", out)


if __name__ == "__main__":
    main()
