# Uso: python tools/tela.py DIR TAG [t0 t1]. Lista quando a imagem ficou presa na tela e se o jogo tambem atrasou.
import csv,sys,statistics as st
D,T=sys.argv[1:3];a,b=(map(float,sys.argv[3:5]) if len(sys.argv)>4 else (0,1e9))
R=[{k:float(v) for k,v in r.items() if v} for r in csv.DictReader(open(f'{D}/frames-{T}.csv')) if r.get('marker')]
print('F9:',[round(r['t'],1) for r in R if r['marker']]);i=12
while i<len(R)-1:
    r=R[i]
    if a<=r['t']<=b and r['tela_n']==R[i-1]['tela_n'] and r['tela_n']>0:
        j=i
        while j<len(R)-1 and R[j]['tela_n']==R[i-1]['tela_n']:j+=1
        med=st.median(x['dt'] for x in R[i-12:i]);mx=max(x['dt'] for x in R[i-1:j+1])
        print('%.2f tela %.0f ms (%d quadros, %d atualizacoes) maior quadro do jogo %.1f, normal %.1f -> %s modo %s'%(r['t'],R[j]['tela_ms']-R[i-1]['tela_ms'],R[j]['tela_n']-R[i-1]['tela_n'],R[j]['tela_v']-R[i-1]['tela_v'],mx,med,'JOGO' if mx>med*1.35 else 'SO A TELA',[int(x.get('tela_modo',-9)) for x in R[i-1:j+1]]))
        i=j
    i+=1
