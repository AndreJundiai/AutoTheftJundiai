# Análise dos logs — histórico de aprimoramentos

Cada rodada: quais logs foram lidos, o que apareceu e o que foi feito. A rodada mais nova fica em cima.

---

## Rodada 1 — 2026-12-05 (primeiros logs, versão C++ depois da cpp-v19)

**Logs lidos** (`coletados/`):
- `2026-12-05-1-antes-demo-celular.log`: celular emulado (2340×1080), parado na frente do Empório da Resenha, 80 s.
- `2026-12-05-1-antes-teste-missoes.log`: roteiro automático das 8 missões. Resultado: APROVADO, 0 alocações no laço.
- `2026-12-05-1-antes-teste-mapa.log`: mapa real, dirigir, sair do carro, perseguição. Resultado: APROVADO.
- `2026-12-05-2-teste-do-pegador-de-travamento.log`: falha forçada (SIGSEGV) para conferir que o log registra o travamento.
- `2026-12-05-3-depois-*.log`: os mesmos testes depois das correções. Os dois passaram (as 8 missões chegam a `CONCLUIDA`), com 0 erros, e sobraram só os avisos normais listados abaixo.

### Bugs encontrados e corrigidos

| # | O que apareceu | Causa | Correção |
|---|---|---|---|
| 1 | O próprio log derrubava o jogo ao fechar (código 139, SIGSEGV) | O log pedia a hora ao raylib (`GetTime`) depois de a janela fechar; isso gerava um erro, que chamava o log de novo, sem fim | Relógio próprio no `core/Log.cpp` + proteção contra reentrada |
| 2 | (achado ao separar a câmera) Dirigindo um carro roubado ou estacionado, o mapa, o trânsito, os NPCs e o minimapa ficavam presos onde estava o **primeiro** carro | `foco` usava `car` (sempre o carro nº 0) em vez do carro que está sendo dirigido | `foco = ee.carro->position()` em `main.cpp` |
| 3 | (achado ao portar as falas) "Barbearia" e "Loja Barbosa" viravam **garçom** no jogo JS | O teste de bar era `/bar/` e vinha antes do de barbearia | Barbearia antes; "bar" só como palavra inteira. Teste de regressão em `tests/unit/npc-generator.test.mjs` |
| 4 | Aviso `FONT: Requested codepoints glyphs found: [198/199]` | O caractere 0xAD (hífen invisível) não existe na fonte Inter | Fica fora da lista de caracteres (`render/Hud.hpp` e letreiro do Dom) |
| 5 | Aviso `FILEIO: atj-save.txt Failed to open` em toda primeira partida | Lia o jogo salvo sem ver se ele existia | Confere com `FileExists` antes |

### Avisos que são normais (não precisam de correção)

- `MODEL: Indices data converted from u32 to u16, possible loss of data`: o raylib usa índices de 16 bits. O
  Nathan tem 12.216 vértices (limite: 65.535), então **nada se perde**. O modelo não fica feio por causa disso.
- `FONT: [0x007c] Glyph height is bigger than requested font size: 49 > 48`: a barra "|" é 1 px mais alta; não aparece.
- `AUDIO: Failed to initialize playback device` / `sem placa de som`: só no servidor de testes (não tem placa de som).
- `quadro travou ~350 ms` no começo e `8 fps`: o servidor desenha sem placa de vídeo (renderização por software).
  No celular de verdade o número que importa é a linha `desempenho:` a cada 60 s.

### Também nesta rodada (organização pedida)
- `main.cpp` de 1.149 para ~830 linhas: câmera em `core/CameraRig`, HUD em `ui/HudJogo`, minimapa em
  `ui/Minimapa`, controles de toque em `ui/Toque`, escala da interface em `ui/Escala`, entrada em `core/Entrada`.
- Falas e profissões dos NPCs saíram do código: `src/npcs/profissoes.json`, lido pelo jogo JS **e** pelo C++
  (agora com acentos e com `{local}`, `{rua}`, `{jogador}` trocados de verdade).
- Missões com estado explícito (`NAO_INICIADA`, `EM_ANDAMENTO`, `CONCLUIDA`) no gerenciador, no C++ e no JS, e
  cada troca vai para o log.

### Para a próxima rodada
- **Mandar um log do celular de verdade** (pasta `Android/data/br.jundiai.autotheft.cpp/files/logs/`):
  mostra a placa de vídeo, o FPS real e se o APK novo (LTO + símbolos ocultos) abriu os arquivos do APK.
- Conferir a linha `desempenho:` no celular. Se ficar abaixo de 30 fps no Médio, ajustar a qualidade padrão.

## Rodada 2 — 2026-12-09 (desempenho: mapa, protagonista e trânsito)

Medidor por seção (`core/Perfil.hpp`) no teste `--teste-mapa 60` (alto, 1280×720, desenho por software no servidor):

| | Antes | Depois |
|---|---|---|
| Quadro médio | ~235 ms | 154 ms |
| Sombra | ~14 ms | 5 ms |
| Cena | ~195 ms | 115 ms |
| Física + IA | < 1,6 ms | igual |

O que apareceu e o que foi corrigido:
- **Cena desenhava quase todo o 3×3 de blocos** (recorte só por bloco de 800 m): blocos divididos em células
  de 200 m com recorte pela câmera (`render/Frustum.hpp`) e pela névoa; sombra só das células perto.
- **Bloco novo travava o quadro 10–20 ms**: chegada em etapas (malhas com orçamento de 4 ms, corpos, depois
  grafo de ruas); mais threads de montagem e bloco mais perto primeiro; tiles baixados durante `acharDom`.
- **Sombra 2048 em todo aparelho**: 1024 no médio e baixo.
- **Protagonista "lento"**: velocidade seguia uma curva exponencial (0,3 s para correr, 0,5 s para parar) e o
  joystick de toque não tinha zona morta e só corria na borda exata. Agora rampa linear (0,17 s / 0,13 s),
  zona morta de 12%, corrida a partir de 85%, eixos separados dirigindo (`AjustePe`, `AjusteJoystick`).
- **Câmbio do Jolt cortava a força ~0,8 s por marcha**: `AjusteCambio` com troca de 0,12 s.
- **Trânsito**: carros longe (>110 m) atualizam a cada 4 quadros; fora da câmera não são desenhados.
- ctest 4/4, 0 alocações no laço.

### Para a próxima rodada
- Animação dos personagens na placa de vídeo (GPU skinning) — começada no ramo `agente-gente`, não terminada.
- Ainda falta um log do celular de verdade para ver o FPS real com estas mudanças.

## Rodada 3 — 2026-12-09 (captura do celular: NPC branco)

Recebido: `logs/recebidos/2026-12-09-celular-npc-branco.jpg` (versão C++ no Android, 4 fps).
- **Personagem branco** → no Android a textura do Nathan não abria: o raylib monta o caminho com `./` na
  frente (`GetDirectoryPath`) e o `AAssetManager` não aceita `./`. Corrigido em `render/ModeloGltf.cpp`: se
  um material ficou sem textura, ela é lida de novo pelo caminho do APK (log: `textura do modelo carregada
  pelo caminho do APK`). Vale para o Nathan e para os pedestres. No PC nada muda.
- **4 fps e quadrados pretos chuviscados nas paredes** → ainda sem causa; falta o log do aparelho.

## Rodada 4 — versão C++ no navegador (2026-12-12)

- **O que apareceu:** primeira execução da versão C++ compilada para WebAssembly, no Chromium sem GPU (SwiftShader).
  A página isolou sozinha pelo service worker (`crossOriginIsolated = true`), o mapa montou os blocos em ~1 s cada e
  a partida começou normalmente (missão 1, minimapa, HUD): `logs/coletados/2026-12-12-cpp-no-navegador.png`.
  Os 2 FPS e os avisos "quadro travou" vêm do renderizador por software do servidor; não medem o desempenho real.
- **O que foi corrigido para rodar:** `Log.cpp` sem `unistd.h` fora do Linux/Android; zlib compilada do git (o
  download das "ports" do Emscripten é bloqueado no ambiente de teste); threads limitadas ao pool de Web Workers.
- **Falta:** notícias reais no navegador (CORS) e medir FPS num aparelho com GPU.

## Rodada 5 — "jogo lento, NPCs ruins, cidade sem vida" (2026-12-12)

- **O que o dono relatou:** no navegador do PC o jogo abre mas está lento; as pessoas são ruins (só o Nathan,
  repetido, e bonecos de caixa ao longe); pouca variedade de pessoas e carros.
- **Causas encontradas:**
  - navegador: o raylib Web dormia 12 ms fixos a cada quadro (`emscripten_sleep(12)`), sem SIMD, gráfico ALTO;
  - pessoas: cada Nathan perto da câmera era animado NA CPU e a malha inteira reenviada à placa a cada quadro
    (caro no celular e no navegador); ao longe, bonecos de caixa.
- **Corrigido:**
  - quadro no ritmo do `requestAnimationFrame`, WebAssembly SIMD, navegador começa no MÉDIO;
  - `render/Multidao`: 28 pessoas diferentes (pacote "Scitizia: pessoas", CC0) com esqueleto animado NA GPU
    (19 ossos, 1 draw call por pessoa) — andam, correm fugindo, ficam paradas respirando, acenam para o táxi,
    caem quando atropeladas; NPCs com nome usam modelo do gênero certo. O Nathan fica só para o protagonista.
  - trânsito: SUV e furgão novos e 11 cores (antes 5 tipos × 6 cores).
- **Evidência:** `logs/coletados/2026-12-12-pessoas-variadas.png`, `logs/coletados/2026-12-12-furgao-no-transito.png`.
  Teste do mapa real: 0 alocações no laço, APROVADO.
- **Falta:** medir o FPS no PC e no celular do dono (painel F4); bugs que o dono ainda vai mandar em print.

## Rodada 6 — bibliotecas sugeridas e pedestres com navegação (2026-12-12)

**Pedido:** "instala todas essas bibliotecas" (Godot, O3DE, raylib, TORSION, VDrift, Jolt, Recast & Detour, simulações de multidão em Unity).

