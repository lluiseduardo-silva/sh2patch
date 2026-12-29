# SH2Patch

Patch de fã para reduzir as travadas do remake de SILENT HILL 2 (2024) no PC. Sem vínculo com a Konami ou a Bloober Team. Não inclui nenhum arquivo do jogo.

> **Se você usa a 0.1.0-alpha ou a 0.2.0-alpha, atualize.** A 0.2.0-alpha derrubava o jogo ao carregar uma partida com o ray tracing ligado (erro de placa de vídeo `887A0006`): 8 quedas em 8 ao carregar o mesmo save depois de jogar na rua. A 0.1.0-alpha tem o mesmo ajuste que causava isso. As duas foram retiradas. A 0.2.1-alpha passou por 15 carregamentos do mesmo save sem cair, em um computador.

> **[Baixar a versão de testes 0.2.4-alpha](https://github.com/lluiseduardo-silva/sh2patch/releases/tag/v0.2.4-alpha)**. Os testes foram feitos em um computador com Ryzen 7 9800X3D, Radeon RX 9070 XT, 64 GB de memória e Windows 11, em 1440p. Placas NVIDIA e Intel e computadores mais fracos ainda não foram testados. Guarde uma cópia dos seus saves antes de usar.

## O que muda

**A 0.2.4-alpha aprende sequências de shaders de ray tracing enquanto você joga.** Com ray tracing ligado desde a abertura, o patch pode preparar uma combinação em segundo plano depois de observar a mesma transição em duas execuções distintas. O efeito pode aparecer a partir da terceira abertura, quando o pedido do jogo é compatível. A primeira passagem ainda pode travar.

Também ampliamos a busca de objetos anexados. O patch verifica 35 chamadas diretas do jogo, incluindo o caminho de Blueprint já otimizado. Nos outros 34 pontos, ele compara o resultado com o do jogo antes de liberar o índice para consultas compatíveis. Reconfere após no máximo 63 usos e bloqueia o ponto na sessão se detectar uma divergência. Até agora, só vimos listas grandes o bastante no caminho de Blueprint.

### Teste da 0.2.4-alpha em Wood Side

| Média dos maiores intervalos perto de uma troca de shaders | Só aprendizado | Com antecipação |
|---|---:|---:|
| Quadro | 20,70 ms | 13,28 ms |
| Avanço da câmera | 19,75 ms | 12,95 ms |
| Exibição medida pelo PresentMon | 13,19 ms | 13,26 ms |

Fizemos quatro voltas com a mesma compilação de medição, a mesma rota automatizada e ray tracing ligado. As duas primeiras ensinaram a sequência e as duas seguintes permitiram a antecipação. Em cada volta, medimos o maior intervalo até 50 ms antes ou depois da troca, por volta de 97 s. A exibição permaneceu perto de 13 ms. Em duas transições anteriores, o patch não antecipou a troca e os picos médios subiram de 18,68 para 20,42 ms e de 20,20 para 22,56 ms. A amostra pequena e a ordem fixa dos testes limitam a comparação.

### Testes da 0.2.3-alpha

A 0.2.3-alpha reduz travadas em algumas transições. As mudanças atuam onde o jogo executa as mesmas operações, sem consultar o nome da área.

| O que medimos | Sem o ajuste | Com o ajuste |
|---|---:|---:|
| Pior quadro na transição em Wood Side, com e sem o índice de objetos | 58,7 a 81,8 ms | 15,6 a 19,2 ms |
| Saltos da câmera por volta no hospital, com e sem as mudanças de ray tracing e carregamento | 7 a 10 | 2 a 3 |

Em Wood Side, comparamos duas voltas sem o índice e três com ele em um trecho de cerca de quatro segundos. No hospital, comparamos três voltas de controle e duas com os dois ajustes juntos. Contamos saltos quando o relógio da simulação avançou mais de 1,5 vez a mediana local e mais de 4 ms acima dela. O número de intervalos irregulares de exibição medidos pelo PresentMon passou de 1 a 2 por volta para 2 nas duas voltas com os ajustes. Ainda há travadas em áreas novas.

São testes dos ajustes em uma versão de medição, com ray tracing ligado e rotas automatizadas. Os inimigos tiveram a agressividade limitada só nesses testes. A versão distribuída mantém o comportamento normal dos inimigos. Os resultados medem trechos específicos e não estimam o ganho de FPS médio no jogo inteiro.

### Comparação da 0.2.2-alpha

A 0.2.2-alpha passou a usar a fila do jogo para copiar texturas de cubo, usadas nos reflexos. Isso reduz o tempo que a renderização passa esperando durante a travessia. Também ajustamos quando o limite de geometria de ray tracing é suspenso na rua.

| 0,1% low em FPS ↑ | Jogo original | 0.2.1-alpha | 0.2.2-alpha |
|---|---:|---:|---:|
| Floresta e estrada | 39,45 | 56,81 | 59,39 |
| Hospital | 32,10 | 43,01 | 48,27 |
| Apartamentos | 32,02 | 39,75 | 51,22 |

Fizemos uma volta por versão em cada área, com o OBS gravando e o PresentMon medindo o jogo. O 0,1% low é 1.000 dividido pelo percentil 99,9 dos tempos de quadro em milissegundos. Quanto maior, melhor. Na floresta, excluímos a pausa da cena a 30 FPS e meio segundo de cada lado. Nos apartamentos, os inimigos interferiram em momentos diferentes.

O pior tempo de quadro nos apartamentos ainda chegou a 65,68 ms. Na floresta, o FPS médio ficou perto de 75 nas três versões e as irregularidades de exibição por minuto aumentaram com o patch. Uma volta por condição não permite estimar a variação entre partidas.

### Testes anteriores

**Patch completo contra o jogo original**, com ray tracing, sem VSync, no mesmo trajeto pela rua, repetido por um programa. Valor do meio, com o menor e o maior entre parênteses:

| | Jogo original (19 voltas) | 0.2.1-alpha (12 voltas) |
|---|---|---|
| FPS médio | 75,7 (75,3 a 76,1) | 75,8 (75,7 a 75,9) |
| 1% dos quadros mais lentos, em FPS | 51,5 (45,8 a 52,7) | 61,5 (60,5 a 62,5) |
| 0,1% mais lentos, em FPS | 34,9 (19,3 a 36,5) | 47,0 (42,1 a 53,2) |
| Travadas por minuto | 10,1 (8,6 a 13,1) | 1,9 (0,7 a 2,6) |

Travada, aqui, é um quadro que leva mais de 1,5 vez o tempo dos vizinhos e pelo menos 4 ms a mais. O FPS médio não muda: o ganho é de regularidade. É um trajeto só, com os shaders já compilados; a primeira visita a uma área pode travar mais.

**Cada ajuste, em testes mais antigos**, com poucas repetições:

| Ajuste | Sem o ajuste | Com o ajuste |
|---|---|---|
| Folga na oclusão: quadros acima de 16 ms | 1,2 a 1,4 por segundo | 0,6 a 0,7 por segundo |
| Folga na oclusão: saltos acima de 5 ms entre quadros | 3,0 a 3,6 por segundo | 1,1 a 1,2 por segundo |
| Método de oclusão: quadros acima de 16 ms | 1,9 a 2,5 por segundo | 0,8 por segundo |
| Limite de geometria, com ray tracing: saltos acima de 5 ms | 2,3 por segundo | 0,8 por segundo (uma volta de cada) |

Cada linha vem de um teste próprio, com um ajuste ligado e desligado. Os ganhos não se somam. A linha do limite de geometria é da versão antiga, em que ele ficava sempre ligado.

**Shaders de ray tracing (novo na 0.2.0):** contagem nos 40 segundos depois de carregar uma partida, com o ray tracing ligado.

| | Sem o preparo, 1ª vez | Sem o preparo, driver já aquecido | Com o preparo |
|---|---|---|---|
| Compilações de ray tracing | 382 | 374 | 6 |
| Quadros acima de 50 ms | 18 | 8 | 6 |

É uma volta de cada, em dias e versões do patch diferentes, e talvez não no mesmo save. A queda no número de compilações é clara. Já a dos quadros lentos pode ter ajuda do cache do driver. Com o ray tracing desligado, esse preparo não roda.

**VSync:** com o VSync do jogo ligado e sem ray tracing, a imagem ficava presa na tela cerca de 3 vezes por volta. Com ele desligado, isso não aconteceu na volta medida. Esse ganho vem da opção do jogo, não do patch.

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

1. Baixe `SH2Patch-Instalador.exe` na [página da versão](https://github.com/lluiseduardo-silva/sh2patch/releases/tag/v0.2.4-alpha), feche o jogo e abra o instalador. Ele encontra o jogo pela Steam ou pede a pasta.
2. Clique em **Instalar** ou **Atualizar ou reparar**.
3. Nas opções do jogo, desligue o VSync. Se o monitor tiver FreeSync ou G-Sync, deixe-o ligado.

O instalador não tem assinatura digital, então o Windows pode mostrar um aviso do SmartScreen. Leia também a seção [Antivírus](#antivírus).

Para atualizar, instale por cima da versão anterior. Isso atualiza também o `sh2patch.ini`. Se personalizou esse arquivo, guarde uma cópia antes. Para remover, abra o instalador de novo e clique em **Desinstalar**.

Se preferir não usar o instalador, a página da versão tem um `.zip` com os arquivos separados e as instruções para instalar à mão.

### Aprendizado e opções da 0.2.4

O perfil fica em `SHProto\Binaries\Win64\sh2patch\rt-024-17080069-v4.bin`. É local e independe do registro detalhado. Ele guarda identificadores e contagens de sequências. O instalador preserva o arquivo ao atualizar e ao desinstalar. Para recomeçar, feche o jogo e renomeie o arquivo. Use apenas o perfil gerado pelo seu jogo.

Para testar cada ajuste separadamente, feche o jogo e edite `sh2patch\sh2patch.ini`.

- `AdaptarRT=2` aprende e permite até duas preparações por execução, uma por tipo de transição. Use `1` para só aprender ou `0` para desativar. A preparação depende de `AquecerRT` e `AquecerHospital` ativos.
- `CoberturaAnexos=3` estende a verificação com `IndiceAnexos=2`. Use `CoberturaAnexos=0` para manter só o caminho de Blueprint da 0.2.3.

## FSR 4

O patch não muda o FSR. Em placas compatíveis, o driver da AMD troca o FSR 3.1 do jogo pelo FSR 4: escolha FSR nas opções do jogo e ligue "Upscaling do AMD FSR" no AMD Software. Confirmado com uma RX 9070 XT e o driver 26.12.1; outras placas e drivers não foram testados.

## O que ele faz

- Acelera a consulta de objetos anexados a outros objetos pelo caminho de Blueprint de `GetAttachedActors`. A partir de 64 entradas, um índice temporário evita procurar duplicatas percorrendo a lista inteira a cada inserção. Para desativar, use `IndiceAnexos=0` em `sh2patch.ini` e reinicie o jogo.
- Com ray tracing ligado ao abrir o jogo, antecipa combinações conhecidas de shaders quando identifica uma sequência compatível. A opção `AquecerHospital=2` pode atuar também fora do hospital. Se notar materiais ou iluminação incorretos, teste `AquecerHospital=0` em `sh2patch.ini` e reinicie o jogo.
- Distribui o registro dos componentes de uma área em mais quadros. O orçamento passa de 2,5 para 1 ms na configuração testada. Isso pode atrasar o aparecimento de objetos. Para testar sem esse ajuste, feche o jogo e remova a linha `s.LevelStreamingActorsUpdateTimeLimit=1.0` que o patch adicionou ao `Engine.ini`. Preserve valores que já eram seus.
- Reaproveita blocos de memória de vídeo que o jogo cria e destrói durante a travessia.
- **Experimental**. Com `JuntarCubo=2` no `sh2patch.ini`, enfileira a cópia das faces de texturas de cubo quando o motor permite. Se observar falhas nos reflexos ou instabilidade, feche o jogo e teste `JuntarCubo=1` para esperar uma vez por textura ou `JuntarCubo=0` para usar o comportamento original.
- Troca o método de oclusão que fazia a renderização esperar a placa de vídeo a cada quadro.
- Limita a geometria de ray tracing montada em um mesmo quadro, exceto nos carregamentos. O ray tracing continua sendo ligado e desligado nas opções do jogo.
- Compila a lista de shaders do próprio jogo mais rápido, na abertura. A lista não cobre todos os shaders do jogo.
- Grava as combinações de shaders que aparecem durante o jogo e faltam na lista, para compilá-las na próxima abertura, e já traz um mapa com as que encontramos ([mapa](mapa/mapa.upipelinecache)).
- **Experimental:** com a opção Raytracing ligada, compila na abertura os shaders de ray tracing da lista, que o jogo ignora. Em um PC, as compilações de ray tracing nos 40 s depois de carregar a partida caíram de 382 para 6. A primeira abertura usa cerca de 1 GB a mais de memória RAM. Durante o jogo, o jogo ainda parece remontar o conjunto de shaders da cena quando aparecem materiais novos. `AquecerRT=0`, no `sh2patch.ini`, desliga.

O programa do jogo não é modificado no disco. O patch adiciona `version.dll` e a pasta `sh2patch` em `SHProto\Binaries\Win64`, e algumas chaves no `Engine.ini`. O original fica guardado em `Engine.ini.antes-do-sh2patch`.

## Problemas conhecidos

- **Quedas do driver de vídeo:** a queda ao carregar uma partida veio do limite de geometria de ray tracing, que agora se desliga nos carregamentos. Não sabemos o motivo exato dentro do jogo, então salve antes de trocar de área e avise se cair. A 0.2.0-alpha também travou na tela inicial (`887A0007`) em 1 de 18 aberturas com ray tracing, sem causa conhecida. A 0.2.1-alpha não repetiu isso em 9.
- A primeira visita a cada área ainda pode travar enquanto o jogo compila shaders. Com ray tracing, houve ainda 176 compilações ao longo de uma partida de 12 minutos, em segundo plano. Tudo indica que são o jogo remontando o conjunto de shaders da cena, e não shaders que faltaram na lista.
- Ainda há travadas pontuais nas transições de área. A mudança na fila de texturas não altera o limite de 30 FPS das cenas.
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

Só funcionam com o registro detalhado ligado no instalador. F10 liga e desliga um dos ajustes, para comparação. F9 ou L3 + R3 no controle põem um marcador no registro. Sem o registro, o patch só lê as teclas do menu avançado.

## Contribuir com o mapa de shaders

Depois de jogar com o patch e fechar o jogo normalmente, as combinações novas ficam em `%LOCALAPPDATA%\SilentHill2\Saved\SHProto_PCD3D_SM6.upipelinecache`. Para juntá-las ao mapa: `python tools/mapa.py juntar mapa/mapa.upipelinecache mapa/mapa.upipelinecache ARQUIVO`. O mapa só tem identificadores de shaders e o estado de cada combinação, sem código do jogo nem dados pessoais.

## Compilar

Precisa do Visual Studio 2022 Build Tools com C++. Rode `build.cmd`: a DLL sai em `build` e o instalador em `dist`.

- `python test/instalador.py "PASTA DO JOGO"` testa o instalador em uma cópia temporária.
- `cd test && run.cmd 1 512` testa a DLL em um programa próprio.
- `test\menu.cmd` testa o menu, sem o jogo.
- `test\cubo.cmd` testa a fila de cópias com e sem registro e os modos de compatibilidade.
- `test\controle.cmd` testa a combinação L3 + R3.
- `test\anexos.cmd` compara o índice com uma busca linear em árvores e grafos com ciclos e duplicatas.
- `test\hospital.cmd` verifica as sequências de shaders e os casos em que o ajuste deve ficar inativo.
- `test\anexos_024.cmd` testa a conferência das chamadas adicionais e o retorno ao caminho original.
- `test\aprender_rt.cmd` testa o aprendizado entre execuções, conflitos de sequências e perfis inválidos.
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
2. Revise o código da DLL em [src](src). A cobertura de consultas está em `medir_anexos.inl` e o aprendizado em `aprender_rt.inl` e `trocas_rt.inl`. O instalador usa `instalador/instalador.cpp` e `instalador/mapa.inl`.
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
