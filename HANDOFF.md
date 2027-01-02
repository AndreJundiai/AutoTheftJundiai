# Handoff — Resenha Jundiaí — 2027-01-02 06:58 (Brasília) / 09:58 UTC

Legenda: o que não foi conferido para este documento está marcado como **não verificado**. Caminhos sem raiz são relativos a `/home/user/atj-salas`.

## 1. Objetivo
Jogo 3D de mundo aberto que se passa em Jundiaí, com o mapa real baixado em tempo de execução, 50 missões e personagens fictícios. É feito em C++20 (raylib 6.2 + Jolt 5.2, pasta `cpp/`) e sai para navegador, Android, Windows e Linux. A versão JavaScript (`src/`, `android/`, `desktop/`) está descontinuada.

A última tarefa foi o documento "Prompt para o Claude (Opus) — corrigir o Resenha Jundiaí": 10 itens (0 a 9) achados num teste jogado de 01/01/2027, corrigindo a causa raiz sem quebrar o que funciona.

**Critério de pronto:** cada item com causa, correção e teste que prova, grupo `bairro` verde e relatório entregue. Isso foi cumprido nesta máquina. O que falta é publicar, e isso depende do dono.

## 2. Estado atual
**Git**, conferido agora:
- Pasta de trabalho: `/home/user/atj-salas` (worktree), branch `salas`, último commit `53f773e`.
- `salas` tem **15 commits de código e registro que não estão na `main`** (`a976ffc`): 80 arquivos, +1165/−307. Depois deste documento pronto, o dono autorizou enviar a `salas` ao GitHub só para guardar, com este arquivo. **Não foi publicado.**
- Alterações não commitadas: nenhuma. Este `HANDOFF.md` entra num commit próprio, depois do `53f773e`.
- `/home/user/autotheftjundiai` é o repositório principal, na `main` (`a976ffc`), limpo.
- `/home/user/atj-shop` é um worktree antigo, branch `shoppings` (`170bf0b`), limpo e sem nenhum commit fora da `main`.

**Publicado**, conferido agora: site em `web-v146` e Release `cpp-v133`, os dois do commit `a976ffc`, com CI verde. **O site ainda não tem nenhuma das correções abaixo.**

**Funciona (só na branch `salas`, fora da `main`):**

| Item | Correção | Commit | Prova |
|---|---|---|---|
| 0 CI `bairro` | `testes.sh` abre só os testes que cabem na memória; erros de trânsito corrigidos | `fa926c1`, `1664f1a` | 65 de 65 |
| 1 Caixa da missão 1 | [E] no meio da tela, qualquer caixa com atendente, tecla rápida não se perde | `3b8d51e` | `bairro_jogada` |
| 2 Preso no cenário | laje e marquise sólidas, "DESTRAVAR: ESTOU PRESO" na pausa | `ae7b504` | `bairro_preso` |
| 3 Câmera | desvia de veículo e árvore | `e29cc68` | `bairro_preso` |
| 4 Comandos do veículo | aparecem na tela | `50dd0f4` | fotos |
| 5 Trânsito um no outro | carro e moto do jogador nascem no pátio; aviso de atropelamento | `ec9f1f7`, `1664f1a` | `bairro_sobreposto` |
| 6 Relógio, fome e noite | 1 h do jogo = 3 min, começo às 9 h, relógio espera com celular ou Guia aberto | `fa926c1` | `bairro_relogio` |
| 7 Tela, legendas e dinheiro | nada se cobre, toda voz tem legenda, `R$ 1.234,56` | `10c8163`, `3a0de14`, `1513c47`, `ed058b1` | `bairro_hud` |
| 8 Abertura | motivo do erro, tentar de novo, copiar link, aviso do BAIXO | `942580a` | `tools/navegador/abertura.cjs` |
| 9 Detalhes visuais | fio com no mínimo um pixel, roda ao longe, pneu cinza | `c8a2a35` | fotos |

**Pela metade:** a lista do inspetor (`logs/INSPETOR.md`) tem 3 pendências, descritas na seção 8.

