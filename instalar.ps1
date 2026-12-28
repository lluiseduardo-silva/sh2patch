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
  New-Item -ItemType Directory -Force (Split-Path $nossa)|Out-Null; Copy-Item (Join-Path $PSScriptRoot 'build\version.dll') $dll -Force; 'SH2Patch'|Out-File $nossa -Encoding ascii
  $r=[int]($Perfil -in 'anti-stutter','completo'); "[SH2Patch]`r`n; Reaproveita blocos de memoria em vez de criar e destruir durante a travessia`r`nReciclarUpload=$r`r`nReciclarHeaps=$r`r`n; Oclusao: 0 = consultas de hardware (padrao do estudio nos consoles). O modo 2 (HZB) para a thread de renderizacao.`r`n$(if($r){"OclusaoHZB=0"}else{"; OclusaoHZB desligada neste perfil"})`r`n; Quadros de folga das consultas de oclusao (1 = jogo original, espera a placa a cada quadro). F10 liga e desliga.`r`nOclusaoQuadros=$(if($r){2}else{1})`r`nAlternarSeg=$AlternarSeg`r`n; Amostragem das threads em microssegundos (0 = modo leve, so os tempos por quadro)`r`nAmostragemUs=$(if($Leve){0}else{1000})`r`n; Triangulos de geometria de ray tracing montados por quadro (0 = sem limite, como no jogo). Se ligado, F10 alterna este limite.`r`nLimiteBLAS=$(if($rt -and $r){100000}else{0})`r`n; Compila na abertura os shaders de ray tracing da lista do jogo (0 = nao, 1 = segue a opcao do jogo, 2 = sempre)`r`nAquecerRT=$(if($rt -and $r){1}else{0})`r`n; Diagnostico de travamento da GPU (custa um pouco de desempenho; 0 = desligado)`r`nDRED=$(if($SemDred){0}else{1})"|Out-File (Join-Path (Split-Path $nossa) 'sh2patch.ini') -Encoding ascii }
# Engine.ini: o jogo regrava o arquivo ao fechar e apaga comentarios, entao tiramos as nossas chaves pelo nome.
# Linhas que ja existiam no arquivo original do usuario sao mantidas.
$velho=''; $orig=@(); if(Test-Path $ini){ if(-not(Test-Path $ini0)){Copy-Item $ini $ini0}; $velho=[IO.File]::ReadAllText($ini) }
if(Test-Path $ini0){$orig=@([IO.File]::ReadAllLines($ini0)|ForEach-Object{$_.Trim()})}
$chaves=@('r.RayTracing.Geometry.MaxBuiltPrimitivesPerFrame','r.Shadow.WholeSceneShadowCacheMb')+@(Get-ChildItem (Join-Path $PSScriptRoot 'config\*.ini')|ForEach-Object{[IO.File]::ReadAllLines($_.FullName)}|Where-Object{$_ -match '^\s*([\w.]+)\s*='}|ForEach-Object{($_ -split '=')[0].Trim()})
$resto=[regex]::Replace($velho,"(?s)\r?\n?"+[regex]::Escape($a)+".*?"+[regex]::Escape($z)+"\r?\n?","`r`n")
$linhas=@($resto -split "\r?\n"|Where-Object{$t=$_.Trim(); ($orig -contains $t) -or ($chaves -notcontains ($t -split '=')[0].Trim())})
$resto=$linhas -join "`r`n"
if($orig -notcontains '[SystemSettings]'){$resto=[regex]::Replace($resto,'(?m)^\[SystemSettings\]\s*(?=^\[|\z)','')}
$arqs=@{'diagnostico'=@();'anti-stutter'=@('pool-de-render-targets');'aquecimento'=@('aquecimento');'completo'=@('pool-de-render-targets','aquecimento')}[$Perfil]
if($Perfil -in 'anti-stutter','completo'){ if($rt){'Ray tracing liberado: ligue e desligue nas opcoes do jogo, sem reinstalar.'} else {$arqs=@($arqs)+'sem-ray-tracing'; 'Ray tracing bloqueado (r.RayTracing=0): a opcao do jogo nao tera efeito.'} }
$bloco=($arqs|ForEach-Object{[IO.File]::ReadAllText((Join-Path $PSScriptRoot "config\$_.ini")).Trim()}) -join "`r`n"
$novo=$resto; if($bloco){$novo=$resto.TrimEnd()+"`r`n$a`r`n$bloco`r`n$z`r`n"}
if($novo -ne $velho){ New-Item -ItemType Directory -Force (Split-Path $ini)|Out-Null; [IO.File]::WriteAllText($ini,$novo,(New-Object Text.UTF8Encoding $false)) }
"Perfil '$Perfil' instalado. DLL de diagnostico: $(-not $SemDiagnostico)"
