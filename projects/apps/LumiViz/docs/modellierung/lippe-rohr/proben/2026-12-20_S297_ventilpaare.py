import json,copy,sys
from pathlib import Path
S=Path(__file__).parent
d=json.loads((S/'solo/arban_solo.lvloop').read_text(encoding='utf-8'))
inst=json.loads(Path(sys.argv[1]).read_text(encoding='utf-8'))
PAARE=[(a,a+i) for a in range(55,81) for i in(-4,-3,-2,-1,1,2,3,4) if 54<=a+i<=80]
if __name__=='__main__':
    for v in (5,10,15,20,30):
        Z=S/f'p{v}'; Z.mkdir(exist_ok=True)
        f=copy.deepcopy(inst); c=f['layers'][0]['coreParams']; c['valveTime']=v/1000
        for k in('lipSpreadPp','lipSpreadMf','lipSpreadFf','pressureSpreadPp','pressureSpreadMf','pressureSpreadFf'): c[k]=0.0
        f['name']='trp'; (Z/'trp.lvinst').write_text(json.dumps(f),encoding='utf-8')
        for laut in (0.3,0.56):   # -10,5 / -5 dB Anschlagstufe
            for halt in (1,6):    # 100 / 600 ms
                e=copy.deepcopy(d); e['tempo']=[]; e['bpm']=150; q=e['patterns'][0]; q['lanes']['breaths']=[]; q['lungs']['on']=False; q['spread']=False; q['instrument']='trp.lvinst'
                n=[]
                for i,(a,b) in enumerate(PAARE):
                    o=16*i; n+= [[o,halt,a,laut,-1,0,[],1,0.0,0.0],[o+halt,5,b,laut,-1,16,[],1,0.0,0.0]]
                q['notes']=n; q['bars']=(16*len(PAARE)+63)//64+1
                e['channels'][0]['clips']=[{'pattern':q['name'],'start':0,'repeat':1}]
                (Z/f'p{v}_{laut}_{halt}.lvloop').write_text(json.dumps(e),encoding='utf-8')
    print(len(PAARE),'Paare',q['bars'],'Takte')
