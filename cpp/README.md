# Auto Theft Jundiaí — versão C++

Porte do jogo (que hoje é JavaScript/three.js, na raiz do repositório) para **C++20 + raylib 6.2 + Jolt Physics 5.2**.
O jogo em JavaScript continua sendo o publicado (GitHub Pages, APK, PC) até a versão C++ alcançá-lo.

## Fase 1 (esta): base jogável — PRONTA

- janela, câmera em terceira pessoa (a pé e atrás do carro);
- cidade de teste (quarteirões com prédios: **uma malha só, 1 draw call**; cada prédio é uma caixa estática no Jolt);
- **Nathan** (o mesmo modelo glTF do jogo web) andando com animação interpolada, sobre o `CharacterVirtual` do Jolt;
- **carro com física de verdade** (Jolt `WheeledVehicleController`: 4 rodas com suspensão, motor, câmbio, diferencial traseiro, freio de mão);
- **moto pilotável** (Jolt `MotorcycleController`: deita na curva, se equilibra e levanta do tombo). Há uma estacionada atrás do primeiro carro, e E também pega as do trânsito;
- **entrar e sair do carro** como máquina de estados (estilo GTA), desacoplada por **barramento de eventos**;
- **pedestres com navegação de verdade** (Recast & Detour): malha das calçadas montada numa thread a partir das ruas reais; cada pedestre é um agente do DetourCrowd, atravessa na esquina e desvia dos outros e do jogador (`src/ai/NavCalcadas`);
- **prédios exploráveis** (`src/world/Interiores`, `src/game/Interiores`, tipos em `src/map/interiores.json`): 17 tipos. Num raio de 1.900 m do Empório Dom Olívio (900 m em aparelho fraco), o prédio real de cada farmácia, banco, padaria, restaurante, lanchonete, bar, posto, mercado, oficina, loja e loja de roupas ganha porta na fachada virada para a rua, rampa, toldo e letreiro e o térreo mobiliado, com atendente, clientes e compra que recupera a vida (ou saque no banco). Hospital, delegacia, Teatro Polytheama e Catedral abrem onde ficam de verdade; o jogador tem casa (dormir até as 7h) e garagem (traz o último carro usado);
- **ponto de fofoca** (oculto; ver "A fofoca"): em qualquer balcão, quem atende conta onde viu um morador do caso, que passa a aparecer no mapa (`Moradores::fofocaDoBalcao`);
- **parques vivos** (`src/world/Parques`, `src/game/ParqueVivo`, dados em `src/map/parques.json`): as áreas verdes grandes ganham pista de caminhada, bancos, postes e quiosques; o Parque da Uva ganha também o pavilhão e o monumento do cacho de uva. Gente caminhando, correndo, sentada e na praça conforme a hora;
- **mapa de partida** (`src/ui/MapaInicio`, `src/map/MapaTiles`, `src/map/Endereco`, estilo em `data/mapa.json`): depois de JOGAR abre um mapa de Jundiaí com cara de app de mapa, desenhado com os dados do próprio jogo (Overture Maps: ruas com nome, prédios, água e parques; lugares do Guia). Dá para buscar um endereço — o geocodificador do OpenStreetMap acha a rua e os endereços do Overture (rua, número e CEP de cada imóvel) dão o ponto exato do número — ou tocar no mapa; o jogo começa ali, com o André na calçada e os carros estacionados na rua. Sem escolher, começa no Dom Olívio. No celular, teclado na tela;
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
| `src/game/Vehicle.*` | carro e moto (Jolt); ajustes em `AJUSTE_CARRO` e `AJUSTE_MOTO` |
| `src/game/Player.*` | jogador a pé + Nathan animado |
| `src/game/EnterExit.*` | máquina de estados entrar/sair |

## Fase 2: mapa real de Jundiaí + modelos de carro — PRONTA

- **Dados em tempo de execução, nada embutido:** leitor de **PMTiles v3** (porte do `PMTiles.js`) por HTTP Range com
  libcurl, decodificador de **vector tiles (MVT/protobuf)** escrito à mão, **relevo real** (AWS Terrarium). Tudo vai
  para o cache em disco (`cache-mapa/` ou `ATJ_CACHE`): área visitada abre sem internet.
- **Mundo em blocos de 800 m** (`map/Streamer`): 3×3 blocos em volta de quem joga; **2 threads de carregamento**
  baixam, decodificam e montam malhas + colisão; a thread principal envia **no máximo 1 bloco por quadro** e descarta
  os longe; blocos atrás da câmera não são desenhados; **névoa** esconde a borda.
- **Bloco** (`map/ChunkBuilder`): terreno 128×128 (malha + `HeightFieldShape` do Jolt), **prédios do contorno real**
  (altura real do Overture quando existe; senão estimativa típica de Jundiaí), telhado triangulado (ear clipping),
  janelas por andar, colisão `MeshShape`; **ruas** com largura por tipo acompanhando o relevo; **parques e água**.
  A luz do sol fica gravada na cor dos vértices: zero custo de iluminação por quadro.
- **7 modelos de carro** (`game/CarModels`): sedã, hatch, picape, táxi, esportivo, SUV e furgão, esculpidos no Blender por
  script (`tools/blender/carros.py`), com versão de perto (~13 mil triângulos) e de longe (~1,8 mil); rodas girando com a
  suspensão do Jolt; colisão em 2 caixas.
- **35 modelos de pessoa** (`render/Multidao`): corpo humano do MakeHuman (CC0) com roupa, cabelo e textura feitos por script
  (`tools/blender/pessoas.py`), esqueleto animado na GPU. Criar ou corrigir modelos: skill `graficos-3d`.
