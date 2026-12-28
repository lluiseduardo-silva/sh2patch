# Monta em dist/ o .zip de instalacao manual e o SHA256SUMS.txt da versao. Rode depois do build.cmd, sem recompilar entre os dois.
import hashlib,re,zipfile
from pathlib import Path
R=Path(__file__).resolve().parent.parent;D=R/'dist'
v=re.search(r'"ProductVersion", "([^"]+)"',(R/'src/version.rc').read_text(encoding='utf-8')).group(1)
z=D/f'SH2Patch-{v}-manual.zip';crlf=lambda b:b.replace(b'\r\n',b'\n').replace(b'\n',b'\r\n')
with zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED) as f:
    f.write(R/'build/version.dll','version.dll')
    for p in sorted((R/'manual').rglob('*')):
        if p.is_file():f.writestr(p.relative_to(R/'manual').as_posix(),crlf(p.read_bytes()))
    f.writestr('LICENSE.txt',crlf((R/'LICENSE').read_bytes()))
h=lambda b:hashlib.sha256(b).hexdigest();e=D/'SH2Patch-Instalador.exe'
assert (R/'build/version.dll').read_bytes() in e.read_bytes(),'o instalador leva outra DLL: rode o build.cmd'
(D/'SHA256SUMS.txt').write_text(''.join(f'{h(b)}  {n}\n' for n,b in((e.name,e.read_bytes()),(z.name,z.read_bytes()),('version.dll',(R/'build/version.dll').read_bytes()))),encoding='ascii',newline='\n')
print((D/'SHA256SUMS.txt').read_text())
