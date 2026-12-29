# Testa o instalador em uma copia falsa do jogo. Uso: python test/instalador.py "PASTA DO JOGO REAL" (so le o exe, para copiar)
import subprocess,sys,shutil,tempfile
from pathlib import Path
R=Path(__file__).resolve().parent.parent;X=R/'dist/SH2Patch-Instalador.exe'
T=Path(tempfile.mkdtemp(prefix='sh2 instalação '));J=T/'SILENT HILL 2';B=J/'SHProto/Binaries/Win64';B.mkdir(parents=True);C=T/'Config/Windows'
n='SHProto-Win64-Shipping.exe';shutil.copy(Path(sys.argv[1])/'SHProto/Binaries/Win64'/n,B/n)
run=lambda *a:subprocess.run([str(X),*a,'/jogo',str(J),'/config',str(C)],capture_output=True)
ok=True
def ver(nome,c):
    global ok;ok&=bool(c);print('ok  ' if c else 'FALHOU',nome)
ini=C/'Engine.ini';D=B/'version.dll'
O=b'[Core.System]\r\nPaths=../a\r\nPaths=../b\r\n\r\n[SystemSettings]\r\nr.RayTracing=0\r\nr.Meu=3\r\n'
def norm(b):return [l for l in b.decode('utf-8').replace('\r','').split('\n') if l.strip()]
ver('desinstalar sem instalacao recusa',run('/desinstalar').returncode==1)
r=run('/instalar');ver('instala sem Engine.ini',r.returncode==0 and D.read_bytes()==(R/'build/version.dll').read_bytes() and b'r.RenderTargetPoolMin=2048' in ini.read_bytes())
ver('manual igual ao instalador',(B/'sh2patch/sh2patch.ini').read_bytes()==(R/'manual/sh2patch/sh2patch.ini').read_bytes().replace(b'\r\n',b'\n').replace(b'\n',b'\r\n'))
ver('registro desligado por padrao',b'Registro=0' in (B/'sh2patch/sh2patch.ini').read_bytes())
ver('fila nativa sem amostragem por padrao', {b'JuntarCubo=2',b'AmostragemUs=0',b'DRED=0'}.issubset((B/'sh2patch/sh2patch.ini').read_bytes().splitlines()))
opcoes={b'IndiceAnexos=2',b'AquecerHospital=2',b'AquecerRT=1',b'CoberturaAnexos=3',b'AdaptarRT=2'}
limite='s.LevelStreamingActorsUpdateTimeLimit=1.0'
ver('indice e antecipacao ativos',opcoes.issubset((B/'sh2patch/sh2patch.ini').read_bytes().splitlines()))
ver('orcamento de componentes instalado uma vez',norm(ini.read_bytes()).count(limite)==1)
ver('perfil manual inclui o mesmo orcamento',norm((R/'manual/adicionar-ao-Engine.ini.txt').read_bytes()).count(limite)==1)
ver('sem controle de inimigos na DLL',all(t not in D.read_bytes() for s in ('RotaSemAggro','mai.DisableAggro') for t in (s.encode(),s.encode('utf-16le'))))
ver('versao do instalador confere com o manual', norm((B/'sh2patch/instalado.txt').read_bytes())==norm((R/'manual/sh2patch/instalado.txt').read_bytes()))
ver('DLL publica inclui os ajustes da 0.2.4',all(x.encode('utf-16le') in D.read_bytes() for x in ('CoberturaAnexos','AdaptarRT','rt-024-17080069-v4.bin')))
(B/'sh2patch/menu.ini').write_text('[Ajustes]')
ver('desinstala e limpa',run('/desinstalar').returncode==0 and not D.exists() and not (B/'sh2patch').exists() and norm(ini.read_bytes())==[])
personalizado=O+b's.LevelStreamingActorsUpdateTimeLimit=1.75\r\n[OutraSecao]\r\ns.LevelStreamingActorsUpdateTimeLimit=1.0\r\n'
ini.write_bytes(personalizado)
ver('respeita limite em ambas as secoes',run('/instalar').returncode==0 and [t for t in norm(ini.read_bytes()) if t.startswith('s.LevelStreamingActorsUpdateTimeLimit=')]==['s.LevelStreamingActorsUpdateTimeLimit=1.75',limite])
ver('preserva limite ao remover',run('/desinstalar').returncode==0 and norm(ini.read_bytes())==norm(personalizado))
(C/'Engine.ini.antes-do-sh2patch').unlink(missing_ok=True)
ini.write_bytes(O)
ver('instala com ajustes do usuario',run('/instalar','/registro').returncode==0 and b'Registro=1' in (B/'sh2patch/sh2patch.ini').read_bytes() and all(l in norm(ini.read_bytes()) for l in norm(O)))
a=ini.read_bytes()
perfil=B/'sh2patch/rt-024-17080069-v4.bin'
perfil.write_bytes(b'perfil local')
(B/'sh2patch/sh2patch.ini').write_bytes(b'[SH2Patch]\r\nJuntarCubo=1\r\n')
ver('reinstalar nao duplica',run('/instalar').returncode==0 and ini.read_bytes()==a)
ver('atualizacao preserva o aprendizado local',perfil.read_bytes()==b'perfil local')
ver('atualizacao ativa a fila nativa',b'JuntarCubo=2' in (B/'sh2patch/sh2patch.ini').read_bytes().splitlines())
ver('atualizacao aplica os ajustes',opcoes.issubset((B/'sh2patch/sh2patch.ini').read_bytes().splitlines()) and norm(ini.read_bytes()).count(limite)==1)
anteriores={D:b'dll anterior', B/'sh2patch/instalado.txt':b'SH2Patch 0.2.3-alpha', B/'sh2patch/sh2patch.ini':b'[SH2Patch]\r\nRegistro=1\r\n'}
for f,valor in anteriores.items():f.write_bytes(valor)
ini.write_bytes(O)
ini.chmod(0o444)
try:
    ver('falha de atualizacao preserva os quatro arquivos',run('/instalar').returncode==1 and ini.read_bytes()==O and all(f.read_bytes()==v for f,v in anteriores.items()))