- **Tipos de pessoa da rua** (`ai/TiposRua`, `render/Acessorios`): 13 tipos (gari, carteiro, entregador, estudante, passeio com cachorro,
  pipoqueiro, violeiro, idoso de bengala, compras, pedreiro, enfermeira, executivo, corredor) descritos na chave `tipos` de
  `src/npcs/profissoes.json`: modelos, objeto, velocidade, horário, paradas e falas. Para ver um só: `ATJ_TIPO=gari ATJ_OLHO=gente3`.
- **Trânsito perto do jogador** (`ai/Traffic`): carros nascem de 60 a 170 m, fora da vista ou atrás de prédio, e vêm na direção dele.
  Teste: `ATJ_MOVIMENTO=1` (`bairro_movimento`) conta carros, pessoas e tipos.
- Começa no **Empório Dom Olívio (Rua do Retiro)**, na frente da loja, com os 5 carros estacionados na rua em frente.
  O prédio é modelado como no jogo web (`world/DomOlivio`, porte do `src/map/DomOlivio.js`): fachada de painéis com
  o "V", marquise vermelha, letreiro EMPÓRIO/DOM/olivio nas duas fachadas, vitrine, jardim vertical, muro de pedra
  com sebe, estacionamentos com palmeiras e o interior (gôndolas, hortifruti, padaria, açougue, bebidas e 6 caixas).
  O lugar é achado pelas ruas antes de os blocos de perto carregarem (`ChunkBuilder::acharDom`): o relevo ali fica
  nivelado e os prédios genéricos saem da área. Tudo numa textura-atlas gerada em código: 3 desenhos por quadro.
- Medido (OpenGL por **software**, sem placa de vídeo): 12 blocos, 16 mil prédios, 0 alocações no sistema nos quadros
  normais. O tempo de quadro aqui (~75 ms) é do desenho por software de ~800 mil triângulos; numa placa de vídeo comum
  isso é rápido. **LOD** (menos detalhe longe) e instancing de janelas ficam para a fase 3/5 (celular).

## Polícia, hospital e ambientes fechados (pedido em 9 partes)
- **Polícia** (`game/Policia`): o crime só conta se um policial vir ou uma testemunha ligar. Patrulha → investigar → perseguir → cercar → procurar → desistir, sempre pela última posição vista. Ajustes em `AjustePolicia`.
- **Casas** (`game/Ambientes`, plantas em `world/PlantaCasas`, TV em `ui/Tv`): cinco portas achadas no mapa em volta do começo do jogo; preço, vida da geladeira e distância em `AjusteCasas`. As notícias da TV e da rádio saem de `game/Noticiario` e `data/radio/noticias.json`.
- **Segunda casa e garagem** (etapa 3): apartamento no Centro (`Ambientes::Centro`), liberado pela missão `folha_do_prado`; nas casas do jogador, o E na porta oferece entrar ou pedir um dos oito veículos.
- **Oficina, negócios e roupas** (etapa 3): a regra fica em `game/Economia` (peças por veículo, renda por dia) e `game/Estilo` (roupa, cabelo, barba, tatuagem); o balcão, em `game/Comercio`; a pintura do André, em `render/Pintura`, com o mapa de partes feito por `tools/blender/mascara_andre.py`. Preços, efeitos e missões que liberam: `data/economia.json` e `data/visual.json`.
- **Rádio** (`game/Radio`, `audio/Tocador`): estações em `data/radio/estacoes.json`; como pôr músicas suas: `data/radio/LEIA-ME.md`. Teclas R (troca), B (liga), vírgula e ponto (volume); no toque, a barra do alto da tela.
- **Igreja:** `game/Culto` (cultos pelo relógio, telão, banda, fiéis, oferta, área de paz), planta em `world/PlantaIgreja.cpp`, dados em `data/igreja.json` (nome, horários, letras). Porta: `game/Parede`.
- **Celular do personagem:** `ui/Celular` (telas e escolhas; os dados e as ações ficam em `main.cpp`), contatos em `data/celular.json`. Teste: `bairro_celular`.
- **Percepção dos NPCs:** `ai/Percepcao` (eventos centrais, quem viu e quem ouviu) e `ai/NpcConfig.hpp` (todos os valores de pedestres, trânsito, polícia e ambulância). Teste: `bairro_npcs`.
- **Depuração dos NPCs:** `F6` (ou `ATJ_NPC_DEBUG=1`) mostra estado, rota e campo de visão de cada um (`tools/DepuraNpcs.hpp`). Medida: `ATJ_NPCS_MEDE=<multidao|tiroteio|perseguicao|travado|longo>:<quantos>` com `--teste-mapa`; testes `bairro_npcs-*`.
- **Aeroporto:** `game/Aeroporto` (terminal, viagem, aeronaves do jogador, trabalhos), `game/Campo` (pátio e aviões que voam sozinhos, no máximo 3), `game/Voo` (física de pilotar), `map/Aerodromo` (pista lida do mapa em tempo de execução), `render/Aeronaves` (malhas), planta em `world/PlantaTerminal.cpp`, dados em `data/aeroporto.json` (nome, destinos, preços, falas).
- **Hospital** (`game/Hospital`): queda leve tem alta na hora; grave, internação de 1 a 5 dias. Ajustes em `aj`. O que falta em dinheiro vira dívida, guardada no jogo salvo com o dia e a hora.
- **Ambientes fechados** (`world/Salas` = plantas, `game/Salas` = vida): um por vez, montado ao entrar e liberado ao sair; a cidade espera enquanto isso. Portas em `game/Portas`, escolhas em `ui/Painel`.
- Onde este texto e o da Fase 3 discordarem sobre polícia, vale este.

