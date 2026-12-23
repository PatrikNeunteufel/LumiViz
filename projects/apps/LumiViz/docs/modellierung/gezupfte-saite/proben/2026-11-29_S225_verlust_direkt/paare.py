# Versteckte Paare im Verlust-Filter: groesste Gruppenlaufzeit bis 20 kHz je Eintrag der Tafel (VF1 a)
import json, numpy as np
R="C:/Users/patri/source/repos/Visuals_Project/cmake/LumiViz/projects/apps/LumiViz/tests/common/TestSupport/werte/zupf_umlauf.json"
j=json.load(open(R,encoding="utf8"))
def ab(p,q):
    c2=np.tanh(q); return (1+c2)*np.tanh(p), c2
def leg(x): return np.array([1,x,(3*x*x-1)/2,(5*x**3-3*x)/2])
def gd(secs):
    w=[np.linspace(1e-5,2*np.pi*20000/96000,6000)]
    for s in secs:
        for c1,c2 in (s[:2],s[2:]):
            if c1*c1<4*c2: w.append(np.array([np.arccos(np.clip(-c1/(2*np.sqrt(c2)),-1,1))]))
    w=np.concatenate(w); w=w[w>2e-6]; h=1e-6
    def H(w):
        z=np.exp(-1j*w); o=np.ones_like(z)
        for b1,b2,a1,a2 in secs: o=o*(1+b1*z+b2*z*z)/(1+a1*z+a2*z*z)
        return o
    g=-np.angle(H(w+h)/H(w-h))/(2*h); i=np.argmax(abs(g))
    return g[i], w[i]*96000/2/np.pi
for n,d in j["instruments"].items():
    out=[]
    for e in d["loopFilterTable"]:
        if e["lossSections"]:
            g,f=gd([(s["b1"],s["b2"],s["a1"],s["a2"]) for s in e["lossSections"]]); um=96000/(440*2**((e["key"]-69)/12))
            out.append((abs(g)/um,e["key"],g,f))
        elif e["lossSeries"]:
            m=(0,0)
            for x in np.linspace(-1,1,97):
                l=leg(x); secs=[]
                for s in e["lossSeries"]:
                    v={k:float(np.dot([c["value"] if isinstance(c,dict) else c for c in s[k]],l)) for k in ("zeroP","zeroQ","poleP","poleQ")}
                    secs.append(ab(v["zeroP"],v["zeroQ"])+ab(v["poleP"],v["poleQ"]))
                g=gd(secs)
                if abs(g[0])>abs(m[0]): m=g+(x,)
            print(n,"Chor",e["course"],"Saite",e["string"],"Laufzeit %.3f Takte bei %.0f Hz (Lage %.2f)"%m)
    if out:
        out.sort(reverse=True); print(n,len(out),"max Laufzeit/Umlauf:",["%.4f T%d %.1f@%.0f"%x for x in out[:4]])
