import csv,glob
for f in glob.glob('test/out/sh2patch/frames-*.csv'):
    r=list(csv.DictReader(open(f)));print(f,len(r));S=lambda k:sum(float(x[k]) for x in r)
    print({k:S(k) for k in('pso_n','psoblk_n','psoblk_ms','alloc_n','blas_n','blas_prims')},'>40ms',sum(float(x['dt'])>40 for x in r))
for f in glob.glob('test/out/sh2patch/samples-*.csv'):print(f,sum(1 for _ in open(f)))