## Fase 3: trânsito, pedestres, polícia, LOD e placas — PRONTA

- **Malha viária** (`ai/RoadGraph`) das ruas reais carregadas: nós nas pontas (cruzamentos se ligam sozinhos), grade
  espacial e **A\* sem alocação** (buffers criados no rebuild, que só acontece quando um bloco entra/sai).
- **Trânsito em ECS** (`ai/Traffic`, um array por componente, pool de 26): mão direita, freia atrás de quem está na
  frente, reduz nas curvas, escolhe o caminho nos cruzamentos; nasce fora da vista e some longe. Cada carro é um
  **corpo cinemático** no Jolt (o seu carro bate neles de verdade). Os 5 modelos de carro em 6 cores.
- **Polícia** (no mesmo pool): com estrelas, até 4 viaturas com giroflex perseguem pelo **A\*** e, perto, vão direto.
  **Preso** se ficar 3 s parado com viatura colada (fiança de 10%); a polícia **perde o rastro** longe por 12 s.
- **Batidas e quedas** (rodada 23): placas, lixeiras, bancos e orelhões se soltam (`world/Objetos`); poste, semáforo e árvore param o
  carro; o carro do trânsito atingido sai da faixa, amassa e volta (`ai/TrafficBatida`); raspão com faísca e ruído (`physics/Raspao`);
  corpo solto de 11 partes para pedestre e jogador (`ai/Corpos`, `game/Tombo`). Ajustes: `AjusteTransito`, `AjustePe` e `Mobiliario::fixacao`.
- **Pedestres em ECS** (`ai/Peds`, pool de 36): andam na calçada, fogem de carro rápido, **caem** se atropelados
  (procurado +1). Boneco leve com braços e pernas balançando.
- **LOD:** blocos longe desenham os prédios sem janelas. **Placas de turismo** nos lugares do Guia (o mesmo
  `LugaresJundiai.json` do jogo web, comparado sem acento).
- Teste no mapa real: 26 carros, 36 pedestres, perseguição com 3 viaturas chegando a 10 m, 0 alocações no sistema.

## Fase 4: missões em Lua (melhoradas), táxi, Guia e NPCs com nome — PRONTA

- **Motor de missões orientado a eventos** (`game/Missions`) com os roteiros em **Lua 5.4** (`cpp/data/missoes.lua`):
  cada etapa é um *dado*; o C++ confere a condição por quadro sem chamar o Lua; o Lua roda só nas transições e
  nos eventos do barramento (`ao_evento`, `ao_concluir`) e pode chamar `jogo.hud/falhar/dinheiro/procurado/dano`.
- **A história em 50 missões, com dois finais** (roteiro em `docs/roteiro-50-missoes.md`; as 13 primeiras vêm da do jogo web, ampliada): Compras no Dom, O Recado, Entrega, Uva na Rua,
  Interceptação, Corrida, Dona Zélia, Blitz, O Carro do Chefe, Na Cola (com escolha), Véspera de Festa e o final.
  Falhou: volta ao último ponto de retorno (o começo da etapa). As decisões mudam falas e etapas e vão para o jogo salvo. O jogo salvo guarda o **id** da missão (`id=`), então missões novas não bagunçam saves antigos
  (`Missions::deSaveAntigo` converte os de 8 missões).
- **Etapas do motor**: além de ir, comprar, fechar carro, perseguir, despistar, táxi e escolha, há `falar` (encontro com
  um personagem em 3D e conversa), `coletar` (objetos na rua) `seguir` (de longe, sem ser visto), `voo` (anéis no céu, com o avião emprestado) e `fugir` com `troca` (a polícia procura o carro: só acaba trocando sem ninguém ver). Qualquer campo da etapa pode ser uma função (falas, pessoas e carros mudam com as decisões), `chuva` fecha o tempo durante a missão, `frota` monta uma carreata de até 10 veículos, `presa` é um avião em fuga e `mesa` é a mesa do café. Em `missoes.lua`,
  `personagens` define nome e modelo; as falas são dados (`quem`, `texto`, `clipe` = gesto) e um personagem pode
  acompanhar o jogador, a pé e no carro (`embarca`/`desce`).
- **Personagens da história em cena** (`game/Elenco`): corpo, gestos, acompanhante, objeto na mão e câmera de diálogo
  (plano aberto, depois por cima do ombro; troca de lado se houver parede). `game/Dialogo` controla a fala; `ui/HudJogo` desenha.
- **Vida na rua** (`game/VidaRua`, balões em `ui/Baloes`, frases em `src/npcs/profissoes.json` → `rua`): pedestres param
  e conversam, cumprimentam, reclamam de buzina, fina e batida, esperam no ponto de ônibus; **E** puxa assunto com qualquer um.
- **Índice dos lugares do Guia** (`game/PlacesIndex`): thread em segundo plano que acha cada lugar no município inteiro
  (Overture places, com cache) — missões e GPS sabem onde fica um lugar antes do bloco dele carregar.
- **Táxi** (`game/Taxi`, tecla **T** dentro do táxi): passageiro acenando na calçada, destino no Guia, taxímetro
  (bandeirada + km; R$ 5,04/km bandeira 2 da Prefeitura), gorjeta, batida deixa bravo, com polícia ele desce.
- **NPCs com nome** (`game/NamedNpcs`): funcionário de cada lugar real por perto (padeiro, frentista, caixa…), **E** conversa.
- **Guia de Jundiaí** (tecla **G**): os 23 lugares, distância, curiosidade, marcar no GPS (coluna de luz); chegar perto mostra a curiosidade.

