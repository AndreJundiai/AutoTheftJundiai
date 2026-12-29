# Primeira versão, em JavaScript (descontinuada)

> Este texto descreve a primeira versão do jogo (`src/`, `android/`, `desktop/`). Ela não é mais publicada nem recebe novidades; fica aqui só como histórico. O jogo de hoje está em `cpp/` (ver `README.md` na raiz).

Jogo em 3ª pessoa estilo "mundo aberto urbano" com **ruas e prédios reais do OpenStreetMap**,
IA de NPCs **100% local** (zero tokens, nenhuma API de LLM) e 3 missões.

## Mapa de Jundiaí otimizado (skill `jundiai-openworld-optimizer`)
- **Mapa em tempo de execução:** não há mais mapa pré-processado. Veja "Mapa em tempo de execução, com várias fontes" no fim deste arquivo.
- **Runtime sem travar** — a geometria de cada bloco é calculada num **Web Worker** (`src/map/meshWorker.js`); a thread principal
  só monta as malhas e espalha mobiliário/colisão/rotas em quadros diferentes. Medido: “mundo” caiu de 7–10 ms para ~0,2 ms por quadro.
- **LOD dos prédios** — até 260 m fachada completa (janelas, lojas, portas); além disso parede simples (shader barato).
- **Identidade local** — galpões de zinco na zona industrial; telha de barro nas casas; **mosaico português** preto e branco nas
  calçadas do Centro; **fiação elétrica** entre postes; **Serra do Japi** no horizonte a oeste; sol `#FFF4E0` e sombra azulada `#87CEEB`.
- **Ainda não**: relevo real (DEM) — ruas e prédios continuam no plano; é a próxima etapa (mexe em física, carro, NPCs e trânsito).

## Jundiaí Vivo (planejamento em `design/game-brief.md`)
- **Relógio ao vivo**: 1 dia = 24 min; céu, luz, névoa, postes e janelas acompanham a hora (`src/live/Clock.js`).
- **Chuva** que vem e vai: céu cinza, gotas, poças, carro escorrega mais, som de chuva.
- **Entregas** (`src/live/Jobs.js`): o app oferece um pedido → **J** (📦 no celular) aceita → retire num comércio real →
  entregue no prazo. À noite paga +50%; atrasou recebe metade.
- **Casa do André** (`src/live/Home.js`), perto do Empório: E = dormir até as 7h (vida cheia + salva).
  Preso/desmaiado: acorda em casa, perde 20% do dinheiro e 3 horas.
- **Eventos na rua** (`src/live/CityEvents.js`): acidente (carros batidos, curiosos, ambulância) e blitz policial
  (passar a mais de 50 km/h ou procurado = estrela).
- **Ônibus** (`src/live/Bus.js`): linha circular pela Rua do Retiro; no ponto, E embarca (R$ 4,90), no próximo ponto E desce.
- **Festa da Uva**: a cada 5 dias de jogo (e todo dia em janeiro/fevereiro), barracas, uva (R$ 10, +20 de vida) e música.
- **Lanche no Empório da Resenha** depois da 1ª missão: R$ 12, +30 de vida.

## Progresso e qualidade
- **Salvamento automático** (missão, dinheiro, posição) a cada 15 s e ao concluir missão; a abertura mostra
  **CONTINUAR** e **NOVO JOGO**. **Pausa** com P (ou Esc ao soltar o mouse) e botão ⏸ no celular.
- **Carros param no sinal vermelho** (e no amarelo, se ainda estiverem longe).
- **Teste de fumaça** `npm run smoke` (`tests/smoke.cjs`): abertura, mapa, andar, pedestres, compra no Empório, carro,
  missão, pausa e salvamento, sem erros de JavaScript. Roda no GitHub antes de gerar o APK.
- **Perfil de desempenho** com números medidos: `docs/perf-profile.md`.

