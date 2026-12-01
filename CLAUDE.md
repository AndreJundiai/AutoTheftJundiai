# Auto Theft Jundiaí — instruções do projeto

- **Fluxo de git (pedido do dono do repositório):** todo trabalho vai direto para a `main` — commit e push na `main` ao terminar cada mudança, sem branch separada e sem perguntar antes. Cada push na `main` gera o APK e a versão PC (Release `apk-vN`).
- Antes do push: `npm test` (unidade) e `npm run build`; para mudanças que o jogador vê, também `npm run smoke` e uma captura de tela.
- Jogo web (Vite 5, JavaScript, three.js, Rapier). Android: Capacitor (`android/`). PC: Electron (`desktop/`).
- Mapa só em tempo de execução (Overture Maps → OpenStreetMap → OpenFreeMap, com cache local); nada de dados geográficos embutidos.
- Estabilidade: seguir a skill `health-guard` (`.claude/skills/health-guard/SKILL.md`) em toda tarefa longa — leitura com `head`/`tail`, parar após 2 falhas iguais, servidores em background com timeout, `/compact` depois de muitas leituras, `Glob`/`Grep` em vez de `find`/`grep`.
- **Diretrizes de desempenho (pedido do dono — valem para todo código novo ou alterado; o motor é JavaScript/three.js, então elas são aplicadas no equivalente web):**
  1. **Arquitetura orientada a dados:** sistemas novos guardam o estado em arrays (de preferência `Float32Array`/`Int32Array` indexados por entidade) e processam em laço contínuo, no estilo ECS (componentes = arrays, sistemas = funções). Nada de herança profunda; composição sobre classe.
  2. **Zero alocação no loop:** dentro de `update`/`render`/`draw` (a cada quadro) é proibido criar objetos, arrays, closures ou `new THREE.*`. Use pools de objetos, vetores/matrizes temporários reutilizados (`const _v = new THREE.Vector3()` no módulo) e buffers pré-alocados. Spread (`[...a]`), `slice`, `map`, `filter` e template strings ficam fora do caminho quente.
  3. **Concorrência:** IA pesada, pathfinding (A*), geração do mapa e decodificação de dados rodam em Web Worker ou em fatias com orçamento por quadro; carregamento sempre assíncrono e em streaming (como o mapa e o relevo já fazem).
  4. **Gráficos:** objetos repetidos usam `InstancedMesh`/geometria mesclada (um draw call por material); tudo que é grande tem frustum culling e LOD; shaders compartilhados por `customProgramCacheKey` e pré-compilados na tela de título (nada compila durante o jogo).
  5. **Missões:** lógica de missão orientada a eventos (barramento de eventos), desacoplada da renderização; roteiros de narrativa em dados (JSON) ou Lua (via WebAssembly, ex.: wasmoon) quando a missão for nova.
  6. **Qualidade:** inspirar-se em EnTT, JoltPhysics, bgfx e Raylib; código completo, comentado, sem trechos faltando; toda mudança de desempenho é medida antes e depois (profiler do jogo, smoke com CPU limitada).
