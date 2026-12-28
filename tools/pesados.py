"""Arvore do que uma thread executa nos quadros em que ela passa de N ms: python tools/pesados.py DIR TAG t0 t1 thread N"""
import sys,struct,collections,io,contextlib,bisect,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)));D,T,a,b,TH,N=sys.argv[1],sys.argv[2],float(sys.argv[3]),float(sys.argv[4]),sys.argv[5],float(sys.argv[6]);sys.argv=['x',D,T,str(a),str(a+.05)]
with contextlib.redirect_stdout(io.StringIO()):import quadros as Q
R=Q.R;E=[r['t'] for r in R];H=[i for i,r in enumerate(R) if a<=r['t']<b and r['cpu_'+TH]>=N];hs=set(H)
print(len(H),'quadros:',' '.join('%.2f(%.0f)'%(R[i]['t'],R[i]['cpu_'+TH]) for i in H[:40]))
tree=[0,{}];x=Q.x;p=24;top=collections.Counter()
while p+24<=len(x):
    t,fr,th,m,cy=struct.unpack_from('<qIHHQ',x,p);p+=24
    if p+8*m>len(x):break
    if m and Q.TH[th]==TH:
        i=bisect.bisect_left(E,(t-Q.q0)/Q.qf)
        if i in hs:
            ns=[Q.name(z) for z in struct.unpack_from('<%dQ'%m,x,p)]
            top[ns[0]]+=1;n=tree;n[0]+=1;last=None
            for f in reversed(ns):
                if f==last:continue
                last=f;n=n[1].setdefault(f,[0,{}]);n[0]+=1
    p+=8*m
def st(f):
    try:return str(Q.P.strs(int(f,16),3))[:110]
    except Exception:return ''
def show(n,d,skip):
    for f,c in sorted(n[1].items(),key=lambda z:-z[1][0]):
        if c[0]<max(2,tree[0]*.025):continue
        only=len([1 for v in c[1].values() if v[0]>=max(2,tree[0]*.025)])==1 and c[0]-max(v[0] for v in c[1].values())<2
        if not only:print('  '*d+'%.1f%% %s %s'%(100*c[0]/tree[0],f,st(f)))
        show(c,d+(not only),only)
print('amostras (ms) %d, por quadro %.1f'%(tree[0],tree[0]/max(1,len(H))));show(tree,0,0);print('topo:',top.most_common(12))