**Nem começou:** etapas 2 a 5 do sistema de viagem (o dono disse para seguir só quando ele falar "próxima") e pacote AAB para loja.

## 3. O que deu certo
- **Um commit por item:** dá para reverter um sem perder os outros.
- **Falha de rede não vira "bloco vazio" no cache** (`ChunkBuilder::tile`, `Http::falhouAqui()`): sem isso, "Tentar de novo" nunca recuperava o mapa.
- **Título espera o relevo (`ter.ensure`)** antes de montar: senão a cidade inteira sai na altura errada.
- **Espessura do fio no vertex shader** (`src/render/Fog.hpp`, uniform `uTela`; `uv.x` perto de 1000 marca fio): não custa desempenho e vale para qualquer resolução.
- **Quatro rodas numa malha só ao longe** (`ModelosCarro::desenharRodasFundo`): um desenho por carro, em vez de quatro.
- **Fala sem saída de som acaba pelo relógio** (`Voz::update`): senão a legenda ficava na tela para sempre.
- **Balões empilham** (`Baloes::caixas`): se não couber perto da cabeça, a voz vira legenda.
- **Duas pastas de compilação:** `cpp/build` para os testes oficiais e uma segunda para mexer enquanto eles rodam.
- **Modo sem desenho** (`ATJ_SEM_DESENHO=1`): a cena sai idêntica a cada rodada. Use várias `ATJ_SEMENTE=n` para achar erro de sorte.
- **Desempenho do item 9 não piorou:** cena 23,5 e 22,8 ms antes; 22,3 e 22,6 ms depois (servidor sem placa de vídeo, BAIXO, 720p, `ATJ_PASSEIO=20`).

## 4. O que deu errado
- **Carro preso para sempre** (criado no item 5): o modo "passa raspando" era renovado sem fim. Mensagem: `maior parada de um carro sem motivo 128.91 s (teto 80)` em `bairro_npcs-longo-50`. Corrigido em `Traffic.cpp`, perto da linha 296.
- **Mensagem de erro vazia no título:** o último parâmetro de `Hud::quebrar(..., false)` significa "só medir, não desenhar". Não é sombra.
- **`bairro_hud` falhou por três motivos:** (1) o registro no CMake deixava `ATJ_SEM_DESENHO` ligado, e deu "0 caixas conferidas"; (2) frase com nome próprio não tem gravação; (3) o teste usava 77 como dono da voz, número de um pedestre real. Hoje usa `RoteiroHud::DONO = 8077`. A correção do (2) passou com 3 sementes e falhou no CTest, que roda sem semente: **confira sempre pelo `testes.sh`**.
- **Falta de memória:** 4 testes pesados juntos estouram 16 GB (`Subprocess killed`). Cada `--teste-mapa` usa de 2,5 a 4,6 GB.
- **Não reproduzido:** jogador dentro de parede, sebe ou bicicleta (0 de 52 tentativas, antes da correção); bicicleta e moto gigantes (rodas de 0,68 m e 0,60 m, medida real).
- **Recuar casas não resolveu** a calçada que some junto ao meio-fio (Rodada 99).
- **Mudar o limite ou a classificação de "maior parada sem motivo"** em `cpp/src/tools/MedidaNpcs.hpp` foi recusado pela permissão. Conserte o trânsito, não o medidor.
- **`node --test` em `atj-salas`** falha em `building-heights.test.mjs`: `ERR_MODULE_NOT_FOUND ... '@mapbox/vector-tile'`. A pasta não tem `node_modules`; não é erro do código.
- **Foto com `ATJ_PAUSA` em `--teste-mapa`** não gera `pausa.png`. Use `ATJ_DEMO=<pasta> ATJ_PAUSA=<pasta>` no jogo normal.

