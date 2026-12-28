"""Leitura detalhada: python tools/quadros.py DIR TAG t_ini [t_fim]
Compara quadros lentos com normais e mostra onde cada thread gastou o tempo."""
import sys,csv,struct,bisect,collections,os
sys.path.insert(0,os.path.dirname(__file__));import pilhas as P
D,T,t0=sys.argv[1],sys.argv[2],float(sys.argv[3]);t1=float(sys.argv[4]) if len(sys.argv)>4 else 1e9
R=[r for r in csv.DictReader(open(f'{D}/frames-{T}.csv')) if r.get('marker')]
for r in R:
    for k in r:r[k]=float(r[k])
G=[r for r in R if t0<=r['t']<t1 and r['dt']<1000];d=sorted(r['dt'] for r in G) or [0];n=len(d);q=lambda p:d[min(n-1,int(n*p))]
print(f'{n} quadros; dt p10 {q(.1):.1f} p50 {q(.5):.1f} p90 {q(.9):.1f} p99 {q(.99):.1f} pior {d[-1]:.1f}')
cols=['dt','gpu_ms','gpu_atraso','cpu_jogo','cpu_render','cpu_rhi','cpu_carga','exec_n','exec_ms','alloc_n','alloc_ms','heap_ms','placed_n','blas_n','disco_kb','faltas','pso_n','psoblk_ms','vram_mb']
bands=[('rapidos <=p50',0,q(.5)),('p50-p90',q(.5),q(.9)),('p90-p99',q(.9),q(.99)),('>p99',q(.99),1e9)]
print('%-14s'%'media por quadro',*('%9s'%c[:9] for c in cols))
for nm,a,b in bands:
    w=[r for r in G if a<r['dt']<=b]
    if w:print('%-14s'%nm,*('%9.2f'%(sum(r[c] for r in w)/len(w)) for c in cols))
M=[]
for l in open(f'{D}/modules-{T}.csv'):
    b,s,p=l.rstrip('\n').split(',',2);M.append((int(b,16),int(s,16),os.path.basename(p)))
M.sort();mb=[m[0] for m in M]
ex=next(m[0] for m in M if 'Shipping' in m[2] or 'test' in m[2])
def exports():
    out={}
    for m in M:
        if m[2].lower() not in('ntdll.dll','kernelbase.dll','kernel32.dll','win32u.dll'):continue
        x=open('C:/Windows/System32/'+m[2],'rb').read();pe=struct.unpack_from('<I',x,60)[0];ns=struct.unpack_from('<H',x,pe+6)[0];so=pe+24+struct.unpack_from('<H',x,pe+20)[0]
        S=[struct.unpack_from('<IIII',x,so+40*i+8) for i in range(ns)];o=lambda a:next((a-v+r for vs,v,rs,r in S if v<=a<v+max(vs,rs)),None)
        e=o(struct.unpack_from('<I',x,pe+24+112)[0]);nn=struct.unpack_from('<I',x,e+24)[0];fa,na,oa=struct.unpack_from('<III',x,e+28);L=[]
        for i in range(nn):
            nmo=o(struct.unpack_from('<I',x,o(na)+4*i)[0]);nme=x[nmo:x.index(b'\0',nmo)].decode();L.append((struct.unpack_from('<I',x,o(fa)+4*struct.unpack_from('<H',x,o(oa)+2*i)[0])[0],nme))
        L.sort();out[m[2]]=([a for a,_ in L],L)
    return out
EX=exports();memo={}
def name(pc):
    if pc in memo:return memo[pc]
    i=bisect.bisect_right(mb,pc)-1;r='?'
    if i>=0 and pc<M[i][0]+M[i][1]:
        b,_,m=M[i];a=pc-b
        if b==ex and 'Shipping' in m:r='%x'%P.fn(a)
        elif m in EX:
            k=bisect.bisect_right(EX[m][0],a)-1;r=m[:-4]+'!'+EX[m][1][k][1]
        else:r=m
    memo[pc]=r;return r
x=open(f'{D}/samples-{T}.bin','rb').read();q0,qf=struct.unpack_from('<dd',x,8);p=24
ends=[r['t'] for r in R];lim=q(.9);A={}
TH=['jogo','render','RHI','carregamento'];last={}
while p+24<=len(x):
    t,fr,th,m,cy=struct.unpack_from('<qIHHQ',x,p);p+=24
    if p+8*m>len(x):break
    pcs=struct.unpack_from('<%dQ'%m,x,p);p+=8*m;ts=(t-q0)/qf;run=cy-last.get(th,cy);last[th]=cy
    i=bisect.bisect_left(ends,ts)
    if i>=len(R) or not t0<=ts<t1 or R[i]['dt']>1000:continue
    k=(th,'lento' if R[i]['dt']>lim else 'normal');a=A.setdefault(k,[0,collections.Counter(),collections.Counter(),collections.Counter()]);a[0]+=1
    ns=[];[ns.append(z) for z in map(name,pcs) if not ns or ns[-1]!=z]
    if ns:a[1][ns[0]]+=1
    for z in set(ns):a[2][z]+=1
    a[3][' < '.join(z for z in ns if z!='?')[:230]]+=1
nl=sum(1 for r in G if r['dt']>lim);nn=len(G)-nl
print('\nquadros lentos (>%.1f ms): %d, normais: %d. Valores em amostras (~ms) por quadro.'%(lim,nl,nn))
for th in range(4):
    s=A.get((th,'lento'));z=A.get((th,'normal'))
    if not s or not z or not nl or not nn:continue
    print(f'\n== {TH[th]}: lento {s[0]/nl:.1f} normal {z[0]/nn:.1f} amostras por quadro');dif=[(s[2][k]/nl-z[2][k]/nn,s[2][k]/nl,z[2][k]/nn,k) for k in s[2]]
    for a,b,c,k in sorted(dif,reverse=True)[:26]:
        h=P.strs(int(k,16),4) if all(ch in '0123456789abcdef' for ch in k) and k!='0' else ''
        print('  +%.2f (%.2f x %.2f) %s %s'%(a,b,c,k,str(h)[:150] if h else ''))
    print('  topo:',', '.join('%s %.2f/%.2f'%(k,v/nl,z[1][k]/nn) for k,v in s[1].most_common(7)))
