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
| Sombra do sol | não | 1024 | 2048 | 4096 |
| Suavização (MSAA 4×) | não | não | sim | sim |
| Relevo fino e brilho das luzes (PC) | não | não | sim | sim |
| Oclusão de ambiente | não | não | não | sim |
| Carro detalhado até | 12 m | 18 m | 26 m | 42 m |
| Pessoa detalhada até | 7 m | 10 m | 15 m | 26 m |
| Carros no trânsito | 12 | 18 | todos | todos |
| Pedestres | 14 | 22 | todos | todos |
| Mobiliário de rua | versão simples | completo de perto | completo de perto | completo de perto |

O jogo começa no ALTO no PC e no MÉDIO no celular e no navegador. Se o aparelho não der conta, `core/Ritmo` baixa a
resolução, a sombra e a distância sozinho.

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

## Como medir no seu computador

1. Jogue e aperte **F3**: aparece o painel com o tempo de quadro. O log em `logs/` grava o desempenho a cada 60 s.
2. Para uma medida repetível, na pasta do jogo:

```bash
ATJ_QUALIDADE=2 ATJ_PASSEIO=20 ./atj --teste-mapa 9 /tmp/medida
```

A linha `perfil` traz a média por etapa e a linha `piores`, os piores quadros. Repita duas vezes e compare a mesma
qualidade nas duas versões.