**Contradições encontradas:**
- O `CLAUDE.md` manda commit e push direto na `main` sem perguntar. O documento dos itens 0 a 9 diz "Não faça push sem eu pedir". Segui o segundo, por ser o pedido mais recente. Um hook automático também pede push; ele não é o dono.
- O relatório do teste jogado dizia que o relógio andava na pausa. Ele andava com o celular aberto.
- O relatório citava "Vovó Jandira", que não existe no código.
- `cpp/README.md` diz que o CI usa 4 máquinas e quatro filtros. O `cpp.yml` tem 11 grupos.
- O `CLAUDE.md` pede para usar `graphify-out/graph.json`, mas a pasta não existe em `atj-salas`. Use grep.

## 5. Decisões tomadas (e o que foi descartado)
- **C++ é o único jogo ativo.** Descartado: continuar o JavaScript (decisão do dono, 2026-12-29).
- **Nome "Resenha Jundiaí"** (RJ). Descartado: "Auto Theft Jundiaí", por causa da publicação comercial. Repositório e endereço do site não mudam de nome.
- **Supermercado se chama "Empório da Resenha".** Descartado: Dom Olívio, até o dono confirmar autorização.
- **Mapa só em tempo de execução** (Overture → OpenStreetMap → OpenFreeMap). Descartado: coordenadas embutidas e Google Maps.
- **Jogador sem arma de fogo;** explosivo só na pedreira.
- **Dificuldade "Normal"** foi a escolha do dono.
- **1 h do jogo = 3 min** (era 2); a fome dura o mesmo tempo real. Ofereci voltar e ele não respondeu.
- **Motivo técnico na tela só no erro de abertura**, exceção pedida no item 8.
- **`HANDOFF.md` vai na branch `salas`**, autorizado pelo dono, que sabe que o repositório é público.

**Pendentes, esperando o dono:**
1. Publicar: juntar `salas` na `main` (publica site, APK e PC). Ele autorizou só guardar a `salas`.
2. Settings → Pages → Source "GitHub Actions" (opcional).

## 6. Arquivos importantes

| Caminho | O que faz |
|---|---|
| `CLAUDE.md` | regras do projeto; ler primeiro |
| `logs/ANALISE.md` | histórico por rodada; a última é a **100**, a próxima é a 101 |
| `logs/INSPETOR.md` | lista do que melhorar; atualizar a cada inspeção |
| `cpp/src/main.cpp` | laço principal, 3.110 linhas; use grep e leia o trecho |
| `cpp/src/ai/Traffic.cpp`, `TrafficManobra.cpp` | trânsito: fila, desvio, retorno; ajustes em `NpcConfig.hpp` |
| `cpp/src/map/ChunkBuilder.cpp`, `RecuoRua.hpp` | montagem dos blocos; recuo de casas e lojas (perto da linha 775, `tapaMao`) |
| `cpp/src/map/Streamer.*`, `cpp/src/net/Http.*` | carga do mapa e falhas de rede |
| `cpp/src/ui/HudJogo.cpp`, `Baloes.hpp`, `Titulo.hpp` | HUD, balões e título |
| `cpp/src/render/Fog.hpp`, `FogLeve.hpp` | shader do mundo (completo e BAIXO) |
| `cpp/src/tools/Roteiro*.hpp`, `MedidaNpcs.hpp` | roteiros e limites dos testes |
| `cpp/CMakeLists.txt` (perto da linha 369) | registro dos testes `bairro_*` |
| `cpp/testes.sh`, `cpp/inspetor.sh` | bateria de testes e inspetor |
| `cpp/web/index.html` | página de abertura no navegador |
| `.github/workflows/cpp.yml`, `pages.yml` | testes e Release; site |