## Celular (APK Android)
O APK desta versão era gerado pelo GitHub a cada atualização (não é mais):
vá em **Releases** do repositório, baixe `ResenhaAutoJundiai.apk` no celular, abra e permita
“instalar de fontes desconhecidas”. No celular o jogo começa no gráfico **Baixo**, com **controles de toque**:
joystick à esquerda (empurre até o fim para correr), arraste à direita para girar a câmera,
botões **E** (ação), **⤒** (pular / freio de mão no carro), **📯** buzina, **⚙** gráficos e **🔊** som.
**Atualizar sem desinstalar (opcional):** sem configuração, cada APK sai com uma chave temporária, e para
instalar uma versão nova é preciso desinstalar a antiga. Para manter sempre a mesma chave, crie uma uma vez
(`keytool -genkeypair -keystore minha.keystore -alias autotheft -keyalg RSA -validity 10000`) e cadastre em
*Settings → Secrets and variables → Actions* do GitHub: `ANDROID_KEYSTORE_BASE64` (o arquivo em base64:
`base64 -w0 minha.keystore`), `ANDROID_KEYSTORE_PASSWORD` e `ANDROID_KEY_ALIAS` (`autotheft`). Nunca coloque a chave no repositório.
Projeto Android (Capacitor) em `android/`; para gerar localmente: `npm run build && npx cap sync android && cd android && ./gradlew assembleRelease`.

## Rodar
```bash
npm install
npm run dev        # abre em http://localhost:5173
npm run build      # gera a pasta dist/ (site estático)
```
O jogo é **somente Jundiaí**. Para começar em outro ponto da cidade: `?lat=-23.20&lon=-46.88`
(coordenadas fora de Jundiaí são ignoradas e o jogo abre no centro). Forçar horário: `?hora=22`.

## Começo: Empório da Resenha, Rua do Retiro
O jogo começa na porta do **Empório da Resenha**, na **Rua do Retiro**. O endereço é procurado na internet
(Nominatim; se falhar, Photon) **uma vez só** e fica salvo. Se o endereço cair no lugar errado, coloque as
coordenadas certas em `src/config.js` (`START.lat` e `START.lon`) — dá para pegar no Google Maps com o botão direito.
**Missão 1 — Compras no Empório:** entre no Empório da Resenha (E na porta), compre pão, leite e café e leve até o seu carro.

## Só Jundiaí
O mapa só carrega dentro dos limites do município de Jundiaí.

## Mapa salvo (baixa uma vez só)
Cada pedaço de Jundiaí baixado do OpenStreetMap é salvo como arquivo na pasta **`osm-cache/`**
(e também no navegador). Da próxima vez o jogo abre aquele pedaço **sem internet e sem baixar de novo**,
mesmo trocando de navegador ou limpando os dados. Para compartilhar o mapa já baixado, copie essa pasta.
**Se o OpenStreetMap (Overpass) estiver fora do ar**, o jogo baixa do plano B: os mapas vetoriais da **OpenFreeMap**.

## Controles
WASD mover/dirigir · Mouse câmera (clique para travar) · Shift correr · Espaço pular / freio de mão ·
E (ou F) entrar/sair/roubar carro/interagir · H buzina · **G troca o nível de gráfico** · M som · **P pausa** · F3 medidor de desempenho

## Visual quente de fim de tarde
- **Timecyc:** paleta de cores por hora do dia (`src/render/Timecyc.js`) — pôr do sol âmbar/laranja, noite azulada.
- **Névoa densa** que esconde o horizonte e o fim dos blocos do mapa; céu em degradê com halo do sol (`SkyDome.js`).
- **Iluminação simples (Lambert), sem PBR**; só a lataria dos carros tem reflexo do céu (environment map).
- **Blob shadows** sob André, pedestres e carros — 1 chamada de desenho (`BlobShadows.js`). Sombra dinâmica só dos prédios no nível Alto.
- **Pós-processamento** (`PostFX.js`): bloom nas luzes (Médio/Alto), filtro quente sépia/âmbar, aberração cromática sutil,
  vinheta e ondulação de calor no horizonte das 10h às 16h.

