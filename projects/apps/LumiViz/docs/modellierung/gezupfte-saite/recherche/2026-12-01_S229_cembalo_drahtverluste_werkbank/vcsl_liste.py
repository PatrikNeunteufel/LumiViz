"""Fasst die Cembalo-Dateien im VCSL-Baum (GitHub-API, abgelegt) je Ordner zusammen."""
import collections
import json
import pathlib

baum = json.loads((pathlib.Path(__file__).parent / "abrufe" / "gh_vcsl_baum.json").read_text(encoding="utf-8"))
print("truncated:", baum.get("truncated"))
je = collections.defaultdict(lambda: [0, 0, []])
for e in baum["tree"]:
    p = e["path"]
    if "arpsichord" in p and e["type"] == "blob":
        ordner = p.rsplit("/", 1)[0]
        je[ordner][0] += 1
        je[ordner][1] += e.get("size", 0)
        if len(je[ordner][2]) < 3:
            je[ordner][2].append(p.rsplit("/", 1)[1])
for o, (n, s, bsp) in sorted(je.items()):
    print(f"| {o} | {n} | {s/1e6:.1f} MB | {', '.join(bsp)} |")