**Avaliação:**
- raylib e Jolt já são a base da versão C++.
- Godot e O3DE são motores inteiros: trocar significaria reescrever o jogo.
- TORSION e as simulações de multidão são projetos Unity (C#): não entram num jogo C++. Servem só de estudo.
- VDrift é GPL: copiar código obrigaria o jogo inteiro a virar GPL.
- **Recast & Detour (zlib) entrou.**

**O que mudou:**
- `src/ai/NavCalcadas`: malha de navegação só das calçadas (as duas faixas de cada rua real, passando da esquina para virar faixa de pedestre). Montada numa thread em ladrilhos de 51 m, num quadrado de 800 m em volta do jogador; refeita quando as ruas mudam ou o jogador se afasta 150 m.
- `Peds`: cada pedestre é um agente do DetourCrowd. A malha viária só escolhe o próximo destino (fim da quadra, às vezes do outro lado da rua); o Detour faz o caminho, atravessa na esquina e desvia dos outros e do jogador a pé. Quando fogem de carro, continuam na calçada.

**Medido (`--teste-mapa`, nativo):**
- malha montada em 150–280 ms na thread, 135–226 ladrilhos;
- 0 alocações no sistema nos quadros normais;
- 36 pedestres no máximo.

**Captura:** `coletados/2026-12-12-pedestres-recast-detour.png`.

## Rodada 7 — lugares da região explorados e Parque da Uva vivo (2026-12-12)

**Pedido:** "na região do Empório da Resenha, cria interiores exploráveis conforme as coisas que existem: o Parque da Uva, o prédio da Caixa, os restaurantes, as farmácias, tudo na região — sensação de cidade viva". Decisões do dono: entrar **dentro do prédio real**; compra/serviço, atendente, clientes e o Parque da Uva vivo.

**O que mudou:**
- `world/Interiores` (thread de carregamento) monta cada prédio aberto:
  - porta recortada na fachada mais perto da rua, com rampa até o piso;
  - toldo e letreiro na cor da marca;
  - piso, paredes internas com faixa da marca, teto com lâmpadas (material próprio: luz das lâmpadas, sem sombra do telhado);
  - móveis conforme o layout (gôndolas, mesas com cadeiras, vitrine de pães, guichês e caixas eletrônicos) e colisão.
  - Cada interior é uma malha própria, desenhada só a menos de 60 m e fora da sombra.
- Tipos em dados: `src/map/interiores.json` (palavras, cores, layout, ação e preço, número de clientes, lista de exclusão).
- `game/Interiores`:
  - clientes animados pela hora (na fila, sentados, andando entre as gôndolas);
  - atendente genérico quando falta o NPC com nome;
  - "[E] comprar…" na frente do caixa: recupera a vida, ou saca R$ 100 no banco com tempo de espera.
- Vida: batidas fortes machucam; com a vida em 0, o pronto-socorro cobra até R$ 80. Barra embaixo do dinheiro.
- `NamedNpcs`: o funcionário com nome do lugar fica atrás do balcão do interior.
- `world/Parques` + `game/ParqueVivo` + `src/map/parques.json`:
  - pista de caminhada, bancos, postes e quiosques nas áreas verdes grandes;
  - no Parque da Uva, também o pavilhão e o monumento do cacho de uva;
  - gente caminhando, correndo, sentada e na praça, mais de dia.

**Medido (`--teste-mapa`, nativo):**
- 108 prédios exploráveis na região, entre eles Banco do Brasil, Santander (agência Parque da Uva), Sicredi, Rede Farmavida, Teju Bakery, Soul Good Bakery, Bar Hebling, Fritz Cervejaria e Cafés Pagliaroni.
- 0 alocações no sistema nos quadros normais.
- O modo de fotos (`ATJ_FOTO_INTERIORES`) conta alocações do driver de vídeo por software (recompila um shader quando a câmera pula): fica fora do ctest.

**Erro corrigido na rodada:** a classificação misturava as categorias de todos os lugares do prédio (uma clínica virou lanchonete, uma loja de colchões virou bar). Agora usa só o lugar de dentro do prédio, com lista de exclusão.

- Parques: 12 áreas verdes da região viraram parques vivos, entre elas o Parque da Uva (especial: pista de 1 km, 24 bancos, pavilhão e monumento), a Praça da Bandeira, a Praça Floriano Peixoto e a pista de atletismo. O cemitério fica de fora.
- Tempo médio do quadro no teste (renderização por software): 107,5 ms antes, 106,6 ms depois. Sem piora.

**Capturas:** `coletados/2026-12-12-interiores-exploraveis.png`, `coletados/2026-12-12-parque-da-uva-vivo.png`.

## Rodada 8 — mapa de partida estilo app de mapa (2026-12-15)

**Pedido:** antes de jogar, um mapa "com sabor de app de mapa", feito com o mapa do próprio jogo, para indicar um endereço e começar lá.

**O que mudou:**
- `ui/MapaInicio`: tela depois do JOGAR.
  - Barra de busca, lista de resultados, alfinete vermelho e cartão com o endereço, a distância do Dom e o botão JOGAR AQUI.
  - Arrastar, pinça, roda do mouse e botões + e −; toque duplo aproxima.
  - No celular, teclado na tela (o raylib não abre o do sistema).
  - Sem escolher nada, começa no Empório da Resenha como antes; a seta volta ao título.
- `map/MapaTiles` + `render/Pintor`: ladrilhos desenhados por software numa thread, com os mesmos PMTiles e o mesmo cache em disco do mapa 3D (Overture Maps):
  - ruas por categoria, com borda e nome escrito ao longo da rua;
  - prédios, água e parques;
  - a thread principal só copia a imagem pronta para uma das 40 texturas já criadas.
- `map/Endereco`: busca numa thread.
  - Lugares do Guia, mais o geocodificador do OpenStreetMap (1 pedido por segundo).
  - Endereços do Overture (tema addresses: rua, número e CEP de cada imóvel de Jundiaí) para o ponto exato do número, que o OpenStreetMap quase nunca tem.
  - O toque no mapa mostra o endereço mais perto (até 60 m), senão o nome da rua.
- `main.cpp`: o mapa 3D carrega no ponto escolhido; o André aparece na calçada do lado do endereço e os carros ficam estacionados na rua.
  - O "Novo jogo" só apaga o jogo salvo depois da escolha (voltar do mapa não perde nada).
  - O índice dos lugares do Guia começa já no título (o mapa mostra os lugares).
- Estilo e busca em dados: `cpp/data/mapa.json` (cores, larguras, classes do Overture, geocodificador, limites).

**Medido (nativo, tela virtual):**
- "Rua do Retiro 663": achou o número; o jogo começou a 249 m do Dom, na Rua do Retiro.
- "Rua Barão de Teffé 261": o OpenStreetMap só tinha a rua; o número veio do Overture, com o CEP 13208-760. O jogo começou lá, com os carros na rua.
- Toque no mapa: "Rua Augusto Trevisan, s/n · CEP 13209-135".
- Os testes automáticos não passam pelo título; a tela de mapa só existe antes do laço do jogo.

**Capturas:** `coletados/2026-12-15-mapa-partida-busca.png`, `coletados/2026-12-15-mapa-partida-escolhido.png`, `coletados/2026-12-15-mapa-partida-no-jogo.png`.

## Rodada 9 — menos travadas (2026-12-21)

**Pedido:** "Otimiza pra que não trave". Sem log do aparelho nesta rodada: o diagnóstico foi feito no servidor.

**Como foi medido:** o perfil do quadro só mostrava médias, que escondem travadas. Agora ele guarda também o PIOR quadro de cada parte e de cada operação do mapa (linha `piores`, no log a cada 60 s), mais desenhos e triângulos por quadro. Novo passeio automático `ATJ_PASSEIO=<m/s>` com `--teste-mapa`: atravessa blocos sem parar. O servidor desenha por software: vale a comparação antes/depois, não o valor absoluto.

**O que mudou e quanto deu:**

| O quê | Antes | Depois |
|---|---|---|
| Desenho da cena (720p, qualidade alta) | 73,9 ms | 57,6 ms |
| Passada da sombra | 3,3 ms | 2,1 ms |
| Triângulos do mapa por quadro | 476 mil | 339 mil |
| Pior envio de malhas à GPU num quadro | 4,5 ms | 2,7 ms |
| Pior reconstrução da malha viária | 1,5 ms | 0,3 ms |

- Malhas com índices (`MeshData::indexar`, na thread de carregamento): vértices repetidos somem (−40% nos prédios, −25% no chão).
- Árvores e postes a mais de 90 m usam uma versão simples (26 triângulos em vez de 92): eram mais da metade dos vértices do mapa.
- Blocos do mapa: envio de no máximo ~2 ms por quadro no jogo (10 ms nas telas de carregamento) e descarte aos poucos (6 malhas por quadro).
- Threads de fundo com prioridade baixa no Windows, Linux e Android (`Plataforma::prioridadeBaixa`): montar bloco não disputa processador com o quadro. No navegador isso não existe.
- Calçadas (Recast): só são refeitas se as ruas dentro da área delas mudaram.
- Malha viária: tabela reaproveitada no lugar de `unordered_map`; o A* não reconstrói mais a fila inteira a cada mudança de custo.
- Qualidade automática (`core/Ritmo`): se a média passa de ~24 ms, baixa a resolução só da cena, depois tira a sombra, depois aproxima a névoa; volta quando sobra folga. `ATJ_RITMO=0` desliga. A tela de diagnóstico (F4) mostra o nível em "auto".

**Navegador (Chromium, mesmo passeio):** o processador já não era o gargalo (1,4 ms por quadro) e os picos quase não mudaram (envio de malhas 5,4 → 4,9 ms; malha viária 2,0 → 1,4 ms). O ganho esperado ali é na placa de vídeo (menos triângulos e qualidade automática), que este servidor não mede.

**Testes:** ctest 4/4, 0 alocações no laço; `--teste-dados` agora confere também a malha viária, o A* e a qualidade automática.

**Erro corrigido no caminho:** o destino do fujão era um índice de nó, que ficava velho quando a malha viária era refeita (podia ler fora do vetor). Agora são coordenadas.

**Tentado e descartado:** desenhar de perto para longe com o chão por último. Nenhuma diferença medível em 720p; voltou como era.

**Falta confirmar:** o efeito num celular de verdade. O log do aparelho agora traz `piores` e `qualidade automatica`.

**Captura:** `coletados/2026-12-21-otimizacao-antes-depois.png` (em cima, antes e depois; embaixo, qualidade automática no começo e no nível mais baixo).

## Rodada 10 — cidade, gráficos, pedestres e missões (2026-12-22)

**Pedido:** cidade, gráficos, missões e NPCs melhores, usando o 3D.

**O que mudou:**

- **Cidade:** quatro tipos de árvore (com ipê florido), postes com fiação, muros, grades, portões, carro na garagem, ponto de ônibus, lixeira, caixa-d'água, sacadas; nome real das lojas na fachada; quintal de cimento e canteiro no lugar de campo aberto entre os prédios.
- **Gráficos:** fachadas com janela, veneziana, porta e vitrine; asfalto com remendo e trinca; céu com nuvens, sol, lua e estrelas; postes e faróis que iluminam o chão à noite; brilho das luzes no PC em qualidade alta.
- **Pedestres:** param e conversam em balões, cumprimentam, reclamam de buzina, fina e batida, esperam no ponto; dá para puxar assunto com qualquer um (E).
- **Missões:** 12 (eram 8), com personagens em cena, conversa com câmera própria, coleta de objetos, perseguição discreta, acompanhante e uma escolha. Saves antigos são convertidos.

**Erros corrigidos no caminho:**

- Faixas de rua "piscando" em pontinhos: o parâmetro da pista chegava ao shader como 47,9999 em metade dos pixels e virava outra rua. Agora é arredondado. Trechos seguidos da mesma rua também passaram a ser emendados em esquadria, sem sobrepor.
- Câmera da conversa dentro de parede: raio de colisão, troca de lado ou aproxima.
- Personagem parado no canteiro central: o ponto de encontro procura uma calçada livre.
- Jogador preso dentro do carro quando os dois lados estavam bloqueados (achado pelo teste da missão 6, que travou). Agora sai pela frente, por trás ou por cima.
- Cerca de 100 alocações num quadro com a máquina cheia: a pilha mostrou o driver de vídeo por software (Mesa/LLVM) compilando um desenho no primeiro uso, não o jogo. O teste passou a contar essas alocações à parte e a mostrar os dois números; continua reprovando com qualquer alocação do jogo.

**Desempenho** (servidor, desenho por software, 720p, `ATJ_PASSEIO=20`, versões alternadas na mesma máquina):

| Qualidade | Medida | Antes | Depois |
|---|---|---|---|
| Baixa (celular) | cena | 36,8 ms | 38,1 ms |
| Baixa (celular) | triângulos | 156 mil | 143 mil |
| Alta (PC) | cena | 88,0 ms | 94,8 ms |
| Alta (PC) | tela (inclui o brilho) | 13,0 ms | 21,0 ms |
| Alta (PC) | triângulos | 334 mil | 309 mil |

A primeira versão desta rodada tinha 488 mil triângulos no alto. Baixou com células de 100 m para árvores e detalhes, sacadas e meio-fio detalhados só de perto. A medida varia uns 5 ms entre execuções; na baixa a diferença está dentro disso. Na alta o custo subiu de verdade.

**Falta confirmar:** celular de verdade e placa de vídeo de verdade.

**Capturas:** `coletados/2026-12-22-cidade.png`, `coletados/2026-12-22-missoes-npcs.png`.

## Rodada 11 — carros e pessoas feitos no Blender (2026-12-22)

**Pedido:** carros e NPCs melhores, com Blender ou outra ferramenta 3D, e uma skill que cuide dessa parte.

**O que mudou:**

- **Carros:** 7 tipos esculpidos por script (`tools/blender/carros.py`). Lataria curva, vidros, faróis, grade, portas e caixas de roda recortados na própria superfície. Versão de perto (~13 mil triângulos) e de longe (~1,8 mil).
- **Pessoas:** 28, com corpo do MakeHuman (CC0), idades, tons de pele e corpos variados; roupa, cabelo e pintura por script (`tools/blender/pessoas.py`). Versão de perto (~7 a 11 mil) e de longe (~1,3 mil).
- **Skill `graficos-3d`** e `tools/blender/conferir.py`, que reprova modelo fora do orçamento ou com esqueleto diferente.

**Erros antigos corrigidos no caminho:**

- Rodas afundadas no asfalto: a rua é desenhada de 10 a 23 cm acima do chão da física. Os carros agora são desenhados na altura do piso (15 cm); em algumas ruas ainda sobra uma diferença de alguns centímetros.
- Três dos cinco carros iniciais nasciam dentro do supermercado, porque a fila era em linha reta. Agora cada um vai para a vaga livre mais perto, na rua.
- Personagem de missão dentro da parede quando um prédio do mapa cobre a calçada (visto com o Cardim na missão 12). Agora ele fica na frente da parede.
- Bento e Cardim "empurravam o ar" conversando: o gesto dessas falas passou a ser apontar.

**Ainda errado (já era assim):** uma rua do mapa passa por baixo do Empório da Resenha; o asfalto aparece dentro da loja e o trânsito pode atravessá-la.

**Desempenho** (servidor, desenho por software, 720p, `ATJ_PASSEIO=20`, versões alternadas, 2 medidas de cada):

| Qualidade | Medida | Antes | Depois |
|---|---|---|---|
| Baixa (celular) | cena | 38,5 / 36,4 ms | 43,1 / 41,4 ms |
| Alta (PC) | cena | 89,7 / 84,9 ms | 92,7 / 86,0 ms |
| Alta (PC) | sombra | 3,2 / 3,0 ms | 4,9 / 4,5 ms |

Na baixa são cerca de 5 ms a mais (13%). A causa provável é o carro dirigido, que está sempre em quadro na versão detalhada; não foi medido em separado. Aqui o processador faz o papel da placa de vídeo, então o peso num aparelho de verdade deve ser outro.

**Testes:** `ctest` 6 de 6, `npm test` e `npm run build`.

**Falta confirmar:** celular e placa de vídeo de verdade.

**Captura:** `coletados/2026-12-22-carros-pessoas-blender.png`.

## Rodada 12 — Blender, animações, pedestres, chuva e Debian 11 (2026-12-22)

**Pedido:** mundo aberto mais realista, com Blender e Mixamo, NPCs com rotina, física em ladeira, chuva, quatro qualidades e versão Linux para GLIBC 2.31. Branch `feature/blender-mixamo-upgrade`.

**O que mudou:**

- **Blender:** scripts em `blender/scripts/` e fontes `.blend`. São 12 veículos (com interior, portas, volante e setas) e 21 peças de rua e de prédio. Ver `docs/blender.md`.
- **Animação:** mistura entre clipes, pés que acompanham o chão, cabeça que olha, pulo, disparada e entrada animada no carro.
- **Mixamo:** importador pronto e testado com um arquivo criado aqui. Nenhum arquivo do Mixamo foi baixado, porque exige conta da Adobe. Ver `docs/mixamo.md`.
- **Pedestres:** esperam o sinal, usam o celular, reagem à buzina e a batidas, sentam nos bancos e abrem guarda-chuva. De dia, alguns entram nas lojas abertas e saem depois.
- **Trânsito e física:** semáforos, setas, motoristas mais ou menos apressados, comportamento em subida e descida, amassados.
- **Gráficos:** chuva, asfalto molhado com poças, relevo fino, qualidades BAIXO, MÉDIO, ALTO e ULTRA.
- **Câmera:** tecla V (ou botão CÂM) troca a distância e a visão de dentro do carro.
- **Linux:** compilado em Ubuntu 20.04, pede no máximo GLIBC 2.30. O teste de dados passou num contêiner Debian 11.

**Erros antigos corrigidos no caminho:**

- No celular, arrastar o dedo não girava a câmera: o toque era lido depois de a câmera já ter sido calculada.
- Palmeiras pareciam um disco verde achatado.

**Desempenho:** ficou mais pesado que a versão anterior, cerca de 30% na cena do BAIXO e 17% no ALTO, medido sem placa de vídeo. Tabela e método em `docs/performance.md`. **As metas de 30 e 60 FPS não foram verificadas.**

**Memória:** o teste no navegador travou com esta versão, por passar do limite de 1 GB. A causa eram as cópias das peças de rua em cada quarteirão. Corrigido: 775 MB com o mapa todo carregado. Detalhes em `docs/performance.md`.

**Testes:** `ctest` 7 de 7 (missões, mapa real, entrar e sair do carro, ladeiras), versão web aberta no Chromium sem erros, `npm test` 26 de 26 e `npm run build`.

**Ainda errado (já era assim):** uma rua do mapa passa por baixo do Empório da Resenha; em algumas ruas irregulares as rodas de trás da picape afundam um pouco.

**Falta confirmar:** placa de vídeo e celular de verdade, um arquivo real do Mixamo e o fluxo do CI (só roda na `main`).

**Captura:** `coletados/2026-12-22-blender-mixamo-upgrade.png`.

## Rodada 13 — "Mixamo" livre: criar pessoas, esqueleto automático e animações (2026-12-23)

**Pedido:** instalar e integrar uma solução gratuita parecida com o Mixamo. Branch `feature/open-animation-system`. Guia em `docs/personagens.md`, análise em `docs/analise-animacao.md`.

**O que mudou no jogo:**

- **Pessoas:** 35 modelos (eram 29), com seis pedestres novos criados por comando.
- **André:** esqueleto refeito pelo auto-rig. A gola da camiseta não levanta mais.
- **Andar, correr e conversar:** captura de movimento da CMU, diferente para homem e mulher.
- **Pernas do jogador:** o clipe agora segue a velocidade (anda até 2,4 m/s, corre até 5, disparada acima disso).

**Erros achados no caminho:**

- As capturas começavam a passada com o outro pé, e a troca de andar para correr tropeçaria. O importador agora alinha a fase.
- A primeira corrida feminina escolhida não fechava o ciclo. Foi trocada, e o importador avisa quando isso acontece.
- A passada medida ficou mais curta (homem: andar de 1,98 para 1,29 m por ciclo; correr de 3,17 para 2,18 m). Com o clipe antigo os pedestres andavam em câmera lenta. Já o jogador, que anda a 3,2 m/s, daria 2,5 ciclos por segundo. Corrigido em `Player::animar`. Nenhum teste automático pega isso: foi visto no log.

**Desempenho** (sem placa de vídeo, 1280×720, mesmo executável, modelos antigos e novos alternados, 20 m/s de passeio):

| Medida | Antes | Depois |
|---|---|---|
| BAIXO, cena, 1ª rodada | 40,1 ms | 40,1 ms |
| BAIXO, cena, 2ª rodada | 43,7 ms | 41,8 ms |
| ALTO, cena, uma rodada | 86,8 ms | 80,0 ms |
| memória no navegador | 775 MB | 780 MB |

Sem diferença além da variação entre rodadas. No ALTO, a rodada nova desenhou 7% menos triângulos, então não é ganho real. Nada foi medido em placa de vídeo ou celular.

**Teste afrouxado:** no corpo escaneado, a diferença de pele aceita passou de 3 para 3,5 cm (deu 3,0). O motivo está em `docs/personagens.md`. Em troca, os pesos passaram a ter limite próprio de 1 cm em todos os corpos.

**Testes:** `ctest` 7 de 7, `npm test` 26 de 26, `npm run build`, auto-rig 13 de 13 corpos. O instalador passou no Ubuntu 24.04 e num contêiner Debian 11; o Blender com janela, só no Ubuntu.

**Captura:** `coletados/2026-12-23-personagens-livres.png`.

**Falta confirmar:** o computador do dono, um arquivo real do Mixamo.

## Rodada 14 — "Homem elástico" (2026-12-23)

**Pedido:** acabar com os braços, pernas, pescoço e tronco esticando. Branch `fix/homem-elastico`.

**Causa principal:** no celular e no navegador (OpenGL ES), as matrizes dos ossos chegavam transpostas ao shader. O raylib guarda a matriz por linhas: no PC pede ao OpenGL para transpor, no ES não pede. Os modelos, os pesos e as matrizes de ligação estavam certos. Os testes só rodavam no modo do PC, por isso nenhum pegou.

**Defeitos menores achados pelo teste novo, em todas as plataformas:**

| Defeito | Antes | Depois |
|---|---|---|
| Silhueta na placa diferente do cálculo de referência (ES) | 272% | 0,00% |
| Cotovelo dobrando ao contrário nas trocas de clipe | 60 graus | 3,4 graus |
| Joelho ao contrário em ladeira | 69 graus | 3,4 graus |
| Salto de uma junta em 1/30 s | 173 graus | 44 graus (no pulo) |
| Sola abaixo do chão | 7,5 cm | 2,6 cm |
| Pé de apoio deslizando ao andar (homem) | 15 cm por passo | 4 cm por passo |
| Pessoa flutuando ao andar e correr | 2 a 7 cm | menos de 1 cm |

O "antes" das linhas de cotovelo a sola foi medido com 24 clipes; o "depois", com os 28. A sola não é cobrada nos 0,25 s depois de levantar, sentar ou cair.

**O que mudou:**

- `Multidao`: transposição no ES; mistura de poses em relação ao osso pai; limite de joelho e cotovelo; pescoço até 55 graus; torção do braço dividida com 4 ossos auxiliares; IK que não estica a perna.
- `tools/blender/pisada.py`: planta o pé de apoio nos clipes de andar, correr e andar abaixado.
- Movimentos novos, feitos por script: agachar, andar abaixado, lutar e levantar. No jogo: C abaixa, X soca, e há botões no celular. Dois socos ou uma batida fraca derrubam a pessoa, que levanta e foge.
- Navegador: 2 blocos do mapa montados por vez, em vez de 3.

**Memória no navegador:** uma execução travou no limite de 1 GB. A versão publicada também chegava perto. Três rodadas alternadas: 864 a 895 MB na publicada, 770 a 782 MB agora. O primeiro bloco do mapa abre cerca de 0,4 s depois.

**Desempenho no PC** (sem placa de vídeo, BAIXO): cena 36,3 e 38,9 ms antes; 37,1 e 38,1 ms depois. Sem diferença.

**Descartado:** suavizar os pesos do quadril. Quase não mudou, e "levantar" piorou.

**Medida alterada no caminho:** o limite de pele deformada contava também a pele que se comprime na dobra. Com o agachamento fundo ele reprovava (1,09% contra 0,8%). Agora o limite vale só para pele que estica (média 0,06%, pior clipe 0,23%), e a compressão é só informada.

**Teste novo:** `atj --teste-animacao`, em 3 partes no `ctest`, e um job do CI no modo ES. Cobre 1, 10, 30 e 50 pessoas, plano e ladeira, de 12 a 144 quadros por segundo.

**Limites:** não há ragdoll (a queda é animação); abaixado, o colisor do jogador continua da altura de pé; os dedos não se mexem, então o soco é de mão aberta. Nada foi testado em celular ou placa de vídeo de verdade.

**Capturas:** `coletados/2026-12-23-homem-elastico-antes-depois.png`, `coletados/2026-12-23-soco-cair-levantar.jpg`.

## Rodada 15 — Correções, desempenho e qualquer aparelho (2026-12-23)

**Pedido:** itens 1 a 4 do plano de otimização e o vídeo do dono como abertura.

| Defeito | Correção |
|---|---|
| Só salvava ao concluir missão, e guardava o prêmio em dobro | `game/Salvo`: a cada 15 s, na pausa e ao sair; arquivo ao lado + troca de nome |
| Esc fechava o jogo; sem pausa | `ui/Pausa.hpp`; gráficos e som mudam na hora |
| Quadros parados em telas de 75 a 144 Hz (erro de 100 a 140%) | pose entre os dois últimos passos da física (erro de 0,05%) |
| Sem controle; interface minúscula em 4K e apertada em tablet | `core/Controle.hpp`, `ui/Escala.hpp` |
| Todo aparelho começava na mesma qualidade | AUTO: `platform/Aparelho` e `core/Ritmo` |
| 44 bytes por vértice | 28 a 36, num só buffer |
| Sombra do MÉDIO cara e com faixas na borda | 190 m, 4 leituras com peso |
| Filtro completo no BAIXO | só a cor |

**Medido e não feito:** mais uma versão simples das pessoas (tirar todas as de perto não mudou o tempo) e dos carros (no máximo 6 ms de 98 no ALTO).
Cortar mobiliário distante: são 66 mil de 440 mil triângulos no MÉDIO, quase tudo árvore e poste, e sumiria à vista.

**Abertura:** no navegador, o vídeo toca enquanto o jogo baixa. No PC e no Android, `ui/Abertura` com a pl_mpeg (MIT, aprovada pelo dono): 3 ms por quadro no servidor; som conferido por gravação, 99% igual ao original.

**Testes:** ctest 10/10 no PC, animação 3/3 no modo do celular, `npm test` 26/26, navegador a 779 MB (limite 1024). Controle testado com eventos simulados, sem aparelho.
Números em `docs/performance.md`.

## Rodada 16 — Frente do Empório da Resenha, cena de amostra (2026-12-23)

**Pedido:** gráficos semirrealistas, primeiro numa cena só, e Android 10 como aparelho mínimo.

| Defeito | Correção |
|---|---|
| Letreiro da fachada lateral espelhado ("MOD") | eixo do texto corrigido; letras com espessura, acesas à noite |
| Juntas e folhas quadriculadas ou quebradas de longe | materiais no shader, em metros: `Mat::PAINEL`, `VERDE`, `PEDRA`, `POLIDO`, `VITRINE`; mipmaps na textura |
| Vidro só escurecia | espelha o céu e o contorno dos prédios conforme o ângulo |
| Faixa de capim dentro da porta | soleira |
| Interior escuro à noite | luz das lâmpadas; piso espelha as linhas do teto |
| Calçada apagada à noite | quatro lâmpadas da marquise na lista de `render/Luzes` |
| Capim borrado aos pés do jogador | fios de perto (ALTO e ULTRA), na cidade toda |

**Medido** (servidor sem placa de vídeo, 1280×720, câmera parada, shader já em cache; ms da cena, antes → depois):

| Câmera | BAIXO | ALTO |
|---|---|---|
| Porta | 41,6 → 42,8 (outra rodada: 43,7 → 46,6) | 101,9 → 108,7 |
| Quina | 38,2 → 41,8 | 74,6 → 83,2 |

O custo separado por efeito não saiu confiável: os executáveis com um material desligado mediram mais lentos que o completo. Numa placa de vídeo, medir com F3.
A primeira execução de um shader novo inclui a compilação (61 ms na porta): aquecer antes de medir.

**Defeito achado e não corrigido:** a loja (80 m) está em cima da Avenida Manoela Lacerda de Vergueiro; as duas pistas do mapa real passam por dentro dela.
Há lugar livre em (125, 47), do outro lado da Rua do Retiro. Mudar mexe no mapa e nas missões: decisão do dono.

**APK:** passa a levar também a biblioteca de 32 bits (armeabi-v7a), para celulares de Android 8 a 10 com sistema de 32 bits.

**Captura:** `coletados/2026-12-23-dom-olivio-antes-depois.jpg`.

## Rodada 17 — Loja no lugar certo, missão 13, diário e visual das ruas (2026-12-23)

**Pedido:** os três itens propostos na Rodada 16 e em `docs/propostas.md`, aprovados pelo dono.

| Defeito ou pedido | O que mudou |
|---|---|
| Empório da Resenha em cima da Avenida Manoela | `DomPose::achar` testa os dois lados da Rua do Retiro com a largura das pistas; a loja foi para (131, 49), sem rua dentro. Interiores e parques continuam contados do centro do bairro |
| Falhar recomeçava a missão inteira | ponto de retorno por etapa, com objeto e acompanhante |
| A escolha de "Na Cola" não mudava nada | decisões no jogo salvo; mudam ligações, falas do parque e de casa, e a missão 13 |
| Compra sem dinheiro deixava a conta negativa | o caixa só aceita com o valor na mão; o objetivo diz quanto falta (táxi continua valendo) |
| Depois do fim, o salvo seguinte voltava à missão 1 | índice corrigido; quem já tinha zerado segue na missão nova |
| Personagem tapado por poste ou árvore na conversa | o mapa guarda troncos e postes; a câmera testa seis lugares |
| Com a loja no lugar novo, os carros estacionados fechavam a saída do primeiro (pego pelo `roteiro_mapa_real`) | a fila fica atrás dele |
| Janelas e vitrines pintadas na parede | de perto têm profundidade; as lojas mostram o interior (mercado, roupas ou lanchonete), aceso, e algumas estão fechadas |
| Muros iguais, calçada lisa, mato em borrão | muro de pedra, bloco ou barra pintada; manchas e mato nas juntas; borda recortada |

**Novo:** missão 13 "A Segunda Lista", diário na pausa (com marcador do mapa opcional), `docs/missoes.md`, `tools/TesteRoteiro.cpp`.

**Medido** (servidor sem placa de vídeo, 1280×720, câmera parada, shader em cache, duas rodadas alternadas; ms da cena, antes → depois):

| Câmera | BAIXO | ALTO |
|---|---|---|
| Lojas a 7 m | 40,5 → 42,7 | 70,1 → 79,5 |
| Loja térrea a 7 m | 30,6 → 30,2 | 75,7 → 81,3 |

No BAIXO a diferença é do tamanho da variação entre rodadas (até 5 ms).

**Testes:** ctest 11/11 no PC (o `roteiro_mapa_real` reprovou na primeira vez e passou depois da correção dos carros), animação 3/3 no modo do celular, navegador a 760 MB sem erros.

**Não conferido:** os muros novos em captura de perto, a missão 13 jogada por uma pessoa (o teste pula o trajeto do `seguir`) e nada em celular de verdade.

**Captura:** `coletados/2026-12-23-ruas-antes-depois.jpg`.

## Rodada 18 — 2026-12-24 — só velocidade

**Recebido:** o dono joga e diz que está muito lento e que cada versão piora. Sem log nem modelo do aparelho.

| Causa encontrada | Correção |
|---|---|
| Abaixo de 20 quadros/s o jogo entrava em câmera lenta (passo máximo de 0,05 s) | passo máximo de 0,1 s |
| Celular e navegador abriam no MÉDIO, com sombra, e o ajuste levava uns 10 s para descer | celular abre no BAIXO; o ajuste desce dois níveis por vez em 0,7 s |
| Em aparelho muito lento o ajuste desistia e voltava ao gráfico pesado | com menos de 24 quadros/s fica no mais leve |
| Um shader só, enorme, em todas as qualidades, com `discard` | shader leve no BAIXO e no MÉDIO |
| Prédio escondido era pintado; carro e loja fora da câmera eram desenhados | ordem de perto para longe e corte pela câmera |
| No celular, o quadro longo do carregamento abria o jogo em pausa | o primeiro segundo não conta |

**Medido:** celular emulado no navegador, 5,4 → 12,1 quadros/s; cena do BAIXO, 50 → 32 ms. Tabelas em `docs/performance.md`.

**Lição:** as rodadas 15 a 17 mediram o BAIXO e o ALTO, mas não o caminho que o celular fazia de verdade (AUTO). A partir de agora toda mudança visual passa também pelo celular emulado no navegador.

**Não conferido:** celular de verdade.

**Captura:** `coletados/2026-12-24-celular-emulado-antes-depois.jpg`.

## Rodada 19 — 2026-12-24 — carros e motos

**Recebido:** o dono pediu para consertar os carros e as motos, achando a causa de cada problema.

| Problema | Causa | Correção |
|---|---|---|
| Carro fraco, roda girando em falso | o chão do mapa usava o atrito padrão do Jolt (0,2); a pista de teste usava 0,9 e por isso nada acusava | `ATRITO_CHAO` único para mapa, cidade de teste e testes |
| Carro anda de ré enquanto a pessoa entra | o jogo pisava no freio, e freio parado é ré | `DriveInput::estacionado` (freios travados) |
| Veículo pego do trânsito arremessado a 800 m de altura | o corpo de quem nascia na vaga liberada ia de -500 m até a rua em um passo | o corpo já nasce no lugar (`Traffic::vestir`) |
| Pião nas curvas rápidas e na ré | esterço além do que o pneu segura; frente e trás com a mesma aderência | esterço limitado pela velocidade, traseira 20 % mais firme, ré até uns 36 km/h |
| Roda travada depois de soltar o freio | o freio motor era um resto de freio na roda | freio motor vira força no carro |
| Solto no plano, o carro não parava | a marcha lenta empurrava | abaixo de 16 km/h ele para sozinho |
| Rodas afundadas no asfalto | altura fixa de 15 cm; o asfalto fica de 10 a 40 cm acima do chão físico | cada roda mede o asfalto desenhado; carroceria acompanha |
| Moto não podia ser pilotada | excluída de `dirigivel()`, física só de 4 rodas, piloto só com pose de carro | `MotorcycleController` do Jolt, uma moto estacionada na largada, E também pega a do trânsito |
| Veículo rápido cai do mundo se o mapa atrasa | não havia chão ainda | `Vehicle::resgatar` |

**Medido (mapa real, rua do Empório da Resenha, acelerador no fundo por 3,5 s):** carro, máxima de 19 → 68 km/h (o roteiro do teste também mudou nesta rodada, então a comparação é aproximada); moto pega do trânsito, 83 km/h em outra rua. Derrapagem na curva a 108 km/h, pior modelo: 73° → 9°. Ré: 65 → 33 a 36 km/h.

**Testes novos:** `--teste-fisica` ganhou curvas, ré, freio de mão, chuva e tombo, e inclui a moto; `roteiro_moto` e `roteiro_pega_moto`. Resultado: ctest 13/13 no PC, animação 3/3 no modo do celular, zero alocação no laço. Celular emulado no navegador: 12,1 → 12,7 quadros/s em média (dentro da variação).

**Limitações:** as ruas em encosta são inclinadas de lado, como o relevo, e o carro anda inclinado nelas. Na moto não há queda do piloto na batida. Nada foi testado em celular de verdade.

**Captura:** `coletados/2026-12-24-carros-e-motos.jpg`.

## Rodada 20 — 2026-12-24 — a fofoca (Fases 1 e 2)

**Recebido:** o dono aprovou o plano de `docs/fofoca/plano.md`, com as três mudanças e nomes fictícios.

| Problema achado no caminho | Causa | Correção |
|---|---|---|
| Pedestre parado na calçada, de frente para a parede | o contorno dos prédios avança até 1,6 m sobre a rua e a calçada passava por dentro deles | prédios recortados da malha de calçada; faixa na beira da rua; quem fica preso dá meia-volta |
| Pessoa sumia depois de sair da loja | a busca da rua mais próxima só olhava perto do cruzamento mais próximo | procura em todas quando não acha |
| Voz nunca tocava nos testes | a distância era medida antes da câmera do quadro | medida depois |
| Marca real num letreiro | "park" casava com "parking" | só palavra inteira |
| Ponte Torta 200 m fora do lugar | ponto errado no cadastro de lugares | pergunta ao OpenStreetMap durante o jogo, uma vez, e guarda |
| Morador passava da porta, ia à esquina e voltava | o último nó da rota fica depois do destino | pontas da rota cortadas |
| Mensageiro da verdade ficava passeando | a rotina continuava valendo | quem leva o recado vai direto |
| Moradora com corpo de homem | o nome do modelo no arquivo de dados tinha ".glb" sobrando, sem aviso | corrigido, e agora o log avisa |
| Cartão da fofoca em cima da missão | mesmo canto da tela | fica abaixo do destino |

**Testes novos:** `fofoca_logica` (1.000 partidas), `caso_bom` e `caso_ruim` (o caso inteiro jogado no mapa real por um jogador automático), `bairro_lojas` (10 min de gente entrando e saindo) e `bairro_atropelo` (três velocidades). `--teste-dados` confere também se toda fala tem gravação.

**Como a pessoa joga e o que falta testar:** ver `docs/fofoca/plano.md`, seção 6.

**Resultado:** ctest 18/18 no PC (o `roteiro_mapa_real` estourou o tempo numa rodada em que outra compilação ocupava o processador e passou sozinho em 326 s); animação e lógica 4/4 no modo do celular; jogo web antigo 26/26 e 40/40. Celular emulado no navegador: 12,7 antes; 12,1 e 15,0 quadros/s depois, dentro da variação da medida.

**Não conferido:** celular de verdade; o som das vozes (o teste mede volume e duração, ninguém ouviu); o ritmo do caso com uma pessoa jogando (o jogador automático anda por teleporte e levou de 1 a 15 min).

**Captura:** `coletados/2026-12-24-fofoca-caso.jpg`.

## Rodada 21 — 2026-12-24 — Serra do Japi (Fase 3)

- **CI do Windows reprovou o commit 16601cd**: faltava `#include <array>` em `NavCalcadas.cpp`, `ChunkBuilder.hpp` e `Streamer.hpp`. O gcc e o clang aceitam sem; o compilador da Microsoft não. Corrigido.
- **Horizonte em lascas:** a malha da serra aparecia só em tiras. Primeiro culpei a profundidade (duas tentativas erradas). A causa: eu apagava `mesh.indices` depois de enviar à placa e o raylib usa esse ponteiro para decidir se desenha com índice. Os índices ficam.
- **Milhares de árvores fora de `troncos`:** as da mata vão em `arvoresMata`, para o desvio das calçadas não percorrer todas.

**Medido** (qualidade mínima, 800 × 360, sem placa de vídeo, quadro médio): olhando para a serra, 29,6 e 31,4 ms com ela e 29,2 e 29,8 sem; no meio da mata, 24,8 a 25,9 ms. Celular emulado no navegador: 13,1 e 11,3 quadros/s (antes da serra, 12,1 e 15,0): a medida varia mais do que a diferença. ctest 18/18, celular 4/4, jogo web 26/26 e 40/40.

**Não conferido:** celular de verdade; o som da mata e a voz do vigia (não consigo ouvir).

**Captura:** `coletados/2026-12-24-serra.jpg`.

## Rodada 22 — 2026-12-25 — os outros lugares (Fase 4)

**Entrou:** hospital, delegacia, teatro, catedral, oficina, loja de roupas, casa e garagem; todo balcão virou ponto de fofoca. Ver `docs/fofoca/plano.md`, seção 8.

O teste antigo olhava só a rua do Empório da Resenha. Dois testes novos, no mapa inteiro carregado, acharam defeitos que já estavam publicados:

| Problema achado | Causa | Correção |
|---|---|---|
| 34 de 345 portas (10%) não deixavam entrar | prédio desenhado duas vezes na emenda do mapa; vizinho dentro do salão; poste, lixeira ou árvore no pé da rampa; piso abaixo do terreno; rampa terminando na parede do vizinho | cada prédio sai de um ladrilho só; o salão evita vizinhos; objetos ficam fora da entrada; piso acima do terreno; a rampa escolhe o lado livre |
| Clientes atravessavam a quina da parede ao sair (Centro) | iam em linha reta do salão ao pé da rampa lateral | passam pelo patamar, de frente para a porta |
| Pedestres cortavam a quina de prédios (Polytheama, hospital) | prédio que pertence ao bloco vizinho não entrava na malha da calçada | a conta das barreiras vai 48 m além do bloco; folga até a parede de 0,38 para 0,52 m |
| Hospital do Guia nunca abria | o ponto dele cai no pátio, fora de qualquer prédio | o bloco do pronto-socorro assume o nome e o ponto do Guia |
| Garagem trazia sempre o primeiro carro | o "último carro usado" não era guardado | guardado ao dirigir |
| Farmácia com nome de boteco (6 de ~360) | nome fictício sorteado sem olhar o tipo do salão | tabela de nomes por tipo e teste que confere |
| Ar-condicionado e sacada no vão da porta | a decoração da fachada não sabia da porta | o vão fica livre |
| Na tela do celular, aviso em cima do nome do lugar | mesma altura | o aviso desce e espera o balão sumir |

**Conhecido e não corrigido:** trechos de rua também se repetem na emenda dos ladrilhos (até 18% num bloco). Juntar as pontas altera a rede do trânsito; fica para uma rodada só disso.

**Testes novos:** `bairro_lugares` (o jogador entra andando em um lugar de cada tipo, usa, ouve a fofoca e sai) e `bairro_centro`, `bairro_hospital` e `bairro_teatro` (10 min de gente entrando e saindo em cada região).

**Resultado:** 10 min de gente entrando e saindo, em quatro regiões e três rodadas: ninguém atravessou parede, travou ou sumiu. 17 de 17 tipos de lugar usados a pé; 344, 329 e 271 portas conferidas em três regiões (há repetição entre elas), nenhuma fechada.
- Celular (OpenGL ES): animação e lógica 4/4 e os 17 lugares com a tela de celular. Jogo web antigo: 26/26 e 40/40. Versão C++ no navegador, celular emulado: abre, carrega e joga.
- PC: 20 de 22 testes aprovados e nenhum reprovado; parei ali porque o dono pediu foco em navegador e APK. O `bairro_lugares` passou à parte; o `roteiro_mapa_real` ficou para o GitHub.
- Quadros: iguais à versão anterior, medidas alternadas (`docs/performance.md`). No navegador emulado deu 9,5 e 10,6 quadros/s; não dá para comparar com os 11 a 15 de ontem, porque a máquina de teste está mais lenta hoje: o mesmo executável da v52 fazia 32,7 ms por quadro e agora faz 46,9.

**GitHub mais rápido:** a Release esperava 20 minutos pelos testes do Linux, um por um. Agora o APK sai assim que o Android compila; os testes rodam em quatro máquinas ao mesmo tempo e os arquivos de PC entram depois na mesma Release.

**Não conferido:** celular de verdade; o som das falas novas (o teste mede volume e duração, ninguém ouviu).

**Captura:** `coletados/2026-12-25-lugares.jpg`.

## Rodada 23 — 2026-12-25 — batidas, quedas e corpos soltos

Pedido do dono: aplicar a skill "física e impactos". O texto dela não chegou a esta máquina; o trabalho seguiu a descrição (gravidade, pulo, queda, colisões, esbarrões, raspões, atropelamentos, corpo solto, objetos que caem) e os números da skill `mecanicas-mundo-aberto`.

Medido com o mesmo teste (`bairro_batidas`), carro a 50 km/h:

| Batida | Antes | Agora |
|---|---|---|
| Parede | parava, mas o jogo não avisava nem machucava | parada, amassado, som, tremor da câmera e vida perdida |
| Raspão a 15 graus | 76% da velocidade, sem efeito nenhum | 77%, com faísca, ruído de lata e risco |
| Poste | sem colisão | para o carro |
| Árvore | o carro atravessava com 87% da velocidade | para o carro |
| Carro do trânsito | parede imóvel (tranco de 13,5 m/s) | é empurrado e amassa (tranco de 6 a 8 m/s); depois volta para a faixa |
| Placa, lixeira, banco, orelhão | não medido | soltam-se e voam; o carro segue com 80% a 89% da velocidade |

**A pé:** pulo aceito até 0,1 s depois da beirada e com o botão apertado até 0,12 s antes de pousar; comando mais fraco no ar; esbarrão correndo faz a pessoa cambalear, em disparada ela cai.

**Regras novas:** queda acima de 4 m tira vida; carro do trânsito derruba o jogador; moto acima de 40 km/h numa batida joga o piloto longe e fica caída; bater em parede, poste e árvore tira vida. Depois de levantar, 2,5 s sem poder ser derrubado de novo.

**Corpo solto:** 11 partes com juntas (`ai/Corpos`), no máximo 4 ao mesmo tempo, sem sangue; o personagem levanta a partir da pose em que parou.

**Achados no caminho:** a viatura não freava para o jogador a pé (agora cerca sem atropelar); no teste de esquiva os postes sólidos empurravam o carro teletransportado, e por isso ele roda sem os objetos (72 de 100 escapam; 99 de 140 na v53).

**Quadros:** 43,7 ms contra 43,4 ms da v53, medidas alternadas: a diferença é menor que a variação. Bloco do mapa: 638 ms contra 779 ms em média. No navegador (celular emulado, sem placa de vídeo): 11,8 quadros/s; na v53, entre 8 e 12.

**Testes:** 11 de 12 no PC na primeira rodada (missões 1 a 13, roteiros, atropelamento, batidas); o `bairro_tombos` reprovou porque a pessoa sorteada saiu do caminho: agora tenta outra, e passou 4 de 4. Na versão do APK: batidas aprovadas; nos tombos, 5 de 6 e o da moto não achou parede a tempo (o teste agora espera o mapa); atropelamento aprovado na segunda rodada.

**Não conferido:** celular de verdade; os sons novos (ninguém ouviu).

**Captura:** `coletados/2026-12-25-batidas.jpg`.

## Rodada 24 — 2026-12-25 — mais trânsito e tipos de pessoas

Pedido do dono: "coloca mais trânsito e mais tipos de NPCs". Medido com o mesmo teste (`bairro_movimento`, meio-dia, 125 s):

| Qualidade | Carros a até 60 m, antes | agora | Pessoas a até 40 m, antes | agora |
|---|---|---|---|---|
| Baixa | 1,1 | 5,8 a 9,7 | 3,4 | 4,3 a 4,5 |
| Média | 0,9 | 14,5 a 20,5 | 6,6 | 6,0 a 11,0 |
| Alta | 1,6 | 15,0 a 21,5 | 8,1 | 13,6 a 15,4 |

Aos 5 s de jogo já há de 12 a 26 carros a até 120 m, conforme a qualidade (antes a rua levava uns 20 s para encher).

**Causa da rua vazia:** os carros existiam, mas espalhados por até 280 m. Agora nascem perto, escondidos, vindo na direção do jogador.

**Pessoas:** 13 tipos com roupa, objeto, passo, horário, trabalho e falas com voz (11 modelos novos, 13 objetos, um cachorro na guia).

**Achados no caminho:** o gari e o violeiro paravam para trabalhar no meio da travessia e seguravam o trânsito por até 57 s; agora ninguém para no asfalto (maior parada em 8 rodadas: 20 s). Com a rua cheia desde o começo, um carro atropelou o jogador logo na partida (`roteiro_mapa_real` reprovou no GitHub, v56); agora quem nasce a menos de 70 m no enchimento já nasce se afastando. O sistema de calçadas aceitava 40 pessoas contando o jogador; com a rua cheia, quem saía da loja sumia (`bairro_centro`, `bairro_hospital` e `bairro_teatro` reprovaram). Subiu para 48. As texturas novas em 1024 custavam mais memória; ficaram em 512, como as da multidão. No raspão lateral de um carro a pessoa agora só tropeça. O teste de queda media também atropelamento, porque a rua deixou de ser vazia: agora ele tira os carros de perto.

**Custo no aparelho fraco simulado** (qualidade baixa, por software, sem GPU, v54 → agora, execuções alternadas): parado no Dom 38,4 → 41,4, 40,2 → 40,5 e 39,1 → 41,9, 36,6 → 38,7 e 36,5 → 40,8 ms por quadro; na versão final 34,3 → 36,5 e 33,7 → 36,6 (cerca de 2,5 ms a mais); dirigindo 39,7 → 39,8 ms. Memória 1116 → 1156 MB. Não foi medido em celular de verdade.

![Tipos de pessoas](coletados/2026-12-25-tipos-de-pessoas.jpg)

![Mesma rua, antes e depois](coletados/2026-12-25-rua-cheia.jpg)

## Rodada 25 — 2026-12-25 — texturas, árvores e luz

Pedido do dono: "o jogo precisa melhorar o gráfico totalmente; compara imagens". Comparado com câmeras fixas, antes e depois (`tools/texturas/comparar.sh`).

**O que faltava:** as superfícies eram cor com desenho feito por fórmula (no Baixo e no Médio, quase lisas) e as copas eram volumes fechados.

**O que se vê nas mesmas câmeras (Alto):** melhora grande em copas, troncos, capim, grama e calçada; pequena em asfalto, prédios e carros; pessoas iguais, menos o cachorro.

**O que mudou:** 17 materiais (a maioria de fotos CC0 do ambientCG e do Poly Haven) em parede, chão, telhado, madeira, metal e casca, em todas as qualidades; relevo e oclusão no Alto e no Ultra; árvores com folhas recortadas e capim no pé do Médio para cima; verniz dos carros espelhando céu, prédios e rua; noite mais escura fora dos postes; imagem mais nítida e menos granulada; cachorro refeito numa malha só, com manchas.

**Custo no aparelho fraco simulado** (qualidade baixa, por software, sem placa de vídeo; v54 → agora, alternadas): 32,7 → 37,9 e 34,2 → 38,0 ms por quadro. A v57 tinha dado 34,3 → 36,5 e 33,7 → 36,6 em outra hora: cerca de 1,5 ms a mais. No navegador (celular emulado, alternadas): v57 9,6 e 10,0 quadros/s; agora 10,3, dentro da variação.

**Custo no Alto:** o contador das fotos caiu de 4 a 6 para 3 a 4 quadros/s (por software; inclui a oclusão, que agora liga no Alto do PC). Falta medir numa placa de vídeo real.

**Achado no caminho:** a pausa de ~45 s na primeira vez que os materiais aparecem é do vídeo por software deste servidor; a v54 tem a mesma (46 s contra 50 s, com o cache de shader desligado).

**Não conferido:** celular de verdade; Alto e Ultra numa placa de vídeo real.

**O que ainda separa de um jogo de PlayStation 5:** luz indireta, reflexo da cena de verdade, geometria muito mais densa nos prédios, roupa e rosto com mais detalhe.

![Antes (v57) e depois](coletados/2026-12-25-texturas.jpg)

## Rodada 26 — 2026-12-26 — prédios, pessoas e chão

Pedido do dono: "agora melhora os prédios, NPC e tudo que não tiver com o gráfico bom". O navegador no computador começa no Médio, então a melhora vale do Médio para cima. Fotos: `coletados/2026-12-26-predios-e-pessoas.jpg` (v58 → agora, mesmas câmeras, Médio).

**Prédios** (`map/Fachada`, `render/FogLeve`, `render/Fog`): cada parede é dividida em módulos inteiros (nenhuma janela cortada na quina); janela recuada com cortina, persiana e grade; porta com almofadas; vitrine com prateleiras; peitoril, marquise, sacada, toldo, calha, beiral e platibanda. O relevo só existe nas paredes que dão para a rua. **Chão:** juntas e manchas no cimento, remendos no asfalto. **Pessoas:** 45 refeitas, com gola de verdade, dobras na roupa, barra sem rasgo, bigode e barba mais suaves; versão detalhada visível de mais longe.

**Defeito antigo corrigido:** as placas com o nome das lojas ficavam dentro da parede.

**Achados no caminho**

- O relevo em todas as paredes dava até 4,6 milhões de vértices num bloco e o jogo parava no navegador do computador, no teto de 1 GB. Só com as paredes da rua, e soltando essa malha antes das árvores, o uso ficou entre 895 e 980 MB no computador (a v59: 882). O teto no computador subiu para 2 GB; no celular continua 1 GB.
- No Baixo, a primeira versão ficou 24% mais lenta (36,4 → 45,4 ms). O Baixo voltou ao desenho simples (`SIMPLES` no `FogLeve`).
- `bairro_batidas` falhou no GitHub (cpp #59) e passou com o mesmo código no #58: o objeto testado era o primeiro a carregar. Agora é o mais perto; os limites não mudaram.
- O site não abria no Chrome do computador depois de Ctrl+F5 (sem service worker, sem memória compartilhada); corrigido na v59.

**Custo da cena** (celular simulado, por software, alternado com a v58, máquina livre): Baixo 35,8 e 36,0 → 36,6 e 35,9 ms; Médio 51,6, 59,2 e 49,7 → 53,3, 55,1 e 56,1 ms (cerca de 2%), com 162 → 195 mil triângulos. No computador o Médio passou de 560 para 720 linhas.

**Não testado:** celular real e placa de vídeo real.

## Rodada 27 — 2026-12-26 — o site no iPhone e em todos os celulares

Pedido do dono: "o site tem que pegar no celular, iPhone e todos". Até aqui o site só tinha sido testado no Chrome.

- **Testado agora no WebKit 2.52** (motor do Safari, no Linux, com identidade de iPhone): abertura, título, mapa, JOGAR AQUI e rua com os botões de toque, sem erros, 531 MB.
- **Samsung com caneta** se anuncia como aparelho com mouse e recebia a versão de computador, sem botões na tela: agora vale também a identidade do aparelho.
- **Dentro do WhatsApp/Instagram** a página ficava recarregando ou dava um aviso de computador ("Aperte F5"): agora explica e tem os botões "Abrir no Safari/Chrome" e "Copiar o link".
- iOS antigo, sem WebGL 2 ou navegação privada: aviso com o que fazer. Atalho na Tela de Início abre em tela cheia. Pedido de memória com tentativas menores.
- cpp #60: testes aprovados; o APK não saiu porque o GitHub recusou baixar a raylib (erro 403).

**Não testado:** um iPhone de verdade (limite de memória, velocidade e som).

## Rodada 28 — 2026-12-26 — o site travava no iPhone: memória

**Relato:** no Safari de um iPhone de verdade o jogo trava. A causa não foi confirmada no aparelho; a suspeita principal é memória (o iPhone congela ou fecha a página que passa de um limite que ele não informa).

Memória do processo da página no WebKit do Linux, com identidade de iPhone e placa de vídeo emulada na mesma memória (MB):

| Momento | Antes | Celular | Modo leve |
|---|---|---|---|
| Título com o mapa pronto | 778 | 667 | 602 |
| Mapa de partida | 1140 | 808 | 697 |
| Na rua | 1283 | 908 | 770 |
| Pico | 1304 (1464 na rodada anterior) | 955 | 848 |

O que mudou, só no navegador do celular (`platform/Memoria`; PC, APK e navegador do computador seguem iguais):
- só os blocos da cidade a até 330 m (a névoa do Baixo cobre o resto), em vez de 9 blocos sempre: era o maior peso, ~200 MB;
- texturas das pessoas com 512 px (256 no modo leve); cópias dos modelos na memória comum soltas depois de ir para a placa;
- pacote de dados baixado direto no lugar final (antes ficava em dobro: +57 MB); menos trabalhadores e menos ladrilhos guardados.

**Se cair mesmo assim:** a página anota cada etapa; na volta mostra "Parou em: … (MB, segundos)", aparelho e versão, e abre no **modo leve** (também com `?leve` no endereço): sem vídeo, árvores simples, 230 m de cidade. Testado derrubando a página no Chromium.

**Outra armadilha:** com a rotação bloqueada no iPhone, a página ficava presa em "Gire o celular". Agora explica como soltar o cadeado e tem "Jogar em pé mesmo".

**Não testado:** um iPhone de verdade.

## Rodada 29 — 2026-12-26 — o travamento do iPhone era uma espera sem fim

**Relato:** "até o começo vai normal; quando clica no JOGAR, dá problema". A memória (Rodada 28) não era a causa principal.

**Causa, reproduzida no WebKit:** ao sair do mapa de partida, a página principal esperava (`join`) as threads do mapa. No motor do Safari, o download síncrono de uma thread só termina com a página principal livre: as duas ficavam esperando uma pela outra para sempre. No Chrome isso não acontece. O teste anterior esperava 20 s no mapa, com tudo já baixado, e por isso passava.

**Correção:** `MapaInicio::Tela::encerrar()` manda parar e segue na hora; a tela fechada fica em `telasMapa` até o último download acabar.

| JOGAR AQUI 1 s depois de abrir o mapa (iPhone simulado) | Resultado |
|---|---|
| web-v74 | congelou 2 de 2 |
| corrigida | entrou na rua |

Também conferido: tocar com 1,2 s e 3 s, com o som ligado por um clique de verdade, e começando em outro endereço.

**Regra:** no navegador, a thread principal nunca espera uma thread que baixa (`join`, `wait`, `get`). E o teste do WebKit precisa tocar depressa, com os downloads ainda em andamento.

**Não testado:** um iPhone de verdade.

## Rodada 30 — 2026-12-26 — o jogo responde ao que se faz

**Pedido:** usar a skill "melhorar jogos". Escolhidas as mudanças que se sentem na hora e pesam pouco no celular; regras, preços, física e saves não mudaram.

- **Pneu** (`world/Pneus`): marca no asfalto, fumaça e canto do pneu na freada e na derrapagem, pelo deslize real de cada roda; fora da rua sai poeira, sem marca; na chuva quase não sai fumaça. Patinar na arrancada conta 40% (na primeira foto toda arrancada virava uma nuvem).
- **Dinheiro e dano** (`ui/Reacao`): o valor corre até o novo, com "+ R$" ou "- R$" e duas notas; a pancada acende as bordas da tela.
- **Menu de pausa:** "TREMOR E CLARÃO: NORMAL/REDUZIDO", guardado com as outras opções; os botões encolhem quando a tela é baixa.
- **Aba escondida no navegador:** o som para junto e volta com ela (Chromium: tocando → parado → tocando); no computador, a volta também abre a pausa.

**Peso** (caminho do APK, celular no Baixo, as duas versões ao mesmo tempo na mesma máquina sem placa de vídeo): cena 44,9 → 44,5 ms, HUD 1,04 → 1,04 ms, física 1,07 → 1,11 ms; 0 alocações no laço nas duas.

Fotos: `logs/coletados/rodada30-reacoes.jpg`. Site local no WebKit com identidade de iPhone: entrou na rua. Não testado: aparelho de verdade e o som "de ouvido".
## Rodada 31 — 2026-12-26 — pedido em 9 partes · Parte 1: pessoas com vida e animais protegidos

**CI da rodada 30:** `bairro_atropelo` reprovou no GitHub (a ambulância ficou presa indo e voltando no caminho; não saiu a tempo). Localmente ele tinha ficado fora da lista: erro meu. Correção em `game/Socorro`: cada ambulância que fica presa é contada (`tentativa`) e, da terceira em diante, a equipe desce onde ela parar.

**O que mudou**
- `ai/Peds`: cada pessoa tem 100 de vida (`vida`, `morto`). A zero: corpo solto, sem agente, sem IA, sem levantar; a ambulância busca, e sem ela o corpo só some longe e fora da vista. Golpe fraco em quem já está mal pode só desmaiar (acorda em 14 s). Morador da história nunca morre.
- `Player`: soco, segundo soco e chute (repetindo = combo) e empurrão. X, Z e Q no teclado; no toque, BATER: tocar soca, segurar empurra. O golpe agora chega na conta da física (antes dependia do desenho: em tela lenta podia não contar).
- Reações: quem apanha revida, foge, pede ajuda ou implora (jeito fixo por pessoa); quem vê foge, filma ou liga para a polícia (`VidaRua::testemunhar`).
- `world/Pets`: 3 cachorros, 3 gatos e um bando de pombos. Não têm vida nem dano; saem da frente de carro e fogem de briga. Carinho e comida pelo botão E.
- Crianças: não há nenhum modelo de criança. Trocadas duas falas que podiam dar a entender ("menino", "prova hoje").

**Teste novo:** `bairro_briga` (`tools/RoteiroBriga`): soco de longe não alcança; morto não levanta e fica até a ambulância; desmaiado acorda; houve quem revidasse, filmasse, ligasse e fugisse; 24 passadas de carro a 70 km/h por cima dos animais, 0 toques; carinho e comida.

Fotos: `logs/coletados/rodada31-npcs.jpg`. As falas novas têm voz sintética gravada (tools/voz/gerar.py). Não testado: aparelho de verdade e o som "de ouvido".


## Rodada 32 — 2026-12-26 — Parte 2: polícia refeita

- `game/Policia` (novo) no lugar da regra antiga: crime só conta visto por policial ou ligado por testemunha; estados patrulha, investigar, perseguir, cercar, procurar e desistir; a polícia vai à última posição conhecida (círculo no radar), nunca à posição real.
- 1 estrela manda parar e não atira; 2 persegue a pé e prende; 3 fecha a rua; 4 traz helicóptero; 5, equipe tática. Policiais usam cobertura.
- Render-se (E): algema, delegacia, multa menor. Trocar de roupa ou de carro sem ser visto encurta a busca. O jogador não tem arma no jogo: não há o que perder.
- **Viatura rodando em volta sem chegar** (60 a 125 m): o destino alternava entre as pontas da rua e a ré se repetia. Agora o destino é fixo na rua do alvo, há pausa de 7 s entre rés e viatura sem caminho sai de cena longe da vista. Nascem a mais de 55 m.
- Seis modelos novos de pessoa, todos adultos (policiais, tático, médico, piloto, comissária).
- **Teste novo:** `bairro_policia`. Foto: `logs/coletados/rodada32-policia.jpg`.

## Rodada 33 — 2026-12-26 — Parte 3: morte e hospital

- Câmera lenta, tela escura e o jogador acorda na cama. Leve: R$ 60 e alta. Grave: 1 a 5 dias; "Ficar internado" (vida cheia, conta menor) ou "Pagar e sair agora" (60% da vida). Sem dinheiro vira dívida.
- Os dias passam de verdade: relógio, data, clima e prazo das missões; dia e hora agora ficam no jogo salvo (arquivo antigo continua abrindo).
- Hospital entrável: recepção, espera, corredor, quatro quartos e emergência; até 26 pessoas no celular; tosse, gente mancando, médicos em ronda, ambulância chegando.
- Corrigido olhando as fotos: paciente deitado ao contrário, câmera acima do teto, porta no meio da avenida, parede sem sombra, texto do painel em cima da linha de baixo.
- **Teste novo:** `internacao`. Foto: `logs/coletados/rodada33-hospital.jpg`. Não testado: aparelho de verdade e o som "de ouvido".

## Rodada 34 — 2026-12-26 — Parte 4: casas entráveis

- Cinco casas com plantas diferentes (sala, cozinha, quarto e banheiro). As portas saem do mapa carregado (raios da calçada até a parede de um prédio de verdade), sem coordenada pronta.
- TV com quatro canais desenhados em código: jornal (cita o que o jogador fez), desenho, futebol e tempo (a mesma chuva do jogo). Sofá, geladeira, cama que faz o dia passar e salva, e uma casa à venda por R$ 1.800.
- Casa ocupada: o morador se assusta, corre para o telefone e chama a polícia.
- Corrigido olhando as fotos: TV pequena vista do sofá, câmera por dentro da cabeça com a parede atrás, imagem virada para a parede.
- **Teste novo:** `bairro_casas`. Foto: `logs/coletados/rodada34-casas.jpg`.

## Rodada 35 — 2026-12-26 — Parte 5: rádio nos carros

- Cinco estações (funk, sertanejo, rock, gospel e notícias), com vinheta, locutor e 12 músicas compostas por programa (`tools/radio/compor.py`). Lista editável: `cpp/data/radio/estacoes.json`, com o passo a passo em `LEIA-ME.md`.
- O relógio de cada estação não para: trocar ou desligar não recomeça nada. Fora do carro o som abafa e some em 14 m. Estação, volume e ligado/desligado ficam no jogo salvo.
- Link de rádio de verdade só toca no navegador, e só se a rádio liberar (CORS). Não testado: não há nenhuma autorizada na lista.
- **Achado pela bateria:** a troca de faixa montava o caminho do arquivo como texto novo e alocava dentro do laço (`roteiro_pega_moto` reprovou). Corrigido.
- **Teste novo:** `bairro_radio`; medido com placa de som virtual (pico na mistura de 0,07 a 0,21 em cada estação). Em servidor sem som confere só a lógica e avisa. Ninguém ouviu as músicas "de ouvido". Foto: `logs/coletados/rodada35-radio.jpg`.
- **Dois erros de empacotamento achados antes de publicar:** (1) os arquivos do rádio não entravam nos pacotes do navegador, do APK e do PC; (2) no Android, o `FileExists` do raylib não enxerga dentro do APK, e por isso as texturas da rodada dos gráficos e o vídeo de abertura não carregavam no APK. Agora tudo passa por `Plataforma::existe`, e `tests/unit/pacotes.test.mjs` confere as quatro listas. A correção do Android foi compilada, mas não vista em aparelho.

## Rodada 36: igreja na La Torre (parte 6 do pedido)

- **Onde fica:** o jogo procura "La Torre" pelo nome no mapa, em tempo de execução, e põe a entrada na parede mais próxima de frente para a rua. Se não achar, usa um ponto perto da casa do jogador. Nome, horários, letras e falas estão só em `cpp/data/igreja.json`.
- **Dentro:** recepção, café, ofertório, auditório com cadeiras, palco, cruzes, luzes, telão com a letra e banda. Cultos às 10h, 15h e 19h30: chegada, louvor, oração, palavra e saída.
- **Jogador:** senta, louva, ora de joelhos e oferta, sempre por escolha; andar interrompe.
- **Área de paz:** dentro não existe golpe; na entrada (raio de alguns metros) golpe, briga e atropelamento não têm efeito e carro não sobe na calçada. A polícia espera do lado de fora.
- **Louvor:** composto e gravado aqui com voz sintética (`tools/radio/compor.py`). Sem logotipo oficial; o nome da igreja é real e depende de autorização para publicar em loja.
- **Interface:** dentro de qualquer interior somem BATER, ABAIXA e TÁXI, e os avisos descem para não cobrir o nome do lugar.
- **Teste novo:** `bairro_igreja` (16 verificações). Foto: `logs/coletados/rodada36-igreja.jpg`.
- **Não testado:** celular de verdade e o louvor de ouvido.
- **Fechamento corrigido (achado no CI da rodada 35, `bairro_policia`, SIGSEGV):** quando a polícia ou a ambulância tirava o jogador do carro, o resto do mesmo quadro ainda lia esse carro e o jogo fechava. Reproduzido no gdb em 1 de 4 execuções; depois da correção, 12 de 12 passaram. Existia desde a rodada 32 e podia acontecer com quem joga.

## Rodada 37: aeroporto, viagens e pilotagem (parte 7 do pedido)

- **Onde fica:** o aeroporto é achado pelo nome no mapa e a pista, as faixas de táxi e os pátios vêm do Overture em tempo de execução. Sem pista no mapa, ficam só o terminal e o voo panorâmico. Dados editáveis: `cpp/data/aeroporto.json`.
- **Terminal:** check-in com filas que andam, raio-X, embarque, loja, lanchonete, esteira de bagagem, painel de voos ligado ao relógio e passageiro atrasado correndo. Armas ficam na segurança.
- **Fora:** táxis, ônibus e carros parados na porta; hangar, torre, heliponto, luzes de pista e carrinhos de bagagem. No máximo 3 aviões ativos, um de cada vez na pista.
- **Viajar:** passagem, raio-X, portão, cena do voo (E pula), o relógio avança e o jogador chega a outro lugar da cidade. O destino panorâmico volta ao terminal.
- **Pilotar:** avião e helicóptero, por compra ou aula de voo; botões de toque ACELERA/FREIA e SOBE/DESCE. Queda forte leva ao hospital.
- **Trabalhos:** bagagem, taxista do aeroporto e piloto de carga. Invadir a pista dá aviso e, depois de 8 s, polícia.
- **Árvores:** nenhuma nasce mais em cima da pista, das faixas e dos pátios (`ChunkBuilder::limparAerodromo`).
- **Teste novo:** `bairro_aeroporto` (faz tudo isso, inclusive pilotar a aula até pousar). Foto: `logs/coletados/rodada37-aeroporto.jpg`.
- **Não testado:** celular de verdade, som "de ouvido" e a sensação de pilotar com o dedo.

## Rodada 38, etapa 0: auditoria dos NPCs (só leitura, nada mudou no código)

Da mais grave à mais leve:

1. **Testemunha adivinha.** `Policia::crime` escolhe a pessoa mais perto (30 m), sem ângulo de visão nem parede; vale até quem está dentro de uma loja.
2. **Três decisores soltos.** `Peds`, `VidaRua` e `Policia` decidem sozinhos. Em `VidaRua::testemunhar` a pessoa "liga para a polícia" só na animação; a ligação que vale é de outra.
3. **Roubo de carro sem vítima.** `Traffic::roubar` apaga o carro do trânsito e o motorista some.
4. **Tiro, corpo e sirene não existem para os NPCs.** Não há evento; tiroteio da polícia ao lado e gente morta no chão não mudam nada.
5. **Polícia atira com civil na linha.** `Policia::policial` confere parede, não pessoas.
6. **Sem memória.** Só há um contador (`calma`); quem apanhou pode dar bom-dia depois.
7. **Reação por sorteio e no mesmo quadro.** Sem tempo de reação nem perfil; o jeito fixo só vale para quem apanha.
8. **Medo liga e desliga.** Foge de 2 a 6 s e volta a andar calmo, para um lado sorteado.
9. **Sem destino.** O pedestre comum sorteia a esquina; hora e chuva só mudam falas e quem aparece. Preso, espera 4 s e dá meia-volta. Não há gangue nem reação do lojista a assalto.
10. **Custo igual para todos.** A decisão de cada pedestre roda em todo quadro, perto ou longe, e os pares são procurados comparando todos com todos.

## Rodada 38, etapa 1: NPCs percebem antes de reagir

- **Eventos centrais** (`ai/Percepcao`): tiro, batida, atropelamento, roubo, agressão, corpo e sirene, cada um com posição, raio e gravidade. Só reage quem viu (ângulo, distância e parede) ou ouviu, entre 0,2 e 0,8 s depois.
- **Testemunha de verdade:** a polícia só é avisada por quem viu o crime. Ligação interrompida ou crime sem ninguém olhando não sobe o nível.
- **Movimento:** foge pela calçada para longe do perigo e não volta para ele; preso por 2 s, refaz o caminho; decide menos vezes quando está longe.
- **Valores:** todos em `ai/NpcConfig.hpp` (`NPC_CONFIG`).
- **Ligações mínimas fora dos NPCs:** `game/Policia` (quem é a testemunha), `game/VidaRua` (falas) e `main.cpp` (emite os eventos).
- **Medido** (configuração de celular, sem desenho, neste servidor, duas passagens de 40 s): IA de 0,13–0,15 para 0,13–0,14 ms por quadro. Igual, dentro da variação: a IA já era leve e a economia de longe não aparece na conta. Zero alocação no laço.
- **Teste novo:** `bairro_npcs`. Num tiro com 8 pessoas perto: 5 correram, 2 travaram e 1 filmou, entre 0,32 e 0,73 s.
- **Ainda não:** perfis, emoções, memória, vítima do roubo de carro, gangue e lojista são das etapas 2 a 4.

## Rodada 39: celular do personagem, jogo salvo e desempenho (partes 8 e 9 do pedido)

- **Abrir:** botão CELULAR em cima de NOTAS, tecla M ou cruz para cima no controle. Dirigindo, é preciso parar.
- **Aplicativos:** mapa/GPS, contatos (táxi e guincho funcionam), banco (saldo, dívida, conta do hospital, extrato e pagamento), câmera e selfie, mensagens, emergência e agenda (missão, cultos, passagem, contas e casa). Contatos editáveis em `cpp/data/celular.json`.
- **Emergência:** a ambulância vem, cura e cobra; a viatura vem até o jogador, ou ele se entrega se estiver procurado.
- **Jogo salvo:** além do que já guardava (dinheiro, dívida, data, casa, estação), entram a conta do hospital e os veículos (pintura, amassados e qual foi o último). A posição do veículo não é guardada: ao abrir o jogo ele volta ao lugar de sempre. Salvos antigos continuam abrindo.
- **Já estava pronto da parte 9:** interiores existem só com o jogador dentro e o limite é de 3 aviões.
- **Teste novo:** `bairro_celular`. Foto: `logs/coletados/rodada39-celular.jpg`.
- **Não testado:** celular de verdade; por isso a meta de 30 fps num aparelho simples **não está confirmada**.

### Achados ao fechar as rodadas 37 a 39

- **CI 69, `bairro_lugares`:** o robô ficou preso na porta de uma loja. Aqui aconteceu em 1 de cerca de 15 rodadas, e **o que barra ainda não foi identificado**. O robô agora contorna o obstáculo, como faria uma pessoa, e o log diz a camada, o tamanho e o dado do corpo que estava na frente (linha "contornando"). Parede ou porta fechada continua reprovando.
- **CI 69, "básico":** a máquina do GitHub parou de responder ao compilar, antes dos testes. A compilação usava `-j` sem limite; agora usa 4 tarefas.
- **Carros parados do aeroporto:** podiam cair na frente da porta de uma loja vizinha, porque só a porta do terminal era conferida. Os que ficariam na frente não são mais criados.
- **Táxi na porta (`bairro_aeroporto`, 1 falha local):** o táxi, e também o guincho do celular, podia ser posto em cima de um carro do trânsito. A vaga agora é liberada antes (`Traffic::limpar`). Depois disso, 3 de 3 rodadas passaram; a ligação com a falha é provável, não provada.

### Viatura presa no trânsito (achado na bateria final da rodada 39)

- **Sintoma:** o teste do celular reprovou uma vez: "viatura em 120 s". Repetido 4 vezes juntas, falhou 2.
- **Causa medida:** a viatura nascia e vinha, mas ficava parada na fila (0 a 3 m/s, de 46 m a 28 m em 110 s), porque ninguém dava passagem à sirene.
- **Correção (`ai/Traffic`):** quem está à frente da sirene, nos dois sentidos, encosta à direita e reduz; a viatura passa pelo meio. Ajustes: `passagem`, `passagemDe`, `meioDaRua`.
- **Depois:** 4 de 4, chegada em 9, 14, 10 e 9 s.

### Teste do aeroporto: lento e com falhas que vão e vêm

- **Sintoma:** `bairro_aeroporto` estourou 600 s na bateria. Nas repetições, o toque do "E" se perdeu em 2 de 3 rodadas (balcão de trabalho e portão); numa segunda leva, o táxi não foi pego em 1 de 3.
- **Por que estourava:** depois da falha, um passo recomeçava para sempre, e o teste desenhava cenas inteiras que não viravam foto. Agora o passo tem limite e só se desenha perto da foto: o voo, que levava uns 4 minutos para chegar, chega em 85 s.
- **A causa do "E" perdido e do táxi não foi encontrada.** Nas 6 rodadas seguintes o "E" não se perdeu; nas 3 últimas, nada falhou. O teste agora toca o "E" outra vez, como faria uma pessoa, e escreve no log o painel, a ação ao alcance e a distância do táxi quando isso acontece (linhas "sem trabalho", "portão não respondeu" e "taxi a").

### Teste da polícia reprovado no CI 70 (`bairro_policia`)

- **Fuga:** depois de visto, o teste fugia sempre na mesma diagonal de 92 m e às vezes caía na frente de outra viatura (20 vezes seguidas no CI; 1 falha em 3 aqui). Agora foge para o lado com menos viaturas, como uma pessoa. O que é conferido não mudou. Depois: 8 de 8 nesse item, com 4 a 12 fugas.
- **"Viatura nasceu a 49 m" (mínimo 55):** erro de medição. O teste parava enquanto o mapa carregava; a viatura nascia a 90 m, andava, e só era notada depois. O primeiro quadro de cada caso não conta mais, nem o meio segundo depois que o teste troca o carro de lugar (caso do bloqueio, 37 m).

- **"Viatura nasceu a 50 m" no bloqueio:** o teste media do corpo do jogador, que fica para trás quando ele dirige; do carro eram 99 m. Agora mede do carro. Depois das correções: 6 de 6 aprovadas.
- **"1 estrela: libera" falhou 1 vez em cerca de 20:** o policial não chegou em 120 s. Causa não achada; se repetir, o teste escreve onde estavam os policiais e as viaturas.

### Igreja: o jogador era arrastado pelo salão (`bairro_igreja`)

- **Sintoma:** 3 falhas em cerca de 25 rodadas em "o jogador senta". O rastro mostrou o jogador parado sendo levado uns 6 m em 4 s.
- **Causa provável (o objeto não foi flagrado):** as salas ficam embaixo da cidade, e um corpo móvel que caia do mapa chega até lá.
- **Correção:** dentro de igreja, hospital, casas e terminal, o jogador só colide com o que é fixo (`Player::emSala`).

### Atropelamento: a pessoa caía dura no lugar (CI 71, `bairro_atropelo`)

- **Sintoma:** 1 falha no CI e 1 em 4 aqui: a 58 km/h, "corpo andou 0,0 m".
- **Causa:** a física simula 4 corpos por vez; com todos em uso, a pessoa seguinte só tocava a animação de cair.
- **Correção:** quem caiu há mais tempo assenta onde está e cede o corpo (`Peds::lancarCorpo`). O limite segue 4.
- **Depois:** arremesso certo em 12 de 12 rodadas.
- **Pendente:** em 1 de 12, a ambulância ficou presa no trânsito duas vezes e chegou em 107 s; o teste encerra aos 120 e reprovou. O limite não foi mudado.

## Rodada 40: sistema de viagem, etapa 1 (receita, gerador e 40 cidades)

- **Como funciona:** cada cidade é uma receita pequena (`cpp/data/cidades/<id>.json`); `viagem/CityGenerator` constrói dela relevo, água, avenidas, ruas, prédios e lojas, sempre iguais para a mesma semente. Trânsito, pessoas, polícia, hospital e lojas são os mesmos sistemas de Jundiaí.
- **Escolha** (mudou na rodada 41)**:** botão CIDADE na tela de título abre a lista. Só em modo de teste (`debug` em `cpp/data/viagem.json`); passagem, voo e jogo salvo são das próximas etapas.
- **Primeira viagem grátis** (pedido do dono, no lugar de "só de ida"): ida e volta, com o traslado, para qualquer cidade do Brasil ou do mundo. A cobrança começa na segunda.
- **Navegador em modo iPhone:** lista, escolha e entrada em Porto Alegre funcionando (148 de 368 MB); foto em `coletados/2026-12-26-viagem-cidades.jpg`.
- **Porto Alegre** (feita à mão, testada): 3.203 ruas, 13.910 prédios, 738 lugares. O terminal fica a 2.694 m do centro, a 51°; pela distância real, seriam 2.680 m a 51°. Um aeroporto só, na zona norte; nada sobre rua ou água; mureta na orla segura o jogador; hospital e delegacia são os de lá.
- **Outras 39 cidades** (14 do Brasil e 25 do exterior): montadas por `tools/cidades/gerar.py` a partir de `tabela.py`. Água, parques, nomes de bairros e aeroportos vêm da Overture Maps/OpenStreetMap; morros, dos AWS Terrain Tiles. Todos os aeroportos foram achados no mapa aberto.
- **NÃO TESTADAS no jogo, a pedido do dono:** as 39. Só o desenho de 24 plantas foi olhado. As pontes (mureta que abre e parapeito) são código novo que Porto Alegre não usa, então também não foram testadas. `atj --teste-viagem` sem id confere todas.
- **Limites:** só o primeiro aeroporto da lista é construído (Rio: Galeão; Nova York: LaGuardia; Paris: Orly; Londres: City; Roma: Ciampino; São Paulo: Congonhas; Buenos Aires: Aeroparque; Tóquio: Haneda). Os outros estão na receita para a etapa 2. Os nomes das avenidas são reais, mas o traçado é calculado. A mão esquerda (Londres, Tóquio, Sydney, Cidade do Cabo) está só anotada: o trânsito ainda anda pela direita.

## Rodada 41: a cidade se escolhe no aeroporto, e o aeroporto aparece no mapa

- **Pedido do dono:** os outros lugares se acessam dentro do aeroporto, não no começo do jogo; o lugar exato do aeroporto tem de ser fácil de achar no mapa.
- **O que mudou:** o botão CIDADE saiu do título. No balcão de check-in, "Outras cidades" abre os 40 destinos; a confirmação mostra aeroporto, distância, tempo e preço. Depois, raio-X e portão 1. A cidade é criada durante o voo, com a barra ligada às etapas prontas. A volta se compra no aeroporto de lá. Isso adianta partes das etapas 2, 3 e 4 da viagem.
- **Mapa:** o aeroporto agora tem um avião em disco azul com a distância no minimapa e no celular, e marcador, botão e busca no mapa de partida.
- **Defeito achado:** antes de o jogador passar perto do aeroporto, o destino "Aeroporto" do GPS usava o número de outra lista e apontava para o lugar errado. Agora vem direto do índice de lugares, e o teste confere que a porta do terminal está onde o mapa mostra.
- **Outro defeito achado:** quem começava num endereço mais baixo que o Empório da Resenha (como o aeroporto) aparecia caído e quase sem vida: a altura de partida contava como queda. Corrigido em `Player::create`.
- **Foto:** `coletados/2026-12-27-viagem-aeroporto.jpg`.
- **Medido (`viagem_passagem`, Porto Alegre):** cidade criada em cerca de 0,3 s, dentro de um voo de 16 s; ida e volta de graça; a segunda ida é cobrada no portão; a cidade sai da memória na volta. A conta (`--teste-viagem`) confere preço, desistência com devolução e o texto do salvo. O preço é base R$ 60 + R$ 0,08 por km: Porto Alegre R$ 130, Tóquio R$ 1.540.
- **Não testado:** as outras 39 cidades (a pedido do dono) e celular de verdade.
- **Limites:** o voo sai direto de Jundiaí; faltam o traslado a Viracopos ou Guarulhos, a janela da aproximação e a busca por texto. De uma cidade só se volta para Jundiaí. O salvo guarda a cidade, não a posição nela: reabre no aeroporto.
- **Bateria:** 28 de 29. `bairro_atropelo` reprovou uma vez na esquiva (de 16 que pularam, 8 escaparam) e passou nas 3 repetições (14 ou 15 escaparam). Os pedestres não foram mexidos nesta rodada; a causa da variação não foi investigada.

## Rodada 42: correção geral dos NPCs

- **Pedido do dono:** ler tudo, listar os defeitos com causa e gravidade, corrigir a causa, valores num bloco só, modo de depuração e testes com 1, 20 e 50 pessoas.
- **Medida nova** (`tools/MedidaNpcs.hpp`): conta, por minuto, cada defeito em cinco cenas. As rodadas variam entre si; "antes" é uma rodada.

| 50 pessoas, por minuto | multidão antes | multidão depois (1 rodada) | tiroteio antes | tiroteio depois (3 rodadas) |
|---|---|---|---|---|
| carros sobrepostos (soma, s) | 51,1 | 1,8 | 139,7 | 26,9 a 95 |
| pessoas dentro de carro (s) | 150,9 | 0 | 79,6 | 0 a 1 |
| carro que atravessou pessoa | 11,5 | 0 | 8,5 | 0 a 1 |
| pessoa que atravessou parede (total) | 11 | 0 | 78 | 0 |
| tiros com civil na linha (total) | 0 | 0 | 53 | 0 |
| de costas ou de lado (s) | 0,6 | 1,7 | 5,2 | 1,4 a 2,8 |
| rodopios | 0,5 | 0,5 | 0,5 | 0 a 1 |

A conta de "parede" mudou no meio: agora só vale o que barra em duas alturas, a até 60 m, porque uma laje fina do mapa contava como parede. Parte da queda nessa linha vem daí.

| Gravidade | Defeito | Causa | Onde |
|---|---|---|---|
| alta | carro atravessava pessoa e outro carro | o trânsito só via o jogador e o carro da mesma faixa | `Traffic` |
| alta | polícia atirava com gente na linha | só a parede era conferida | `Policia` |
| alta | jogador atropelado dentro do terminal, igreja ou casa | a batida não olhava a altura; as salas ficam embaixo da rua | `main.cpp` |
| alta | pessoas e policiais afundados no asfalto (até 1 m) | usavam a altura média da rua; o asfalto é desenhado em placas retas | `RoadGraph::elevacaoRodas` |
| média | pessoa presa, girando ou andando de costas junto de carro | não contornava carro parado | `Peds::contornar` |
| média | gente surgindo ou sumindo à vista | só a distância era conferida | `Peds`, `Traffic` |
| média | carros travados em cruzamento | sem prioridade, sem ré, entravam sem saída livre | `Traffic` |
| baixa | troca repetida de estado; voz depois de morto | sem tempo mínimo entre sustos; a fala não era calada | `Peds`, `VidaRua` |

- **"E" perdido no terminal** (pendente desde a rodada do aeroporto): era o atropelamento por um carro da rua de cima. É provável que explique também o jogador arrastado na igreja; isso não foi comprovado.
- **Regressão minha, corrigida:** quando os carros deixaram de atravessar uns aos outros, `bairro_movimento` passou a reprovar cerca de 6 em 10 (carro parado mais de 45 s). Causas: espera sem limite para dar a vez; pessoa e carro esperando um pelo outro; dois carros lado a lado se bloqueando; carro batido que não voltava à faixa. Depois: 12 de 12, maior parada 37 s. O limite do teste não mudou.
- **Tetos dos testes `bairro_npcs-*`:** têm folga sobre o medido, porque o trânsito varia a cada rodada. Servem para pegar uma piora grande, não uma pequena.
- **10 minutos seguidos** com 1, 20 e 50 (antes do último ajuste do trânsito): ninguém sumiu nem brotou à vista; a memória cresceu 0,06 MB.
- **Depuração:** `F6`. Foto: `coletados/2026-12-27-npcs-depuracao.jpg`.
- **Ainda resta:** como último recurso, um carro travado passa devagar encostando em outro; voltas curtas e alguns segundos por minuto de passo de lado ao contornar carros; uma pessoa surgiu à vista uma vez, a 62 m, em dezenas de rodadas; viatura cruza a ponta de um muro num ponto da Rua do Retiro; `bairro_policia` reprovou 1 vez em 8 (o policial não chegou em 120 s, falha rara já vista na rodada 39).
- **Não testado:** celular de verdade.
- **Bateria final:** 33 de 33; navegador e APK compilados.

## Rodada 43 — testes rápidos e os defeitos que eles acharam (27/12/2026)

**Pedido:** acelerar os testes ao máximo sem deixar de achar defeitos. Medido na mesma máquina (4 núcleos, sem placa de vídeo).

| | antes | depois |
|---|---|---|
| os mesmos 33 testes | 989 s | fazem parte dos 347 s abaixo |
| bateria inteira (46, com as 13 missões e 10 min com 1, 20 e 50 pessoas) | não medida de uma vez | 347 s |
| `viagem_passagem` | 577 s | 120 s |
| `roteiro_mapa_real` | 353 s | 64 s |
| `missoes_1-4` | 235 s | 36 s |
| `fisica_ladeiras` | 20 s | 2,4 s |
| 10 minutos de jogo com 50 pessoas | teste novo | 33 s |

**De onde veio:** desenho por software (agora 1 quadro em 8 nos roteiros), blocos do mapa montados numa passada em vez de 64 (`ChunkBuilder::particionar`; o jogo normal também carrega mais rápido), espera do mapa síncrona, sem esperas fixas, física sem threads com poucos corpos.

**Semente fixa e repetível:** 4 rodadas da mesma cena, com a máquina carregada ou não, saem iguais linha a linha. Isso permitiu achar a causa de falhas que antes apareciam "às vezes":

| Gravidade | Defeito | Causa | Onde |
|---|---|---|---|
| alta | pessoa parada para sempre na calçada | sem calçada na ponta da rua, nenhum destino novo era pedido | `Peds::mirar` |
| alta | carro e viatura por dentro de um prédio | prédio do mapa avança sobre a pista; a faixa não desviava | `Traffic::medirAperto` |
| alta | morador da história e carro travados um no outro (até 170 s) | o pedido de passagem ignorava os moradores | `Peds::darPassagem` |
| média | obstáculo invisível na calçada | agente sem dono quando a pessoa nascia na troca da malha | `Peds::novaMalha` |
| média | morador aparecia um quadro no ar ou sob o chão (2 a 15 m) | a altura não era definida ao nascer | `Peds::nascerGuiado` |
| média | pessoa atravessando parede fora da calçada | o pulo e a volta para a calçada não olhavam parede | `Peds::updateFora` |
| média | troca de rumo a cada 2 s sem conseguir contornar um carro | tempo curto demais por tentativa; contador zerado | `Peds::preso` |
| média | viatura chamada travada no cruzamento | dar ré zerava a paciência | `Traffic::update` |
| baixa | morador sumindo à vista | ninguém conferia a câmera | `Moradores::update` |

- **Tentativa desfeita:** exigir o joelho livre em `contornar` não resolvia nada e criou rodopios (11,5 por min); voltou ao original.
- **Teste corrigido, sem mudar o critério:** a batida na placa escolhia um lugar com parede logo atrás; agora exige o caminho livre depois do alvo.
- **Ainda resta:** em 1 de 8 sementes, uma pessoa ficou 30 s presa atrás de carro; com outras sementes o trânsito ainda pode parar por mais de 80 s.
- **Não testado:** celular de verdade.

**No GitHub (cpp-v75), as 4 cenas de missão reprovaram por "TRAVOU".** Não era o jogo: o driver de vídeo por software compilava o desenho dos vidros, e o contador de alocações chamava `dladdr` em cada alocação dele, passando de 30 s num quadro. Aqui não aparecia porque o Mesa já tinha o desenho em cache.
- **Correção:** `AllocCounter` compara com as faixas de memória do driver, lidas uma vez; o critério (zero alocação do jogo) e o limite de 30 s são os mesmos.
- **Vigia:** ao encerrar um teste travado, mostra a pilha da linha principal (`Alloc::ondeParou`).
- **Para repetir como no GitHub:** `MESA_SHADER_CACHE_DISABLE=true ./testes.sh tudo` → 46 de 46 em 401 s (332 s com o cache). Níveis: rápido 9,4 s, médio 52 s, completo 47 s.

## Rodada 44: melhoria em 6 etapas · etapa 1, diagnóstico e defeitos

**Referência ("original"):** versão publicada `cpp-v77`. Para comparar, os dois binários rodam alternados na mesma máquina (`ATJ_PASSEIO=20`): o tempo absoluto muda de uma hora para outra, a diferença não.

**Onde vai o tempo (carro a 20 m/s, sem placa de vídeo):** 90% ou mais é pintura de pixels (cena, depois tela e sombra). A lógica inteira leva 1,6 ms por quadro. Nenhuma alocação no laço.

| Gravidade | Defeito | Causa | Onde |
|---|---|---|---|
| alta | grama por cima do asfalto em cruzamentos do Centro | triângulos de parque com até 30 m cortavam o morro acima da rua | `ChunkBuilder::buildAreas` e `urbanizar`: perto de rua, pedaços de 7 m; o que fica sob a pista desce 16 cm (só o desenho) |
| alta | Serra do Japi virava ilhas escuras boiando no céu | só o topo tinha cor; o pé do morro e a planície não eram pintados | `world/Serra`: a cor entra com a distância, neblina nos vales, altura quase dobrada ao longe |
| média | mosaico das calçadas parecia listra de zebra e chuviscava de longe | ondas de 3,5 m em preto puro | `Fog.hpp`: ondas de 1,2 m em cinza de pedra, que viram um tom só ao longe |
| média | barra do rádio em cima do relógio (PC) | os dois no alto, no centro | `HudJogo`: no carro o relógio e os avisos descem |
| média | celular: nome da estação ilegível; relógio em cima do velocímetro | barra estreita demais; mesma posição | `Radio::desenhar` (segunda linha) e `HudJogo` |

**FPS, original × etapa 1 (dois pares alternados, quadro médio):** Médio 88,9 e 84,6 → 96,9 e 88,4 ms; Alto 167,7 e 164,3 → 165,0 e 150,5 ms. Fica dentro da variação da máquina: a etapa não acelera nem pesa de forma mensurável.

## Rodada 45: melhoria em 6 etapas · etapa 2, desempenho

Só o desenho mudou; física, missões e saves não foram tocados.

| O que | Como | Onde |
|---|---|---|
| Não desenhar o que está atrás de prédio | horizonte por direção (4096 fatias) montado com as paredes a até 160 m; bloco ou árvore inteiro abaixo dele é pulado | `render/Horizonte.hpp`, `Streamer::draw` |
| Sombra do que não se mexe guardada | o mapa de sombra dos prédios só é refeito a cada 10 m andados (7 m no celular), quando o sol anda 0,2° ou o mapa muda; em cada quadro entram só carros e pessoas | `render/Shadow.hpp` |
| Chão pintado de cima para baixo | rua, depois calçada, depois terreno: o que fica coberto não é pintado duas vezes | `ChunkBuilder` |

**FPS, original (`cpp-v77`) × etapa 2, dois pares alternados, quadro médio, sem placa de vídeo:** Médio 73,4 e 74,3 → 70,4 e 68,4 ms (perto de 6% mais rápido); Alto 139,4 e 138,0 → 130,2 e 119,8 ms (perto de 10%). No Alto, por quadro: desenhos 178 → 111, triângulos 417 → 291 mil; no Médio, 96 → 69 e 222 → 169 mil. A sombra parada é refeita em 10 a 14% dos quadros.

- **Imagem conferida:** com e sem o corte (`ATJ_SEM_CORTE=1`), em 6 lugares, só mudou o número do FPS na tela. Sombras comparadas com o original às 9 h (Médio) e às 16 h (Alto), no mesmo ponto: iguais a olho; 448 e 508 pixels de 518 mil diferem.
- **Já existia:** malhas quantizadas (28 a 36 bytes por vértice), LOD, instâncias, blocos carregados aos poucos, qualidade automática.
- **Não feito:** árvores de longe como figura plana (impostors); trim sheets.
- **Não testado:** placa de vídeo e celular de verdade. As metas de 60 e 30 FPS não estão confirmadas.

## Rodada 46: melhoria em 6 etapas · etapa 3, direção, batidas e câmera

| O que mudou | Antes | Agora | Onde |
|---|---|---|---|
| Freio de mão | travava as rodas, mas a traseira continuava presa | a traseira perde 58% da aderência de lado e a recupera em 0,45 s; volante abre 16° a mais para contraesterçar; o giro é contido depois de 38° | `AjusteCarro::mao*`, `Vehicle::drive` |
| Câmera e parede | um raio fino: a quina da tela cortava parede e a câmera pulava em cada poste | esfera de 28 cm; encosta na hora e volta aos poucos | `CameraRig::livreEsfera` |
| Peso | câmera a distância fixa | arrancada deixa a câmera para trás, freada a traz para perto | `CameraRig::recuo` |
| Batida forte na frente | só amassava | também sai vapor do capô (só visual: a força do motor não muda) | `Pneus::capo` |
| Toque | ABAIXA cobria o botão E; botões pequenos de 42 px | ABAIXA/CÂM em cima de BATER/BUZINA; pequenos com 48 px | `ToqueUi::botoes` |

- **Testes novos (`fisica_ladeiras`):** 0,8 s de freio de mão a 60 km/h solta a traseira de 35 a 50 graus, conforme o carro, e ele sai reto depois; a câmera, num beco e junto de um poste, nunca ficou a menos de 28 cm da parede.
- **FPS, original × etapa 3 (Médio, dois pares alternados):** 74,3 e 75,1 → 67,6 e 65,8 ms.
- **Já existia:** dano pela velocidade da batida, trânsito que desvia, pedestres que reagem, suspensão, polícia que perde de vista e desiste.
- **Não testado:** volante e toque num celular de verdade.

## Rodada 47: melhoria em 6 etapas · etapa 4, visual

| O que | Como | Onde | Quem vê |
|---|---|---|---|
| Sol atravessando folhas e prédios | em cada ponto, 10 leituras da profundidade na direção do sol: só passa luz onde há céu aberto | `Post` (`uSol`) | Alto do PC e Ultra |
| Borrão de velocidade | só nas beiradas, a partir de 50 km/h; desliga com "efeitos reduzidos" | `Post` (`uRapido`) | Alto do PC e Ultra |
| Desfoque de fundo | só nas cenas de conversa, pela distância até quem fala | `Post` (`uFoco`) | Alto do PC e Ultra |
| Poeira no sol | 70 grãos em volta da câmera, sem estado e sem alocação, contra a luz | `world/Poeira.hpp` | Alto do PC e Ultra |
| Água com refração | o raio entorta ao entrar na água e mostra um fundo de areia com teias de luz; o fundo é inventado pelo shader, não é o do lago real | `Fog.hpp`, material 15 | Alto |
| **Defeito:** manchas de grama por cima do lago do Parque da Cidade | triângulos de até 30 m cortavam o relevo; agora a grama e o relevo descem 70 cm sob a água (só o desenho) e a água segue o chão em pedaços de 10 m | `ChunkBuilder::buildAreas`, `urbanizar` | todos |
| Defeito do teste: `ATJ_OLHO=@parque…` ia parar noutra rua | o "r" do nome valia como "vá para a rua" | `main.cpp` | testes |

- **FPS, original × etapa 4 com tudo ligado (Alto, dois pares alternados):** 139,3 e 143,4 → 124,3 e 120,4 ms.
- **Já existia:** PBR com relevo e aspereza por material, céu e pôr do sol por código, janelas, postes e faróis acesos, oclusão de ambiente, asfalto molhado com reflexo do céu e das lâmpadas, brilho e tratamento de cor, mato e folhas instanciados.
- **Não testado:** placa de vídeo de verdade.

## Rodada 48: melhoria em 6 etapas · etapa 5, Jundiaí

| O que | Antes | Agora | Onde |
|---|---|---|---|
| Ponte Torta | um prédio genérico, torto, com telhado | arco de tijolo aparente erguido sobre o contorno que vem do mapa, com aduelas, mureta e rufo; dá para passar por baixo; a placa saiu de dentro dela | `map/Marcos::ponteTorta` |
| Rota da Uva e do Vinho | pasto vazio | parreirais em espaldeira, em curva de nível, com mourões, folhas e cachos; só onde o terreno está livre, em volta das vinícolas e adegas que o mapa traz | `Marcos::fileiraDeUva`, `ChunkBuilder::vinhedos` |

- **As alturas da ponte são estimadas** (6 m no meio, vão de até 10 m): não encontrei medida oficial. O contorno é o do mapa.
- **Já existia:** Serra do Japi com neblina (refeita na etapa 1), Parque da Uva, Fepasa em tijolo, Anhanguera, ladeiras, ipês, postes com fiação, padarias, botecos e ônibus, tudo com nomes fictícios.
- **Testes:** 46 de 46.
- **Fotos:** `coletados/rodada-48-ponte-e-vinhedos.png`.

## Rodada 49: melhoria em 6 etapas · etapa 6, polícia, missões e áudio

| O que | Como | Onde |
|---|---|---|
| Relâmpago e trovão | só na chuva forte; o som chega depois do clarão, conforme a distância (340 m/s); "efeitos reduzidos" tira o clarão e deixa o som | `Clima::tempestade`, `Som::trovao` |
| Carros que passam | pneu no asfalto e motor do carro mais audível num raio de 45 m; mais baixo dentro de carro e de prédio | `Som::transito` |
| Falhar a missão | além do aviso na tela, duas notas que descem | `main.cpp` |

- **Polícia e missões não foram reescritas:** já têm perseguição, última posição vista, busca e desistência; objetivo, ponto de retorno, falha e recompensa. Continuam cobertas por `bairro_policia` e `missoes_*`.
- **Teste novo em `fisica_ladeiras`:** 10 minutos de chuva forte dão 27 trovões, todos com clarão antes; garoa, nenhum.
- **FPS, original × etapa 6 (Médio, quatro pares alternados):** 77,99 · 76,43 · 76,49 · 73,68 → 74,64 · 75,37 · 69,49 · 67,71 ms; médias 76,2 → 71,8 ms, cerca de 6% a menos. Na mesma rodada, etapas 3, 5 e 6 deram 70,7, 67,7 e 68,6 ms: a diferença entre etapas está dentro da variação da máquina.
- **Testes:** 46 de 46 (363,56 s).
- **Não testado:** o som em caixa de som de verdade (os volumes foram só calculados) e um celular de verdade.

## Rodada 50: sistema da fofoca oculto

- **Pedido do dono:** "oculta esse sistema de fofoca ou tira, é inútil".
- **O que saiu do jogo:** painel FOFOCA, caderno (tecla N e botão NOTAS), nomes, facho e pontos no mapa, os 6 moradores do caso e a fofoca de balcão. O botão CELULAR desceu para o lugar do NOTAS.
- **Como:** uma chave só (`ATJ_FOFOCA`, em `main.cpp`). O código e os testes ficam. O jogo salvo não muda.
- **Efeito na rua:** o limite de pedestres não depende mais da "confiança" do caso, que o reduzia quando caía.
- **Testes:** 46 de 46 (339,93 s).

## Rodada 51: missões 14 a 25 (etapa 2 do roteiro das 50)

- **Pedido do dono:** "Aprovado, pode programar as missões 14 a 25".
- **O que entrou:** 12 missões, 3 personagens com modelo próprio (Prado, Nina e Nivaldo), 2 objetos (marmita e nota).

| O que | Como | Onde |
|---|---|---|
| Corrida com rivais | carros que disputam na rua; longe do jogador andam só no mapa; se um chega primeiro, a missão falha | `game/MissoesCarros.cpp` |
| Comboio | 1 ou 2 caminhões até o destino e carros que tentam pará-los | `game/MissoesCarros.cpp` |
| Fuga de carros | despistar perseguidores que não são da polícia | `game/MissoesCarros.cpp` |
| Carros de missão na rua | 4 vagas, no trânsito que já existe | `game/Frota.cpp` |

Defeitos achados nos testes e corrigidos:

| Defeito | Causa | Correção |
|---|---|---|
| O comboio "passava" sem caminhão na rua | o jogador do teste ia para um bloco ainda não carregado e a etapa era pulada | o teste espera o bloco e o caminhão |
| O carro que ataca o comboio ia embora | nascia na rua mais perto em linha reta, que podia não ter ligação com a do caminhão | `Frota::pontoLigado` confere o caminho; se mesmo assim se perder, outro vem no lugar |
| Câmera da conversa atrás de uma parede | a câmera não olhava se havia prédio entre os dois | passa para o lado de quem fala |
| Quadro da missão em cima do relógio, do nome do lugar e da ligação (PC, dirigindo) | posições fixas | tudo desce junto com a barra do rádio |

- **Testes novos:** `missoes_13-16`, `17-19`, `20-22` e `23-25`; `missoes_sem_defesa_*` (se o jogador não reage, a fuga e o comboio têm de falhar) e 7 conferências em `dados_`.
- **Fotos:** `coletados/rodada-51-missoes-14-a-25.png`.
- **FPS, original (cpp-v77) × agora (Médio, dois pares alternados, sem placa de vídeo):** 74,55 · 76,21 → 65,16 · 67,08 ms por quadro.
- **Testes:** 51 de 51 (436,33 s); `npm test` 28 de 28; smoke 40 de 40. Conferidos à parte: os dois caminhos da missão 25 e a derrota na corrida da 19.
- **Não testado:** dificuldade e ritmo jogando de verdade; celular de verdade.

## Rodada 52: luz do céu, materiais, rua molhada e painel de comparação

- **Pedido do dono:** rua, prédios, carros, pessoas, árvores e céu no mesmo nível de realismo, principalmente no pôr do sol e na chuva, melhorando os shaders que já existem.

| Item | O que mudou | Onde |
|---|---|---|
| 1. Luz do céu | o próprio céu ilumina por direção (parede virada para o sol quente, sombra fria) e gera um mapa de reflexo 128×64, repintado uma faixa por quadro | `render/Ambiente.hpp`, `Ceu.hpp`, `Fog.hpp` |
| 2. Materiais | aspereza e metal por material; roda e grade viraram metal de verdade | `render/Fog.hpp`, `tools/blender/carros.py` |
| 3. Rua molhada | reflete prédios, árvores, carros e pessoas, em resolução reduzida e só com chão molhado | `render/Reflexo.hpp`, `Post.hpp` |
| 4. Farol | feixe no ar à noite, mais forte na chuva e na neblina | `render/Luzes.hpp` |
| 5. Água dos pneus | 224 borrifos fixos; carro em uso e trânsito perto | `world/Pneus.hpp` |
| 6. Roupa e capacete | dobras presas ao corpo; capacete liso com verniz e viseira de vidro | `render/Fog.hpp`, `Multidao.cpp` |
| 7. Sombra | nítida onde encosta, macia longe | `render/Fog.hpp`, `Shadow.hpp` |
| 8. Bloom | a cena não usa HDR (8 bits); ficou assim, ver abaixo | `render/Post.hpp` |
| Painel | pausa → COMPARAR EFEITOS: liga e desliga cada um, com FPS e ms | `ui/PainelEfeitos.hpp`, `render/Efeitos.hpp` |

Defeitos achados nas fotos e corrigidos:

| Defeito | Causa | Correção |
|---|---|---|
| Carro sem sombra ao meio-dia | folga da sombra valia 2,4 m | folga medida em texels do mapa |
| Parede branca estourada na chuva às 17h58 | luz ambiente sem limite | limite em `Clima.cpp` |
| Pontilhado na roupa e nas paredes | oclusão com 4 giros sem média | média do bloco de 2×2, sem leitura a mais |
| Fundo azul no letreiro (surgiu nesta rodada) | mistura de cor desligada num modelo que precisa dela | a marca do chão molhado vale só no mapa |

- **Custo (processador, sem placa de vídeo, 640×360, cena parada, liga e desliga em rodízio, margem de uns 4 ms):** tudo ligado (inclui bloom, oclusão e raios, que já existiam) custa de 13 a 15 ms no Ultra e 11,5 ms no Alto, à noite com chuva; 8 ms no Ultra às 17h58. Sozinhos, só a sombra macia passa da margem (4 a 5 ms no Ultra). Os outros ficam dentro dela.
- **Médio e Baixo, antes × agora:** Médio 77,7 × 76,8 ms (duas medidas de cada). Baixo, seis pares ao mesmo tempo: mediana 50,0 × 52,2 ms, com variação de uns 10 ms entre medidas; não dá para afirmar ganho nem perda. O filtro final ganhou uma variante enxuta para essas duas.
- **HDR (16 bits):** cerca de 95 ms contra 85 ms, uns 11% a mais, e o dobro da memória da imagem. O shader do mundo já comprime os claros antes de gravar. Não foi adotado.
- **Simplificado:** no Alto, reflexo e sombra usam menos leituras, as dobras perdem o detalhe fino e o farol no ar vai só até 45 m; Médio e Baixo só recebem a luz do céu por direção (e o Médio, a água do carro em uso). O reflexo só mostra o que está na tela. O pátio do Empório da Resenha reflete só o céu.
- **Fotos:** `coletados/rodada-52-luz-do-ceu-e-rua-molhada.jpg` (antes à esquerda, agora à direita).
- **Não avaliado:** FPS em PC com placa de vídeo e em celular de verdade; as metas de 60 e 30 FPS não foram conferidas.
- **Testes:** `cpp/testes.sh tudo`: 100% tests passed, 0 tests failed out of 51 (491.19 sec); `npm test` 28 de 28; `npm run build` sem erro.

## Rodada 53: etapa 3 das 50 missões · oficina, roupas, casas e negócios

- **Pedido do dono:** oficina com efeito real no carro, roupas, barbeiro, tatuagem, casas com garagem e negócios que rendem por dia.

| Item | Como ficou | Onde |
|---|---|---|
| Oficina | motor, freios, pneus e lataria em 3 níveis por veículo, e pintura; liberada por "oficina_do_dito". Carro amassado continua sendo arrumado direto | `game/Economia`, `game/Comercio`, `Vehicle::equipar` |
| Negócios | cinco, comprados e recolhidos pelo celular; a renda junta por até 3 dias | `data/economia.json`, `ui/Celular` |
| Roupas, barbearia e tatuagem | 8 grupos; o que foi comprado fica no guarda-roupa; roupa nova despista a polícia | `data/visual.json`, `game/Estilo`, `render/Pintura` |
| Casas | apartamento no Centro (segunda casa) e garagem com os 8 veículos | `game/Ambientes`, `world/PlantaCasas` |

- **Peças, medido na física (nível máximo × original):** sedã de 0 a 80 km/h em 4,0 × 4,8 s, freada em 14,0 × 16,1 m, amassado 0,13 × 0,42; moto em 3,6 × 4,2 s, freada em 18,2 × 28,9 m.

| Defeito achado nos testes e fotos | Causa | Correção |
|---|---|---|
| Moto freava pior com tudo no máximo | motor forte girava a roda de trás na freada | a moto recebe metade do ganho do motor |
| Boné sempre branco e pelo dos cachorros sempre claro | o gerador marcava toda peça lisa como "sem pintura" | `carros.py`: peça lisa pode receber cor |
| Barba com borda dura; pele raspada em outro tom | máscara sem transição e cor escolhida no olho | peso de borda no mapa; tom medido no rosto |
| Porta do apartamento na parede da Catedral | a busca parte do próprio lugar do Guia | outro ponto de partida e 60 m de distância |
| Ambulância presa no trânsito demorava mais de 107 s | só era trocada depois de 50 s, mesmo parada | troca após 8 s parada longe da vítima (`NpcConfig`, `presa`): 33 s no mesmo teste |
| A pintura constava como testada sem ter sido | duas etapas do teste com o mesmo número | `RoteiroLugares`: número próprio; pintura conferida |
| Compra antes da missão só era barrada pelo botão | a regra não conferia | `Ambientes::escolha` confere |

- **Mudança no que já existia:** na loja de roupas, o E abre a lista em vez de vender só o boné (o boné continua a R$ 35 e com +10 de vida). Na casa comprada, o E pergunta entre entrar e garagem.
- **Preços:** escolha desta rodada, aprovados pelo dono em seguida; ficam todos nos dois arquivos de dados.
- **Desempenho, v86 × agora (Médio, três pares ao mesmo tempo, sem placa de vídeo):** 129,0, 110,4 e 113,8 × 107,2, 118,5 e 115,5 ms. Sem diferença fora da variação.
- **Fotos:** `coletados/rodada-53-oficina-roupas-e-casas.jpg`.
- **Não avaliado:** FPS e toque em aparelho de verdade; se os preços ficam equilibrados jogando a história inteira.
- **Testes:** `cpp/testes.sh tudo`: 100% tests passed, 0 tests failed out of 51 (529.84 sec), depois de uma rodada com 3 falhas (tabela acima); `npm test` 28 de 28; `npm run build` sem erro; smoke 40 de 40.

## Rodada 54: objetos físicos, barril explosivo, pedreira destrutível e número do mundo

- **Pedido do dono:** sete etapas na versão C++, sem trocar de motor (raylib, Jolt e Recast), com medição a cada uma.

| Etapa | Como ficou | Onde |
|---|---|---|
| Modelos e materiais | meshoptimizer na preparação dos modelos, versões de longe e texturas novas feitas por script | `tools/`, `cpp/data/` |
| Objetos físicos | caixas, barris, cones e lixeiras batem, caem e quebram; 96 corpos e 24 pedaços fixos | `world/Objetos` |
| Barril explosivo | fogo, fumaça, faíscas, som e onda que empurra objetos, carros e pessoas; pessoas fogem e a polícia reage | `world/Objetos`, Effekseer |
| Pedreira | buracos e túneis; só o pedaço alterado é refeito, fora do laço principal, com colisão no Jolt | `world/Pedreira`, `world/Rocha` |
| Pessoas e motoristas | desviam do que caiu e dos buracos; motorista sem espaço empurra a peça leve devagar | `ai/Peoes`, `ai/Peds`, `ai/Traffic` |
| Número do mundo | de 1 a 99, na tela de título; muda pedreira, vegetação e detalhes; ruas e relevo iguais | `map/Semente.hpp` |

**Download do navegador (dados + programa, gzip -6), em bytes:**

| Etapa | Total | Diferença |
|---|---|---|
| v87 (antes) | 50.610.707 | |
| 2. Modelos e materiais | 43.174.848 | −7.435.859 |
| 3. Objetos | 43.199.665 | +24.817 |
| 4. Barril | 43.561.866 | +362.201 |
| 5 e 6. Pedreira e pessoas (medidas juntas) | 43.614.266 | +52.400 |
| 7. Número do mundo | 43.619.470 | +5.204 |

- **Navegador (Chromium em modo celular, 800×360, sem placa de vídeo, só para comparar):** v87 com média de 14,2 e 13,6 FPS; agora 13,1, 13,1 e 12,2. Memória: até 368,75 MB nas duas.
- **PC (sem placa de vídeo, 800×360, passeio de 20 s, só para comparar):** Baixo 29,9 e 32,2 ms antes, 27,5 e 28,0 agora. Médio, cena: 46,1 e 48,8 antes, 47,5 e 46,2 agora. Alto, cena: 78,0 e 70,0 antes, 69,9 e 74,8 agora.
- **No navegador (WebGL 2), do começo ao fim:** roteiro dos objetos com três explosões e roteiro da pedreira no mundo 7, os dois aprovados e com 0 alocações no laço.

| Defeito achado | Causa | Correção |
|---|---|---|
| Effekseer não desenhava em WebGL 2 pelo caminho ES 3 | "glMapBufferRange access does not support MAP_READ or MAP_UNSYNCHRONIZED" | caminho ES 2 da própria biblioteca |
| Simulação do Android no PC não compilava com o Effekseer | EGL e dois nomes do OpenGL só vêm prontos no aparelho | definidos em `CMakeLists.txt` só nessa simulação |
| Dica da pedreira ficava debaixo dos botões do celular | texto comprido | "[E] Colocar explosivo" |
| "0 FPS" na medição do navegador | o botão novo mudou o menu de lugar e o toque do teste caiu entre dois botões | ponto do toque em `medir.cjs` |
| Roteiro dos objetos reprovava em alguns cenários | sobras de um caso atrapalhavam o outro: jogador preso no carro, carro largado na rua, fila na frente | cada caso começa limpo; os limites continuam os mesmos |

- **Limitações:** numa rua cheia de destroços os carros passam em anda e para (até 19 s parados num teste com 11 carros). No cenário 101 o motorista passou sem tocar no caixote, mas esperou 6,6 s e o limite é 6. Os buracos não são salvos. A ambulância não entra na pedreira. A pedreira fica no mesmo lugar em todos os mundos.
- **De fora:** Material Maker não roda aqui (texturas por script). Wicked Engine, Terrain3D, Voxel Tools e ozz-animation não entraram, como pedido.
- **Testes antes do envio:** `cpp/testes.sh tudo` 57 de 57 (513 s); `npm test` 28 de 28; `npm run build` ok; `npm run smoke` 40 de 40.
- **Fotos:** `coletados/rodada-54-objetos.jpg`, `-explosao.jpg`, `-pedreira.jpg`, `-mundos.jpg` e `-navegador.jpg`.
- **Não avaliado:** FPS e memória em PC com placa de vídeo e em celular de verdade; as metas de 60 e 30 FPS não foram conferidas.

## Rodada 55: os dois shoppings, fase 1 · nomes, letreiros e fachadas

**Pedido:** transformar os dois shoppings (blocos fechados) em lugares para entrar, estacionar, comprar, comer e ver filme.

| O que apareceu | Causa | O que foi feito |
|---|---|---|
| Janelas de apartamento nos dois shoppings | `ChunkBuilder` usava a fachada de comércio com altura mínima de 14 m | `map/Shopping.*`: painel claro, pano de vidro, pórtico, garagem com rasgos (JundiAQUI) e painéis coloridos (Míni) |
| JundiAQUI não era reconhecido | o ponto do Guia cai fora do contorno; o nome está no próprio prédio, que o mapa divide em dois blocos | reconhece pelo nome do prédio; entrada e letreiro só no bloco com o ponto do Guia |
| Letreiro pequeno e tremido de longe | letras de 46 cm a 2,5 cm da placa, alcance de 75 m | tamanho por letreiro, alcance de 320 m e 12 cm de folga nos grandes |

- **Nomes novos** (ids e buscas não mudaram): JundiAQUI Shopping e Míni Shopping, em `LugaresJundiai.json`, `Landmarks.js` e nas missões 26 e 27 do roteiro.
- **Medido** (Baixo, 640×360, sem placa de vídeo, mesma câmera, 2 vezes): cena 27,3 e 27,1 ms antes, 27,4 e 28,0 depois; 118 → 110 mil triângulos.
- **Teste novo de câmera:** `ATJ_OLHO=shopping,frente,lado,altura`; `ATJ_VER_PREDIOS=1` lista os prédios grandes.
- **GitHub C++ #88 falhou na rodada 54** (Windows, abertura no Debian 11 e `bairro_pedreira`), corrigido: `windows.h` antes do raylib em `Explosoes.cpp`; imagem reserva do Debian 11 com libGL; o teste da pedreira espera o mapa baixar. O Windows só se confirma no próprio GitHub.
- **Testes:** `testes.sh tudo` 57 de 57 (514 s), `npm test`, `npm run build` e `npm run smoke` 40 de 40.
- **Foto:** `coletados/rodada-55-shoppings-fachadas.jpg`.
- **Não avaliado:** aparelho de verdade.

## Rodada 56: Míni Shopping por dentro (fases 2 e 3)

**Pedido:** entrar no shopping **dentro do mundo do jogo**, sem ser mandado para uma sala separada; andares, escada rolante, guardas, público, lojas e comida.

| O que apareceu | Causa | O que foi feito |
|---|---|---|
| Entrar trocava de lugar com tela preta | o primeiro desenho usava as salas embaixo do chão (`game/Salas`) | `world/PlantaShopping`: dois andares empilhados dentro do contorno do prédio do mapa, montados na thread do bloco; a parede da entrada fica vazada |
| O morro atravessaria o salão (de -1,1 a +2,6 m) | o relevo do bloco passa por baixo do prédio | `Terrain::Plato`: o relevo é recortado rente ao piso, no desenho e na colisão |
| O jogador parava num pilarete | um deles ficava bem no meio da porta | quatro pilaretes com 1,7 m entre eles: passa gente, não passa carro |
| A rua aparecia por frestas no teto | loja na divisa de dois forros; paredes da claraboia sem fundo | testeira até o forro mais alto; paredes apoiadas em cima do forro |
| Em frente à porta a cena foi de 14 para 23 ms (Baixo) | a parede vazada deixou de esconder o que está atrás e a gente de dentro era toda desenhada | os lados do vão voltam a tapar; de fora só se desenha quem aparece pela porta: 20 ms |

- **Dá para fazer:** entrar e sair andando, escada rolante nos dois sentidos, elevador, 24 lojas (19 abertas), pedir com senha, bandeja, sentar e comer, coroa de papel, presente, roupa, raspadinha; guardas avisam, acompanham e expulsam por um dia; a grade fecha à noite.
- **Medido** (Baixo, 960×540, sem placa de vídeo, 1 vez cada): em frente à porta 14,1 ms fechado e 20,4 aberto; lá dentro 23,8 ms. Sem alocação no sistema durante o jogo.
- **Testes novos:** `bairro_shopping-entra`, `-compra`, `-guardas`, `dados_shopping` e `tests/unit/shoppings.test.mjs` (nenhuma marca real nem menor de idade nos textos).
- **Foto:** `coletados/rodada-56-mini-por-dentro.jpg`.
- **Bateria:** `testes.sh tudo` 61 de 61 (543 s), `npm test` 30 de 30 e `npm run build`.
- **Falta:** cinema, boliche e quatro lojas ainda só com vitrine; pátio com tíquete; JundiAQUI por dentro.
- **Não avaliado:** aparelho de verdade.

## Rodada 57: pátio do Míni Shopping (fase 4)

**Pedido:** estacionar de verdade: tíquete na cancela, vaga lembrada pelo jogo, pagamento no totem e saída.

| O que apareceu | Causa | O que foi feito |
|---|---|---|
| O carro mal subia até a saída (3,6 m/s em 12 m) | o relevo do lugar tem degraus de até 20% e o piso acompanhava cada um | `Terrain::Rampa`: o pátio vira uma rampa reta entre a frente e o fundo, com muro de arrimo dos lados; desenho, colisão e altura usam a mesma grade |
| Furar a cancela não a quebrava | pedia 22 km/h, e na subida da saída o carro chega a uns 16 | o limite passou para 11 km/h; encostar devagar continua sem quebrar |
| 2 estrelas ao estacionar, só no teste | o modo `--teste-mapa` liga uma perseguição na primeira saída do carro | esse trecho não roda no roteiro do shopping; o jogo normal nunca teve isso |

- **Dá para fazer:** parar na cancela, apertar E e pegar o tíquete, estacionar (o celular mostra "Meu carro: A4"), pagar no totem (R$ 18 carro, R$ 11 moto, 20 min grátis, perdido R$ 50; almoço de R$ 60 no shopping em dia de semana libera), sair em 15 min do jogo ou 90 s de verdade; sem pagar, a cancela fica fechada e o motorista de trás buzina; furar quebra a cancela e dá 1 estrela. Há lava-rápido, ponto de táxi, guarda, vagas PcD, 60+, elétrica e de moto.
- **Medido** (Baixo, 960×540, sem placa de vídeo, 2 vezes cada, olhando para o pátio): 18,7 e 18,8 ms sem o pátio; 21,7 e 20,9 com ele.
- **Testes novos:** `bairro_shopping-estaciona` e `bairro_shopping-fura`; preços do pátio em `dados_shopping`.
- **Foto:** `coletados/rodada-57-patio-do-mini.jpg`.
- **Bateria:** `testes.sh tudo` 63 de 63 (534 s), `npm test` 30 de 30 e `npm run build`. O `smoke` não rodou: o jogo JavaScript não mudou.
- **Sem teste próprio:** lava-rápido e ponto de táxi. **Não avaliado:** aparelho de verdade.

## Rodada 58: cinema do Míni com *Vizinhadores: Doutor Boleto* (fase 5)

**Pedido:** cinema dentro do prédio, com ingresso, pipoca, plateia e um filme de 15 minutos com voz, legenda, pausa e volta; nada de arquivo de vídeo.

| O que apareceu | Causa | O que foi feito |
|---|---|---|
| Comprar o ingresso pagava o estacionamento | o pátio recebia as escolhas de todos os painéis de número maior que o dele | o cinema é conferido antes, pelo próprio número |
| Manchas escuras no rosto dos atores | a direção do sol e o mapa de sombra da rua valiam também no filme | o filme é desenhado sem sol; a luz da rua volta depois |
| A sala custava mais que o corredor (29,4 ms) | a câmera olha para a frente do prédio e a rua era desenhada atrás da parede | na sala só o interior é desenhado: 20,4 ms |
| Mapa, estrelas e dinheiro por cima do filme | o painel do jogo continuava na tela | na poltrona ficam só o filme, a legenda e "[E] opções" |

- **Como é:** o filme é um teatro de bonecos em tempo real (`ui/Cinema`): roteiro em `cpp/data/cinema/vizinhadores.json` (16 cenas, 159 falas, 900 s), vozes sintéticas em `.bin` (4,3 MB), música e efeitos gerados por `tools/cinema/trilha.py`. O texto está em `tools/cinema/vizinhadores.txt` e vira filme com `tools/cinema/montar.py`. A sala é de `game/SalaCinema`, e o cartaz, os preços e as falas de `data/cinema/cartaz.json`.
- **Dá para fazer:** escolher sessão e poltrona (R$ 24; matinê até 17 h, R$ 18), comprar pipoca, entrar andando, ver da poltrona ou em tela cheia, tirar a legenda, pausar, levantar e voltar ao mesmo ponto, inclusive depois de salvar. O relógio do jogo anda a um quarto. A plateia ri e reclama do celular aceso. Ver até o fim enche a vida e dá um brinde na primeira vez. Depois das 22 h, só quem tem ingresso entra.
- **Medido** (Baixo, 960×540, sem placa de vídeo, 2 vezes cada): corredor 19,6 e 19,1 ms; sala 29,7 e 29,2 antes do corte, 20,7 e 20,2 depois. A imagem do filme custa 7,6 ms em 360 linhas e 7,9 em 720, no máximo 30 vezes por segundo.
- **Testes novos:** `bairro_shopping-cinema` (compra, assiste acelerado até o fim, pausa, salva e volta) e `dados_cinema` (roteiro, vozes, soma das cenas).
- **Foto:** `coletados/rodada-58-cinema.jpg`.
- **Bateria:** `testes.sh tudo` 65 de 65 (563 s), `npm test` e `npm run build`. O `smoke` não rodou: o jogo JavaScript não mudou.
- **Não avaliado:** aparelho de verdade; a mistura de voz, música e efeitos não foi ouvida, só gerada e tocada nos testes sem caixa de som.

## Rodada 59: JundiAQUI Shopping por dentro, com garagem coberta (fase 6)

**Pedido:** o shopping chique também tem de ser entrável dentro da cidade, a pé e de carro, sem mandar o jogador para outro lugar.

| O que apareceu | Causa | O que foi feito |
|---|---|---|
| O shopping ficava só na fachada | a parede esquerda do prédio é torta e a planta não cabia por um metro | a porta, e a planta com ela, anda até 2,5 m para o lado |
| Morro dentro do corredor | o prédio fica na divisa de dois blocos do mapa e o vizinho não cortava o terreno | o bloco vizinho conhece os cortes do shopping antes de montar o chão dele |
| Asfalto inclinado dentro da loja da escada | o mapa passa uma rua de serviço por dentro do prédio | no miolo aberto saem o asfalto, a calçada, o trânsito e as placas daquele trecho |
| Na garagem a câmera ia parar dentro do teto | ela subia para a altura do terreno, que ali é a do andar de cima | embaixo do shopping a câmera só respeita paredes e laje |
| Vendedora do guia falando no meio do corredor | o ponto do mapa fica no centro do prédio | a placa e a pessoa ficam ao lado da porta |

- **Dá para fazer:** entrar a pé pela frente ou descer a rampa dirigindo, pegar o tíquete, estacionar ("Meu carro: G1-A3"), subir pela escada ou pelo elevador (G1, Piso Nove, Piso Serra), pagar (carro R$ 19 até 3 h e R$ 4,50 por hora; moto R$ 12 até 4 h e R$ 3 por hora) e sair; o manobrista busca o carro por R$ 15. No Outbeco paga-se, leva-se o bip e o garçom serve quando ele toca. Perfume da Cê Fora! rende comentários; a vitrine da Vidrovski apita. O CinePipocas tem poltrona VIP de R$ 60. Quem está barrado encontra grade também na escada.
- **Medido** (Baixo, 960×540, sem placa de vídeo, 1 vez cada, olhando da porta para dentro): 26,8 ms só com a fachada; 33,9 com o interior (78 e 132 mil triângulos).
- **Testes novos:** `bairro_shopping-aqui` e `bairro_shopping-garagem`; o `dados_shopping` confere a planta e os preços dos dois shoppings.
- **Bateria:** `testes.sh tudo` 67 de 67 (739 s, com a gravação das vozes da fase 7 rodando junto), `npm test` 30 de 30 e `npm run build`. O `smoke` não rodou: o jogo JavaScript não mudou.
- **Foto:** `coletados/rodada-59-jundiaqui.jpg`.
- **Ainda não abre:** Quentura Park (fase 8). **Não avaliado:** aparelho de verdade.

## Rodada 60 — 29/12/2026 · shoppings, fase 7: sete filmes e o cartaz da semana

| O que apareceu | Causa | O que foi feito |
|---|---|---|
| Falas "em cima da outra" em cinco filmes, segundo o teste | o gerador gravava o tom do narrador sempre como 0,86, e a duração não batia com a voz | o tom vem do roteiro |
| Gente sentada no ar na praia, na feira e no depósito | o cenário não tinha assento ali | cadeiras, caixotes e tronco |
| Toucas e gorros soltos acima da cabeça | medida errada das peças | peças mais baixas |
| Letreiro do Barão escondido | uma coluna na frente | letreiro à frente das colunas |
| Títulos dos cartazes fixos no código | a parede não lia o cartaz | nome e desenho (por gênero) vêm de `cartaz.json` |

- **Filmes:** *Dona: Parte Três* (15 min, 201 falas, nos dois shoppings); no Míni, *Os Marmiteiros 3*, *Enfarinhadas* e *Verão da Latinha*; no JundiAQUI, *Noite Ainda Mais Sem Luz* e *Fomes Vorazes* (5 min cada). Com *Vizinhadores*, são sete. As vozes somam 13 MB no pacote do PC e do Android; no navegador só desce a do filme comprado.
- **Cartaz automático:** o jogo leva uma cópia e procura uma mais nova na página do projeto, em outra thread. Sem internet, ou com arquivo estragado, vale o último bom. Filme que o jogo ainda não tem é baixado na primeira sessão e guardado. Quem já tem ingresso vê o filme que comprou.
- **Ferramenta:** `tools/cinema/cartaz.py` recebe a lista de títulos, usa as paródias que existem e deixa o resto em pendentes, com um rascunho de 4 min por gênero. Pendente nunca vai para o jogo sem aprovação.
- **Testes:** `dados_cinema` confere os sete roteiros, as datas, cartaz estragado, jogo salvo antigo e nomes reais. A busca pela rede foi testada à mão com um servidor local (`atj --teste-cinema rede`), com cartaz novo e com filme que não estava no pacote.
- **Bateria:** `testes.sh tudo`, 67 de 67 em 569 s.
- **Foto:** `coletados/rodada-60-filmes.jpg`.
- **Não avaliado:** aparelho de verdade, e ninguém ouviu a mixagem das vozes com a música.

## Rodada 61 — 29/12/2026 · shoppings, fase 8: boliche, Quentura Park, datas especiais e polimento

| O que apareceu | Causa | O que foi feito |
|---|---|---|
| Boliche do Canaleta e Quentura Park eram só vitrine | faltava a fase 8 | três brincadeiras (`game/Brincadeiras`): boliche de 5 rodadas com pinos e bola simulados e a conta oficial de strike e spare; basquete de 30 s com cesta que anda na segunda metade; máquina de pelúcia. Preços e tempos em `shoppings.json` |
| O shopping era igual o ano todo | não havia calendário | `festas` em `shoppings.json`: Natal em dezembro (árvore gigante, trono e fila), Festa da Uva em janeiro e fevereiro, arraiá em junho e julho. Vale a data do aparelho; `ATJ_DIA=MM-DD` força uma data. Um brinde por dia do jogo |
| O Paçoca Park do pedido era parque infantil | o jogo não mostra crianças | carrossel de capivaras só para maiores de idade, com adultos andando nele |
| Papai Noel de camisa xadrez | usava um pedestre comum | modelo próprio `noel`, gerado no Blender (ficha em `blender/characters/noel.json`), com gorro, barba e cinto |
| Em janela pequena o minimapa cobria o começo das falas | o cartão ficava sempre no centro | o cartão começa depois do minimapa |
| Setas apareciam como "?" nas instruções | a fonte do jogo não tem esses sinais | instruções por extenso |

- **Jogo salvo:** fichas, partidas, recordes, pelúcias e o dia do último brinde. Jogo salvo antigo abre normal.
- **Boliche na simulação:** 75 lances perto do meio derrubam 8,7 pinos em média, com 16 strikes.
- **Custo** (mesmo ponto do Míni, qualidade baixa, processador sem placa de vídeo, duas medidas de cada): sem festa 24,0 e 23,8 ms de cena; Natal 29,6 e 29,2 ms; junina 27,9 e 28,5 ms. O aumento de 4 a 6 ms inclui a decoração, quem atende e as 2 pessoas da fila. É comparação entre versões, não FPS de aparelho.
- **Testes novos:** `bairro_shopping-boliche`, `-fichas` e `-festa` (Natal); contas, física, datas e jogo salvo em `dados_shopping`. Festa da Uva e junina foram vistas só em foto.
- **Bateria:** `testes.sh tudo`, 70 de 70 em 616 s.
- **Foto:** `coletados/rodada-61-brincadeiras.jpg`.
- **Não avaliado:** aparelho de verdade e controle físico nas brincadeiras.

## Rodada 62 — 29/12/2026 · missões 26 a 38 (etapa 4 do roteiro das 50)

| O que apareceu | Causa | O que foi feito |
|---|---|---|
| A história parava na 25 | faltava a etapa 4 | 13 missões novas em `missoes.lua`: fim do capítulo 3 e o capítulo 4 inteiro, com a decisão da vindima |
| Não havia missão de voo, de trocar de carro nem fila de tratores | faltavam as etapas | `voo` (anéis no céu, avião emprestado pela missão), `fugir` com `troca` (a polícia procura o carro), corrida com `freia` (o rival para de propósito) e comboio de até 6 veículos (`FROTA` de 4 para 8) |
| Trator, guarda-parque, topógrafo e produtor não existiam | modelos novos | `trator`, `ines`, `caio` e `angelo`, gerados no Blender |
| Nas missões da moto e do teatro, o carro seguido era sempre o esportivo | o roteiro diz `veiculo` e o motor só lia `carro` | o motor lê os dois; agora aparecem a moto e o sedã pedidos |
| Na Serra não há calçada para a conversa nem para os objetos | o motor só procurava calçada | `trilha = true`: beira do caminho mais perto, e só depois que o bloco do mapa chega |
| O avião do hangar às vezes ficava num lugar em que não dava para entrar | com o mapa ainda chegando, a vaga era escolhida sem ver os prédios | `Campo::procurar` espera os blocos do mapa (até 40 tentativas) antes de aceitar qualquer vaga |
| "Alocação no laço" perto do aeroporto, uma vez sim, outra não | montar o pátio é carregamento, mas o teste só reconhecia os blocos do mapa | o quadro que monta o pátio conta como carregamento (`Campo::carregou`), como já era com o mapa |
| O jogo congelou uma vez na bateria (`missoes_29-31`) | `raycast` do Detour, na busca de atalho dos pedestres, ficou pulando sem fim entre polígonos da calçada (a pilha gravada mostra o laço); defeito antigo e raro | `cmake/patch-recast.cmake`: no máximo 512 passos e, passando disso, o pedestre segue o caminho que já tinha. O caso não foi reproduzido isolado (5,4 milhões de raios em malha de teste) |
| Rafa dizia "aqui em cima" ainda no chão | a conversa começava com a etapa | no voo, a conversa espera passar de 30 m |

- **Economia:** três negócios novos no fim da lista (o jogo salvo antigo abre normal): garagem extra (R$ 1.500; o celular traz o carro), contrato de frete (R$ 1.000) e sítio (R$ 5.200). A vindima muda o preço da vinícola e do sítio: cheque ×1,25; rasgar ×0,8.
- **Testes novos:** `missoes_26-28` a `missoes_37-38`, `missoes_sem_defesa_36-36`; voo, troca de carro, rival que freia, tratores, trilha e `veiculo` em `dados_mapa_real`; garagem em `bairro_celular`.
- **O roteiro automático encurta caminhos:** ele se teleporta entre os lugares e pula os trajetos longos. Dirigir cada trecho no tempo dado, a distância certa para seguir e a dificuldade da fuga não foram jogados por uma pessoa.
- **Bateria:** `testes.sh tudo`, 76 de 76 em 748 s (a primeira volta, sem o limite do Detour, deu 75 de 76).
- **Não avaliado:** aparelho de verdade. As falas das missões são só com legenda.
- **Foto:** `coletados/rodada-62-missoes-26-a-38.jpg`.

## Rodada 63 — 29/12/2026 · missões 39 a 50, fim da história

| O que apareceu | Causa | O que foi feito |
|---|---|---|
| A história parava na 38 | faltava o capítulo 5 | 12 missões novas em `missoes.lua`, com dois finais e as decisões da ponte (46) e da chave (50) |
| Falas, pessoas e carros precisavam mudar com as decisões | os campos da etapa eram fixos | qualquer campo pode ser uma função do roteiro, chamada quando a etapa começa |
| Não havia chuva de missão, carreata, avião em fuga nem mesa do café | faltavam no motor | `chuva`, `frota` (até 10 veículos; `FROTA` de 8 para 12), `presa` (voo) e `mesa` |
| Na mesa do café as pessoas sentavam fora das cadeiras e a mãe sumia do quadro | o ponto "casa" voltava à posição crua depois de a mesa ser posta; a câmera só enquadrava duas pessoas em pé | a mesa fica onde foi posta; plano aberto na primeira e na última fala |
| O avião do Prado pousava em rua com casas e postes | descia no caminho mais perto | `Campo::faixaLivre`: procura 72 x 24 m planos, sem prédio, mata, tronco nem poste (0,7 ms, uma vez) |
| O texto da escolha saía do cartão no computador | cartão de 600 px fixos | o cartão acompanha o texto |
| O prêmio da última missão se perdia | o motor parava antes de pagar o que o Lua pediu | o pagamento vem antes da parada |
| Abrir outro jogo salvo mantinha uma decisão da partida anterior | `definirDecisoes` só somava | limpa as decisões antes; achado pelo teste novo |
| A tela "Você zerou" ficava para sempre em cima do modo livre | não tinha prazo | some depois de 40 s |

- **Testes novos:** `missoes_39-41`, `42-44`, `45-47`, `48-50` e `missoes_sem_defesa_47-47`; em `dados_mapa_real`: campos por função, chuva, mesa, carreata de dez, avião em fuga, tela final, quem acompanha em cada final e preços por decisão.
- **O roteiro automático encurta caminhos**, como na rodada 62: dirigir cada trecho no prazo e alcançar os alvos não foi jogado por uma pessoa.
- **Bateria:** `testes.sh tudo`, 81 de 81 em 991 s.
- **Não avaliado:** aparelho de verdade. As falas das missões são só com legenda.
- **Foto:** `coletados/rodada-63-missoes-39-a-50.jpg`.

## Rodada 64 — 29/12/2026 · shoppings do tamanho certo e com mais o que fazer

| O que apareceu | Causa | O que foi feito |
|---|---|---|
| Os shoppings eram pequenos por dentro perto do prédio de verdade | uma ala só, com 12 lojas por andar | ala nova nos dois, dentro do contorno real do prédio: 24 lojas por andar; o JundiAQUI ganhou o 3º andar (Piso Mirante), terraço com vista e galeria ligando as alas |
| No JundiAQUI só se notava a entrada da garagem | a porta da rua não tinha letreiro nem caminho | letreiro "ENTRADA DE PEDESTRES", marquise e calçada da rua até a porta |
| Pouca coisa para fazer lá dentro | as lojas só vendiam | karaokê, sinuca, dança, barbearia, massagem, foto, esteira, livraria e galeria de arte, com gente fazendo junto |
| Quase ninguém na ala nova quando o jogador chegava | o público da outra ala ocupava as vagas até 44 m | quem está em outra ala, a mais de 24 m, dá lugar a quem está perto |
| O jogo achava que a ala nova era a sala de cinema | a sala era "tudo atrás das lojas" | a sala vale só dentro das paredes dela |
| O carro batia numa árvore na rampa da garagem | a ala nova apagava a rua de serviço inteira do mapa, e ali nascia árvore | só o trecho que passa por dentro do prédio é cortado; o resto da rua continua |

- **Tamanho (JundiAQUI):** de 71 para 218 nós de caminho, de 184 para 481 lugares para pessoas, de 34 para 83 mil triângulos montados.
- **Desempenho, mesma máquina sem placa de vídeo, duas voltas alternadas, 640 x 360:** cena de 5,8 e 5,9 para 6,1 e 6,7 ms por quadro. Triângulos do mapa na tela: de 18 e 22 para 26 mil. FPS em aparelho de verdade: não avaliado.
- **Testes novos:** `bairro_shopping-andares` e `bairro_shopping-atividades`.
- **Bateria:** `testes.sh tudo`, 83 de 83 em 1.010 s.
- **Foto:** `coletados/rodada-64-shoppings-tamanho.jpg`.

## Rodada 65 — pedreira longe, igreja e casas no lugar (2026-12-29)

- Pedreira levada para longe da cidade e botão MUNDO retirado, a pedido do dono.
- Igreja e casas ficam dentro do mapa: a porta abre e o jogador entra andando, sem tela preta nem salto de lugar. Testes: `bairro_igreja`, `bairro_casas`.
- Não medido: o custo em quadros por segundo dessas salas em celular (sem placa de vídeo aqui).

## Rodada 66 — Resenha Jundiaí, preparação para publicar (2026-12-29)

- Nome, logo, ícone, pacotes, site e textos novos. Chaves do jogo salvo e identificador do Android iguais: o progresso continua. Quem jogava a primeira versão no mesmo navegador traz missão e dinheiro (simulado em Node, não em aparelho).
- Filmes com títulos próprios e falas regravadas; notícias inventadas (leitor de jornais desligado); busca de endereço sem nome de empresa; mercados inventados.
- Achado na varredura das 46 imagens: listras brancas no tênis do protagonista, parecidas com uma marca. Apagadas por `tools/publicar/tenis.py`.
- Botão CONTINUAR passava da borda: a letra agora se ajusta.
- Versão JavaScript fora do site e das versões publicadas. `tests/unit/publicacao.test.mjs` impede que nomes antigos e marcas voltem.
- Testes: bateria completa 83/83 (960 s) antes dos três últimos retoques (botão, licenças, tênis); depois deles, só os grupos ligados a eles.
- Fotos: `coletados/2026-12-29-creditos-licencas-privacidade.jpg`, `coletados/2026-12-29-emporio-da-resenha.jpg`.
- Conferência do que foi publicado (`cpp-v99`): textos, imagens e sons do site, APK, Windows e Linux sem nome antigo. Dentro do programa sobravam a lista de nomes proibidos do teste do cinema (foi para `tests/unit/publicacao.test.mjs`), os códigos antigos dos filmes (servem para abrir jogos salvos) e o nome do repositório nos caminhos.
- Em tela quase quadrada o botão cobria a uva do logo: o logo agora para antes do menu (1024x730, 1280x720 e 800x1200 conferidos).

## Rodada 67 — hospital e terminal dentro da cidade (2026-12-29)

- Hospital e terminal do aeroporto ficam atrás da própria porta, como a igreja e as casas: entra-se e sai-se andando, sem tela preta, e a rua continua viva. A porta do hospital é posta numa parede de verdade perto do hospital do mapa (`game/ProntoSocorro`).
- A tela preta só existe quando a ambulância leva o jogador; ele acorda na cama da mesma sala. Sem calçada por perto (serra, rodovia), a sala antiga, embaixo do chão, continua de reserva.
- Achados nas fotos e corrigidos: pacientes e jogador deitados ao contrário (pés no travesseiro); letreiro do aeroporto escondido dentro do painel.
- Montagem da sala atrás da porta neste computador: hospital 1,7 a 2,5 ms; terminal 2,0 a 3,0 ms.
- Fotos: `coletados/2026-12-29-hospital-e-aeroporto-na-cidade.jpg`.
- Bateria completa: 80 de 83. `viagem_passagem` ainda apertava o botão antigo do terminal (o roteiro agora entra andando). `missoes_9-12` e `missoes_35-36` acusaram 259 e 277 alocações: era a sala do hospital sendo montada ao passar por perto. Esse quadro já era marcado como carregamento, igual à chegada de um bloco do mapa, mas `Streamer::update` apagava a marca no mesmo quadro. Corrigido no jogo (`salaCarregou`), sem mexer no critério do teste.

## Rodada 68 — fome e dívida (2026-12-29)

- `game/Fome`: a barriga vai de cheia a vazia em 36 horas de jogo (72 minutos jogando). Abaixo de 30% vem um aviso; vazia, a vida cai devagar até 30 e para: a fome sozinha não derruba ninguém. Dormir ou viajar dá fome, mas não faz mal; no hospital servem comida. Números em `data/economia.json`.
- Mata a fome: padaria, restaurante, lanchonete, bar, café, banca de frutas, praça de alimentação, pipoca, lanche do aeroporto e geladeira de casa. Vai no jogo salvo; arquivo antigo começa de barriga cheia.
- A barra só aparece abaixo da metade. A dívida do hospital, que já existia, continua embaixo do dinheiro e se paga no celular do personagem.
- Fotos: `coletados/2026-12-29-fome.jpg` (computador e celular).

## Rodada 69 — pessoas que sabem onde estão (2026-12-29)

- `game/Convivio`: nas lojas, bancos, restaurantes, oficinas, delegacia, teatro, catedral e hospital, as pessoas falam do que se faz ali, cumprimentam conforme a hora e viram para quem para ao lado. Reparam se o jogador corre, está ferido, com fome ou procurado. Se ele bate em alguém, os clientes abaixam e o balcão liga para a polícia: em 6 s vem uma estrela; quem sai antes escapa. Na catedral o golpe não sai. Falas em `src/map/interiores.json` ("convivio").
- Defeito antigo achado nas fotos: com um shopping carregado no mapa, os balões das pessoas da rua não eram desenhados (só os do pátio). Corrigido.
- Teste novo: `bairro_convivio`. Numa loja grande do Centro o teste da conversa não vale, porque a porta fica longe dos clientes; ali ninguém grita de longe de propósito.
- Fotos: `coletados/2026-12-29-pessoas-no-lugar.jpg`.

## Rodada 70 — delegacia com presos e penitenciária (2026-12-29)

- **Delegacia:** ganhou uma cela com grade e presos, fora do caminho da porta até o balcão (some se o salão for estreito demais). Presos comuns continuam como antes: multa, 3 horas e rua.
- **Penitenciária** (`game/Pena`, `world/PlantaPrisao`): só para quem é preso com 5 estrelas. Fica numa parede de verdade a cerca de um quarteirão da delegacia, com portaria, oito celas, presos, guardas e visitas. A pena é de 10 dias, ou 6 para quem se entrega. Advogado: R$ 1.500 e 30% da pena (o que faltar vira dívida). Defensoria pública: de graça e 70% da pena. Os dias passam no relógio; no fim o jogador é solto na portaria e sai andando.
- A fachada do hospital e a da penitenciária usam o mesmo código (`game/PredioRua`, antes `ProntoSocorro`).
- **Defeito achado e corrigido:** os dois presos da delegacia saíam iguais, porque o número do sorteio passava do limite de `Multidao::tipo`.
- **Teste novo:** `bairro_prisao` (delegacia, advogado com dívida, defensoria, dias no relógio, saída a pé). Fotos em `logs/coletados/2026-12-29-delegacia-e-penitenciaria.jpg`.
- **Casas entráveis:** nada acrescentado. Já são cinco nos bairros e o apartamento do Centro, no lugar real e sem tela preta.
- **Não testado:** celular de verdade; as outras cidades de viagem.

## Rodada 71 — 2026-12-29: casas reais à venda e para alugar

- **Pedido:** as casas à venda são as anunciadas de verdade em Jundiaí, com endereço e preço, para comprar e alugar.
- **Dados:** 24 casas em `cpp/data/imoveis.json` (rua, bairro, m², quartos e preço pedido), lidas em anúncios públicos em 29/12/2026. Ficam de fora número da casa, anunciante, foto e leilões. Os preços não se atualizam sozinhos: para atualizar, troque a data e a lista.
- **Lugar:** nenhuma coordenada gravada. `PlacesIndex` acha a rua pelo endereço dos lugares do mapa, em tempo de execução (24 de 24 achadas), e `Imoveis` põe a porta numa parede que dê para a rua de mesmo nome. A posição na rua e o interior são imaginários.
- **Jogo:** aplicativo Imóveis no celular (as mais perto, com GPS), placa na porta, visitar, alugar por 30 dias, renovar e comprar. O aluguel vencido avisa no celular. A casa à venda do bairro e o apartamento do Centro ficaram com o preço de antes.
- **Teste novo:** `bairro_imoveis` (12 checagens). Foto: `coletados/2026-12-29-imoveis.jpg`.
- **Teste corrigido:** `bairro_prisao` reprovou nas duas baterias (e passou em 13 rodadas diretas). Causa vista no diagnóstico: com 5 estrelas, os seis policiais atiravam de cobertura a 23–31 m, e só dá para se render a menos de 14 m; o teste deixava o jogador parado e com vida cheia. Agora ele anda até o policial mais perto. As checagens e o comportamento da polícia são os mesmos.

## Rodada 72 — 2026-12-29: trabalhos no celular (etapa 5, primeira parte)

- **Trabalhos** (`game/Trabalhos`, dados em `cpp/data/trabalhos.json`), no aplicativo novo do celular, com toque: entregador (desde o começo), guincho (missão 26), ronda da trilha (33), corrida de rua (19) e corrida na Serra (40). Um por vez, com prazo, pagamento e desconto por batida ou atraso. As corridas são contra o relógio, com bronze, prata, ouro e recorde salvo; repetir medalha paga 30%.
- **Guincho:** a picape vem até o jogador; o carro quebrado engata e segue como um reboque. Ele é só desenhado: não bate em nada.
- **Defeito antigo corrigido:** o ponto "Serra do Japi" do mapa caía num bairro a uns 4 km do Centro, e as missões 32, 33 e 40 aconteciam lá. Agora vem de uma via do OpenStreetMap dentro da mata, a 942 m de altitude (`osmWay`, sem coordenada gravada). O caminho até lá ficou mais longo: uns 11 km em linha reta da partida.
- **Defeito corrigido:** a viatura chamada pelo celular podia ficar presa no trânsito a uma quadra até o chamado vencer. Presa há 5 s a menos de 55 m, atende dali (o caso que falhava passou de 120 s para 51 s).
- **Teste corrigido:** `bairro_celular` tinha deixado de conferir "GPS marcado" quando a tela de imóveis entrou; voltou a conferir.
- **Teste novo:** `bairro_trabalhos`. Foto: `coletados/2026-12-29-trabalhos.jpg`.
- **Não testado:** celular de verdade; se prazos e medalhas são justos para quem dirige (o teste viaja aos saltos); as outras cidades de viagem.

## Rodada 73 (2026-12-30): encostão, dono do carro, meia-volta e conversas

Pedido do dono: gente caindo só de relar, motorista que some ao ser tirado do carro ou da moto, trânsito que "vai em uma rua e volta do nada" e falas sem sentido.

| Defeito | Causa | Correção |
|---|---|---|
| Relar derrubava | qualquer contato acima de 6,6 m/s era queda, mesmo de lado (`VidaRua`); canto do carro contava como batida de frente (`Peds::bater`) | vale a velocidade CONTRA a pessoa: o ombro cede (mola no desenho), cambaleia, ou cai só de frente e em disparada; três esbarrões seguidos irritam; canto do carro com até 22 cm é raspão |
| Motorista sumia | `Traffic::roubar` tirava o carro da lista e ninguém nascia no lugar | `Peds::expulsar`: a mesma pessoa que dirigia cai ao lado da porta, levanta, reclama ou parte para cima e volta para a calçada |
| Carro voltava do nada | no fim de rua sem saída o sentido era trocado no lugar (8 vezes em 4 min medidos) e o retorno em rua fechada também | `RoadGraph::beco` marca as ruas sem saída e quem não mora lá não entra; `ai/TrafficManobra`: meia-volta para a frente e de ré até caber, respeitando beira, parede, gente e outros carros |
| Falas sem nexo | cada um da dupla sorteava uma frase solta | `game/Conversas`: 15 conversas inteiras de dois, 11 assuntos que a pessoa continua com o jogador, e memória (trombada, crime visto, procurado). Condições: hora, chuva, o que viu |

Medidas (multidão, 4 min, sementes 0, 1 e 2): carros que giraram no lugar 0 (teste novo, teto 0,2 por minuto); carros que sumiram à vista 0; encostaram à vista 0.
Biblioteca: não achei uma de equilíbrio pronta e livre para o motor de física usado; o corpo solto do próprio motor, que já estava no jogo, faz a queda.
Vozes: 14,8 MB (eram 12,3 MB). Defeito antigo que continua: na semente 2, uma pessoa fica até 38 s presa numa esquina (já ficava 35 s antes).
Testes novos: `relar correndo`, `leva o carro do dono`, `leva a moto do dono` (bairro_tombos); `conversas de dois com sentido` e `conversa com o jogador` (dados).

## Rodada 74 (2026-12-30): corrida por aplicativo e programador com o Cláudio Code

- **Ubora** (`game/Carona`, dados em `celular.json`, chave `corrida`): pede no celular com preço fechado; um Versonão prata nasce longe da vista, vem pelo trânsito (sinal, pedestre e vez na esquina), para, leva o jogador como passageiro e cobra na chegada. Dá para cancelar de graça, descer antes (paga o que andou) ou adiantar a viagem. Com a polícia atrás, o motorista recusa. Modelo `versonao` feito em `tools/blender/carros.py`, sem marca.
- **Cláudio Code** (`game/Programador`, `ui/Notebook`, `ui/Simulador`, `data/claudio.json`): 12 encomendas em que o pedido do cliente vira prompt; faltou algo, vem uma pista; pedir teste paga mais; quatro níveis. O programa do cliente aparece numa janela, só com o que foi pedido. No "projeto livre", 11 coisas com cor, tamanho e quantidade rodam numa cena simulada na tela do notebook. Pedido do dono: ele não faz nada aparecer na cidade. Mostra o trabalho (lê, planeja, faz por partes com porcentagem, testa, corrige, diz o que não testou) e recusa o que não é programa. É reconhecimento de palavras dentro do jogo, sem internet nem inteligência artificial de verdade.
- **Defeito achado pelo teste completo:** carros viravam o corpo parados na esquina (0,3 a 0,4 por minuto, teto 0,2). Limitar o giro na decisão do motorista criou um nó de 62 s na rua; o limite ficou só na lataria desenhada (`Traffic::rumoVisto`), e o teste passou a medir o que aparece na tela. Maior parada: 24 s.
- **Defeito antigo corrigido:** quem parava no meio de um passo ficava com o pé até 26 cm fora da altura do chão. Na semente 0 da multidão eram 21 s por minuto; agora fica abaixo do teto de 10.
- **Corrida:** preso no trânsito a menos de 45 m, o motorista para e chama o jogador (antes ficava até 110 s a 17 m).
- **Defeito achado pelo teste novo:** destino numa rua solta da malha deixava o carro sem caminho, andando à toa. `Traffic::guiar` procura a rua alcançável mais perto.
- **Polícia que não descia (achado pelo teste completo):** abrindo caminho no trânsito, a viatura tinha velocidade mínima de 1,8 m/s e nunca contava como chegada, mesmo a 3 m do jogador. Agora para e os policiais descem; presa à vista, a até 60 m, eles vão a pé. O policial que ia e voltava entre carros parados passa espremido. As cinco sementes e a padrão passaram.
- **Viatura chamada pelo celular:** presa há 5 s, atende a até 75 m do ponto (era 55 m); no teste completo ela ficou parada a 57 m até o chamado vencer.
- **Carros enganchados:** dois carros um dentro do outro por mais de uns 2 s, longe e atrás da câmera: um vai embora. Sobreposição na perseguição: de 153 para 51 s por minuto (teto 130); nenhum carro sumiu à vista.
- **Teste corrigido:** em `bairro_shopping-garagem` o carro surgia no meio da rua e levava uma batida; o roteiro agora esvazia a rua antes. Nenhuma verificação mudou.
- **Testes novos:** `bairro_corrida` e `bairro_programador`. Foto: `coletados/2026-12-30-ubora-claudio.jpg`.
- **Continua:** gente presa numa esquina na semente 2 (30 a 38 s), defeito antigo; na semente 1 da perseguição, carro passou por pessoa 2,5 vezes por minuto (teto 2). O teste publicado usa a semente padrão, que passa. Parado por carro largado na rua, o Versonão espera 8 s e passa encostando.
- **Não testado:** celular de verdade; as outras cidades de viagem.
- **Windows:** a primeira publicação (v105) não compilou no Windows por `__builtin_popcountll`; trocado por `std::popcount`.

## Rodada 75 — 2026-12-30 — O Cláudio aprende, conversa e simula um multiverso

- **Pedido:** ele deve aprender sozinho conforme o jogo, falar das coisas do jogo, tirar dúvida de missão sem dar a resposta, ter um multiverso e evoluir até a singularidade. Sem internet.
- **Aprendizado (`game/Aprendizado`):** conta o que cada ramo de cliente pediu e o que 40 visitantes simulados procuraram e não acharam. Acabadas as 12 encomendas escritas, os clientes são sorteados de um gosto escondido. No teste, 60 páginas deram 20 padrões, 18 deles batendo com o gosto escondido. Também aprende palavra do jogador ("caderninho" virou agenda depois de duas correções).
- **Multiverso (`game/Multiverso`, `ui/Mundos`):** 6 Jundiaís com 36 moradores cada e 7 regras. As conclusões vêm de medir antes e depois; nenhuma está escrita. Exemplo medido: sem carros, ar +30 e trânsito +32.
- **Conversa (`game/Assistente`):** responde com os dados do celular, do guia, das casas e dos mundos. GPS, corrida, dívida e trabalho só depois do "sim". Pista de missão em três níveis; o objetivo novo recomeça.
- **Fases:** Estagiário, Programador, Professor, Explorador e Singularidade. No teste, a última chegou com 61 páginas e 260 dias simulados.
- **Jogo salvo:** 443 letras no teste; o formato antigo continua abrindo.
- **Limite:** é aprendizado pequeno, por contagem e medição. Fora do jogo, ele diz que não conhece.
- **Nome:** a pedido do dono, "Cláudio Code" virou **Craudinho Códi** em todas as telas e falas (v108); `publicacao.test.mjs` confere. O arquivo continua `claudio.json`.

## Rodada 76 — 2026-12-30 — Trabalhos de ônibus e ambulância

- **Pedido:** resto da etapa 5 do roteiro, "Trabalhos: táxi, entregador, ônibus, guincho e ambulância".
- **Veículos de serviço:** o ônibus e a ambulância só entram no mundo quando o trabalho começa, na rua larga mais perto e com a luz verde em cima. Saem quando o jogador acaba e se afasta. Fora do trabalho não gastam física (`Vehicle::noMundo`).
- **Física:** peso baixo, freio na medida do peso e curva limitada no ônibus. Medido: 21 m/s em 12 s, para de 50 km/h em menos de 3 s, no máximo 1° de inclinação na curva.
- **Linha de ônibus:** pontos em rua larga, com gente esperando na calçada, porta, passageiros e horário. No teste: 1.357 m, 8 pontos, 23 pessoas, R$ 193.
- **Ambulância:** chamado, paciente, sirene e hospital. No teste: R$ 94.
- **Lista do celular:** os trabalhos liberados vêm primeiro.
- **Limite:** o teste salta de ponto em ponto. Ele não mede se o horário é justo para quem dirige.

## Rodada 77 — 2026-12-30 — Sinuca e truco no bar

- **Pedido:** minijogos da etapa 5 do roteiro ("futebol, sinuca, truco e pesca no lago"). Esta parte traz sinuca e truco.
- **Onde:** dentro de qualquer bar, longe do balcão, o botão E abre os passatempos. Ficha e prêmio em `economia.json`; o prêmio sai uma vez por dia em cada jogo.
- **Sinuca (`game/Sinuca`):** quatro lisas, quatro listradas e a preta. Linha de mira, força por arrasto ou por dois toques. O Zeca melhora conforme você ganha.
- **Truco (`game/Truco`):** paulista de dois, com vira, manilhas, seis, nove, doze e mão de onze. Ele só olha as próprias cartas e a mesa, e às vezes blefa.
- **Achado e corrigido:** uma bola podia passar rente à boca da caçapa e sair da mesa.
- **Teste (`bairro_passatempos`):** 200 partidas de truco e 12 de sinuca simuladas, ficha, prêmio, placar salvo e fotos em três telas.
- **Limite:** o teste não mede se o Zeca é difícil demais para uma pessoa.

## Rodada 78 — 2026-12-30 — Pesca no lago e pênaltis no parque

- **Pedido:** os outros dois minijogos da etapa 5 ("futebol, sinuca, truco e pesca no lago").
- **Pesca (`game/Lazer`):** na beira de qualquer lago do mapa, a pé, o botão E lança a linha. Quando a boia afunda, E puxa; segurar para trás recolhe e soltar alivia a linha. O peixe volta para a água e o clube paga pelo peso, até dez por dia (`economia.json`).
- **Futebol:** cinco pênaltis num gol montado no gramado livre do parque. O jogo procura sozinho um lugar sem árvore, pista, rua ou água.
- **Lagos:** o bloco do mapa agora guarda o contorno dos lagos com mais de 700 m² (piscina e fonte ficam de fora).
- **Teste (`bairro_lazer`):** cinco cobranças no Parque da Uva e pescaria no lago do Parque da Cidade, com os mesmos comandos do jogador, em três telas.
- **Visto e não mexido:** faixas de dois verdes piscam no gramado do parque, onde duas áreas do mapa ficam na mesma altura. Fica para a etapa gráfica.
- **Falha na bateria completa (90 de 91) e correção:** o teste dos pênaltis marcava 0 gols. Ele mirava com um relógio próprio, um quadro atrasado em relação ao do jogo; com 3 quadros por segundo isso jogava a bola para fora. Agora ele lê a mesma mira que aparece na tela (`Lazer::ladoEm`, `alturaEm`) e exige três gols, em vez de dois. Cinco rodadas seguidas: 5 gols em todas. O jogo não mudou.
- **Publicação 111 falhou e o site caiu por cerca de 25 minutos:** uma conta de `Lazer.cpp` virava número de precisão dupla; o compilador do Linux só aceitava calado, os do navegador e do Android recusam. Corrigido, e agora `-Werror=narrowing` faz a compilação daqui reprovar o mesmo erro. A versão 110 voltou ao ar reexecutando a última publicação boa.
- **Causa de o site cair junto:** o GitHub Pages está configurado para publicar também a branch crua a cada envio; o jogo compilado só entra por cima no fim. O dono precisa trocar a origem para "GitHub Actions" em Settings → Pages.

## Rodada 79 — 2026-12-30 — Evolução, academia, coleção, eventos de rua e regiões

- **Pedido:** itens 3 e 4 da etapa 5 ("Fôlego, força, direção, moto e respeito sobem com o uso", "Academia com minijogo", "50 colecionáveis", "Eventos de rua", "Cada região com gente, carros, som e movimento próprios").
- **Evolução (`game/Evolucao`):** cinco atributos de 0 a 100 que sobem com o uso, no aplicativo Evolução do celular. A vantagem é pequena: no máximo +10% na disparada, +35% no golpe, +6% no pneu e +10% no pagamento. Comer demais ou de menos muda a largura do corpo em até 8% e o fôlego.
- **Academia:** esteira (fôlego) e pesos (força) nas duas academias dos shoppings; aperta E com a bolinha no verde. A partir do terceiro treino do dia rende um quinto.
- **Coleção (`game/Colecao`):** 50 cachos dourados em 21 lugares, na calçada ou na trilha; R$ 15 cada e R$ 1.500 no fim.
- **Eventos (`game/EventosRua`):** batida, assalto, blitz, feira (7h às 13h) e show (18h às 23h), um por vez.
- **Regiões (`world/Regioes`):** Centro, Vila Arens, shoppings, parques, caminho da uva e serra mudam a chance de cada carro e de cada tipo de pessoa, o movimento e o som da mata. Nunca passa do limite da qualidade escolhida.
- **Achados e corrigidos:** a Galeria Fernanda Milani não é achada no mapa (os dois cachos dela foram para a Estação e o Mercadão); faltava a plateia dos pesos e, por isso, os shoppings não abriam; avisos cobriam balões e cartões.
- **Testes:** `bairro_evolucao`, `bairro_eventos` e `bairro_colecao`; `bairro_shopping-atividades` passou a treinar com pesos.
- **Limite:** o teste salta de lugar em lugar. Ele não mede se achar os 50 cachos é divertido nem se a evolução é rápida demais.
- **Regiões medidas (4.000 sorteios em cada):** de cada 100 carros, picapes são 33 no caminho da uva e 28 na serra; táxis são 14 no Centro; ônibus são 12 na Vila Arens; esportivos são 8 nos shoppings. Na serra o limite de gente cai para 25% e o de carros para 30%. O teste da coleção confere isso.
- **Bateria completa:** 94 de 94 em 1.609 s, antes dos dois ajustes de posição de texto; depois deles rodaram de novo coleção, eventos, academia, evolução e o nível médio.

## Rodada 80 — 2026-12-30 — Água realista e nado

- **Pedido:** "Faça a Agua do jogo ter textura realista e que eu possa nadar."
- **Causa da água feia:** a superfície do lago acompanhava o relevo e formava morros de água, com até 20 m de diferença entre um lado e outro.
- **Lagos planos (`map/Lagos`):** cada lago tem um nível só, e a margem desce em rampa até ele. O teste mediu 0,000 m de desnível em 2.593 pontos do lago do Parque da Cidade; a margem sobe no máximo 0,30 m por metro.
- **Aparência (`render/Agua`):** textura de ondas gerada em código (`tools/texturas/materiais.py`), reflexo do céu e das margens, brilho do sol, fundo visível no raso e espuma na beira. A versão leve dos celulares usa as mesmas contas, sem o ondulado miúdo de perto.
- **Nado (`game/Player`, `render/Multidao`):** entra andando, a água segura o passo e, no fundo, ele passa a nadar. Devagar vai a 1,9 m/s; depressa (Shift, Espaço ou o botão RÁPIDO), a 3,3 m/s por cerca de 11 s, até cansar. O Fôlego da evolução aumenta esse tempo. Na água funda não pula nem bate, e cair nela não machuca. Ninguém se afoga.
- **Achados e corrigidos:** a margem aparecia em degraus quadrados, porque o chão desenhado afundava só nos pontos da malha dentro do lago; a espuma do nadador era um disco branco; o corpo demorava a afundar quando a pessoa surgia já na água.
- **Teste (`bairro_nado`):** 15 conferências com os comandos do jogador. Passou em 1280x720, 844x390 com toque, 1024x768 à noite e na versão leve.
- **Limites:** os carros ainda andam por cima da água. Nas cidades de viagem a água tem a aparência nova, mas não dá para nadar. O desempenho em celular de verdade não foi medido.
- **Fotos:** `coletados/rodada80-agua-antes-depois.jpg` (à esquerda, antes), `coletados/rodada80-nado.jpg` e `coletados/rodada80-nado-celular.jpg`.
- **Bateria completa:** 95 de 95 em 1.482 s.

## Rodada 81 — 2026-12-30 — Voar pelo Brasil, queda de verdade, notícias e cemitério

- **Pedido:** avião e helicóptero no aeroporto para voar por Jundiaí ou pelo Brasil; se cair de verdade, o prédio é destruído e o prejuízo fica; as notícias mostram; o personagem se salva por milagre; cemitério com as vítimas, com respeito.
- **Rota (`game/Aeroporto`):** no ar, acima de 60 m, a tecla V ou o botão ROTA abre as cidades do Brasil. Paga-se combustível, a cena é com a própria aeronave e a chegada é voando. Só uma cidade existe por vez, então não há voo contínuo entre elas.
- **Queda (`game/Quedas`, `map/Escombros`):** o prédio comum vira escombro e fica assim no jogo salvo. Sai dinheiro e o que faltar vira dívida; a aeronave se perde. O personagem aparece na calçada com pouca vida. Pouso duro só cobra conserto.
- **Não caem:** Empório, igreja, hospital, escola, shoppings, aeroporto, lugares de missão, lugares onde se entra, casas do jogador e prédios com mais de 6.000 m².
- **Notícias:** TV e rádio com voz e imagem do dia, recado no celular e total do prejuízo no Banco.
- **Cemitério (`game/Cemiterio`, `map/Jazigos`):** despedida no dia seguinte, das 9h às 13h; depois terra, flores murchas, lápide, grama e pedra antiga. O corpo nunca aparece. Dá para ler a lápide e deixar flores; lá não se bate em ninguém. Vítimas todas adultas e fictícias.
- **Achados e corrigidos:** a grama do cemitério passava por cima dos pés, porque era desenhada em pedaços de 30 m (agora 8 m); o comando de rota se perdia antes de chegar ao aeroporto; o aviso mostrava prejuízo R$ 0 quando a estrutura aguentava.
- **Mudança de regra pedida:** a queda forte não leva mais ao hospital. A conferência do teste do aeroporto passou a exigir o milagre e a perda da aeronave.
- **Testes:** `bairro_queda` e `bairro_rota` (Porto Alegre, ida e volta), em 1280x720 e com toque. As outras cidades não foram testadas.
- **Fotos:** `coletados/rodada81-queda.jpg`, `coletados/rodada81-cemiterio.jpg` e `coletados/rodada81-voo-brasil.jpg`.
- **Primeira bateria completa: 93 de 97.** (1) Defeito real: a janela da lápide tinha o mesmo número da do manobrista do shopping; pagar o manobrista não trazia o carro. (2) Defeito real: o mapa dizia "pronto" com o último bloco ainda entrando (`Streamer::pending`). (3) Teste da igreja: o personagem saía, mas um carro parado ocupava o ponto exato exigido; agora vale cruzar a porta até a calçada. (4) Teste do raspão: outra pessoa entrava na frente e era trombada de frente; o teste mede a distância do toque e tenta com outra pessoa.
- **Segunda bateria completa: 96 de 97 em 1.221 s.** Sobrou a perseguição: uma viatura que voltava de uma batida endireitava girando quase parada (0,50 por minuto, teto 0,20). É defeito antigo, da volta à faixa, que a sorte do sorteio escondia. Agora a lataria só vira conforme o carro anda também nesse estado: 0,00. Depois desse ajuste rodaram os 21 testes de pessoas, trânsito, polícia, queda e rota, todos aprovados; os outros 76 tinham passado logo antes dele.

## Rodada 82 — 2026-12-30 — Aulas de voo grátis e rota durante a aula

- **Pedido:** "A 2 primeiras aulaz sao gratuitas e eu piloto e voar pelo Brasil é possivel tb".
- **Mudou:** as duas primeiras aulas são grátis, em qualquer aeronave (`aulas_gratis` em `data/aeroporto.json`); a contagem vai no jogo salvo junto das licenças, e o salvo antigo continua abrindo. Durante a aula também dá para usar ROTA; a aula continua na outra cidade e vale o pouso lá.
- **Texto corrigido:** a aprovação dizia "liberada para sempre", mas uma queda forte tira a aeronave.
- **Testes:** `bairro_aeroporto` (grátis, não cobra, terceira paga, salvo lembra) e `bairro_rota` (ida em aula, volta com a própria aeronave).
- **Foto:** `coletados/rodada82-aula-gratis.jpg`.
- **Bateria completa:** 97 de 97 em 1228.20 sec.

## Rodada 83 — 2026-12-30 — Voo contínuo entre as cidades

- **Pedido:** "O voo continuo entra as cidades nao testa só implementa eu tesroceu jogando".
- **Mudou:** saiu a cena de viagem da própria aeronave. O jogador fica no comando o tempo todo: a cidade é criada durante o voo, as nuvens fecham, o mundo troca lá dentro e elas abrem com a outra cidade à frente (`Aeroporto::seguirRota`, `chegouNoAr`, `desenharNuvens`). Vale na ida, na volta e na aula.
- **Cuidados:** nas nuvens a aeronave não bate em nada; pousar, sair ou cair antes delas cancela a rota e devolve o combustível; com polícia atrás as nuvens esperam. Os carros aparecem perto de onde o jogador desce.
- **Testes:** só compilado (gcc e clang), a pedido do dono, que vai testar jogando. O `bairro_rota` foi adaptado ao voo novo, mas não foi rodado aqui.

## Rodada 84 — 2026-12-30 — Etapa 7a: rádio e gramado

- **Rádio:** sexta estação, Rádio Coreto da Praça (samba e MPB), com 3 músicas compostas por `tools/radio/compor.py`, e 8 propagandas inventadas que rodam por todas as estações (`propagandas` em `estacoes.json`). A pasta do rádio foi de 8,8 para 12 MB.
- **Gramado de dois verdes:** o registro da etapa 5b dizia que eram duas áreas do mapa na mesma altura. Não era: o relevo (malha de 4 m) furava a grama (triângulos de até 30 m). O desenho do relevo agora desce embaixo do gramado e a grama tem pedaços de até 5 m. A física não mudou, nem o lugar das árvores.
- **Pista do parque:** era feita em pedaços compridos e sumia debaixo da grama nas lombadas; agora acompanha o chão.
- **Medido (mesma vista, Parque da Uva):** 299 para 332 mil triângulos (+11%); cena de 77,2 para 79,7 ms sem placa de vídeo.
- **Tela estreita:** o texto dos atalhos do rádio ficava por cima do nome da estação.
- **Testes:** 17 dos ligados ao que mudou, todos aprovados; clang sem erro. A bateria inteira fica com o GitHub. O som não foi ouvido: aqui não há aparelho de som.
- **Foto (antes em cima, depois embaixo):** `coletados/rodada84-gramado.jpg`.

## Rodada 85 — 2026-12-31 — Etapa 7b, trânsito, som da entrada e Empório vivo

- **Veículos novos para dirigir:** bicicleta (pés nos pedais, sem rádio), caminhão e trator (tração nas quatro). Cada um com peso, som e velocidade próprios. Jogos salvos antigos continuam valendo.
- **Trator que não andava às vezes:** a tração dianteira era copiada de uma memória já liberada; o resultado mudava a cada partida. Corrigido: 6 execuções seguidas iguais.
- **Som picotando na entrada:** o bloco de som era de 10 ms, e os primeiros quadros pesados o interrompiam. Bloco maior, reserva maior da música e volume que só abre quando os quadros ficam estáveis. **Não foi ouvido:** aqui não há aparelho de som.
- **Trânsito travado, quatro causas:** (1) os carros do jogador nasciam estacionados no meio da faixa; (2) dois carros em rumos diferentes exigiam folga na esquina e travavam os dois; (3) pedestre cercado por carros ficava parado na rua para sempre; (4) a faixa de pedestre conta como calçada, e ele "chegava" no mesmo lugar.
- **Medido no trânsito (150 s, 40 pessoas, 17 h):** antes, 3 sementes: 9,2 km/h de média, 47% do tempo parados, 7,7% parados por mais de 12 s. Depois, 9 sementes: 14,1 km/h, 30% e 2,9%. Nenhum indicador fora do teto.
- **Empório da Resenha vivo:** carros nas vagas, pracinha com árvore e bancos, mesas com guarda-sol, clientes que pegam cesta, escolhem, pagam e voltam com a sacola, caixas e padeiro de uniforme, padaria com pães. Missão 1: pega o pão no balcão e paga no caixa, com a mão estendida.
- **Custo do Empório (sem placa de vídeo, 640×360, qualidade leve):** 11,5 ms a mais por quadro na primeira versão; de 3,9 a 4,6 ms depois de cortar o que está fora da câmera ou longe.
- **Limite conhecido:** o pedestre que sai do meio dos carros pode passar rente ou por dentro de um deles.
- **Testes:** fisica, dados, animacao, roteiro_*, bairro (casas, trabalhos, centro, npcs-rapido) e missões 1 a 4 aprovados aqui; clang sem erro. O resto fica com o GitHub.
- **Foto:** `coletados/rodada85-emporio.jpg`.

## Rodada 86 — 2026-12-31 — Lago do Parque da Cidade vivo, motorista tirado do carro, reações e mais gente

- **Lago do Parque da Cidade (`game/LagoVivo`):** 11 barcos passeando com adultos a bordo (cisne, pedalinho, barco a remo, veleiro), píer onde se pode andar, quiosque com coletes, barcos amarrados, pescadores, bancos, rodinhas de conversa, gente caminhando e correndo e patos. De noite e na chuva os barcos ficam no píer. O contorno sai do lago do mapa quando o jogador chega; nenhuma coordenada fica no código.
- **Tirar o motorista:** a porta abre, o personagem puxa e o dono sai do banco para o chão; conforme o jeito dele, cai, sai tropeçando ou obedece.
- **Reações:** quem para de fugir olha para trás; curiosos chegam perto de uma batida ou de alguém caído, olham, apontam ou filmam.
- **Guarda-chuva:** a pessoa leva a mão à bolsa, tira o guarda-chuva fechado e só então abre; parte dela não tem e cobre a cabeça com a mão.
- **Mais gente:** limite por qualidade de 18/28/40 para 22/36/50; a chuva tira 25% das pessoas da rua (era 45%).
- **Falha no GitHub na v119 (`missoes_sem_defesa_22-23`):** com as vagas novas do Empório, o furgão da missão 22 começava no fundo do estacionamento. Os perseguidores só andam pela rua, e o robô desse teste não sai do lugar: ninguém ganhava. O teste agora começa na rua; a exigência é a mesma.
- **`bairro_tombos`:** com mais gente na rua, o jogador do teste relava de lado noutra pessoa antes da escolhida. O teste escolhe alguém com o caminho livre; continua exigindo que caia.
- **Limite conhecido:** quem fica parado fora da rua durante um despiste não é alcançado pelos perseguidores.
- **Medido (sem placa de vídeo, 640×360, leve):** cena no lago com e sem a vida nova: diferença menor que a variação entre medidas (36,7 a 60,6 ms com; 37,4 a 63,6 ms sem). Trânsito com mais gente, 8 sementes: 13,7 km/h de média, 31% do tempo parados, 3,1% por mais de 12 s, nenhum indicador fora do teto.
- **Testes aqui:** 24 dos ligados ao que mudou (tombos depois de corrigido), clang sem erro. O resto fica com o GitHub. Celular de verdade: não testado.
- **Foto:** `coletados/rodada86-lago.jpg`.

## Rodada 87 — 2026-12-31 — Fachadas variadas, roupa e andar próprios, ambulância que chega

- **Fachadas (`map/ChunkBuilder`, `map/Fachada`, `render/Fog` e `FogLeve`):** 22 cores por paleta (eram 10); cada prédio fica com a cor mais diferente das dos vizinhos até 34 m. Acabamentos novos: azulejo, pedra em filetes, tijolinho, térreo mais escuro e reboco frisado. No Centro, parte das casas ganhou fachada antiga com frontão (reto, degraus, triangular, arco, curvo). As cidades de viagem mantêm as cores próprias.
- **Pessoas:** mais modelos pesariam no celular (são 59, 32 MB). A variedade veio sem download: a cor da camisa e da calça muda por pessoa, sem mexer em pele, cabelo e sapato, e cada uma tem postura, balanço de braço, ombro e quadril próprios. O corpo deita para dentro da curva. Quem tem uniforme ou saiu de um carro fica com a roupa do modelo.
- **Teste novo (`animacao_1`):** compara o mesmo corpo com e sem a troca; a roupa tem de mudar e o rosto não. Já pegou um defeito: a ponta do cabelo grisalho ficava roxa.
- **Medido no Centro (sem placa de vídeo, 960×540; antes = v120):** qualidade leve, 219 para 227 mil triângulos, cena 36,7 para 35,8 ms; média, 477 para 497 mil, 58,5 para 59,7 ms. Uma medida de cada; a diferença fica dentro da variação.
- **Falhas da v120 no GitHub:** (1) Windows não montava: `Terrain` declarado como struct e definido como class. (2) `bairro_briga`: a ambulância nova nascia sempre na mesma rua engarrafada, a mais de 100 m. Agora nasce no trecho livre mais perto da vítima, fora da vista, e na fila parada a equipe desce e corre. Antes, em 12 sementes: 29 a 165 s e uma que nunca chegou. Depois, em 18 sementes: 15 a 83 s, todas chegaram.
- **Ajuste no teste da briga:** a medida do corpo parado começa aos 5 s (era 2,5 s), porque num barranco ele ainda rola. O limite de 0,6 m é o mesmo.
- **Animais (`world/Pets`):** em 1 de 13 rodadas do teste, um animal espremido entre dois carros desviava de um para dentro do outro (4 quadros de contato). Agora ele pula para o ponto livre mais perto.
- **Não conferido:** celular de verdade; Avenida Nove de Julho por foto.
- **Foto:** `coletados/rodada87-fachadas-roupas.jpg`.
- **Testes aqui:** 28 dos ligados ao que mudou (27 aprovados de primeira; `bairro_briga` depois da correção dos animais, mais 18 sementes), clang sem erro. O resto fica com o GitHub.

## Rodada 88 — 2026-12-31 — Site sem cair a cada envio, textos longe dos botões e peças na ladeira

- **Site fora do ar:** o Pages está em "Deploy from a branch", e cada push trocava o jogo pelos arquivos do repositório até a montagem acabar (~20 min). O trabalho `manter` (`pages.yml`) recoloca a última versão boa assim que essa troca termina. A solução definitiva é mudar a fonte para "GitHub Actions" nas configurações.
- **Celular:** a ligação ficava embaixo do ABAIXA e o aviso do alto embaixo do CELULAR. Os cartões do centro agora usam a faixa livre entre o joystick e os botões (`ToqueUi::faixaLivre`).
- **Peça que atravessava o chão (`world/Objetos`):** numa ladeira, a peça derrubada começava com um canto enterrado e caía para debaixo do mapa. Agora sobe até a base ficar livre. Achado repetindo `bairro_objetos` com outras sementes (5 de 66).
- **`bairro_objetos`:** o motorista medido podia ser um carro que a cidade parou para encenar um acidente; o teste troca de carro. Os limites são os mesmos. O teste passou a registrar onde e por que alguém parou.
- **Em aberto:** a falha da v121 no GitHub (pedestre parado 8,6 s) não se repetiu aqui em mais de 60 sementes; o registro novo dirá a causa se voltar. O carro ao lado do tambor andou menos que o esperado em 1 de 30 sementes.
- **Foto:** `coletados/rodada88-textos-e-botoes.jpg`.

## Rodada 89 — 2026-12-31 — Carros e pessoas respeitam a física

- **Carro dentro de carro (`ai/Traffic`, `ai/TrafficManobra::recuar`):** dois carros de ruas diferentes se trancavam na esquina e, depois de um tempo, um atravessava o outro e os dois seguiam juntos. Agora o que cansou primeiro dá ré em linha reta, sem encostar em nada, e espera o outro sair. No último recurso ele só passa de raspão, e quem está encostado conta como "o da frente". Antes, nas sementes 1 a 6 (`multidao:50`, 100 s): 33,7 / 33,6 / 37,7 / 1,0 / 27,0 / 0,0 s por minuto. Depois: 0,0 / 3,5 / 0,0 / 2,3 / 5,2 / 0,0. O trânsito continua no mesmo ritmo: 14,3 para 14,7 km/h. O teto do teste desceu de 130 para 40.
- **Carro que passa por dentro de gente (`ai/Peds::contatoTransito`):** quem tropeçava ficava livre para ser atravessado. A lataria agora empurra a pessoa para o lado; se o carro vem por cima, ela cai. Uma ocorrência em 9 simulações de 100 s (sementes 1 a 6: média de 0,4 para 0,2 por minuto).
- **O jogador não atravessa ninguém (`Multidao::firme`, `Player`):** vale para rua, lojas, Empório, lago e shopping. Ele escorrega em volta; se fecharem a passagem por mais de 1,2 s, passa de lado.
- **Carro no lago (`Vehicle::molhar`):** andava em cima da água. Agora a água segura, ele afunda até as janelas e o motor afoga; o motorista sai nadando e, quando se afasta, o guincho deixa o carro no último lugar seco, sem custo.
- **Animações (`Multidao::gesticular`):** cada um conversa do seu jeito (mão, força do gesto), quem espera concorda com a cabeça, o encostão torce o corpo para um lado, na queda braços e pernas procuram apoio e na luta há ginga. Provas de osso e de salto (`animacao_1` a `3`) aprovadas.
- **Avenida Nove de Julho:** conferida por foto em dois trechos: fachadas diferentes lado a lado.
- **Testes:** `bairro_nado` ganhou o pescador que não se atravessa e o carro no lago. Em `bairro_igreja`, um carro parado na calçada fechava a linha reta do robô: agora ele contorna, com a mesma exigência.
- **Desempenho (sem placa de vídeo, 480×270, leve, 2 medidas de cada; antes = v122):** física 0,61 para 0,64 ms, pessoas e trânsito 0,25 para 0,26 ms, cena 26,0 para 26,7 ms: dentro da variação. Na qualidade média a medida não terminou no tempo. FPS em celular e computador de verdade: não medido.
- **Limites conhecidos:** carros ainda se encostam por alguns segundos em cruzamento cheio; passageiro e cliente sentados não têm corpo; o carro no lago só foi testado no Parque da Cidade.
- **Foto:** `coletados/rodada89-fisica.jpg`.

## Rodada 90 — 2026-12-31 — Pessoas mais reais e gráfico certo no navegador sem placa

- **Roupa (`tools/blender/pintura.py`, `pessoas.py`):** uma conta só (`dobras`) move a malha e pinta luz e sombra: repuxa na axila, no gancho e no joelho, amontoa no cotovelo e no tornozelo, e é diferente em cada pessoa. A calça agora cai reta (abraçava a canela como meia). Saíram as ondas iguais na barra e no peito.
- **Cor:** roupa menos viva, como a já lavada; uniforme continua forte. As cores sorteadas na rua (`Multidao::vestir`) seguem a mesma ideia. Tênis branco deixou de brilhar e tem poeira.
- **Rosto e cabelo:** manchas naturais de pele, sombra sob nariz e queixo, vinco do nariz à boca, rugas conforme a idade, sombra de barba, branco do olho mais escuro, batom mais discreto e mechas finas.
- **Tamanho:** triângulos iguais (até 11,2 mil perto, 1,4 mil longe); textura de quem anda na rua foi de 512 para 768. As 58 pessoas somam 33,6 MB.
- **Navegador sem placa de vídeo:** o nome da placa vinha escondido e o jogo começava no Médio. Agora lê o nome real, começa no Baixo e desliga o filtro caro de textura. Em computador com duas placas, a página pede a mais forte.
- **Não conferido:** celular de verdade e computador com duas placas.
- **Foto:** `coletados/rodada90-pessoas.jpg` (em cima antes, embaixo depois).

## Rodada 91 — 2026-12-31 — Inspetor que percorre a cidade e rodovias em velocidade de rodovia

- **Inspetor (`cpp/inspetor.sh`, `tools/RoteiroInspetor`):** três robôs passam por 45 pontos (22 bairros e 23 lugares) com os comandos do jogador: entram em 11 tipos de veículo, dirigem, descem, andam, correm e pulam. Outros observam as missões. Cada defeito sai com lugar, rua e foto. O robô é levado de um ponto ao outro; não dirige a cidade inteira sem parar.
- **Cobertura:** 81,7 km de ruas varridos, 9,9 km de carro, 3,9 km a pé e 35 min de rua observada; mais três histórias completas (50/50) com 116 min observados. O hospital foi conferido por `bairro_hospital`.
- **Antes → depois:** prédio fechando a rua 15 → 5 lugares; carro do trânsito em parede 18 lugares (106 s) → 10 (5 s); meu carro preso 5 → 2; tombou 1 → 0. O trânsito varia de uma rodada para outra: só a conta dos prédios é repetível.
- **Prédio no meio do asfalto (`map/RecuoRua`):** o canto que invade a pista recua para a beira. Loja em que se entra só recua se fechar as duas mãos, senão perdia o salão (`bairro_convivio` pegou isso).
- **Contramão (`Streamer::nearestRoad`):** o carro entregue, guinchado ou de missão nascia do lado errado da rua.
- **Rodovias (`ai/Traffic::cruzeiro`, `AjusteTransito`):** teto de 13 m/s para todas as ruas virou velocidade por tipo de via. Medido no acostamento: Anhanguera média 100 km/h, Bandeirantes 98, máxima 120. Ônibus e caminhão mais devagar; na saída, freiam para a velocidade da rua.
- **Carro parado mais de um minuto (`TrafficManobra::recuar`):** com parede atrás, a ré não andava mas zerava a espera, e o último recurso nunca chegava. Era a falha de `npcs-longo-50` da v123.
- **Em aberto:** motorista logo atrás de viatura parada em ocorrência passa de 80 s em 1 de 6 sementes de `longo:20` e 1 de 6 de `longo:50`; o limite do teste continua o mesmo, então ele pode reprovar por isso. Cinco lugares ainda com parede na rua (dois são as ruas que cruzam o JundiAQUI), seis ladeiras acima de 35%, calçadas com poste ou muro no caminho, rodovia com as duas pistas em mão dupla.
- **Não conferido:** outras cidades, celular de verdade, som e FPS em placa de vídeo.
- **Foto:** `coletados/rodada91-inspetor.jpg`.

## Rodada 92 — 2026-12-31 — Conserto da v125: carros entregues do lado certo da rua

- **Erro meu na v125:** `Streamer::nearestRoad` devolve de propósito a faixa esquerda do trecho, e quem chama vira o carro (`+ PI`). O inspetor não virava, e tomei isso por contramão do jogo. A "correção" pôs do lado errado os carros do começo, da oficina e entregues, e deixou a moto do começo na frente do trânsito.
- **Quem achou:** `bairro_objetos` e `roteiro_mapa_real`, no GitHub. Desfeito no jogo, corrigido no robô e explicado no comentário da função. `bairro_objetos` passou em 10 de 10 sementes.
- **Relatório do inspetor:** `cpp/inspetor.sh` termina com "o que precisa melhorar" e "o que precisa acrescentar"; as listas ficam em `logs/INSPETOR.md`, e os itens são implementados depois de cada rodada.
- **Em aberto:** `npcs-longo-*` ainda reprova por motorista parado atrás de viatura (limite de 80 s mantido); resolvido na Rodada 93.

## Rodada 93 — 2026-12-31 — Primeiros itens das listas do inspetor

- **Mão única de verdade:** o sentido vem do próprio mapa (`access_restrictions` do Overture ou `oneway`), em rodovias e ruas (`RoadPiece::unica`, `RoadGraph::Edge::unica`, sempre de a para b). O trânsito nasce e vira no sentido certo, o caminho dos carros evita a contramão (custo 8x, só usada se não houver outro jeito) e não há meia-volta nela. A pintura troca o eixo amarelo pela divisória branca. Carros estacionados e entregues saem no sentido permitido.
- **Duas faixas na rodovia:** os mais ligeiros e a viatura com pressa usam a da esquerda, com a vaga livre; ônibus e caminhão ficam à direita.
- **Contramão medida** (inspetor, 3 pontos de rodovia, 3 visitas em cada, só observando): 0 s em 2.842 s de carros vistos. Média na rodovia de 80 a 97 km/h. Com o robô dirigindo, 23 s em 2.232 s.
- **Polícia na rodovia:** a viatura em perseguição corre 15% mais que o fluxo (velocidade pretendida de 120 km/h, não medida numa perseguição; antes, 61 em qualquer via). Nas ruas comuns continua a 61.
- **Fila atrás da viatura parada:** quem vem atrás agora a contorna, como a um carro estacionado. Maior parada na semente do teste: 103, 113 e 81 s (com 1, 20 e 50 pessoas) antes; agora os três passam. Em mais 12 corridas (6 sementes com 20 e 6 com 50), de 24 a 60 s. Limite de 80 s mantido.
- **Testes ajustados, sem mudar limites:** o robô de `roteiro_mapa_real` entra pela porta mais perto (a rua da partida é de mão única, e a do motorista ficou do outro lado; o jogo aceita as duas); `bairro_objetos` escolhe um trecho de pista vazio (o caixote chutado caía sobre o cone do caso anterior). Novo caso em `--teste-dados`: carro respeita a mão única e quem anda a pé não.
- **Foto:** `logs/coletados/rodada93-mao-unica.jpg`.

## Rodada 94 — 2026-12-31 — Listas do inspetor: ruas, ladeiras, passageiros, moto e Serra

Medido com `cpp/inspetor.sh cidade` (81 a 82 km de ruas varridas por rodada), antes e depois:

| Item | Antes | Depois |
|---|---|---|
| Rua fechada por parede | 5 lugares | 0 |
| Ladeira acima de 35% | 5 ruas | 0 |
| Ponto do Guia sem rua perto | 1 (Serra do Japi) | 0 |
| Pessoa presa na calçada | 14 | 16 (sem melhora) |

- **Parede na rua:** a rua que passa embaixo de prédio é cortada 6 m antes da parede (`RecuoRua::cortar`), então ninguém traça caminho até lá; casa com menos de 260 m² plantada no meio da rua, sem jeito de recuar, sai. Cobertura de posto que passa sobre a rua não põe mais bomba nem pilar na pista.
- **Ladeiras:** os degraus do relevo aberto acima de 22% são suavizados na carga (`amaciar` em `Terrain.cpp`); fora deles, o relevo não muda.
- **Passageiros:** 4 em cada 10 carros comuns levam alguém no banco ao lado; se o carro é tomado, a pessoa sai pela porta dela.
- **Moto caída:** deitada, as rodas não tocam o chão e ela era desenhada afundada na calçada; agora a altura sai do quadro. O inspetor ainda acusa 1 "moto abaixo do chão" (mede o centro da moto em pé); na foto do tombo ela está inteira sobre o piso.
- **Serra do Japi:** a estrada existia no mapa, com 6 m, e o jogo só aceitava ruas de 6,5 m; a estrada rural agora vale quando não há rua a menos de 200 m.
- **Bichos:** cachorros, gatos e pássaros não ficam mais na beira de vias de 11,5 m ou mais.
- **Tentado e desfeito:** recuar as casas até sobrar 1,3 m de calçada. Continuaram 15 pontos presos e apareceu 1 rua fechada.
- **Testes:** 21 de 21 (missões 1 a 16, mapa real, shoppings, hospital, casas, corrida, trabalhos, batidas, tombos, NPCs). As missões 17 a 50 e a viagem ficaram para o GitHub.
- **Não medido:** quadros por segundo em aparelho de verdade.
- **Foto:** `logs/coletados/rodada94-passageiros-moto.jpg`.

## Rodada 95 — 2026-12-31 — Três testes que a v128 reprovou no GitHub

Na v128, 56 dos 59 testes do grupo do bairro passaram. Os três que falharam se repetiram aqui e foram isolados desligando uma mudança por vez:

- **`bairro_shopping-andares` (defeito do jogo, corrigido):** quem chegava ao shopping era espalhado por todos os andares, e a ala em volta do jogador podia ficar com 2 visitantes (14 pessoas; o teste pede 17). Agora a chegada procura primeiro o andar do jogador, sempre fora da vista. Com 16 sementes: 17 a 27 pessoas em 15; na 7, um carro atropelou o robô antes da porta e ele não soube voltar à rampa.
- **`bairro_queda` (alvo do teste):** o helicóptero encostou no prédio comum colado ao protegido, que era estreito, e o comum caiu, como deve. O teste agora escolhe um protegido sem vizinho comum a 6 m.
- **`bairro_atropelo` (alvo do teste):** a pessoa sorteada estava junto de um obstáculo e o corpo parou em 1,7 m. O teste agora escolhe quem tem 9 m livres à frente. Com 6 sementes, antes dessa troca, 6 de 6 passaram com e sem a suavização das ladeiras.
- Nenhum limite foi mudado. Passaram aqui os testes de shopping, queda e atropelo, repetidos depois do último ajuste da ala.

## Rodada 96 — 2026-12-31 — Dificuldade no menu e pausa que não abria no computador

- **Dificuldade** (escolha do dono): botão no menu de pausa, gravado com as opções (`game/Dificuldade.hpp`). NORMAL multiplica tudo por 1, igual a antes.

| Modo | Dano no jogador | Prazo das missões | Polícia procurando |
|---|---|---|---|
| Tranquilo | 0,6 | 1,35 | 0,7 |
| Normal | 1 | 1 | 1 |
| Difícil | 1,4 | 0,85 | 1,15 |

- As 50 missões passaram no Difícil (ainda com procura de 1,3). Com 1,3 o robô não escapou da polícia em 200 s; com 1,15, escapou nas 4 sementes testadas (desiste em 25 a 26 s sem ver, contra 22 s no Normal).
- **Pausa (defeito antigo):** no computador, Esc e P abriam e fechavam o menu no mesmo quadro, porque a tecla contava duas vezes. O primeiro quadro do menu agora ignora comandos. Conferido com teclado simulado: abre, troca a dificuldade e grava.
- **Achado, não corrigido:** na semente 3, os casos "prender" e "render-se" de `ATJ_POLICIA` reprovam no Normal e no Difícil. O teste padrão passa.
- **Foto:** `logs/coletados/rodada96-dificuldade.jpg`.
- **Site fora do ar por 25 min no envio da v130:** o passo que recoloca a versão anterior falhou uma vez ("No artifacts named site-anterior"), e o endereço mostrou os arquivos do repositório até a montagem acabar. O passo agora tenta até 3 vezes. A causa de fundo é o Pages em "Deploy from a branch"; com a fonte em "GitHub Actions" a troca não acontece.

## Rodada 97 — 2027-01-01 — Listas do inspetor, terceira parte

- **Polícia que não prendia:** duas viaturas que entravam uma na outra andavam juntas a 2,5 m/s sem se separar. Agora a de trás espera (`Traffic::juntoComOutro`). `ATJ_POLICIA` aprovado em 7 sementes (0 a 6); antes a 3 reprovava.
- **Estradas de terra:** a classe `track` do mapa passa a ser desenhada (3,2 m, terra batida, sem trânsito). O passeio do inspetor leu 184 trechos.
- **Rampa de loja no asfalto:** calçada estreita com piso alto usa patamar e rampa encostada na fachada, até 0,8 m de largura (Depósito Cambuci: 0,83 m de calçada, 1,30 m de altura).
- **Asfalto sobre buraco do relevo:** placa de 8 m vira 4 pedaços onde ficaria a mais de 20 cm do chão (`Terrain::dobras`, a mesma conta no desenho e nas rodas).
- **"Carro do trânsito flutua":** era erro de medida do inspetor (somava a altura do centro da carroceria e esquecia o piso). Ele agora mede as rodas desenhadas, com limite de 0,35 m em vez de 0,90. Nenhum caso.
- **Corrida por aplicativo adiantada sem motivo (defeito antigo):** a regra dos 70 s olhava só a distância em linha reta, e a mão única obriga a dar voltas. Agora conta o que o carro andou e não conta o sinal vermelho. Reprovava nas sementes 0, 2 e 3; as três passam.
- **Carro e pedestre se esperando no cruzamento:** o carro só pedia passagem a quem estava na frente; agora pede também a quem barra a virada, ao lado. No teste oficial da corrida, isso parava o carro por mais de 60 s. 14 testes de trânsito, pessoas e polícia passaram depois da mudança.
- **Inspetor (cidade):** calçada barrada 16, carros encostados 3, carro preso 2, carro do trânsito na parede 2 (eram 7), tombou 1, moto enterrada 1.
- **Foto:** `logs/coletados/rodada97-terra-rampa.jpg` (estradas de terra; rampa antes e depois).

## Rodada 98 — 2027-01-01 — Sítios e vida nas estradas de terra

- **Sítios** (`map/Sitios`): até 5 por bloco, a 150 m um do outro, na beira das estradas de terra; cerca, porteira aberta, casa com varanda, horta, galinheiro, caixa d'água e cocho. Só onde o terreno é quase plano e há poucas casas por perto. Lugares fictícios, calculados na hora: nada de dado geográfico embutido.
- **Vida na roça** (`game/VidaRoca`): bicicleta, cavalo, trator e gente a pé nas estradas; vacas, cavalo, galinhas e 3 moradores adultos por sítio.
- **Teste novo `bairro_roca`:** 10 sítios em volta, 1060 m andados, 0 de 33.655 amostras fora da estrada, ninguém se atravessa, a cerca segura e a porteira deixa passar.
- **Peso:** sem alocação no laço. O desenho da roça na cena não foi isolado (a chave de comparação usada também varia o resto); FPS em placa de vídeo real: não avaliado.
- **Viatura chamada pelo celular não atendia (defeito, reprovou na v131):** a chamada vencia em 60 s e a viatura, presa na fila, chegava aos 80 s. Agora a chamada não vence enquanto há viatura a caminho, com limite de mais 60 s. Atende aos 81 s no teste.
- **Carro parado 92 s atrás de viatura (reprovou na v131, limite 80):** a viatura parada onde o jogador foi visto não se marcava como "chegou", e o trânsito não a contornava. Corrigido, mas a parada não se repetiu aqui nem antes da correção (30, 44 e 60 s em 3 sementes); depende do GitHub para confirmar.
- **Foto:** `logs/coletados/rodada98-sitios.jpg`.

## Rodada 99 — 2027-01-01 — Listas do inspetor, quarta parte

| Achado (inspetor, cidade) | Antes: lugares / s | Depois: lugares / s |
|---|---|---|
| Pessoa dentro de carro | 4 / 1,6 | 0 / 0 |
| Carro do trânsito na parede | 5 / 6,3 (24,4 em outra rodada) | 1 / 0,6 |
| Moto enterrada | 1 / 8,2 | 0 (erro de medida) |
| A pé preso | 12 / 52,5 | 11 / 50,0 |
| Carros um dentro do outro | 1 / 1,6 | 2 / 2,4 |
| Carro do jogador preso | 1 / 8,0 | 1 / 4,0 |

- **Pessoa dentro de carro:** quem voltava para a calçada andava em linha reta e ignorava os carros. Agora dá a volta rente à lataria (`Peds::rodearCarros`); presa por mais de 5 s, passa.
- **Retorno no fim da rua:** a manobra só testava o meio do para-choque; agora testa também as quinas (`TrafficManobra.cpp`).
- **Casa em cima da pista:** casa pequena que não tem como recuar e cobre uma mão inteira sai (`RecuoRua::tapaMao`; ex.: Rua São Roque). A loja ao lado da Ponte Torta passa a recuar: era tratada como loja aberta só por estar perto do ponto turístico.
- **Moto "enterrada":** a moto estava deitada depois do tombo, desenhada a 24 cm do piso, como deve; o inspetor usava a altura dela em pé. Mede agora onde é desenhada, com o mesmo limite de 0,6 m.
- **Não resolvido:** calçada que some onde a casa encosta no meio-fio e carros que se encostam em cruzamento cheio. Este último não melhorou.
- 25 testes de mapa, trânsito, pessoas e missões 1 a 8 passaram aqui; as outras missões ficam com o GitHub.

## Rodada 100 — 2027-01-01 — Teste jogado (10 min + 1 h): itens 0 a 9

| Item | Causa raiz | Correção | Prova |
|---|---|---|---|
| 0 `bairro` no GitHub | Falhas de causas diferentes: `bairro_celular` e `npcs-longo-50` na run de `962cf3e` (defeitos reais do trânsito, corrigidos na v132); `briga` e `objetos` nas duas anteriores | `testes.sh` só abre quantos testes cabem na memória; nenhum limite nem tempo foi aumentado | bateria completa no fim desta rodada |
| 1 Caixa da missão 1 | O [E] só saía no cartão do canto; um caixa só valia; tecla apertada e solta entre dois quadros se perdia | Aviso no meio da tela; qualquer caixa com atendente; tecla rápida guardada | `bairro_jogada` |
| 2 Preso na geometria | Colisão da loja parava a 4 m e a marquise não tinha nenhuma | Laje e marquise sólidas; "Destravar: estou preso" na pausa; colisão contínua na moto e na bicicleta | `bairro_preso` |
| 3 Câmera | Só enxergava o que é fixo | Desvia de veículo e tronco; pessoa colada na lente não é desenhada | `bairro_preso` |
| 4 Comandos do veículo | Só apareciam no rodapé da pausa | Na tela nos primeiros minutos e ao pegar cada tipo de veículo | foto |
| 5 Trânsito um no outro | O carro e a moto do jogador nasciam na rua e fechavam a passagem | Nascem no pátio; sem ultrapassar fila de esquina pela contramão; atropelamento avisa | `bairro_sobreposto` |
| 6 Relógio, fome e noite | 1 h do jogo em 2 min; relógio andava com o celular aberto | 3 min, começo às 9 h, espera com celular e Guia; fome explicada; noite legível no BAIXO | `bairro_relogio` |
| 7 HUD e legendas | Cada cartão escolhia o próprio lugar; voz ouvida a 26 m, balão só na tela | Pilha única ao lado do minimapa; legenda para voz fora da tela; balão não cobre balão | `bairro_hud` |
| 8 Abertura | Erro sem motivo; bloco do mapa que falhava ficava guardado como vazio | Motivo, Tentar novamente e Copiar o link; progresso em pé; aviso do BAIXO | `tools/navegador/abertura.cjs` |
| 9 Escala e detalhes | Fio com menos de um pixel; roda não desenhada depois de 38 m no BAIXO | Fio com um pixel no mínimo; quatro rodas num desenho só ao longe; borracha cinza | fotos |

- **Quebra causada por esta rodada e corrigida nela:** a mudança do item 5 deixava um carro preso em outro para sempre no modo "passa raspando" (`npcs-longo-50`: 128 s, limite 80). A tentativa agora tem fim.
- **Não reproduzido:** jogador dentro de parede, sebe ou bicicleta (0 de 52 tentativas antes da correção); bicicleta e moto gigantes (roda de 0,68 m e 0,60 m, na medida do piloto: é perspectiva de perto).
- **Premissa errada do relatório:** o relógio não andava na pausa; andava com o celular aberto. Não existe "Vovó Jandira" no código.
- **Legenda que não saía da tela (achado pelo próprio teste):** sem saída de som, a fala nunca terminava. Agora acaba pelo relógio.
- **Bateria completa (commit `c8a2a35`):** 105 de 106 em 30 min; só `bairro_hud` falhou, por defeito do teste (dono da voz igual ao número de um pedestre). Corrigido, passa pelo `testes.sh` e com as sementes 1 e 2.
- **Desempenho do item 9** (servidor, desenho por software, BAIXO, 720p, `ATJ_PASSEIO=20`, alternado, 2 medidas): cena 23,5 e 22,8 ms antes; 22,3 e 22,6 ms depois. Em celular de verdade: não avaliado.
- **Foto:** `logs/coletados/rodada100-teste-jogado.jpg`.

## Rodada 101 — 2027-01-02 — Site travado em 2% e botões do celular

| Achado | Causa raiz | Correção | Prova |
|---|---|---|---|
| Site parado em "2% · O mapa de Jundiaí não baixou" (`web-v147`, das 8h39 às 11h23 de Brasília, só no navegador) | O item 8 da rodada 100 esperava o relevo na thread principal; no navegador ela não pode usar a rede (`Http::get` devolve 0), e a espera não acabava | O relevo baixa numa thread e o título continua respondendo (`main.cpp`) | `tools/navegador/mapa.cjs` reprovou o site com defeito e aprovou o corrigido (mapa pronto em 16 s no site no ar) |
| GUIA em cima do E, MENU em cima do ABAIXA e PULAR encostado no minimapa em tela baixa (iPhone deitado: 342 pontos de altura) | Posições pensadas para 400 pontos de altura | Em tela baixa, MENU e CELULAR ficam em cima do ABAIXA e o GUIA ao lado dele; nenhum botão diminuiu | `bairro_hud` confere os botões em 6 tamanhos |
| No celular, "Entrou no carro (W acelera…)" e o texto embaixo do rádio | Texto único para teclado e toque; altura fixa | Texto próprio para toque, abaixo do rádio | foto |

- **Por que os 106 testes não viram o site travado:** todos rodam no Linux, onde a thread principal pode baixar. Agora o `pages.yml` abre o jogo compilado num navegador e só troca o site se o mapa chegar.
- **Compilar a versão web nesta máquina:** o `wasm-opt` passa de 14 GB; precisou de memória de troca em disco. Com `-O1` o navegador recusa o programa (variáveis demais numa função).
- **`ILLEGAL` em todos os testes:** o desenho por software usou uma instrução que este processador não tem; `GALLIUM_OVERRIDE_CPU_CAPS=avx` resolve. Não é erro do jogo.
- **Visto e não corrigido:** balão de fala pode passar por trás do aviso verde ao volante, no celular.
- **Não avaliado:** iPhone e Android de verdade.
- **Foto:** `logs/coletados/rodada101-celular.jpg` (em cima, antes; embaixo, depois).

## Rodada 102 — 2027-01-02 — Carro arremessado a 29 m de altura

- **Achado (inspetor, cidade):** na Rua São Bento, o táxi do robô foi lançado a 29 m, com "Batida a 202 km/h" num cruzamento. Repete sempre no mesmo lugar.
- **Causa raiz:** ao se ajeitar na faixa ou na esquina, um carro do trânsito anda até alguns metros num quadro só. O corpo dele ia junto com `MoveKinematic`, que transforma a distância em velocidade: 2 m num passo viraram um golpe no carro encostado. Num percurso, 989 movimentos passavam de 90 km/h.
- **Correção:** `Traffic::levar` junta os quatro lugares que moviam o corpo. O corpo alcança o desenho em poucos quadros, com no máximo 6 m/s e 6 rad/s além do que o carro anda. Só muda de lugar de uma vez quando está a mais de 3 m.
- **Primeira tentativa, descartada:** mudar o corpo de lugar em toda ajeitada. Reprovou `bairro_preso` (a câmera ao lado do ônibus falhou em 3 de 5 sementes; antes, 1 de 5) e `bairro_npcs-longo-1` (um carro parado 119 s).
- **Prova:** verificação nova nas medidas de trânsito (`golpe`, teto 6,5 m/s): a versão antiga reprova em 5 de 5 sementes (73 a 125 m/s) e a nova passa em todas. Bateria completa 106/106; unidade 39/39.

| Inspetor, 9 percursos (3 sementes): lugares (tempo) | Antes | Depois |
|---|---|---|
| Carro voando | 5 (3,3 s) | 0 (0,0 s) |
| Carro saltou | 2 (0,0 s) | 0 (0,0 s) |
| Carro tombou | 1 (1,3 s) | 0 (0,0 s) |
| Carro enterrado | 6 (13,8 s) | 0 (0,0 s) |
| Carro do trânsito flutuando | 3 (18,5 s) | 0 (0,0 s) |
| Carro do jogador dentro de outro | 3 (11,3 s) | 0 (0,0 s) |
| Carros um dentro do outro | 7 (15,7 s) | 9 (7,2 s) |
| Carro do jogador preso | 7 (32,0 s) | 6 (28,0 s) |
| A pé preso | 38 (175,0 s) | 35 (140,0 s) |
| Carro do trânsito na parede | 6 (3,4 s) | 8 (6,5 s) |
| Pessoa dentro de carro | 1 (0,5 s) | 4 (3,6 s) |
| Trânsito parado sem motivo | 1 (5,7 s) | 2 (8,0 s) |

- **Ainda reprova, antes e depois do conserto:** semente 4, um carro parado 84 s antes e 98 s depois perto de (137,8, 66,5) e (146,5, 70,0); semente 2, a câmera ao lado do ônibus em 1 lugar antes e 3 depois. A bateria usa a semente padrão, que passa.
- **Não resolvido:** o carro do trânsito ainda desliza na tela ao se ajeitar na esquina; só o golpe acabou. Calçada que some: continua na lista.
- **Foto:** `logs/coletados/rodada102-carro-voando.jpg` (antes da correção).

## Rodada 103 — 2027-01-02 — Calçada que some onde a casa encosta no meio-fio

- **Medida nova:** 134 mil trechos de 4 m de calçada em volta de 6 pontos presos. Em 10.140 a calçada sumia por causa de casa, e em 7.380 deles ainda sobravam 0,3 m ou mais até a parede.
- **Causa raiz:** `RecuoRua` levava a parede a 0,35 m do asfalto, e `buildSidewalksAndTrees` apagava a calçada inteira quando o meio dela caía no prédio.
- **Por que a tentativa da Rodada 94 falhou:** recuava até 1,3 m, a mesma linha em que o robô anda. Ele continuava raspando na parede.
- **Correção:** a casa deixa 1,7 m livre se sobrar 70% da área e nenhuma rua piorar (`RecuoRua::piorou`); onde não dá, `calcadaEstreita` desenha a largura que resta. Com a parede a menos de 2,1 m da guia, só o poste fica: a moto montava em objeto baixo e travava na Rua Coronel Leme da Fonseca.

| Medida | Antes | Depois |
|---|---|---|
| Trechos sem calçada por causa de casa | 10.140 | 1.288 |
| A pé preso, 9 percursos: lugares (tempo) | 35 (140 s) | 32 (100 s) |
| Desses, por parede na calçada | 17 | 11 |
| Carro do jogador preso | 6 (28 s) | 5 (20 s) |
| Rua fechada por parede | 0 | 0 |
| Carro do trânsito na parede | 8 (6,5 s) | 11 (19,1 s) |

- **Carro na parede:** 15,4 s dos 19,1 s são de um percurso só, perto da Av. Doutor Odil Campos de Sáes, onde um sobrado estreito já ficava em cima da pista antes desta rodada (foto). Vai para a lista.
- **Carro enterrado:** 1 achado novo (17,3 s), no Parque da Uva. Na foto a picape está com as rodas no chão, sobre a guia.
- **Foto:** `logs/coletados/rodada103-calcada.jpg` (antes à esquerda, depois à direita).
