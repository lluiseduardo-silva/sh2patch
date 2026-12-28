"""Funcoes presentes nas pilhas durante travadas de jogo: python tools/pilhas.py DIR TAG t_ini"""
import csv,sys,struct,bisect,re,collections,mmap
import os;EXE=os.environ.get("SH2_EXE") or os.path.join(sys.argv[1],"..","SHProto-Win64-Shipping.exe") # argv[1] = pasta sh2patch do jogo
m=open(EXE,'rb').read()
S=[(0x1000,0x5e3e600,0x600),(0x5e40000,0x800,0x5e3ec00),(0x5e41000,0x1e9c200,0x5e3f400),(0x7cde000,0x2c3600,0x7cdb600),(0x837c000,0x506a00,0x7f9ec00)]
def r2o(a):
    for v,s,r in S:
        if v<=a<v+s:return a-v+r
o=0x7f9ec00;P=[];
raw=m[o:o+0x506994];tab=[struct.unpack_from('<III',raw,i) for i in range(0,len(raw)-11,12)]
tab=[t for t in tab if t[0]]
st=[t[0] for t in tab]
def root(i):
    b,e,u=tab[i]
    for _ in range(8):
        uo=r2o(u)
        if uo is None or not (m[uo]>>3)&4:break
        n=(m[uo+2]+1)&~1;b2,e2,u2=struct.unpack_from('<III',m,uo+4+2*n);b,e,u=b2,e2,u2
    return b
rc={}
def fn(a):
    i=bisect.bisect_right(st,a)-1
    if i<0 or a>=tab[i][1]:return 0
    if i not in rc:rc[i]=root(i)
    return rc[i]
def strs(f,lim=6):
    i=bisect.bisect_left(st,f);out=[]
    while i<len(tab) and tab[i][0]<f+0x6000 and rc.setdefault(i,root(i))==f:
        b,e,_=tab[i];c=m[r2o(b):r2o(b)+e-b]
        for x in re.finditer(rb'[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]',c):
            if x.start()+7>len(c):continue
            a=b+x.start()+7+struct.unpack_from('<i',c,x.start()+3)[0];q=r2o(a)
            if q is None or a<0x5e40000:continue
            z=m[q:q+240];w=re.match(rb'(?:[ -~]\0){5,}',z);y=re.match(rb'[ -~]{6,}',z)
            t=w.group().decode('utf-16le') if w else y.group().decode() if y else None
            if t and t not in out:out.append(t[:70])
        i+=1
        if len(out)>=lim:break
    return out[:lim]
if __name__=='__main__':
    D,T,t0=sys.argv[1],sys.argv[2],float(sys.argv[3])
    R=[r for r in csv.DictReader(open(f'{D}/frames-{T}.csv')) if r.get('marker')]
    ema=8;H=[]
    for r in R:
        x=float(r['dt'])
        if x>max(1.8*ema,ema+4) and x<1000 and float(r['t'])>t0:H.append((float(r['t'])-x/1000,float(r['t']),x))
        if x<100:ema+=.05*(x-ema)
    print('travadas de jogo',len(H),'total ms',sum(h[2] for h in H))
    A=[]
    for l in open(f'{D}/samples-{T}.csv'):
        p=l.rstrip().split(',')
        if len(p)<4 or p[0]=='t':continue
        A.append((float(p[0]),int(p[2]),[int(x,16) for x in p[3].split()]))
    C={k:collections.Counter() for k in range(3)};N=[0]*3;leaf={k:collections.Counter() for k in range(3)};perh={}
    for t,k,v in A:
        h=next((i for i,x in enumerate(H) if x[0]<=t<=x[1]+.002),None)
        if h is None or not v:continue
        N[k]+=1;f=[fn(a) for a in v if a];s=set(f)-{0}
        for x in s:C[k][x]+=1
        leaf[k][(hex(f[0]) if v[0] else 'fora')]+=1
        if k==0:perh.setdefault(h,collections.Counter()).update(s)
    for k in range(3):
        print('\n== thread',['jogo','render','RHI'][k],'amostras',N[k],'topo',leaf[k].most_common(6))
        for f,n in C[k].most_common(34):print('  %4d%% %8x'%(100*n/max(1,N[k]),f),strs(f))
    print('\nF9',[r['t'] for r in R if r['marker']=='1'])
    for i,x in enumerate(H):print('%.2f %6.1f'%(x[1],x[2]),[('%x'%f) for f,_ in perh.get(i,collections.Counter()).most_common(9)])
