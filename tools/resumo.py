"""python tools/resumo.py DIR TAG t_ini t_fim [janela]: resumo por modo de oclusao, linha do tempo e picos"""
import csv,sys,statistics as st
D,T,a,b=sys.argv[1],sys.argv[2],float(sys.argv[3]),float(sys.argv[4]);W=int(sys.argv[5]) if len(sys.argv)>5 else 4
R=[{k:float(v) for k,v in r.items() if v} for r in csv.DictReader(open(f'{D}/frames-{T}.csv')) if r.get('marker')];b=min(b,R[-1]['t'])
base=[st.median(r['dt'] for r in R[max(0,i-15):i]) if i else 0 for i in range(len(R))]
for i,r in enumerate(R):r['exc']=r['dt']-base[i]
def res(n,G):
    if len(G)<50:return
    d=sorted(r['dt'] for r in G);s=sum(d)/1000;q=lambda p:d[int(len(d)*p)]
    print('%-10s %.0fs p50 %.1f p90 %.1f p99 %.1f p99.9 %.1f | >16 %.2f/s >20 %.2f/s >33 %.2f/s | picos(+6) %.2f/s excesso %.1f ms/s | BLAS %d'%(n,s,q(.5),q(.9),q(.99),q(.999),sum(x>16 for x in d)/s,sum(x>20 for x in d)/s,sum(x>33 for x in d)/s,sum(r['exc']>6 for r in G)/s,sum(r['exc'] for r in G if r['exc']>6)/s,sum(r['blas_n'] for r in G)))
G=[r for r in R if a<=r['t']<b];res('tudo',G)
for o in (0,2):res('oclusao=%d'%o,[r for r in G if r.get('oclusao')==o])
for o in (1,2):res('folga=%d'%o,[r for r in G if r.get('ocl_quadros')==o])
for o in sorted({r.get('blas_limite',-1) for r in G}):res('blasLim=%d'%o,[r for r in G if r.get('blas_limite',-1)==o])
print('t n ocl dt50 dt90 max picos exces jogo render rhi c4 atraso aloc heap MB faltas pso vram')
for k in range(int(a),int(b)+1,W):
    x=[r for r in R if k<=r['t']<k+W]
    if not x:continue
    m=lambda c:st.median(r[c] for r in x);q=lambda c:sum(r[c] for r in x);d=sorted(r['dt'] for r in x)
    print(k,len(x),'/'.join('%d'%o for o in sorted({r.get('oclusao',9) for r in x})),'%.1f %.1f %.0f'%(m('dt'),d[int(len(d)*.9)],d[-1]),sum(r['exc']>6 for r in x),'%.0f'%sum(r['exc'] for r in x if r['exc']>6),*('%.1f'%m(c) for c in('cpu_jogo','cpu_render','cpu_rhi','c4','gpu_atraso')),'%.0f %.0f %.0f %.0f %d %.0f'%(q('alloc_ms'),q('heap_ms'),q('disco_kb')/1024,q('faltas'),q('pso_n'),m('vram_mb')))
