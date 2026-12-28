# SH2Patch

Patch de fã para reduzir as travadas do remake de SILENT HILL 2 (2024) no PC. Sem vínculo com a Konami ou a Bloober Team. Não inclui nenhum arquivo do jogo.

> **Downloads suspensos em 28/12/2026: o patch pode derrubar o jogo.** Com a 0.2.0-alpha e o ray tracing ligado, o jogo caiu nas 4 vezes em que carregamos um save do hospital depois de jogar na rua, com o erro de placa de vídeo `887A0006`. O jogo original passou 16 vezes pelo mesmo teste sem cair. A 0.1.0-alpha tem quase os mesmos ajustes e provavelmente cai também, mas não foi testada. Ainda não sabemos qual ajuste causa a queda, nem se ela acontece com o ray tracing desligado.
>
> Se você já instalou, recomendamos [desinstalar](#instalar) até sair a correção. Se continuar usando, salve antes de carregar outra partida ou voltar ao menu.

> **Versão de testes (0.2.0-alpha).** Só foi testada em um computador: Ryzen 7 9800X3D, Radeon RX 9070 XT, 64 GB de memória, Windows 11, 1440p. Placas NVIDIA e Intel e computadores mais fracos ainda não foram testados. Guarde uma cópia dos seus saves antes de usar.

## O que muda

Medições no computador acima, quase sempre no mesmo trajeto, com poucas repetições. Use como indicação, não como promessa.

| Ajuste | Sem o ajuste | Com o ajuste |
|---|---|---|
| Folga na oclusão: quadros acima de 16 ms | 1,2 a 1,4 por segundo | 0,6 a 0,7 por segundo |
| Folga na oclusão: saltos acima de 5 ms entre quadros | 3,0 a 3,6 por segundo | 1,1 a 1,2 por segundo |
| Método de oclusão: quadros acima de 16 ms | 1,9 a 2,5 por segundo | 0,8 por segundo |
| Limite de geometria, com ray tracing: saltos acima de 5 ms | 2,3 por segundo | 0,8 por segundo (uma volta de cada) |

Cada linha vem de um teste próprio, com um ajuste ligado e desligado. Os ganhos não se somam, e não há uma comparação medida do patch completo contra o jogo original.

**Shaders de ray tracing (novo na 0.2.0):** contagem nos 40 segundos depois de carregar uma partida, com o ray tracing ligado.

| | Sem o preparo, 1ª vez | Sem o preparo, driver já aquecido | Com o preparo |
|---|---|---|---|
| Compilações de ray tracing | 382 | 374 | 6 |
| Quadros acima de 50 ms | 18 | 8 | 6 |

É uma volta de cada, em dias e versões do patch diferentes, e talvez não no mesmo save. A queda no número de compilações é clara. Já a dos quadros lentos pode ter ajuda do cache do driver. Com o ray tracing desligado, esse preparo não roda.

**VSync:** com o VSync do jogo ligado e sem ray tracing, a imagem ficava presa na tela cerca de 3 vezes por volta. Com ele desligado, isso não aconteceu na volta medida. Esse ganho vem da opção do jogo, não do patch.

**FPS médio:** o objetivo é a regularidade, não mais FPS. Não medi um aumento de FPS contra o jogo original.

## O que se perde em troca

- **Um pouco de latência:** a placa de vídeo termina cada quadro de 4 a 5 ms mais tarde.
- **Objetos podem aparecer um quadro depois** quando saem de trás de uma parede.
- **Mais memória de vídeo:** o patch guarda blocos que o jogo descartaria, com até 1 GB ocioso, e evita liberar texturas de sombra até 2 GB. Pode ser ruim em placas com pouca memória. Isso não foi testado.
- **Abertura mais pesada:** o preparo dos shaders usa 75% dos núcleos do processador, contra 20% no jogo original.
- **Mais memória RAM e engasgos na primeira abertura, com ray tracing:** cerca de 1 GB a mais de RAM e quadros de 0,2 a 0,3 segundo durante o carregamento, enquanto os shaders são compilados por cerca de 9 segundos. Na abertura seguinte, cerca de 0,2 GB e menos de 1 segundo.
- **Corte na imagem:** sem o VSync e sem FreeSync ou G-Sync, a imagem pode parecer cortada ao girar a câmera.

## Requisitos

- Versão da Steam, build 17080069. O instalador recusa qualquer outra versão.
- Windows 10 ou 11 e placa de vídeo com DirectX 12.

## Instalar

Os downloads estão suspensos por causa da queda descrita no início desta página. Estas instruções valem para quando houver uma versão corrigida.

1. Baixe `SH2Patch-Instalador.exe` na página de releases, feche o jogo e abra o instalador. Ele encontra o jogo pela Steam ou pede a pasta.
2. Clique em **Instalar**.
3. Nas opções do jogo, desligue o VSync. Se o monitor tiver FreeSync ou G-Sync, deixe-o ligado.

O instalador não tem assinatura digital, então o Windows pode mostrar um aviso do SmartScreen. Leia também a seção [Antivírus](#antivírus).

Para remover, abra o instalador de novo e clique em **Desinstalar**.

Se preferir não usar o instalador, a página da versão tem um `.zip` com os arquivos separados e as instruções para instalar à mão.

## FSR 4

O patch não muda o FSR. Em placas compatíveis, o driver da AMD troca o FSR 3.1 do jogo pelo FSR 4: escolha FSR nas opções do jogo e ligue "Upscaling do AMD FSR" no AMD Software. Confirmado com uma RX 9070 XT e o driver 26.12.1; outras placas e drivers não foram testados.

## O que ele faz

- Reaproveita blocos de memória de vídeo que o jogo cria e destrói durante a travessia.
- Troca o método de oclusão que fazia a renderização esperar a placa de vídeo a cada quadro.
- Limita a geometria de ray tracing montada em um mesmo quadro. O ray tracing continua sendo ligado e desligado nas opções do jogo.
- Compila a lista de shaders do próprio jogo mais rápido, na abertura. A lista não cobre todos os shaders do jogo.
- Grava as combinações de shaders que aparecem durante o jogo e faltam na lista, para compilá-las na próxima abertura, e já traz um mapa com as que encontramos ([mapa](mapa/mapa.upipelinecache)).
- **Experimental:** com a opção Raytracing ligada, compila na abertura os shaders de ray tracing da lista, que o jogo ignora. Em um PC, as compilações de ray tracing nos 40 s depois de carregar a partida caíram de 382 para 6. A primeira abertura usa cerca de 1 GB a mais de memória RAM. Durante o jogo, o jogo ainda parece remontar o conjunto de shaders da cena quando aparecem materiais novos. `AquecerRT=0`, no `sh2patch.ini`, desliga.

O programa do jogo não é modificado no disco. O patch adiciona `version.dll` e a pasta `sh2patch` em `SHProto\Binaries\Win64`, e algumas chaves no `Engine.ini`. O original fica guardado em `Engine.ini.antes-do-sh2patch`.

## Problemas conhecidos

- **O patch derruba o jogo ao carregar outra área com o ray tracing ligado** (erro `887A0006`): 4 quedas em 4 ao carregar o hospital, contra nenhuma em 16 no jogo original, em um computador. Houve também uma queda com o mesmo erro ao voltar ao menu, com uma versão interna anterior. Qual ajuste causa isso ainda está em investigação.
- A primeira visita a cada área ainda pode travar enquanto o jogo compila shaders. Com ray tracing, houve ainda 176 compilações ao longo de uma partida de 12 minutos, em segundo plano. Tudo indica que são o jogo remontando o conjunto de shaders da cena, e não shaders que faltaram na lista.
- Restam travadas pequenas, de 15 a 23 ms, em pontos fixos.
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

Só funcionam com o registro detalhado ligado no instalador. F10 liga e desliga um dos ajustes, para comparação. F9 põe um marcador no registro. Sem o registro, o patch só lê as teclas do menu avançado.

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

**Alguns antivírus acusam o patch, inclusive o Windows Defender.** No VirusTotal, [5 de 70](https://www.virustotal.com/gui/file/490446f24602b125fcef76a1dc5c739844c5ed3d86e27e1fd7ac0222ab6a2e3a) acusaram o instalador de uma versão interna quase igual a esta (0.14):

| Antivírus | Detecção |
|---|---|
| Microsoft | `Trojan:Win32/Wacatac.B!ml` |
| ClamAV | `Win.Backdoor.Sagerunex-10041857-1` |
| Bkav Pro | `W32.Malware.4BD1598C` |
| SecureAge | `Malicious` |
| Trapmine | `Suspicious.low.ml.score` |

Duas compilações de teste desta linha, com o menu e o mapa de shaders, também foram bloqueadas pelo Defender em nosso computador, como `Trojan:Win32/Wacatac.C!ml`. O arquivo que você baixar pode ser bloqueado.

**Nossa avaliação é que são falsos positivos, mas nenhum fabricante confirmou isso ainda.** O instalador da 0.1.0-alpha foi enviado à Microsoft, e o andamento está em [docs/ANTIVIRUS.md](docs/ANTIVIRUS.md).

O patch faz coisas que também aparecem em programas maliciosos:

- entra no jogo como uma `version.dll` sem assinatura, que o Windows carrega no lugar da original;
- altera código do jogo e do DirectX na memória, enquanto o jogo roda;
- filtra as teclas da janela do jogo, para o menu F8 funcionar;
- vai embutido dentro do instalador, que grava na pasta do jogo.

Ele não acessa a internet nem lê teclas de outros programas. Você não precisa acreditar nisso: confira.

### Conferir e compilar por conta própria

1. Baixe o código: `git clone https://github.com/lluiseduardo-silva/sh2patch`, ou **Code > Download ZIP** no GitHub.
2. Leia o que roda no seu computador. São poucos arquivos: `src/sh2patch.cpp`, `src/menu.inl`, `src/mapa.inl`, `src/vt.c` e `src/exports.c` formam a DLL; `instalador/instalador.cpp` e `instalador/mapa.inl` formam o instalador. Se quiser, peça a uma pessoa ou a um assistente de IA de sua confiança para revisar.
3. Instale o [Visual Studio 2022 Build Tools](https://visualstudio.microsoft.com/visual-cpp-build-tools/) com a opção **Desenvolvimento para desktop com C++**.
4. Rode `build.cmd`. A DLL sai em `build\version.dll` e o instalador, já com ela dentro, em `dist\SH2Patch-Instalador.exe`.
5. Use o instalador que você compilou. O hash dele não será igual ao publicado, porque cada compilação grava a data. O antivírus também pode acusar a sua compilação.

Para conferir um arquivo baixado, compare o hash com o `SHA256SUMS.txt` da página da versão. Isso mostra que é o arquivo que publicamos, não que ele é seguro:

```powershell
Get-FileHash .\SH2Patch-Instalador.exe
```

Não desligue o antivírus por causa do patch. Se não confiar nele, não instale.

## Licença

[MIT](LICENSE). Vale só para o código deste repositório, não para o jogo.
