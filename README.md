# SH2Patch

Patch de fã para reduzir as travadas do remake de SILENT HILL 2 (2024) no PC. Sem vínculo com a Konami ou a Bloober Team. Não inclui nenhum arquivo do jogo.

## Requisitos

- Versão da Steam, build 17080069. O instalador recusa qualquer outra versão.
- Windows 10 ou 11 e placa de vídeo com DirectX 12. Só foi testado em uma máquina, com Windows 11 e uma RX 9070 XT.

## Instalar

1. Feche o jogo e abra `SH2Patch-Instalador.exe`. Ele encontra o jogo pela Steam ou pede a pasta.
2. Clique em **Instalar**.
3. Nas opções do jogo, desligue o VSync. Se o monitor tiver FreeSync ou G-Sync, deixe-o ligado.

O instalador não tem assinatura digital, então o Windows pode mostrar um aviso do SmartScreen.
Para remover, abra o instalador de novo e clique em **Desinstalar**.

## FSR 4

O patch não muda o FSR. Em placas compatíveis, o driver da AMD troca o FSR 3.1 do jogo pelo FSR 4: escolha FSR nas opções do jogo e ligue "Upscaling do AMD FSR" no AMD Software. Confirmado com uma RX 9070 XT e o driver 26.12.1; outras placas e drivers não foram testados.

## O que ele faz

- Reaproveita blocos de memória de vídeo que o jogo cria e destrói durante a travessia.
- Troca o método de oclusão que fazia a renderização esperar a placa de vídeo a cada quadro.
- Limita a geometria de ray tracing montada em um mesmo quadro. O ray tracing continua sendo ligado e desligado nas opções do jogo.
- Compila a lista de shaders do próprio jogo mais rápido, na abertura. A lista não cobre todos os shaders do jogo.
- Grava as combinações de shaders que aparecem durante o jogo e faltam na lista, para compilá-las na próxima abertura, e já traz um mapa com as que encontramos ([mapa](mapa/mapa.upipelinecache)).
- **Experimental, ainda não testado no jogo:** com a opção Raytracing ligada, compila na abertura os shaders de ray tracing da lista, que o jogo ignora.

O programa do jogo não é modificado no disco. O patch adiciona `version.dll` e a pasta `sh2patch` em `SHProto\Binaries\Win64`, e algumas chaves no `Engine.ini`. O original fica guardado em `Engine.ini.antes-do-sh2patch`.

## Problemas conhecidos

- Houve um travamento do driver de vídeo ao voltar ao menu com o ray tracing ligado. A causa não foi descoberta, e o patch não está descartado. Salve antes de voltar ao menu.
- Restam travadas pequenas, de 15 a 23 ms, em alguns pontos fixos.
- Se outro mod já usa `version.dll`, o instalador não continua.

## Menu avançado

F8 abre um menu por cima do jogo. As setas escolhem e mudam, Del volta uma linha ao padrão e F8 ou Esc fecha. O jogo não pausa.

- Sem mexer no menu, o patch se comporta como antes. O que foi mudado aparece em amarelo.
- Quase tudo muda na hora. O detalhe do terreno só vale nas áreas carregadas depois, e o registro detalhado exige reiniciar o jogo.
- As mudanças se perdem ao fechar o jogo, a menos que você escolha "Salvar". Elas ficam em `sh2patch\menu.ini`; apague o arquivo para desfazer.
- Se o jogo fechar de repente nos 2 minutos após aplicar ajustes salvos, a abertura seguinte os ignora.
- O menu é uma janela separada: não altera a imagem nem o DirectX do jogo.
- A preparação de shaders na abertura (`Engine.ini`) não está no menu, porque só age ao iniciar.

Em um primeiro teste no jogo, a luz indireta (Lumen) foi o ajuste de efeito mais visível. A distância de visão e o detalhe do terreno quase não mudaram a imagem. O ganho de FPS de cada ajuste ainda não foi medido.

A tecla pode ser trocada em `TeclaMenu`, no `sh2patch.ini`.

## Teclas

Só funcionam com o registro detalhado ligado no instalador. F10 liga e desliga um dos ajustes, para comparação. F9 põe um marcador no registro. Sem o registro, o patch não lê o teclado.

## Contribuir com o mapa de shaders

Depois de jogar com o patch e fechar o jogo normalmente, as combinações novas ficam em `%LOCALAPPDATA%\SilentHill2\Saved\SHProto_PCD3D_SM6.upipelinecache`. Para juntá-las ao mapa: `python tools/mapa.py juntar mapa/mapa.upipelinecache mapa/mapa.upipelinecache ARQUIVO`. O mapa só tem identificadores de shaders e o estado de cada combinação, sem código do jogo nem dados pessoais.

## Compilar

Precisa do Visual Studio 2022 Build Tools com C++. Rode `build.cmd`: a DLL sai em `build` e o instalador em `dist`.

- `python test/instalador.py "PASTA DO JOGO"` testa o instalador em uma cópia temporária.
- `cd test && run.cmd 1 512` testa a DLL em um programa próprio.
- `test\menu.cmd` testa o menu, sem o jogo.
- `instalar.ps1` e `desinstalar.ps1` servem para desenvolvimento, com os perfis de medição.

As medições e o histórico estão em [docs/NOTAS.md](docs/NOTAS.md).

## Antivírus

O Windows Defender já acusou compilações de teste do patch como `Trojan:Win32/Wacatac.C!ml`, um nome dado por aprendizado de máquina. O patch carrega uma DLL sem assinatura dentro do jogo e altera código na memória, o que se parece com o comportamento de alguns vírus. Se isso acontecer com um arquivo baixado, não o libere sem antes comparar o SHA-256 com o publicado na página da versão.