## Fase 5: HUD, som, toque, jogo salvo e versões de PC — PRONTA (Android: ver "Versão Android")

- **HUD:** missão e objetivo, ligação no celular, opções de escolha, estrelas, dinheiro, táxi, distância do destino,
  diálogos, **minimapa** com as ruas reais girando com a câmera, viaturas piscando e o destino.
- **Som procedural** (`audio/Som`): motor com câmbio, sirene brasileira de dois tons pela distância, buzina (H), batidas.
- **Toque:** joystick + botões (E, freio, táxi, Guia) — liga sozinho com toque na tela ou com `ATJ_TOQUE=1`.
- **Jogo salvo** (`atj-save.txt` ao lado do executável): missão, dinheiro, lugares visitados e decisões. Grava ao concluir missão, na pausa, ao sair e a cada
  15 s se algo mudou (`game/Salvo`: arquivo ao lado + troca de nome, nunca fica pela metade).
- **Controle** (`core/Controle.hpp`, Xbox/PlayStation/genérico): direcional anda e vira, RT acelera/corre, LT freia, A pula/freio de mão, B abaixa/buzina,
  X soco, Y entra/fala, LB Guia, RB táxi, R3 câmera, START pausa; funciona também no título, na introdução, no mapa e na pausa.
- **Qualidade AUTO** (`platform/Aparelho` + `core/Ritmo`): sem escolha no menu, o nível inicial vem da memória, dos núcleos e da placa de vídeo, e desce
  sozinho se nem o ajuste mais leve bastar. `ATJ_QUALIDADE=-1` força o automático.
- **Pausa** (`ui/Pausa.hpp`): Esc, P, voltar do Android ou botão MENU; troca GRÁFICOS e SOM na hora, SALVAR E SAIR. Também abre se a janela perde o foco.
- **Versões de PC no CI**: Linux (`.tar.gz`) e **Windows** (`.zip`, Visual Studio + vcpkg) na Release `cpp-vN`.
- **Web ainda não:** a versão web precisa de threads no navegador (exige os cabeçalhos COOP/COEP, que o
  GitHub Pages não envia) e do `fetch` do Emscripten no lugar do libcurl. O jogo publicado no Pages é o de JavaScript.

## Versão Android (APK)

O CI compila a mesma base com o NDK (arm64-v8a e armeabi-v7a, Android 8.0+, OpenGL ES 3.0) e publica
`AutoTheftJundiai-cpp.apk` na Release `cpp-vN`, ao lado das versões de PC. O pacote é `br.jundiai.autotheft.cpp`,
diferente do APK do jogo JS, então os dois podem ficar instalados juntos.

- **Sem Java e sem Gradle:** `NativeActivity` + `libatj.so`; o raylib (plataforma Android) chama o `main()`.
  O APK é montado por `android/empacotar.sh` (aapt2 → zipalign → apksigner), com o manifesto em `android/AndroidManifest.xml`.
- **OpenGL ES 3.0:** os shaders continuam escritos uma vez só (GLSL 330); `render/Glsl.hpp` troca o cabeçalho para
  `#version 300 es` ao carregar. O raylib 6.2 pedia sempre um contexto ES 2 no Android: `cmake/patch-raylib.cmake` corrige.
- **Rede:** no lugar do libcurl, o HTTP do próprio Android (`java.net.HttpURLConnection` por JNI, em `net/Http.cpp`):
  certificados do aparelho, sem compilar TLS. As faixas de bytes do PMTiles pedem `Accept-Encoding: identity`.
- **Arquivos:** dados do jogo (fontes, roteiro Lua, Guia, Nathan) dentro do APK, lidos pelo `fopen` do raylib, que abre os assets;
  cache do mapa e jogo salvo na pasta interna do app (`platform/Plataforma`).
- **Tela de título igual à do jogo JS** (`ui/Titulo.hpp`, porte do `TitleScreen.js`): pôr do sol, serra, silhueta da
  cidade, rua com faróis, logo e menu JOGAR/CONTINUAR (missão N), NOVO JOGO, GRÁFICOS, SOM e CRÉDITOS. O mapa carrega
  por trás, com barra de progresso e sem prazo: antes, se o mapa demorasse mais de 2 minutos (1ª vez no celular), o jogo
  caía na cidade de teste, que não tem missões. Jogo novo: introdução em cartelas. Opções em `atj-opcoes.txt`.
- **GRÁFICOS baixo / médio / alto** (padrão: médio no celular, alto no PC). Baixo = preset "baixo" do JS (cena em ~400
  linhas, névoa perto, blocos até 1 km, 12 carros e 14 pedestres); médio = ~560 linhas, sem sombra, 18 carros e 22
  pedestres; alto = tela cheia com sombra do sol. Contador de fps no alto (celular). `ATJ_LEVE=1` força o baixo.
- **Gente de verdade** (`render/Gente`, porte do `RealCrowd`/`RealHuman` do JS): os pedestres mais perto (até 35 m) e
  os NPCs com nome (homens) usam o modelo realista Nathan, com camiseta, calça e pele recoloridas no shader do mundo;
  os de longe continuam no boneco. Vagas: 2 / 3 / 5 no celular (baixo / médio / alto), 8 no PC.
- **Imagem:** FXAA no filtro final; faixas pintadas suavizadas pela derivada (`aas`); divisória tracejada com 14 cm
  (era proporcional à largura da rua e virava blocos claros); faixa de pedestre fora da rua que cruza; calçada não
  atravessa rua de bloco vizinho; plano próximo da câmera a 0,3 m (profundidade mais precisa ao longe).
