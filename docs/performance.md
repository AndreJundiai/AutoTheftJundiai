# Desempenho da versão C++

## O que foi e o que não foi medido

As medidas abaixo são de um servidor **sem placa de vídeo** (4 núcleos Xeon a 2,1 GHz): o processador desenha tudo.
Servem para comparar uma versão com a outra na mesma máquina. **Não dizem quantos FPS o jogo faz num PC ou celular.**

**As metas de 30 FPS (entrada) e 60 FPS (intermediário) ainda não foram verificadas.** Falta medir em máquina de
verdade; o passo a passo está no fim desta página.

## Qualidades

Escolha na tela de título, em QUALIDADE. Fica gravada. Para forçar uma: `ATJ_QUALIDADE=0` a `3`.

| | BAIXO | MÉDIO | ALTO | ULTRA |
|---|---|---|---|---|
| Resolução da cena | até 400 linhas | até 560 linhas | tela cheia (celular: 720) | tela cheia (celular: 720) |
| Shader do mundo | leve | leve | completo | completo |
| Névoa opaca em | 460 m | 690 m | 1200 m | 1430 m |
| Árvore e poste completos até | 35 m | 55 m | 80 m | 80 m |
| Sombra do sol | não | 1024 em 190 m, 4 leituras | 2048 em 300 m | 4096 em 300 m |
| Filtro da imagem | só a cor | bordas suaves (FXAA) e cor | o mesmo | o mesmo |
| Relevo fino e brilho das luzes (PC) | não | não | sim | sim |
| Oclusão de ambiente | não | não | não | sim |
| Carro detalhado até | 9 m (estacionado: 5 m) | 14 m | 26 m | 42 m |
| Pessoa detalhada até | 7 m | 10 m | 15 m | 26 m |
| Carros no trânsito | 12 | 18 | todos | todos |
| Pedestres | 14 | 22 | todos | todos |
| Mobiliário de rua | versão simples | completo de perto | completo de perto | completo de perto |

Sem escolha no menu vale **AUTO** (`platform/Aparelho`): parte de memória, núcleos e placa de vídeo. PC começa no ALTO (MÉDIO com menos de
5,5 GB ou vídeo Intel antigo; BAIXO sem placa); celular começa no BAIXO (no aplicativo, MÉDIO com placa forte conhecida e mais de 5,5 GB; no navegador, sempre BAIXO); navegador do computador, no MÉDIO (BAIXO sem placa). Se o aparelho
não der conta, `core/Ritmo` baixa a resolução, a sombra e a distância sozinho e, no AUTO, por fim a qualidade. A troca vale na hora, pela pausa.

## Medidas (2026-12-22)

Janela de 1280×720, mapa real, 20 m/s cruzando blocos. Tempo de processador por quadro, em ms.

| Qualidade | Cena | Sombra | Tela | Triângulos do mapa | Desenhos do mapa |
|---|---|---|---|---|---|
| BAIXO, antes | 31,5 / 32,2 / 35,0 | 0 | 9,9 | 143 mil | 82 |
| BAIXO, agora | 42,9 / 44,2 / 40,1 | 0 | 10,4 | 173 mil | 81 |
| MÉDIO, agora | 75,5 | 7,1 | 11,1 | 313 mil | 145 |
| ALTO, antes | 83,8 / 81,1 | 2,5 / 2,8 | 18,0 | 312 mil | 191 |
| ALTO, agora | 97,2 / 96,5 | 7,5 | 18,0 | 421 mil | 195 |
| ULTRA, agora | 123,3 | 8,6 | 32,7 | 536 mil | 241 |

"Antes" é o commit `750e687`, o último da `main` antes deste trabalho. MÉDIO e ULTRA têm uma medida só. Entre rodadas
iguais a cena varia uns 4 ms. Uma medida do "ALTO, antes" foi descartada e refeita: nela até a física, que não depende
do desenho, saiu 70% mais lenta.

**Esta versão é mais pesada que a anterior:** cerca de 10 ms a mais de cena no BAIXO (30%) e 14 ms no ALTO (17%), mais
5 ms de sombra no ALTO. É o preço dos modelos novos, do mobiliário e das pessoas a mais.

