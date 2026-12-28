# Mapa de shaders: junta caches de pipelines gravados pelo jogo (Saved/SHProto_PCD3D_SM6.upipelinecache).
# Uso: python tools/mapa.py ver ARQUIVO...        python tools/mapa.py juntar SAIDA ENTRADA...
# O mapa so tem hashes de shaders e o estado de cada pipeline: nem codigo do jogo nem dados pessoais. Datas e o
# identificador aleatorio do arquivo sao apagados ao juntar.
import struct,sys,os
from collections import Counter
CAB=struct.Struct('<QIIB16sQq'); PSO=struct.Struct('<IQQ16sqqqqI'); FIM=struct.Struct('<QHq')
MAGIA=0x5049504543414348; INICIO=b'2RATSCOT'; TERMINO=b'KRAM-FOE'; GUID=b'SH2Patch-mapa-01'
def ler(p):
    d=open(p,'rb').read(); m,ver,jogo,plat,guid,toc,_=CAB.unpack_from(d)
    if (m,ver,jogo,plat)!=(MAGIA,25,0,49) or d[toc:toc+8]!=INICIO or d[-8:]!=TERMINO or d[toc+8]!=1: raise ValueError(f'{p}: formato inesperado')
    o=toc+25; _,n=struct.unpack_from('<II',d,o); o+=8; r={}
    for _ in range(n):
        k,pos,tam,_g,*_s,k2=PSO.unpack_from(d,o); o+=PSO.size; q,=struct.unpack_from('<I',d,o); o+=4
        if k!=k2 or q>16 or not 49<=pos<=pos+tam<=toc: raise ValueError(f'{p}: entrada invalida')
        sh=d[o:o+20*q]; o+=20*q; mask,flags,_t=FIM.unpack_from(d,o); o+=FIM.size
        r[k]=(d[pos:pos+tam],sh,mask,flags)
    if o!=len(d)-8: raise ValueError(f'{p}: indice com sobra')
    return r
def gravar(p,r):
    corpo=b''; idx=b''
    for k in sorted(r):
        c,sh,mask,flags=r[k]
        idx+=PSO.pack(k,CAB.size+len(corpo),len(c),bytes(16),-1,-1,0,0,k)+struct.pack('<I',len(sh)//20)+sh+FIM.pack(mask,flags,0); corpo+=c
    d=CAB.pack(MAGIA,25,0,49,GUID,CAB.size+len(corpo),0)+corpo+INICIO+b'\1'+GUID+struct.pack('<II',0,len(r))+idx+TERMINO
    open(p+'.tmp','wb').write(d); os.replace(p+'.tmp',p)
def resumo(r): c=Counter(v[0][0] for v in r.values()); return f'{len(r)} combinacoes (compute {c[0]}, graficos {c[1]}, ray tracing {c[2]})'
if __name__=='__main__':
    a=sys.argv[1:]
    if len(a)>1 and a[0]=='ver':
        for p in a[1:]: print(p,resumo(ler(p)))
    elif len(a)>2 and a[0]=='juntar':
        t={}
        for p in a[2:]: r=ler(p); print(p,resumo(r),'novas:',len(r.keys()-t.keys())); t={**r,**t}
        gravar(a[1],t); assert ler(a[1])==t; print(a[1],resumo(t))
    else: sys.exit(__doc__ or 'uso: ver ARQUIVO... | juntar SAIDA ENTRADA...')
