# Uso: .\instalar.ps1 [-Perfil diagnostico|anti-stutter|aquecimento|completo] [-SemDiagnostico]
param([ValidateSet('diagnostico','anti-stutter','aquecimento','completo')][string]$Perfil='diagnostico',[switch]$SemDiagnostico,
      [string]$Jogo,
      [string]$ConfigDir=(Join-Path $env:LOCALAPPDATA 'SilentHill2\Saved\Config\Windows'),[switch]$SoIni,[switch]$Leve,[switch]$RayTracing,[switch]$SemRayTracing,[switch]$SemDred,[int]$AlternarSeg=0)
$ErrorActionPreference='Stop'
if(-not $Jogo){ $st=(Get-ItemProperty HKCU:\Software\Valve\Steam -ErrorAction SilentlyContinue).SteamPath
  if($st){ $Jogo=@($st)+@([regex]::Matches([IO.File]::ReadAllText("$st/steamapps/libraryfolders.vdf"),'"path"\s+"([^"]+)"')|ForEach-Object{$_.Groups[1].Value -replace '\\\\','\'})|ForEach-Object{"$_\steamapps\common\SILENT HILL 2"}|Where-Object{Test-Path "$_\SHProto\Binaries\Win64\SHProto-Win64-Shipping.exe"}|Select-Object -First 1 }
  if(-not $Jogo){throw 'Jogo nao encontrado. Use -Jogo PASTA.'} }
if($SemDiagnostico -and $Perfil -in 'anti-stutter','completo'){throw 'Esse perfil precisa da DLL.'}
$bin=Join-Path $Jogo 'SHProto\Binaries\Win64'; $exe=Join-Path $bin 'SHProto-Win64-Shipping.exe'
if(-not(Test-Path $exe)){throw "Jogo nao encontrado em $Jogo"}
if(Get-Process SHProto-Win64-Shipping -ErrorAction SilentlyContinue){throw 'Feche o jogo antes de instalar.'}
if((Get-FileHash $exe -Algorithm SHA256).Hash -ne 'C21AE87CDD186CA22760AD7AA66973EAAC2A4D9A4E437A3B42DAAAB08EB729BC'){throw 'Versao do jogo diferente da testada (build Steam 17080069).'}
$ini=Join-Path $ConfigDir 'Engine.ini'
# O ray tracing fica liberado e a opcao do jogo decide, ao vivo. -SemRayTracing bloqueia de vez (-RayTracing ainda e aceito, sem efeito).
$rt=-not $SemRayTracing
$ini0="$ini.antes-do-sh2patch"; $a='; >>> SH2Patch'; $z='; <<< SH2Patch'
$dll=Join-Path $bin 'version.dll'; $nossa=Join-Path $bin 'sh2patch\instalado.txt'
# DLL
if($SoIni){}
elseif($SemDiagnostico){ if((Test-Path $nossa)-and(Test-Path $dll)){Remove-Item $dll} }
else{ if((Test-Path $dll)-and-not(Test-Path $nossa)){throw "Ja existe outra version.dll em $bin (outro mod?). Nada foi alterado."}
  New-Item -ItemType Directory -Force (Split-Path $nossa)|Out-Null
  Copy-Item (Join-Path $PSScriptRoot 'build\version.dll') $dll -Force
  'SH2Patch 0.2.4-alpha'|Out-File $nossa -Encoding ascii
  $r=[int]($Perfil -in 'anti-stutter','completo')
  $completo=$Perfil -eq 'completo'
  @"
[SH2Patch]
ReciclarUpload=$r
ReciclarHeaps=$r
$(if($r){'OclusaoHZB=0'}else{'; OclusaoHZB desligada neste perfil'})
OclusaoQuadros=$(if($r){2}else{1})
AlternarSeg=$AlternarSeg
AmostragemUs=$(if($Leve){0}else{1000})
LimiteBLAS=$(if($rt -and $r){100000}else{0})
AquecerRT=$(if($rt -and $r){1}else{0})
JuntarCubo=$(if($completo){2}else{0})
IndiceAnexos=$(if($completo){2}else{0})
AquecerHospital=$(if($rt -and $completo){2}else{0})
CoberturaAnexos=$(if($completo){3}else{0})
AdaptarRT=$(if($rt -and $completo){2}else{0})
DRED=$(if($SemDred){0}else{1})
"@ | Out-File (Join-Path (Split-Path $nossa) 'sh2patch.ini') -Encoding ascii
}
# Engine.ini: preservar ajustes personalizados mesmo depois que o jogo apaga os comentarios.
$arqs=@{'diagnostico'=@();'anti-stutter'=@('pool-de-render-targets');'aquecimento'=@('aquecimento');'completo'=@('pool-de-render-targets','aquecimento','componentes')}[$Perfil]
if($Perfil -in 'anti-stutter','completo'){
  if($rt){'Ray tracing liberado: ligue e desligue nas opcoes do jogo, sem reinstalar.'}
  else{$arqs=@($arqs)+'sem-ray-tracing';'Ray tracing bloqueado (r.RayTracing=0): a opcao do jogo nao tera efeito.'}
}
$velho=''
$codificacao=[Text.UTF8Encoding]::new($false)
if(Test-Path -LiteralPath $ini){
  $leitor=[IO.StreamReader]::new($ini,$true)
  try{$velho=$leitor.ReadToEnd();$codificacao=$leitor.CurrentEncoding}finally{$leitor.Dispose()}
  if(!(Test-Path -LiteralPath $ini0)){Copy-Item -LiteralPath $ini -Destination $ini0}
}elseif($arqs.Count -and !(Test-Path -LiteralPath $ini0)){
  New-Item -ItemType Directory -Force (Split-Path $ini)|Out-Null
  [IO.File]::WriteAllBytes($ini0,[byte[]]@())
}
$padroes=@{}
$porArquivo=@{}
foreach($f in Get-ChildItem (Join-Path $PSScriptRoot 'config\*.ini')){
  $porArquivo[$f.BaseName]=@(foreach($l in [IO.File]::ReadAllLines($f.FullName)){
    if($l -match '^\s*([\w.]+)\s*=\s*(.+)$'){
      $padroes[$Matches[1]]=$Matches[2].Trim()
      $Matches[1]
    }
  })
}
$orig=@{}
$secoes=0
$sistema=$false
if(Test-Path -LiteralPath $ini0){
  foreach($l in [IO.File]::ReadAllLines($ini0)){
    if($l.Trim().StartsWith('[')){
      $sistema=$l.Trim() -eq '[SystemSettings]'
      if($sistema){$secoes++}
    }elseif($sistema -and $l -match '^\s*([\w.]+)\s*=\s*(.+)$'){
      $orig[$Matches[1]+'='+$Matches[2].Trim()]++
    }
  }
}
$usuario=@{}
$sistema=$false
$bloco=$false
$linhas=[Collections.Generic.List[string]]::new()
foreach($l in ($velho -split '\r?\n')){
  $t=$l.Trim()
  if($t -eq $a){$bloco=$true;continue}
  if($t -eq $z){$bloco=$false;continue}
  if($bloco -and $t.StartsWith(';')){continue}
  if($t.StartsWith('[')){
    $sistema=$t -eq '[SystemSettings]'
    if($sistema){$secoes--}
  }elseif($sistema -and $t -match '^([\w.]+)\s*=\s*(.+)$'){
    $k=$Matches[1]
    $valor=$Matches[2].Trim()
    $par=$k+'='+$valor
    if($orig[$par] -gt 0){$orig[$par]--}
    elseif($padroes[$k] -eq $valor){continue}
    $usuario[$k]=$valor
  }
  $linhas.Add($l)
}
# Preservar as secoes vazias do arquivo original.
for($i=$linhas.Count-1;$i -ge 0 -and $secoes -lt 0;$i--){
  if($linhas[$i].Trim() -ne '[SystemSettings]'){continue}
  $j=$i+1
  while($j -lt $linhas.Count -and !$linhas[$j].Trim()){$j++}
  if($j -eq $linhas.Count -or $linhas[$j].Trim().StartsWith('[')){
    $linhas.RemoveRange($i,$j-$i)
    $secoes++
  }
}
$adicionar=@(foreach($nome in $arqs){
  foreach($k in $porArquivo[$nome]){
    if(!$usuario.ContainsKey($k) -or ($k -eq 'r.RayTracing' -and !$rt -and $usuario[$k] -ne '0')){
      "$k=$($padroes[$k])"
    }
  }
})
$nl=[Environment]::NewLine
$novo=($linhas -join $nl).TrimEnd()
if($novo){$novo+=$nl}
if($adicionar.Count){
  if($novo){$novo+=$nl}
  $novo+=(@($a,'[SystemSettings]')+$adicionar+@($z,'')) -join $nl
}
if($novo -cne $velho){[IO.File]::WriteAllText($ini,$novo,$codificacao)}
"Perfil '$Perfil' instalado. DLL de diagnostico: $(-not $SemDiagnostico)"
