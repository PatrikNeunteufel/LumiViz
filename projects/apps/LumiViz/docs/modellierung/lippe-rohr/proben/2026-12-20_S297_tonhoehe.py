import json,sys,wave,math
import numpy as np
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor
S=Path(sys.argv[0]).parent
ALP={61:6,64:7,66:8,68:9,70:10,72:11,73:12,74:13,76:14,77:15,78:16}
def zeit(d):
    """Schritt -> s, numerisch wie Tempoachse (Rampe Friberg & Sundberg Gl. 2: v^q linear im Ort)."""
    bars=max(p['bars'] for p in d['patterns']); n=bars*d['beatsPerBar']*d['stepsPerBeat']
    f=50; x=(np.arange(n*f)+.5)/f; bpm=np.full(len(x),float(d['bpm'])); pk=d.get('tempo',[])
    pk=[p if isinstance(p,dict) else dict(position=p[0],bpm=p[1],q=p[2]) for p in pk]
    for a,b in zip(pk,pk[1:]+[None]):
        m=(x>=a['position'])&((x<b['position']) if b else True)
        if b and b['position']>a['position']:
            u=(x[m]-a['position'])/(b['position']-a['position']); q=a['q']
            bpm[m]=(a['bpm']**q+(b['bpm']**q-a['bpm']**q)*u)**(1/q)
        else: bpm[m]=a['bpm']
    dt=60/bpm/d['stepsPerBeat']/f
    c=np.concatenate([[0],np.cumsum(dt)]); return lambda s: np.interp(s*f,np.arange(len(c)),c)
def wav(p):
    with wave.open(str(p)) as w: return np.frombuffer(w.readframes(w.getnframes()),'<i2').astype(float).reshape(-1,2).sum(1)/65536,w.getframerate()
def hoehe(x,sr,f0):
    """Cent gegen f0 aus der Autokorrelation; Oktave darueber eigens; None = zu kurz / still"""
    if len(x)<4*sr/f0: return None
    x=x-x.mean(); e=np.dot(x,x)/len(x)
    if e<1e-10: return -9999
    lo,hi=int(sr/f0/1.7),int(sr/f0*1.7)+2
    def r(L):
        a,b=x[:-L],x[L:]; return np.dot(a,b)/math.sqrt(np.dot(a,a)*np.dot(b,b)+1e-30)
    if hi>=len(x)//2: hi=len(x)//2
    R=np.array([r(L) for L in range(lo,hi)]); k=int(np.argmax(R))
    # der kuerzeste Gipfel nahe dem groessten
    cand=[i for i in range(1,len(R)-1) if R[i]>=R[i-1] and R[i]>=R[i+1] and R[i]>R[k]-0.03]
    if cand: k=min(cand,key=lambda i:(abs(math.log(sr/(lo+i)/f0))>0.035 and R[i]<R[k]-0.01, abs(math.log(sr/(lo+i)/f0))))
    L=lo+k
    if 0<k<len(R)-1:
        den=R[k-1]-2*R[k]+R[k+1]; L+= 0 if den==0 else .5*(R[k-1]-R[k+1])/den
    f=sr/L
    if len(x)>8*sr/f0 and r(int(round(L/2)))>0.97: f*=2
    return 1200*math.log2(f/f0)
def werte(name):
    d=json.loads((S/'solo'/(name+'.lvloop')).read_text(encoding='utf-8')); t=zeit(d); x,sr=wav(S/'wav'/(name+'.wav')); aus=[]
    for n in d['patterns'][0]['notes']:
        a=n[0]+(n[8] if len(n)>8 else 0); e=a+n[1]+(n[9] if len(n)>9 else 0); ta,te=t(a),t(e); dau=te-ta
        f0=46.2493*ALP[n[2]] if 'kueh' in name else 440*2**((n[2]-69)/12)
        s=x[int((ta+.4*dau)*sr):int(te*sr)]; ganz=x[int(ta*sr):int(te*sr)]
        rms=lambda y:10*math.log10(np.mean(y*y)+1e-12) if len(y) else -120
        # tiefste 10 ms in der Note nach ihrem Beginn bis zur Haelfte (Mulde) gegen ihren Pegel
        aus.append((a,round(dau*1000),n[2],n[5] if len(n)>5 else 0,hoehe(s,sr,f0),rms(s)))
    return aus
if __name__=='__main__':
    stk=['arban','guilmant','kuehreihen']
    with ProcessPoolExecutor(6) as p: W=dict(zip([s+v for s in stk for v in('_solo','_stoss')],p.map(werte,[s+v for s in stk for v in('_solo','_stoss')])))
    for s in stk:
        g,o=W[s+'_solo'],W[s+'_stoss']
        for nam,w in(('gebunden',g),('gestossen',o)):
            gem=[q for q in w if q[4] is not None]
            k=[q for q in gem if abs(q[4])>60]
            print(s,nam,'Noten',len(w),'gemessen',len(gem),'gekippt',len(k),'davon unter 120 ms',sum(q[1]<120 for q in k),'mit Bindung',sum(bool(q[3]&560) for q in k))
            for q in k[:45]: print('   ',q[0],q[1],'ms Taste',q[2],'art',q[3],round(q[4]),'Cent',round(q[5],1),'dB')
        b=[(x[5]-y[5]) for x,y in zip(g,o) if x[3]&560 and x[4] is not None]
        print('   Pegel gebunden - gestossen: Median %.1f, 5 %% %.1f, 95 %% %.1f, kleinster %.1f dB'%(np.median(b),np.percentile(b,5),np.percentile(b,95),min(b)))
