"""Compara dois trechos: python tools/comparar.py DIR TAG a0 a1 b0 b1  (a = lento, b = rapido)
Tempo em ms por quadro, por thread, separando execucao de espera."""
import sys,csv,struct,bisect,collections,io,contextlib,os
sys.path.insert(0,os.path.dirname(__file__));a=sys.argv
W=[tuple(map(float,a[3:5])),tuple(map(float,a[5:7]))]
sys.argv=[a[0],a[1],a[2],str(W[0][0]),str(W[0][0]+.01)]
with contextlib.redirect_stdout(io.StringIO()):
    import quadros as Q
F=[sum(1 for r in Q.R if s<=r['t']<e) for s,e in W]
for (s,e),n in zip(W,F):
    g=[r for r in Q.R if s<=r['t']<e];print('trecho %.0f-%.0f: %d quadros'%(s,e,n),*('%s %.1f'%(c,sum(r[c] for r in g)/n) for c in('dt','gpu_ms','gpu_atraso','cpu_jogo','cpu_render','cpu_rhi','c4','c5','c6','c7','faltas','disco_kb')))
per=[sum(r['dt'] for r in Q.R if s<=r['t']<e) for s,e in W]
C={};N=collections.Counter();x=Q.x;p=24
while p+24<=len(x):
    t,fr,th,m,cy=struct.unpack_from('<qIHHQ',x,p);p+=24
    if p+8*m>len(x):break
    ts=(t-Q.q0)/Q.qf;w=0 if W[0][0]<=ts<W[0][1] else 1 if W[1][0]<=ts<W[1][1] else -1
    if w>=0 and m:
        N[w,th]+=1;ns=[Q.name(z) for z in struct.unpack_from('<%dQ'%m,x,p)];wait=any(k in ns[0] for k in('Wait','Delay','RemoveIoCompletion'))
        C.setdefault((th,wait),[collections.Counter(),collections.Counter()])[w].update(set(ns))
        if not wait:C.setdefault((th,'folha'),[collections.Counter(),collections.Counter()])[w][ns[0]]+=1
    p+=8*m
for th in range(3):
    if not N[0,th] or not N[1,th]:continue
    ms=[per[w]/F[w]/N[w,th] for w in(0,1)]
    for wt,tt in((False,'EXECUTANDO'),('folha','EXECUTANDO, funcao do topo'),(True,'ESPERANDO')):
        c=C.get((th,wt));
        if not c:continue
        print(f'\n== {Q.TH[th]} {tt} (ms por quadro, lento x rapido)')
        L=sorted(((c[0][k]*ms[0]-c[1][k]*ms[1],c[0][k]*ms[0],c[1][k]*ms[1],k) for k in c[0]),reverse=True)
        for d,u,v,k in L[:16 if wt=='folha' else 34 if not wt else 14]:
            h=Q.P.strs(int(k,16),5) if all(ch in '0123456789abcdef' for ch in k) and k!='0' else ''
            print('  +%.2f (%.2f x %.2f) %s %s'%(d,u,v,k,str(h)[:170] if h else ''))
