# Auto Theft Jundiaí — versão C++

Porte do jogo (que hoje é JavaScript/three.js, na raiz do repositório) para **C++20 + raylib 6.2 + Jolt Physics 5.2**.
O jogo em JavaScript continua sendo o publicado (GitHub Pages, APK, PC) até a versão C++ alcançá-lo.

## Fase 1 (esta): base jogável — PRONTA

- janela, câmera em terceira pessoa (a pé e atrás do carro);
- cidade de teste (quarteirões com prédios: **uma malha só, 1 draw call**; cada prédio é uma caixa estática no Jolt);
- **Nathan** (o mesmo modelo glTF do jogo web) andando com animação interpolada, sobre o `CharacterVirtual` do Jolt;
- **carro com física de verdade** (Jolt `WheeledVehicleController`: 4 rodas com suspensão, motor, câmbio, diferencial traseiro, freio de mão);
- **entrar e sair do carro** como máquina de estados (estilo GTA), desacoplada por **barramento de eventos**;
- **zero alocação no sistema dentro do laço**, provado pelo teste (o Jolt usa um **pool/arena** de 32 MB reservado no início).

### Arquitetura (sistemas separados, comunicação por eventos)

```
entrada (teclado | roteiro de teste)
   │  FrameInput
   ▼
EnterExit (máquina de estados) ──eventos──▶ EventBus ──▶ HUD (aviso na tela)   [áudio/missões: fases 4–5]
   │ estado: APE / ENTRANDO / DIRIGINDO / SAINDO
   ├─▶ DriveInput ─▶ Vehicle (Jolt: rodas, suspensão, motor) ┐
   └─▶ FootInput  ─▶ Player  (Jolt: CharacterVirtual)        ├─▶ Physics::step (passo fixo 60 Hz × 2 sub-passos, multithread)
                                                              ┘
câmera ◀─ posição do carro/jogador          desenho: World (1 draw call) + carros + Nathan (glTF animado) + HUD
```

Por que assim (skill `open-world-gta-dev` + diretrizes do `CLAUDE.md`):
- **Entrar/sair não conhece a física nem o HUD:** recebe comandos, muda de estado e publica eventos (`EntrouNoCarro`,
  `EntradaRecusada`, `SaidaBloqueada`…). Missões, som e HUD só escutam o barramento → dá para testar e trocar cada parte.
- **Sair do carro verifica o lado livre** (raio do Jolt): esquerda; se tiver parede, direita; se os dois estiverem
  bloqueados, não sai (evita o jogador nascer dentro de um prédio).
- **Física em passo fixo:** dirigibilidade igual a 30 ou 144 FPS.
- **Memória:** o barramento é uma fila circular fixa; mundo, carros e personagem são criados antes do laço; o Jolt
  aloca a cada passo ao reorganizar a árvore de colisão, então recebe um **alocador de pool** (arena + listas livres
  por tamanho) — esses pedidos reaproveitam blocos e **nada vem do sistema no laço** (`core/AllocCounter.cpp`).

### Arquivos

| arquivo | o quê |
|---|---|
| `src/main.cpp` | laço do jogo, câmera, HUD, modo `--teste` |
| `src/core/AllocCounter.*` | contador de alocações + pool/arena do Jolt + rastreamento (`ATJ_RASTREAR=1`) |
| `src/core/EventBus.hpp` | barramento de eventos sem alocação |
| `src/physics/Physics.*` | Jolt: camadas, alocador temporário de 16 MB, threads, caixas estáticas |
| `src/world/World.*` | cidade de teste (malha mesclada) |
| `src/game/Vehicle.*` | carro com rodas (Jolt) |
| `src/game/Player.*` | jogador a pé + Nathan animado |
| `src/game/EnterExit.*` | máquina de estados entrar/sair |

## Compilar e jogar

Precisa de CMake ≥ 3.24, compilador C++20 e git (o CMake baixa raylib e Jolt).
Linux: `sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev`.

```bash
cmake -S cpp -B cpp/build -DCMAKE_BUILD_TYPE=Release
cmake --build cpp/build -j
./cpp/build/atj            # E entrar/sair · WASD mover · Shift correr · Espaço freio de mão · mouse câmera
```
Windows (Visual Studio 2022): `cmake -S cpp -B cpp/build` e abra a solução gerada, ou use o mesmo `cmake --build`.

## Teste automático

```bash
cd cpp/build && ctest --output-on-failure          # num servidor sem monitor: xvfb-run -a ctest ...
```
Roteiro: anda até o carro → entra → acelera, faz curva, freia → sai. **Reprova** se não entrar/sair, se o carro
andar menos de 10 m ou se houver **qualquer alocação no sistema dentro do laço**. Imprime tempo médio e pior quadro e
salva `andando.png`, `dirigindo.png` e `saiu.png`. Resultado nesta máquina (OpenGL por software): ~6 ms por quadro,
0 alocações no sistema, 18 blocos do pool reaproveitados por quadro (o Jolt).

## Próximas fases

2. **Mapa real de Jundiaí:** leitor do Overture (PMTiles) e do OSM em C++, blocos montados em threads, relevo.
3. **Trânsito, pedestres e polícia** em ECS (arrays por componente), nascendo só perto do jogador, com pools.
4. **Missões, táxi, Guia de Jundiaí, NPCs com nome**, lendo os mesmos JSON do jogo web; roteiros em Lua.
5. **HUD completo, toque, som (miniaudio)** e builds: web (Emscripten → GitHub Pages), Android (NDK) e PC.
