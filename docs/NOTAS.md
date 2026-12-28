# Notas técnicas e histórico

Os números 0.1 a 0.14.1 abaixo são versões internas, anteriores à primeira publicação. A 0.1.0-alpha corresponde à 0.14.1 interna.

Medições feitas em um único computador (Ryzen 7 9800X3D, RX 9070 XT, 1440p), quase sempre no mesmo trajeto. As capturas citadas não estão no repositório.

Perfis (`instalar.ps1 -Perfil ...`, com o jogo fechado):

| Perfil | O que faz |
|---|---|
| `diagnostico` | So a DLL que mede; nenhum ajuste no jogo |
| `anti-stutter` | A DLL recicla blocos de upload e heaps de VRAM, e `r.RenderTargetPoolMin=2048` evita recriar texturas de sombra (cortou ~90% das criacoes, sem reduzir as travadas); troca a oclusao HZB (2) por consultas de hardware (0) durante a partida, com F10 para ligar e desligar (quadros >16 ms no mesmo trajeto: de 1,9-2,5/s para 0,8/s); com Raytracing=Off nas opcoes, `r.RayTracing=0` (efeito em jogo ainda nao medido) |
| `aquecimento` | Compila a lista de pipelines com 75% dos nucleos na abertura (o jogo usa 20%) |
| `completo` | Os dois |

`desinstalar.ps1` remove tudo. O Engine.ini original fica em `Engine.ini.antes-do-sh2patch`.
Logs: `SHProto\Binaries\Win64\sh2patch` na pasta do jogo. F9 durante o jogo poe um marcador. F10 liga (tres notas subindo) e desliga (uma nota grave e longa) o ajuste de oclusao.
Comparar dois trechos da mesma captura: `python tools/comparar.py <pasta> <AAAAMMDD-HHMMSS> <a0> <a1> <b0> <b1>`.
Analise da 0.6: `python tools/quadros.py <pasta sh2patch> <AAAAMMDD-HHMMSS> <t_ini> [t_fim]`. Cada quadro tem CPU por thread, GPU, disco e memoria; `samples-*.bin` tem as pilhas a cada 1 ms.
Valores em uso com o jogo aberto: `tools/ler_cvars.ps1`.

O jogo regrava o Engine.ini ao fechar e apaga comentarios. O instalador remove as nossas chaves pelo nome, nao por marcador.

A DLL nao intercepta `Present`: o overlay da Steam faz o mesmo e os dois entram em recursao (estouro de pilha).

Historico: o limite de triangulos de ray tracing (0.1) foi retirado dos perfis, mas um erro do instalador o deixou ativo
no Engine.ini em todas as sessoes de jogo de 27/12 ate a 0.5, inclusive na de `diagnostico`. Portanto essas sessoes
nao servem para comparar perfis nem para descartar o ray tracing como causa.

0.6.1: corrige o crash ao fechar o jogo causado pela coleta de pilhas da 0.6 (leitura de modulo ja descarregado). O aplicativo de teste nao reproduz esse crash.

0.7: ajuste de oclusao com F10. `-AlternarSeg N` alterna sozinho a cada N segundos; `python tools/ab.py <pasta> <AAAAMMDD-HHMMSS> <t_ini> [t_fim]` compara os dois modos.
O limite do cache de sombras (0.6.1) nao mudou nada na captura de 184846 e foi retirado.

0.8: F10 lido a cada 10 ms, sons novos. Quem ligar o Raytracing nas opcoes do jogo precisa rodar o instalador de novo. `tools/picos.py` detalha os picos de carregamento.

0.9: `OclusaoQuadros=2`. O exe calcula os quadros de folga das consultas de oclusao com o numero de grupos de placas (1), e a renderizacao espera a GPU a cada quadro. A DLL troca os 5 pontos dessa conta na memoria (nunca no arquivo, e so se os bytes forem os esperados). F10 agora alterna so esse ajuste; o r.HZBOcclusion=0 fica sempre ligado. Custo: objetos podem aparecer um quadro mais tarde e a latencia sobe um pouco. Coluna `ocl_quadros` no CSV; `tools/resumo.py` separa por modo.

0.9.1: `-Leve` no instalador (`AmostragemUs=0`) desliga a amostragem de pilhas, que interrompe 4 threads mil vezes por segundo; os tempos por quadro continuam. Para diagnosticar, instale sem `-Leve`. Medido na 0.9 (mesmos trechos, F10): quadros >16 ms 1,16 -> 0,62/s e 1,40 -> 0,70/s; saltos >5 ms 2,96 -> 1,06/s e 3,60 -> 1,20/s; a GPU termina o quadro 4-5 ms mais tarde. `tools/pesados.py` mostra o que uma thread executa nos quadros pesados.

0.10: `-RayTracing` no instalador libera o ray tracing (nao grava `r.RayTracing=0`) e liga `LimiteBLAS=100000`, em teste, que o F10 passa a alternar. Sem `-RayTracing`, F10 alterna a folga da oclusao.

