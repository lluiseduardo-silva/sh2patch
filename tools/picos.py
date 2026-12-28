"""O que cada thread executa nos picos de carregamento: python tools/picos.py DIR TAG t_ini t_fim"""
import sys,struct,collections,io,contextlib,bisect,os,statistics as st
sys.path.insert(0,os.path.dirname(__file__));D,T,a,b=sys.argv[1],sys.argv[2],float(sys.argv[3]),float(sys.argv[4]);sys.argv=['x',D,T,str(a),str(a+.05)]
with contextlib.redirect_stdout(io.StringIO()):import quadros as Q
R=Q.R;P=set();N=set()
for i in range(15,len(R)):
    if not a<=R[i]['t']<b:continue
    m=st.median(r['dt'] for r in R[i-15:i])
    if R[i]['dt']>m+5 and sum(r['faltas'] for r in R[i-2:i+1])>4000:P.add(i)
    elif R[i]['dt']<m+1.5 and R[i]['faltas']<500:N.add(i)
E=[r['t'] for r in R];C={};n={1:len(P),0:len(N)};x=Q.x;p=24
print('picos de carga',n[1],'dt medio %.1f'%st.mean(R[i]['dt'] for i in P),'faltas/quadro %.0f'%st.mean(R[i]['faltas'] for i in P),'| normais',n[0],'dt %.1f'%st.mean(R[i]['dt'] for i in N))
while p+24<=len(x):
    t,fr,th,m,cy=struct.unpack_from('<qIHHQ',x,p);p+=24
    if p+8*m>len(x):break
    i=bisect.bisect_left(E,(t-Q.q0)/Q.qf);k=1 if i in P else 0 if i in N else -1
    if k>=0 and m:
        ns=[Q.name(z) for z in struct.unpack_from('<%dQ'%m,x,p)];w='Wait' in ns[0] or 'Delay' in ns[0]
        c=C.setdefault(th,{'f':[collections.Counter(),collections.Counter()],'i':[collections.Counter(),collections.Counter()]})
        c['f'][k][('espera ' if w else '')+ns[0]]+=1
        for z in set(ns):c['i'][k][('espera ' if w else '')+z]+=1
    p+=8*m
for th in sorted(C):
    for q,l in (('f','topo'),('i','inclusivo')):
        c=C[th][q];L=sorted(((c[1][z]/n[1]-c[0][z]/n[0],c[1][z]/n[1],c[0][z]/n[0],z) for z in c[1]),reverse=True)
        print('\n==',Q.TH[th],l)
        for d,u,v,z in L[:12 if q=='f' else 34]:
            h=z.split()[-1];h=Q.P.strs(int(h,16),4) if all(ch in '0123456789abcdef' for ch in h) and h!='0' else ''
            print('  +%.2f (%.2f x %.2f) %s %s'%(d,u,v,z,str(h)[:120] if h else ''))
