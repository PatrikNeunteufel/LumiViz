import sys,importlib.util,csv,numpy as np
s=importlib.util.spec_from_file_location("z",sys.argv[1]+"/2026-12-27_S316_zielgroessen.py"); z=importlib.util.module_from_spec(s); s.loader.exec_module(z)
par=z.koerper()["a mansour"]
rows=[r for r in csv.DictReader(open(sys.argv[1]+"/2026-12-26_S311_ziele_pizz.tsv",encoding="utf-8"),delimiter=chr(9)) if r["quelle"]=="iowa" and r["instrument"]=="cello" and r["saite"] in z.LEER]
for col in ("t_frueh","t_spaet"):
  for a,b in ((0,0),(1,4),(5,12),(13,40)):
    p=[];ex=[]
    for t in rows:
      d=int(t["midi"])-z.LEER[t["saite"]]
      if not a<=d<=b: continue
      r,f=z.raten(t["saite"],int(t["midi"]),np.arange(1,11),par)
      for i in range(1,11):
        try: v=float(t[f"{col}{i}"]); h=float(t[f"h{i}"])
        except ValueError: continue
        if np.isfinite(v) and v>0 and h>-35: p.append(np.log(r[i-1]*v/6.908)); ex.append((6.908/v-r[i-1])/f[i-1])
    p=np.array(p)
    print(col,f"Halbton {a}-{b}: Rechnung/Messung {np.exp(np.median(p)):.2f} (Median), in 1,5: {100*np.mean(abs(p)<np.log(1.5)):.0f} %, n {len(p)}, fehlender Verlust je Periode {np.median(ex):.4f}")