## Cidade (estilo híbrido)
- **Mobiliário urbano** (`src/map/StreetFurniture.js`): postes de luz a cada ~30 m (acendem à noite, com luz no chão),
  **semáforos** nos cruzamentos das ruas maiores (ciclo verde 9 s · amarelo 2 s · vermelho 11 s, ruas cruzadas alternam),
  **faixas de pedestre** em todo cruzamento, lixeiras laranja e hidrantes vermelhos. ~5 chamadas de desenho por bloco;
  some nos blocos distantes (LOD).
- **Meio-fio** de 14 cm na borda das pistas e **poças** no asfalto que refletem o céu.
- **Fachadas por zona**: casas com porta e janela no térreo; comércio com vitrine e toldo listrado (acesa à noite);
  indústria com portão de enrolar; platibanda escura no topo.
- Oclusão de ambiente (GTAO) existe no código mas está desligada: escureceu demais os prédios nos testes.

## Pessoas realistas e som
- **André** e os **pedestres homens mais próximos** usam um modelo escaneado de pessoa real com animação de caminhada:
  “Nathan Animated 003 - Walking 3D Man” por [Renderpeople](https://sketchfab.com/renderpeople)
  ([Sketchfab](https://sketchfab.com/3d-models/nathan-animated-003-walking-3d-man-143a2b1ea5eb4385ae90a73657aca3bc)),
  licença [CC-BY-4.0](http://creativecommons.org/licenses/by/4.0/) — arquivo e licença em `public/models/nathan/`.
  Um shader troca a cor da camiseta e da calça de cada clone (a pele fica igual). Os demais (mais longe,
  mulheres e uniformizados) usam o boneco leve. Quantos realistas: Baixo 4 · Médio 8 · Alto 14.
- **Som** gerado na hora (Web Audio, sem arquivos): motor com troca de marcha, pneu cantando, buzina, sirene,
  passos, batidas, cidade ao fundo, passarinhos de dia, caixa registradora e música de missão. **M** liga/desliga.

## Modelos
- **Pessoas** (`src/entities/Human.js`, ~1.600 triângulos): esqueleto com quadril, coluna, pescoço, ombros, cotovelos,
  joelhos e tornozelos; rosto com olhos, sobrancelhas, nariz, boca e orelhas. Caminhada e corrida dobram joelhos e cotovelos.
  NPCs variam altura, porte, cabelo (curto, comprido, careca, moicano), manga curta/comprida, bermuda e tênis.
  **16 tipos de pedestre**: casual, mulheres (calça, saia, vestido, bolsa), executivo, segurança, policial militar, bombeiro,
  médico(a), pedreiro, gari, entregador com caixa térmica, idoso (anda mais devagar), turista, caipira e jovem.
- **Multidão em lote** (`src/render/CrowdRenderer.js`): todos os pedestres em ~10 chamadas de desenho (uma por parte do corpo).
- **Carros** (`src/player/Vehicle.js`, ~4.400 triângulos): perfil extrudado com bordas arredondadas (capô, para-brisa inclinado,
  teto, porta-malas, para-lamas), rodas com aro e raios, grade, placas Mercosul, retrovisores, maçanetas e escapamento.
  Tipos: sedã, hatch e SUV; viatura com faixa azul e giroflex.

## Desempenho
- **Níveis de gráfico** (Baixo / Médio / Alto): resolução, sombras, distância de visão, quantidade de pedestres e carros.
  O jogo começa no Médio e **baixa sozinho** se ficar abaixo de 30 FPS. A tecla G escolhe manualmente (fica salvo).
- **Mapa em blocos** (~420 m): carrega 3x3 blocos ao redor e descarta os distantes — a cidade não acaba e a memória não cresce.
- Carros e pessoas com poucas malhas e materiais compartilhados (poucas chamadas de desenho).

## Stack
| Parte | Tecnologia |
|---|---|
| Render 3D | Three.js (prédios extrudados, janelas por shader, sombras, ciclo dia/noite pelo relógio) |
| Dados do mapa | OpenStreetMap via Overpass API, salvo no Cache Storage do navegador |
| Minimapa | MapLibre GL JS + tiles vetoriais OpenFreeMap (canvas com as ruas do OSM se os tiles falharem) |
| Física | Rapier3D (WASM): paredes dos prédios como trimesh + character controller para André e para o carro |
| Build | Vite, JavaScript ES modules |

> O MapLibre fica no minimapa e o 3D é Three.js puro alimentado pelos dados do OSM: no modo
> CustomLayer a câmera pertence ao mapa, o que atrapalha a câmera em 3ª pessoa e a física.

## Arquitetura de pastas
```

├── index.html              # canvas + HUD
├── vite.config.js
└── src/
    ├── main.js             # ponto de entrada
    ├── config.js           # spawn, raio do mapa, quantidade de NPCs/carros, servidores
    ├── core/
    │   ├── Game.js         # loop principal: orquestra mapa, física, IA, missões e HUD
    │   ├── Input.js        # teclado + mouse (pointer lock)
    │   └── math.js
    ├── map/
    │   ├── OSMLoader.js    # Overpass + cache + cidade de teste offline
    │   ├── Projection.js   # lon/lat <-> metros
    │   ├── WorldBuilder.js # extrusão de prédios (height/building:levels), ruas, calçadas, árvores
    │   └── RoadGraph.js    # grafo dos nós reais do OSM, A*, Dijkstra, nome da rua
    ├── physics/Physics.js  # Rapier3D
    ├── entities/Human.js   # boneco low-poly (André e NPCs)
    ├── player/
    │   ├── Player.js       # André a pé / dirigindo
    │   ├── Vehicle.js      # carro + física arcade com derrapagem
    │   └── CameraRig.js    # câmera orbital com colisão
    ├── ai/
    │   ├── NPCController.js     # pedestres: FSM + Utility AI + A* + pooling + falas
    │   ├── TrafficController.js # trânsito, polícia (perseguição por A*), carro alvo
    │   └── dialogs.json         # árvore de decisão das falas
    ├── systems/
    │   ├── WantedSystem.js # estrelas de procurado (1 a 3)
    │   └── MissionManager.js # as 3 missões
    └── ui/
        ├── HUD.js          # objetivo, timer, vida, estrelas, velocímetro, telefone, balões, minimapa
        └── hud.css
```

## IA dos NPCs (sem LLM)
- **Estados:** ROTINA (passeia por rotas A* nas calçadas reais), CURIOSO (para e comenta), MEDO (se afasta),
  FUGA (corre para longe da ameaça), CAIDO (atropelado), PARADO (NPC de missão).
- **Utility AI:** a cada 0,25 s cada NPC pontua medo (carro rápido perto, batidas, buzina, sirene, atropelos),
  curiosidade (jogador parado perto) e rotina; vence a maior nota, com histerese.
- **Falas:** `dialogs.json` é uma árvore `{test, yes, no}` avaliada com o contexto (hora, noite, estrelas, se está de carro).
- **Pooling:** 40 pedestres e 18 carros fixos; quem fica longe renasce num nó fora da visão da câmera.

## Procurado
Atropelar (+1), colisão grave (+1), bater em viatura (+1), roubar carro perto da polícia (+1). Máximo 3.
Cada estrela traz uma viatura que replaneja A* até você. Fique longe delas para as estrelas caírem;
parado ao lado de uma viatura por 3 s = preso.

## Missões
1. **O Recado na Esquina** — ligação no HUD; ir a pé até um ponto a ~300 m (medidos pelas calçadas reais) em 2:30.
2. **Entrega Sob Pressão** — pegue a maleta, o carro azul (ou roube um) e dirija ~1,5 km pelas ruas; no meio do caminho
   a polícia vê a maleta (1★): despiste antes de entregar.
3. **Interceptação Estratégica** — um carro amarelo roda num circuito fixo; feche a frente dele com seu carro
   (devagar, por 2,5 s) sem destruí-lo, desça e pegue o item.

## Gráficos procedurais, noite viva e cidade densa

Tudo é desenhado pelo próprio jogo em `<canvas>` e Three.js, sem imagens, modelos ou CDNs externos.

- **Texturas de Canvas 2D** (`src/render/ProceduralTextures.js`):
  - asfalto com agregado, remendos, fissuras e manchas de óleo;
  - calçada de concreto com juntas;
  - reboco e tijolo aparente;
  - telha cerâmica;
  - vagas de estacionamento, grama e trilhos;
  - letreiros com `fillText`.
  - As texturas usam repetição e filtro anisotrópico.
- **Fachadas:**
  - janelas com `emissiveMap` que acendem sozinhas à noite;
  - vitrines e portões de garagem;
  - pele de vidro (Paço Municipal);
  - igreja com torres (Catedral do Desterro);
  - tijolo aparente (FEPASA e galpões antigos).
- **Bairros de casas:** onde o OpenStreetMap não tem prédio desenhado, as ruas residenciais recebem casas de 1–2 andares, com telhado de quatro águas, muro, portão e árvore no quintal.
- **Parques, lagos, estacionamentos e ferrovias** vêm do OSM. Os lagos refletem o céu e têm ondinhas.
- **Supermercados e pontos turísticos** (`src/map/Landmarks.js`):
  - o nome da loja no OSM é reconhecido (Boa, Tauste, Coopercica, Assaí, Roldão…) e ganha um totem com letreiro nas cores da marca, que acende à noite;
  - o letreiro do Tauste, que é 24 h, brilha mais;
  - o minimapa mostra os mercados próximos.
- **Sombras e luz:**
  - sombras PCF suaves no Médio e no Alto;
  - neblina exponencial;
  - à noite, o carro do André tem um farol de verdade (SpotLight) e os 4 postes mais próximos viram PointLight (só no PC);
  - todos os carros têm feixe de luz, luz no chão e lanternas fortes.
- **Partículas com pooling** (`src/render/Particles.js`): fumaça dos pneus traseiros em derrapagem, freada ou arrancada, e faíscas com gravidade e quique nas batidas.

## Carros novos e otimização (desempenho)

- **7 modelos de carro:** sedã, hatch, SUV, esportivo (aerofólio), picape (caçamba e santo-antônio), furgão e táxi (luminoso no teto). O trânsito mistura os modelos em proporção de rua: muito hatch e sedã, poucos esportivos. Picape e furgão têm cápsula de colisão maior.
- **1 draw call por carro:** a lataria, os faróis e as lanternas ficam numa malha só; as luzes são vértices emissivos. À noite, cone e luz no chão também são uma malha só.
- **Sombras:**
  - só os blocos perto (240 m) projetam sombra;
  - o mapa de sombra é redesenhado a cada 2–3 quadros, ou a cada 2 em alta velocidade;
  - a câmera de sombra anda em degraus de texel, então a sombra não tremula.
- **Nível de detalhe por bloco:** árvores, trilhos e estacionamentos somem longe; prédios distantes usam o shader simples.
- **Totens de letreiro:** 2 draw calls em vez de 8.
- **Física do carro em passo fixo (120 Hz):** dirige igual a 30 ou a 144 FPS. Tem transferência de peso (freando vira mais, acelerando solta a traseira) e suspensão visual (mergulha na freada, empina na arrancada, inclina na curva).
- **Medidor de desempenho:** F3 no PC ou Pausa → "Medidor de desempenho" no celular. Mostra FPS, pior quadro, ms por sistema, draw calls, triângulos, geometrias, texturas, shaders e memória JS.
- **Mapa pré-processado:** removido; o mapa agora é baixado em tempo de execução.

Medição na cidade de teste (gráfico Médio, PC sem GPU, um quadro típico):

| | Antes | Depois |
|---|---|---|
| Draw calls (dia / noite) | 138 / 155 | 114 / 131 |
| Triângulos (dia / noite) | 512 mil / 598 mil | 235 mil / 384 mil |
| Memória JS | 131 MB | 97 MB |

## Versão PC (Windows e Linux)

A pasta `desktop/` empacota o mesmo jogo com Electron. O jogo é servido pelo protocolo `app://`, então o Web Worker, o fetch e o download do mapa funcionam como num site.

- **Mapa:** os blocos baixados ficam em cache na pasta do usuário. Cada pedaço de Jundiaí é baixado uma vez só.
- **Controles:** teclado e mouse (o mouse fica preso à janela). Um notebook com tela de toque não mostra os botões de celular.
- **Tela cheia:** F11 ou Alt+Enter.
- **Desempenho:** GPU forçada mesmo em placas antigas, e o jogo não é desacelerado quando a janela perde o foco.

**Download:** junto com cada APK, no mesmo Release do GitHub, saem:
- `ResenhaAutoJundiai-Windows-portatil.exe` (não precisa instalar);
- `ResenhaAutoJundiai-win-x64.zip`;
- `ResenhaAutoJundiai-Linux.AppImage`.

**Gerar localmente:**

```bash
npm run build && rm -rf desktop/app && cp -r dist desktop/app
cd desktop && npm ci
npm start             # abre o jogo numa janela
npm run dist:win      # ou dist:linux → pasta desktop/release/
```

## Relevo real de Jundiaí

As ladeiras, os morros e a subida para a Serra do Japi usam a altitude real: dados SRTM de ~30 m, nos blocos Terrarium da AWS Open Data.

- **Dados:** os blocos de relevo são baixados em tempo de execução da AWS Open Data e guardados no cache do aparelho. Sem internet e sem cache, o chão fica plano.
- **Como funciona:** a física e a lógica continuam num plano (y = 0). O relevo é uma deformação aplicada ao desenhar: todo vértice de todo material sobe pela altura do terreno no seu x,z (`src/render/Terrain.js`, aplicado no `ShaderChunk` do three.js, inclusive nas sombras). Assim prédios, ruas, carros, pessoas, postes e sombras sobem e descem juntos e sempre se encaixam.
- **Câmera, luzes, partículas e sprites** usam a mesma conta na CPU (`heightAt`).
- **Chão:** grade de 1,6 km que acompanha o jogador, com a inclinação real nas normais (as encostas recebem luz e sombra).
- **Ruas e áreas:** as ruas são cortadas em pedaços de até 12 m, e parques, lagos e estacionamentos em triângulos de até 14 m. Assim nada atravessa um morro nem flutua num vale. As paredes descem 2 m abaixo do chão, então o lado de baixo de uma ladeira não fica com fresta.
- **Carro na ladeira:** sobe mais devagar e embala na descida (gravidade × inclinação, a cada sub-passo da física). O freio de mão segura o carro parado.
- **Cidade de teste (`?mapa=teste`):** usa morros sintéticos, para o teste automático exercitar o relevo sem internet.

## História completa (8 missões) e FIM

Compras no Empório → O Recado na Esquina → Entrega Sob Pressão → Interceptação Estratégica → **Corrida na Avenida** (pontos de controle contra o relógio) → **Fuga da Blitz** (despistar 2 estrelas) → **O Carro do Chefe** (levar o SUV sem bater) → **Acerto de Contas (FINAL)** (fechar o carro do chefe e voltar para casa).

Ao chegar em casa, aparece a **tela de FIM**, com o resumo da jornada e os créditos, e o jogo segue em modo livre. Prazos, distâncias e pagamentos ficam em `MISSION_TUNING` (`src/systems/MissionManager.js`).

## Som novo (procedural) e visual urbano

- **Motor:** harmônicos pela rotação, ronco de escapamento, aspereza e marchas; cada modelo de carro tem seu timbre.
- **Rua:** reverberação, vento na velocidade, carros do trânsito passando, grilos à noite, chuva no teto do carro.
- **Polícia e batidas:** sirene brasileira de dois tons com Doppler; batidas com som de metal e de vidro.
- **Rádio Jundiaí FM:** tecla **R** ou no menu de pausa. A música é gerada na hora.
- **Imagem final:** cores dessaturadas, claros dourados, sombras frias, curva em S de filme, granulação, vinheta e bloom forte. No Médio e no Alto há também desfoque radial em alta velocidade.

## Empório da Resenha (Rua do Retiro), modelado a partir das fotos

`src/map/Emporio.js` modela a loja e põe o prédio de frente para a Rua do Retiro. Ali o terreno é nivelado, e os prédios, as árvores e os caminhos genéricos do mapa são retirados (`exclude` no `WorldBuilder`).

- **Fora:**
  - caixa grande de painéis cinza-claros com as diagonais em "V" e teto branco;
  - marquise vermelha em duas fachadas, com vitrine de vidro e porta automática;
  - letreiro "EMPÓRIO DA RESENHA" nas duas fachadas, que acende à noite;
  - jardim vertical na quina;
  - sebe sobre muro de pedra na calçada;
  - estacionamentos dos dois lados, com palmeiras e carros.
- **Dentro (dá para entrar):**
  - piso de cerâmica e teto com luminárias;
  - 12 gôndolas cheias e hortifruti;
  - padaria, açougue e geladeiras de bebidas;
  - placas das seções;
  - 6 caixas com operadoras de uniforme vermelho, padeiro, açougueiro e repositor;
  - clientes andando com carrinho pelos corredores.
- **Missão 1:** agora é entrar e pagar as compras no caixa.
- **Desempenho:** a loja usa poucas malhas; os produtos são faixas com textura (não 6 mil caixinhas), e o interior só é desenhado perto.


## Mapa em tempo de execução, com várias fontes, e missões geradas em lugares reais

Segue a skill *runtime-world-and-quest-generator*.

- **Nada de mapa embutido:** ruas, prédios, lugares e relevo são baixados enquanto você joga, quarteirão por quarteirão, perto do jogador. Tudo fica no cache do aparelho (IndexedDB, por tile ou por quarteirão): área já visitada abre sem internet.
- **Fontes gratuitas, em ordem** (padrão Adapter em `src/map/OSMLoader.js` e `src/map/providers/`):
  1. **Overture Maps:** PMTiles oficiais na AWS, lidos só no pedaço da área pedida (leitor próprio em `providers/PMTiles.js`). Traz prédios com altura e andares, ruas com nome, trilhos, lugares com categoria, parques e água.
  2. **OpenStreetMap (Overpass):** usado se o Overture não responder.
  3. **OpenFreeMap:** tiles vetoriais, como última opção.
  4. **Relevo:** SRTM, nos blocos Terrarium da AWS.
- **Missões de rua** (`src/quests/`):
  - `buildQuestPayload` junta os lugares reais carregados perto do jogador (hospital, farmácia, banco, joalheria, comércio, parque, praça, monumento, delegacia, quartel, estação, rodovia, indústria, armazém).
  - `generateQuest` gera a missão no formato JSON da skill: 1 gatilho, 1 a 3 etapas em lugares distintos e 1 extração, com o tema pela categoria do lugar. Na chuva e à noite, prefere furtividade.
  - `validateQuest` confere que nenhum lugar foi inventado e que as etapas ficam dentro do raio.
  - O `QuestRunner` roda a missão no jogo, com marcador, prazo, contato, carro, item e polícia. O celular oferece uma missão de vez em quando: **K** (ou ⭐ no celular) aceita, e o menu de pausa gera uma na hora.
  - O jogo não tem armas, então o gerador não usa `eliminar` nem `combate`.
- **Testes:** `npm test` roda os testes de unidade do gerador e do leitor de PMTiles (sem rede). `npm run smoke` testa o jogo inteiro.