O que foi investigado no BAIXO:

- Shader da chuva e do relevo: cortar os dois não mudou o tempo além da variação normal.
- Pessoas: sem elas a cena cai de 45 para 38 ms.
- Mobiliário de rua: a primeira versão somava 74 mil triângulos nesta cena; hoje são cerca de 42 mil. O semáforo ganhou
  versão de longe e o BAIXO usa só as versões simples.
- O resto da diferença deve vir do carro dirigido, sempre visível e agora com 21 mil triângulos (eram 13 mil). Não foi
  medido em separado.

Física, IA, mapa e HUD somam menos de 3 ms por quadro em todas as qualidades. O teste automático também reprova se o jogo
alocar memória dentro do laço.

## Rodada 15: antes e depois

Servidor sem placa de vídeo, 1280×720, `ATJ_PASSEIO=20`, 5 s. Antes = `a305a05` (4 a 5 medidas); depois = Rodada 15 (2 medidas).

| | BAIXO | MÉDIO | ALTO | ULTRA |
|---|---|---|---|---|
| Cena, antes (ms) | 43 a 49 | 67 a 77 | 92 a 102 | 126 a 130 |
| Cena, depois (ms) | 39 a 40 | 57 a 61 | 88 | 103 a 114 |
| Sombra, antes → depois (ms) | 0 | 6 a 7 → 4,4 | 6 a 8 → 6,5 | 8 a 9 → 7,6 |
| Filtro e tela, antes → depois (ms) | 10 a 12 → 6,3 | 10 a 11 → 10,4 | 18 a 19 → 20 | 34 a 35 → 34 |
| Pico de memória, antes → depois (GB) | 1,36 → 1,16 | 1,81 → 1,48 | 1,85 → 1,51 | 1,89 → 1,62 |

A memória varia com os blocos do mapa que calham de estar carregados. Os vértices, no mesmo trajeto no ALTO, foram de 345 para 230 MB.
Tempo de placa de vídeo, FPS e memória de um celular de verdade **não** foram medidos.

## Visual das ruas (Rodada 17)

Servidor sem placa de vídeo, 1280×720, câmera parada a 7 m das lojas, shader em cache, duas rodadas alternadas (ms da cena, antes → depois):
BAIXO 40,5 → 42,7 e 30,6 → 30,2; ALTO 70,1 → 79,5 e 75,7 → 81,3. Tudo é conta no shader, até 42 m: nenhum triângulo, textura ou desenho a mais.

## Rodada 18: só velocidade (2026-12-24)

Pedido do dono: o jogo estava lento e piorava a cada versão. Nada de novo entrou; antes = `c362970` (cpp-v48).

**Navegador num celular emulado** (Chromium sem placa de vídeo, 800×360, toque, qualidade automática, frente do Empório da Resenha; oito medidas de 3 s por rodada, duas rodadas):

| | Antes | Depois |
|---|---|---|
| Quadros por segundo | 4,3 a 7,7 (média 5,4) | 10,0 a 13,7 (média 12,1) |
| Velocidade do tempo do jogo | câmera lenta (cada quadro valia no máximo 0,05 s: ~1/4 da real) | real, a partir de 10 quadros/s |
| Ajuste automático | desce em ~10 s e **volta ao pesado** | chega ao mais leve em ~2 s e fica |

**Servidor sem placa de vídeo** (1280×720, `ATJ_PASSEIO=20`, duas rodadas em série):

| | BAIXO | MÉDIO | ALTO (uma rodada) |
|---|---|---|---|
| Cena, antes (ms) | 50,4 / 49,7 | 86,1 / 83,5 | 115,9 |
| Cena, depois (ms) | 31,6 / 33,3 | 58,5 / 60,3 | 115,2 |
| Triângulos do mapa | 165 → 79 mil | 265 → 181 mil | 352 → 332 mil |

O celular abria no MÉDIO e agora abre no BAIXO: sombra + cena + tela, de ~106 para ~40 ms nesta máquina.

