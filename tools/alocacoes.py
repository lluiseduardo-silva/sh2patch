"""Agrupa as alocacoes: python tools/alocacoes.py allocs.csv [t_ini]"""
import csv,sys,collections
t0=float(sys.argv[2]) if len(sys.argv)>2 else 0
R=[r for r in csv.DictReader(open(sys.argv[1])) if r.get('pilha') and float(r['t'])>=t0]
FM={0:'-',1:'?',10:'RGBA16F',26:'R11G11B10F',28:'RGBA8',40:'D32',39:'R32TL',44:'R24G8TL',53:'R16TL',54:'R16F',71:'BC1',77:'BC3',80:'BC4',83:'BC5',95:'BC6',98:'BC7',90:'BGRA8TL',27:'RGBA8TL',70:'BC1TL',76:'BC3TL',97:'BC7TL',82:'BC5TL',79:'BC4TL'}
def cls(r):
    k=r['tipo'];h={'1':'VRAM','2':'UPLOAD','3':'READBACK'}.get(r['heap'],r['heap'])
    if k=='heap':return f"heap {h} {int(r['w'])>>20} MB flags {r['hflags']}"
    f=int(r['rflags'],16);u='+'.join(n for b,n in((1,'RT'),(2,'DS'),(4,'UAV')) if f&b) or 'leitura'
    if r['dim']=='1':
        w=int(r['w']);return f"buffer {h} {u} {'<64K' if w<65536 else '<=1M' if w<=1<<20 else '<=8M' if w<=8<<20 else '>8M'}"+(' BLAS' if r['estado']=='400000' else '')
    return f"textura{r['dim']} {h} {u} {FM.get(int(r['fmt']),r['fmt'])} {r['w']}x{r['h']}x{r['d']} m{r['mips']}"
C=collections.defaultdict(lambda:[0,0.,0.,collections.Counter()])
for r in R:
    c=C[cls(r)];x=float(r['ms']);c[0]+=1;c[1]+=x;c[2]=max(c[2],x);c[3][' '.join(r['pilha'].split()[:7])]+=1
print(len(R),'alocacoes',round(sum(float(r['ms']) for r in R)),'ms, desde t=',t0)
for k,c in sorted(C.items(),key=lambda a:-a[1][1])[:40]:print('%5d %7.1f ms max %5.1f  %s   [%s]'%(c[0],c[1],c[2],k,c[3].most_common(1)[0][0]))