- **Reações:** freada e derrapagem deixam marca, fumaça e som de pneu (`world/Pneus`, ajustes em `AjustePneus`); dinheiro corre até o valor novo com "+ R$" e duas notas, e a pancada acende a borda da tela (`ui/Reacao`). Menu de pausa: "TREMOR E CLARÃO: NORMAL/REDUZIDO". `ATJ_REACAO=1` num teste mostra um ganho e uma pancada.
- **Som a pé:** ambiente da cidade, passos e passarinhos de dia (antes só havia motor, buzina e sirene).
- **Conferir sem tocar:** `ATJ_DEMO=pasta ATJ_FOTO_EM=10,30` captura o título, a introdução e o jogo e sai sozinho.
- **HUD igual ao do jogo JS no celular** (`src/ui/hud.css`, regras `pointer: coarse`): desenhado em ~400 px lógicos de
  altura (o tamanho em px de CSS de um celular deitado) e ampliado (`gUi`). Missão no topo à esquerda (borda amarela),
  estrelas e dinheiro no topo à direita, minimapa pequeno abaixo deles, relógio e rua embaixo no centro, ligação e
  curiosidades do Guia embaixo no centro, aviso grande no alto, velocímetro dirigindo.
- **Toque (como `src/ui/TouchControls.js`):** joystick flutuante (nasce onde o dedo encosta na área da esquerda;
  no limite, corre), arrastar no resto da tela gira a câmera, botões redondos E, TÁXI, FREIO e BUZINA (só dirigindo)
  e GUIA abaixo do minimapa. O Guia ocupa a tela, rola com o dedo e um toque marca o lugar no GPS.
- **Conferir sem celular:** compile o PC com `-DOPENGL_VERSION="ES 3.0"` (mesmos shaders do celular) e rode com
  `ATJ_CELULAR=1 ATJ_TELA=2340x1080` (tela e HUD de celular); `ATJ_FOTO_EM=1,9` tira capturas nesses segundos dos testes
  e `ATJ_GUIA_ABERTO=1` abre o Guia. Capturas em `docs/capturas/cpp/celular/` (com a do jogo JS no celular para comparar).

Compilar à mão (precisa do SDK e do NDK do Android):

```bash
cmake -S cpp -B cpp/build-android -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-26
cmake --build cpp/build-android --target atj -j
KS=~/.android/debug.keystore KS_ALIAS=androiddebugkey KS_PASS=android \
  bash cpp/android/empacotar.sh cpp/build-android/libatj.so atj.apk
```

## Visual igual ao do jogo JS (depois da fase 5)

Comparação lado a lado com o jogo JS em `docs/capturas/cpp/comparar-js-cpp.png`; fotos de todos os lugares do Guia em
`docs/capturas/cpp/lugares-turisticos/` (geradas por `atj --fotos-lugares 3000 pasta`, do alto e ao nível da rua).

- **Um shader para o mundo inteiro** (`render/Fog.hpp`), porte dos materiais do `WorldBuilder.js`: fachada por tipo de
  prédio (casa com porta, janela e garagem; comércio com vitrine e toldo; galpão com portão; tijolo aparente; pele de
  vidro; igreja com vitrais; janelas acesas à noite), telha cerâmica, laje, asfalto com faixas pintadas e faixa de
  pedestre nas esquinas, calçada com mosaico português no Centro, grama, água com reflexo do céu e trilho com dormentes.
- **Tipo de cada prédio pelos dados**: nome do prédio e lugares do Overture dentro dele (igreja, comércio, indústria,
  Paço, shopping, estação); igrejas ganham duas torres com pináculo (a Catedral, as maiores); casas, telhado de quatro águas.
- **Luz da hora do dia** (`render/Timecyc.hpp`, o mesmo timecyc do JS) e **sombra do sol** (`render/Shadow.hpp`, mapa
  de profundidade 2048² seguindo a câmera); céu em degradê e neblina dourada.
- **Luz do céu e reflexos**: o céu ilumina por direção e gera o mapa de reflexo (`render/Ambiente.hpp`); o chão molhado reflete
  a cena (`render/Reflexo.hpp`). Efeitos por qualidade em `render/Efeitos.hpp`; no jogo, pausa → COMPARAR EFEITOS.
- **Filtro final** (`render/Post.hpp`): o mesmo "grade" do PostFX do JS (dourado nos claros, frio nas sombras, curva de
  filme, granulação e vinheta).
- **Ruas vivas**: calçada com meio-fio, árvores nas calçadas e nos parques, postes de luz nas avenidas (geometria
  mesclada: um desenho por bloco).
- **HUD como o do JS** (`render/Hud.hpp`): fonte Inter (OFL, `data/fonts`), relógio, estrelas, dinheiro "R$ 1.234,56",
  minimapa redondo com o nome da rua, cartão do Guia com acentos, créditos dos dados. F3 mostra o painel técnico.
- **Qualidade automática** (`core/Ritmo`): se o aparelho não dá conta, baixa a resolução da cena, depois a sombra e a
  distância; volta quando sobra folga. `ATJ_RITMO=0` desliga. Medir travadas: `ATJ_PASSEIO=20 ./atj --teste-mapa 6 <pasta>`
  (cruza blocos; ver a linha `piores`).
- **Qualidade** (tela de título): BAIXO, MÉDIO, ALTO e ULTRA; `ATJ_QUALIDADE=0` a `3` força uma. O que cada uma liga e as
  medidas estão em `docs/performance.md`.
