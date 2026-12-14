"""Bitstreams eines BFH-arbor-Eintrags nennen: python bfh_dateien.py <uuid> [<uuid> ...]"""
import json, sys, urllib.request

def hole(url):
    req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0 (research client)"})
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.loads(r.read().decode("utf-8"))

for uuid in sys.argv[1:]:
    b = hole(f"https://arbor.bfh.ch/server/api/core/items/{uuid}/bundles")
    for bu in b["_embedded"]["bundles"]:
        if bu["name"] != "ORIGINAL":
            continue
        bs = hole(bu["_links"]["bitstreams"]["href"])
        for s in bs["_embedded"]["bitstreams"]:
            print(uuid, "|", s["name"], "|", s.get("sizeBytes"), "|", s["_links"]["content"]["href"])