Medido com ray tracing (0.10): o limite de geometria reduz os saltos >5 ms (2,33 -> 0,75/s em trechos parecidos, uma volta de cada) sem mudar a media nem os quadros >16 ms. As piores paradas da primeira volta coincidem com a compilacao de pipelines de ray tracing (colunas `rtpso_*`).

Instalador unico: `-Perfil completo -Leve` deixa o ray tracing liberado e a opcao do jogo decide ao vivo. `r.RayTracing=0` so com `-SemRayTracing`. Em quatro trechos parecidos sem ray tracing (190041 liberado x 191028 bloqueado), media, p99 e quadros >16 ms ficaram praticamente iguais. O `LimiteBLAS` vale nos dois casos.

0.11: colunas `tela_n`, `tela_v` e `tela_ms` (GetFrameStatistics): ultimo Present que chegou ao monitor, contagem de atualizacoes da tela e instante. Servem para medir a cadencia na tela, inclusive no modo leve. O log da sessao anterior fica em `sh2patch-anterior.log`.

0.12: blocos reciclados que a engine tirou da placa (Evict) voltam com MakeResident; DRED ligado por padrao (`-SemDred` desliga) grava no log o que a GPU executava se ela travar. Evidencias do crash de 27/12 em `crashes/20261227-2350`.

0.13: `tools/tela.py DIR TAG` lista quando a imagem fica presa na tela com o jogo em dia. Configuracao recomendada: **VSync desligado no jogo e taxa variavel (FreeSync) ligada**. Com VSync ligado e sem ray tracing a imagem ficava presa ~10 ms cerca de 3 vezes por volta (211134, 212752); com VSync desligado, nenhuma vez (234745), sem perda de FPS. A causa interna nao foi provada.

0.14: instalador único em `instalador/`. Chave `Registro=0` no `sh2patch.ini`: grava só o `sh2patch.log`, sem os CSV por quadro (padrão do instalador; `instalar.ps1` continua gravando).

0.14.1: informações de versão na DLL; F9 e F10 só são lidos com `Registro=1`. Publicada como 0.1.0-alpha.

## Mapa de shaders

- Lista do jogo: `SHProto/Content/PipelineCaches/Windows/SHProto_PCD3D_SM6.recorded.upipelinecache`, versao 25, 13.174 entradas (1.827 compute, 10.022 graficos, 1.325 ray tracing). O arquivo do usuario, em `Saved`, tem o mesmo formato e so e gravado ao fechar o jogo.
- Toda pipeline desenhada que nao esta na lista passa por CacheGraphicsPSO (0x3FA06E0), CacheComputePSO (0x3FA0320) ou CacheRayTracingPSO (0x3FA0AD0). As ~900 criadas ao carregar uma partida sao, pelo codigo, pre-compilacoes por componente (r.PSOPrecaching=1), que so entram no arquivo se forem usadas.
- Precompile (0x406B290) trata os tipos 1 e 0 e ignora o 2 (ray tracing). `src/mapa.inl` desvia a chamada em 0x40701FD e pede uma pipeline parcial por shader a GetAndOrCreateRayTracingPipelineState (0x3FAD100).
- Cerca de 30 pipelines por partida sao criadas na thread de renderizacao e nunca entram no arquivo; na primeira vez somaram 1,35 s. Origem nao confirmada (suspeita: FSR).
- Medido no jogo em 28/12/2026 (RX 9070 XT, ray tracing ligado). Abertura: 1.324 shaders pedidos, nenhum erro. Com o cache do driver frio, 137 s somados em cerca de 9 s de relogio, com quadros de 0,2 a 0,3 s no carregamento e cerca de 1 GB a mais de RAM; na abertura seguinte, 0,4 s somados e 0,2 GB.
- Partida de 12 min (012259): nos 40 s apos carregar, 6 pipelines de ray tracing criadas (0,3 s), contra 382 (57 s) na primeira vez de 194326 e 374 (14 s) em 195225, com o driver ja aquecido. Nao se sabe se o jogo salvo era o mesmo.
- Na partida toda, 176 pipelines de ray tracing (33 s somados, em segundo plano) ainda foram criadas jogando. Tudo indica que nao sao shaders fora da lista, e sim o jogo remontando a pipeline completa da cena quando entra um material novo (inferencia, sem registro direto do conteudo de cada uma):
  - Quase todas vem sozinhas, com piso de ~65 ms, e em rajadas formam escada (135, 191, 233, 288, 342, 400 ms), como pedidos em fila. Shader isolado em cache leva ~1 ms.
  - CacheRayTracingPSO (0x3FA0AD0) anota todo shader de ray tracing que nao esteja na lista, com contagem de uso 1, e o salvamento (0x3FC4614) aceita entradas com contagem acima de 0. Mesmo assim o arquivo do usuario ficou sem nenhuma de ray tracing, enquanto 2 de compute foram gravadas na mesma partida. Logo, os shaders usados ja estavam na lista.
  - Portanto nao ha o que acrescentar ao mapa por essa via. A remontagem depende dos materiais em cena e roda em segundo plano: nos trechos entre cargas nenhum quadro passou de 50 ms.