## 7. Como rodar e testar
```bash
# 1. dependências (Linux) — já instaladas nesta máquina
sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev libcurl4-openssl-dev zlib1g-dev xvfb
# 2. compilar
cd /home/user/atj-salas
cmake -S cpp -B cpp/build -DCMAKE_BUILD_TYPE=Release && cmake --build cpp/build --target atj -j4
# 3. jogar (precisa de monitor)
cd cpp/build && ./atj
# 4. testes do jogo (compilam antes; não chame ctest direto)
cd /home/user/atj-salas/cpp
./testes.sh rapido                          # a cada mudança
./testes.sh medio                           # ao fechar um grupo
./testes.sh '^(bairro|fofoca|caso)_'        # o grupo do CI, ~17 min
./testes.sh tudo                            # 106 testes, ~30 min
# 5. página de abertura e testes de unidade
cd /home/user/atj-salas && node tools/navegador/abertura.cjs /tmp/fotos
node --test tests/unit/*.test.mjs
cd /home/user/autotheftjundiai && npm test  # aqui há node_modules
# 6. foto de uma cena
cd /home/user/atj-salas/cpp/build && mkdir -p /tmp/f && ATJ_CACHE=$PWD/cache-mapa ATJ_QUALIDADE=0 ATJ_HORA=12 ATJ_TELA=1280x720 ATJ_FOTO_EM=3 xvfb-run -a ./atj --teste-mapa 8 /tmp/f
# 7. inspetor (compile antes), cerca de 5 min por parte
cd /home/user/atj-salas/cpp && ./inspetor.sh cidade
```
Para publicar, ver a seção 8. Em roteiro de foto, "saiu 1" ou `REPROVADO` não quer dizer defeito. Logs: `cpp/build/testes.log` e `cpp/build/Testing/Temporary/LastTest.log`.

**Últimos resultados:**

| Execução | Código | Resultado |
|---|---|---|
| Grupo `bairro` | `ed058b1` (código final) | **65 de 65**, 16 min 47 s |
| Bateria completa | `c8a2a35` | 105 de 106; só `bairro_hud`, corrigido depois |
| Bateria completa no código final | — | **não executada**; mudaram depois só voz, balões e o teste do HUD |
| `dados_*`, `animacao_*`, `fofoca_logica` e 5 `bairro_*` | código de `ed058b1` | 15 de 15 |
| Unidade em `atj-salas` | `53f773e`, hoje | 32 de 33; falta `node_modules` |
| `npm test` no repositório principal | `a976ffc`, hoje | 38 de 38 |
| `abertura.cjs` | item 8 | 13 de 13 |

**Falha conhecida:** só a de `building-heights.test.mjs` (seção 4). Reproduz com `node --test tests/unit/building-heights.test.mjs` em `atj-salas`; passa em `autotheftjundiai`.

**Não verificado:** celular de verdade, FPS com placa de vídeo, som de ouvido e compilação web, Android e Windows destes 15 commits (não há `emcc` aqui; só o CI gera).

## 8. Próximo passo exato
**Publicar os 15 commits, depois do "sim" do dono.** Se a mensagem dele ainda não disser isso, pergunte: "Posso juntar a `salas` na `main` e publicar?"

```bash
cd /home/user/atj-salas && git fetch origin main && git log --oneline HEAD..origin/main   # outra sessão também envia para a main
# se aparecer algo: git merge --no-edit origin/main, e rode ./testes.sh medio
git push origin salas && git push origin salas:main
```
- Não muda arquivo de código. Não force o push e não use `[skip ci]`.
- Acompanhe com `gh api 'repos/AndreJundiai/AutoTheftJundiai/actions/runs?per_page=4'`. CI e site levam de 25 a 35 min.
- **Pronto quando:** os workflows "Resenha Jundiaí" e "GitHub Pages" estiverem verdes, o site mostrar versão maior que `web-v146` e abrir em modo iPhone, e o dono tiver recebido os links do site, do APK e do Windows da nova Release `cpp-vN`. Lembre: instalar o APK por cima do antigo, sem desinstalar, e não limpar os dados do site.

**Fila depois disso:**
1. Calçada que some onde a casa encosta no meio-fio, cerca de 7 pontos (`ChunkBuilder.cpp`, `RecuoRua.hpp`).
2. Carros que se encostam em cruzamento cheio, 2 a 3 lugares por rodada (`Traffic.cpp`).
3. Loja na ponta da pista ao lado da Ponte Torta (`RecuoRua.hpp`).
4. Rodar `inspetor.sh`, entregar "o que precisa melhorar" e "o que precisa acrescentar", implementar e registrar a Rodada 101.
5. Corrigir no `cpp/README.md` a parte que fala em 4 máquinas no CI.

