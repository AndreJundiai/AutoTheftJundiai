# Perfil de desempenho: alocação de memória por quadro (lógica do jogo)

Gerado em 01/12/2026 com a skill `/perf-profile`, aplicando a regra 2 das diretrizes de desempenho do `CLAUDE.md` (zero alocação no loop).

## Entradas

| Entrada | Situação |
|---|---|
| Código-fonte (`src/`) | ENCONTRADO |
| Medição em execução | GERADA nesta sessão, com o jogo rodando no Chromium (cidade de teste) |
| Metas de desempenho (`performance.*` / FPS alvo / draw calls / memória) | **AUSENTES**: o repositório não tem `project.yaml` nem metas registradas |
| Aparelho alvo (celular real) | **AUSENTE**: o servidor não tem GPU nem celular; "CPU 4× mais lenta" é só uma aproximação |

## Metas

| Métrica | Meta | Medido | Situação |
|---|---|---|---|
| Tempo de quadro | não definida | lógica: mediana de 0,6 ms; p99 de 2,3 ms; com CPU 4× mais lenta, mediana de 2,6 ms e p99 de 8,8 ms | NÃO AVALIADO (sem meta) |
| Memória | não definida | lixo de 35,8 KB por quadro (era 72,6) | NÃO AVALIADO (sem meta) |
| Tempo de carregamento | não definida | não medido | NÃO AVALIADO |
| Draw calls | não definida | não medido nesta rodada | NÃO AVALIADO |

## Como foi medido

- `tools/perf/alocacao-por-sistema.cjs` roda o `_frame` com o desenho final desligado, centenas de vezes. Mede o lixo **exato** (crescimento do heap, com a área de objetos novos aumentada para não haver coleta no meio) e quanto cada sistema contribui. Cada sistema é desligado um por vez, e a base é medida antes e depois dele.
- `tools/perf/comparar-alocacao.cjs` compara o build de produção de antes com o de depois, com 3 rodadas de cada e a mediana.
- Atenção: o amostrador de heap do Chrome, por padrão, **não conta objetos que já foram coletados**. Ele precisa de `includeObjectsCollectedByMinor/MajorGC`. Sem isso, o lixo parecia 0,5 KB por quadro.

## Resultado (build de produção, mediana de 3 rodadas)

| | Antes | Depois |
|---|---|---|
| Lixo por quadro | 72,6 KB | **35,8 KB (−51%)** |
| Lógica, mediana | 0,6 ms | 0,6 ms |
| Lógica, p99 | 2,6 ms | 2,3 ms |
| Lógica com CPU 4× mais lenta, mediana | 3,1 ms | **2,6 ms** |
| Lógica com CPU 4× mais lenta, p99 | 10,1 ms | **8,8 ms** |

## Pontos críticos encontrados e corrigidos

| # | Onde | Problema | Correção |
|---|---|---|---|
| 1 | 90 chamadas em 24 arquivos | `Math.hypot` **cria ~36 B por chamada** (medido; o V8 não o embute) | `hyp()` em `core/math.js`, com `Math.sqrt` |
| 2 | `RoadGraph.pointOn` / `_pose` | objeto novo por carro ou pedestre por quadro, mais um spread | classe `Pose` com `Float64Array`, uma por entidade |
| 3 | `RoadGraph.edge` | `.find` com função nova a cada chamada | laço simples |
| 4 | `RoadGraph` (grade) | chave de texto `"x,z"` a cada consulta; `push(...l)` | chave numérica e lista de saída reaproveitada |
| 5 | `TrafficController._ahead` | função interna que muda `best` (número em caixa) | laços simples |
| 6 | `Game._ctx` | objeto com 4 funções novas por quadro, mais `concat` | objeto criado uma vez; só os números são atualizados |
| 7 | `Game` (eventos, som, HUD) | `filter`, objeto do som e objeto do HUD com ~10 textos por quadro | compactação no próprio array; objetos reaproveitados; HUD a 10×/s |
| 8 | `Collisions` | arrays e objetos a cada teste de colisão; spread, `filter` e `map` das listas de carros | rascunhos do módulo (`Float64Array`); laços diretos |
| 9 | `RealCrowd.update` | `sort`, `slice`, `map`, `filter` e `Set` novos por quadro | inserção ordenada em vetor fixo |
| 10 | `Profiler` | `{}` mais `Object.entries`, `filter` e `reduce` por quadro | valores zerados no lugar; janela em anel (`Float64Array`) |
| 11 | `NPCController._evaluate` e `update` | objeto `scores` e `Object.entries`; spread do contexto; objeto `threat` novo | variáveis simples; `Object.assign` num objeto fixo |
| 12 | `HUD.bubbles` e `minimap` | `map`, spread, `filter` e `sort` por quadro; um array por ponto desenhado | seleção em vetor fixo; texto trocado só quando muda; coordenadas sem arrays |
| 13 | `WorldStreamer.nearbyLights` e `nearbyLamps` | arrays novos e `sort`/`slice` | listas e pool reaproveitados; inserção ordenada |
| 14 | `Physics.move` e `rayDist`, câmera, carro | objetos de resultado, deslocamento, `quatY` e `new Ray` por quadro; `body.translation()` | objetos reaproveitados; posição passada pelo chamador |
| 15 | `police()` | `filter` 4× por quadro | lista guardada |

## O que sobra (por ordem)

1. **Trânsito (`_follow`, ~66 B por carro por quadro):** são números em "caixa" no V8. Caminho: guardar o estado dos carros em `Float64Array` (ECS de verdade: velocidade, rumo e `t` em arrays por entidade). Esforço **M**.
2. **Rapier no jogador a pé e no carro:** `computeColliderMovement` e `computedMovement` criam vetores pela ligação com o WebAssembly. Dá para evitar só com a API "raw" do Rapier. Esforço **M**, risco médio.
3. **`animateRealHuman` (three.js `AnimationMixer`):** alocação interna do three.js. Precisa investigar, por exemplo trocando o mixer por amostragem manual do clipe.
4. **Minimapa:** os marcadores ainda são objetos novos a cada 0,12 s. Ganho rápido, esforço **P**.

## Decisão (fase 5, modo autônomo)

Os itens 1 e 2 (esforço M) ficam **adiados** como problema conhecido. A sugestão é uma próxima rodada focada em ECS para o trânsito, que também cumpre a regra 1 das diretrizes.

Veredito: **COMPLETO**. Relatório gerado. As metas continuam NÃO AVALIADAS, porque nenhuma meta foi definida. Para avaliar de verdade, defina o FPS alvo e o limite de memória e meça num celular real.
