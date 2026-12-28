"""Resume uma sessao: python tools/analisar.py frames-*.csv [mais arquivos para comparar]"""
import csv,sys,os,collections
def pct(v,p): return v[min(len(v)-1,int(len(v)*p))]
def causa(x):
    f=lambda k:float(x[k]); dt=f('dt'); c={}
    c['pipeline sincrona']=f('psoblk_ms'); c['pipeline RT']=f('rtpso_ms'); c['alocacao de memoria']=f('alloc_ms')+f('heap_ms')+f('placed_ms')
    k=max(c,key=c.get)
    if c[k]>=.3*dt: return k
    if f('blas_prims')>=200000: return 'rajada de BLAS (>=200 mil triangulos)'
    return 'outra (ver amostras de CPU)'
for fn in sys.argv[1:]:
    R=[r for r in csv.DictReader(open(fn)) if r.get('marker') not in (None,'')]
    if not R: print(fn,'vazio'); continue
    d=sorted(float(r['dt']) for r in R); n=len(d); s=sum(d)
    print(f"\n{os.path.basename(fn)}: {n} quadros, {s/1000:.0f}s, media {1000*n/s:.1f} fps, p50 {pct(d,.5):.1f} ms, p99 {pct(d,.99):.1f}, p99.9 {pct(d,.999):.1f}, pior {d[-1]:.0f}")
    print('  pipelines: %d em segundo plano, %d no caminho do quadro; BLAS: %d (%.1f M triangulos)'%(sum(int(r['pso_n']) for r in R),sum(int(r['psoblk_n']) for r in R),sum(int(r['blas_n']) for r in R),sum(int(r['blas_prims']) for r in R)/1e6))
    ema=float(R[0]['dt']); H=[]
    for r in R:
        x=float(r['dt'])
        if x>max(1.8*ema,ema+4) and x<1000: H.append(r)
        if x<100: ema+=.05*(x-ema)
    C=collections.defaultdict(list)
    for r in H: C[causa(r)].append(float(r['dt']))
    print(f'  travadas: {len(H)} ({60000*len(H)/s:.1f} por minuto)')
    for k,v in sorted(C.items(),key=lambda a:-sum(a[1])): print(f'    {k}: {len(v)}, media {sum(v)/len(v):.0f} ms, pior {max(v):.0f} ms')