- **Clima** (`world/Clima`): `ATJ_CHUVA=1` fixa a chuva e `ATJ_CHUVA=0` o tempo seco.
- **PC fraco**: `ATJ_SOMBRA=0` desliga a sombra e `ATJ_FILTRO=0` o filtro final; `ATJ_HORA=18.5` fixa a hora.

## Cidade e gráficos

- `map/Fachada`: cada parede dividida em módulos inteiros de 3,2 m (janela, porta, garagem ou loja) e o relevo de perto: peitoril, marquise, guarda-corpo, toldo, faixa, calha, platibanda e beiral. Usa as mesmas medidas do bloco FACHADAS de `render/FogLeve` e `render/Fog`: mudou de um lado, mude do outro. No Baixo só vale o desenho do shader.
- `map/Cenario`: árvores de quatro tipos (copa, ipê, palmeira, cipreste), poste com fiação, muro, grade, portão, carro na
  garagem, ponto de ônibus, lixeira, caixa-d'água, antena, sacada e ar-condicionado. Cada um tem versão de perto e de longe.
- Árvores, postes e detalhes usam células de 100 m (`CELULAS_PROPS`); chão e prédios, de 200 m. A versão detalhada só
  aparece a até 80 m (`DIST_LOD_PROPS`).
- `render/FogLeve.hpp`: o shader do BAIXO (`SIMPLES`, sem o desenho miúdo) e do MÉDIO (luz por vértice, sem ruído nem `discard`; janelas recuadas, cortina e grade); `render/Programa` troca um pelo outro com o jogo aberto.
- `render/Fog.hpp`: shader completo do mundo, no ALTO e no ULTRA (fachadas com janela, porta e vitrine, telha, asfalto, calçada, folhagem, lataria).
  `render/Ceu`: sol, nuvens, lua e estrelas. `render/Luzes`: postes e faróis à noite. `render/Letreiros`: nome real das lojas.
  `render/Post`: cor e, no PC em qualidade alta, brilho das luzes.

### Texturas do mundo (`render/Materiais`, `render/Ramos`)

- 17 camadas numa pilha só (`GL_TEXTURE_2D_ARRAY`): reboco, tijolo, concreto, pedra, telha, asfalto, calçada, grama, terra, madeira, metal, casca, folhagem, cascalho, dois ramos e capim. `camadaDe()` escolhe a camada pela superfície; não há troca de textura entre desenhos.
- Baixo e Médio leem só a cor (256 px), uma leitura por ponto. Alto e Ultra somam relevo e oclusão (512 px).
- Do Médio para cima, as árvores de perto têm folhas recortadas e capim no pé, em malha e shader próprios.
- Para trocar ou criar: skill `texturas-e-luz`. Comparação de imagens: `tools/texturas/comparar.sh`.

## Objetos físicos, tambor explosivo, pedreira e número do mundo

- **Objetos** (`world/Objetos`): caixotes, tambores, cones, lixeiras e peças da rua saem do lugar com pancada, tombam e quebram. Reserva fixa, sem alocar no laço.
- **Tambor vermelho** (`game/Detonacao`, `world/Explosoes`): explode com batida forte, golpes, fogo ou outra explosão. A onda empurra objetos, carros e pessoas; quem está perto foge e a polícia reage. Muro protege, bicho não se fere e na porta da igreja só sai fumaça.
- **Efeitos** em `data/efeitos/`, feitos por `tools/efeitos/` (Effekseer). No navegador é usado o desenho para OpenGL ES 2, que funciona em WebGL 2; o de ES 3 falha lá.
- **Pedreira** (`map/Cava`, `world/Rocha`, `world/Pedreira`): lugar inventado, num campo vazio de 9 a 13 km do início, achado na hora pelo próprio mapa. Grade de volume; uma thread refaz só os pedaços tocados, com a colisão. Rocha sem apoio cai. Os buracos valem até fechar o jogo.
- **Quem trabalha lá** (`ai/Peoes`): 4 pessoas andam por A* na altura do chão, desviam de buracos e objetos e correm do pavio aceso.
- **Rua:** pedestres e motoristas contornam o que caiu. Sem espaço, o pedestre volta e o motorista empurra devagar.
- **Número do mundo** (`map/Semente`): FastNoise Lite sorteia bosques, jacarandás, pedras e a forma da pedreira. O mundo 1 é a cidade de sempre.
- **Malhas** (`tools/malhas/compactar.cpp`, `platform/Malhas`): meshoptimizer compacta os modelos do pacote do navegador e gera o nível do meio dos carros.
- **Licenças:** `CREDITOS.md`.

## Logs (pasta `logs/`) e organização do código

- Cada partida grava `logs/atj-<data>.log` (PC: ao lado do executável; celular: `Android/data/br.jundiai.autotheft.cpp/files/logs/`):
  avisos, erros, trocas de estado das missões, desempenho a cada 60 s, travadas e, se o jogo cair, o sinal e a pilha.
  Código em `src/core/Log.*`. Os logs coletados e a análise de cada rodada ficam em `logs/` na raiz do repositório
  (`logs/ANALISE.md`).
- Módulos: laço em `main.cpp`; câmera `core/CameraRig`; entrada `core/Entrada`; HUD `ui/HudJogo`; minimapa
  `ui/Minimapa`; toque `ui/Toque`; escala da interface `ui/Escala`. Textos de NPC em dados (`src/npcs/profissoes.json`,
  o mesmo do jogo JS); roteiro das missões em `data/missoes.lua`, com estado por missão (`NAO_INICIADA`,
  `EM_ANDAMENTO`, `CONCLUIDA`) no `game/Missions`.

## Modelos e animações

