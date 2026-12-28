"""Contadores de cada travada de jogo e dos 3 quadros anteriores: python tools/contexto.py frames.csv t_ini"""
import csv,sys
R=[r for r in csv.DictReader(open(sys.argv[1])) if r.get('marker')];t0=float(sys.argv[2])
K=('pso_n','psoblk_n','psoblk_ms','alloc_n','alloc_ms','heap_ms','placed_n','blas_n','blas_prims','tlas');ema=8;H=[]
G=[r for r in R if float(r['t'])>t0]
f=lambda r,k:float(r[k])
print('normal: ',{k:round(sum(f(r,k) for r in G)/len(G),2) for k in K},'dt med',sorted(f(r,'dt') for r in G)[len(G)//2])
for i,r in enumerate(R):
    x=f(r,'dt')
    if x>max(1.8*ema,ema+4) and f(r,'t')>t0 and x<1000:
        w=R[max(0,i-3):i+1];H.append(r);print('%8.2f dt %s | %s'%(f(r,'t'),' '.join('%5.1f'%f(q,'dt') for q in R[i-3:i+4]),' '.join('%s=%g'%(k,round(sum(f(q,k) for q in w),1)) for k in K if sum(f(q,k) for q in w))))
    if x<100:ema+=.05*(x-ema)
big=[r for r in G if f(r,'alloc_ms')+f(r,'heap_ms')>3];print('quadros com alocacao >3ms:',len(big),'dos quais travaram',sum(r in H for r in big),'dt medio',round(sum(f(r,'dt') for r in big)/max(1,len(big)),1))
