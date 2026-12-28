param([Parameter(Mandatory)][string]$Jogo)
$ErrorActionPreference='Stop'
& (Join-Path $PSScriptRoot 'instalar.ps1') -Perfil diagnostico -SemDiagnostico -Jogo $Jogo | Out-Null
$n=Join-Path $Jogo 'SHProto\Binaries\Win64\sh2patch\instalado.txt'; if(Test-Path $n){Remove-Item $n}
'SH2Patch removido. Os logs em SHProto\Binaries\Win64\sh2patch foram mantidos.'
