# Verlust der Saiten 38 (Cb2) und 42 (Fb1) bei 123,4 Hz: Modell gegen Le Carrou u. a. 2009 Tab. II (Obergrenze der Saite)
import math
M={"38 Cb2, 2. Teilton":(61,0.90,1.92,1.299,0.21),"42 Fb1, 3. Teilton":(41,1.10,2.45,1.421,0.11)}
def alle(hz,kern,ges,L,f):
    kern/=1e3;ges/=1e3
    m=7850*math.pi*kern**2/4+8900*math.pi*(ges**2-kern**2)/4
    T=4*L*L*hz*hz*m; EI=200e9*math.pi*kern**4/64; w=2*math.pi*f; k2=(-T+math.sqrt(T*T+4*EI*m*w*w))/(2*EI)
    inn=T*5e-5/(T+EI*k2); luft=T*1.1/w/(T+EI*k2); bg=EI*2e-2*k2/(T+EI*k2)
    vg_ph=1 # Dispersion vernachlaessigt
    rho=m/(math.pi*ges**2/4); Md=ges/4*math.sqrt(2*math.pi*f/1.5e-5)
    st=1.2/rho*(2*math.sqrt(2)*Md+1)/Md**2; stz=st*1.0
    stp=(ges*1000+0.2)*st
    return m,T,[0.5*w*x for x in (inn,luft,bg,st,stp)]
for n,(hz,ke,ge,L,mess) in M.items():
    m,T,(i,l,b,s,sp)=alle(hz,ke,ge,L,123.4)
    tot=i+l+b
    print(f"{n}: T={T:.0f} N  innen {i:.3f} luft1.1 {l:.3f} biegung {b:.4f} = {tot:.3f} 1/s T60 {6.908/tot:.1f} s | gemessen gesamt {mess} T60 {6.908/mess:.0f} s | Faktor {tot/mess:.1f} | Stokes(Aussen-D) {s:.3f}, WLA-Zuschlag {sp:.3f}")
for hz,ke,ge,L in [(92,.8,1.45,1.15),(35,1.3,2.75,1.475)]:
    for n in (1,2,5,10,20):
        m,T,(i,l,b,s,sp)=alle(hz,ke,ge,L,n*hz); print(hz,"Hz n",n,[round(x,3) for x in (i,l,b,s,sp)])