0.2.1: a 0.2.0 caia (887A0006) ao carregar o hospital com ray tracing. Causa isolada em `LimiteBLAS`: 8 quedas em 8 cargas com ele (uma so com ele ligado), 0 em 7 sem ele, 0 em 16 no original. Com `MaxBuiltPrimitivesPerFrame` acima de 0, o motor troca a montagem imediata por uma fila (0x40009D0, processada em 0x3FFED20); por que isso trava a placa na troca de fase nao foi provado. Desligar so ele levava as travadas de 1,1 para 6,5 por minuto. Agora `blasThread` solta o limite com 150 ms sem quadro, fila acima de 200 pedidos ou mais de 200 montagens em 100 ms, e o religa depois de 15 s calmos. Teste: 10 aberturas e 15 cargas do hospital sem queda, 1,9 travada por minuto em 12 voltas (original: 10,1 em 19).
Aberto: uma abertura da 0.2.0 perdeu a placa com 887A0007 aos 19,7 s, 0,7 s depois do aviso do aquecimento de ray tracing (1 em 18 aberturas da 0.2.0; 0 em 9 da 0.2.1). Ali o limite ja estava ligado; na 0.2.1 ele so entra depois de 15 s calmos. Nao da para dizer qual dos dois foi.

Travadas que restam na floresta (2 s antes da primeira cena e 46 s depois dela), 3 voltas com amostragem: nas 3, e nos dois pontos, a thread de render passa 39 a 56% do quadro travado em 0x5068E30, que nao aparece nos quadros vizinhos. Pelo codigo, e a criacao de uma textura de cubo (6 faces por N niveis; a tabela da classe usa o texto "Cube: %dx%d [%s]"). Para cada face e nivel ela trava e destrava a textura pelas versoes genericas (0x3FC0010 e 0x3FC1130), e cada uma despacha os comandos e espera a RHIThread (0x3FCB100). Isso combina com os envios a placa subirem de ~25 para ~90 no quadro. O resto do quadro travado tem outras causas (na primeira, tambem entram ~40 geometrias de ray tracing).

Teste (`src/cubo.inl`, `JuntarCubo=1`): so o primeiro pedaco de cada textura espera; os demais vao direto a trava do D3D12 (0x32B9750 e 0x32B9F30). Em 10 voltas, contra 9 da mesma versao sem isso: a travada antes da cena foi de 30 para 24 ms; a dos 46 s, de 27 ms em 9 de 9 para 21 ms em 6 de 10; pior travada de 31,7 para 23,9 ms; tempo perdido de 12,8 para 6,7 ms/min. 9 cargas do hospital sem queda. O registro confirma uma textura criada em cada um dos dois pontos. A imagem dos reflexos nao foi comparada.
Na mesma compilacao, a fila acima de 200 so solta o limite com mais de 20 ms sem quadro (ou acima de 350): 0 solturas andando na rua em 10 voltas, com a fila em ate 213.

Cena: roda a 30 quadros por segundo (mediana de 33,3 ms), no original tambem, e tem um quadro de ~50 ms no original e ~40 com o patch perto do comeco e do fim. As contas de travadas excluem a cena e meio segundo de cada lado.

## Sessao jogada com a 0.2.2-teste3 (28/12, 14h53 a 15h08, registro detalhado, uma sessao so)

Sem queda. Rua (55 a 628 s): 11 travadas em 573 s. Em 7 delas ha criacao de textura de cubo na thread de render: o que sobra e a espera da primeira trava da textura (0x3FCB100, por 0x3FC0010), de 4 a 7 amostras de 1 ms nas cinco detalhadas da rua. As outras: 76,4 s sem analise; 198,0 s leitura de disco e envio de paginas do Lumen; 279,6 s thread do jogo (0x4AD7540); 585,5 s criacao de buffers de indice (0x4EAD2C0), que tambem espera em trava.
Hospital depois da chegada (672 a 850 s): 10 momentos de travada em 178 s, pior quadro 26,1 ms; 4 tem textura de cubo, as de 743 e 804 s junto com trabalho do Nanite (0x3360F00). Em 777,8 e 779,6 s, liberacao de memoria e disputa de trava do alocador.
Chegada ao hospital (665,9 s): 124 ms com 3 montagens de pipeline de ray tracing (319 ms somados entre threads).
Dois quadros de ~70 ms (630,7 e 851,6 s), poucos segundos antes de sair para o menu e de fechar: no primeiro a thread do jogo esta na UMG; provavel abertura do menu de pausa.
Proximo passo a tentar: tirar tambem a espera da primeira trava da textura de cubo.
