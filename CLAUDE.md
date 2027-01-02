# Resenha Jundiaí — instruções do projeto

- **Fluxo de git (pedido do dono do repositório):** todo trabalho vai direto para a `main` — commit e push na `main` ao terminar cada mudança, sem branch separada e sem perguntar antes. Cada push na `main` publica só o site; o APK e a versão de PC (Release `cpp-vN`) saem à mão, por "Run workflow" em `cpp.yml`, quando o dono pedir (2027-01-02). Não acompanhar os testes do GitHub depois do push; recado curto e simples.
- Antes do push: `npm test` (unidade) e `cpp/testes.sh tudo`; para mudanças que o jogador vê, também uma captura de tela.
- **O jogo é o de `cpp/`** (navegador, Android, Windows e Linux). A versão JavaScript (`src/`, `android/`, `desktop/`) foi descontinuada pelo dono em 2026-12-29: fica só no GitHub, sem publicação nem novidades.
- **Nome e marcas (pedido do dono):** o jogo é "Resenha Jundiaí" (RJ). Nenhuma marca real, nome de outro jogo ou termo técnico na tela; termos técnicos só em "Licenças de terceiros". `tests/unit/publicacao.test.mjs` confere.
- Mapa só em tempo de execução (Overture Maps → OpenStreetMap → OpenFreeMap, com cache local); nada de dados geográficos embutidos.
- Arquitetura: seguir a skill `diretor-projeto` (`.claude/skills/diretor-projeto/SKILL.md`) em todo pedido — diagnóstico, plano e código modular, sem arquivos soltos nem lógica duplicada.
- **Logs (pedido do dono):** o jogo C++ grava `logs/resenha-<data>.log` (ver `logs/README.md`). Logs coletados ou recebidos vão para `logs/coletados/` ou `logs/recebidos/`; cada rodada de análise (o que apareceu e o que foi corrigido) é registrada em `logs/ANALISE.md`, para ir aprimorando o jogo.
- **Inspetor (pedido do dono):** toda vez que rodar `cpp/inspetor.sh`, o relatório ao dono traz "o que precisa melhorar" e "o que precisa acrescentar"; depois **implementar** os itens das duas listas, um por vez, testar, publicar e atualizar `logs/INSPETOR.md`. Mudança de dificuldade continua sendo mostrada antes em opções.
- **Andamento (pedido do dono):** em toda tarefa longa, cada recado diz a porcentagem feita e o tempo que falta, calculados com tempos medidos (duração do `ctest` anterior, do último CI). Sem medida, dizer que não há estimativa.
- Estabilidade: seguir a skill `health-guard` (`.claude/skills/health-guard/SKILL.md`) em toda tarefa longa — leitura com `head`/`tail`, parar após 2 falhas iguais, servidores em background com timeout, `/compact` depois de muitas leituras, `Glob`/`Grep` em vez de `find`/`grep`.
- **Diretrizes de desempenho (pedido do dono — valem para todo código novo ou alterado; o motor é JavaScript/three.js, então elas são aplicadas no equivalente web):**
  1. **Arquitetura orientada a dados:** sistemas novos guardam o estado em arrays (de preferência `Float32Array`/`Int32Array` indexados por entidade) e processam em laço contínuo, no estilo ECS (componentes = arrays, sistemas = funções). Nada de herança profunda; composição sobre classe.
  2. **Zero alocação no loop:** dentro de `update`/`render`/`draw` (a cada quadro) é proibido criar objetos, arrays, closures ou `new THREE.*`. Use pools de objetos, vetores/matrizes temporários reutilizados (`const _v = new THREE.Vector3()` no módulo) e buffers pré-alocados. Spread (`[...a]`), `slice`, `map`, `filter` e template strings ficam fora do caminho quente.
  3. **Concorrência:** IA pesada, pathfinding (A*), geração do mapa e decodificação de dados rodam em Web Worker ou em fatias com orçamento por quadro; carregamento sempre assíncrono e em streaming (como o mapa e o relevo já fazem).
  4. **Gráficos:** objetos repetidos usam `InstancedMesh`/geometria mesclada (um draw call por material); tudo que é grande tem frustum culling e LOD; shaders compartilhados por `customProgramCacheKey` e pré-compilados na tela de título (nada compila durante o jogo).
  5. **Missões:** lógica de missão orientada a eventos (barramento de eventos), desacoplada da renderização; roteiros de narrativa em dados (JSON) ou Lua (via WebAssembly, ex.: wasmoon) quando a missão for nova.
  6. **Qualidade:** inspirar-se em EnTT, JoltPhysics, bgfx e Raylib; código completo, comentado, sem trechos faltando; toda mudança de desempenho é medida antes e depois (profiler do jogo, smoke com CPU limitada).
- **Versão C++:** pasta `cpp/` — C++20 + raylib 6.2 + Jolt 5.2 (CMake baixa as dependências). Fases em `cpp/README.md`. Testes em níveis: `cpp/testes.sh rapido` a cada mudança, `medio` ao fechar um grupo, `completo` no final. Antes do push de mudanças em `cpp/`: `cpp/testes.sh tudo`; o teste reprova se houver alocação no sistema dentro do laço.

## graphify

This project has a knowledge graph at graphify-out/ with god nodes, community structure, and cross-file relationships.

Rules:
- When graphify-out/graph.json exists, use the graph before your first grep, search or source-file read for a codebase question, and put this rule in every subagent prompt that explores code. For a precise structural lookup, run a terse `file:line` command — `graphify def NAME`, `graphify callers NAME` / `graphify callees NAME` (add `--depth 3` for callers of callers), `graphify chain FROM TO`, `graphify importers FILE`, `graphify tests NAME`, or `graphify outline FILE`; `callers` already cross-checks with rg, so do not grep again to confirm. Use `graphify query "<question>"` for a broad question about how a feature spans files. Read raw files only for the lines these commands point to. Use `graphify path "<A>" "<B>"` for relationships and `graphify explain "<concept>"` for focused concepts. When the answer is under a Markdown heading, `graphify section "<heading>"` prints that section's text, so the .md need not be opened. These return a scoped subgraph, usually much smaller than GRAPH_REPORT.md or raw grep output.
- If graphify-out/wiki/index.md exists, use it for broad navigation instead of raw source browsing.
- Read graphify-out/GRAPH_REPORT.md only for broad architecture review or when query/path/explain do not surface enough context.
- After modifying code, run `graphify update .` to keep the graph current (AST-only, no API cost).
- A committed graphify-out/graph.json is rewritten whole on every build, so a large diff to it in a pull request is expected. Do not flag it as churn or suggest skipping the graph rebuild or its hooks.

### Regras do dono para o grafo
- Em sessão nova, consulte o grafo primeiro para saber onde as coisas estão e como se conectam. Abra o arquivo só quando precisar do código exato.
- Se o código mudou depois do grafo, avise e rode `graphify update .` antes de responder com base nele.
- Documentos, PDFs e imagens só entram no grafo se o dono pedir, porque isso gasta tokens.
- `cpp/src/main.cpp` entra só em parte (o Graphify não consegue ler o arquivo todo): para ele, use grep e leia o trecho.
