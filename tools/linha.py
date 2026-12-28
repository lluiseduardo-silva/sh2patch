"""Linha do tempo em blocos de 5 s: python tools/linha.py frames-X.csv"""
import csv,sys,collections
B=collections.OrderedDict()
for r in csv.DictReader(open(sys.argv[1])):
    if not r.get('marker'): continue
    b=B.setdefault(int(float(r['t'])//5)*5,[0,0,0,0,0,0,0]);b[0]+=1;b[1]=max(b[1],float(r['dt']))
    for i,k in enumerate(('pso_n','pso_ms','psoblk_n','rtpso_n','blas_n')): b[2+i]+=float(r[k])
print('   t quadros  pior_ms  pso  pso_ms(soma das threads) pso_bloq rtpso blas')
for t,b in B.items(): print('%4d %6d %9.1f %5d %9.0f %5d %5d %5d'%(t,*b))