## 9. Riscos e armadilhas
- **Esta máquina é temporária.** O que não estiver em `origin/salas` se perde; confira com `git log origin/salas..salas`. Numa máquina nova, clone o repositório e use a branch `salas`.
- **Push na `main` publica de verdade:** site, APK e PC.
- **Outra sessão do dono também envia para a `main`:** sempre `fetch` e merge, nunca sobrescrever.
- **Não recompile `cpp/build` nem mude `cpp/data` com testes rodando.** No máximo 3 `atj` pesados ao mesmo tempo.
- **Precisa compilar em MSVC e clang:** nada de `__builtin_*`, nem `double` virando `float` dentro de chaves.
- **Teste novo** precisa casar com exatamente um filtro do `cpp.yml`. Arquivo novo em `cpp/data` precisa entrar nos 4 pacotes (`tests/unit/pacotes.test.mjs`).
- **Alocação de memória no laço reprova o teste.**
- **Saves antigos têm de abrir** (`cpp/src/game/Salvo.cpp`). No Linux, o save `atj-save.txt` fica ao lado do executável.
- **Android:** mudar o identificador do app perde o progresso do jogador. Avise antes.
- **Os scripts auxiliares** em `/tmp/claude-0/s/562157362957/scratchpad` (`comp2.sh`, `lote.sh`, `semrede.sh`) podem sumir; nada do projeto depende deles.
- **As 39 cidades além de Porto Alegre nunca foram testadas**, a pedido do dono. Diga isso quando falar delas.

## 10. Regras que eu te dei
**Conversa**
- Português simples e curto. Em tarefa longa, sempre dizer a porcentagem e o tempo que falta, com tempo medido; sem medida, dizer que não há.
- Avisar no celular quando terminar uma parte. Ao publicar, conferir o site e mandar os links.
- Nunca dizer que testou o que não executou nem inventar número. Dizer o que não deu para testar.
- Seguir sem perguntar nas tarefas aprovadas. **Confirmar antes:** push (enquanto valer "Não faça push sem eu pedir"), dificuldade (mostrar opções), regras, balanceamento, saves, identidade do jogo, remover algo e anúncios.

**Código e testes**
- Investigar, reproduzir, corrigir a causa. Uma mudança por vez, um commit por item.
- Não apagar teste nem afrouxar verificação. O modo de teste não pode alterar o jogo normal.
- Código modular, sem arquivo solto nem lógica duplicada, sem alocação por quadro; medir desempenho antes e depois.
- Registrar cada rodada no fim de `logs/ANALISE.md`, com foto em `logs/coletados/`.
- Depois de cada inspeção, implementar as listas.

**Conteúdo do jogo**
- **Nunca crianças**, em lugar nenhum. Todos os personagens são adultos.
- **Animais não podem ser feridos.** Igreja é lugar de respeito. Sem sangue exagerado. Não inventar falas de pastores reais.
- Nada de outros jogos (nome, logo, mapa, música), marcas reais nem pessoas reais. Manter Jundiaí, ruas e bairros reais.
- Sem termo técnico na tela, fora "Licenças de terceiros" e o erro de abertura.
- Só recurso gratuito com licença adequada e crédito. Origem desconhecida: marcar BLOQUEIO.
- Shoppings e salas são lugares dentro da cidade, sem teleporte. Fofoca continua escondida. O "Craudinho Códi" só simula.
- Não usar o vídeo de abertura antigo até o dono mandar outro.

**Segurança**
- Nunca colocar credencial, chave de assinatura ou dado pessoal no repositório nem mandar a serviço externo.
- Não abrir issue nem PR em repositório de terceiros. Não mexer no repositório `planilhadeControlePHP`.