finally:
    ini.chmod(0o666)
ver('recupera atualizacao apos liberar o arquivo',run('/instalar').returncode==0 and ini.read_bytes()==a and D.read_bytes()==(R/'build/version.dll').read_bytes())
ini.write_bytes(b'\r\n'.join(l for l in a.split(b'\r\n') if not l.startswith(b';')))
(B/'sh2patch/frames-x.csv').write_text('x')
ver('desinstala apos o jogo apagar comentarios',run('/desinstalar').returncode==0 and norm(ini.read_bytes())==norm(O) and (B/'sh2patch/frames-x.csv').exists())
ver('desinstalacao preserva o aprendizado local',perfil.read_bytes()==b'perfil local')
(C/'Engine.ini.antes-do-sh2patch').unlink();u='\ufeff'.encode('utf-16-le')+O.decode().replace('../a','../ação').encode('utf-16-le');ini.write_bytes(u)
run('/instalar');v=ini.read_bytes();run('/desinstalar');ver('Engine.ini em UTF-16',v[:2]==b'\xff\xfe' and 'r.RenderTargetPoolMin=2048' in v.decode('utf-16') and '../ação' in v.decode('utf-16') and norm(ini.read_bytes().decode('utf-16').encode())==norm(u.decode('utf-16').encode()))
D.write_bytes(b'outro');a=ini.read_bytes();ver('nao toca na version.dll de outro mod',run('/instalar').returncode==1 and D.read_bytes()==b'outro' and ini.read_bytes()==a);D.unlink()
ini.chmod(0o444);r=run('/instalar');ver('Engine.ini somente leitura: desfaz',r.returncode==1 and not D.exists() and not (B/'sh2patch/instalado.txt').exists());ini.chmod(0o666)
sys.path.insert(0,str(R/'tools'));import mapa
P=T/'SHProto_PCD3D_SM6.upipelinecache';M=mapa.ler(R/'mapa/mapa.upipelinecache');P.unlink(missing_ok=True)
run('/instalar');ver('mapa: cria',mapa.ler(P)==M);run('/desinstalar');ver('mapa: desinstalar apaga',not P.exists())
k=sorted(M);U={k[0]:M[k[0]],7:M[k[1]]};mapa.gravar(str(P),U);run('/instalar');ver('mapa: junta com o do usuario',mapa.ler(P)=={**M,**U})
run('/desinstalar');ver('mapa: mantem o que o usuario descobriu',set(mapa.ler(P))=={7})
P.write_bytes(b'lixo');r=run('/instalar');ver('mapa: arquivo desconhecido fica como esta',r.returncode==0 and P.read_bytes()==b'lixo');run('/desinstalar')
with open(B/n,'ab') as f:f.write(b'x')
ver('recusa outra versao do jogo',run('/instalar').returncode==1 and not D.exists())
ver('nao sobra temporario',not list(T.rglob('*.sh2tmp')))
shutil.rmtree(T);print('TUDO OK' if ok else 'HA FALHAS');sys.exit(not ok)