Feitos por script no Blender (`tools/blender/`, `blender/scripts/`): ver `docs/blender.md`. Para usar animações do Mixamo com a
sua conta: `docs/mixamo.md`. Lista de modelos e licenças: `docs/assets.md`.

## Compilar e jogar

Precisa de CMake ≥ 3.24, compilador C++20 e git (o CMake baixa raylib e Jolt).
Linux: `sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev libcurl4-openssl-dev zlib1g-dev`.
Linux antigo (Debian 11, GLIBC 2.31): `docker run --rm -v "$PWD:/src" -w /src ubuntu:20.04 bash cpp/linux/compilar.sh cpp/build-linux`
compila dentro de um contêiner; `cpp/linux/conferir-glibc.sh` confere a versão exigida. Nada é trocado no sistema.
Windows: instale curl e zlib pelo vcpkg (`vcpkg install curl zlib`) e passe `-DCMAKE_TOOLCHAIN_FILE=.../vcpkg.cmake`.

```bash
cmake -S cpp -B cpp/build -DCMAKE_BUILD_TYPE=Release
cmake --build cpp/build -j
./cpp/build/atj                 # mapa real de Jundiaí (internet na 1ª vez)
./cpp/build/atj --cidade-teste  # cidade de teste, sem internet
# E entrar/sair/conversar/render-se · WASD mover · Shift correr · Espaço freio de mão e pulo · C abaixar · X soco · Z chute · Q empurrão · T táxi · G Guia · H buzina · V câmera · mouse câmera · Esc ou P pausa
# Na pedreira: X cava à frente · Z (ou X abaixado) cava para baixo · E coloca um explosivo (pavio de 4 s, 4 por vez) · no toque: BATER, ABAIXA e E
# ATJ_MUNDO=1 a 99 (só nos testes; o botão saiu do título) muda a pedreira, a vegetação e os detalhes da calçada; as ruas e o relevo não
```
Windows (Visual Studio 2022): `cmake -S cpp -B cpp/build` e abra a solução gerada, ou use o mesmo `cmake --build`.

## Teste automático

```bash
cd cpp
./testes.sh rapido        # a cada mudança: só o que foi alterado
./testes.sh medio         # ao fechar um grupo de correções: pessoas, trânsito, polícia, colisão, briga
./testes.sh completo      # no final: 10 min de jogo com 1, 20 e 50 pessoas + desempenho com gráficos
./testes.sh tudo          # a bateria inteira, antes de publicar
./testes.sh falhas        # só os que falharam;  ./testes.sh policia = só os com esse nome
```
Compila antes e usa o xvfb se não houver monitor. **Modo sem gráficos** (`ATJ_SEM_DESENHO=1`, só vale com `--teste-*`): passo fixo de 1/60 s em laço direto, sem desenho, som ou partículas,
mapa e calçadas carregados de forma síncrona e física sem threads extras. A mesma cena sai **idêntica** a cada rodada. `ATJ_SEMENTE=n` troca a sorte, para caçar defeitos em outras situações;
`ATJ_DESENHA_CADA=n` desenha 1 quadro em n. Quem ficar 30 s sem avançar é encerrado e diz em que etapa parou (`src/tools/TempoTeste.hpp`).

Testes: `missoes_1-4`, `missoes_5-8`, `missoes_9-12`, `missoes_13-16`, `missoes_17-19`, `missoes_20-22`, `missoes_23-25`, `missoes_26-28`, `missoes_29-31`, `missoes_32-34`, `missoes_35-36` e `missoes_37-38` jogam a história inteira; `missoes_sem_defesa_*` confere que corrida, fuga e comboio falham se o jogador não reage; `dados_mapa_real` (lê o Overture e o relevo e confere quantidades), `roteiro_entrar_sair` (cidade de
teste) e `roteiro_mapa_real` (o mesmo roteiro no mapa real). Roteiro: anda até o carro → entra → acelera, faz curva, freia → sai. **Reprova** se não entrar/sair, se o carro
andar menos de 10 m ou se houver **qualquer alocação no sistema dentro do laço**. Imprime tempo médio e pior quadro e
salva `andando.png`, `dirigindo.png` e `saiu.png`. Resultado nesta máquina (OpenGL por software): ~6 ms por quadro,
0 alocações no sistema, 18 blocos do pool reaproveitados por quadro (o Jolt).

No GitHub os testes rodam em 4 máquinas ao mesmo tempo (`testes` em `.github/workflows/cpp.yml`); um teste novo precisa cair em um dos quatro filtros de lá.

Variáveis só de teste: `ATJ_MISSOES_DE=4,6` (intervalo de missões), `ATJ_OLHO=x,z,altura,giro,inclinação[r]` (câmera parada;
`r` = na rua mais perto; `ponto` = no ponto de ônibus mais perto), `ATJ_FOTO_EM=2,5`, `ATJ_FOTO_PESSOAS=2`, `ATJ_HORA`, `ATJ_TELA`.
O teste de missões salva uma foto por conversa (`cena-MM-E-L.png`) e por etapa de objeto, escolha ou perseguição (`etapa-MM-E.png`).

## Próximas fases

4. **Missões, táxi, Guia de Jundiaí, NPCs com nome**, lendo os mesmos JSON do jogo web; roteiros em Lua.
5. **HUD completo, toque, som (miniaudio)** e builds: PC e Android (NDK) prontos; falta a web (Emscripten → GitHub Pages).

## Notícias reais de Jundiaí no mapa (`src/live/`)

- `live/Noticias` — thread própria: a cada 10 min baixa os feeds de `data/noticias.json` (Google Notícias e g1),
  fica com as manchetes de Jundiaí, classifica (acidente, ocorrência policial, trânsito, alagamento, incêndio),
  acha a rua ou o bairro citado e converte para o jogo pelo Nominatim (OpenStreetMap), com cache em disco.
  Mortes e crimes contra pessoas (lista `excluir`) ficam de fora. Sem internet, nada aparece e o jogo segue igual.
