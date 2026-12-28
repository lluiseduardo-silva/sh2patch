import sys,struct,collections,io,contextlib,bisect,statistics as st
sys.path.insert(0,'tools');D,T,a=sys.argv[1],sys.argv[2],float(sys.argv[3]);b=float(sys.argv[4]) if len(sys.argv)>4 else 1e9;sys.argv=['x',D,T,str(a),str(a+.05)]
with contextlib.redirect_stdout(io.StringIO()):import quadros as Q
G=[r for r in Q.R if a<=r['t']<b];E=[r['t'] for r in G];mod=lambda r:int(r['oclusao'])
C={};N=collections.Counter();x=Q.x;p=24
while p+24<=len(x):
    t,fr,th,m,cy=struct.unpack_from('<qIHHQ',x,p);p+=24
    if p+8*m>len(x):break
    i=bisect.bisect_left(E,(t-Q.q0)/Q.qf)
    if 0<i<len(G) and m and th==1:
        o=mod(G[i]);N[o]+=1;ns=[Q.name(z) for z in struct.unpack_from('<%dQ'%m,x,p)]
        if 'Wait' in ns[0]:C.setdefault(o,collections.Counter())['HZB' if '383aa40' in ns else ' < '.join(dict.fromkeys(z for z in ns[2:9] if z!='?'))]+=1
    p+=8*m
for o in sorted(set(map(mod,G))):
    g=[r for r in G if mod(r)==o];d=sorted(r['dt'] for r in g)
    print('oclusao=%d: %d quadros, dt p50 %.2f p90 %.2f p99 %.2f | '%(o,len(g),d[len(d)//2],d[int(len(d)*.9)],d[int(len(d)*.99)]),*('%s %.2f'%(k,st.mean(r[k] for r in g)) for k in('gpu_ms','gpu_atraso','cpu_jogo','cpu_render','cpu_rhi')))
    for k,v in C.get(o,collections.Counter()).most_common(6):print('    espera render %.2f ms: %s'%(v/N[o]*st.mean(d),k))