O que mudou:

- `render/FogLeve.hpp`: shader próprio do BAIXO e do MÉDIO. Luz por vértice; sem ruído, loja por dentro, pedra e folha uma a uma. Sem
  `discard`, que no celular obriga a placa a pintar até o que está escondido.
- `render/Programa`: troca o shader com o jogo aberto, mantendo o id. Quem guarda local de uniform refaz em `religar()` (Multidao, ModelosCarro).
- `Streamer::draw`: prédios primeiro, do mais perto ao mais longe, sem mistura de cores.
- Carros estacionados e o Empório da Resenha só são desenhados quando aparecem na câmera.
- Névoa mais perto e árvores completas só de perto no BAIXO e no MÉDIO.

**Não medido:** celular de verdade. O ganho de não usar `discard` e de pintar de perto para longe depende da placa do aparelho.

## Memória

Com os 9 blocos do mapa carregados:

| | Versão anterior | Primeira versão desta branch | Agora |
|---|---|---|---|
| PC sem placa de vídeo, pico do processo (MÉDIO) | 1,2 GB | 2,8 GB | 1,6 GB |
| Navegador, memória do jogo (limite de 1 GB) | não medido | estourou e o jogo travou | 775 MB (varia; ver Rodada 14 de `logs/ANALISE.md`: 770 a 782 MB) |

No PC sem placa de vídeo a conta inclui o que normalmente ficaria na memória da placa.

O teste no navegador mostrou o problema: as peças de rua são copiadas em cada quarteirão e somavam 7,6 milhões de
triângulos na área carregada. Correções:

- `MeshData::upload` solta a cópia que o raylib guardava de cada malha já enviada.
- As malhas são compactadas assim que cada célula fica pronta, e o espaço que sobra é devolvido.
- Ar-condicionado e caixa-d'água altos usam a versão simples também de perto.

## Fofoca, Fases 1 e 2 (2026-12-24)

Celular emulado no navegador (800 × 360, sem placa de vídeo), 24 s de jogo: 12,7 quadros/s antes; 12,1 e 15,0 em duas medidas depois. Sem diferença que a medida enxergue. Zero alocação do sistema por quadro no `roteiro_mapa_real`.

## Serra do Japi (2026-12-24)

Qualidade mínima, 800 × 360, sem placa de vídeo: 29,6 e 31,4 ms por quadro olhando para a serra, 29,2 e 29,8 sem ela (`ATJ_SEM_SERRA=1`); no meio da mata, 24,8 a 25,9 ms. Celular emulado no navegador: 13,1 e 11,3 quadros/s.

## Os outros lugares (Fase 4, 2026-12-25)

Qualidade mínima, 800 × 360, sem placa de vídeo, duas medidas de cada versão, alternadas. "Antes" é a versão publicada `cpp-v52`.

| Onde | Quadro médio antes | depois | Memória de pico antes | depois | Montar um bloco antes | depois |
|---|---|---|---|---|---|---|
| Empório da Resenha | 46,9 ms | 46,8 ms | 1.168 MB | 1.154 MB | 722 ms | 636 ms |
| Catedral | 45,8 ms | 46,2 ms | 1.158 MB | 1.187 MB | 789 ms | 609 ms |

- Quadro e memória: a diferença é menor que a variação entre duas medidas iguais.
- Os blocos montam mais rápido porque 2.632 dos 35.000 prédios (7,5%) eram montados e desenhados duas vezes, na emenda entre dois ladrilhos do mapa. Agora, uma vez só.

## Como medir no seu computador

1. Jogue e aperte **F3**: aparece o painel com o tempo de quadro. O log em `logs/` grava o desempenho a cada 60 s.
2. Para uma medida repetível, na pasta do jogo:

```bash
ATJ_QUALIDADE=2 ATJ_PASSEIO=20 ./atj --teste-mapa 9 /tmp/medida
```

A linha `perfil` traz a média por etapa e a linha `piores`, os piores quadros. Repita duas vezes e compare a mesma
qualidade nas duas versões.