- `live/CenaReal` — a cena de cada notícia (carros batidos, cones, giroflex, fita, água, fogo), o feixe de luz, os
  losangos no minimapa e o cartão com a manchete e a fonte quando o jogador chega perto.
- `live/Acontecimentos` — perto do jogador a notícia ACONTECE com os sistemas do jogo: acidente = carros do trânsito
  batidos e parados + viatura; polícia = carro em fuga com duas viaturas perseguindo pela malha; trânsito/alagamento/
  incêndio = zonas de lentidão (engarrafamento). Longe, tudo é desfeito. O lugar vem da manchete, do texto da matéria
  (g1) ou de `lugaresPorPalavra` (rodovia, estação, centro...); sem nada disso, "local aproximado".
- Fontes e palavras-chave ficam no JSON: para acrescentar uma fonte, é só pôr a URL do RSS em `fontes`.
- Testes: desligado (rede); `ATJ_NOTICIAS=1` liga, `ATJ_NOTICIA_AQUI=1` traz as cenas para perto do jogador.

## A fofoca (`game/Fofoca`, `game/Moradores`, `ui/Caderno`)

**Oculta no jogo a pedido do dono:** painel, caderno, botão NOTAS, moradores do caso e fofoca de balcão só ligam com a variável `ATJ_FOFOCA=1`, que os testes `caso_*` e `bairro_lugares` usam.

Um caso de detetive no bairro da partida: seis moradores, um boato, um mentiroso sorteado. Como jogar e como funciona: `docs/fofoca/plano.md`, seção 6.
Dados em `data/fofoca/`. Vozes: `tools/voz/gerar.py` (só regrava o que mudou).

```bash
ctest -R "batidas|tombos"                            # batidas de carro e tombos do jogador
ctest -R "fofoca|caso|bairro"                       # lógica (1.000 partidas), o caso até os dois finais, lojas e atropelamento
ATJ_TESTE_CASO=bom ATJ_CASO=7 ./atj --teste-mapa 1200 /tmp/caso   # outro caso, com fotos das telas
ATJ_TESTE_LUGARES=1 ./atj --teste-mapa 1200 /tmp/lugares          # entra andando em um lugar de cada tipo e usa a ação (=hospital,casa: só esses)
ATJ_TESTE_LOJAS=catedral ./atj --teste-mapa 2400 /tmp/centro      # 10 min de gente entrando e saindo em volta de um lugar do Guia (1 = perto do Dom)
```
Nos dois últimos, `ATJ_SEM_DESENHO=1` roda bem mais rápido (só desenha as fotos) e `ATJ_VER_BARREIRA=x,z` escreve o que fecha a calçada em volta de um ponto.
O teste dos lugares também confere com raios a porta de **todos** os lugares do mapa carregado: nada pode estar entre a calçada e o salão.

## Viagens: outras cidades (`viagem/`, `data/cidades/`, `data/viagem.json`)

A cidade se escolhe **dentro do aeroporto**: balcão de check-in, "Outras cidades", confirmar, raio-X, portão 1. São 40 destinos, e só uma cidade existe por vez, além de Jundiaí. A volta se compra no aeroporto de lá.

- **Voo:** a cidade é criada durante o voo (mínimo de 15 s), com a barra ligada às etapas prontas. Só pousa com ela pronta; se não ficar, o avião volta e o dinheiro é devolvido.
- **Preço** (`preco` em `data/viagem.json`): base + valor por km, cobrado no portão. `distanciaKm` de cada receita vem de `tools/cidades/distancia.py`; rode depois do `gerar.py`.
- **Procurado pela polícia não embarca.** Casa, carros e história esperam em Jundiaí. O salvo guarda cidade, passagem e volta grátis; ao reabrir, o jogo começa no aeroporto daquela cidade.
- **No mapa:** avião branco em disco azul, com a distância, no minimapa e no celular (`Minimapa::aviao`); no mapa de partida, marcador e botão "Aeroporto". O lugar vem de `PlacesIndex::aeroporto`, em tempo de execução.
- **Teste da viagem inteira:** `ATJ_PASSAGEM_TESTE=porto-alegre ./atj --teste-mapa 900 <pasta>` (ctest `viagem_passagem`).


- **Receita** (`CityRecipe`): um JSON pequeno por cidade. **Gerador** (`CityGenerator`): constrói tudo dela, em etapas, sempre igual para a mesma semente. **`TravelManager`**: passagem, preço, voo e o que fica no salvo.
- **Nova cidade:** acrescente uma entrada em `tools/cidades/tabela.py`, rode `python3 tools/cidades/gerar.py cpp/data/cidades <id>` e ponha o id em `data/viagem.json`.
- **Conferir:** `./atj --teste-viagem [id]` (só a conta, sem janela; sem id, todas). Jogar direto: `ATJ_CIDADE=<id> ./atj`.
- **Regra do dono:** a primeira viagem é grátis, ida e volta, para qualquer cidade do mundo; a cobrança começa na segunda.
- **Fontes:** Overture Maps/OpenStreetMap (ODbL) e AWS Terrain Tiles. Lojas, hotéis e hospitais são inventados.

## No navegador (WebAssembly)

A mesma versão C++ roda no navegador em https://andrejundiai.github.io/AutoTheftJundiai/cpp/ (publicada pelo
workflow do GitHub Pages). Como compilar e como funciona: `web/README.md`.
