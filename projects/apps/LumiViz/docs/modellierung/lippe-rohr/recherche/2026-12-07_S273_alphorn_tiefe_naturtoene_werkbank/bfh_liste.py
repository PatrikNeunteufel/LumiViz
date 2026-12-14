"""Liste der Treffer aus einer abgelegten BFH-arbor-API-Antwort: python bfh_liste.py <json>"""
import json, sys

d = json.load(open(sys.argv[1], encoding="utf-8"))
objs = d["_embedded"]["searchResult"]["_embedded"]["objects"]
for o in objs:
    it = o["_embedded"]["indexableObject"]
    md = it.get("metadata", {})
    def g(k):
        return "; ".join(v["value"] for v in md.get(k, []))
    print(it.get("uuid"), "|", g("dc.title")[:110], "|", g("dc.date.issued"), "|", g("dc.type"),
          "|", g("dc.contributor.author")[:60])
print("gesamt", d["_embedded"]["searchResult"]["page"])
