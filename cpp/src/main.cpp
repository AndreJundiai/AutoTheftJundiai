// Resenha Jundiaí — versão C++.
// Laço: entrada → máquina entrar/sair → física em passo fixo (Jolt) → mapa em blocos (threads) → câmera →
// desenho (raylib, shader de névoa) → HUD. Nada aloca dentro do laço nos quadros normais (provado nos testes);
// só os quadros em que um bloco do mapa entra/sai alocam (é carregamento) — o teste os separa.
//
// Modos:
//   atj                    mapa real de Jundiaí (Overture + relevo), começa no Empório da Resenha
//   atj --cidade-teste     cidade de teste (sem internet)
//   atj --teste N pasta    roteiro automático na cidade de teste (determinístico, sem internet)
//   atj --teste-mapa N p.  roteiro automático no MAPA REAL (precisa de internet na 1ª vez; depois usa o cache)
//   atj --teste-fisica     dirigibilidade em ladeiras (sem janela)
//   atj --teste-dados      confere a leitura dos dados do mapa (sem janela)
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "core/AllocCounter.hpp"
#include "core/EventBus.hpp"
#include "core/Log.hpp"
#include "core/Perfil.hpp"
#include "core/Ritmo.hpp"
#include "physics/Physics.hpp"
#include "world/World.hpp"
#include "map/MapConfig.hpp"
#include "map/Projection.hpp"
#include "map/Mobiliario.hpp"
#include "world/Clima.hpp"
#include "map/Cenario.hpp"
#include "map/Semente.hpp"
#include "map/Streamer.hpp"
#include "render/Ramos.hpp"
#include "render/Frustum.hpp"
#include "map/Terrain.hpp"
#include "render/Fog.hpp"
#include "render/Post.hpp"
#include "render/Ambiente.hpp"
#include "render/Efeitos.hpp"
#include "render/Ceu.hpp"
#include "render/Luzes.hpp"
#include "render/Letreiros.hpp"
#include "render/Gente.hpp"
#include "render/Multidao.hpp"
#include "render/Acessorios.hpp"
#include "ui/Titulo.hpp"
#include "ui/Escala.hpp"
#include "ui/Minimapa.hpp"
#include "ui/Toque.hpp"
#include "ui/HudJogo.hpp"
#include "live/Noticias.hpp"
#include "live/CenaReal.hpp"
#include "live/Acontecimentos.hpp"
#include "core/Entrada.hpp"
#include "core/CameraRig.hpp"
#include "ai/Semaforos.hpp"
#include "world/Emporio.hpp"
#include "render/Manchas.hpp"
#include <future>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include "render/Hud.hpp"
#include "render/Shadow.hpp"
#include "render/Timecyc.hpp"
#include "game/Player.hpp"
#include "game/Salvo.hpp"
#include "game/Comercio.hpp"
#include "game/CentroCompras.hpp"
#include "render/Pintura.hpp"
#include "game/Vehicle.hpp"
#include "game/AvisoSaude.hpp"
#include "game/EnterExit.hpp"
#include "game/Guia.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/NavCalcadas.hpp"
#include "ai/Traffic.hpp"
#include "ai/Corpos.hpp"
#include "ai/Peds.hpp"
#include "ai/Percepcao.hpp"
#include "game/Frota.hpp"
#include "game/Missions.hpp"
#include "game/PlacesIndex.hpp"
#include "game/Moradores.hpp"
#include "ui/Caderno.hpp"
#include "ui/Celular.hpp"
#include "world/Bichos.hpp"
#include "world/Pets.hpp"
#include "world/Regioes.hpp"
#include "tools/TempoTeste.hpp"
#include "tools/RoteiroBriga.hpp"
#include "tools/RoteiroPolicia.hpp"
#include "game/Policia.hpp"
#include "game/Transicao.hpp"
#include "game/Hospital.hpp"
#include "game/Portas.hpp"
#include "game/Salas.hpp"
#include "game/Aeroporto.hpp"
#include "game/Cemiterio.hpp"
#include "game/Convivio.hpp"
#include "game/Culto.hpp"
#include "game/PredioRua.hpp"
#include "game/Radio.hpp"
#include "tools/RoteiroCasas.hpp"
#include "tools/RoteiroConvivio.hpp"
#include "tools/RoteiroPrisao.hpp"
#include "tools/RoteiroImoveis.hpp"
#include "tools/RoteiroTrabalhos.hpp"
#include "tools/RoteiroCarona.hpp"
#include "game/Carona.hpp"
#include "game/Programador.hpp"
#include "ui/Notebook.hpp"
#include "ui/Passatempos.hpp"
#include "tools/RoteiroColecao.hpp"
#include "tools/RoteiroEventos.hpp"
#include "tools/RoteiroEvolucao.hpp"
#include "tools/RoteiroLazer.hpp"
#include "tools/RoteiroInspetor.hpp"
#include "tools/RoteiroNado.hpp"
#include "tools/RoteiroQueda.hpp"
#include "tools/RoteiroPassatempos.hpp"
#include "tools/RoteiroProgramador.hpp"
#include "tools/RoteiroShopping.hpp"
#include "tools/RoteiroCelular.hpp"
#include "tools/DepuraNpcs.hpp"
#include "tools/MedidaNpcs.hpp"
#include "tools/RoteiroNpcs.hpp"
#include "tools/RoteiroAeroporto.hpp"
#include "tools/RoteiroViagem.hpp"
#include "ui/ListaCidades.hpp"
#include "tools/RoteiroPassagem.hpp"
#include "viagem/TravelManager.hpp"
#include "tools/RoteiroIgreja.hpp"
#include "tools/RoteiroRadio.hpp"
#include "tools/RoteiroHospital.hpp"
#include "ui/Painel.hpp"
#include "world/Serra.hpp"
#include "tools/RoteiroCaso.hpp"
#include "ui/MapaInicio.hpp"
#include "ui/Pausa.hpp"
#include "ui/PainelEfeitos.hpp"
#include "ui/Diario.hpp"
#include "ui/Abertura.hpp"
#include "ui/Creditos.hpp"
#include "game/Taxi.hpp"
#include "game/Timbres.hpp"
#include "game/Trabalhos.hpp"
#include "game/NamedNpcs.hpp"
#include "game/Interiores.hpp"
#include "game/Colecao.hpp"
#include "game/EventosRua.hpp"
#include "game/Evolucao.hpp"
#include "game/Lazer.hpp"
#include "game/ParqueVivo.hpp"
#include "game/EmporioVivo.hpp"
#include "game/LagoVivo.hpp"
#include "game/VidaRoca.hpp"
#include "tools/RoteiroRoca.hpp"
#include "tools/RoteiroJogada.hpp"
#include "tools/RoteiroPreso.hpp"
#include "tools/RoteiroRelogio.hpp"
#include "tools/RoteiroHud.hpp"
#include "game/Relogio.hpp"
#include "tools/RoteiroSobreposto.hpp"
#include "game/Socorro.hpp"
#include "tools/RoteiroAtropelo.hpp"
#include "tools/RoteiroBatidas.hpp"
#include "tools/RoteiroTombos.hpp"
#include "tools/RoteiroObjetos.hpp"
#include "tools/RoteiroPedreira.hpp"
#include "world/Pedreira.hpp"
#include "tools/RoteiroMovimento.hpp"
#include "game/Tombo.hpp"
#include "game/Dificuldade.hpp"
#include "physics/Raspao.hpp"
#include "world/Faiscas.hpp"
#include "world/Pneus.hpp"
#include "world/Poeira.hpp"
#include "ui/Reacao.hpp"
#include "world/Objetos.hpp"
#include "world/Explosoes.hpp"
#include "game/Detonacao.hpp"
#include "tools/RoteiroLojas.hpp"
#include "tools/RoteiroLugares.hpp"
#include "game/VidaRua.hpp"
#include "game/Elenco.hpp"
#include "net/Http.hpp"
#include <atomic>
#include "platform/Plataforma.hpp"
#include "platform/Aparelho.hpp"
#include "platform/Malhas.hpp"
#include "platform/Memoria.hpp"
#include "core/Controle.hpp"
#include "audio/Som.hpp"
#include "audio/Voz.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <array>
#include <utility>

using JPH::RVec3;

int testeDados(); // tools/TesteDados.cpp
int testeFofoca(); // tools/TesteFofoca.cpp
int testeViagem(const std::string &configuracao, const std::string &pastaCidades, const std::string &so); // tools/TesteViagem.cpp
int testeFisica(); // tools/TesteFisica.cpp
int testePedreira(); // tools/TestePedreira.cpp
int testePeoes(); int testeCinema(const char *endereco); int projetarFilme(const char *id, const char *saida, const char *quando); int testeShopping(); // tools/TestePeoes.cpp e TesteShopping.cpp
int testeSemente(bool mapa); // tools/TesteSemente.cpp
int testeAnimacao(const char *pasta, const char *pessoas, int parte); // tools/TesteAnimacao.cpp
using Ui::gUi; using Ui::uiW; using Ui::uiH; using Ui::escalaUi;

/** Arquivo de dados: no PC em assets/ ao lado do executável (jogo empacotado) ou na pasta do repositório; no celular, dentro do APK. */
static std::string arquivo(const char *nome, const char *pastaRepo) { return Plataforma::arquivoDados(nome, pastaRepo); }



/** Placa marrom de turismo (padrão brasileiro) com o nome do lugar, como textura (criada no início). */
static Texture2D signTexture(const std::string &l1, const std::string &l2) {
  Image im = GenImageColor(512, 192, Color{107, 62, 31, 255});
  ImageDrawRectangleLinesEx(&im, Rectangle{8, 8, 496, 176}, 6, RAYWHITE);
  const int w1 = MeasureText(l1.c_str(), 46);
  ImageDrawText(&im, l1.c_str(), 256 - w1 / 2, l2.empty() ? 72 : 46, 46, RAYWHITE);
  if (!l2.empty()) { const int w2 = MeasureText(l2.c_str(), 26); ImageDrawText(&im, l2.c_str(), 256 - w2 / 2, 112, 26, Color{255, 230, 180, 255}); }
  Texture2D t = LoadTextureFromImage(im); UnloadImage(im);
  return t;
}



/** Jogo salvo (texto simples ao lado do executável; no celular, na pasta interna do app): missão, dinheiro e lugares visitados. */
static float menorSirene(float a, float b) { return a < 0 ? b : b < 0 ? a : std::min(a, b); } // viatura ou ambulância, a mais perto
static std::string arquivoSave() { return Plataforma::pastaGravavel() + "atj-save.txt"; }
/** Opções do menu (qualidade -1 = AUTOMÁTICO, 0..3; e som), ao lado do jogo salvo. Sem arquivo = automático. */
static std::string arquivoOpcoes() { return Plataforma::pastaGravavel() + "atj-opcoes.txt"; }
/** Casos da fofoca já jogados (um número): arquivo próprio, o jogo salvo das missões não muda. */
static std::string arquivoFofoca() { return Plataforma::pastaGravavel() + "atj-fofoca.txt"; }
static bool verMarcador = true; // coluna de luz e distância do destino da missão (opção do diário)
static bool efeitosReduzidos = false; // opção do menu: menos tremor de câmera e clarão de dano
static int mundoN = 1; // número do mundo (map/Semente): sempre o 1; ATJ_MUNDO troca nos testes
static void lerOpcoes(int &escolha, bool &som) {
  if (FILE *f = std::fopen(arquivoOpcoes().c_str(), "r")) {
    int q = escolha, s = som ? 1 : 0, m = 1, e = 0, d = Dificuldade::NORMAL;
    if (std::fscanf(f, "qualidade=%d som=%d marcador=%d reduzido=%d dificuldade=%d", &q, &s, &m, &e, &d) >= 1) { Dificuldade::escolher(d); efeitosReduzidos = e != 0; verMarcador = m != 0; escolha = std::clamp(q, -1, 3); som = s != 0; }
    std::fclose(f);
  }
}
static void gravarOpcoes(int escolha, bool som) {
  if (FILE *f = std::fopen(arquivoOpcoes().c_str(), "w")) { std::fprintf(f, "qualidade=%d som=%d marcador=%d reduzido=%d dificuldade=%d\n", escolha, som ? 1 : 0, verMarcador ? 1 : 0, efeitosReduzidos ? 1 : 0, Dificuldade::escolhido); std::fclose(f); }
}

static void screenshot(const char *dir, const char *name) {
  Image im = LoadImageFromScreen();
  ExportImage(im, TextFormat("%s/%s", dir, name));
  UnloadImage(im);
}

int main(int argc, char **argv) {
  Log::iniciar(ATJ_VERSAO); // logs/atj-<data>.log (ver core/Log.hpp): antes de tudo, para pegar também o log do raylib
  if (argc >= 2 && std::strcmp(argv[1], "--teste-fisica") == 0) { const int r = testeFisica(); Log::encerrar(); return r; }
  if (argc >= 2 && std::strcmp(argv[1], "--teste-cinema") == 0) { Http::init(); const int r = testeCinema(argc > 2 ? argv[2] : nullptr); Http::shutdown(); Log::encerrar(); return r; }
  if (argc >= 4 && std::strcmp(argv[1], "--filme") == 0) { const int r = projetarFilme(argv[2], argv[3], argc > 4 ? argv[4] : nullptr); Log::encerrar(); return r; }
  if (argc >= 2 && std::strcmp(argv[1], "--teste-shopping") == 0) { const int r = testeShopping(); Log::encerrar(); return r; }
  if (argc >= 2 && std::strcmp(argv[1], "--teste-peoes") == 0) { const int r = testePeoes(); Log::encerrar(); return r; }
  if (argc >= 2 && (std::strcmp(argv[1], "--teste-semente") == 0 || std::strcmp(argv[1], "--teste-mundo") == 0)) { const int r = testeSemente(argv[1][8] == 'm'); Log::encerrar(); return r; }
  if (argc >= 2 && std::strcmp(argv[1], "--teste-pedreira") == 0) { const int r = testePedreira(); Log::encerrar(); return r; }
  if (argc >= 2 && std::strcmp(argv[1], "--teste-fofoca") == 0) { const int r = testeFofoca(); Log::encerrar(); return r; }
  if (argc >= 3 && std::strcmp(argv[1], "--teste-animacao") == 0) { const int r = testeAnimacao(argv[2], std::getenv("ATJ_PESSOAS") ? std::getenv("ATJ_PESSOAS") : ATJ_ASSETS "/models/pessoas", argc >= 4 ? std::atoi(argv[3]) : 0); Log::encerrar(); return r; }
  if (argc >= 2 && std::strcmp(argv[1], "--teste-viagem") == 0) { const int r = testeViagem(arquivo("viagem.json", ATJ_MISSOES), arquivo("cidades", ATJ_MISSOES), argc > 2 ? argv[2] : ""); Log::encerrar(); return r; }
  const bool testeDadosModo = argc >= 2 && std::strcmp(argv[1], "--teste-dados") == 0;
  if (testeDadosModo) { Http::init(); const int r = testeDados(); Http::shutdown(); Log::encerrar(); return r; }
  const bool testeCidade = argc >= 3 && std::strcmp(argv[1], "--teste") == 0;
  const bool testeMapa = argc >= 3 && std::strcmp(argv[1], "--teste-mapa") == 0;
  const bool testeMissoes = argc >= 3 && std::strcmp(argv[1], "--teste-missoes") == 0;
  const bool testeFotos = argc >= 3 && std::strcmp(argv[1], "--fotos-lugares") == 0; // uma foto do alto de cada lugar do Guia
  const bool teste = testeCidade || testeMapa || testeMissoes || testeFotos;
  const bool cidadeTeste = testeCidade || (argc >= 2 && std::strcmp(argv[1], "--cidade-teste") == 0);
  const float testeSeg = teste ? float(std::atof(argv[2])) : 0;
  const char *saida = argc >= 4 ? argv[3] : ".";

  // ---- opções do menu (gravadas em atj-opcoes.txt): GRÁFICOS baixo/médio/alto e SOM ----
  // baixo = como o preset "baixo" do jogo JS no celular (cena em ~400 linhas, sem sombra, neblina perto, menos gente);
  // médio = padrão do celular (~560 linhas, sem sombra); alto = padrão do PC (tela cheia, sombra do sol).
  // ATJ_LEVE=1 força o baixo e ATJ_LEVE=0 o alto (testes e comparação).
  // sem escolha no menu (AUTOMÁTICO), o ponto de partida vem do aparelho (platform/Aparelho) e o jogo desce se não aguentar.
  int escolha = -1; bool somLigado = true; // -1 = automático
  lerOpcoes(escolha, somLigado); if (teste) { mundoN = 1; const char *d = std::getenv("ATJ_DIFICULDADE"); Dificuldade::escolher(d ? std::atoi(d) : Dificuldade::NORMAL); }
  if (const char *n = std::getenv("ATJ_MUNDO")) mundoN = std::clamp(std::atoi(n), 1, Semente::MAX);
  if (const char *lv = std::getenv("ATJ_LEVE")) escolha = lv[0] != '0' ? 0 : 2;
  if (const char *q = std::getenv("ATJ_QUALIDADE")) escolha = std::clamp(std::atoi(q), -1, 3); // 0 baixo, 1 médio, 2 alto, 3 ultra
  if (teste && escolha < 0 && !std::getenv("ATJ_QUALIDADE")) escolha = Plataforma::celular() ? 1 : 2; // testes não dependem da máquina
  SetConfigFlags((teste ? 0 : FLAG_VSYNC_HINT) | FLAG_WINDOW_RESIZABLE);
  int telaW = 1280, telaH = 720; // ATJ_TELA=2340x1080: janela do tamanho da tela de um celular (com ATJ_CELULAR, para comparar)
  if (const char *t = std::getenv("ATJ_TELA")) std::sscanf(t, "%dx%d", &telaW, &telaH);
  Malhas::instalar(); // modelos compactados do pacote do navegador
  InitWindow(telaW, telaH, "Resenha Jundiaí");
  const Aparelho::Ficha aparelho = Aparelho::ler();
  int autoQ = Aparelho::qualidadeInicial(aparelho), qualidade = escolha < 0 ? autoQ : escolha; // qualidade = a que vale agora
  Log::info("RJ: aparelho: %.1f GB, %d nucleos, %s; qualidade automatica %d, em uso %d%s", double(aparelho.memoriaGB), aparelho.nucleos, aparelho.placa, autoQ, qualidade, escolha < 0 ? " (automatico)" : "");
  SetExitKey(KEY_NULL); // Esc pausa (ui/Pausa); fechar é pelo menu ou pela janela
  ChunkBuilder::semMalhas = teste && std::getenv("ATJ_SEM_MALHAS") != nullptr;
  Http::init();
  if (!teste) { Som::init(); Som::ligar(somLigado); }

  Memoria::etapa("placa de vídeo pronta");
  Alloc::install(); // pool do Jolt + contador: ANTES de criar o mundo físico (toda memória do Jolt vem da arena)
  Physics phys;
  const Color SKY{165, 196, 222, 255};
  Ceu::Estado ceu; Ceu::load(ceu);
  Luzes::Estado luzes; Luzes::load(luzes);
  Letreiros letreiros;
  Fog::State fog = Fog::load(SKY, 1.f / 520.f, Fog::nivel(qualidade)); // densidade da névoa: ver aplicarQualidade
  Material carMat = LoadMaterialDefault();
  carMat.shader = fog.sh;
  Material sombraMat = LoadMaterialDefault(); // carros na passada da sombra
  sombraMat.shader = fog.depth;
  Ramos::Estado ramos; Ramos::carregar(ramos);
  Shadow::State sombra; Shadow::load(sombra);
  Manchas::State manchas; Manchas::load(manchas);
  bool sombraOn = true; float linhasCena = 0; // ver aplicarQualidade
  Post::State post; Post::load(post); Ambiente::Estado ambiente; Ambiente::carregar(ambiente); Efeitos::Estado efeitos;
  const bool posOn = !(std::getenv("ATJ_FILTRO") && std::getenv("ATJ_FILTRO")[0] == '0'); // filtro de cor (PC fraco: ATJ_FILTRO=0)
  Hud::Fontes fontes = Hud::load(arquivo("fonts/Inter-SemiBold.otf", ATJ_MISSOES).c_str(), arquivo("fonts/Inter-Bold.otf", ATJ_MISSOES).c_str());
  // hora do dia: jogo novo começa de manhã (game/Relogio.hpp); os testes e capturas, às 15:30; ATJ_HORA fixa
  float hora = std::getenv("ATJ_HORA") ? float(std::atof(std::getenv("ATJ_HORA"))) : teste ? 15.5f : Relogio::HORA_INICIAL;
  const bool horaFixa = std::getenv("ATJ_HORA") != nullptr;

  // ---- Guia de Jundiaí (mesmo JSON do jogo web) e placas de turismo ----
  Guia guia;
  guia.load(arquivo("LugaresJundiai.json", ATJ_DATA));
  Nomes nomes; nomes.carregar(arquivo("fofoca/nomes.json", ATJ_MISSOES)); // placas com nomes fictícios
  CentroCompras shopping; float tShopping = 0; if (!shopping.carregar(arquivo("shoppings.json", ATJ_MISSOES), arquivo("cinema", ATJ_MISSOES) + "/", !teste)) TraceLog(LOG_WARNING, "RJ: shoppings.json não encontrado: shoppings só por fora");
  Interiores interiores; // prédios exploráveis perto do Empório (tipos em src/map/interiores.json)
  if (!interiores.carregar(arquivo("interiores.json", ATJ_DATA), qualidade == 0)) TraceLog(LOG_WARNING, "RJ: interiores.json não encontrado: prédios fechados");
  Convivio convivio; convivio.carregar(arquivo("interiores.json", ATJ_DATA), interiores); // o que as pessoas dizem e fazem em cada lugar
  ParqueVivo parques; // parques vivos perto do Empório (src/map/parques.json): pista, bancos e gente
  if (!parques.carregar(arquivo("parques.json", ATJ_DATA))) TraceLog(LOG_WARNING, "RJ: parques.json não encontrado: parques sem gente");
  std::vector<Texture2D> signTex;
  // a fonte padrão do raylib não tem acentos: placa em MAIÚSCULAS sem acento (ex.: ESTACAO JUNDIAI)
  auto placa = [](const std::string &t) { std::string u = Guia::semAcento(t); for (char &ch : u) ch = char(std::toupper((unsigned char)ch)); return u; };
  for (const Lugar &l : guia.lugares) signTex.push_back(signTexture(placa(l.placa1.empty() ? l.nome : l.placa1), placa(l.placa2)));

  // ---- mundo: mapa real em blocos (padrão) ou cidade de teste ----
  Projection proj(MapConfig::INICIO_LON, MapConfig::INICIO_LAT);
  Terrain ter(proj);
  // índice dos lugares do Guia na cidade inteira (thread): já no título, para o mapa de partida mostrar os lugares
  PlacesIndex lugaresIdx(proj, guia);
  Celular cel; cel.carregar(arquivo("celular.json", ATJ_MISSOES));
  Culto culto; if (culto.carregar(arquivo("igreja.json", ATJ_MISSOES), arquivo("radio", ATJ_MISSOES) + "/")) culto.lugarNoIndice = lugaresIdx.nomear(culto.procurar());
  Aeroporto aero; if (aero.carregar(arquivo("aeroporto.json", ATJ_MISSOES))) { aero.lugarNoIndice = lugaresIdx.nomear(aero.procurarNomes()); lugaresIdx.pistaDe(aero.lugarNoIndice); }
  lugaresIdx.publicos(&interiores.catalogo());
  Carona carona; carona.carregar(arquivo("celular.json", ATJ_MISSOES)); char missaoCarona[90] = "";
  Quedas quedas; quedas.carregar(arquivo("quedas.json", ATJ_MISSOES)); Cemiterio cemiterio; cemiterio.lugarNoIndice = lugaresIdx.nomear(quedas.nomesCemiterio()); bool lembrouQueda = false; int ultimoEnterro = 0, ruinaVista = -1; Vector3 ondaQueda{}; bool temOnda = false;
  Programador prog; prog.carregar(arquivo("claudio.json", ATJ_MISSOES)); Notebook notebook; Passatempos bar; bar.carregar(arquivo("economia.json", ATJ_MISSOES)); Colecao colecao; colecao.carregar(arquivo("economia.json", ATJ_MISSOES), guia); EventosRua eventos; eventos.carregar(arquivo("economia.json", ATJ_MISSOES), arquivo("radio", ATJ_MISSOES) + "/"); Evolucao evolui; Treino treino; int treinosHoje = 0, diaTreino = -1; Lazer lazer; lazer.carregar(arquivo("economia.json", ATJ_MISSOES)); colecao.criar(fog.sh); eventos.criar(fog.sh, phys); lazer.criar(fog.sh); char oficioTxt[110] = "";
  Trabalhos trab; trab.carregar(arquivo("trabalhos.json", ATJ_MISSOES));
  Imoveis imoveis; if (imoveis.carregar(arquivo("imoveis.json", ATJ_MISSOES))) imoveis.procurarRuas(lugaresIdx);
  if (!cidadeTeste) lugaresIdx.start();
  // ponto de partida: o Empório da Resenha (0, 0) ou o endereço escolhido no mapa de partida (ui/MapaInicio)
  bool inicioPadrao = true; float inicioX = 0, inicioZ = 0; char inicioNome[96] = "";
  { float cx, cz; proj.toXZ(MapConfig::CENTRO_LON, MapConfig::CENTRO_LAT, cx, cz); Fog::centro(fog, cx, cz); } // mosaico português no Centro
  // cidade de viagem (viagem/TravelManager): escolhida no balcão do aeroporto; o jogo salvo lá continua lá; ATJ_CIDADE=<id> começa nela (testes). Nulo = Jundiaí
  TravelManager viagem; if (!cidadeTeste) viagem.carregar(arquivo("viagem.json", ATJ_MISSOES), arquivo("cidades", ATJ_MISSOES)); const CityGenerator *cidade = nullptr; aero.ligar(viagem);
  if (const char *id = std::getenv("ATJ_CIDADE")) viagem.comecarEm(proj, viagem.acharId(id));
  std::vector<std::unique_ptr<MapaInicio::Tela>> telasMapa; // fechadas, esperando o último download acabar (nunca se espera por elas: ver Tela::encerrar)
  std::unique_ptr<Streamer> mapa;
  World world;
  bool usaMapa = !cidadeTeste;
  // ---- tela de título (fora dos testes): o mapa carrega por trás; JOGAR quando o primeiro bloco estiver pronto ----
  const bool comTitulo = !teste && usaMapa;
  Titulo::Estado tit; Titulo::iniciar(tit);
  int missaoSave = -1; bool novoJogo = false;
  Pedreira pedreira; // depois do mapa na declaração: para antes dele
  std::atomic<bool> domFalhou{false}; std::future<DomPose> domFut; DomPose domPose;
  if (Salvo::Dados d; Salvo::ler(arquivoSave(), d)) { missaoSave = d.missao; if (!teste) { viagem.abrir(d.viagem); viagem.comecarEm(proj, viagem.aqui()); } }
#if defined(__EMSCRIPTEN__)
  constexpr bool podeSair = false; // no navegador, quem fecha é a aba
#else
  constexpr bool podeSair = true;
#endif
  const auto nomeQualidade = [&] {
    static const char *N[4] = {"BAIXO", "MÉDIO", "ALTO", "ULTRA"}, *A[4] = {"AUTO (BAIXO)", "AUTO (MÉDIO)", "AUTO (ALTO)", "AUTO (ULTRA)"};
    return escolha < 0 ? A[qualidade] : N[qualidade];
  };
  const auto trocarQualidade = [&] { escolha = escolha == 3 ? -1 : escolha + 1; qualidade = escolha < 0 ? autoQ : escolha; gravarOpcoes(escolha, somLigado); };
  Creditos creditos; bool vendoCreditos = false;
  auto quadroTitulo = [&](float prog, const char *txt, bool pronto, bool falhou = false) {
    Plataforma::progresso(pronto ? 100 : int(prog * 100), pronto ? "Jundiaí está pronta" : txt);
    BeginDrawing(); ClearBackground(BLACK); BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi});
    const Titulo::Acao a = Titulo::quadro(tit, fontes, uiW(), uiH(), gUi, std::min(GetFrameTime(), 0.05f), prog, txt, pronto, missaoSave,
                                          nomeQualidade(), somLigado ? "LIGADO" : "DESLIGADO", falhou, escolha < 0 && qualidade == 0 ? "Gráficos no BAIXO para rodar bem neste aparelho: a imagem fica menos nítida. Para mudar, toque em GRÁFICOS." : nullptr);
    if (tit.creditos) { if (!vendoCreditos) { creditos.abrir(arquivo("textos/", ATJ_MISSOES)); vendoCreditos = true; } else if (!creditos.quadro(fontes, uiW(), uiH(), gUi)) tit.creditos = vendoCreditos = false; }
    EndMode2D(); EndDrawing();
    if (a == Titulo::Acao::QUALIDADE) trocarQualidade();
    if (a == Titulo::Acao::SOM) { somLigado = !somLigado; Som::ligar(somLigado); gravarOpcoes(escolha, somLigado); }
    return a;
  };
  if (usaMapa) {
    // tela de carregamento: relevo da origem (altura 0 = ponto inicial) e o 1º bloco, sem travar a janela
    gUi = escalaUi();
    // tela de carregamento com a fonte do jogo, no mesmo espaço lógico do HUD (legível no celular)
    auto carregando = [&](const char *linha2) {
      BeginDrawing(); ClearBackground(Color{11, 16, 32, 255}); BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi});
      Hud::textoCentro(fontes.bold, cidade ? TextFormat("Carregando %s", cidade->receita().nome.c_str()) : "Carregando Jundiaí", uiW() / 2, uiH() * 0.38f, 26, Color{255, 212, 0, 255});
      Hud::textoCentro(fontes.reg, cidade ? "cidade inspirada na real, construída pelo jogo" : "ruas, prédios e relevo", uiW() / 2, uiH() * 0.38f + 38, 15, RAYWHITE);
      if (linha2) Hud::textoCentro(fontes.reg, linha2, uiW() / 2, uiH() * 0.38f + 64, 14, Color{200, 200, 200, 255});
      EndMode2D(); EndDrawing();
    };
    if (comTitulo) { EnableCursor(); quadroTitulo(0.02f, "relevo da cidade", false); } else carregando(nullptr);
    Memoria::etapa("título: baixando o mapa");
    // sem internet: a frase diz o motivo e o botão tenta de novo (e o jogo também tenta sozinho)
    const auto semMapa = [] { const long c = Http::ultimoErro(); return c ? TextFormat("O mapa de Jundiaí não baixou: o servidor do mapa respondeu com erro %ld. Tentando de novo sozinho…", c) : "O mapa de Jundiaí não baixou: o servidor do mapa não respondeu. Confira a internet. Tentando de novo sozinho…"; };
    // sem o relevo daqui, a cidade inteira sairia na altura errada: o título espera. Numa thread, porque no navegador a principal não pode baixar nada (Http::get devolve 0 nela)
    if (!comTitulo) ter.ensure(-60, -60, 60, 60);
    for (bool temRelevo = !comTitulo; !temRelevo && !WindowShouldClose();) {
      std::future<bool> relevo = std::async(std::launch::async, [&] { Alloc::threadDeFundo(); return ter.ensure(-60, -60, 60, 60); });
      while (relevo.wait_for(std::chrono::seconds(0)) != std::future_status::ready && !WindowShouldClose()) quadroTitulo(0.02f, "relevo da cidade", false);
      temRelevo = relevo.get();
      for (const double ate = GetTime() + 10; !temRelevo && GetTime() < ate && !WindowShouldClose();) if (quadroTitulo(0.02f, semMapa(), false, true) == Titulo::Acao::TENTAR) break;
    }
    ter.setOrigin();
    if (!std::getenv("ATJ_SEM_MOBILIARIO")) Mobiliario::carregar(arquivo("models/rua", ATJ_MISSOES), qualidade == 0); // antes das threads: depois é só leitura
    Cenario::comRamos = qualidade >= 1;
    mapa = std::make_unique<Streamer>(phys, proj, ter); mapa->setSincrono(teste && std::getenv("ATJ_SEM_DESENHO") != nullptr); // threads conforme os núcleos
    mapa->setMundo(std::uint32_t(mundoN)); mapa->exigirInteiro = comTitulo;
    if (!cidade && (!teste || std::getenv("ATJ_PEDREIRA"))) pedreira.iniciar(*mapa, std::uint32_t(mundoN)); // antes dos blocos: o relevo dali afunda antes de montar
    mapa->prebaixar(0, 0); // a rede já baixa os 3×3 blocos enquanto o acharDom roda
    mapa->setGuia(&guia); mapa->setNomes(&nomes);
    if (!interiores.catalogo().tipos.empty()) mapa->setInteriores(&interiores.catalogo());
    mapa->setParques(&parques.catalogo());
    if (!cidade && !std::getenv("ATJ_SEM_SHOPPING")) mapa->setShoppings(&shopping.dados); // os shoppings abrem por dentro, no lugar deles
    // Empório da Resenha: acha o lugar pelas ruas (baixa o tile de ruas na 1ª vez) ANTES dos blocos de perto, que já saem com
    // o relevo nivelado e sem os prédios genéricos ali. Numa thread: o título continua respondendo.
    bool domSemRede = false; double domDeNovo = 0; // a rede falhou no meio da procura: procura de novo, senão o Empório não existiria nesta partida
    const auto procurarDom = [&] { domSemRede = false; domFut = std::async(std::launch::async, [&] { Alloc::threadDeFundo(); Http::falhouAqui() = false; const DomPose p = mapa->acharDom(0, 0); domFalhou = Http::falhouAqui(); return p; }); };
    procurarDom();
    auto domPronto = [&] {
      if (domFut.valid() && domFut.wait_for(std::chrono::seconds(0)) == std::future_status::ready) { domPose = domFut.get(); domSemRede = comTitulo && !domPose.ok && domFalhou; domDeNovo = GetTime() + 10; }
      if (domSemRede && GetTime() > domDeNovo) procurarDom();
      return !domFut.valid() && !domSemRede;
    };
    // abertura feita em código (6,5 s, dá para pular) enquanto o mapa já vai chegando por trás
    if (comTitulo && !(std::getenv("ATJ_ABERTURA") ? std::getenv("ATJ_ABERTURA")[0] == '0' : std::getenv("ATJ_DEMO") != nullptr)) {
      Abertura ab;
      for (bool segue = true; segue && !WindowShouldClose();) {
        if (domPronto() && !mapa->ready(0, 0)) mapa->update(0, 0);
        BeginDrawing(); BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi});
        segue = ab.quadro(tit, fontes, uiW(), uiH(), std::min(GetFrameTime(), 0.05f));
        EndMode2D(); EndDrawing();
        if (const char *demo = std::getenv("ATJ_DEMO")) { static int q = 0; if (ab.t > 1.2f + float(q) * 2.4f) screenshot(demo, TextFormat("abertura-%d.png", q++)); }
      }
    }
    const double t0 = GetTime();
    // liga a cidade de viagem: o jogador começa na frente do aeroporto dela. As missões e as notícias esperam em Jundiaí.
    const auto irParaCidade = [&] {
      cidade = viagem.cidade(); if (!cidade) return; while (!cidade->pronta()) { viagem.passo(); std::this_thread::sleep_for(std::chrono::milliseconds(2)); } // no título ela já chega pronta
      mapa->setCidade(cidade); lugaresIdx.setCidade(cidade); culto.fora = true; aero.foraDeCasa = true; // o nome do terminal entra em `mudar`, com a física pronta
      const Vector2 q = cidade->chegada(); inicioPadrao = false; inicioX = q.x; inicioZ = q.y; std::snprintf(inicioNome, sizeof inicioNome, "%s", cidade->receita().nome.c_str());
    };
    // título: fica até o jogador apertar JOGAR (sem prazo: no celular a 1ª vez pode levar minutos baixando o mapa)
    bool jogar = false;
    while (comTitulo && !jogar && !WindowShouldClose()) {
      viagem.passo(); const CityGenerator *const cv = viagem.cidade();
      const bool pronto = domPronto() && (cv ? cv->pronta() : mapa->ready(0, 0));
      if (!pronto && domPronto()) mapa->update(0, 0);
      const float seg = float(GetTime() - t0);
      const float prog = pronto ? 1.f : cv ? cv->progresso() : std::min(0.95f, 0.05f + 0.9f * float(mapa->chunks()) / 9.f);
      const bool falhou = !pronto && !cv && (domSemRede || mapa->falhou());
      const char *txt = falhou ? semMapa() : cv ? TextFormat("Preparando %s: %s", cv->receita().nome.c_str(), CityGenerator::nomeEtapa(cv->etapa())) : seg > 90 ? "Ainda carregando Jundiaí. A internet pode estar lenta." : "Carregando as ruas de Jundiaí";
      Titulo::Acao a = quadroTitulo(prog, txt, pronto, falhou);
      if (a == Titulo::Acao::TENTAR) { mapa->tentarDeNovo(); if (domSemRede) procurarDom(); continue; }
      // ATJ_DEMO=pasta: capturas do título e da introdução e entra sozinho (conferir sem tocar na tela)
      if (const char *demo = std::getenv("ATJ_DEMO")) {
        static float tPronto = -1; static bool f0 = false;
        if (!f0 && seg > 1.f) { f0 = true; screenshot(demo, "titulo-carregando.png"); }
        if (pronto && tPronto < 0) tPronto = seg;
        if (pronto && seg - tPronto > 2.f) { screenshot(demo, "titulo.png"); a = Titulo::Acao::JOGAR; }
      }
      if (a == Titulo::Acao::NOVO && cv) { Salvo::apagar(arquivoSave()); novoJogo = true; missaoSave = -1; viagem.recomecar(); continue; } // jogo novo começa em Jundiaí: o título espera o mapa de lá
      if (a == Titulo::Acao::JOGAR && cv) { irParaCidade(); jogar = true; break; }
      if (a == Titulo::Acao::JOGAR || a == Titulo::Acao::NOVO) {
        // mapa de partida (estilo app de mapa, com os dados do jogo): escolher o endereço onde começar
        bool voltar = false;
        Memoria::etapa("mapa de partida");
        {
          telasMapa.push_back(std::make_unique<MapaInicio::Tela>(fontes, guia, lugaresIdx, proj, arquivo("mapa.json", ATJ_MISSOES).c_str()));
          MapaInicio::Tela &tela = *telasMapa.back();
          while (!WindowShouldClose()) {
            if (domPronto()) mapa->update(0, 0); // o bloco do Empório continua chegando por trás
            BeginDrawing(); BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi});
            const MapaInicio::Acao am = tela.quadro(uiW(), uiH(), gUi, std::min(GetFrameTime(), 0.05f));
            EndMode2D(); EndDrawing();
            if (const char *demo = std::getenv("ATJ_DEMO")) if (const char *f = tela.fotoPedida()) screenshot(demo, f);
            if (am == MapaInicio::Acao::VOLTAR) { voltar = true; break; }
            if (am == MapaInicio::Acao::JOGAR) {
              inicioPadrao = tela.padrao();
              if (!inicioPadrao) {
                proj.toXZ(tela.lon(), tela.lat(), inicioX, inicioZ);
                std::snprintf(inicioNome, sizeof inicioNome, "%s", tela.nome());
                mapa->prebaixar(inicioX, inicioZ); // a rede já baixa os blocos de lá durante a introdução
                TraceLog(LOG_INFO, "RJ: partida em %s (%.5f, %.5f) = %.0f, %.0f m", inicioNome, tela.lat(), tela.lon(), inicioX, inicioZ);
              }
              break;
            }
          }
          tela.encerrar();
        }
        if (voltar) continue; // de volta ao título (nada apagado)
        if (a == Titulo::Acao::NOVO) { Salvo::apagar(arquivoSave()); novoJogo = true; missaoSave = -1; }
        jogar = true;
        Memoria::etapa("introdução");
        if (missaoSave < 0) { // jogo novo: introdução em cartelas (o mapa continua chegando por trás)
          float ti = 0;
          while (!WindowShouldClose()) {
            if (domPronto()) mapa->update(inicioX, inicioZ);
            BeginDrawing(); BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi});
            bool fim = Titulo::intro(ti, fontes, uiW(), uiH(), std::min(GetFrameTime(), 0.05f));
            EndMode2D(); EndDrawing();
            if (const char *demo = std::getenv("ATJ_DEMO")) { static bool f1 = false; if (!f1 && ti > 1.4f) { f1 = true; screenshot(demo, "intro.png"); } if (ti > 2.f) fim = true; }
            if (fim) break;
          }
        }
      }
    }
    if (domFut.valid()) { domFut.wait(); domPronto(); } // testes: sem título, espera aqui
    if (!comTitulo) irParaCidade();
    while (!comTitulo && !mapa->ready(inicioX, inicioZ) && GetTime() - t0 < 120 && !WindowShouldClose()) {
      mapa->update(inicioX, inicioZ);
      carregando("só um instante");
    }
    // partida escolhida no mapa: espera o bloco de lá (o do Empório já chegou no título)
    while (comTitulo && !inicioPadrao && !mapa->ready(inicioX, inicioZ) && !WindowShouldClose()) {
      mapa->update(inicioX, inicioZ);
      const double seg = GetTime() - t0;
      carregando(TextFormat("indo para %s", inicioNome));
      if (seg > 600 && !cidade) { TraceLog(LOG_WARNING, "RJ: o bloco da partida escolhida não chegou: começa no Empório"); inicioPadrao = true; inicioX = inicioZ = 0; }
    }
    mapa->exigirInteiro = false;
    if (!mapa->ready(0, 0) && !(!inicioPadrao && mapa->ready(inicioX, inicioZ))) { TraceLog(LOG_WARNING, "RJ: mapa real nao carregou (sem internet?) — usando a cidade de teste"); mapa.reset(); usaMapa = false; }
  }
  if (!usaMapa) world.build(phys);
  // ---- fase 4: índice dos lugares do Guia (thread), missões em Lua, táxi, NPCs com nome ----
  // ---- notícias reais de Jundiaí → cenas no mapa (thread própria; nos testes só com ATJ_NOTICIAS=1) ----
  Live::Noticias noticias;
  bool temNoticias = (!teste && !cidade) || std::getenv("ATJ_NOTICIAS"); if (temNoticias) noticias.iniciar(arquivo("noticias.json", ATJ_MISSOES), proj);
  Minimapa::Ponto ptsNoticias[Live::MAX_EVENTOS]; int nPtsNoticias = 0;
  Live::Acontecimentos acontecimentos; // as notícias acontecendo de verdade (trânsito, polícia) perto do jogador
  Missions missoes(guia, lugaresIdx);
  const bool missoesProntas = usaMapa && missoes.load(arquivo("missoes.lua", ATJ_MISSOES)) && (!testeMapa || std::getenv("ATJ_JOGADA") || std::getenv("ATJ_HUD")) && !testeFotos;
  bool temMissoes = missoesProntas && !cidade; // a história é de Jundiaí: em outra cidade ela espera
  Taxi taxi;
  NamedNpcs npcs;
  VidaRua vidaRua; vidaRua.carregar(arquivo("profissoes.json", ATJ_NPCS)); // conversas, cumprimentos, ponto de ônibus
  Elenco elenco; elenco.init(); // personagens e objetos 3D da história
  Voz voz; voz.carregar(arquivo("fofoca/vozes.bin", ATJ_MISSOES)); vidaRua.voz = &voz; // falas gravadas (tools/voz/gerar.py)
  npcs.carregar(arquivo("profissoes.json", ATJ_NPCS)); // mesmos nomes e falas do jogo JS (src/npcs/profissoes.json)
  Frota frota; Vehicle *trazido = nullptr; // carros que as missões põem na rua · veículo do jogador que a missão estacionou por perto
  std::array<bool, 64> visitado{}; int nVisitados = 0;
  bool guiaAberto = false; int guiaSel = 0, gpsLugar = -1;
  float guiaTopo = 0, guiaTopo0 = 0, guiaY0 = 0, guiaArrasto = 0;
  if (std::getenv("ATJ_GUIA_ABERTO")) guiaAberto = true; // para capturas do Guia // rolagem do Guia (primeira linha visível; arrasto com o dedo)
  float dinheiro = 150.f, dinheiroSalvo = -1, dividaSalva = 0;
  float vida = 100.f; // batidas machucam; farmácia, padaria e restaurantes (world/Interiores) recuperam
  Toque toque; toque.on = Plataforma::celular() || std::getenv("ATJ_TOQUE") != nullptr;
  // jogo salvo: missão, dinheiro e lugares visitados (não nos testes)
  int diaSalvo = 1; Salvo::Dados casaSalva;
  if (!teste && missoesProntas && !novoJogo) {
    if (Salvo::Dados d; Salvo::ler(arquivoSave(), d)) {
      int m = d.missao;
      if (d.id.empty()) m = missoes.deSaveAntigo(m); // salvo de antes das 12 missões
      else if (d.id == "fim") m = std::min(d.missao, missoes.total()); // terminou quando havia menos missões: segue nas novas
      else if (const int k = missoes.indice(d.id.c_str()); k >= 0) m = k;
      missoes.definirDecisoes(d.decisoes); missoes.comecarEm(m); dinheiroSalvo = d.dinheiro; dividaSalva = d.divida; casaSalva = d; if (d.dia > 0) { diaSalvo = d.dia; if (!std::getenv("ATJ_HORA")) hora = std::clamp(d.hora, 0.f, 23.99f); }
      for (int i = 0; i < 64; ++i) if (d.visitados >> i & 1ull) { visitado[std::size_t(i)] = true; ++nVisitados; }
    }
  }
  char dialogo[200] = ""; float dialogoT = 0;
  // ATJ_MISSOES_DE=4,6 (só no teste): joga da missão 4 até a 6 — o teste inteiro dividido em partes que rodam juntas
  int missaoAte = missoes.total();
  if (testeMissoes && temMissoes) if (const char *f = std::getenv("ATJ_MISSOES_DE")) { int de = 1; std::sscanf(f, "%d,%d", &de, &missaoAte); if (const char *q = std::getenv("ATJ_DECISOES")) missoes.definirDecisoes(q); if (de > 1) missoes.comecarEm(de - 1); } // ATJ_DECISOES=segunda_lista:1 = escolhas já feitas

  // ---- jogador e carros (na rua mais perto do início, mão direita) ----
  // Empório da Resenha (prédio modelado, como no jogo web): o André começa na frente da loja; os carros ficam
  // estacionados na Rua do Retiro, em frente
  Emporio dom;
  if (usaMapa && domPose.ok) {
    static int cpsDom[256]; int nc = 0;
    for (int ch = 32; ch < 127; ++ch) cpsDom[nc++] = ch;
    for (int ch = 160; ch < 256; ++ch) if (ch != 0xAD) cpsDom[nc++] = ch; // 0xAD não existe na Inter
    Font fd = LoadFontEx(arquivo("fonts/Inter-Bold.otf", ATJ_MISSOES).c_str(), 150, cpsDom, nc);
    if (dom.build(domPose, phys, fog.sh, fd)) luzes.nFixa = dom.lampadas(luzes.fixa);
    UnloadFont(fd);
  }
  EmporioVivo emporioVivo; // clientes, caixas, padeiro, pracinha e os carros nas vagas
  const auto vagaBoa = +[](void *u, float x, float z) { Vector3 p; float r; return !static_cast<Streamer *>(u)->nearestRoad(x, z, p, r) || std::hypot(p.x - x, p.z - z) >= 8.f; }; // a rua do mapa não corta a vaga
  VidaRoca vidaRoca; vidaRoca.iniciar(phys); // sítios e gente das estradas de terra
  LagoVivo lagoVivo; lagoVivo.iniciar(); // barcos, píer, pescadores e caminhantes do Parque da Cidade
  if (dom.pronto()) emporioVivo.iniciar(dom, phys, vagaBoa, mapa.get());
  float domX = 0, domZ = 0;
  if (dom.pronto()) { float lx, lz; domPose.mundo(0, DomCfg::SET, lx, lz); domX = lx; domZ = lz; } // rua em frente à porta
  const bool noEndereco = usaMapa && !inicioPadrao; // partida escolhida no mapa de partida
  if (noEndereco) { domX = inicioX; domZ = inicioZ; }
  Vector3 roadPos{4, 0, 0}; float roadH = 0;
  if (usaMapa && !mapa->nearestRoad(domX, domZ, roadPos, roadH)) roadPos = {domX + 4, mapa->height(domX + 4, domZ), domZ};
  const float fx = std::sin(roadH), fz = std::cos(roadH), rx = fz, rz = -fx; // frente e direita do carro
  if (teste) std::printf("rua da partida: %.1f %.1f, giro %.0f graus\n", double(roadPos.x), double(roadPos.z), double(roadH * RAD2DEG));
  Player player;
  // na frente do Empório: a calçada da esquerda (a da loja); num endereço: a calçada do lado do endereço
  const float lado = noEndereco ? ((inicioX - roadPos.x) * rx + (inicioZ - roadPos.z) * rz >= 0 ? 1.f : -1.f) : -1.f;
  Vector3 pStart{roadPos.x + rx * 5.5f * lado - fx * 3, 0, roadPos.z + rz * 5.5f * lado - fz * 3};
  if (dom.pronto() && !noEndereco) dom.inicio(pStart.x, pStart.z);
  const float pY = usaMapa ? mapa->height(pStart.x, pStart.z) + 0.3f : 0.1f;
  player.create(phys, RVec3(pStart.x, pY, pStart.z));
  // fila de carros estacionados ao longo da rua: um de cada modelo
  constexpr int N_CARROS = 11, I_MOTO = 7, I_BICI = 8; // a moto fica logo atrás do primeiro carro, junto do meio-fio
  const CarType tipos[N_CARROS] = {CarType::SEDAN, CarType::TAXI, CarType::PICAPE, CarType::HATCH, CarType::ESPORTIVO, CarType::SUV, CarType::FURGAO, CarType::MOTO, CarType::BICICLETA, CarType::CAMINHAO, CarType::TRATOR};
  static const int veiculoTeste = teste && std::getenv("ATJ_VEICULO") ? std::clamp(std::atoi(std::getenv("ATJ_VEICULO")), 0, N_CARROS - 1) : 0;
  const auto naGaragem = [&](int i) { return i > I_BICI && i != veiculoTeste; }; // caminhão e trator começam guardados: vêm da garagem ou de quem está dirigindo um na rua
  const Color cores[] = {{196, 28, 32, 255}, {242, 242, 242, 255}, {40, 72, 120, 255}, {236, 196, 40, 255}, {20, 20, 22, 255}, {150, 152, 158, 255}, {242, 242, 242, 255}, {206, 30, 34, 255}, {24, 116, 96, 255}, {198, 92, 30, 255}, {186, 34, 28, 255}};
  Memoria::etapa("carros");
  ModelosCarro::carregar(arquivo("models/carros", ATJ_MISSOES).c_str(), fog.sh);
  Vehicle carros[N_CARROS];
  Vehicle servico[2]; // ônibus e ambulância: só entram no mundo durante o trabalho do celular (um por vez, no lugar N_CARROS de `todos`)
  Vehicle *todos[N_CARROS + 1]{}; std::span<Vehicle *> cars(todos, N_CARROS);
  // vaga do carro i numa rua que começa em `roadPos` (também usada ao desembarcar numa cidade)
  // na rua em frente à loja, o carro e a moto do jogador fechavam a passagem de ônibus e caminhão e o trânsito empilhava: eles ficam no pátio. Os roteiros que dirigem desde o início partem da rua
  const bool noPatio = dom.pronto() && (!teste || std::getenv("ATJ_SOBREPOSTO") || std::getenv("ATJ_JOGADA"));
  const auto vagaDoCarro = [&](int i, Vector3 roadPos, float roadH, float &x, float &z, float &rumo) {
    const float fx = std::sin(roadH), fz = std::cos(roadH);
    const float atras = 7.5f * float(i) * (usaMapa ? -1.f : 1.f); // na cidade de teste a fila fica ATRÁS do primeiro (que aponta para −f)
    x = roadPos.x + fx * atras; z = roadPos.z + fz * atras; rumo = roadH + PI; // nearestRoad devolve o lado esquerdo do trecho: na mão certa, o carro aponta para o outro sentido
    // a rua faz curva: cada carro vai para a vaga livre mais perto ATRÁS do primeiro (que aponta para −f), na pista e fora do
    // prédio; só se faltar rua atrás é que vai para a frente — lá a fila fecharia a saída dele
    bool achou = i == 0 || i >= I_MOTO || !usaMapa;
    if (i >= I_MOTO) { const float tras = i == I_MOTO ? 4.2f : i == I_BICI ? -3.4f : 11.5f; Vector3 c = carros[0].position(phys), f = carros[0].forward(phys);
      const bool patio = noPatio && std::hypot(roadPos.x - domPose.x, roadPos.z - domPose.z) < 60.f; if (patio) { Vector3 rp; float rh, w = 0; f = {-fx, 0, -fz}; c = roadPos; if (mapa->nearestRoad(c.x, c.z, rp, rh, &w)) { const float falta = std::max(0.f, w * 0.25f - 1.02f); c = {rp.x + std::cos(rh) * falta, 0, rp.z - std::sin(rh) * falta}; } } // a bicicleta continua na calçada da frente
      const float fora = !usaMapa ? 2.1f : i == I_BICI ? 1.9f : i == I_MOTO ? 0.6f : 0.f; /* a moto encosta no meio-fio, como o carro */ x = c.x - f.x * tras - f.z * fora; z = c.z - f.z * tras + f.x * fora; rumo = std::atan2(f.x, f.z); }
    for (float lado7 : {7.5f, -7.5f})
      for (int k = 1; k <= 16 && !achou; ++k) {
        Vector3 rp; float rh;
        if (achou || !mapa->nearestRoad(roadPos.x + fx * lado7 * k, roadPos.z + fz * lado7 * k, rp, rh)) continue;
        float lx, lz; domPose.local(rp.x, rp.z, lx, lz);
        bool livre = !domPose.ok || std::fabs(lx) > DomCfg::W / 2 + 4 || lz > 4 || lz < -DomCfg::D - 4;
        for (int q = 0; q < i; ++q) { const Vector3 o = carros[q].position(phys); livre &= std::hypot(o.x - rp.x, o.z - rp.z) > 6.5f; }
        if (livre) { x = rp.x; z = rp.z; rumo = rh + PI; achou = true; }
      }
    // no meio da faixa eles prendiam o trânsito do bairro inteiro: cada um fica numa vaga do Empório ou encostado no meio-fio
    if (usaMapa && (noPatio ? i == I_MOTO || i < I_MOTO : i > 0 && i < I_MOTO) && dom.pronto() && std::hypot(roadPos.x - domPose.x, roadPos.z - domPose.z) < 60.f)
      for (int k = 0; k < Emporio::VAGAS; ++k) {
        float vx, vz, vr; dom.vaga(k, vx, vz, vr); if (emporioVivo.ocupada(k) || !vagaBoa(mapa.get(), vx, vz)) continue;
        bool livre = true; for (int q = 0; q < i; ++q) { const Vector3 o = carros[q].position(phys); livre &= std::hypot(o.x - vx, o.z - vz) > 2.f; }
        if (livre) { x = vx; z = vz; rumo = vr; return; }
      }
    if (Vector3 rp; usaMapa && i < I_MOTO) if (float rh, w = 0; mapa->nearestRoad(x, z, rp, rh, &w)) { const float falta = std::max(0.f, w * 0.25f - carSpec(tipos[i]).halfW - 0.12f); x = rp.x + std::cos(rh) * falta; z = rp.z - std::sin(rh) * falta; rumo = rh + PI; }
  };
  for (int i = 0; i < N_CARROS; ++i) {
    float x, z, rumo; vagaDoCarro(i, roadPos, roadH, x, z, rumo);
    const float y = (usaMapa ? mapa->height(x, z) : 0.f) + 1.0f;
    carros[i].create(phys, RVec3(x, y, z), rumo, tipos[i], cores[i]); if (naGaragem(i)) carros[i].guardar(phys);
    todos[i] = &carros[i];
  }
  for (int i = 0; i < 2; ++i) { servico[i].create(phys, RVec3(roadPos.x, (usaMapa ? mapa->height(roadPos.x, roadPos.z) : 0.f) + 60.f, roadPos.z), 0, i ? CarType::AMBULANCIA : CarType::ONIBUS, WHITE); servico[i].noMundo(phys, false); }
  Vehicle &car = carros[veiculoTeste]; // o do roteiro de teste (7 = moto, 8 = bicicleta, 9 = caminhão, 10 = trator)
  Vehicle *ultimoCarro = nullptr; // o último que dirigiu: é ele que a garagem traz de volta
  EnterExit ee; bool naMoto = false, naBici = false; // naMoto: último veículo era moto (textos)
  EventBus<> bus;
  // ---- fase 3: malha viária, trânsito + polícia, pedestres, procurado ----
  RoadGraph grafo; std::uint32_t grafoVer = ~0u;
  std::vector<const std::vector<RoadPiece> *> listas; listas.reserve(32);
  Traffic transito; transito.init(phys);
  Objetos objetos; objetos.init(phys); objetos.malhas(); Explosoes explosoes; explosoes.abrir(arquivo("efeitos", ATJ_MISSOES).c_str(), Plataforma::celular()); Detonacao detonacao; // placas, lixeiras, postes...: param o carro ou voam
  Raspao raspao; phys.sys.SetContactListener(&raspao); Faiscas faiscas; Pneus pneus; pneus.carregar(); Reacao reacao; int esbarroesAntes = 0; float raspando = 0; bool voou = false; Vector3 vAntesBatida{}, velBatida{};
  Semaforos sinais; sinais.carregar(arquivo("models/rua/semaforo.glb", ATJ_MISSOES).c_str()); transito.sinais = &sinais;
  // pontos de jogo do roteiro (caixa do Empório, porta, casa) e pontos sorteados na rua (etapas com `distancia`)
  {
    float cx = pStart.x, cz = pStart.z, px2 = pStart.x, pz2 = pStart.z;
    if (dom.pronto()) { dom.caixa(cx, cz); dom.porta(px2, pz2); }
    missoes.definirPonto("caixa", cx, cz); if (dom.pronto()) for (int k = 1; k < Emporio::CAIXAS_ABERTOS; ++k) { float x, z; dom.caixa(x, z, k); missoes.definirPonto(TextFormat("caixa%d", k + 1), x, z, true); } { float bx = NAN, bz = NAN; if (dom.pronto()) dom.padaria(bx, bz); missoes.definirPonto("padaria", bx, bz); } missoes.definirPonto("dom", px2, pz2); missoes.definirPonto("casa", pStart.x, pStart.z); missoes.definirPonto("aeroporto", NAN, NAN); // o aeroporto só tem lugar depois que o mapa chega
    missoes.pontoUd = &grafo;
    missoes.pontoNaRua = [](void *ud, float x, float z, float dist, float &ox, float &oz) {
      const RoadGraph &g = *static_cast<const RoadGraph *>(ud);
      if (g.empty()) return false;
      const float alvo = dist * 0.8f; // pelas ruas anda-se ~25% a mais que em linha reta
      float best = 1e9f;
      for (const RoadGraph::Node &n : g.nodes) {
        const float d = std::hypot(n.x - x, n.z - z), sc = std::fabs(d - alvo) - (n.count >= 3 ? 25.f : 0.f); // prefere esquina
        if (sc < best) { best = sc; ox = n.x; oz = n.z; }
      }
      return best < alvo * 0.5f;
    };
    missoes.pontoNaCalcada = [](void *ud, float x, float z, float maxDist, float &ox, float &oz, float &r) { return static_cast<const RoadGraph *>(ud)->naCalcada(x, z, maxDist, ox, oz, r); };
    static const Streamer *chaoDaTrilha = nullptr; chaoDaTrilha = mapa.get();
    static const Physics *fisicaDaObra = nullptr; fisicaDaObra = &phys;
    missoes.terrenoLivre = [](void *, float x, float z, float &ox, float &oz, float &r) { const double t0 = GetTime(); const bool ok = chaoDaTrilha && Campo::faixaLivre(*chaoDaTrilha, *fisicaDaObra, x, z, ox, oz, r); TraceLog(LOG_INFO, "RJ: terreno para pouso: %s em %.1f ms", ok ? "achou" : "nao ha", (GetTime() - t0) * 1000.0); return ok; };
    missoes.pontoNaTrilha = [](void *ud, float x, float z, float maxDist, float &ox, float &oz, float &r) { if (chaoDaTrilha && !chaoDaTrilha->ready(x, z)) return false; if (!static_cast<const RoadGraph *>(ud)->naBeira(x, z, maxDist, ox, oz, r)) { ox = x; oz = z; r = 0; } return true; };
  }
  Peds pedestres; pedestres.init();
  Corpos corpos; corpos.init(phys); pedestres.corpos = &corpos; pedestres.fisica = &phys; Tombo tombo; AvisoSaude saude; bool explicouFome = false; RoteiroTombos tombos; tombos.ligado = std::getenv("ATJ_TOMBOS") != nullptr; RoteiroObjetos rotObj; rotObj.ligado = std::getenv("ATJ_OBJETOS") != nullptr; RoteiroPedreira rotPed; rotPed.ligado = teste && std::getenv("ATJ_PEDREIRA") != nullptr; RoteiroMovimento movimento; movimento.ligado = std::getenv("ATJ_MOVIMENTO") != nullptr; // atropelados em alta velocidade: física
  Socorro socorro;
  int balcao = 0; float balcaoT = 0, balcaoRumo = 0; // pegando (1) ou pagando (2) no balcão do Empório: s que faltam e para onde ele olha
  Pets pets; float carinhoT = 0; // gatos, cachorros e pombos: ninguém consegue machucá-los
  RoteiroBriga briga; briga.ligado = teste && std::getenv("ATJ_BRIGA");
  int iHosp = -1; for (std::size_t k = 0; k < guia.lugares.size() && iHosp < 0; ++k) if (guia.lugares[k].placa1 == "HOSPITAL") iHosp = int(k);
  RoteiroLojas lojas; lojas.ligado = teste && std::getenv("ATJ_TESTE_LOJAS");
  RoteiroAtropelo atropelo; atropelo.ligado = teste && std::getenv("ATJ_ATROPELA");
  RoteiroBatidas batidas; batidas.ligado = teste && std::getenv("ATJ_BATIDAS");
  RoteiroLugares lugares; if (testeMapa) lugares.iniciar();
  float fotoEm[8]; int nFotoEm = 0, proxFoto = 0; // capturas: ATJ_FOTO_EM=5,12 (segundos de jogo)
  if (const char *f = std::getenv("ATJ_FOTO_EM")) for (const char *q = f; *q && nFotoEm < 8;) { fotoEm[nFotoEm++] = float(std::atof(q)); while (*q && *q != ',') ++q; if (*q) ++q; }
  pedestres.sinais = &sinais; pedestres.transito = &transito;
  int limTransito = Traffic::N, limPedestres = Peds::N; // teto da qualidade; a hora do dia modula
  NavCalcadas calcadas; // calçadas navegáveis (Recast & Detour) para a multidão
  static Peoes peoes; pedestres.peoes = &peoes; // trabalhadores da pedreira
  if (!std::getenv("ATJ_SEM_NAVMESH")) pedestres.nav = &calcadas;
  Memoria::etapa("pessoas");
  // pessoas da rua: modelos variados com esqueleto na GPU (render/Multidao); sem eles, o Nathan repetido de antes
  Multidao multidao;
  if (!std::getenv("ATJ_SEM_MULTIDAO") && multidao.load(arquivo("models/pessoas", ATJ_ASSETS).c_str(), fog)) { pedestres.multidao = &multidao; pedestres.fog = &fog; }
  TiposRua tiposRua; Acessorios acessorios; // gari, carteiro, quem passeia com o cachorro… e o que carregam
  if (pedestres.multidao && acessorios.carregar(arquivo("models/rua", ATJ_MISSOES), fog)) { pedestres.acessorios = &acessorios; if (tiposRua.carregar(arquivo("profissoes.json", ATJ_NPCS), multidao)) pedestres.tipos = &tiposRua; }
  Regioes regioes; regioes.carregar(arquivo("profissoes.json", ATJ_NPCS), guia, tiposRua);
  // ---- qualidade (título ou menu de pausa): resolução da cena, sombra, névoa, distâncias, população e gente de verdade ----
  float nevoaBase = 0, nevoaAtual = 0; // densidade da névoa: da qualidade · deste quadro (anda devagar)
  const auto aplicarEfeitos = [&] { // o que a imagem final usa, pela qualidade e pela comparação do menu de pausa
    post.bloom = efeitos.nivel(Efeitos::BLOOM) > 0; post.comAO = efeitos.nivel(Efeitos::OCLUSAO) > 0; post.comRaios = efeitos.nivel(Efeitos::RAIOS) > 0;
  };
  const auto aplicarQualidade = [&] {
    efeitos.qualidade = qualidade; efeitos.celular = Plataforma::celular(); aplicarEfeitos();
    const char *sEnv = std::getenv("ATJ_SOMBRA");
    sombraOn = sEnv ? sEnv[0] != '0' : qualidade >= 1; // como o JS: sombra do sol no Médio e no Alto
    if (Fog::variante(fog, Fog::nivel(qualidade))) { multidao.religar(); ModelosCarro::religar(); } // BAIXO e MÉDIO: shader leve (render/FogLeve)
    linhasCena = qualidade == 0 ? 400.f : qualidade == 1 ? (Plataforma::celular() ? 560.f : 720.f) /* tela grande: com 560 linhas ficava borrado; se o quadro pesar, o Ritmo baixa sozinho */ : Plataforma::celular() ? 720.f : 0.f; // 0 = tela cheia
    nevoaBase = nevoaAtual = qualidade == 0 ? 1.f / 200.f : qualidade == 1 ? 1.f / 300.f : qualidade == 2 ? 1.f / 520.f : 1.f / 620.f;
    Fog::floatu(fog.sh, fog.locDensity, nevoaBase);
    if (mapa) mapa->setLodProps(qualidade == 0 ? 35.f : qualidade == 1 ? (Plataforma::celular() ? 55.f : 72.f) : 80.f);
    if (mapa) mapa->setNevoa(nevoaBase); // distâncias de desenho = névoa opaca (nada some antes de a névoa cobrir)
    dom.alcance = Streamer::distanciaOpaca(nevoaBase) + 45.f;
    if (const int res = qualidade < 2 ? Shadow::RES_CELULAR : qualidade == 3 ? Shadow::RES_ULTRA : Shadow::RES; sombra.res != res) { Shadow::unload(sombra); sombra = {}; Shadow::load(sombra, res); }
    const float ao = qualidade == 3 ? 0.85f : qualidade == 2 && !Plataforma::celular() ? 0.65f : 0.f; // oclusão de ambiente: Alto do PC e Ultra
    if (ao != post.ao) { post.ao = ao; post.w = 0; } // a textura da cena muda de tipo: refeita no próximo quadro
    Materiais::carregar(arquivo("materiais", ATJ_MISSOES).c_str(), qualidade <= 1, Aparelho::semPlaca(aparelho)); Cenario::comRamos = qualidade >= 1; // folhas recortadas nas árvores de perto
    post.leve = qualidade == 0; // sem suavização de borda nem granulação
    pets.limite = qualidade == 0 ? 10 : Pets::N;
    limTransito = transito.limite = qualidade == 0 ? 16 : qualidade == 1 ? 26 : 32; // com 38 as ruas perto do jogador travavam; as vagas que sobram são da polícia
    transito.ajuste.detalheAte = qualidade == 0 ? 6.f : qualidade == 1 ? (Plataforma::celular() ? 9.f : 13.f) : qualidade == 2 ? 20.f : 36.f; // modelos detalhados só perto da câmera
    transito.ajuste.meioAte = qualidade == 0 ? 12.f : qualidade == 1 ? (Plataforma::celular() ? 20.f : 30.f) : qualidade == 2 ? 46.f : 80.f; // e os de meia distância até aqui; depois, os de longe
    transito.ajuste.rodasAte = qualidade == 0 ? 38.f : 70.f; transito.ajuste.motoqueiroAte = qualidade == 0 ? 50.f : 80.f; // roda é um desenho a mais cada: de longe, no aparelho fraco, não se nota
    limPedestres = pedestres.limite = qualidade == 0 ? 22 : qualidade == 1 ? 36 : 50;
    multidao.detalheAte = qualidade == 0 ? 7.f : qualidade == 1 ? (Plataforma::celular() ? 10.f : 14.f) : qualidade == 2 ? 18.f : 26.f;
  };
  aplicarQualidade();
  if (multidao.pronto()) player.ligar(&multidao);
  if (!multidao.pronto() || multidao.indice("andre") < 0) player.carregarNathan(arquivo("models/nathan/scene.gltf", ATJ_ASSETS).c_str(), fog.sh);
  if (mapa) { multidao.chaoUd = mapa.get(); multidao.chao = +[](void *u, float x, float z) { return static_cast<Streamer *>(u)->height(x, z); }; }
  elenco.ligar(missoes, multidao.pronto() ? &multidao : nullptr);
  // O CASO DA FOFOCA: 6 moradores com rotina, o boato e o caderno (cpp/data/fofoca/caso.json). OCULTO a pedido do dono do jogo: só liga com ATJ_FOFOCA=1 (testes).
  Moradores moradores; Caderno caderno; RoteiroCaso roteiroCaso;
  const bool casoPronto = std::getenv("ATJ_FOFOCA") && mapa && !testeMissoes && !lojas.ligado && !(teste && std::getenv("ATJ_ATROPELA")) && moradores.carregar(arquivo("fofoca/caso.json", ATJ_MISSOES));
  bool temCaso = casoPronto && !cidade; int casosJogados = 0; ToqueUi::comNotas = casoPronto;
  const auto novoCaso = [&] {
    const char *e = teste ? std::getenv("ATJ_CASO") : nullptr;
    moradores.novoCaso(teste ? unsigned(e ? std::atoi(e) : 1) : unsigned(GetRandomValue(1, 1 << 30)), casosJogados); caderno.reiniciar();
  };
  if (casoPronto) {
    if (!teste) if (FILE *f = std::fopen(arquivoFofoca().c_str(), "r")) { if (std::fscanf(f, "casos=%d", &casosJogados) != 1) casosJogados = 0; std::fclose(f); }
    std::vector<std::string> ids; for (const auto &t : interiores.catalogo().tipos) ids.push_back(t.id);
    moradores.tiposDeLoja(std::move(ids)); if (multidao.pronto()) moradores.vestir(multidao);
    novoCaso(); roteiroCaso.iniciar(moradores);
  }
  if (mapa) { elenco.tapadoUd = mapa.get(); elenco.tapado = [](void *ud, Vector3 a, Vector3 b) { return static_cast<const Streamer *>(ud)->tapado(a, b); }; }
  Gente gente;
  if (!multidao.pronto() && !std::getenv("ATJ_SEM_GENTE") && gente.load(arquivo("models/nathan/scene.gltf", ATJ_ASSETS).c_str(), qualidade == 0 ? 2 : qualidade == 1 ? 3 : Plataforma::celular() ? 5 : 8, fog)) {
    pedestres.gente = &gente; pedestres.fog = &fog;
  }
  if (!teste) DisableCursor();
  Memoria::etapa("entrando na rua");
  Wanted procurado; Percepcao percepcao; vidaRua.percepcao = &percepcao; float tSirene = 0; Policia policia; policia.criar(&multidao, fog.sh); policia.percepcao = &percepcao; Policia::Jogador jogPol; Transicao trans; float divida = 0, divHosp = 0; // polícia (game/Policia), troca de lugar com a tela preta e o que o jogador deve
  Ambientes amb; amb.criar(fog.sh); amb.imoveis = &imoveis; imoveis.abrir(casaSalva.imoveis); trab.abrir(casaSalva.trabalhos); prog.abrirSalvo(casaSalva.oficio); bar.abrirSalvo(casaSalva.passatempos); lazer.abrirSalvo(casaSalva.passatempos); evolui.abrir(casaSalva.evolucao); quedas.abrir(casaSalva.quedas); quedas.cidadeAgora = cidade ? cidade->receita().nome : std::string(); if (mapa) mapa->definirRuinas(quedas.ruinas(quedas.cidadeAgora)); colecao.abrir(casaSalva.evolucao); const float disparada0 = player.ajuste.disparada, folego0 = player.ajuste.folego; imoveis.hoje = diaSalvo; amb.chuva = &Clima::previsao; amb.comprada = !cidade && casaSalva.casa; amb.semVenda = cidade != nullptr; amb.ancorar(amb.comprada ? casaSalva.casaX : inicioX, amb.comprada ? casaSalva.casaZ : inicioZ); Noticiario jornal; jornal.carregar(arquivo("radio", ATJ_MISSOES)); amb.pastaSom = arquivo("radio", ATJ_MISSOES) + "/"; RoteiroRadio rotRadio; rotRadio.ligado = teste && std::getenv("ATJ_RADIO"); rotRadio.comecar(); Vehicle *carroDoRadio = nullptr; Radio radio; radio.carregar(arquivo("radio", ATJ_MISSOES)); radio.atual = std::clamp(casaSalva.estacao, 0, std::max(0, radio.estacoes() - 1)); radio.vol = float(casaSalva.volume) * 0.1f; radio.ligada = casaSalva.radio; aero.abrirVoo(casaSalva.voo); aero.passagem = casaSalva.passagem; bool pedeSalvar = false;
  Salas salas; salas.criar(&multidao, fog.sh); salas.acessorios = pedestres.acessorios; shopping.gente.acessorios = pedestres.acessorios; culto.criar(fog.sh, &multidao); aero.criar(fog.sh); cemiterio.criar(fog.sh); PredioRua socorroRua{PredioRua::HOSPITAL}, prisaoRua{PredioRua::PRISAO}; socorroRua.criar(fog.sh); prisaoRua.criar(fog.sh); Portas portas; Hospital hosp; Painel painel; ListaCidades listaCid; int daLista[ListaCidades::MAX]{}, nLista = 0; float portasT = 0, vidaAntes = 100.f; struct { float x = 0, z = 0, yaw = 0; } fora0; int portaAlvo = -1; // ambientes fechados, morte e hospital, painel de escolha
  enum : int { P_HOSPITAL = 1, P_PRISAO = 90 }; // donos do painel
  int falhasAero = 0; RoteiroAeroporto rotAero; rotAero.ligado = teste && std::getenv("ATJ_AEROPORTO"); RoteiroIgreja rotIgreja; rotIgreja.ligado = teste && std::getenv("ATJ_IGREJA"); bool rotRadioEntrou = false; RoteiroConvivio rotConv; rotConv.ligado = teste && std::getenv("ATJ_CONVIVIO"); RoteiroCasas rotCasas; rotCasas.ligado = teste && std::getenv("ATJ_CASAS"); RoteiroShopping rotShop; rotShop.comecar(teste ? std::getenv("ATJ_TESTE_SHOPPING") : nullptr);
  RoteiroHospital rotHosp; rotHosp.ligado = teste && std::getenv("ATJ_HOSPITAL");
  RoteiroPrisao rotPri; rotPri.ligado = teste && std::getenv("ATJ_PRISAO");
  RoteiroColecao rotCol; rotCol.ligado = teste && std::getenv("ATJ_COLECAO");
  RoteiroEventos rotEve; rotEve.ligado = teste && std::getenv("ATJ_EVENTOS");
  RoteiroEvolucao rotEvo; rotEvo.ligado = teste && std::getenv("ATJ_EVOLUCAO");
  RoteiroQueda rotQueda; if (const char *q = teste ? std::getenv("ATJ_QUEDA") : nullptr) rotQueda.ligado = std::atoi(q);
  RoteiroInspetor rotInsp; rotInsp.ligar(teste, testeMissoes); rotInsp.bus = &bus; rotInsp.ver(&phys);
  const auto paradaInsp = [&](int i, char *n, int tam, float &x, float &z) { // lugares do Guia e, depois, um ponto em cada bairro das casas à venda
    static const char *const em = std::getenv("ATJ_INSPETOR_EM"); // "x,z": só este ponto, uma parada em cada veículo pedido em ATJ_INSPETOR_VEZES
    if (em) { static const int vezes = std::getenv("ATJ_INSPETOR_VEZES") ? std::atoi(std::getenv("ATJ_INSPETOR_VEZES")) : 1; if (i < vezes && std::sscanf(em, "%f,%f", &x, &z) == 2) { std::snprintf(n, std::size_t(tam), "ponto %d", i); return true; } n[0] = 0; return false; }
    const int L = int(guia.lugares.size()); if (i < L) { std::snprintf(n, std::size_t(tam), "%s", guia.lugares[std::size_t(i)].nome.c_str()); return lugaresIdx.get(i, x, z); }
    if (i - L < int(imoveis.lista.size())) { const Imoveis::Imovel &q = imoveis.lista[std::size_t(i - L)]; std::snprintf(n, std::size_t(tam), "%s", q.bairro.c_str()); return lugaresIdx.rua(i - L, x, z); }
    n[0] = 0; return false; };
  RoteiroNado rotNado; rotNado.ligado = teste && std::getenv("ATJ_NADO"); rotNado.fis = &phys; rotNado.carro = &carros[0]; rotNado.ee = &ee; rotNado.bus = &bus; rotNado.vivo = &lagoVivo; rotNado.md = &multidao;
  int rodaFoto = -1; Vector3 rodaPos{}; float rodaGiro = 0; // ATJ_OLHO=roda (foto de teste)
  RoteiroRoca rotRoca; rotRoca.ligado = teste && std::getenv("ATJ_ROCA"); rotRoca.roca = &vidaRoca; RoteiroJogada rotJog; rotJog.ligado = teste && std::getenv("ATJ_JOGADA"); RoteiroPreso rotPre; rotPre.ligado = teste && std::getenv("ATJ_PRESO"); RoteiroSobreposto rotSob; rotSob.ligado = teste && std::getenv("ATJ_SOBREPOSTO"); RoteiroRelogio rotRel; rotRel.ligado = teste && std::getenv("ATJ_RELOGIO"); char fotoHud[48] = ""; RoteiroHud rotHud; rotHud.ligado = teste && std::getenv("ATJ_HUD");
  RoteiroLazer rotLazer; rotLazer.ligado = teste && std::getenv("ATJ_LAZER"); rotLazer.vivo = &lagoVivo;
  RoteiroPassatempos rotBar; rotBar.ligado = teste && std::getenv("ATJ_PASSATEMPOS");
  RoteiroProgramador rotProg; rotProg.ligado = teste && std::getenv("ATJ_PROGRAMADOR");
  RoteiroCarona rotCarona; rotCarona.ligado = teste && std::getenv("ATJ_CARONA");
  RoteiroTrabalhos rotTrab; rotTrab.ligado = teste && std::getenv("ATJ_TRABALHOS");
  RoteiroImoveis rotImo; rotImo.ligado = teste && std::getenv("ATJ_IMOVEIS");
  RoteiroCelular rotCel; rotCel.ligado = teste && std::getenv("ATJ_CELULAR_APP"); RoteiroNpcs rotNpc; rotNpc.ligado = teste && std::getenv("ATJ_NPCS_TESTE"); MedidaNpcs medida; medida.ligar(teste);
  RoteiroPolicia rotPol; rotPol.ligado = teste && std::getenv("ATJ_POLICIA"); Minimapa::Busca buscaMapa;
  phys.sys.OptimizeBroadPhase();

  // câmera em terceira pessoa (core/CameraRig): plano próximo a 0,3 m (o padrão do raylib é 0,05) — precisão da
  // profundidade ao longe ~6× melhor, sem "z-fighting" no asfalto; o longe vai a 2 km (a névoa esconde antes)
  rlSetClipPlanes(0.3, 2000.0);
  Clima clima; clima.carregar();
  bool temSerra = false; Serra serra; Bichos bichos; float naMata = 0, neblina = 0; bool avisouSerra = false; // a serra no horizonte, os bichos e a mata em volta (0..1)
  if (mapa) { if (!std::getenv("ATJ_SEM_SERRA") && !cidade) { serra.iniciar(proj); temSerra = true; } bichos.criar(fog.sh); pets.criar(fog.sh); }
  if (const char *ch = std::getenv("ATJ_CHUVA")) clima.fixar(float(std::atof(ch))); else if (teste) clima.fixar(0.f); // testes: tempo seco, sempre igual
  const char *chuvaAos = teste ? std::getenv("ATJ_CHUVA_AOS") : nullptr; // capturas: começa a chover neste segundo e para 14 s depois
  CameraRig rig;
  rig.iniciar(dom.pronto() ? dom.giroOlhandoLoja() : roadH + PI * 0.5f);
  Camera3D &cam = rig.cam;
  float &yaw = rig.yaw;
  char toast[240] = ""; float toastT = 0;
  int cardLugar = -1; float cardT = 0; // cartão do Guia (curiosidade do lugar visitado)
  char rua[96] = "Jundiaí"; float ruaT = 0; const char *bairroAntes = nullptr; // cidade de viagem: avisa ao entrar em outro bairro
  RoteiroPassagem rotPas; if (const char *q = teste ? std::getenv("ATJ_PASSAGEM_TESTE") : nullptr) { rotPas.ligado = true; rotPas.id = q; }
  RoteiroViagem rotViagem; rotViagem.ligado = teste && cidade && std::getenv("ATJ_VIAGEM_TESTE");
  bool debugHud = std::getenv("ATJ_DEBUG") != nullptr; int dia = diaSalvo;
  DepuraNpcs depura; depura.ligado = std::getenv("ATJ_NPC_DEBUG") != nullptr; // estado, rota e campo de visão dos NPCs (F6)
  const bool depurar = std::getenv("ATJ_DEPURAR") != nullptr; // atalhos F3, F4 e F6 e o contador: só para quem programa, desligados no jogo publicado
  bool diagOn = std::getenv("ATJ_DIAG") != nullptr; // tela de diagnóstico (toque no "fps" no celular, F4 no PC)

  const float STEP = 1.f / 60.f;
  float acc = 0, simT = 0;
  // estatísticas do teste
  bool entrou = false, saiu = false; int scriptE = 0; Vector3 carStart = car.position(phys); float maxSpeed = 0, maxDist = 0, tDrive = 0;
  std::uint64_t allocLoop = 0, poolLoop = 0; int frames = 0, medidos = 0, carregando = 0; double cpuSum = 0, cpuMax = 0;
  float fimT = 0, segurarT = 0, fugaT = 0, vooT = 0, marcX = 0, marcZ = 0; bool temMarc = false, eDoTeste = false; // eDoTeste: o roteiro de missões aperta E para o aeroporto no quadro seguinte
  float tPerseg = 0, minDistPolicia = 1e9f; int maxPolicia = 0, maxTransito = 0, maxPedestres = 0; bool shotPolicia = false;
  bool shotAlto = false, shotCarros = false, shot0 = false, shot1 = false, shot2 = false, fotoNoQuadro = false; bool shotCurva = false, shotMonta = false; float maxAlto = 0; // maxAlto: m acima do relevo (nenhum veículo pode ser arremessado)
  float tMonta = 0;
  const auto lugarDoGuia = [&](const char *id, float &x, float &z) { // "ponte-torta" (até a vírgula) → onde fica, se já achado
    const std::size_t n = std::strcspn(id, ",");
    for (int i = 0; i < int(guia.lugares.size()); ++i) if (const std::string &q = guia.lugares[std::size_t(i)].id; q.size() == n && q.compare(0, n, id, n) == 0) return lugaresIdx.get(i, x, z);
    return false;
  };
  const float scriptStart = std::getenv("ATJ_LEVAR") ? 14.f : testeMapa ? 1.2f : 0.5f; // no mapa: antes, duas fotos (vista do alto e os carros); ATJ_LEVAR: espera os blocos do outro lugar

  if (dinheiroSalvo >= 0) { dinheiro = dinheiroSalvo; divida = dividaSalva; divHosp = std::min(divida, casaSalva.hospital); }
  if (int u = -1, pos = 0; !casaSalva.veiculos.empty() && std::sscanf(casaSalva.veiculos.c_str(), "%d;%n", &u, &pos) >= 1) { // pintura e amassados dos veículos, e qual foi o último
    const char *q = casaSalva.veiculos.c_str() + pos; if (u >= 0 && u < N_CARROS) ultimoCarro = &carros[u];
    for (int i = 0, n = 0; i < N_CARROS && *q; ++i, q += n) { unsigned c = 0; int a[4]{}; n = 0; if (std::sscanf(q, "%6x:%d:%d:%d:%d%n", &c, &a[0], &a[1], &a[2], &a[3], &n) < 5 || !n) break;
      carros[i].cor = {(unsigned char)(c >> 16), (unsigned char)(c >> 8 & 255u), (unsigned char)(c & 255u), 255}; for (std::size_t k = 0; k < 4; ++k) carros[i].dano[k] = float(std::clamp(a[k], 0, 100)) * 0.01f; if (q[n] == ';') ++n; }
  }
  Economia economia; economia.carregar(arquivo("economia.json", ATJ_MISSOES)); economia.abrir(casaSalva.economia); economia.aplicarEscolhas([](void *u, const char *id) { return static_cast<Missions *>(u)->decisao(id); }, &missoes); // peças e negócios (etapa 3)
  Estilo estilo; estilo.carregar(arquivo("visual.json", ATJ_MISSOES)); estilo.abrir(casaSalva.visual); if (const char *q = teste ? std::getenv("ATJ_ESTILO") : nullptr) estilo.abrir(q); int estiloPintado = -1; player.acessorios = &acessorios;
  shopping.criar(fog.sh, &multidao, arquivo("radio", ATJ_MISSOES) + "/", arquivo("cinema", ATJ_MISSOES) + "/"); if (!teste) shopping.cine.buscarCartaz(); shopping.abrir(casaSalva.shopping);
  const auto pintarAndre = [&] { // só na troca de roupa e ao abrir o jogo salvo
    if (estiloPintado == estilo.versao || estilo.grupos.empty()) return;
    const bool primeira = estiloPintado < 0; estiloPintado = estilo.versao; player.bone = estilo.qual(Estilo::BONE) > 0; player.corBone = estilo.usando(Estilo::BONE)->cor; player.oculos = estilo.qual(Estilo::OCULOS) > 0;
    if (primeira && estilo.original()) return; // nada a pintar: a textura do arquivo já é a original
    if (Texture2D *t = multidao.textura(player.tipoModelo())) Pintura::vestir(*t, arquivo("models/pessoas/andre.glb", ATJ_ASSETS), arquivo("models/pessoas/andre_mapa.png", ATJ_ASSETS), estilo);
  };
  Comercio comercio; comercio.ligar(economia, estilo, [](void *u, const char *id) { const Missions &m = *static_cast<Missions *>(u); const int i = m.indice(id); return i < 0 || m.missao() > i; }, &missoes);
  std::array<std::string, Celular::MAX_NEGOCIOS> liberaNegocio; // título da missão que libera cada negócio, lido uma vez
  amb.ajuste.precoCentro = economia.casaCentro.preco; amb.centro.comprado = casaSalva.casaCentro; std::array<std::string, N_CARROS> nomeVeiculo; for (std::size_t i = 0; i < nomeVeiculo.size(); ++i) { std::string &n = nomeVeiculo[i]; n = carSpec(tipos[i]).nome; if (n[0] >= 'a' && n[0] <= 'z') n[0] = char(n[0] - 32); amb.veiculo[i] = n.c_str(); }
  if (const int m = missoes.indice(economia.casaCentro.missao.c_str()); m >= 0) { std::string nome, resumo; missoes.diario(m, nome, resumo); std::snprintf(amb.centro.falta, sizeof amb.centro.falta, "\"%s\"", nome.c_str()); }
  for (std::size_t i = 0; i < economia.negocios.size() && i < liberaNegocio.size(); ++i) if (const int m = missoes.indice(economia.negocios[i].missao.c_str()); m >= 0) { std::string resumo; missoes.diario(m, liberaNegocio[i], resumo); }
  std::array<std::string, Celular::MAX_TRABALHOS> liberaTrabalho; for (std::size_t i = 0; i < trab.lista.size() && i < liberaTrabalho.size(); ++i) if (const int m = missoes.indice(trab.lista[i].missao.c_str()); m >= 0) { std::string resumo; missoes.diario(m, liberaTrabalho[i], resumo); }
  static_assert(N_CARROS <= Economia::VEICULOS); for (int i = 0; i < N_CARROS; ++i) Comercio::montar(economia, carros[i], i, phys);
  // piso desenhado (relevo + calçada/rua) para os personagens
  struct Piso { const Streamer *mapa; const RoadGraph *grafo; const Terrain *ter; } piso{mapa.get(), &grafo, &ter};
  const Vehicle::Altura alturaAsfalto = [](void *u, float x, float z) { const Piso &q = *static_cast<Piso *>(u); return q.mapa ? q.mapa->height(x, z) + q.grafo->elevacaoRodas(*q.ter, x, z) : 0.f; };
  const Elenco::Altura alturaPiso = [](void *u, float x, float z) { const Piso &q = *static_cast<Piso *>(u); return q.mapa ? q.mapa->height(x, z) + q.grafo->elevacaoRodas(*q.ter, x, z) : 0.f; };
  // água funda dos lagos, rios e piscinas (map/Lagos): em cima de ponte, rua ou no ar não conta
  multidao.aguaUd = &piso; multidao.agua = [](void *u, float x, float y, float z) { const Piso &q = *static_cast<Piso *>(u); const float d = q.ter->lagos.fundura(x, z);
    return d <= 0 || !q.mapa || std::fabs(y - q.mapa->height(x, z)) > 0.7f || q.grafo->elevacao(x, z) > 0 ? 0.f : d; };
  float bracada = 0; bool dicaNado = false, cansou = false;
  int fotoI = 0, fotoFase = 0; float fotoEspera = 0;
  const bool rastrear = std::getenv("ATJ_RASTREAR") != nullptr; int nRastro = 0;
  // qualidade automática (core/Ritmo): só no jogo de verdade; ATJ_RITMO=0 desliga, ATJ_RITMO=1 liga também nos testes
  Ritmo ritmo;
  const bool ritmoOn = std::getenv("ATJ_RITMO") ? std::getenv("ATJ_RITMO")[0] != '0' : !teste;
  // jogo salvo: na conclusão de missão, na pausa, ao sair e a cada 15 s se o dinheiro, a missão ou os lugares mudaram
  Salvo::Relogio relogioSalvo; Salvo::Dados ultimoSalvo;
  // o que fica guardado em Jundiaí enquanto o jogador está em outra cidade: a casa dele e os veículos, onde e como estavam
  struct EmCasa { bool tem = false, comprada = false; float x = 0, z = 0; int ultimo = -1; Vector3 p[N_CARROS]{}; float giro[N_CARROS]{}; Color cor[N_CARROS]{}; std::array<std::array<float, 4>, N_CARROS> dano{}; std::array<bool, N_CARROS> fora{}; bool semLugar = false; float aeroX = 0, aeroZ = 0; } emCasa;
  const auto guardarCarros = [&] { emCasa.tem = true; emCasa.ultimo = ultimoCarro ? int(ultimoCarro - carros) : -1; for (int i = 0; i < N_CARROS; ++i) { const Vector3 f = carros[i].forward(phys); emCasa.p[i] = carros[i].position(phys); emCasa.giro[i] = std::atan2(f.x, f.z); emCasa.fora[std::size_t(i)] = carros[i].fora; emCasa.cor[i] = carros[i].cor; std::copy_n(carros[i].dano, 4, emCasa.dano[std::size_t(i)].begin()); } };
  if (cidade) { guardarCarros(); emCasa.semLugar = true; emCasa.comprada = casaSalva.casa; emCasa.x = casaSalva.casaX; emCasa.z = casaSalva.casaZ; }
  Pena pena; pena.aj = economia.pena;
  Fome fome; fome.aj = economia.fome; fome.comecar(float(dia) * 24.f + hora, casaSalva.fome); if (const char *q = teste ? std::getenv("ATJ_FOME") : nullptr) fome.nivel = float(std::atof(q)); // fotos do aviso de fome
  const auto salvarJogo = [&] {
    if (teste || !missoesProntas) return;
    Salvo::Dados d; d.missao = missoes.missao(); d.dinheiro = dinheiro + viagem.pagoNoVoo(); d.viagem = viagem.salvo(); d.economia = economia.salvo(); d.shopping = shopping.salvo(); d.visual = estilo.salvo(); d.divida = divida; d.dia = dia; d.hora = hora; d.estacao = radio.atual; d.voo = aero.vooSalvo(); d.passagem = aero.passagem; d.volume = int(radio.vol * 10.f + 0.5f); d.radio = radio.ligada; d.casa = cidade ? emCasa.comprada : amb.comprada; d.casaCentro = amb.centro.comprado; d.imoveis = imoveis.salvo(); d.trabalhos = trab.salvo(); d.oficio = prog.salvo(); d.passatempos = bar.salvo() + lazer.salvo(); d.evolucao = evolui.salvo() + colecao.salvo(); d.quedas = quedas.salvo(); if (d.casa) { d.casaX = cidade ? emCasa.x : amb.ancoraX(); d.casaZ = cidade ? emCasa.z : amb.ancoraZ(); } d.id = d.missao >= missoes.total() ? "fim" : missoes.id(d.missao);
    d.decisoes = missoes.decisoes(); d.hospital = std::min(divHosp, divida); d.fome = std::round(fome.nivel);
    { char v[400]; int n = std::snprintf(v, sizeof v, "%d", emCasa.tem ? emCasa.ultimo : ultimoCarro ? int(ultimoCarro - carros) : -1); for (int i = 0; i < N_CARROS; ++i) { const Color c = emCasa.tem ? emCasa.cor[i] : carros[i].cor; const float *a = emCasa.tem ? emCasa.dano[std::size_t(i)].data() : carros[i].dano; n += std::snprintf(v + n, sizeof v - std::size_t(n), ";%02x%02x%02x:%d:%d:%d:%d", c.r, c.g, c.b, int(a[0] * 100.f), int(a[1] * 100.f), int(a[2] * 100.f), int(a[3] * 100.f)); } d.veiculos = v; }
    for (int i = 0; i < 64; ++i) if (visitado[std::size_t(i)]) d.visitados |= 1ull << i;
    if (!(d == ultimoSalvo) && Salvo::gravar(arquivoSave(), d)) ultimoSalvo = d;
  };
  const auto pagar = [&](float valor, bool doHospital = false) { const float p = std::min(std::max(0.f, dinheiro), valor); dinheiro -= p; divida += valor - p; if (doHospital) divHosp += valor - p; return valor - p; }; // o que faltar vira dívida
  bool pedeRoupa = false;
  int pedeCarro = -1;
  Vivo vivo{vida, dinheiro, hora, dia, player, painel, salas, portas, trans, phys, jornal, toast, sizeof toast, toastT, pedeSalvar, rig.yaw, pedeRoupa, pedeCarro, fome};
  // carro na água: afunda e o motor afoga; depois que o jogador se afasta, o guincho o devolve ao último lugar seco (ninguém perde o carro)
  const auto carroNaAgua = [&](Vehicle &v, float dt, float chao, Vector3 foco) {
    const Vector3 p = v.position(phys); const float margem = ter.lagos.margem(p.x, p.z), fundo = margem > 0 && p.y - chao < 1.6f ? multidao.agua(multidao.aguaUd, p.x, chao, p.z) : 0.f; const bool antes = v.afogou, molhado = v.afunda > 0.05f;
    if (fundo <= 0 && v.afunda <= 0 && !v.afogou) { if (margem < -4.f && p.y - chao < 1.2f) { const Vector3 f = v.forward(phys); v.secoX = p.x; v.secoY = p.y; v.secoZ = p.z; v.secoH = std::atan2(f.x, f.z); } return; }
    v.molhar(phys, fundo, dt); if (fundo > 0.1f && !molhado) Som::agua(1.f);
    if (v.afogou && !antes && &v == ee.carro) vivo.avisar("O carro afogou! Desça e nade até a margem.", 5.f);
    if (v.tAgua > 8.f && &v != ee.carro && v.secoX < 1e8f && std::hypot(foco.x - p.x, foco.z - p.z) > 14.f && !(ee.estado == Estado::ENTRANDO || ee.estado == Estado::SAINDO) && std::hypot(foco.x - v.secoX, foco.z - v.secoZ) > 4.f) {
      v.teleport(phys, v.secoX, mapa->height(v.secoX, v.secoZ) + 0.8f, v.secoZ, v.secoH); if (std::hypot(foco.x - p.x, foco.z - p.z) < 150.f) vivo.avisar("O guincho tirou seu carro da água e o deixou na margem.", 5.f); }
  };
  Aeroporto::Mundo mundoAero{procurado, ee, guia, lugaresIdx, hosp, mapa.get()};
  const auto entrarNaSala = [&](Planta::Tipo t, float x, float y, float z, float yw) { // tela preta: monta o ambiente embaixo da porta
    fora0 = {x + std::sin(yw) * 0.8f, z + std::cos(yw) * 0.8f, yw}; tombo.cancelar(player, corpos); if (salas.noLugar()) { culto.desmontou(vivo); salas.fechar(phys); } salas.abrir(t, x, y, z, phys, qualidade == 0 ? 26 : Salas::N, amb.comMorador(t)); multidao.chao = nullptr;
    const Vector3 e = salas.de().entrada; player.teleport(RVec3(e.x, e.y, e.z)); player.speed = 0; player.piso = 0; player.heading = salas.de().entradaYaw; rig.yaw = player.heading + PI; rig.pitch = 0.2f; if (mapa) mapa->busy = true; amb.entrou(vivo); culto.entrou(vivo); aero.montou(vivo); aero.entrou(vivo);
  };
  const auto sairDaSala = [&] {
    amb.saiu(vivo); culto.saiu(vivo); aero.saiu(vivo); salas.fechar(phys); if (amb.tirarDenuncia()) { procurado.impor(std::max(procurado.level, 1)); procurado.ux = fora0.x; procurado.uz = fora0.z; std::snprintf(toast, sizeof toast, "O morador chamou a polícia!"); toastT = 5; } if (mapa) { multidao.chao = +[](void *u, float x, float z) { return static_cast<Streamer *>(u)->height(x, z); }; mapa->busy = true; }
    player.teleport(RVec3(fora0.x, (mapa ? mapa->height(fora0.x, fora0.z) : 0.f) + 0.3f, fora0.z)); player.speed = 0; player.heading = fora0.yaw; rig.yaw = fora0.yaw + PI; player.clipeForcado = -1;
  };
  // SALAS NO LUGAR REAL: montadas atrás da própria porta quando o jogador chega perto; ele entra e sai andando, sem tela preta
  player.sala = &salas.filtro; rig.sala = &salas.filtroCam; bool estavaNaSala = false; float esperaPorta = 0;
  float dtSala = 0;
  constexpr int PUBLICAS = 4;
  const auto lugarDaSala = [&](int k, Planta::Tipo &t, Moldura &f, float &y) { // k: 0 a igreja, 1 o hospital, 2 o terminal, 3 a penitenciária, depois as casas
    if (k == 0) { t = Planta::IGREJA; f = culto.moldura(); y = culto.piso(); return culto.achou() && !culto.fora && !cidade; }
    if (k == 1) { t = Planta::HOSPITAL; f = socorroRua.moldura(); y = socorroRua.piso(); return socorroRua.achou(); }
    if (k == 2) { t = Planta::TERMINAL; f = aero.moldura(); y = aero.piso(); return aero.achou(); }
    if (k == 3) { t = Planta::PRISAO; f = prisaoRua.moldura(); y = prisaoRua.piso(); return prisaoRua.achou(); }
    t = Ambientes::tipo(k - PUBLICAS); return amb.ondeAbre(k - PUBLICAS, f, y);
  };
  const auto vagaDe = [](int k) { return k == 0 ? int(Culto::PORTA) : k == 1 ? int(PredioRua::HOSPITAL) : k == 2 ? int(Aeroporto::PORTA) : k == 3 ? int(PredioRua::PRISAO) : Ambientes::vaga(k - PUBLICAS); };
  const auto ehPublica = [&](int porta) { return porta == vagaDe(0) || porta == vagaDe(1) || porta == vagaDe(2) || porta == vagaDe(3); }; // abre sozinha para quem chega
  bool salaCarregou = false; // montou ou fechou uma sala neste quadro
  const auto montarNoLugar = [&](int k) {
    Planta::Tipo t; Moldura f; float y = 0; lugarDaSala(k, t, f, y); const double t0 = GetTime(); salas.abrirNoLugar(t, f, y, phys, qualidade == 0 ? 26 : Salas::N, vagaDe(k), amb.comMorador(t)); culto.montou(vivo); aero.montou(vivo); salaCarregou = true; if (mapa) mapa->busy = true;
    Log::info("RJ: sala montada no lugar em %.1f ms", (GetTime() - t0) * 1000.0);
  };
  const auto cuidarDaSalaNoLugar = [&] {
    if (salas.montada() && !salas.noLugar()) { estavaNaSala = false; return; }
    const Vector3 p = player.position(); const bool aPe = ee.estado == Estado::APE; Planta::Tipo t; Moldura f; float y = 0; constexpr int VAGAS = PUBLICAS + Ambientes::TODAS;
    if (salas.noLugar() && !salas.ativa()) { // longe, ou com outra porta mais perto: sai da memória
      const float d = std::hypot(p.x - salas.vao.f.ox, p.z - salas.vao.f.oz); bool outra = false;
      if (d > 14.f) for (int k = 0; k < VAGAS; ++k) outra = outra || (vagaDe(k) != salas.porta && lugarDaSala(k, t, f, y) && std::hypot(p.x - f.ox, p.z - f.oz) < (k >= PUBLICAS ? 9.f : 13.f));
      if (outra || d > (ehPublica(salas.porta) ? 45.f : 24.f)) { culto.desmontou(vivo); if (!ehPublica(salas.porta)) portas.p[std::size_t(salas.porta)].livre = false; salas.fechar(phys); salaCarregou = true; if (mapa) mapa->busy = true; }
    }
    if (!salas.montada() && !trans.ativa() && !hosp.ocupado() && (aPe || (ee.carro && std::fabs(ee.carro->speed(phys)) < 6.f))) {
      int b = -1; float bd = 1e9f; for (int k = 0; k < VAGAS; ++k) if (lugarDaSala(k, t, f, y)) if (const float d = std::hypot(p.x - f.ox, p.z - f.oz); d < (k >= PUBLICAS ? 12.f : 26.f) && d < bd) { bd = d; b = k; }
      if (b >= 0) montarNoLugar(b);
    }
    if (salas.noLugar()) {
      const float d = std::hypot(p.x - salas.vao.f.ox, p.z - salas.vao.f.oz); const bool publica = ehPublica(salas.porta);
      if (salas.pedeAbrir && !salas.ativa() && d > 7.f) salas.pedeAbrir = false; // foi embora: a porta da casa bate
      salas.aberta += ((salas.ativa() || (publica ? d < 14.f : salas.pedeAbrir) ? 1.f : 0.f) - salas.aberta) * std::min(1.f, dtSala * 5.f);
      if (!publica) portas.p[std::size_t(salas.porta)].livre = salas.pedeAbrir || salas.ativa();
      if (aPe) salas.passar(p); else if (salas.ativa()) salas.passar({p.x, p.y, p.z + 1e4f});
    }
    { const auto da = [&](int porta) { return salas.noLugar() && salas.porta == porta ? salas.aberta : 0.f; }; culto.aberta = da(Culto::PORTA); socorroRua.aberta = da(PredioRua::HOSPITAL); prisaoRua.aberta = da(PredioRua::PRISAO); aero.aberta = da(Aeroporto::PORTA); }
    const bool la = salas.noLugar() && salas.ativa();
    if (la != estavaNaSala) {
      estavaNaSala = la; if (la) { amb.entrou(vivo); culto.entrou(vivo); aero.entrou(vivo); } else { amb.saiu(vivo); culto.saiu(vivo); aero.saiu(vivo); }
      if (!la && amb.tirarDenuncia()) { procurado.impor(std::max(procurado.level, 1)); procurado.ux = p.x; procurado.uz = p.z; vivo.avisar("O morador chamou a polícia!", 5.f); }
    }
  };
  Som::entrando();
  if (mapa) mapa->setOrcamento(Streamer::ORCAMENTO_JOGO); // daqui em diante os blocos chegam aos poucos
  // testes de comportamento: a simulação espera o mapa e as calçadas em vez de correr à frente deles (rodada repetível e sem espera cega)
  const bool semDesenho = teste && std::getenv("ATJ_SEM_DESENHO") != nullptr; const int desenhaCada = teste && std::getenv("ATJ_DESENHA_CADA") ? std::max(1, std::atoi(std::getenv("ATJ_DESENHA_CADA"))) : 1;
  if (semDesenho) { calcadas.sincrona = true; for (int i = 0; i < 4000 && !lugaresIdx.finished(); ++i) WaitTime(0.005); } // os lugares achados (hospital, delegacia) mudam o que acontece na rua
  if (const char *q = teste ? std::getenv("ATJ_SEMENTE") : nullptr) { const auto k = std::uint32_t(std::atoi(q)) * 7919u + 1u; pedestres.semente(k); transito.semente(k * 31u); } // sem isto, sempre a mesma
  TempoTeste tempo; tempo.comecar(teste); if (mapa) mapa->tirarEspera();
  Diario::Estado diario; Pausa::Estado pausa; PainelEfeitos::Estado comparar; bool sair = false, focada = IsWindowFocused();
  bool naPedreira = false; // a pé, longe de carro, dentro da pedreira: o E planta carga
  const auto podeCarga = [&] {
    if (!pedreira.viva() || ee.estado != Estado::APE || salas.ativa() || tombo.ativo()) return false;
    const Vector3 q = player.position(); if (pedreira.onde().dentro(q.x, q.z) < Cava::BEIRA - 4.f) return false;
    for (const Vehicle *v : cars) if (Vector3Distance(v->position(phys), q) < 4.5f) return false;
    return true;
  };
  const auto pausar = [&](bool abre) {
    if (pausa.aberta == abre) return;
    pausa = {}; pausa.aberta = abre; diario.aberto = false;
    if (abre) { EnableCursor(); salvarJogo(); Som::update(0, 0, false, -1.f, false); Som::ambiente(0, true); Som::raspao(0); Som::pneu(0); Som::transito(0, 0); }
    else DisableCursor();
  };
  // ---- celular do personagem: o que ele mostra e o que ele faz ----
  bool gpsCel = false; float gpsX = 0, gpsZ = 0, casaX = 0, casaZ = 0, tFoto = 0, tClarao = 0, girouDe = 0; char gpsNome[48] = "", cultoTxt[3][48]{}, vooTxt[48] = "", vagaTxt[24] = "", missaoTxt[72] = ""; bool selfie = false; Celular::Dados dc;
  const auto aeroNoMapa = [&](float &x, float &z) { if (aero.achou()) { x = aero.onde().x; z = aero.onde().z; return true; } return lugaresIdx.aeroporto(x, z); }; // a porta do terminal; antes de chegar perto, o lugar dele no mapa
  const auto dadosCelular = [&] {
    dc.dinheiro = dinheiro; dc.divida = divida; dc.hospital = std::min(divHosp, divida); dc.vida = vida; dc.hora = hora; dc.dia = dia; dc.procurado = procurado.level; dc.passagem = aero.nomePassagem();
    std::snprintf(missaoTxt, sizeof missaoTxt, "%s", temMissoes && missoes.missao() < missoes.total() ? missoes.titulo() : ""); dc.missao = missaoTxt; // cópia: o texto original muda junto com a missão
    const bool conversa = prog.aberto(); if (!cel.aberto && !conversa) return; // o Craudinho responde com os mesmos dados
    dc.objetivo = temMissoes ? missoes.objetivo() : ""; dc.proximoCulto = culto.proximo(dia, hora); for (int i = 0; i < 3; ++i) { cultoTxt[i][0] = 0; if (i < culto.horarios()) culto.linhaHorario(i, cultoTxt[i], sizeof cultoTxt[i]); dc.culto[i] = cultoTxt[i]; }
    int h = 0, m = 0; if (aero.temPassagem()) aero.horaDoVoo(vivo, 0, h, m); std::snprintf(vooTxt, sizeof vooTxt, "Próximo embarque às %02d:%02d", h, m); dc.voo = vooTxt; dc.casa = cidade ? "Você está viajando" : amb.comprada ? "Casa própria no bairro" : "Há uma casa à venda no bairro";
    dc.nNegocios = 0; dc.diasGuardados = economia.diasGuardados; dc.temGaragem = economia.dono(economia.indice("garagem")) && !cidade;
    for (std::size_t i = 0; i < economia.negocios.size() && i < dc.negocio.size(); ++i, ++dc.nNegocios) { const auto &g = economia.negocios[i]; dc.negocio[i] = {g.nome.c_str(), comercio.falta(int(i)).empty() ? "" : liberaNegocio[i].c_str(), g.preco, g.renda, economia.noCaixa(int(i), dia), economia.dono(int(i))}; }
    dc.nTrabalhos = 0; dc.trabalhando = trab.atual; dc.linhaTrabalho = trab.linha();
    if ((cel.tela == Celular::TRABALHOS || conversa) && !cidade) for (std::size_t i = 0; i < trab.lista.size() && i < dc.trabalho.size(); ++i, ++dc.nTrabalhos) {
      const Trabalhos::Dados &q = trab.lista[i]; Celular::Trabalho &c = dc.trabalho[i]; c.nome = q.nome.c_str(); c.falta = comercio.liberado(q.missao) ? "" : liberaTrabalho[i].c_str(); std::snprintf(c.texto, sizeof c.texto, "%s", q.texto.c_str());
      if (q.tipo == Trabalhos::CORRIDA && q.recorde > 0) std::snprintf(c.marca, sizeof c.marca, "%.0f km/h%s", double(q.recorde), q.medalha == 3 ? " ouro" : q.medalha == 2 ? " prata" : q.medalha == 1 ? " bronze" : ""); else if (q.tipo == Trabalhos::TRILHA && q.recorde > 0) std::snprintf(c.marca, sizeof c.marca, "%.0f s", double(q.recorde)); else if (q.feitos) std::snprintf(c.marca, sizeof c.marca, "%d feito%s", q.feitos, q.feitos == 1 ? "" : "s"); else c.marca[0] = 0;
    }
    dc.nAnuncios = 0; dc.dataAnuncio = imoveis.data.c_str();
    if (cel.tela == Celular::IMOVEIS && !cidade) { // os do jogador primeiro, depois os mais perto
      int qual[Celular::MAX_CASAS]; const Vector3 p = player.position(); dc.nAnuncios = imoveis.maisPerto(p.x, p.z, qual, Celular::MAX_CASAS);
      for (int i = 0; i < dc.nAnuncios; ++i) { const Imoveis::Imovel &q = imoveis.lista[std::size_t(qual[i])]; Celular::Casa &c = dc.anuncio[std::size_t(i)]; c.rua = q.rua.c_str(); c.bairro = q.bairro.c_str(); c.situacao = q.comprado ? "sua casa" : imoveis.meu(qual[i]) ? "alugada por você" : ""; c.m2 = q.m2; c.quartos = q.quartos; c.venda[0] = c.aluguel[0] = 0; if (q.venda > 0) Imoveis::reais(q.venda, c.venda, sizeof c.venda); if (q.aluguel > 0) Imoveis::reais(q.aluguel, c.aluguel, sizeof c.aluguel); c.x = q.l.ok ? q.l.x + std::sin(q.l.yaw) * 1.5f : q.x; c.z = q.l.ok ? q.l.z + std::cos(q.l.yaw) * 1.5f : q.z; }
    }
    std::snprintf(oficioTxt, sizeof oficioTxt, "%s · escreva prompts para o Craudinho Códi e entregue programas", prog.niveis.empty() ? "" : prog.niveis[std::size_t(prog.nivel())].nome.c_str()); dc.programador = oficioTxt;
    dc.linhaCorrida = carona.linha(); dc.naCorrida = carona.dentro();
    dc.nDestinos = 0; const auto vai = [&](const char *n, float x, float z) { if (dc.nDestinos < Celular::DESTINOS) dc.destino[std::size_t(dc.nDestinos++)] = {n, x, z}; };
    if (float x, z; aeroNoMapa(x, z)) vai("Aeroporto (viagens)", x, z); if (aero.campo.pronto()) { vai("Hangar: avião e helicóptero", aero.campo.vagas[Campo::V_HANGAR].x, aero.campo.vagas[Campo::V_HANGAR].z); }
    if (portas.p[1 + Ambientes::A_VENDA].ok) { casaX = portas.p[1 + Ambientes::A_VENDA].x; casaZ = portas.p[1 + Ambientes::A_VENDA].z; }
    if (casaX != 0) vai(amb.comprada ? "Minha casa" : "Casa à venda", casaX, casaZ);
    if (float x, z; amb.ondeCentro(x, z)) vai(amb.centro.comprado ? "Meu apartamento" : "Apartamento à venda", x, z);
    if (culto.achou() && !culto.fora) vai("Igreja", culto.onde().x, culto.onde().z);
    static const struct { const char *id, *nome; } PUB[] = {{"hospital", "Hospital mais perto"}, {"delegacia", "Delegacia mais perto"}};
    for (const auto &q : PUB) if (float x = player.position().x, z = player.position().z; lugaresIdx.publico(interiores.catalogo().id(q.id), x, z)) vai(q.nome, x, z);
    if (float x, z; !cidade && cemiterio.onde(lugaresIdx, x, z)) vai("Cemitério", x, z);
    dc.nQuedas = quedas.total(); dc.prediosCaidos = quedas.predios(); dc.sepultados = quedas.mortos(); dc.prejuizoQuedas = quedas.prejuizo();
    if (prisaoRua.achou()) vai("Penitenciária", prisaoRua.onde().x, prisaoRua.onde().z);
    if (!cidade && pedreira.achou()) vai("Pedreira (lugar fictício)", pedreira.onde().x + pedreira.onde().ex * (Cava::MEIO + 6.f), pedreira.onde().z + pedreira.onde().ez * (Cava::MEIO + 6.f));
    if (ultimoCarro) { const Vector3 q = ultimoCarro->position(phys); const char *onde = nullptr; for (int k = 0; k < N_CARROS; ++k) if (cars[k] == ultimoCarro) onde = shopping.vagaDoCarro(k); const bool noPatio = onde != nullptr; if (noPatio) std::snprintf(vagaTxt, sizeof vagaTxt, "Meu carro: %s", onde); vai(noPatio ? vagaTxt : "Meu último veículo", q.x, q.z); }
    if (cel.tela == Celular::CORRIDA || conversa) { // o aplicativo de corridas também leva à missão e ao que foi marcado no mapa, com o preço de cada um
      if (float x, z; temMissoes && verMarcador && missoes.marcador(x, z)) { std::snprintf(missaoCarona, sizeof missaoCarona, "Missão: %s", missaoTxt); vai(missaoCarona, x, z); }
      if (gpsCel) vai(gpsNome, gpsX, gpsZ); else if (float x, z; gpsLugar >= 0 && lugaresIdx.get(gpsLugar, x, z)) vai(guia.lugares[std::size_t(gpsLugar)].nome.c_str(), x, z);
      const Vector3 q = player.position(); for (int i = 0; i < dc.nDestinos; ++i) { Celular::Destino &o = dc.destino[std::size_t(i)]; o.preco = carona.preco(q.x, q.z, o.x, o.z); }
    }
    for (int k = 0; k < Evolucao::N; ++k) dc.evolucao[std::size_t(k)] = int(evolui.xp[std::size_t(k)]); dc.corpo = evolui.comoEsta(); dc.nCachos = 0; dc.totalCachos = colecao.total(); if (!cidade) for (const auto &l : colecao.locais) if (dc.nCachos < int(dc.cachos.size())) dc.cachos[std::size_t(dc.nCachos++)] = {guia.lugares[std::size_t(l.guia)].nome.c_str(), l.guia, colecao.faltam(l)};
    dc.gps = gpsCel || gpsLugar >= 0; dc.gpsNome = gpsCel ? gpsNome : gpsLugar >= 0 ? guia.lugares[std::size_t(gpsLugar)].nome.c_str() : "";
    dc.ruas = &grafo; dc.transito = &transito; const Vector3 p = player.position(); dc.x = p.x; dc.z = p.z; dc.camera = rig.yaw; dc.rumo = player.heading; dc.temMarca = temMarc; dc.mx = marcX; dc.mz = marcZ; dc.t = simT;
  };
  const auto rotuloCel = [&](const char *t, float s = 5.f) { std::snprintf(toast, sizeof toast, "%s", t); toastT = s; };
  const auto trazer = [&](Vehicle *v) { Vector3 rp; float rh; const Vector3 p = player.position(); if (!v || !mapa || !mapa->nearestRoad(p.x + std::sin(rig.yaw + PI) * 9.f, p.z + std::cos(rig.yaw + PI) * 9.f, rp, rh)) return false; v->consertar(); transito.limpar(phys, rp.x, rp.z, 6.f); v->teleport(phys, rp.x, mapa->height(rp.x, rp.z) + 0.8f, rp.z, rh + PI); return true; };
  /** Põe na rua, perto do jogador, o veículo que o trabalho empresta. */
  const auto trazerServico = [&](CarType tipo) {
    if (ee.carro && deServico(ee.carro->type)) return ee.carro->type == tipo;
    Vector3 rp; float rh; const Vector3 p = player.position(); const float a = rig.yaw + PI; Vehicle *v = &servico[tipo == CarType::AMBULANCIA];
    for (int k = 0; k < 24; ++k) { // procura trecho largo em volta: ônibus não cabe em viela
      const float g = a + (k & 1 ? -0.6f : 0.6f) * float((k % 6 + 1) / 2), r = 10.f + 9.f * float(k / 6); if (!mapa || !mapa->nearestRoad(p.x + std::sin(g) * r, p.z + std::cos(g) * r, rp, rh)) continue;
      float tt; const int e = grafo.nearestEdge(rp.x, rp.z, tt, 12.f); if (k < 18 && (e < 0 || grafo.edges[std::size_t(e)].w < 5.5f)) continue;
      const float hl = carSpec(tipo).halfL; bool livre = std::hypot(rp.x - p.x, rp.z - p.z) > hl + 1.5f; for (int i = 0; i < N_CARROS; ++i) { const Vector3 o = carros[i].position(phys); livre &= std::hypot(o.x - rp.x, o.z - rp.z) > hl + 3.5f; } if (!livre) continue;
      if (cars.size() > N_CARROS) cars[N_CARROS]->noMundo(phys, false);
      transito.limpar(phys, rp.x, rp.z, hl + 4.f); v->noMundo(phys, true); v->consertar(); v->teleport(phys, rp.x, mapa->height(rp.x, rp.z) + 0.8f, rp.z, rh + PI); todos[N_CARROS] = v; cars = {todos, std::size_t(N_CARROS) + 1}; return true;
    }
    return false;
  };
  /** DESTRAVAR (pausa): leva a pé para a calçada livre mais perto (da loja, para a frente dela) ou, no veículo, para a rua mais perto. Não mexe em missão, dinheiro nem vida. */
  const auto destravar = [&]() -> bool {
    if (!mapa || cidade || aero.voo.ativo || ee.estado == Estado::CARONA || trans.ativa() || hosp.ocupado() || pena.ocupado() || shopping.dentro || ee.estado == Estado::ENTRANDO || ee.estado == Estado::SAINDO) return false;
    const Vector3 p = ee.carro && ee.estado == Estado::DIRIGINDO ? ee.carro->position(phys) : player.position();
    if (ee.estado == Estado::DIRIGINDO && ee.carro) {
      Vector3 rp; float rh; for (int k = 0; k < 16; ++k) { const float g = float(k) * 2.4f, d = 7.f * std::sqrt(float(k)); if (!mapa->nearestRoad(p.x + std::sin(g) * d, p.z + std::cos(g) * d, rp, rh) || !mapa->ready(rp.x, rp.z)) continue;
        bool livre = true; for (const Vehicle *o : cars) if (o != ee.carro) { const Vector3 q = o->position(phys); livre &= std::hypot(q.x - rp.x, q.z - rp.z) > carSpec(ee.carro->type).halfL + 3.5f; } if (!livre) continue;
        transito.limpar(phys, rp.x, rp.z, carSpec(ee.carro->type).halfL + 4.f); ee.carro->teleport(phys, rp.x, mapa->height(rp.x, rp.z) + 0.6f, rp.z, rh + PI); return true; }
      return false;
    }
    if (salas.ativa()) { if (salas.noLugar()) { const Moldura &f = salas.vao.f; fora0 = {f.ox, f.oz, 0}; culto.desmontou(vivo); salas.fechar(phys); } else { sairDaSala(); return true; } }
    tombo.cancelar(player, corpos); player.clipeForcado = -1; JPH::CapsuleShape corpo(0.5f, 0.32f); corpo.SetEmbedded(); const JPH::SpecifiedObjectLayerFilter fixo(Layer::STATIC), movel(Layer::MOVING);
    const auto livre = [&](float x, float y, float z) { const JPH::RMat44 em = JPH::RMat44::sTranslation(JPH::RVec3(x, y + 1.15f, z)); JPH::CollideShapeSettings cfg; cfg.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces; JPH::AnyHitCollisionCollector<JPH::CollideShapeCollector> a, b; const auto &q = phys.sys.GetNarrowPhaseQuery();
      q.CollideShape(&corpo, JPH::Vec3::sReplicate(1.f), em, cfg, JPH::RVec3::sZero(), a, {}, fixo); q.CollideShape(&corpo, JPH::Vec3::sReplicate(1.f), em, cfg, JPH::RVec3::sZero(), b, {}, movel); return !a.HadHit() && !b.HadHit() && CameraRig::livre(phys, {x, y + 40.f, z}, {x, y + 1.9f, z}) >= 1.f; }; // de pé, sem nada em volta e a céu aberto
    const auto leva = [&](float x, float z) { if (!mapa->ready(x, z)) return false; const float y = mapa->height(x, z); if (!livre(x, y, z)) return false; player.teleport(RVec3(x, y + 0.3f, z)); player.speed = 0; return true; };
    float x, z, r; if (dom.pronto() && domPose.naArea(p.x, p.z)) { dom.inicio(x, z); for (int k = 0; k < 6; ++k) if (leva(x + std::cos(domPose.h) * float(k), z - std::sin(domPose.h) * float(k))) return true; }
    for (int k = 0; k < 40; ++k) { const float g = float(k) * 2.4f, d = 5.f * std::sqrt(float(k)); if (grafo.naCalcada(p.x + std::sin(g) * d, p.z + std::cos(g) * d, 60.f, x, z, r) && leva(x, z)) return true; }
    return false;
  };
  /** Acabou o trabalho: o veículo sai do mundo quando o jogador já desceu e se afastou (ou na hora, com `ja`). */
  const auto guardarServico = [&](bool ja) {
    if (cars.size() <= N_CARROS || cars[N_CARROS] == ee.carro) return; const Vector3 q = cars[N_CARROS]->position(phys), p = player.position();
    if (!ja && (std::hypot(q.x - p.x, q.z - p.z) < 45.f || (trab.atual >= 0 && Trabalhos::pede(trab.lista[std::size_t(trab.atual)].tipo) == cars[N_CARROS]->type))) return;
    cars[N_CARROS]->noMundo(phys, false); cars = {todos, std::size_t(N_CARROS)};
  };
  // sai do carro da corrida para a calçada mais perto (à direita, se não há calçada mapeada)
  const auto sairDaCarona = [&] {
    if (ee.estado != Estado::CARONA) return; const int i = carona.carro(); Vector3 p = player.position();
    if (i >= 0) { const auto k = std::size_t(i); const float fx = std::sin(transito.yaw[k]), fz = std::cos(transito.yaw[k]), l = carSpec(transito.type[k]).halfW + 1.f; p = {transito.x[k] - fz * l, 0, transito.z[k] + fx * l}; }
    if (float x, z, r; grafo.naCalcada(p.x, p.z, 9.f, x, z, r)) p = {x, 0, z};
    ee.estado = Estado::APE; player.visible = true; player.clipeForcado = -1; player.speed = 0; player.teleport(RVec3(p.x, (mapa ? mapa->height(p.x, p.z) : 0.f) + 0.3f, p.z)); transito.comJogador = -1;
  };
  // ---- outra cidade: o mundo muda de lugar com a tela preta (o avião já pousou) ----
  bool faltaCarros = false; if (cidade) aero.mudar(cidade->receita().aeroportos.empty() ? cidade->receita().nome : cidade->receita().aeroportos[0].nome, phys, portas);
  const auto mudarDeCidade = [&] {
    if (!cidade) { emCasa.comprada = amb.comprada; emCasa.x = amb.ancoraX(); emCasa.z = amb.ancoraZ(); guardarCarros(); emCasa.semLugar = false; emCasa.aeroX = aero.onde().x; emCasa.aeroZ = aero.onde().z; } // saindo de Jundiaí
    cidade = viagem.aqui() >= 0 ? viagem.cidade() : nullptr; if (cidade) mapa->setCidade(cidade); // na volta, os blocos de lá ainda saem da memória: ver `liberar`
    quedas.cidadeAgora = cidade ? cidade->receita().nome : std::string(); if (mapa) mapa->definirRuinas(quedas.ruinas(quedas.cidadeAgora));
    lugaresIdx.setCidade(cidade); culto.fora = amb.semVenda = cidade != nullptr; temMissoes = missoesProntas && !cidade; temCaso = casoPronto && !cidade;
    aero.mudar(!cidade ? std::string() : cidade->receita().aeroportos.empty() ? cidade->receita().nome : cidade->receita().aeroportos[0].nome, phys, portas);
    gpsCel = false; gpsLugar = -1; frota.esquecer(); trazido = nullptr; ultimoCarro = nullptr; carroDoRadio = nullptr; bairroAntes = nullptr; caderno.marcado = -1; taxi.on = false; trab.parar(); guardarServico(true); sairDaCarona(); carona.cancelar(transito); policia.encerrar(procurado, transito, phys); casaX = casaZ = 0;
    float x = 0, z = 0; if (cidade) { const Vector2 q = cidade->chegada(); x = q.x; z = q.y; } else if (!lugaresIdx.aeroporto(x, z)) { x = emCasa.aeroX; z = emCasa.aeroZ; } // sem o lugar do aeroporto: o de onde saiu, ou o começo do jogo
    if (cidade) { amb.comprada = false; amb.ancorar(x, z); std::snprintf(rua, sizeof rua, "%s", cidade->receita().nome.c_str()); }
    else {
      float cx = x, cz = z; if (dom.pronto()) dom.inicio(cx, cz);
      amb.comprada = emCasa.comprada; if (emCasa.x != 0 || emCasa.z != 0) amb.ancorar(emCasa.x, emCasa.z); else amb.ancorar(cx, cz);
      if (emCasa.semLugar) missoes.definirPonto("casa", cx, cz); // o jogo abriu já na outra cidade
      if (!temNoticias && !teste) { temNoticias = true; noticias.iniciar(arquivo("noticias.json", ATJ_MISSOES), proj); }
      if (!temSerra && !std::getenv("ATJ_SEM_SERRA")) { temSerra = true; serra.iniciar(proj); }
      std::snprintf(rua, sizeof rua, "Jundiaí");
    }
    trans.x = x; trans.z = z; trans.tipo = -2; trans.limite = 90.f; faltaCarros = true; relogioSalvo.ja();
    Log::info("RJ: viagem: desembarque em %s", viagem.nomeDe(viagem.aqui()));
  };
  /** Estaciona o veículo do jogador do tipo `tipo` junto ao meio-fio mais perto dele (missões). nullptr: a rua ainda não chegou. */
  const auto estacionarPerto = [&](CarType tipo, Vector3 p) -> Vehicle * {
    Vehicle *v = nullptr; for (Vehicle &c : carros) if (c.type == tipo && &c != ee.carro) v = &c;
    if (!v) return nullptr;
    constexpr float DO_MEIO_FIO = 2.75f; // m do ponto na calçada até o meio do carro encostado
    for (int k = 0; k < 16; ++k) { // em volta do jogador, cada vez mais longe
      const float a = 0.785f * float(k), raio = 11.f + 4.f * float(k / 4); float x, z, rua;
      if (!grafo.naCalcada(p.x + std::cos(a) * raio, p.z + std::sin(a) * raio, 40.f, x, z, rua) || !mapa->ready(x, z)) continue;
      x += std::sin(rua) * DO_MEIO_FIO; z += std::cos(rua) * DO_MEIO_FIO;
      bool livre = std::hypot(x - p.x, z - p.z) > 4.f;
      for (const Vehicle &c : carros) if (&c != v) { const Vector3 o = c.position(phys); livre &= std::hypot(o.x - x, o.z - z) > 6.f; }
      if (!livre) continue;
      transito.limpar(phys, x, z, 6.f); v->consertar();
      v->teleport(phys, x, mapa->height(x, z) + 0.8f, z, rua - PI * 0.5f); // meio-fio à direita
      return v;
    }
    return nullptr;
  };
  // os carros vêm depois do chão: na outra cidade, uma fila de carros perto do terminal; em Jundiaí, onde o jogador os deixou
  const auto trazerCarros = [&] {
    faltaCarros = false; const bool deCasa = !cidade && emCasa.tem && !emCasa.semLugar; Vector3 rp{}; float rh = 0; if (!deCasa && !mapa->nearestRoad(player.position().x, player.position().z, rp, rh)) return;
    if (!deCasa) transito.limpar(phys, rp.x, rp.z, 70.f);
    for (int i = 0; i < N_CARROS; ++i) {
      if (deCasa ? emCasa.fora[std::size_t(i)] : naGaragem(i)) { carros[i].guardar(phys); if (deCasa) { carros[i].cor = emCasa.cor[i]; std::copy_n(emCasa.dano[std::size_t(i)].begin(), 4, carros[i].dano); } continue; }
      float x, z, giro; if (deCasa) { x = emCasa.p[i].x; z = emCasa.p[i].z; giro = emCasa.giro[i]; } else vagaDoCarro(i, rp, rh, x, z, giro);
      carros[i].consertar(); if (!cidade && emCasa.tem) { carros[i].cor = emCasa.cor[i]; std::copy_n(emCasa.dano[std::size_t(i)].begin(), 4, carros[i].dano); } else carros[i].cor = cores[i];
      carros[i].teleport(phys, x, deCasa ? emCasa.p[i].y + 0.3f : mapa->height(x, z) + 0.8f, z, giro);
    }
    if (!cidade) { if (emCasa.ultimo >= 0) ultimoCarro = &carros[emCasa.ultimo]; emCasa.tem = false; }
  };
  /** Dentro de um bar, a pé: tem sinuca e truco. */
  const auto noBar = [&] { const InteriorInfo *q = interiores.atual(); return q && ee.estado == Estado::APE && !salas.ativa() && !cel.aberto && interiores.catalogo().tipos[std::size_t(q->tipo)].id == "bar"; };
  const auto usarCelular = [&](Celular::Acao a, int v) {
    switch (a) {
    case Celular::GPS: if (v < dc.nDestinos) { const Celular::Destino &q = dc.destino[std::size_t(v)]; gpsCel = true; gpsLugar = -1; gpsX = q.x; gpsZ = q.z; std::snprintf(gpsNome, sizeof gpsNome, "%s", q.nome); rotuloCel(TextFormat("GPS ligado: %s", gpsNome)); cel.aberto = false; } break;
    case Celular::GPS_CASA: if (v < dc.nAnuncios) { const Celular::Casa &q = dc.anuncio[std::size_t(v)]; gpsCel = true; gpsLugar = -1; gpsX = q.x; gpsZ = q.z; std::snprintf(gpsNome, sizeof gpsNome, "%s", q.rua); rotuloCel(TextFormat("GPS ligado: %s", gpsNome)); cel.aberto = false; } break;
    case Celular::GPS_LUGAR: if (float x, z; lugaresIdx.get(v, x, z)) { gpsCel = false; gpsLugar = v; rotuloCel(TextFormat("GPS ligado: %s", guia.lugares[std::size_t(v)].nome.c_str())); cel.aberto = false; } else rotuloCel("O mapa ainda está procurando esse lugar. Tente daqui a pouco"); break;
    case Celular::GPS_LIMPA: gpsCel = false; gpsLugar = -1; break;
    case Celular::GUIA: cel.aberto = false; guiaAberto = true; gpsCel = false; break;
    case Celular::PAGAR: { const float p = std::min({float(v), divida, std::max(0.f, dinheiro)}); dinheiro -= p; divida -= p; divHosp = std::max(0.f, divHosp - p); if (divida < 0.01f) divida = divHosp = 0; salvarJogo(); break; }
    case Celular::CARRO: if (Vehicle *q = ultimoCarro ? ultimoCarro : &carros[0]; dc.temGaragem && ee.estado == Estado::APE) { cel.aberto = false; rotuloCel(estacionarPerto(q->type, player.position()) ? "Seu carro está no meio-fio, aqui perto" : "Não há rua perto para deixar o carro"); } break;
    case Celular::NEGOCIO: if (char r[96]; comercio.negociar(v, dinheiro, dia, r, sizeof r)) { rotuloCel(r); salvarJogo(); } break;
    case Celular::TRABALHO: // um serviço por vez: encerra o táxi e o GPS para a luz mostrar o caminho dele
      if (v < 0) { trab.parar("Trabalho encerrado"); break; }
      if (cidade || v >= int(trab.lista.size()) || !comercio.liberado(trab.lista[std::size_t(v)].missao)) break;
      if (taxi.on) taxi.toggle(false, bus);
      gpsCel = false; trab.comecar(v); cel.aberto = false;
      if (const CarType t = Trabalhos::pede(trab.lista[std::size_t(v)].tipo); deServico(t)) {
        if (ee.estado != Estado::APE && !(ee.carro && ee.carro->type == t)) { trab.parar("Desça do carro para pegar o veículo do serviço"); break; }
        if (ee.estado == Estado::APE) { if (trazerServico(t)) rotuloCel(t == CarType::ONIBUS ? "O ônibus está na rua larga mais perto, na luz verde. Entre nele para começar" : "A ambulância está na rua, na luz verde. Entre nela para começar", 6.f); else trab.parar("Vá para perto de uma rua larga e tente de novo"); }
      }
      if (trab.lista[std::size_t(v)].tipo == Trabalhos::GUINCHO && ee.estado == Estado::APE) for (int i = 0; i < N_CARROS; ++i) if (tipos[i] == CarType::PICAPE) { const Vector3 q = carros[i].position(phys), p = player.position(); if (std::hypot(q.x - p.x, q.z - p.z) > 25.f && trazer(&carros[i])) rotuloCel("O Zé deixou a picape do seu lado. Entre nela para começar", 6.f); break; }
      break;
    case Celular::PEDIR_CARRO: if (v >= 0 && v < dc.nDestinos) {
      const Celular::Destino &q = dc.destino[std::size_t(v)]; cel.aberto = false;
      if (salas.ativa() || shopping.dentro) rotuloCel("Saia para a rua para o carro achar você"); else if (ee.estado != Estado::APE) rotuloCel("Desça do veículo para chamar um carro"); else if (procurado.level > 0) rotuloCel("Nenhum motorista aceita: a polícia está atrás de você");
      else if (dinheiro >= q.preco) { const Vector3 p = player.position(); carona.pedir(q.nome, q.x, q.z, p.x, p.z); rotuloCel(TextFormat("%s: carro a caminho. Fique perto da rua", carona.aj.nome.c_str())); } } break;
    case Celular::NOTEBOOK: cel.aberto = false; if (ee.estado == Estado::DIRIGINDO) rotuloCel("Desça do veículo para usar o notebook"); else { prog.abrir(dia); notebook.sim.carregar(); if (!teste && !toque.on) EnableCursor(); } break;
    case Celular::LARGAR_CARRO: cel.aberto = false; if (carona.dentro()) carona.descer(); else { carona.cancelar(transito); rotuloCel("Corrida cancelada"); } break;
    case Celular::LIGAR: if (v >= 0 && v < int(cel.contatos.size())) {
      Celular::Contato &c = cel.contatos[std::size_t(v)]; if (dinheiro < c.preco) break;
      bool ok = true;
      if (c.faz == Celular::TAXI) { ok = false; for (Vehicle *q : cars) if (q->type == CarType::TAXI && ee.carro != q) { ok = trazer(q); break; } } // o táxi do jogo estaciona na rua ao lado
      else if (c.faz == Celular::GUINCHO) ok = trazer(ultimoCarro ? ultimoCarro : cars[0]);
      if (ok) dinheiro -= c.preco;
      std::snprintf(dialogo, sizeof dialogo, "%s: \"%s\"", c.nome.c_str(), ok ? c.falas[std::size_t(c.vez++) % c.falas.size()].c_str() : "Agora não consigo chegar aí. Tenta de novo numa rua aberta."); dialogoT = 6; cel.aberto = false; } break;
    case Celular::FOTO: case Celular::SELFIE: selfie = a == Celular::SELFIE; tFoto = selfie ? 0.9f : 0.25f; girouDe = rig.yaw; cel.aberto = false; if (selfie) { rig.yaw = player.heading; rig.pitch = 0.12f; } break;
    case Celular::BAIXAR: rotuloCel(Plataforma::baixar("/foto.png", "auto-theft-jundiai.png") ? "Foto enviada para os downloads" : "As fotos ficam na pasta do jogo"); break;
    case Celular::AMBULANCIA: cel.aberto = false; rotuloCel(vida >= 99.f && !socorro.jogador ? "Emergência: \"Você está bem? Então deixe a linha livre para quem precisa.\"" : salas.ativa() ? "Saia para a rua para a ambulância achar você" : ee.estado != Estado::APE ? "Desça do veículo e espere na calçada" : socorro.chamar() ? "A ambulância está a caminho. Fique por perto." : "Já tem uma ambulância a caminho"); break;
    case Celular::POLICIA: cel.aberto = false;
      if (procurado.level > 0) { procurado.ux = player.position().x; procurado.uz = player.position().z; if (ee.estado == Estado::APE && policia.podeRender(procurado, jogPol)) { policia.render(); player.clipeForcado = Multidao::AGACHAR; player.faseForcada = 0.6f; } rotuloCel("Polícia: \"Fique parado aí, com as mãos à vista.\""); }
      else if (salas.ativa()) rotuloCel("Saia para a rua para a viatura achar você"); else { policia.chamar(procurado, player.position().x, player.position().z, cel.espera190); rotuloCel("Polícia: \"Uma viatura está indo até você.\""); } break;
    default: break;
    }
  };
  // ---- o aviso "[E] …" do meio da tela: um lugar só diz o que o E faz agora, na mesma ordem em que o laço o usa ----
  const auto veiculoPerto = [&]() -> Vehicle * { return ee.estado == Estado::APE && !salas.ativa() && !shopping.dentro && !tombo.ativo() && !player.nadando() ? ee.alvo(phys, player.position(), cars.data(), int(cars.size())) : nullptr; };
  const auto dicaVeiculo = [&]() -> const char * {
    const auto nome = [](CarType t, bool &fem) { fem = t == CarType::MOTO || t == CarType::BICICLETA || t == CarType::PICAPE || t == CarType::AMBULANCIA; return carSpec(t).nome; }; bool fem;
    if (const Vehicle *v = veiculoPerto()) { const char *n = nome(v->type, fem); return TextFormat(duasRodas(v->type) ? "[E] Subir n%s %s" : "[E] Entrar n%s %s", fem ? "a" : "o", n); }
    const Vector3 p = player.position(); const int i = mapa && !tombo.ativo() ? transito.civilPerto(p.x, p.z, 4.5f) : -1; if (i < 0) return nullptr;
    const char *n = nome(transito.type[std::size_t(i)], fem); return TextFormat("[E] Tomar %s %s de quem dirige (é crime)", fem ? "a" : "o", n);
  };
  // os comandos do teclado na tela: no primeiro minuto de quem está na missão 1 e por 12 s na primeira vez em cada tipo de veículo
  const auto comandosDoQuadro = [&]() -> const char * {
    static float ate[3] = {}; static bool veio[3] = {};
    if (toque.on || Plataforma::celular() || Controle::ligado() >= 0 || simT < 1.f) return nullptr;
    if (ee.estado == Estado::DIRIGINDO && ee.carro) {
      const int k = pedalada(ee.carro->type) ? 2 : duasRodas(ee.carro->type) ? 1 : 0; if (!veio[k]) { veio[k] = true; ate[k] = simT + 12.f; } if (simT > ate[k]) return nullptr;
      return k == 2 ? "W pedalar · S frear e ré · A e D virar · Espaço freio · V câmera · E descer" : k ? "W acelerar · S frear e ré · A e D virar · Espaço freio de mão · H buzina · V câmera · E descer" : "W acelerar · S frear e ré · A e D virar · Espaço freio de mão · H buzina · V câmera · E sair";
    }
    return ee.estado == Estado::APE && simT < 60.f && temMissoes && missoes.missao() == 0 ? "WASD andar · mouse olhar · Shift correr · E interagir e entrar · M celular · G lugares · P pausa" : nullptr;
  };
  const auto dicaDoQuadro = [&]() -> const char * {
    const char *dicaPerto = nullptr; const bool rua0 = ee.estado == Estado::APE && !salas.ativa(); if (salas.ativa()) { if (!hosp.ocupado() && !pena.ocupado()) dicaPerto = aero.dica(vivo, mundoAero) ? aero.dica(vivo, mundoAero) : culto.ocupado() ? "ande para parar" : amb.dica(salas, player.position().x, player.position().z); } else if (rua0) { if (const int k = portas.perto(player.position().x, player.position().z); k >= 0) dicaPerto = portas.p[std::size_t(k)].texto; else dicaPerto = interiores.dica(player.position().x, player.position().z); if (!dicaPerto && noBar()) dicaPerto = "jogar sinuca ou truco"; if (!dicaPerto) dicaPerto = eventos.dica(player.position().x, player.position().z); if (!dicaPerto) dicaPerto = lazer.dica(); }
    if (rua0) if (const char *q = cemiterio.dica()) dicaPerto = q;
    if (rua0) if (const char *q = aero.dica(vivo, mundoAero)) dicaPerto = q;
    if (rua0 && shopping.dentro) dicaPerto = shopping.dica(player.position());
    if (!trans.ativa()) if (const char *q = carona.dica()) dicaPerto = q;
    if (!dicaPerto && !salas.ativa() && !shopping.dentro && (rua0 || ee.estado == Estado::DIRIGINDO)) dicaPerto = shopping.patio().dica(player.position(), !rua0);
    if (rua0 && temMissoes) if (const char *q = missoes.dica()) dicaPerto = q; // o E da missão vem antes de tudo
    if (rua0 && !dicaPerto && podeCarga()) dicaPerto = "[E] Colocar explosivo";
    if (!dicaPerto && temCaso && rua0 && !caderno.aberto()) if (const int q = moradores.perto(pedestres, player.position().x, player.position().z); q >= 0) dicaPerto = TextFormat("[E] falar com %s", moradores.conhecido[std::size_t(q)] ? moradores.gente[std::size_t(q)].nome.c_str() : "essa pessoa");
    if (!dicaPerto && rua0) dicaPerto = dicaVeiculo();
    if (!dicaPerto && rua0 && npcs.perto(player.position().x, player.position().z) < 0) if (const int q = vidaRua.perto(pedestres, player.position().x, player.position().z); q >= 0 && !vidaRua.baloes.falando(q)) dicaPerto = "[E] Puxar assunto";
    if (rua0 && !dicaPerto && !interiores.dentroDe()) if (const int b = pets.perto(player.position().x, player.position().z); b >= 0) dicaPerto = pets.dica(b);
    return dicaPerto;
  };
  while (!WindowShouldClose() && !sair) {
    if (pausa.aberta) { // o jogo parado, atrás do menu: nada da física, do relógio nem das missões anda
      if (rotRel.ligado) { if (rotRel.pausado()) pausar(false); continue; }
      gUi = escalaUi();
      BeginDrawing(); ClearBackground(BLACK);
      if (posOn && post.rt.id) DrawTexturePro(post.rt.texture, Post::fonte(post), Rectangle{0, 0, float(GetScreenWidth()), float(GetScreenHeight())}, Vector2{0, 0}, 0.f, WHITE);
      BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi});
      if (diario.aberto) {
        const Diario::Acao ad = Diario::quadro(diario, fontes, uiW(), uiH(), gUi, Controle::menu(), verMarcador);
        EndMode2D(); EndDrawing();
        if (const char *demo = std::getenv("ATJ_PAUSA")) { static int qd = 0; if (++qd == 4) { screenshot(demo, "diario.png"); diario.aberto = false; } } // captura
        if (ad == Diario::Acao::MARCADOR) { verMarcador = !verMarcador; gravarOpcoes(escolha, somLigado); }
        if (ad == Diario::Acao::VOLTAR) diario.aberto = false;
        continue;
      }
      const Pausa::Acao ac = Pausa::quadro(pausa, fontes, uiW(), uiH(), gUi, Controle::menu(), nomeQualidade(), somLigado ? "LIGADO" : "DESLIGADO", efeitosReduzidos ? "REDUZIDO" : "NORMAL", Dificuldade::atual().nome, podeSair,
                                           Controle::ligado() >= 0 ? "A pular · B abaixar · X soco · Y entrar e falar · RT correr/acelerar · LT frear · LB Guia · RB táxi · cruz cima: celular · R3 câmera · cruz: opções" : toque.on ? nullptr : "WASD mover · Shift correr · Espaço freio e pulo · E entrar e falar · C abaixar · X soco · V câmera · G Guia · M celular · T táxi · H buzina");
      EndMode2D(); EndDrawing();
      if (const char *demo = std::getenv("ATJ_PAUSA")) { static int q = 0; if (++q == 3 && temMissoes) Diario::abrir(diario, missoes); if (q == 4) screenshot(demo, "pausa.png"); if (q == 5) { if (!std::getenv("ATJ_CUSTO")) { trocarQualidade(); aplicarQualidade(); } pausar(false); PainelEfeitos::abrir(comparar); } } // captura: abre, troca a qualidade e volta
      if (ac == Pausa::Acao::CONTINUAR) pausar(false);
      if (ac == Pausa::Acao::DESTRAVAR) { pausar(false); vivo.avisar(destravar() ? "Pronto: você está num lugar livre aqui perto." : "Aqui não dá para destravar. Termine o que está fazendo e tente de novo.", 5.f); }
      if (ac == Pausa::Acao::DIARIO && temMissoes) Diario::abrir(diario, missoes);
      if (ac == Pausa::Acao::QUALIDADE) { trocarQualidade(); aplicarQualidade(); ritmo = Ritmo{}; }
      if (ac == Pausa::Acao::COMPARAR) { pausar(false); EnableCursor(); Som::ligar(false); PainelEfeitos::abrir(comparar); }
      if (ac == Pausa::Acao::SOM) { somLigado = !somLigado; Som::ligar(somLigado); gravarOpcoes(escolha, somLigado); }
      if (ac == Pausa::Acao::DIFICULDADE) { Dificuldade::proximo(); gravarOpcoes(escolha, somLigado); }
      if (ac == Pausa::Acao::EFEITOS) { efeitosReduzidos = !efeitosReduzidos; gravarOpcoes(escolha, somLigado); }
      if (ac == Pausa::Acao::SAIR) sair = true;
      continue;
    }
    if (comparar.aberto) { // comparação de efeitos: a cena é desenhada com o tempo parado e o jogo não recebe os comandos
      gUi = escalaUi(); const bool fica = PainelEfeitos::entrada(comparar, efeitos, uiW(), uiH(), gUi, Controle::menu(), GetFrameTime()); aplicarEfeitos();
      if (std::getenv("ATJ_CUSTO")) { static PainelEfeitos::Medida m; if (!PainelEfeitos::medir(m, efeitos, GetFrameTime())) { comparar.aberto = false; sair = true; } aplicarEfeitos(); }
      else if (const char *demo = std::getenv("ATJ_PAUSA")) { static int q = 0; if (++q == 20) screenshot(demo, "efeitos.png"); if (q == 21) efeitos.ligado.fill(false); if (q == 40) screenshot(demo, "efeitos-desligados.png"); if (q == 41) { efeitos.ligado.fill(true); aplicarEfeitos(); comparar.aberto = false; Som::ligar(somLigado); DisableCursor(); } } // captura
      else if (!fica) { Som::ligar(somLigado); pausar(true); continue; }
      PollInputEvents(); // o que foi apertado aqui não chega ao jogo
    }
    const double t0 = GetTime(); tempo.quadro(simT);
    Alloc::quadroNovo();
    Perfil::inicio();
    const std::uint64_t a0 = Alloc::count(), p0 = Alloc::poolHits(); aero.campo.carregou = salaCarregou = false;
    const float dtReal = teste ? STEP : comparar.aberto ? 1e-6f : std::min(GetFrameTime(), 0.1f), dt = dtReal * hosp.ritmo(); // até 10 quadros/s o jogo anda na velocidade certa (com 0,05 virava câmera lenta abaixo de 20)
    if (!teste) Log::quadro(GetFrameTime(), t0, ee.estado == Estado::APE ? "a pe" : "dirigindo");
    { static double ultPerfil = 0; if (t0 - ultPerfil >= 60) { if (ultPerfil > 0) { static char pb[512]; Log::info("RJ: %s", Perfil::linha(pb, sizeof pb)); Log::info("RJ: %s", Perfil::piores(pb, sizeof pb)); } Perfil::zerar(); ultPerfil = t0; } }
    simT += dt;
    if (ritmoOn && !comparar.aberto && ritmo.quadro(GetFrameTime())) Log::info("RJ: qualidade automatica: nivel %d (quadro medio %.1f ms)", ritmo.nivel(), double(ritmo.media() * 1000.f));
    if (ritmoOn && !comparar.aberto && escolha < 0 && qualidade > 0 && ritmo.esgotado()) { // AUTOMÁTICO: nem o nível mais leve bastou, desce a qualidade
      autoQ = --qualidade; aplicarQualidade(); ritmo = Ritmo{};
      Log::info("RJ: qualidade automatica: baixou para %d", qualidade); vivo.avisar(TextFormat("Gráficos em %s para o jogo não travar. Para mudar: pausa, GRÁFICOS.", qualidade == 0 ? "BAIXO" : qualidade == 1 ? "MÉDIO" : "ALTO"), 6.f);
    }
    if (const float alvo = nevoaBase * ritmo.atual().nevoa * (1.f + 0.7f * clima.chuva()) * (1.f + 1.8f * neblina); std::fabs(alvo - nevoaAtual) > 1e-6f) { // a névoa anda devagar: nada some de repente
      nevoaAtual += std::clamp(alvo - nevoaAtual, -nevoaBase * 0.15f * dt, nevoaBase * 0.15f * dt);
      Fog::floatu(fog.sh, fog.locDensity, nevoaAtual);
      if (mapa) mapa->setNevoa(nevoaAtual);
    }

    // ---- entrada (teclado ou roteiro de teste) ----
    FrameInput in = teste ? FrameInput{} : keyboardInput();
    if (Plataforma::celular()) in.lookYaw = in.lookPitch = 0;
    gUi = escalaUi();
    Controle::Extra pad; // controle (gamepad): soma aos comandos do teclado
    if (!teste) pad = Controle::ler(in, ee.estado == Estado::DIRIGINDO, dt);
    // ATJ_PASSEIO=30 (m/s, com --teste-mapa): em vez do roteiro, leva o carro em linha reta cruzando blocos — é o teste
    // de travada (blocos entram e saem o tempo todo; ver a linha "piores" no resumo)
    static const float passeio = std::getenv("ATJ_PASSEIO") ? float(std::atof(std::getenv("ATJ_PASSEIO"))) : 0.f;
    if (testeMapa && passeio > 0) {
      if (ee.estado != Estado::DIRIGINDO) ee.forcar(player, &carros[0], bus);
      else {
        const Vector3 p = ee.carro->position(phys);
        const float nx = p.x + passeio * dt;
        ee.carro->teleport(phys, nx, mapa->height(nx, p.z) + 0.8f, p.z, PI * 0.5f);
      }
      if (frames == 60) Perfil::zerar(); // a tela de carregamento não conta
    } else if (testeMapa && atropelo.ligado) {
      if (ee.estado != Estado::DIRIGINDO) ee.forcar(player, &carros[0], bus);
      else atropelo.quadro(dt, simT, pedestres, socorro, transito, *ee.carro, phys, *mapa);
    } else if (testeMapa && briga.ligado) {
      briga.quadro(dt, simT, in, yaw, vida, procurado, player, pedestres, socorro, vidaRua, pets, transito, *mapa);
    } else if (testeMapa && rotRadio.ligado) {
      if (ee.estado != Estado::DIRIGINDO && !rotRadioEntrou && simT > 3.5f && mapa->pending() == 0) { rotRadioEntrou = true; ee.forcar(player, &carros[0], bus); }
      rotRadio.quadro(dt, simT, in, ee, radio, mapa->pending());
    } else if (testeMapa && rotPas.ligado) {
      int perto = 0; for (const Vehicle &q : carros) { const Vector3 c = q.position(phys), eu = player.position(); perto += std::hypot(c.x - eu.x, c.z - eu.z) < 150.f; }
      rotPas.quadro(dt, simT, in, rig.yaw, dinheiro, player, salas, painel, trans, portas, aero, viagem, listaCid, lugaresIdx, procurado, *mapa, {temMissoes || !missoesProntas && !cidade, perto, cidade != nullptr}, vivo);
    } else if (testeMapa && rotViagem.ligado) {
      if (rotViagem.noCarro && ee.estado != Estado::DIRIGINDO) ee.forcar(player, &carros[0], bus);
      rotViagem.quadro(dt, simT, in, yaw, player, ee, aero, transito, pedestres, lugaresIdx, interiores.catalogo().id("hospital"), interiores.catalogo().id("delegacia"), *cidade, *mapa, ee.estado == Estado::DIRIGINDO ? std::fabs(ee.carro->speed(phys)) * 3.6f : 0.f);
    } else if (testeMapa && rotAero.ligado) {
      rotAero.quadro(dt, simT, in, rig.yaw, dinheiro, vida, hora, player, salas, painel, trans, portas, aero, ee, procurado, hosp, *mapa);
      if (rotAero.falhas != falhasAero) { falhasAero = rotAero.falhas; // onde estavam o táxi e o trânsito na hora da falha
      const Vector3 pj = player.position(); for (Vehicle *q : cars) if (q->type == CarType::TAXI) std::printf("  taxi a %.1f m da porta dele, painel %d, transicao %d, sala %d, transito perto %d\n", double(EnterExit::distPorta(phys, *q, pj)), painel.aberto(), trans.ativa(), salas.ativa(), transito.civilPerto(pj.x, pj.z, 6.f)); }
    } else if (testeMapa && rotIgreja.ligado) {
      rotIgreja.quadro(dt, simT, in, rig.yaw, dinheiro, hora, player, salas, painel, trans, portas, amb, culto, procurado, *mapa); if (rotIgreja.rastro) { rotIgreja.rastro = false; player.contatos(phys); }
    } else if (testeMapa && rotShop.ligado) {
      rotShop.treino = &treino; rotShop.evolui = &evolui; rotShop.quadro(dt, simT, in, vivo, shopping, *mapa, procurado.level, {todos, ee, bus, transito});
    } else if (testeMapa && rotConv.ligado) {
      rotConv.quadro(dt, simT, in, rig.yaw, player, interiores, convivio, procurado, *mapa);
    } else if (testeMapa && rotCasas.ligado) {
      if (!salas.ativa()) transito.limpar(phys, player.position().x, player.position().z, 9.f); // o roteiro o larga no meio da rua: sem atropelo
      rotCasas.quadro(dt, simT, in, rig.yaw, vida, dinheiro, hora, dia, player, salas, painel, trans, portas, amb, procurado, *mapa, [&](int i) { const Vector3 a = cars[i]->position(phys), b = player.position(); return std::hypot(a.x - b.x, a.z - b.z); });
    } else if (testeMapa && rotCol.ligado) {
      rotCol.quadro(dt, simT, in, rig.yaw, player, colecao, guia, lugaresIdx, *mapa, dinheiro, regioes, transito);
    } else if (testeMapa && rotEve.ligado) {
      if (mapa) rotEve.quadro(dt, simT, in, vivo, eventos, transito, grafo, ter, *mapa, lugarDoGuia);
    } else if (testeMapa && rotEvo.ligado) {
      rotEvo.quadro(dt, simT, in, rig.yaw, player, evolui, cel);
    } else if (testeMapa && rotQueda.ligado) {
      if (mapa) rotQueda.quadro(dt, simT, in, {player, ee, aero, quedas, cemiterio, *mapa, lugaresIdx, painel, hosp, viagem, trans, vida, dinheiro, divida, hora, dia, jornal.total});
    } else if (testeMapa && rotInsp.ligado) {
      if (mapa && simT > 3.f) procurado = Wanted{}; // esbarrar em alguém não vira perseguição no meio da vistoria
      if (mapa && !rotInsp.pronta) rotInsp.quadro(dt, simT, in, rig.yaw, vida, player, ee, carros, N_CARROS, transito, pedestres, grafo, phys, ter, *mapa, lugaresIdx.finished(), paradaInsp);
    } else if (testeMapa && rotNado.ligado) {
      if (mapa) rotNado.quadro(dt, simT, in, rig.yaw, vida, player, lazer, *mapa, ter, lugarDoGuia);
    } else if (testeMapa && rotHud.ligado) {
      procurado.level = 0; in = FrameInput{}; const Vector3 cf = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
      const bool volante = rotHud.monta(dt, {fome.nivel, divida, dinheiro, toast, sizeof toast, toastT, dialogo, sizeof dialogo, dialogoT, guiaAberto, voz, npcs.falar(0), Voz::jeito(npcs.variante[0], npcs.mulher[0]), Vector3Subtract(cam.position, Vector3Scale(cf, 5.f)), vidaRua.baloes, {cam.position.x + cf.x * 7.f, cam.position.y + cf.y * 7.f - 2.f, cam.position.z + cf.z * 7.f}});
      if (volante != (ee.estado == Estado::DIRIGINDO) && ee.estado != Estado::ENTRANDO && ee.estado != Estado::SAINDO) { if (volante) ee.forcar(player, &carros[0], bus); else in.pressE = true; }
    } else if (testeMapa && rotRel.ligado) {
      switch (rotRel.quadro(dt, in, {hora, dia, fome.nivel, cel.aberto, guiaAberto, toastT > 0 ? toast : ""})) {
      case RoteiroRelogio::PAUSA: pausar(true); break;
      case RoteiroRelogio::CELULAR: cel.abrir(Celular::INICIO); dadosCelular(); cel.montar(dc); break;
      case RoteiroRelogio::GUIA: guiaAberto = true; break;
      case RoteiroRelogio::FECHA: cel.aberto = guiaAberto = false; break;
      case RoteiroRelogio::NADA: break;
      }
    } else if (testeMapa && rotSob.ligado) {
      procurado.level = 0; if (mapa) rotSob.quadro(dt, simT, in, {player, ee, phys, transito, tombo, emporioVivo, domPose, *mapa, carros, N_CARROS, I_MOTO, vida, toastT > 0 ? toast : ""});
    } else if (testeMapa && rotPre.ligado) {
      procurado.level = 0; vida = 100; if (mapa) rotPre.quadro(dt, simT, in, {player, ee, phys, domPose, *mapa, carros, servico[0], rig, missoes.etapa()}); if (rotPre.pedeDestravar) rotPre.destravou = destravar();
    } else if (testeMapa && rotJog.ligado) {
      procurado.level = 0; if (mapa) rotJog.quadro(dt, simT, in, rig.yaw, {player, ee, phys, missoes, domPose, *mapa, pets, carros, dinheiro, dicaDoQuadro()}); if (rotJog.ruaVazia) { const Vector3 q = ee.carro ? ee.carro->position(phys) : player.position(); transito.limpar(phys, q.x, q.z, 45.f); }
    } else if (testeMapa && rotRoca.ligado) {
      if (mapa) rotRoca.quadro(dt, simT, in, player, phys, *mapa);
    } else if (testeMapa && rotLazer.ligado) {
      if (mapa) rotLazer.quadro(dt, simT, in, dinheiro, player, lazer, *mapa, lugarDoGuia);
    } else if (testeMapa && rotBar.ligado) {
      rotBar.quadro(dt, simT, dinheiro, bar, player, *mapa, interiores); in.pressE |= rotBar.aperta;
    } else if (testeMapa && rotProg.ligado) {
      rotProg.quadro(dt, simT, dinheiro, hora, prog, notebook, cel); if (rotProg.acao) { usarCelular(Celular::Acao(rotProg.acao), 0); rotProg.acao = 0; }
    } else if (testeMapa && rotCarona.ligado) {
      rotCarona.quadro(dt, simT, in, dinheiro, player, ee, carona, cel, transito, trans, *mapa, grafo); if (rotCarona.acao) { usarCelular(Celular::Acao(rotCarona.acao), rotCarona.valor); rotCarona.acao = 0; }
    } else if (testeMapa && rotTrab.ligado) {
      rotTrab.frota = cars; rotTrab.quadro(dt, simT, dinheiro, player, ee, bus, phys, carros[2], trab, cel, transito, grafo, ter, *mapa); if (rotTrab.pede >= -1) { usarCelular(Celular::TRABALHO, rotTrab.pede); rotTrab.pede = -2; }
    } else if (testeMapa && rotImo.ligado) {
      rotImo.quadro(dt, simT, in, rig.yaw, dinheiro, dia, player, imoveis, amb, salas, painel, cel, trans, portas, *mapa);
    } else if (testeMapa && rotPri.ligado) {
      rotPri.quadro(dt, simT, in, rig.yaw, vida, dinheiro, divida, hora, dia, player, policia, procurado, pena, interiores, salas, painel, trans, portas, *mapa);
    } else if (testeMapa && rotHosp.ligado) {
      rotHosp.quadro(dt, simT, in, rig.yaw, vida, dinheiro, divida, hora, dia, player, ee, carros, hosp, salas, painel, trans, portas, phys, *mapa);
    } else if (testeMapa && rotCel.ligado) {
      rotCel.quadro(dt, simT, cel, vida, dinheiro, divida, gpsCel, transito, phys, policia, economia, comercio, dia, ultimoCarro ? *ultimoCarro : carros[0], player.position(), std::string(saida) + "/");
    } else if (testeMapa && medida.ligado) {
      medida.quadro(dt, in, vida, procurado, pedestres, percepcao, policia, transito, grafo, phys, ter, *mapa, player.position(), cam.position, Vector3Normalize(Vector3Subtract(cam.target, cam.position)));
    } else if (testeMapa && rotNpc.ligado) {
      rotNpc.quadro(dt, simT, pedestres, percepcao, policia, procurado, transito, phys, ter, player.position().x, player.position().z);
    } else if (testeMapa && rotPol.ligado) {
      rotPol.quadro(dt, simT, in, yaw, vida, dinheiro, procurado, player, ee, carros, policia, transito, pedestres, trans, interiores, grafo, ter, phys, bus, *mapa);
    } else if (testeMapa && rotObj.ligado) {
      rotObj.g_ = &grafo; rotObj.quadro(dt, simT, player, ee, carros[0], carros[1], transito, objetos, detonacao, pedestres, pets, procurado, vida, bus, phys, *mapa);
    } else if (testeMapa && rotPed.ligado) {
      rotPed.quadro(dt, simT, in, yaw, vida, player, ee, carros[0], objetos, pedreira, pedestres, bus, phys, *mapa);
    } else if (testeMapa && tombos.ligado) {
      tombos.quadro(dt, simT, in, yaw, vida, player, ee, carros[I_MOTO], tombo, transito, pedestres, vidaRua, bus, phys, *mapa);
    } else if (testeMapa && movimento.ligado) {
      movimento.quadro(dt, transito, pedestres, *mapa, player.position().x, player.position().z);
    } else if (testeMapa && batidas.ligado) { if (procurado.level > 0) policia.encerrar(procurado, transito, phys); // aqui só se medem batidas
      if (ee.estado != Estado::DIRIGINDO) ee.forcar(player, &carros[0], bus);
      else if (mapa->pending() == 0) batidas.quadro(dt, simT, transito, grafo, ter, *ee.carro, phys, *mapa);
    } else if (testeMapa && lojas.ligado) { // o jogador fica parado perto das lojas; quem anda é a cidade
      if (lojas.partidaX == 0.f) { const auto p = player.position(); lojas.partidaX = float(p.x); lojas.partidaZ = float(p.z); }
      if (lojas.ir(simT, *mapa, calcadas.refazendo(), guia, lugaresIdx)) { player.teleport(RVec3(lojas.px, mapa->height(lojas.px, lojas.pz) + 0.3f, lojas.pz)); }
    } else if (lugares.ligado) { // entra andando num lugar de cada tipo e usa a ação
      lugares.quadro(dt, in, yaw, player, ee, bus, phys, *mapa, interiores, {dinheiro, vida, hora, dia, dialogo, todos, lugaresIdx, guia, temCaso && moradores.pronto, moradores.contadas, npcs, painel, economia, comercio, estilo});
    } else if (teste && !testeMissoes) {
      static const bool pega = std::getenv("ATJ_PEGA") != nullptr; // teste: em vez do veículo estacionado, pega um igual que está passando no trânsito
      if (ee.carro && mapa) { const Vector3 p = ee.carro->position(phys); maxAlto = std::max(maxAlto, p.y - mapa->height(p.x, p.z)); }
      if (pega && ee.estado == Estado::APE && !entrou) {
        int m = -1; for (int i = 0; i < Traffic::N && m < 0; ++i) if (transito.act[std::size_t(i)] && !transito.cop[std::size_t(i)] && transito.type[std::size_t(i)] == car.type) m = i;
        if (scriptE == 0 && m >= 0 && simT > 1.f) { const std::size_t k = std::size_t(m); player.teleport(RVec3(transito.x[k] + 1.2f, transito.y[k], transito.z[k])); in.pressE = true; scriptE = 1; }
      } else if (ee.estado == Estado::APE && !entrou) { // anda até a porta da frente mais perto e aperta E
        const Vector3 p = player.position(), c = car.position(phys), r = car.right(phys);
        const float ld = (p.x - c.x) * r.x + (p.z - c.z) * r.z < 0 ? -1.6f : 1.6f; // a porta do lado dele: em rua de mão única o carro pode estar com a do motorista para o outro lado
        const Vector3 door = {c.x + r.x * ld, 0, c.z + r.z * ld}, d = {door.x - p.x, 0, door.z - p.z};
        const float L = std::sqrt(d.x * d.x + d.z * d.z);
        const float cy = std::cos(yaw), sy = std::sin(yaw); // mundo → comandos relativos à câmera
        if (L > 1.2f && simT > scriptStart) { in.fwd = -(d.x * sy + d.z * cy) / L; in.side = (d.x * cy - d.z * sy) / L; }
        static const bool coreo = std::getenv("ATJ_COREO") != nullptr; // teste: anda, corre, pula, dispara e para antes de ir ao carro
        static const bool golpes = std::getenv("ATJ_GOLPES") != nullptr; // teste: agacha, anda abaixado, dá dois socos em quem estiver perto e espera a pessoa levantar
        if (const float tc = simT - scriptStart; golpes && tc < 16.f) {
          static int etapa = 0, alvo = -1; static float anota = 0;
          in = FrameInput{}; in.fwd = tc > 1.5f && tc < 3.f ? 1.f : 0.f;
          if (etapa == 0 && tc > 0.2f) { in.agachar = true; etapa = 1; }
          else if (etapa == 1 && tc > 3.2f) { in.agachar = true; etapa = 2; }
          else if (etapa == 2 && tc > 4.f) { // vai para trás do pedestre mais perto, olhando para ele
            if (alvo = pedestres.perto(p.x, p.z, 200.f); alvo >= 0) {
              const std::size_t a = std::size_t(alvo); const float r = pedestres.yaw[a];
              player.teleport(JPH::RVec3(pedestres.x[a] - 0.75f * std::sin(r), pedestres.y[a] + 0.3f, pedestres.z[a] - 0.75f * std::cos(r))); player.heading = r; yaw = r + PI * 0.6f;
              pedestres.parar(alvo, Multidao::CONVERSAR, 3.f, r); in.golpe = true; etapa = 3;
            }
          }
          if (alvo >= 0 && simT - anota > 0.5f) { anota = simT; const std::size_t a = std::size_t(alvo); std::printf("golpes: t=%.1f clipe do jogador %s, pessoa ativa %d estado %d procurado %d\n", double(tc), Multidao::nomeClipe(Multidao::Clipe(player.clipeAtual())), int(pedestres.act[a]), int(pedestres.state[a]), procurado.level); }
        } else
        if (const float tc = simT - scriptStart; coreo && tc < 8.f) {
          in.fwd = tc < 0 || (tc > 5.4f && tc < 7.f) ? 0.f : 1.f; in.side = 0; in.run = tc > 1.2f;
          in.pular = (tc > 2.f && tc < 2.05f) || (tc > 6.f && tc < 6.05f);
          if (tc > 7.f) { in.fwd = -1; in.run = false; in.deCostas = true; }
        } else
        if (L <= 1.2f && scriptE == 0) { in.pressE = true; scriptE = 1; }
      } else if (ee.estado == Estado::DIRIGINDO) {
        tDrive += dt;
        if (tDrive < 3.5f) in.fwd = 1;                                  // acelera
        else if (tDrive < 5.0f) { in.fwd = 0.6f; in.side = tDrive < 4.f ? 0.45f : tDrive < 4.5f ? -0.45f : 0.f; } // desvia e volta para a faixa
        else if (tDrive < 10.0f && scriptE == 1) { in.fwd = -1; }       // freia até parar
        if (tDrive >= 6.0f && std::fabs(car.speed(phys)) < (duasRodas(car.type) ? 2.4f : 1.0f) && scriptE == 1) { in.pressE = true; scriptE = 2; in.fwd = 0; }
      }
    }
    if (!teste) { if (const float w = GetMouseWheelMove(); w != 0 && !guiaAberto) rig.aproximar(w); }
    else if (static const char *mc = std::getenv("ATJ_MODO_CAMERA"); mc) rig.modo = mc[0] - '0';
    bool eQuadro = in.pressE; // E deste quadro (a missão do caixa também usa)
    int tecla = 0; bool teclaT = false;
    toque.nada = player.nadando(); toque.dirigindo = ee.estado == Estado::DIRIGINDO; toque.dentro = salas.ativa() || aero.viajando() || ee.estado == Estado::CARONA; toque.voo = ee.estado != Estado::VOANDO || aero.viajando() ? 0 : aero.voo.tipo == 2 ? 2 : 1; toque.rota = toque.voo && aero.rota;
    if (comparar.aberto || prog.aberto() || bar.aberto()) in = FrameInput{};
    else if (!teste && (toque.on || GetTouchPointCount() > 1)) { toque.on = true; const bool tAntes = toque.t, gAntes = toque.g; ToqueUi::ler(toque, in); if (toque.t && !tAntes) teclaT = true; if (toque.g && !gAntes) guiaAberto = !guiaAberto; }
    rig.olhar(in.lookYaw, in.lookPitch); // depois do toque: o dedo também gira a câmera
    if (!teste && in.camera && !guiaAberto) rig.trocarModo(); // tecla V ou botão CÂM
    if (!teste) {
      // pausa: Esc, P, voltar do celular ou o botão MENU; também quando a janela perde o foco ou o app volta do segundo plano
      const bool esc = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK), perdeu = focada && !IsWindowFocused(); focada = IsWindowFocused();
      { static bool feita = false; if (!feita && simT > 2.f && std::getenv("ATJ_PAUSA")) { feita = true; pausar(true); continue; } }
      if (prog.aberto() || bar.aberto()) { if (perdeu || toque.pausa) toque.pausa = false; } // as teclas são do notebook
      else if (esc && cel.aberto) cel.voltar();
      else if (esc && guiaAberto) guiaAberto = false;
      else if (esc || pad.pausa || IsKeyPressed(KEY_P) || toque.pausa || ((Plataforma::celular() || !podeSair) && simT > 1.f && GetFrameTime() > 2.f) || (podeSair && perdeu)) { toque.pausa = false; pausar(true); continue; }
      teclaT = teclaT || pad.taxi || (IsKeyPressed(KEY_T) && !prog.aberto() && !bar.aberto()); // o botão TÁXI do toque também vale
      if ((pad.guia || IsKeyPressed(KEY_G)) && !cel.aberto && !prog.aberto() && !bar.aberto()) guiaAberto = !guiaAberto;
      if (guiaAberto) {
        const int n = int(guia.lugares.size());
        const ComandoMenu c = Controle::menuCruz();
        if (c.passo) guiaSel = (guiaSel + c.passo + n) % n;
        if (c.ok) { gpsLugar = guiaSel; guiaAberto = false; }
        // linhas do Guia (as mesmas medidas do desenho): celular mais altas e com rolagem pelo dedo
        const bool gc = Plataforma::celular();
        const float gy0 = gc ? 74.f : 118.f, gh = gc ? 30.f : 22.f, gfim = gc ? uiH() - 24.f : uiH() - 130.f;
        const int vis = std::max(1, int((gfim - gy0) / gh));
        if (!toque.on) { // teclado: a seleção sempre visível
          guiaTopo = float(std::max(int(guiaTopo), guiaSel - vis + 1));
          if (guiaSel < int(guiaTopo)) guiaTopo = float(guiaSel);
        }
        if (toque.on) {
          const Vector2 m = Vector2Scale(GetMousePosition(), 1.f / gUi);
          if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { guiaY0 = m.y; guiaTopo0 = guiaTopo; guiaArrasto = 0; }
          if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            guiaArrasto = std::fmax(guiaArrasto, std::fabs(m.y - guiaY0));
            if (guiaArrasto > 8) guiaTopo = std::clamp(guiaTopo0 - (m.y - guiaY0) / gh, 0.f, float(std::max(0, n - vis)));
          }
          if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && guiaArrasto <= 8 && m.y >= gy0 && m.y < gy0 + vis * gh && m.x > 16 && m.x < uiW() - 70) { // tocou numa linha: marca no GPS
            const int i = int(guiaTopo) + int((m.y - gy0) / gh);
            if (i >= 0 && i < n) { guiaSel = i; gpsLugar = i; guiaAberto = false; }
          }
        }
        in.fwd = in.side = 0; in.pressE = false; // menu aberto: o jogador fica parado
      }
      if (IsKeyPressed(KEY_ONE) || pad.opcao == 1) tecla = 1;
      if (IsKeyPressed(KEY_TWO) || pad.opcao == 2) tecla = 2;
      if (toque.on && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) if (const int o = HudJogo::opcaoEm(GetMousePosition().x / gUi, GetMousePosition().y / gUi)) tecla = o; // toque na opção
    }
    if (bar.aberto()) { // sinuca e truco: o resto do teclado espera
      if (painel.aberto() || trans.ativa() || hosp.ocupado() || pena.ocupado() || policia.rendido() || tombo.ativo() || ee.estado != Estado::APE || (temMissoes && missoes.cena())) bar.fechar();
      const ComandoMenu c = teste ? ComandoMenu{} : Controle::menuCruz(); Passatempos::Entrada q; if (teste) q = rotBar.e; else { q.m = Vector2Scale(GetMousePosition(), 1.f / gUi); q.clicou = IsMouseButtonPressed(MOUSE_BUTTON_LEFT); q.segura = IsMouseButtonDown(MOUSE_BUTTON_LEFT); q.passo = c.passo; q.ok = c.ok || IsKeyPressed(KEY_SPACE); q.voltar = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK) || (Controle::ligado() >= 0 && c.voltar); q.gira = float(IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) - float(IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)); }
      bar.entrada(q, dtReal, dinheiro); if (bar.mudou) { bar.mudou = false; salvarJogo(); }
      in = FrameInput{}; tecla = 0; teclaT = false; toque.cel = toque.notas = false; toque.stickId = toque.camId = -1; if (!bar.aberto() && !teste && !toque.on) DisableCursor();
    } else if (prog.aberto()) { // notebook do programador: o resto do teclado espera
      if (painel.aberto() || trans.ativa() || hosp.ocupado() || pena.ocupado() || policia.rendido() || tombo.ativo() || aero.viajando() || aero.nasNuvens() || ee.estado == Estado::DIRIGINDO || (temMissoes && missoes.cena())) prog.fechar();
      const ComandoMenu c = teste ? ComandoMenu{} : Controle::menuCruz(); const bool antes = prog.aberto();
      if (!teste) notebook.entrada(prog, Vector2Scale(GetMousePosition(), 1.f / gUi), IsMouseButtonPressed(MOUSE_BUTTON_LEFT), c.passo, c.ok, IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK) || (Controle::ligado() >= 0 && c.voltar), true);
      switch (prog.update(dtReal)) {
      case Programador::ENTREGOU: dinheiro += prog.ganho; Som::dinheiro(true); if ((hora += prog.horas) >= 24.f) { hora -= 24.f; ++dia; if (temMissoes) missoes.diasPassaram(bus); } salvarJogo(); break;
      case Programador::CRIOU: notebook.simular(prog); break;
      case Programador::PERGUNTOU: { // responde com o retrato da partida; o que ele propõe só acontece depois do "sim"
        dadosCelular(); Assistente::Mundo q; q.cel = &dc; q.guia = &guia; q.imoveis = &imoveis; q.missao = temMissoes ? missoes.missao() : 0; q.missoes = missoes.total(); q.fome = fome.nivel; q.chuva = Clima::previsao(nullptr, 0) > 0.3f; q.viajando = cidade != nullptr;
        if (float x, z; temMissoes && missoes.marcador(x, z)) { q.dx = x - dc.x; q.dz = z - dc.z; q.distMissao = std::hypot(q.dx, q.dz); }
        prog.conversar(q);
        if (const int a = prog.as.acao; a != Assistente::NADA) { const int v = prog.as.valor; prog.as.acao = Assistente::NADA;
          const auto destino = [&] { for (int i = 0; i < dc.nDestinos; ++i) if (std::strcmp(dc.destino[std::size_t(i)].nome, prog.as.alvo) == 0) return i; return -1; }; // a lista pode ter mudado desde a proposta
          if (a == Assistente::PAGAR) usarCelular(Celular::PAGAR, v);
          else if (a == Assistente::GPS_GUIA) { if (float x, z; lugaresIdx.get(v, x, z)) { gpsCel = false; gpsLugar = v; prog.fechar(); rotuloCel(TextFormat("GPS ligado: %s", prog.as.alvo)); } else prog.responder("O mapa ainda não achou esse lugar. Tente daqui a pouco.", false); }
          else if (a == Assistente::TRABALHO) { prog.fechar(); usarCelular(Celular::TRABALHO, v); }
          else if (const int i = destino(); i >= 0) { prog.fechar(); usarCelular(a == Assistente::CORRIDA ? Celular::PEDIR_CARRO : Celular::GPS, i); } else prog.responder("Esse lugar mudou. Pergunte de novo?", false); }
        salvarJogo(); } break;
      default: break;
      }
      in = FrameInput{}; tecla = 0; teclaT = false; toque.cel = toque.notas = false; toque.stickId = toque.camId = -1;
      if ((antes || !prog.aberto()) && !prog.aberto() && !teste && !toque.on) DisableCursor();
    } else
    { // celular do personagem: tecla M, botão CELULAR ou cruz para cima
      dadosCelular(); cel.observar(dc, dtReal); toque.novas = cel.naoLidas;
      const bool antes = cel.aberto, pede = !teste && (IsKeyPressed(KEY_M) || (pad.celular && !antes) || toque.cel); toque.cel = false;
      if (painel.aberto() || trans.ativa() || hosp.ocupado() || pena.ocupado() || policia.rendido() || tombo.ativo() || aero.viajando() || aero.nasNuvens() || (temMissoes && missoes.cena())) cel.aberto = false;
      else if (pede && antes) cel.aberto = false;
      else if (pede && !guiaAberto && !caderno.aberto()) {
        if (ee.estado == Estado::VOANDO || (ee.estado == Estado::DIRIGINDO && ee.carro && std::fabs(ee.carro->speed(phys)) > 2.f)) rotuloCel("Pare o veículo para usar o celular", 3.f); else { cel.abrir(); dadosCelular(); }
      }
      if (rotCel.acao) { usarCelular(Celular::Acao(rotCel.acao), rotCel.valor); rotCel.acao = 0; }
      if (cel.aberto) {
        cel.montar(dc); const ComandoMenu c = teste ? ComandoMenu{} : Controle::menuCruz(); int v = 0;
        if (!teste && antes) usarCelular(cel.entrada(Vector2Scale(GetMousePosition(), 1.f / gUi), IsMouseButtonPressed(MOUSE_BUTTON_LEFT), IsMouseButtonDown(MOUSE_BUTTON_LEFT), IsMouseButtonReleased(MOUSE_BUTTON_LEFT), c.passo, c.ok, c.voltar && !IsKeyPressed(KEY_ESCAPE), v), v);
        in = FrameInput{}; in.handbrake = ee.estado == Estado::DIRIGINDO; tecla = 0; teclaT = false; toque.stickId = toque.camId = -1; // parado enquanto mexe
      }
      if (cel.aberto != antes && !teste && !toque.on) { if (cel.aberto) EnableCursor(); else DisableCursor(); }
      if (gpsCel && std::hypot(gpsX - player.position().x, gpsZ - player.position().z) < 14.f) { gpsCel = false; rotuloCel(TextFormat("Você chegou: %s", gpsNome)); }
      if (socorro.curou) { socorro.curou = false; const float falta = pagar(cel.precoAmbulancia, true); vida = vidaAntes = 100.f; rotuloCel(falta > 0 ? "Curativo feito. O que faltou foi para a dívida." : "Curativo feito pela ambulância"); }
      static bool avisou = false; if (policia.vindo() && policia.atendeu && !avisou) { avisou = true; for (int i = 0; i < Peds::N; ++i) if (pedestres.act[std::size_t(i)] && pedestres.state[std::size_t(i)] == Peds::BRIGANDO) pedestres.assustar(i, player.position().x, player.position().z, 7.f); rotuloCel("A viatura chegou. Está tudo sob controle."); } else if (!policia.vindo()) avisou = false;
    }
    if (temCaso && !teste) { // caderno da fofoca: tecla N, botão NOTAS ou conversando com um morador
      const bool antes = caderno.aberto();
      if (IsKeyPressed(KEY_N) || toque.notas) { if (antes) caderno.fechar(moradores); else if (!guiaAberto && !cel.aberto && moradores.pronto) caderno.notas(); }
      else {
        const ComandoMenu c = antes ? Controle::menuCruz() : ComandoMenu{};
        if (caderno.entrada(moradores, Vector2Scale(GetMousePosition(), 1.f / gUi), antes && IsMouseButtonPressed(MOUSE_BUTTON_LEFT), c.passo, c.ok, antes && c.voltar) == Caderno::NOVO_CASO) {
          ++casosJogados; novoCaso();
          if (FILE *f = std::fopen(arquivoFofoca().c_str(), "w")) { std::fprintf(f, "casos=%d\n", casosJogados); std::fclose(f); }
        }
      }
      toque.notas = false;
      if (caderno.aberto() != antes) { if (caderno.aberto()) EnableCursor(); else DisableCursor(); }
      if (antes || caderno.aberto()) { const bool vai = in.handbrake; in = FrameInput{}; in.handbrake = vai; tecla = 0; } // parado enquanto lê
    }
    if (aero.pedeLista) { aero.pedeLista = false; nLista = 0; for (int i = 0; i < viagem.quantas() && nLista < ListaCidades::MAX; ++i) if (!aero.listaBrasil || viagem.receita(i).pais == "Brasil") daLista[nLista++] = i; listaCid.abrir(); if (!teste && !toque.on) EnableCursor(); }
    if (rotQueda.listaOk && listaCid.aberta) { rotQueda.listaOk = false; listaCid.fechar(); aero.confirmar(rotQueda.indice, vivo); }
    if (listaCid.aberta) { // cidades do balcão de passagens
      const int q = teste ? int(ListaCidades::NADA) : listaCid.entrada(Vector2Scale(GetMousePosition(), 1.f / gUi), IsMouseButtonPressed(MOUSE_BUTTON_LEFT), IsMouseButtonReleased(MOUSE_BUTTON_LEFT), Controle::menuCruz());
      if (q >= 0) aero.confirmar(daLista[q], vivo); else if (q == ListaCidades::FECHOU) aero.listaBrasil = false; if (q == ListaCidades::FECHOU && !teste && !toque.on) DisableCursor();
      in = FrameInput{}; tecla = 0;
    } else if (painel.aberto()) { // painel de escolha: o jogo segue atrás, o jogador fica parado
      const ComandoMenu c = teste ? ComandoMenu{} : Controle::menuCruz(); int op = painel.entrada(Vector2Scale(GetMousePosition(), 1.f / gUi), !teste && IsMouseButtonPressed(MOUSE_BUTTON_LEFT), c.passo, c.ok, c.voltar);
      if (rotPas.ligado && rotPas.escolha) { op = rotPas.escolha; rotPas.escolha = 0; }
      if (rotQueda.ligado && rotQueda.escolha) { op = rotQueda.escolha; rotQueda.escolha = 0; }
      if (rotAero.ligado && rotAero.escolha) { op = rotAero.escolha; rotAero.escolha = 0; }
      if (rotIgreja.ligado && rotIgreja.escolha) { op = rotIgreja.escolha; rotIgreja.escolha = 0; }
      if (rotShop.ligado && rotShop.escolha) { op = rotShop.escolha; rotShop.escolha = 0; }
      if (rotCasas.ligado && rotCasas.escolha) { op = rotCasas.escolha; rotCasas.escolha = 0; }
      if (lugares.ligado && lugares.escolha) { op = lugares.escolha; lugares.escolha = 0; }
      if (rotHosp.ligado && rotHosp.escolha) { op = rotHosp.escolha; rotHosp.escolha = 0; }
      if (rotImo.ligado && rotImo.escolha) { op = rotImo.escolha; rotImo.escolha = 0; }
      if (rotPri.ligado && rotPri.escolha) { op = rotPri.escolha; rotPri.escolha = 0; }
      if (painel.dono == P_PRISAO && rotPol.ligado) op = 2; // o teste da polícia não espera a escolha
      if (painel.dono == P_PRISAO && op > 0) {
        painel.fechar(); const bool adv = op == 1; const float falta = adv ? pagar(pena.aj.advogado) : 0; pena.cumprir(adv); if (temMissoes) missoes.diasPassaram(bus);
        if (falta > 0) vivo.avisar(TextFormat("Faltou dinheiro para o advogado · dívida de %s", Hud::reais(falta)), 6.f);
      }
      else if (painel.dono == P_HOSPITAL && op > 0) {
        painel.fechar(); const auto levantar = [&](float comVida) { vida = vidaAntes = comVida; hosp.alta(); player.clipeForcado = -1; if (const Planta::Posto *l = salas.lugar(Papel::JOGADOR)) { player.teleport(RVec3(l->x + std::sin(l->yaw) * 2.6f, salas.de().entrada.y + 0.05f, l->z + std::cos(l->yaw) * 2.6f)); player.heading = l->yaw; } salvarJogo(); };
        if (op == 1 && hosp.grave) { hosp.internar(); if (temMissoes) missoes.diasPassaram(bus); }
        else { const float falta = pagar(hosp.grave ? hosp.contaSair() : hosp.aj.contaLeve, true); std::snprintf(toast, sizeof toast, falta > 0 ? "Alta do hospital · ficou devendo %s" : "Alta do hospital · conta paga", Hud::reais(falta)); toastT = 5; levantar(hosp.grave ? hosp.aj.vidaSair : hosp.aj.vidaLeve); }
      }
      else if (op > 0 && painel.dono >= Comercio::P_OFICINA && painel.dono <= Comercio::P_ITENS) comercio.escolha(op, vivo);
      else if (op > 0 && painel.dono == Cemiterio::PAINEL) cemiterio.escolha(op, vivo, quedas);
      else if (op > 0 && painel.dono == Culto::P_OFERTA) culto.escolha(op, vivo);
      else if (op > 0 && painel.dono >= Aeroporto::P_PASSAGEM && painel.dono <= Aeroporto::P_VIAGEM || op > 0 && painel.dono == Aeroporto::P_ROTA) aero.escolha(op, vivo, mundoAero);
      else if (op > 0 && Ambientes::dono(painel.dono)) { int entra = -1; amb.escolha(op, vivo, entra); if (entra >= 0) salas.pedeAbrir = salas.noLugar() && salas.porta == entra; }
      else if (op > 0 && CentroCompras::dono(painel.dono)) { shopping.escolha(op, vivo); if (shopping.pedeRoupa) { shopping.pedeRoupa = false; comercio.estilo(vivo, Comercio::ROUPAS); } }
      if (pedeCarro >= 0) { Vehicle *v = pedeCarro < N_CARROS ? cars[pedeCarro] : nullptr; if (trazer(v)) { ultimoCarro = v; vivo.avisar("Seu veículo está na porta, desamassado", 4.f); } else vivo.avisar("Não há rua livre aqui perto para deixar o veículo", 4.f); pedeCarro = -1; }
      if (pedeRoupa) { pedeRoupa = false; comercio.estilo(vivo, Comercio::CASA); }
      if (comercio.roupaNova) { comercio.roupaNova = false; if (procurado.level > 0) policia.disfarcar(); }
      if (!painel.aberto() && !aero.pedeLista && !teste && !toque.on) DisableCursor();
      in = FrameInput{}; tecla = 0;
    }
    if (pena.estado == Pena::CUMPRINDO) {
      hora += pena.passar(dtReal); while (hora >= 24.f) { hora -= 24.f; ++dia; }
      if (pena.acabou()) { // solto na portaria, de frente para a rua
        pena.soltar(); if (salas.montada()) { const Vector3 e = salas.de().entrada; player.teleport(RVec3(e.x, e.y, e.z)); player.speed = 0; player.heading = salas.de().entradaYaw; rig.yaw = player.heading + PI; rig.pitch = 0.2f; }
        vivo.avisar("Pena cumprida. Você está livre: a saída é logo em frente", 6.f); salvarJogo();
      }
    }
    if (hosp.estado == Hospital::INTERNADO) { // os dias passam de verdade: relógio, data, clima e prazos
      hora += hosp.passar(dtReal); while (hora >= 24.f) { hora -= 24.f; ++dia; }
      if (hosp.faltam <= 0) { const float falta = pagar(hosp.contaFicar(), true); std::snprintf(toast, sizeof toast, falta > 0 ? "Alta depois de %d dia(s) · ficou devendo %s" : "Alta depois de %d dia(s) · conta paga", hosp.dias, Hud::reais(falta)); toastT = 6;
        vida = vidaAntes = hosp.aj.vidaFicar; hosp.alta(); player.clipeForcado = -1; if (const Planta::Posto *l = salas.lugar(Papel::JOGADOR)) { player.teleport(RVec3(l->x + std::sin(l->yaw) * 2.6f, salas.de().entrada.y + 0.05f, l->z + std::cos(l->yaw) * 2.6f)); player.heading = l->yaw; } salvarJogo(); }
    }
    if (in.pressE && temMissoes && ee.estado == Estado::APE && missoes.dica()) in.pressE = false; // pegar e pagar: o E já é da missão (eQuadro), não da porta nem da conversa ao lado
    if (treino.ligado() && in.pressE) { treino.aperta(); in.pressE = false; } // no meio do treino, o E é do ritmo
    const bool eCarona = in.pressE && !trans.ativa() && carona.dica(); if (eCarona) in.pressE = false; // entrar no carro da corrida, ou adiantar a viagem, vem antes de porta e conversa
    if (salas.ativa() && ee.estado == Estado::APE && !trans.ativa()) { // dentro de um ambiente fechado o E é das ações de lá; ninguém bate em ninguém
      const Vector3 pp = player.position(); const int a = salas.acao(pp.x, pp.z);
      if (in.golpe || in.empurrar || in.chutar) ++culto.golpesBarrados;
      if (in.pressE && !amb.sentado() && (culto.acao(a, vivo) || aero.acao(a, vivo, mundoAero))) { if (painel.aberto() && !teste && !toque.on) EnableCursor(); }
      else if (in.pressE && a == AcaoSala::SAIR && !amb.sentado()) { portaAlvo = -1; trans.iniciar(Transicao::PORTA, "", 0.28f, 0.25f); }
      else if (in.pressE && a == AcaoSala::CONSULTA) { if (vida >= 99.f) std::snprintf(dialogo, sizeof dialogo, "Recepção: \"Está tudo bem com você. Pronto-socorro é só para quem precisa, viu?\""); else { const float falta = pagar(40.f, true); vida = vidaAntes = 100.f; std::snprintf(dialogo, sizeof dialogo, "Recepção: \"Curativo feito. A consulta ficou em R$ 40%s.\"", falta > 0 ? " e vai para a sua dívida" : ""); } dialogoT = 6; }
      else if (in.pressE && (a || amb.sentado())) { amb.acao(a, vivo); if (painel.aberto() && !teste && !toque.on) EnableCursor(); }
      in.pressE = in.golpe = in.chutar = in.empurrar = false; tecla = 0;
    } else if (shopping.dentro && ee.estado == Estado::APE) { // no shopping o E é das lojas de lá
      if (in.pressE && !trans.ativa() && shopping.acao(vivo) && painel.aberto() && !teste && !toque.on) EnableCursor();
      in.pressE = false;
    } else if (in.pressE && ee.estado == Estado::APE && !trans.ativa() && shopping.patio().acao(vivo)) { in.pressE = false; if (painel.aberto() && !teste && !toque.on) EnableCursor();
    } else if (in.pressE && ee.estado == Estado::APE && !trans.ativa() && cemiterio.aperta(vivo, quedas)) { in.pressE = false; if (!teste && !toque.on) EnableCursor();
    } else if (in.pressE && ee.estado == Estado::APE && !trans.ativa()) if (const int k = portas.perto(player.position().x, player.position().z); k >= 0) { if (amb.porta(portas.p[std::size_t(k)], vivo)) { if (!teste && !toque.on) EnableCursor(); } else if (salas.noLugar() && salas.porta == k) { salas.pedeAbrir = true; } else if (!Planta::ehCasa(portas.p[std::size_t(k)].tipo)) { portaAlvo = k; trans.iniciar(Transicao::PORTA, "", 0.28f, 0.25f); } in.pressE = false; }
    { // rádio do carro: teclas e toque; fora do carro o som vem de onde ele ficou
      const bool dirige = ee.estado == Estado::DIRIGINDO && !salas.ativa() && !pedalada(ee.carro->type); if (dirige) carroDoRadio = ee.carro;
      int b = toque.radio; toque.radio = 0; if (rotRadio.aperta) { b = rotRadio.aperta; rotRadio.aperta = 0; }
      if (dirige && !teste && !guiaAberto && !caderno.aberto()) b = IsKeyPressed(KEY_R) ? Radio::PROXIMA : IsKeyPressed(KEY_B) ? Radio::LIGA : IsKeyPressed(KEY_COMMA) ? Radio::MENOS : IsKeyPressed(KEY_PERIOD) ? Radio::MAIS : b;
      if (dirige && b) radio.apertar(b);
      float longe = 99.f; if (carroDoRadio && !salas.ativa()) longe = Vector3Distance(carroDoRadio->position(phys), player.position());
      radio.update(dtReal, dirige, longe, jornal, Clima::previsao(nullptr, float(dia) * 24.f + hora + 4.f) > 0.1f);
    }
    dtSala = dt; cuidarDaSalaNoLugar();
    viagem.passo(); if (viagem.naMemoria() && !cidade && viagem.voando() == TravelManager::NENHUMA && !trans.ativa() && mapa && mapa->pending() == 0) { mapa->setCidade(nullptr); if (viagem.liberar()) Log::info("RJ: viagem: a outra cidade saiu da memoria"); } // nenhum bloco dela em montagem
    { // aeroporto: terminal, pátio, viagem e pilotagem (na aeronave, os comandos ficam por lá)
      const bool tinha = painel.aberto(), pediuRota = in.camera; if (eDoTeste) { in.pressE = true; eDoTeste = false; } aero.update(dt, in, vivo, mundoAero); if (!tinha && painel.aberto() && !teste && !toque.on) EnableCursor();
      if (aero.trocouRoupa) { aero.trocouRoupa = false; if (procurado.level > 0) policia.disfarcar(); }
      if (ee.estado == Estado::VOANDO && pediuRota) { aero.pedirRota(vivo, mundoAero); if (painel.aberto() && !teste && !toque.on) EnableCursor(); }
      if (aero.caiu) { // a queda: o que estava embaixo cai junto, e ele escapa por milagre
        aero.caiu = false; char b[200];
        if (!aero.queda.forte) { const float c = quedas.conserto(vivo, divida); std::snprintf(b, sizeof b, "Pouso duro demais: conserto de %s. Você se machucou, mas está inteiro.", Hud::reais(c)); vivo.avisar(b, 7.f); }
        else {
          quedas.nPoupa = 0; for (int k = 1; k <= Ambientes::TODAS; ++k) if (const Portas::Porta &q = portas.p[std::size_t(Ambientes::vaga(k - 1))]; q.ok && quedas.nPoupa < int(quedas.poupa.size())) quedas.poupa[std::size_t(quedas.nPoupa++)] = {q.x, q.z};
          const Quedas::Resultado q = quedas.cair(aero.queda, vivo, divida, *mapa, grafo); vidaAntes = vida; ondaQueda = aero.queda.onde; ondaQueda.x -= std::sin(aero.queda.rumo) * 1.5f; ondaQueda.z -= std::cos(aero.queda.rumo) * 1.5f; ondaQueda.y = mapa->height(ondaQueda.x, ondaQueda.z) + 0.8f; temOnda = true; mapa->busy = true;
          if (q.aguentou) std::snprintf(b, sizeof b, "Por milagre, você está vivo. A estrutura aguentou, a aeronave não. Prejuízo: %s", Hud::reais(quedas.queda(quedas.total() - 1).prejuizo)); else if (q.predios) std::snprintf(b, sizeof b, "Por milagre, você está vivo. %s. Prejuízo: %s%s", q.predios > 1 ? TextFormat("%d prédios vieram abaixo", q.predios) : "O prédio veio abaixo", Hud::reais(quedas.queda(quedas.total() - 1).prejuizo), q.divida > 0 ? ", e uma parte virou dívida" : ""); else std::snprintf(b, sizeof b, "Por milagre, você está vivo. A aeronave se foi. Prejuízo: %s", Hud::reais(quedas.queda(quedas.total() - 1).prejuizo));
          vivo.avisar(b, 9.f); if (!cidade) { char t[230]; if (q.predios) std::snprintf(t, sizeof t, "Queda de aeronave destrói %d prédio%s em Jundiaí%s. Quem pilotava sobreviveu por milagre. Prejuízo de %s.", q.predios, q.predios > 1 ? "s" : "", q.vitimas ? TextFormat(" e deixa %d vítima%s", q.vitimas, q.vitimas > 1 ? "s" : "") : "", Hud::reais(quedas.queda(quedas.total() - 1).prejuizo)); else std::snprintf(t, sizeof t, "Aeronave cai em Jundiaí. Quem pilotava sobreviveu por milagre. Os bombeiros isolaram o local."); jornal.detalhar(Noticiario::QUEDA, t); cel.receber("Jornal da Terra", t, dia, hora); }
        }
        rig.bater(12.f); tombo.derrubar(player, corpos, multidao, {-std::sin(player.heading) * 2.f, 1.5f, -std::cos(player.heading) * 2.f});
      }
      if (aero.tirarTaxi()) for (Vehicle *q : cars) if (q->type == CarType::TAXI && !(ee.carro == q)) { float ty; const Vector3 g = aero.vagaDoTaxi(ty); q->consertar(); transito.limpar(phys, g.x, g.z, 6.f); q->teleport(phys, g.x, (mapa ? mapa->height(g.x, g.z) : 0.f) + 0.8f, g.z, ty); break; }
      if (aero.taxista && ee.estado == Estado::DIRIGINDO && ee.carro->type == CarType::TAXI) { aero.taxista = false; if (!taxi.on) taxi.toggle(true, bus); }
    }
    culto.update(dt, in, vivo); if (salas.cidadeVive()) { // entrada da igreja: nada de golpe, e carro não sobe na calçada
      const Vector3 pj = ee.estado == Estado::DIRIGINDO && ee.carro ? ee.carro->position(phys) : player.position(); culto.rua(dt, pj.x, pj.z, dia, hora);
      if (culto.achou()) { pedestres.pazX = culto.onde().x; pedestres.pazZ = culto.onde().z; pedestres.pazR = Culto::PAZ; }
      if (cemiterio.paz(pj.x, pj.z) && !cidade && (in.golpe || in.empurrar || in.chutar)) { in.golpe = in.empurrar = in.chutar = false; vivo.avisar("Aqui não. Este é um lugar de descanso e respeito.", 3.f); }
      if (culto.paz(pj.x, pj.z) && (in.golpe || in.empurrar || in.chutar)) { in.golpe = in.empurrar = in.chutar = false; ++culto.golpesBarrados; vivo.avisar(culto.aviso().c_str(), 3.f); }
      if (ee.estado == Estado::DIRIGINDO && ee.carro && culto.semCarro(pj.x, pj.z)) { if (std::fabs(ee.carro->speed(phys)) > 1.5f) in.handbrake = true; in.fwd = std::min(in.fwd, 0.f); vivo.avisar(culto.aviso().c_str(), 3.f); }
    }
    if (!salas.ativa() && mapa) {
      if ((tShopping -= dt) <= 0) { tShopping = 1.f; shopping.achar(*mapa, phys); }
      shopping.update(dt, in, vivo, ee.estado == Estado::APE && !trans.ativa(), procurado.level, qualidade == 0 || ritmo.nivel() >= 3 ? 26 : Salas::N, cel.aberto || rotShop.celular, qualidade >= 2 ? 720 : 360);
      { int dirige = -1; if (ee.estado == Estado::DIRIGINDO) for (int k = 0; k < N_CARROS; ++k) if (cars[k] == ee.carro) dirige = k;
        shopping.estacionar(dt, vivo, todos, N_CARROS, dirige, cam.position, qualidade == 0 || ritmo.nivel() >= 3); if (painel.aberto() && painel.dono == CentroCompras::P_ELEVADOR && !teste && !toque.on) EnableCursor();
        if (shopping.pedeTaxi) { shopping.pedeTaxi = false; for (int k = 0; k < int(cel.contatos.size()); ++k) if (cel.contatos[std::size_t(k)].faz == Celular::TAXI) { usarCelular(Celular::LIGAR, k); break; } } }
      if (shopping.estrela) { procurado.impor(std::max(procurado.level, shopping.estrela)); procurado.ux = player.position().x; procurado.uz = player.position().z; shopping.estrela = 0; }
      if (static const char *q = teste ? std::getenv("ATJ_SHOPPING") : nullptr; q) for (const auto &l : shopping.lugar) if (l.ok) { float a[3] = {0, 3, 0.1f}; std::sscanf(q, "%f,%f,%f", a, a + 1, a + 2); const Vector3 k = l.f.p(a[0], a[1], l.y + a[2]); player.teleport(RVec3(k.x, k.y, k.z)); q = nullptr; break; } // teste: começa lá dentro (u,v,altura)
      if (shopping.pedeLevar && !trans.ativa()) { portaAlvo = -2; trans.iniciar(Transicao::PORTA, "", 0.18f, 0.12f); } // elevador, ou o guarda levando à porta
    }
    { // evolução: o que ele faz vira fôlego, força, direção, moto e respeito
      Evolucao::Quadro q; q.relogio = vivo.relogio(); q.fome = fome.nivel; q.sobra = std::exchange(fome.sobra, 0.f); if (ee.estado == Estado::APE && !trans.ativa() && (player.speed > 4.5f || player.nadando())) q.correu = player.speed * dt;
      if (ee.estado == Estado::DIRIGINDO && ee.carro) if (const float v = std::fabs(ee.carro->speed(phys)); v > 5.6f) (duasRodas(ee.carro->type) ? q.moto : q.carro) = v * dt;
      evolui.update(q); player.ajuste.disparada = disparada0 * evolui.disparada(); player.ajuste.folego = folego0 * evolui.cansa(); player.ajuste.folegoNado = 11.f + 0.11f * evolui.xp[Evolucao::FOLEGO]; player.largo = evolui.largura(); pedestres.forcaJogador = evolui.golpe();
      if (const int k = evolui.subiu(); k >= 0) { char b[80]; std::snprintf(b, sizeof b, "%s subiu para %d", Evolucao::NOME[k], evolui.nivel(k)); vivo.avisar(b, 3.5f); }
      if (const int k = shopping.treinando(); k && !treino.ligado()) treino.comecar(k - 1); else if (!k && treino.ligado()) { if (shopping.treinou) { if (diaTreino != dia) { diaTreino = dia; treinosHoje = 0; } evolui.usou(shopping.treinou == 2 ? Evolucao::FORCA : Evolucao::FOLEGO, Treino::ganho(treino.pontos, treinosHoje++)); char b[96]; std::snprintf(b, sizeof b, treinosHoje > 2 ? "%d de %d certas. O corpo já cansou: amanhã rende mais" : "Treino feito: %d de %d certas", treino.pontos, Treino::REPS); vivo.avisar(b, 5.f); } treino.parar(); }
      shopping.treinou = 0; treino.update(dt);
    }
    amb.update(dt, in, vivo); if (pedeSalvar) { pedeSalvar = false; salvarJogo(); }
    if (trans.ativa() || policia.rendido() || hosp.ocupado() || pena.ocupado()) { in = FrameInput{}; tecla = 0; }
    if (temMissoes && (missoes.cena() || balcaoT > 0)) { in.fwd = in.side = 0; in.pressE = false; } // na conversa da história o jogador fica parado (o E passa a fala)
    // E perto de um NPC com nome (a pé e sem porta de carro perto): conversa em vez de entrar no carro
    // E na frente do balcão/caixa eletrônico de um prédio explorável: compra (ou saque) antes de tudo
    if (ee.estado == Estado::APE && (in.golpe || in.chutar || in.empurrar) && !salas.ativa() && convivio.golpe(interiores)) in.golpe = in.chutar = in.empurrar = false; // templo: ninguém bate em ninguém
    if (in.pressE && ee.estado == Estado::APE && policia.podeRender(procurado, jogPol)) { // rende-se, a não ser que queira a porta de um carro
      bool porta = false; for (Vehicle *v : cars) porta |= EnterExit::distPorta(phys, *v, player.position()) < 2.2f;
      if (!porta) { policia.render(); in.pressE = false; player.clipeForcado = Multidao::AGACHAR; player.faseForcada = 0.6f; }
    }
    if (mapa) { // pesca e pênaltis: a pé, na rua, sem outra coisa acontecendo
      const bool livre = ee.estado == Estado::APE && !salas.ativa() && !shopping.dentro && !interiores.atual() && !trans.ativa() && !tombo.ativo() && !policia.rendido() && !hosp.ocupado() && !pena.ocupado() && !cel.aberto && !painel.aberto() && !prog.aberto() && !bar.aberto() && !(temMissoes && missoes.cena()) && procurado.level == 0;
      if (!cidade && colecao.update(dt, vivo, *mapa, grafo, lugaresIdx, livre) >= 0) evolui.usou(Evolucao::RESPEITO, 0.6f);
      if (cidade || !salas.cidadeVive()) { if (eventos.tipo) eventos.parar(phys, transito); }
      else { // batida, assalto, blitz, feira e show perto de onde ele está
        const bool guia_ = ee.estado == Estado::DIRIGINDO && ee.carro; const int te = temMissoes ? missoes.tipoEtapa() : 9; EventosRua::Quadro q; q.p = player.position(); q.frente = {-std::sin(rig.yaw), 0, -std::cos(rig.yaw)}; q.aPe = ee.estado == Estado::APE; q.dirigindo = guia_; q.carro = guia_ ? ee.carro->position(phys) : q.p; if (guia_) { q.p = q.carro; q.vel = ee.carro->speed(phys); }
        q.calmo = !teste && (livre || guia_) && procurado.level == 0 && trab.atual < 0 && !(temMissoes && missoes.cena()) && (te == 9 || te == 0 || te == 1 || te == 11); eventos.update(dt, q, vivo, transito, grafo, ter, *mapa);
        if (eventos.respeito) { evolui.usou(Evolucao::RESPEITO, float(eventos.respeito)); eventos.respeito = 0; } if (in.pressE && livre && eventos.aperta(vivo)) in.pressE = false;
      }
      lazer.update(dt, in, vivo, *mapa, livre, clima.chuva()); bool porta = false; if (in.pressE && lazer.dica()) for (Vehicle *v : cars) porta |= EnterExit::distPorta(phys, *v, player.position()) < 2.2f;
      if (in.pressE && livre && !porta && lazer.aperta(vivo, *mapa)) in.pressE = false;
      if (lazer.ocupado()) { in = FrameInput{}; in.chutar = lazer.chuta; tecla = 0; rig.yaw = lazer.rumo() + PI; }
    }
    if (in.pressE && noBar() && !interiores.dica(player.position().x, player.position().z)) { bar.abrir(dia); in.pressE = false; if (!teste && !toque.on) EnableCursor(); }
    if (in.pressE && ee.estado == Estado::APE) {
      const Vector3 pp = player.position(); const float antes = dinheiro;
      if (interiores.usar(pp.x, pp.z, dinheiro, vida, dialogo, sizeof dialogo)) {
        dialogoT = 5; in.pressE = false; if (interiores.serviu > 0) fome.comer(interiores.serviu);
        if (interiores.pedido == TipoInterior::ESTILO) { comercio.estilo(vivo, interiores.catalogo().tipos[std::size_t(interiores.onde->tipo)].id == "barbearia" ? Comercio::BARBEARIA : Comercio::ROUPAS); if (!teste && !toque.on) EnableCursor(); }
        if (interiores.pedido == TipoInterior::DESCANSO) { if (hora >= 7.f) ++dia; hora = 7.f; salvarJogo(); }
        else if (interiores.pedido == TipoInterior::CONSERTO) { // o carro amassado mais perto da porta
          Vehicle *m = nullptr; float bd = 45.f;
          for (Vehicle *v : cars) { const Vector3 q = v->position(phys); const float d = std::hypot(q.x - interiores.onde->foraX, q.z - interiores.onde->foraZ); if (d < bd && v->amassado()) { bd = d; m = v; } }
          Vehicle *perto = nullptr; if (!m) { bd = 45.f; for (Vehicle *v : cars) { const Vector3 q = v->position(phys); const float d = std::hypot(q.x - interiores.onde->foraX, q.z - interiores.onde->foraZ); if (d < bd) { bd = d; perto = v; } } }
          if (m) m->consertar();
          else if (perto && !economia.pecas.empty()) { dinheiro += interiores.pago; std::snprintf(dialogo, sizeof dialogo, "O carro está inteiro. Quer dar uma melhorada nele?"); comercio.oficina(vivo, *perto, int(perto - carros)); if (!teste && !toque.on) EnableCursor(); }
          else { dinheiro += interiores.pago; std::snprintf(dialogo, sizeof dialogo, "Não vi nenhum carro amassado aqui na frente. Traga o seu até a porta."); }
        } else if (interiores.pedido == TipoInterior::GARAGEM) { // o último carro usado volta para a frente da garagem
          Vehicle *v = ultimoCarro ? ultimoCarro : cars[0]; Vector3 rp; float rh;
          if (mapa && mapa->nearestRoad(interiores.onde->foraX, interiores.onde->foraZ, rp, rh)) { v->consertar(); v->teleport(phys, rp.x, mapa->height(rp.x, rp.z) + 0.8f, rp.z, rh + PI); }
        }
        if (const InteriorInfo &l = *interiores.onde; temCaso && !interiores.catalogo().tipos[std::size_t(l.tipo)].propria) { // todo lugar é ponto de fofoca
          const int q = Interiores::quemAtende(l, npcs), v = q >= 0 ? npcs.variante[std::size_t(q)] : Interiores::varianteAtende(l);
          const Multidao *md = pedestres.multidao; const bool ela = q >= 0 ? npcs.mulher[std::size_t(q)] : md && md->pronto() && md->ehMulher(md->tipo(v));
          moradores.fofocaDoBalcao(l.semente, {l.atX, l.chaoY, l.atZ}, Voz::jeito(v, ela));
        }
        interiores.pedidoFeito();
      }
    }
    if (in.pressE && ee.estado == Estado::APE) {
      const Vector3 pp = player.position();
      if (const int mo = temCaso ? moradores.perto(pedestres, pp.x, pp.z) : -1; mo >= 0) { caderno.conversar(mo, moradores); if (!teste) EnableCursor(); in.pressE = false; }
      const int k = in.pressE ? npcs.perto(pp.x, pp.z) : -1;
      bool portaPerto = false;
      for (Vehicle *v : cars) if (EnterExit::distPorta(phys, *v, pp) < ee.tune.raioPorta) portaPerto = true;
      // roubar um carro do trânsito: o carro estacionado do mesmo modelo assume o lugar e a cor dele
      // (pool fixo: nada é criado no laço) e o carro some do trânsito
      const int ti = portaPerto || !mapa ? -1 : transito.civilPerto(pp.x, pp.z, 4.5f);
      if (ti >= 0) {
        for (Vehicle &v : carros)
          if (v.type == transito.type[std::size_t(ti)]) {
            v.teleport(phys, transito.x[std::size_t(ti)], transito.y[std::size_t(ti)] + 0.4f, transito.z[std::size_t(ti)], transito.yaw[std::size_t(ti)]);
            v.cor = transito.cor(ti); for (std::size_t q = 0; q < 4; ++q) v.dano[q] = transito.dano[std::size_t(ti)][q];
            percepcao.emitir(Est::ROUBO, {transito.x[std::size_t(ti)], transito.y[std::size_t(ti)], transito.z[std::size_t(ti)]}, -1, true);
            ee.comDono(&v, transito.motorista(ti), transito.carona(ti)); // quem dirigia continua no banco: sai pela porta em EnterExit
            transito.roubar(phys, ti); procurado.add(1);
            portaPerto = true;
            break;
          }
      }
      if (!in.pressE) {}
      else if (const auto q = std::size_t(std::max(k, 0)); k >= 0 && !portaPerto && temCaso && npcs.vez[q] % 2 == 1 && // conversa sim, conversa não, quem é do lugar conta onde viu um morador
               moradores.fofocaDoBalcao(std::uint32_t(int(npcs.x[q]) * 73856093) ^ std::uint32_t(int(npcs.z[q]) * 19349663), {npcs.x[q], npcs.y[q], npcs.z[q]}, Voz::jeito(npcs.variante[q], npcs.mulher[q]))) in.pressE = false;
      else if (k >= 0 && !portaPerto) { const char *f = npcs.falar(k); std::snprintf(dialogo, sizeof dialogo, "%s: \"%s\"", npcs.quem(k), f); dialogoT = 6;
        voz.dizer(3000 + k, f, Voz::jeito(npcs.variante[std::size_t(k)], npcs.mulher[std::size_t(k)]), {npcs.x[std::size_t(k)], npcs.y[std::size_t(k)] + 1.6f, npcs.z[std::size_t(k)]}); in.pressE = false; }
      else if (const int b = portaPerto ? -1 : pets.perto(pp.x, pp.z); b >= 0) { // carinho ou comida para o animal
        const auto q = std::size_t(b); const int custo = pets.interagir(b, dinheiro); dinheiro -= float(custo); in.pressE = false;
        player.heading = std::atan2(pets.x[q] - pp.x, pets.z[q] - pp.z); player.clipeForcado = Multidao::AGACHAR; player.faseForcada = 0.5f; carinhoT = 1.6f;
        Som::bicho(Pets::tipo(b)); vidaRua.baloes.falar(2000 + b, pets.voz(b), pets.x[q], pets.y[q] - 1.35f, pets.z[q], 2.6f);
      }
      else if (!portaPerto) if (const int q = vidaRua.perto(pedestres, pp.x, pp.z); q >= 0) { vidaRua.conversar(q, pedestres, pp.x, pp.z); in.pressE = false; } // qualquer um na rua
    }

    bool fotoEtapa = false;
    // ---- roteiro automático das missões (--teste-missoes): atalhos de teleporte para cumprir cada etapa ----
    if (testeMissoes && rotInsp.observa && mapa) rotInsp.observar(dt, transito, pedestres, grafo, phys, ter, *mapa, ee.estado == Estado::DIRIGINDO && ee.carro ? ee.carro->position(phys) : player.position(), TextFormat("missao %d", missoes.missao() + 1));
    if (testeMissoes && temMissoes) {
      const int te = missoes.tipoEtapa();
      Vehicle *meu = ee.estado == Estado::DIRIGINDO ? ee.carro : nullptr;
      auto levar = [&](float x, float z, float hd) { // teleporta o carro e segura no ar até o bloco do destino carregar
        if (!meu) return;
        const bool pronto = mapa->ready(x, z);
        meu->teleport(phys, x, mapa->height(x, z) + (pronto ? 1.1f : 3.f), z, hd);
        if (pronto) segurarT = 0.3f;
      };
      const auto missaoCarro = [&](int k) { return frota.carro(k, transito); };
      // voo: a pé até o hangar, E para decolar e, no ar, um salto por anel; depois pousa na vaga e desce
      const auto naVaga = [&](float lado) { const Campo::Vaga &g = aero.campo.vagas[Campo::V_HANGAR]; const float x = g.x + std::cos(g.yaw) * lado, z = g.z - std::sin(g.yaw) * lado; return Vector3{x, mapa->height(x, z), z}; };
      const auto voarNoTeste = [&](float tEtapa) {
        if (ee.estado == Estado::DIRIGINDO) { in.pressE = true; return; }
        if (ee.estado == Estado::APE) {
          if (aero.campo.pronto()) { const Vector3 q = naVaga(2.4f); if (std::hypot(q.x - player.position().x, q.z - player.position().z) > 1.5f) player.teleport(RVec3(q.x, q.y + 0.4f, q.z)); else if ((vooT += dt) > 1.2f && mapa->pending() == 0) { vooT = 0; eDoTeste = true; } }
          else { float ax, az; if (aeroNoMapa(ax, az)) player.teleport(RVec3(ax + 2.f, mapa->height(ax, az) + 0.4f, az + 2.f)); segurarT = 1.f; }
          return;
        }
        int k = 0; const int n = missoes.pontosCeu(k); if (!n || tEtapa < 2.f || (vooT += dt) < 7.f) return;
        vooT = 0; float x, z, alto; missoes.pontoCeu(k, x, z, alto); Voo &v = aero.voo; const float s = std::sin(v.yaw), c = std::cos(v.yaw); v.noChao = false; v.vel = 45.f; v.p = {x - s * 260.f, std::max(mapa->height(x, z), mapa->height(x - s * 260.f, z - c * 260.f)) + alto, z - c * 260.f};
      };
      const auto pousarNoTeste = [&] { Voo &v = aero.voo; const Vector3 q = naVaga(0); if (!aero.campo.pronto() || std::hypot(q.x - v.p.x, q.z - v.p.z) > 6.f) { float ax = q.x, az = q.z; if (!aero.campo.pronto()) aeroNoMapa(ax, az); v.p = {ax, mapa->height(ax, az) + (aero.campo.pronto() ? 0.f : 60.f), az}; } v.vel = 0; v.descida = 0; if (aero.campo.pronto()) { v.noChao = true; if ((vooT += dt) > 1.f) { vooT = 0; eDoTeste = true; } } };
      const auto atrasDe = [&](int i, float m) { // teletransporta para trás de um carro do trânsito
        const auto a = std::size_t(i); const float hx = std::sin(transito.yaw[a]), hz = std::cos(transito.yaw[a]);
        meu->teleport(phys, transito.x[a] - hx * m, transito.y[a] + 0.6f, transito.z[a] - hz * m, transito.yaw[a]);
      };
      static const bool missoesInteiras = std::getenv("ATJ_MISSOES_INTEIRAS") != nullptr;
      { static bool disse = false; if (!disse && lugaresIdx.finished()) { disse = true; for (std::size_t k = 0; k < guia.lugares.size(); ++k) if (float x, z; lugaresIdx.get(int(k), x, z)) std::printf("  lugar %s: %.0f %.0f\n", guia.lugares[k].id.c_str(), double(x), double(z)); } }
      { static float tDiz = 0; if ((tDiz += dt) > 8.f) { tDiz = 0; std::printf("  [%6.1f s] (%.0f, %.0f) m%d e%d tipo %d estado %d estrelas %d: %s\n", double(simT), double(player.position().x), double(player.position().z), missoes.missao() + 1, missoes.etapa(), te, int(ee.estado), procurado.level, missoes.objetivo()); std::fflush(stdout); } }
      if (te == 11 && procurado.level > 0) procurado = Wanted{}; // o fujão ou uma batida no teleporte chamou a polícia: aqui não é a etapa de fugir
      static int etapaVista = -1; static float etapaT = 0; // etapas de objeto e de escolha: espera 1 s para a foto
      if (const int ev = missoes.missao() * 100 + missoes.etapa(); ev != etapaVista) { etapaVista = ev; etapaT = 0; }
      etapaT += dt; { const float quando = te == 14 ? 14.f : te == 15 ? 7.f : te == 5 ? 1.2f : te == 16 ? 19.f : te == 3 || te == 4 ? 2.f : 0.8f; fotoEtapa = (te == 3 || te == 4 || te == 7 || te >= 12 || (te == 5 && missoes.pedeTroca())) && etapaT > quando && etapaT - dt <= quando; }
      // ATJ_SEM_DEFESA=1: o jogador não reage — corrida, comboio e fuga TÊM de falhar uma vez; só então o teste segue
      static const bool semDefesa = std::getenv("ATJ_SEM_DEFESA") != nullptr; static int derrotas = 0;
      if (semDefesa && (te == 3 || te == 14 || te == 15) && missoes.falhas > derrotas) { derrotas = missoes.falhas; std::printf("  derrota conferida: missao %d\n", missoes.missao() + 1); missoes.pularEtapa(); }
      // o furgão pode começar no fundo do estacionamento, onde quem persegue (só anda pela rua) não chega: quem não reage espera na rua
      static int naRua22 = -1; if (semDefesa && te == 15 && meu && naRua22 != missoes.missao() && etapaT > 0.5f) { const Vector3 pm = meu->position(phys); Vector3 r; float rh; if (mapa->nearestRoad(pm.x, pm.z, r, rh)) { naRua22 = missoes.missao(); levar(r.x, r.z, rh); } }
      if (segurarT > 0) segurarT -= dt; // depois de pousar, espera parar
      else if (const Vector3 pm = meu ? meu->position(phys) : Vector3{}; meu && (te == 3 || te == 4 || te >= 13) && !mapa->ready(pm.x, pm.z)) { levar(pm.x, pm.z, 0); etapaT = 0; } // o bloco daqui ainda não chegou: espera em cima dele
      else if (te == 0 && meu && missoes.pedeCarro() >= 0 && int(meu->type) != missoes.pedeCarro()) in.pressE = true; // está no carro errado: desce
      else if (te == 0 && !meu) { Vehicle *q = &carros[0]; for (Vehicle &v : carros) if (int(v.type) == missoes.pedeCarro()) q = &v; if (etapaT > 0.8f) ee.forcar(player, q, bus); }
      else if ((te == 10 || (te == 1 && missoes.pedeAPe())) && meu) in.pressE = true; // sai do carro: esta etapa é a pé
      else if ((te == 10 || (te == 1 && missoes.pedeAPe())) && ee.estado == Estado::APE) { // vai a pé até o ponto (e paga no caixa)
        float mx, mz;
        if (balcaoT > 0) { fotoEtapa = balcaoT > 0.9f && balcaoT - dt <= 0.9f; rig.yaw = balcaoRumo + (balcao == 1 ? 2.2f : -2.2f); } // no balcão: espera o gesto acabar (e fotografa)
        else if (missoes.marcador(mx, mz)) { player.teleport(RVec3(mx + (te == 10 ? 0.f : 0.5f), mapa->height(mx, mz) + 0.4f, mz + (te == 10 ? 0.f : 0.5f))); segurarT = 0.5f; if (te == 10) eQuadro = true; }
      }
      else if (te == 3 && (etapaT < 3.f || semDefesa)) {} // os rivais aparecem
      else if ((te == 1 || te == 3) && meu) { float mx, mz; if (missoes.marcador(mx, mz)) { const float f = missoes.raioChegada() > 100.f ? missoes.raioChegada() * 0.65f : 3.f; levar(mx + f, mz + f, 0); } }
      else if (te == 4 && meu && missaoCarro(0) >= 0) atrasDe(missaoCarro(0), 5.5f); // encosta atrás do fujão
      else if (te == 14 && meu) { // comboio: fecha quem ataca; sem ninguém, vai atrás do último caminhão
        int a = -1; for (int k = Frota::N - 1; k >= 0 && a < 0; --k) if (missaoCarro(k) >= 0 && !(k >= Frota::N - 2 && transito.freio[std::size_t(missaoCarro(k))])) a = missaoCarro(k);
        if (semDefesa) { if (missaoCarro(0) >= 0) atrasDe(missaoCarro(0), -30.f); }
        else if (a >= 0) atrasDe(a, transito.type[std::size_t(a)] == CarType::CAMINHAO ? 14.f : 6.f);
        if (!missoesInteiras && missaoCarro(0) >= 0 && (fugaT += dt) > 30.f) { missoes.pularEtapa(); fugaT = 0; } // o trajeto inteiro só com ATJ_MISSOES_INTEIRAS=1
      }
      else if (te == 15 && meu && missaoCarro(0) >= 0 && !semDefesa && (fugaT += dt) > 8.f) { // deixa colarem e depois some por outra rua
        fugaT = 0; const Vector3 p = meu->position(phys); float ox, oz; if (missoes.pontoNaRua(missoes.pontoUd, p.x, p.z, 330.f, ox, oz)) levar(ox, oz, 0);
      }
      else if (te == 16) voarNoTeste(etapaT);
      else if (ee.estado == Estado::VOANDO) pousarNoTeste();
      else if (te == 5 && missoes.pedeTroca() && procurado.level > 0) { // troca de carro longe da polícia
        if ((fugaT += dt) > 2.f) { fugaT = 0; policia.encerrar(procurado, transito, phys); procurado.impor(1); Vehicle *q = trazido ? trazido : meu == &carros[0] ? &carros[3] : &carros[0]; ee.forcar(player, q, bus); }
      }
      else if (te == 5 && procurado.level > 0 && (fugaT += dt) > 2.f) { procurado = Wanted{}; fugaT = 0; }
      else if (te == 6 && meu) {
        if (!taxi.on) taxi.toggle(true, bus);
        else if (taxi.estado == Taxi::BUSCANDO) levar(taxi.paxX + 2, taxi.paxZ + 2, 0);
        else if (taxi.estado == Taxi::LEVANDO) levar(taxi.destX + 3, taxi.destZ + 3, 0);
      }
      else if (te == 11) { // conversa: sai do carro, vai até o personagem e passa as falas
        if (missoes.cena()) eQuadro = frames % 24 == 0 && missoes.cena()->tempo() > 1.6f;
        else if (meu) in.pressE = true;
        else if (ee.estado == Estado::APE) { float mx, mz; if (missoes.marcador(mx, mz)) { player.teleport(RVec3(mx + 1.0f, mapa->height(mx, mz) + 0.4f, mz + 1.0f)); segurarT = 0.4f; } }
      }
      else if ((te == 7 || te == 12) && etapaT < 1.f && ee.estado == Estado::APE) {
        if (float mx, mz; te == 12 && etapaT - dt <= 0.f && missoes.marcador(mx, mz)) { player.teleport(RVec3(mx, mapa->height(mx, mz) + 0.4f, mz - 3.f)); rig.yaw = 0; }
      }
      else if (te == 12 && ee.estado == Estado::APE) { float mx, mz; if (missoes.marcador(mx, mz)) { player.teleport(RVec3(mx, mapa->height(mx, mz) + 0.4f, mz)); segurarT = 0.25f; } }
      else if (te == 12 && meu) in.pressE = true;
      else if (te == 13 && missaoCarro(0) >= 0 && (fugaT += dt) > 3.f) { missoes.pularEtapa(); fugaT = 0; } // o trajeto inteiro levaria minutos no teste
      else if (te == 7) { static const char *op = std::getenv("ATJ_ESCOLHA"); tecla = op ? std::atoi(op) : 2; } // escolhe ficar com a maleta (cobre a fuga + esconderijo)
    }

    // ---- --fotos-lugares: leva o carro até cada lugar do Guia, espera o bloco carregar e fotografa do alto ----
    float fotoLX = 0, fotoLZ = 0; bool fotoLugarAgora = false;
    if (testeFotos && usaMapa) {
      if (ee.estado != Estado::DIRIGINDO) ee.forcar(player, &carros[0], bus);
      else {
        // ATJ_FOTOS=catedral,mercadao: só esses lugares (para comparar rápido)
        auto pulado = [&](int i) { const char *f = std::getenv("ATJ_FOTOS"); return f && !std::strstr(f, guia.lugares[std::size_t(i)].id.c_str()); };
        while (fotoI < int(guia.lugares.size()) && ((!lugaresIdx.get(fotoI, fotoLX, fotoLZ) && lugaresIdx.finished()) || pulado(fotoI))) ++fotoI;
        if (fotoI >= int(guia.lugares.size())) break;
        if (lugaresIdx.get(fotoI, fotoLX, fotoLZ)) {
          const bool pronto = mapa->ready(fotoLX, fotoLZ);
          ee.carro->teleport(phys, fotoLX + 4, mapa->height(fotoLX + 4, fotoLZ + 4) + 40.f, fotoLZ + 4, 0); // fica no alto, fora da foto
          fotoEspera = pronto ? fotoEspera + dt : 0.f;
          fotoLugarAgora = fotoEspera > 2.5f; // bloco pronto e vizinhos assentados
        }
      }
    }

    // ---- entrar/sair (máquina de estados) ----
    { static const char *d = teste ? std::getenv("ATJ_DIRIGE") : nullptr; if (d && simT > 1.f) { if (ee.estado != Estado::DIRIGINDO) ee.forcar(player, &carros[std::clamp(std::atoi(d), 0, N_CARROS - 1)], bus); in.pressE = false; } } // capturas: ATJ_DIRIGE=<carro> já começa ao volante
    if (tombo.ativo()) in.pressE = false;
    if (in.pressE && podeCarga()) { // carga de demolição: um tambor com pavio, só dentro da pedreira
      int acesas = 0; objetos.forEachFogo([&](int, Vector3) { ++acesas; }); const Vector3 q = player.position(); const float s = std::sin(player.heading), c = std::cos(player.heading);
      if (acesas >= pedreira.ajuste.cargas) vivo.avisar("Espere as outras cargas estourarem", 2.f);
      else if (const int k = objetos.por(phys, *mapa, Mobiliario::BARRIL_FOGO, {q.x + s * 0.9f, q.y + 0.25f, q.z + c * 0.9f}, player.heading, bus); k >= 0) { objetos.acender(k, true, pedreira.ajuste.pavio); vivo.avisar("Carga acesa: corra!", 3.f); }
      in.pressE = false;
    }
    if (in.pressE && ee.estado == Estado::DIRIGINDO && !trans.ativa() && shopping.patio().acaoNoCarro(vivo)) { in.pressE = false; if (painel.aberto() && !teste && !toque.on) EnableCursor(); } // na cancela o E é do tíquete
    ee.update(phys, player, cars.data(), int(cars.size()), in.pressE, dt, bus);
    if (ee.dono.saiu) { // já do lado de fora: agora é um pedestre, com o mesmo corpo e no mesmo lugar
      const auto &d = ee.dono; const Vector3 pj = player.position();
      if (const int i = mapa ? pedestres.expulsar(grafo, ter, d.p.x, d.p.z, d.vel.x, d.vel.z, d.yaw, d.variante, d.modo == EnterExit::Dono::TOMBA ? Peds::CAI : d.modo == EnterExit::Dono::FOGE ? Peds::CORRE : Peds::CONFORME, {pj.x, pj.y, pj.z}) : -1; i >= 0) vidaRua.reclamar(i, pedestres);
      if (mapa && d.carona >= 0 && d.de) { // quem ia ao lado desce pela porta dele e corre; se é por ela que o jogador entra, sai um passo atrás
        const Vector3 b = EnterExit::portaMotorista(phys, *d.de, -1), f = d.de->forward(phys), r = d.de->right(phys); const float tras = Vector3Distance(b, pj) < 1.2f ? 1.4f : 0.f;
        pedestres.expulsar(grafo, ter, b.x - f.x * tras, b.z - f.z * tras, -r.x * 1.5f, -r.z * 1.5f, std::atan2(-r.x, -r.z), d.carona, Peds::CORRE, {pj.x, pj.y, pj.z}); if (tras == 0.f) d.de->porta[1] = 1.f;
      }
      ee.soltarDono();
    }
    if (ee.estado == Estado::DIRIGINDO && !deServico(ee.carro->type)) ultimoCarro = ee.carro;

    Perfil::marca(Perfil::ENTRADA);
    // ---- comandos para o carro ou para o jogador, e física em passo fixo ----
    DriveInput drv{};
    if (ee.estado == Estado::DIRIGINDO) { drv.throttle = std::max(0.f, in.fwd); drv.brake = std::max(0.f, -in.fwd); drv.steer = in.side; drv.handbrake = in.handbrake ? 1.f : 0.f; }
    else drv.estacionado = true; // entrando ou saindo: freio travado (o pedal do freio, com o carro parado, é a ré: o carro andava para trás com a pessoa entrando)
    for (Vehicle *v : cars) v->drive(phys, v == ee.carro ? drv : DriveInput{0, 0, 0, 0, true}, dt);
    static bool agacha = false; static int soco = 0;
    static bool pulo = false; // guardado até o próximo passo de física
    FootInput foot{};
    { // água: o quanto ele está dentro dela, com o som de quem cai, anda no raso e dá braçadas
      const Vector3 p = player.position(); const bool seco = ee.estado != Estado::APE || !mapa || salas.ativa() || shopping.dentro; const float antes = player.agua;
      player.agua = seco ? 0.f : multidao.agua(multidao.aguaUd, p.x, p.y, p.z);
      if (player.agua > 0.6f && antes <= 0) Som::agua(1.f);
      if (player.agua > 0 && player.speed > 0.4f && (bracada += dt * (player.nadando() ? 0.6f + player.speed * 0.33f : player.speed * 0.75f)) > 1.f) { bracada = 0; Som::agua(player.nadando() ? 0.14f + 0.05f * player.speed : 0.12f); }
      if (player.nadando()) {
        in.run |= in.handbrake || (toque.on && toque.freio); in.pular = false;
        if (!dicaNado) { dicaNado = true; vivo.avisar(toque.on ? "Direcional: nadar · RÁPIDO: nadar mais depressa" : "Nadando · segure Shift para ir mais depressa", 4.f); }
        if (player.ofegante() != cansou) { cansou = !cansou; if (cansou) vivo.avisar("Cansou: nade devagar para recuperar o fôlego", 3.f); }
      }
    }
    if (ee.estado == Estado::APE && !tombo.ativo()) { // a pé: o comando é relativo à câmera
      const float cy = std::cos(yaw), sy = std::sin(yaw);
      foot.mx = -sy * in.fwd + cy * in.side; foot.mz = -cy * in.fwd - sy * in.side;
      const float l = std::sqrt(foot.mx * foot.mx + foot.mz * foot.mz); if (l > 1) { foot.mx /= l; foot.mz /= l; }
      foot.run = in.run; foot.deCostas = in.deCostas; if (in.pular) pulo = true;
      if (in.agachar) agacha = true;
      if (const int g = in.empurrar ? Player::EMPURRAO : in.chutar ? Player::CHUTE : in.golpe ? Player::SOCO : 0) { // vira para quem está mais perto antes de bater
        soco = g; const Vector3 p = player.position();
        if (const int a = pedestres.naMira(p.x, p.z, player.heading, 2.1f, -0.3f); a >= 0) player.heading = std::atan2(pedestres.x[std::size_t(a)] - p.x, pedestres.z[std::size_t(a)] - p.z);
      }
    }
    acc += dt;
    while (acc >= STEP) {
      if (ee.estado == Estado::APE && !tombo.ativo()) { foot.pular = pulo; foot.agachar = agacha; foot.golpe = soco; player.emSala = !salas.cidadeVive(); player.updateFoot(phys, foot, STEP); pulo = agacha = false; soco = 0; }
      for (Vehicle *v : cars) v->antesDoPasso(phys);
      if (mapa) { // o que vai ser atingido se solta a tempo: carro do trânsito sai da faixa, placa sai do chão
        Batedor bat[N_CARROS + 1 + Traffic::N]; int nb = 0;
        for (Vehicle *v : cars) if (const JPH::Vec3 q = phys.bodies().GetLinearVelocity(v->body); q.LengthSq() > 0.25f) { const Vector3 c = v->position(phys), f = v->forward(phys); const float l = std::hypot(f.x, f.z) + 1e-4f; const CarSpec &e = carSpec(v->type); bat[nb++] = {{c.x, c.z, f.x / l, f.z / l, e.halfW, e.halfL}, q.GetX(), q.GetZ(), v == ee.carro}; }
        const int nt = transito.batedores(phys, bat + nb, Traffic::N);
        if (nb + nt > 0) { transito.antesDoPasso(phys, bat, nb + nt, STEP); objetos.antesDoPasso(phys, *mapa, bat, nb + nt, STEP, bus); }
      }
      raspao.vigiado = ee.estado == Estado::DIRIGINDO && ee.carro ? ee.carro->body : JPH::BodyID();
      phys.step(STEP);
      acc -= STEP;
    }
    { // o que sobrou do quadro: desenha entre os dois últimos passos (nos testes, um passo por quadro: a pose exata)
      const float k = teste ? 1.f : acc / STEP;
      for (Vehicle *v : cars) v->suavizar(phys, k);
      if (ee.estado == Estado::APE && !tombo.ativo()) player.suavizar(k);
      tombo.update(player, corpos, multidao, dt);
    }

    Perfil::marca(Perfil::FISICA);
    // ---- mapa: pede/solta blocos em volta de quem está jogando (threads fazem o trabalho pesado) ----
    const Vector3 foco = ee.estado == Estado::DIRIGINDO && ee.carro ? ee.carro->position(phys) : player.position(); // o carro que está sendo dirigido (não só o primeiro)
    if (mapa) { mapa->update(foco.x, foco.z); if (salaCarregou) mapa->busy = true; } // o update zera a marca de carregamento: a sala montada (ou fechada) neste quadro também conta
    if (mapa) { // pedreira: escavação que chegou da thread, rocha que caiu e a primeira visita
      pedreira.update(phys, *mapa, foco.x, foco.z);
      Vector3 q; float vol = 0; if (pedreira.tirarQueda(q, vol)) { explosoes.rocha(q); objetos.lascar(phys, q, std::min(8, 2 + int(vol * 0.05f)), 3.f); const float d = Vector3Distance(q, foco); Som::batida(std::clamp(1.f - d / 60.f, 0.f, 1.f)); rig.bater(std::max(0.f, 10.f * (1.f - d / 30.f))); }
      const bool la = pedreira.viva() && pedreira.dentro(foco.x, foco.z); if (la && !naPedreira) vivo.avisar("Pedreira Pedra Bruta (lugar fictício): soco e chute cavam, E planta carga", 6.f); naPedreira = la;
    }
    if (!telasMapa.empty() && telasMapa.back()->parou()) telasMapa.pop_back();
    if (mapa && !atropelo.ligado) { /* nesse teste o carro anda por teletransporte: os postes o empurrariam de lado */ const Vector3 vj = ee.carro ? Vector3Scale(ee.carro->forward(phys), ee.carro->speed(phys) * 0.5f) : Vector3{}; objetos.update(phys, *mapa, sinais, grafo, dt, foco.x + vj.x, foco.z + vj.z, bus); if (ee.estado == Estado::APE && !tombo.ativo() && !salas.ativa()) objetos.encostar(phys, *mapa, player.position(), std::sin(player.heading) * player.speed, std::cos(player.heading) * player.speed, bus); }
    if (ee.carro) { // pancada e raspão do carro em uso: som, câmera, faíscas e o evento que o resto do jogo ouve
      const float dv = ee.carro->bateu(); Vector3 rp, rv; float rs = 0;
      if (dv > 0 && ee.estado == Estado::DIRIGINDO) { bus.push({Ev::Batida, dv, transito.bateuViatura > 0 ? 1.f : 0.f}); rig.bater(dv); velBatida = vAntesBatida; if (duasRodas(ee.carro->type) && dv > 11.f) voou = true; const Vector3 c = ee.carro->position(phys), f = ee.carro->forward(phys); faiscas.soltar(Vector3Add(c, Vector3Scale(f, ee.carro->dano[0] >= ee.carro->dano[1] ? 2.f : -2.f)), Vector3Negate(f), dv, std::min(24, int(dv * 2.f)), true); }
      const bool r = raspao.tirar(rp, rv, rs); raspando += ((r ? std::min(1.f, rs / 14.f) : 0.f) - raspando) * std::min(1.f, dt * 14.f);
      if (r) { faiscas.soltar(rp, Vector3Negate(rv), rs, 1 + int(rs * 0.15f), false); const Vector3 c = ee.carro->position(phys), l = ee.carro->right(phys); float &d = ee.carro->dano[(rp.x - c.x) * l.x + (rp.z - c.z) * l.z > 0 ? 2 : 3]; if (d < 0.35f) d += rs * 0.004f * dt; }
      if (const JPH::Vec3 q = phys.bodies().GetLinearVelocity(ee.carro->body); dv <= 0) vAntesBatida = {q.GetX(), 0, q.GetZ()};
      if (voou) { voou = false; ee.ejetar(phys, player, bus); const float lx = std::cos(player.heading) * 2.6f, lz = -std::sin(player.heading) * 2.6f; tombo.derrubar(player, corpos, multidao, {velBatida.x * 0.45f - lx, 3.2f, velBatida.z * 0.45f - lz}); } // moto acima de 40 km/h: o piloto passa por cima do guidão e cai para um lado; a moto, para o outro
    } else raspando = 0;
    { char b[200]; if (!teste || rotSob.ligado) if (saude.update(vida, b, sizeof b)) vivo.avisar(b, 7.f); }
    if (ee.estado == Estado::APE && !tombo.ativo() && !salas.ativa() && mapa) if (Vector3 fora; transito.prende(phys, player.position(), fora)) player.teleport(RVec3(fora.x, mapa->height(fora.x, fora.z) + 0.25f, fora.z)); // ficou dentro da lataria (o veículo passou por cima ou parou em cima dele): sai pelo lado livre
    if (ee.estado == Estado::APE && !tombo.ativo() && mapa) { // a pé: queda de alto e carro do trânsito que não conseguiu parar
      if (const float h = player.caiuDe(); h > 4.f) { vida -= std::min(90.f, (h - 4.f) * 10.f + 5.f) * Dificuldade::atual().dano; hosp.machucou(Hospital::QUEDA, h); Som::batida(0.35f); rig.bater(8.f); if (h > 5.f) tombo.derrubar(player, corpos, multidao, {std::sin(player.heading), -0.5f, std::cos(player.heading)}); }
      const Vector3 p = player.position();
      if (const int i = transito.atinge(p.x, p.z, 0.35f, 3.f); i >= 0 && !tombo.protegido() && std::fabs(transito.y[std::size_t(i)] - p.y) < 2.5f) { // a altura conta: as salas ficam embaixo da rua
        const auto k = std::size_t(i); const float v = transito.speed[k];
        Log::info("RJ: jogador atropelado a %.0f km/h (carro %d, %s%s%s)", double(v * 3.6f), i, transito.cop[k] ? "viatura " : "", transito.fuga[k] ? "em fuga " : "", transito.fis[k] == Traffic::SOLTO ? "solto pela batida" : "na faixa");
        vida -= std::clamp((v - 2.f) * 4.f, 4.f, 70.f) * Dificuldade::atual().dano; hosp.machucou(Hospital::ATROPELADO, v); Som::batida(std::min(1.f, v / 14.f)); rig.bater(v);
        tombo.derrubar(player, corpos, multidao, {std::sin(transito.yaw[k]) * v * 0.9f, std::min(3.5f, v * 0.25f), std::cos(transito.yaw[k]) * v * 0.9f});
        char b[200]; saude.atropelado(vida, b, sizeof b); vivo.avisar(b, 7.f);
      }
    }
    if (mapa && !salas.ativa()) { // quedas de aeronave e cemitério
      if (const float k = quedas.update(dt, foco, *mapa, explosoes); k > 0) rig.bater(k); cemiterio.update(dt, vivo, *mapa, lugaresIdx, quedas, cidade != nullptr);
      if (const int d = quedas.aoLado(foco.x, foco.z); d >= 0 && !quedas.ardendo() && ee.estado != Estado::VOANDO) { if (ruinaVista != d) { ruinaVista = d; char b[110]; std::snprintf(b, sizeof b, "Aqui havia um prédio. A queda do dia %d levou tudo.", d); vivo.avisar(b, 5.f); } } else if (d < 0) ruinaVista = -1;
    }
    if (!lembrouQueda) { lembrouQueda = true; if (const int k = quedas.total() - 1; k >= 0 && !cidade && quedas.queda(k).cidade == 0 && dia - quedas.queda(k).dia <= 3) jornal.anotar(Noticiario::QUEDA); } // jogo aberto: a queda recente continua no jornal
    if (dia != ultimoEnterro && hora >= Cemiterio::INICIO) { // o dia da despedida: notícia e recado
      ultimoEnterro = dia; int k = 0; for (int i = 0; i < quedas.mortos(); ++i) k += quedas.vitima(i).dia + 1 == dia;
      if (k && !cidade) { jornal.anotar(Noticiario::ENTERRO); char t[200]; std::snprintf(t, sizeof t, k > 1 ? "Hoje, das 9h às 13h, a cidade se despede das %d vítimas da queda. O cemitério está no GPS." : "Hoje, das 9h às 13h, a cidade se despede da vítima da queda. O cemitério está no GPS.", k); cel.receber("Jornal da Terra", t, dia, hora); }
    }
    if (mapa) { // tambores: o que pega fogo, o que estoura e quem sente
      float calor = 0; objetos.forEachFogo([&](int k, Vector3 q) { explosoes.fogo(k, q); calor = std::max(calor, 1.f - Vector3Distance(q, foco) / 22.f); }); Som::fogo(calor);
      const Detonacao::Mundo md{phys, *mapa, ter, objetos, transito, pedestres, policia, pets, percepcao, explosoes, faiscas, procurado, bus, cars.data(), int(cars.size())};
      if (temOnda) { temOnda = false; detonacao.explodir(md, ondaQueda, false, {foco.x, foco.y + 1.f, foco.z}); }
      Vector3 onde; bool culpa; for (int n = 0; n < 3 && objetos.tirarEstouro(phys, onde, culpa); ++n) {
        const Vector3 peito{foco.x, foco.y + (ee.estado == Estado::APE ? 1.f : 0.f), foco.z}; const bool obra = pedreira.viva() && pedreira.dentro(onde.x, onde.z); /* carga na pedreira não é crime */ if (obra) { pedreira.cavar({onde.x, onde.y - 0.6f, onde.z}, pedreira.ajuste.carga); explosoes.rocha(onde); objetos.lascar(phys, onde, 10, 8.f); }
        const int antes = detonacao.derrubados; const float s = detonacao.explodir(md, onde, culpa && !obra, peito); if (obra && culpa && detonacao.derrubados > antes) procurado.add(1); /* ferir um trabalhador é */ const float d = Vector3Distance(onde, peito); rig.bater(std::max(0.f, 20.f * (1.f - d / 60.f)));
        if (s <= 0 || salas.ativa() || hosp.ocupado()) continue;
        vida -= Dificuldade::atual().dano * detonacao.ajuste.danoJogador * s * (ee.estado == Estado::DIRIGINDO ? 0.35f : s); hosp.machucou(Hospital::EXPLOSAO, 26.f * s);
        if (ee.estado == Estado::APE && !tombo.ativo() && s > 0.25f) { const float v = 8.f * s / std::max(0.5f, d); tombo.derrubar(player, corpos, multidao, {(peito.x - onde.x) * v, 2.f + 3.f * s, (peito.z - onde.z) * v}); }
      }
    }
    explosoes.update(dt);
    Som::raspao(raspando); faiscas.update(dt); pneus.update(dt);
    if (ee.carro && ee.estado == Estado::DIRIGINDO) for (unsigned r = 0; r < ee.carro->nRodas(); ++r) { // freada e derrapagem: marca, fumaça e som
      Vector3 pr, vr; float desliza = 0;
      if (ee.carro->deslize(phys, r, pr, vr, desliza)) pneus.roda(int(r), pr, desliza, vr, !mapa || RoadGraph::leito(grafo.elevacao(pr.x, pr.z)), clima.chuva(), dt); else pneus.solta(int(r));
    } else pneus.soltaTodas();
    if (const int na = clima.molhado() > 0.3f && !salas.ativa() ? efeitos.nivel(Efeitos::AGUA) : 0; na && mapa) { // água levantada pelos pneus: o carro em uso e, no Alto e no Ultra, o trânsito perto
      if (ee.carro && ee.estado == Estado::DIRIGINDO) for (unsigned r = 0; r < ee.carro->nRodas(); ++r) { Vector3 pr, vr; float d = 0; if (ee.carro->deslize(phys, r, pr, vr, d)) pneus.agua(pr, vr, clima.molhado(), na > 1 ? 1.f : 0.6f, dt); }
      if (qualidade >= 2) for (int i = 0, n = 0; i < Traffic::N && n < 2 * na + 1; ++i) if (const auto k = std::size_t(i); transito.act[k] && std::fabs(transito.speed[k]) > 4.f && std::hypot(transito.x[k] - cam.position.x, transito.z[k] - cam.position.z) < 38.f) {
        ++n; const CarSpec &e = carSpec(transito.type[k]); const float sx = std::sin(transito.yaw[k]), cz = std::cos(transito.yaw[k]), v = transito.speed[k];
        for (const float l : {-e.wheelX, e.wheelX}) { const float x = transito.x[k] - sx * e.wheelZ + cz * l, z = transito.z[k] - cz * e.wheelZ - sx * l; pneus.agua({x, alturaAsfalto(&piso, x, z), z}, {sx * v, 0, cz * v}, clima.molhado(), 0.8f, dt); }
      }
    }
    if (ee.estado == Estado::DIRIGINDO && !duasRodas(ee.carro->type) && ee.carro->dano[0] > 0.65f) { // frente muito batida: sai vapor do capô
      const CarSpec &e = carSpec(ee.carro->type); const Vector3 f = ee.carro->forward(phys), c = ee.carro->position(phys); const float v = ee.carro->speed(phys);
      pneus.capo({c.x + f.x * e.halfL * 0.75f, c.y + e.belt, c.z + f.z * e.halfL * 0.75f}, Vector3Scale(f, v), (ee.carro->dano[0] - 0.65f) / 0.35f, dt);
    }
    pneus.fimDasRodas(dt); Som::pneu(pneus.canto);
    // malha viária refeita só quando um bloco entrou/saiu (quadro de carregamento)
    if (mapa && mapa->version != grafoVer) { const Perfil::Medida med(Perfil::OP_GRAFO); grafoVer = mapa->version; mapa->roadLists(listas); grafo.build(listas); sinais.refazer(grafo, +[](void *u, float x, float z) { return static_cast<Streamer *>(u)->height(x, z); }, mapa.get()); mapa->busy = true; }
    if (pedestres.nav && !(semDesenho && mapa && mapa->chegando()) && calcadas.update(grafo, foco.x, foco.z, mapa.get()) && mapa) mapa->busy = true;
    Perfil::marca(Perfil::MAPA);
    {
      const Vector3 camF = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
      bool dirigindo = ee.estado == Estado::DIRIGINDO; // muda no meio do quadro se a polícia ou a ambulância tira o jogador do carro
      const Vector3 naPorta = salas.vao.f.p(0, 0.4f, salas.vao.y0), focoReal = foco; const bool naSalaAqui = salas.noLugar() && salas.ativa();
      const Vector3 cp = naSalaAqui ? naPorta : dirigindo ? ee.carro->position(phys) : player.position(), foco = naSalaAqui ? naPorta : focoReal; // de dentro da sala, para a rua ele está na porta: nada de lá esbarra nele através da parede
      const float cv = atropelo.ligado ? atropelo.v : dirigindo ? ee.carro->speed(phys) : -1.f; const bool naCarona = ee.estado == Estado::CARONA; const float vCarona = naCarona && carona.carro() >= 0 ? transito.speed[std::size_t(carona.carro())] : 0.f; constexpr float LONGE = 1e7f; // de passageiro, ele não esbarra em ninguém
      const bool fora = salas.cidadeVive(); // dentro de um ambiente embaixo da cidade ela espera; numa sala no lugar real, segue viva
      if (mapa && fora) {
        acontecimentos.update(noticias, phys, transito, grafo, ter, foco.x, foco.z, dt);
        if (cars.size() > N_CARROS) { Vehicle &v = *cars[N_CARROS]; const Vector3 p = v.position(phys); if (&v != ee.carro) v.medirPiso(alturaAsfalto, &piso); v.assentar(dt); v.resgatar(phys, mapa->height(p.x, p.z)); carroNaAgua(v, dt, mapa->height(p.x, p.z), foco); }
        for (int k = 0; k < N_CARROS; ++k) { // os carros do jogador assentam no asfalto desenhado
          static int vez = 0;
          if (carros[k].fora) continue;
          if (k == 0) { vez = (vez + 1) % N_CARROS; carros[vez].medirPiso(alturaAsfalto, &piso); if (ee.carro) ee.carro->medirPiso(alturaAsfalto, &piso); } // e o que está em uso, em todo quadro
          { const Vector3 p = carros[k].position(phys); float gy; const bool garagem = shopping.naGaragem(p, &gy); /* embaixo do shopping o chão é outro */ if (garagem && (&carros[k] == ee.carro || k == vez)) carros[k].medirPiso([](void *g, float x, float z) { float y = 0; const Vector3 q{x, -1e6f, z}; static_cast<CentroCompras *>(g)->naGaragem(q, &y); return y; }, &shopping);
          carros[k].assentar(dt); carros[k].resgatar(phys, garagem ? gy : mapa->height(p.x, p.z)); if (!garagem) carroNaAgua(carros[k], dt, mapa->height(p.x, p.z), foco); }
        }
        // movimento da cidade pela hora: cheio no começo e no fim do expediente, quase vazio de madrugada
        const float mov = hora < 5.f ? 0.25f : hora < 7.f ? 0.25f + (hora - 5.f) * 0.375f : hora < 20.f ? 1.f : hora < 23.f ? 1.f - (hora - 20.f) * 0.2f : 0.35f;
        if (regioes.update(dt, cp.x, cp.z, lugaresIdx, cidade != nullptr || medida.ligado)) { const Regioes::Regiao *aqui = regioes.aqui(); transito.frotaAqui = aqui ? aqui->frota.data() : nullptr; if (aqui) tiposRua.aqui = aqui->tipos; else tiposRua.aqui.fill(1.f); } // cada região com seus carros e sua gente
        transito.limite = std::max(4, int(float(limTransito) * mov * regioes.carros)); pedestres.limite = std::max(4, int(float(limPedestres) * mov * regioes.gente * (1.f - 0.25f * clima.chuva()) * (temCaso ? 0.5f + 0.005f * moradores.jogo.confianca : 1.f)));
        if (medida.ligado) pedestres.limite = medida.gente;
        sinais.quadro(simT);
        transito.gente = &pedestres;
        static Caixa2D estacionados[N_CARROS + 1 + Objetos::N]; int nEst = 0; // carros do jogador largados na rua e objetos caídos: motoristas e pedestres desviam
        for (const Vehicle *v : cars) if (!(dirigindo && v == ee.carro)) { const Vector3 c = v->position(phys); if (std::hypot(c.x - foco.x, c.z - foco.z) > 200.f) continue; const Vector3 f = v->forward(phys); const float l = std::hypot(f.x, f.z) + 1e-4f; const CarSpec &e = carSpec(v->type); estacionados[nEst++] = {c.x, c.z, f.x / l, f.z / l, e.halfW, e.halfL}; }
        transito.nPesados = pedestres.nPesados = nEst; objetos.forEachCaido([&](float x, float z, float r) { estacionados[nEst++] = {x, z, 0, 1, r, r}; });
        if (pedreira.viva()) { const Cava &c = pedreira.onde(); peoes.chao(pedreira.topos(), pedreira.versao(), c.x - Cava::MEIO, c.z - Cava::MEIO); peoes.limparCoisas(); objetos.forEachCaido([&](float x, float z, float r) { if (peoes.cobre(x, z)) peoes.coisa(x, z, r); }); pedreira.forEachPedra([&](float x, float z, float r) { peoes.coisa(x, z, r); }); peoes.update(dt); objetos.forEachFogo([&](int, Vector3 q) { pedestres.perigo(q, 14.f); }); }
        else peoes.esquecer();
        transito.obst = pedestres.obst = estacionados; transito.nObst = pedestres.nObst = nEst;
        transito.update(phys, grafo, ter, procurado, bus, dt, foco.x, foco.z, naCarona ? vCarona : cv, camF, simT);
        if (carona.etapa != Carona::NADA && !trans.ativa()) { // corrida por aplicativo
          const Vector3 pj = player.position(); Carona::Quadro q{pj.x, pj.z, camF.x, camF.z, hora, clima.chuva(), ee.estado == Estado::APE && !salas.ativa() && !shopping.dentro, eCarona, procurado.level > 0};
          switch (carona.update(dt, q, phys, transito, grafo, ter)) {
          case Carona::ENTROU: ee.estado = Estado::CARONA; player.visible = false; player.speed = 0; transito.passageiro = player.tipoModelo(); break;
          case Carona::CHEGOU: { sairDaCarona(); const float v = carona.encerrar(transito, true); pagar(v); Som::dinheiro(false); rotuloCel(TextFormat("Você chegou: %s · %s", carona.destino, Hud::reais(v))); salvarJogo(); break; }
          case Carona::DESCEU: { sairDaCarona(); const float v = carona.encerrar(transito, false); pagar(v); Som::dinheiro(false); rotuloCel(TextFormat("Você desceu antes · %s", Hud::reais(v))); salvarJogo(); break; }
          case Carona::ADIANTAR: trans.iniciar(Transicao::CORRIDA, "UM TEMPO DEPOIS", 0.7f, 1.4f); break;
          default: break;
          }
          if (ee.estado == Estado::CARONA && carona.carro() >= 0) { const auto i = std::size_t(carona.carro()); player.teleport(RVec3(transito.x[i], transito.y[i], transito.z[i])); player.heading = transito.yaw[i]; player.speed = 0; }
        }
        if (const char *s = carona.tirarFala()) { std::snprintf(dialogo, sizeof dialogo, "%s", s); dialogoT = 7; }
        if (dirigindo) { const CarSpec &cs = carSpec(ee.carro->type); pedestres.carroL = cs.halfL; pedestres.carroW = cs.halfW; }
        pedestres.hora = hora; pedestres.olho = cam.position; pedestres.update(grafo, ter, procurado, bus, dt, foco.x, foco.z, naCarona ? LONGE : cp.x, naCarona ? LONGE : cp.z, cv, camF);
        if ((tSirene -= dt) <= 0) { // sirene ligada mais perto do jogador: quem está na rua olha
          tSirene = 5.f; int b = -1; float bd = 90.f;
          for (int i = 0; i < Traffic::N; ++i) if (const auto q = std::size_t(i); transito.act[q] && ((transito.cop[q] && transito.alerta) || transito.type[q] == CarType::AMBULANCIA)) if (const float d = std::hypot(transito.x[q] - foco.x, transito.z[q] - foco.z); d < bd) { bd = d; b = i; }
          if (b >= 0) { const auto q = std::size_t(b); percepcao.emitir(Est::SIRENE, {transito.x[q], transito.y[q], transito.z[q]}); }
        }
        percepcao.update(dt, pedestres, phys); vidaRua.perseguido = policia.vendo();
        if (temCaso) {
          moradores.hospX = socorro.hospX; moradores.hospZ = socorro.hospZ;
          moradores.update(dt, hora, grafo, *mapa, pedestres, &voz, vidaRua.baloes, cp.x, cp.z, domPose.x, domPose.z);
          if (roteiroCaso.ligado) {
            roteiroCaso.quadro(dt, moradores, caderno, pedestres);
            if (caderno.entrada(moradores, {-1, -1}, false, 0, false, false) == Caderno::NENHUMA && roteiroCaso.quer) player.teleport(RVec3(roteiroCaso.levar.x, mapa->height(roteiroCaso.levar.x, roteiroCaso.levar.z) + 0.4f, roteiroCaso.levar.z));
          }
          if (moradores.temRecado) { moradores.temRecado = false; std::snprintf(toast, sizeof toast, "%s", moradores.recado); toastT = 6.f; }
        }
        if (lojas.ligado) lojas.quadro(dt, pedestres, phys, *mapa);
        if (socorro.hospX > 1e8f && iHosp >= 0) { float hx, hz; if (lugaresIdx.get(iHosp, hx, hz)) { socorro.hospX = hx; socorro.hospZ = hz; } } // a ambulância volta para o hospital do Guia
        socorro.update(dt, pedestres, transito, phys, grafo, ter, vidaRua, bus, foco, camF);
        jogPol = {cp.x, dirigindo ? cp.y : player.position().y, cp.z, dirigindo ? std::atan2(ee.carro->forward(phys).x, ee.carro->forward(phys).z) : player.heading, dirigindo ? std::fabs(cv) : player.speed, !dirigindo, interiores.dentroDe() != nullptr || salas.ativa() || naCarona || ee.estado == Estado::VOANDO, dirigindo ? ee.carro : nullptr, camF, cam.position};
        if (!trans.ativa() && !naSalaAqui /* a polícia espera do lado de fora */) policia.update(dt, procurado, jogPol, transito, pedestres, phys, grafo, ter, vidaRua, bus);
      }
      // ---- fim da perseguição: advertência, prisão (delegacia, multa) ou fuga ----
      { static bool rendido = false; if (rendido && !policia.rendido() && !trans.ativa() && !tombo.ativo()) player.clipeForcado = -1; rendido = policia.rendido(); } // desistiu de se render: levanta
      if (const float d = policia.tirarDano(); d > 0) { vida -= d * Dificuldade::atual().dano; hosp.machucou(Hospital::TIRO, 1.f); rig.bater(5.f); }
      if (const Policia::Fim f = policia.tirarFim(); f == Policia::DESISTIU) bus.push({Ev::PoliciaPerdeu});
      else if (f == Policia::ADVERTIDO) { pagar(float(policia.multa())); bus.push({Ev::Advertido, float(policia.multa())}); }
      else if (f != Policia::NENHUM) {
        if (teste && !rotPol.ligado && !rotPri.ligado) { const float falta = pagar(float(policia.multa())); bus.push({Ev::Preso, float(policia.multa()), falta}); policia.encerrar(procurado, transito, phys); player.clipeForcado = -1; } // outros testes: sem viagem
        else if (pena.grave(procurado.level)) { pena.prender(f == Policia::RENDEU); trans.iniciar(Transicao::PRISAO, f == Policia::RENDEU ? "VOCÊ SE ENTREGOU" : "PRESO", 1.1f, 3.2f); Som::algema(); }
        else { trans.iniciar(Transicao::DELEGACIA, f == Policia::RENDEU ? "VOCÊ SE ENTREGOU" : "PRESO", 1.1f, 2.6f); Som::algema(); }
      }
      if (aero.trocaNoAr && mapa) { // voo contínuo: dentro das nuvens, o mundo vira o da outra cidade sem tela preta
        const int d0 = dia; aero.trocaNoAr = false; mudarDeCidade(); aero.chegouNoAr(trans.x, trans.z, vivo); if (temMissoes && dia != d0) missoes.diasPassaram(bus); mapa->busy = true;
      }
      if (faltaCarros && !trans.ativa() && mapa && aero.etapaRota == Aeroporto::R_NADA && (!cidade || (ee.estado == Estado::APE && mapa->ready(player.position().x, player.position().z)))) { trazerCarros(); mapa->busy = true; } // chegou voando: os carros aparecem perto de onde ele desceu
      if (const Vector3 aqui = dirigindo ? cp : player.position(); trans.update(dtReal, trans.posto)) { // tela preta: hora de trocar de lugar
       if (trans.motivo != Transicao::PORTA && trans.motivo != Transicao::CORRIDA && carona.etapa != Carona::NADA) { sairDaCarona(); carona.cancelar(transito); }
       if (trans.motivo == Transicao::CORRIDA) { // a viagem adiantada: o tempo passa e ele aparece na calçada do destino
        const float x = carona.destX, z = carona.destZ, km = std::hypot(x - aqui.x, z - aqui.z) * 0.0013f; sairDaCarona(); const float v = carona.encerrar(transito, true); pagar(v); Som::dinheiro(false);
        if ((hora += km / 28.f) >= 24.f) { hora -= 24.f; ++dia; if (temMissoes) missoes.diasPassaram(bus); }
        trans.x = x; trans.z = z; trans.tipo = -2; std::snprintf(trans.texto, sizeof trans.texto, "Chegando: %s\nCorrida: %s", carona.destino, Hud::reais(v)); relogioSalvo.ja();
       } else if (trans.motivo == Transicao::PORTA) { // entrar num ambiente fechado ou sair dele
        if (portaAlvo >= 0) entrarNaSala(portas.p[std::size_t(portaAlvo)].tipo, portas.p[std::size_t(portaAlvo)].x, portas.p[std::size_t(portaAlvo)].y, portas.p[std::size_t(portaAlvo)].z, portas.p[std::size_t(portaAlvo)].yaw);
        else if (portaAlvo == -2) shopping.chegar(vivo);
        else sairDaSala();
        trans.posto = true;
       } else if (trans.motivo == Transicao::VIAGEM) {
        const int d0 = dia; if (aero.telaPreta(vivo, mundoAero) && ee.estado == Estado::VOANDO) multidao.chao = +[](void *u, float x, float z) { return static_cast<Streamer *>(u)->height(x, z); }; if (aero.trocouDeCidade) { aero.trocouDeCidade = false; mudarDeCidade(); } if (temMissoes && dia != d0) missoes.diasPassaram(bus); if (mapa) mapa->busy = true;
       } else if (trans.motivo == Transicao::SONO) {
        amb.acordar(vivo); if (temMissoes) missoes.diasPassaram(bus); trans.posto = true;
       } else if (trans.motivo == Transicao::HOSPITAL) {
        if (dirigindo) { ee.ejetar(phys, player, bus); dirigindo = false; }
        tombo.cancelar(player, corpos); culto.desmontou(vivo); salas.fechar(phys); esperaPorta = 0; policia.encerrar(procurado, transito, phys); player.clipeForcado = -1;
        trans.tipo = interiores.catalogo().id("hospital"); trans.x = aqui.x; trans.z = aqui.z; if (!mapa || !lugaresIdx.publico(trans.tipo, trans.x, trans.z)) trans.tipo = -1;
        std::snprintf(trans.texto, sizeof trans.texto, "%s\nA ambulância levou você para o hospital.", hosp.motivo());
       } else if (trans.motivo == Transicao::DELEGACIA || trans.motivo == Transicao::PRISAO) {
        const bool cadeia = trans.motivo == Transicao::PRISAO; if (dirigindo) { ee.ejetar(phys, player, bus); dirigindo = false; }
        tombo.cancelar(player, corpos); if (cadeia) { culto.desmontou(vivo); salas.fechar(phys); esperaPorta = 0; } policia.encerrar(procurado, transito, phys); player.clipeForcado = -1;
        const float falta = pagar(float(policia.multa())); bus.push({Ev::Preso, float(policia.multa()), falta});
        if ((hora += 3.f) >= 24.f) { hora -= 24.f; ++dia; }
        trans.tipo = interiores.catalogo().id("delegacia"); trans.x = aqui.x; trans.z = aqui.z; if (!mapa || !lugaresIdx.publico(trans.tipo, trans.x, trans.z)) trans.tipo = -1;
        std::snprintf(trans.texto, sizeof trans.texto, "Levado para a delegacia · 3 horas depois\nMulta: %s%s\n%s", Hud::reais(float(policia.multa())), falta > 0 ? " (o que faltou virou dívida)" : "", "Ficha feita, conselho dado. Desta vez você vai para casa.");
        if (cadeia) std::snprintf(trans.texto, sizeof trans.texto, "Crime gravíssimo: da delegacia para a penitenciária\nMulta: %s%s\nPena: %d dias", Hud::reais(float(policia.multa())), falta > 0 ? " (o que faltou virou dívida)" : "", pena.dias);
        relogioSalvo.ja();
       }
      }
      if (trans.fase == Transicao::ESPERA && !trans.posto && trans.motivo != Transicao::PORTA && trans.motivo != Transicao::SONO) { // segura o jogador até o bloco de lá existir; dentro do prédio, se ele abre
        const bool pronto = !mapa || mapa->ready(trans.x, trans.z); const InteriorInfo *la = nullptr;
        if (pronto && mapa && trans.tipo >= 0) { float bd = 130.f; mapa->forEachInterior([&](const InteriorInfo &q) { if (const float d = std::hypot(q.cx - trans.x, q.cz - trans.z); q.tipo == trans.tipo && d < bd) { bd = d; la = &q; } }); }
        Vector3 rp{trans.x, 0, trans.z}; float rh = 0; if (pronto && mapa && !la && trans.tipo != -1) { float cx, cz, cr; if (trans.tipo == -2 && grafo.naCalcada(trans.x, trans.z, 250.f, cx, cz, cr)) rp = {cx, 0, cz}; else mapa->nearestRoad(trans.x, trans.z, rp, rh); }
        const float lx = la ? la->acX : rp.x, lz = la ? la->acZ : rp.z; player.teleport(RVec3(lx, la ? la->chaoY + 0.15f : (mapa ? mapa->height(lx, lz) : 0.f) + (pronto ? 0.4f : 3.f), lz)); player.speed = 0;
        if (la) player.heading = std::atan2(la->atX - la->acX, la->atZ - la->acZ);
        bool chegou = pronto;
        if (pronto && trans.motivo == Transicao::HOSPITAL && mapa) { // a porta do hospital na rua: a sala fica atrás dela. Espera as calçadas do bloco novo
          esperaPorta += dtReal; chegou = esperaPorta > 0.4f && (socorroRua.procurar(trans.x, trans.z, 4, *mapa, grafo, phys, portas) || socorroRua.desistiu());
        }
        if (pronto && trans.motivo == Transicao::PRISAO && mapa) {
          esperaPorta += dtReal; chegou = esperaPorta > 0.4f && (prisaoRua.procurar(trans.x + PredioRua::AFASTA, trans.z, 4, *mapa, grafo, phys, portas) || prisaoRua.desistiu());
        }
        if (chegou && trans.motivo == Transicao::PRISAO) { // na cela, com a porta trancada
          if (prisaoRua.achou()) { montarNoLugar(3); salas.porDentro(); player.speed = 0; player.piso = 0; }
          else { const Vector3 r = player.position(); entrarNaSala(Planta::PRISAO, r.x, mapa ? mapa->height(r.x, r.z) : 0.f, r.z, 0); }
          if (const Planta::Posto *l = salas.lugar(Papel::JOGADOR)) { player.teleport(RVec3(l->x, l->y + 0.05f, l->z)); player.heading = l->yaw; rig.yaw = l->yaw + 0.5f; rig.pitch = 0.2f; }
          pena.chegou(); char txt[300], b[96];
          std::snprintf(txt, sizeof txt, "O crime foi gravíssimo e a pena é de %d dias. Escolha a sua defesa.\nO advogado consegue uma pena menor; o que faltar em dinheiro vira dívida. A defensoria pública é de graça.", pena.dias);
          painel.abrir(P_PRISAO, "Penitenciária", txt, false);
          std::snprintf(b, sizeof b, "Contratar advogado (%d dia%s) · %s", pena.diasCom(true), pena.diasCom(true) > 1 ? "s" : "", Hud::reais(pena.aj.advogado)); painel.botao(1, b);
          std::snprintf(b, sizeof b, "Defensoria pública (%d dia%s) · grátis", pena.diasCom(false), pena.diasCom(false) > 1 ? "s" : ""); painel.botao(2, b);
          if (!teste && !toque.on) EnableCursor();
        }
        if (chegou && trans.motivo == Transicao::HOSPITAL) { // acorda na cama
          if (socorroRua.achou()) { montarNoLugar(1); salas.porDentro(); player.speed = 0; player.piso = 0; }
          else { const Vector3 r = player.position(); entrarNaSala(Planta::HOSPITAL, r.x, mapa ? mapa->height(r.x, r.z) : 0.f, r.z, 0); } // sem calçada por perto: a sala fica embaixo, com botão para sair
          if (const Planta::Posto *l = salas.lugar(Papel::JOGADOR)) { player.teleport(RVec3(l->x + std::sin(l->yaw) * 1.92f, l->y + 0.02f, l->z + std::cos(l->yaw) * 1.92f)); player.heading = l->yaw; rig.yaw = l->yaw + 0.6f; rig.pitch = 0.42f; }
          player.clipeForcado = Multidao::DEITAR; player.faseForcada = 0.999f; hosp.acordou();
          char txt[300];
          if (hosp.grave) std::snprintf(txt, sizeof txt, "%s. O caso é sério: os médicos recomendam %d dia(s) de internação.\nFicando, você sai com a vida cheia. Saindo agora, com 60%%. O que faltar em dinheiro vira dívida.", hosp.motivo(), hosp.dias);
          else std::snprintf(txt, sizeof txt, "%s. Foi só um susto: curativo feito e alta na hora.", hosp.motivo());
          painel.abrir(P_HOSPITAL, "Você acordou no hospital", txt, false); char b[72];
          if (hosp.grave) { std::snprintf(b, sizeof b, "Ficar internado (%d dia%s) · %s", hosp.dias, hosp.dias > 1 ? "s" : "", Hud::reais(hosp.contaFicar())); painel.botao(1, b); std::snprintf(b, sizeof b, "Pagar e sair agora · %s", Hud::reais(hosp.contaSair())); painel.botao(2, b); }
          else { std::snprintf(b, sizeof b, "Levantar · conta de %s", Hud::reais(hosp.aj.contaLeve)); painel.botao(1, b); }
          if (!teste && !toque.on) EnableCursor();
        }
        trans.posto = chegou;
        if (pronto && trans.motivo == Transicao::VIAGEM) { player.heading = rig.yaw + PI; aero.clareou(); if (faltaCarros) trazerCarros(); mapa->busy = true; }
      }
      // NPCs com nome nos lugares por perto (nascer monta textos: quadro de troca)
      if (mapa && npcs.update(dt, foco.x, foco.z, *mapa, grafo, ter)) mapa->busy = true;
      if (const int g = player.golpeou(); g && fora) { pets.susto(foco.x, foco.z, 7.f); if (policia.golpear(foco.x, foco.z, player.heading, g, procurado, bus)) { Som::golpe(0.7f); rig.bater(3.f); } else if (pedestres.golpear(foco.x, foco.z, player.heading, g, ter, procurado, bus) >= 0) { Som::golpe(g == Player::CHUTE ? 0.9f : g == Player::EMPURRAO ? 0.35f : 0.65f); rig.bater(g == Player::CHUTE ? 5.f : 2.5f); } else if (mapa && objetos.golpear(phys, *mapa, player.position(), player.heading, g, bus)) { Som::batida(0.18f); rig.bater(2.f); } else if (Vector3 q; pedreira.golpear(phys, player.position(), player.heading, g == Player::SOCO && foot.agachar ? int(Player::CHUTE) : g, q) /* abaixado, cava para baixo: no toque só há BATER */) { Som::batida(0.3f); rig.bater(3.f); objetos.lascar(phys, {q.x, q.y + 0.2f, q.z}, 3, 2.6f); faiscas.soltar(q, {-std::sin(player.heading), 0.5f, -std::cos(player.heading)}, 3.f, 4, false); } }
      if (const float d = pedestres.tirarDano(); d > 0 && ee.estado == Estado::APE && !tombo.ativo()) { vida -= d * Dificuldade::atual().dano; hosp.machucou(Hospital::BRIGA, d); Som::golpe(0.8f); rig.bater(4.f); }
      if (mapa && fora) {
        const float yj = dirigindo ? std::atan2(ee.carro->forward(phys).x, ee.carro->forward(phys).z) : player.heading;
        vidaRua.update(dt, pedestres, mapa.get(), grafo, procurado, hora, cp.x, cp.z, yj, dirigindo || naCarona, dirigindo ? std::fabs(cv) : naCarona ? vCarona : player.speed, dirigindo && !teste && (IsKeyDown(KEY_H) || pad.buzina || toque.buzina));
        if (vidaRua.derrubou >= 0) { pedestres.atropelarAPe(vidaRua.derrubou, ter, cp.x, cp.z, std::sin(player.heading) * player.speed, std::cos(player.heading) * player.speed); vidaRua.derrubou = -1; player.frearNoTranco(0.3f); }
        else if (vidaRua.esbarroes != esbarroesAntes) player.frearNoTranco(0.55f);
        esbarroesAntes = vidaRua.esbarroes;
        const float alvoPiso = dirigindo || interiores.dentroDe() || shopping.dentro || salas.ativa() ? 0.f : grafo.elevacaoRodas(ter, cp.x, cp.z);
        player.piso += (alvoPiso - player.piso) * std::min(1.f, dt * 12.f);
      }
      if (mapa && fora) { // serra: mata em volta (som, bichos), neblina de manhã no alto e o aviso da área protegida
        const bool dentro = mapa->naMata(foco.x, foco.z); const float alt = mapa->height(foco.x, foco.z) + mapa->altitudeOrigem();
        naMata += ((dentro ? 1.f : 0.f) - naMata) * std::min(1.f, dt * 0.8f);
        const float cedo = hora < 5.f || hora > 10.f ? 0.f : hora < 6.f ? hora - 5.f : hora < 8.f ? 1.f : (10.f - hora) * 0.5f;
        neblina += (cedo * std::clamp((alt - 830.f) / 170.f, 0.f, 1.f) - neblina) * std::min(1.f, dt * 0.5f);
        { CarroPerto cp2; if (ee.carro) { const Vector3 c = ee.carro->position(phys), f = ee.carro->forward(phys); const CarSpec &s = carSpec(ee.carro->type); cp2 = {c.x, c.z, std::atan2(f.x, f.z), dirigindo ? cv : ee.carro->speed(phys), s.halfL, s.halfW, true}; }
          if (briga.carro.existe) cp2 = briga.carro;
          pets.update(dt, foco.x, foco.z, player.speed, !dirigindo, camF, grafo, ter, transito, cp2); }
        if (carinhoT > 0 && (carinhoT -= dt) <= 0 && ee.estado == Estado::APE && !tombo.ativo()) player.clipeForcado = -1; // levanta depois do carinho
        bichos.update(dt, foco.x, foco.z, dirigindo ? std::fabs(cv) : player.speed, dirigindo, hora < 6.f || hora > 18.5f, *mapa);
        if (dentro && alt > 860.f && !avisouSerra) { avisouSerra = true; std::snprintf(toast, sizeof toast, "Serra do Japi, área protegida: fique na trilha, não leve nada e não dê comida aos bichos"); toastT = 9.f; }
      }
      if (mapa) { interiores.hora = hora; interiores.update(dt, foco.x, foco.z, *mapa); parques.update(dt, foco.x, foco.z, hora, *mapa); emporioVivo.update(dt, hora, foco); float lgx = 0, lgz = 0; const bool temLago = !cidade && lugarDoGuia("parque-cidade", lgx, lgz); lagoVivo.update(dt, hora, clima.chuva(), foco, temLago, lgx, lgz, *mapa, ter, phys);
        const Vector3 vr = dirigindo && ee.carro ? Vector3Scale(ee.carro->forward(phys), cv) : Vector3{}; vidaRoca.update(dt, hora, clima.chuva(), foco, vr.x, vr.z, dirigindo, *mapa, phys); }
      // táxi
      const bool noTaxi = dirigindo && ee.carro->type == CarType::TAXI;
      if (teclaT && !dirigindo) vivo.avisar(salas.ativa() || shopping.dentro || interiores.dentroDe() || (dom.pronto() && domPose.noPredio(cp.x, cp.z)) ? "Aqui dentro não passa táxi. Vá para a rua e entre num táxi (carro com placa no teto) para trabalhar de taxista." : "Entre num táxi (carro com placa no teto) e aperte T para trabalhar de taxista. Para ir de carona, use o celular.", 5.f);
      else if (teclaT) { if (!taxi.on && noTaxi) trab.parar(); taxi.toggle(noTaxi, bus); }
      if (mapa) dinheiro += taxi.update(dt, noTaxi, cp.x, cp.z, cv < 0 ? 0 : cv, procurado.level, grafo, ter, lugaresIdx, guia, bus);
      if (mapa && trab.atual >= 0) { // trabalhos do celular
        if (hosp.ocupado() || pena.ocupado()) trab.parar("O trabalho foi cancelado");
        Trabalhos::Quadro q; q.x = cp.x; q.z = cp.z; q.vel = dirigindo ? cv : player.speed; q.aPe = ee.estado == Estado::APE; q.dirigindo = dirigindo; q.procurado = procurado.level;
        if (dirigindo) { q.carro = ee.carro->type; q.carroPos = ee.carro->position(phys); q.frente = ee.carro->forward(phys); }
        const float ganho = trab.update(dt, q, grafo, ter, *mapa, lugaresIdx, guia, bus); if (ganho > 0) { dinheiro += std::round(ganho * evolui.pagamento()); evolui.usou(Evolucao::RESPEITO, 1.5f); salvarJogo(); }
      }
      guardarServico(false);
      if (const char *s = trab.tirarAviso()) rotuloCel(s, 6.f);
      // missões: contexto → motor (Lua só nas transições) → comandos de volta
      if (temMissoes && !hosp.ocupado() && !pena.ocupado()) {
        MissionCtx mc; mc.px = cp.x; mc.pz = cp.z; mc.dirigindo = dirigindo; mc.tipoCarro = dirigindo ? int(ee.carro->type) : -1;
        mc.vel = dirigindo ? std::fabs(cv) : player.speed; mc.procurado = procurado.level; mc.corridasTaxi = taxi.corridas; mc.tecla = tecla; mc.dinheiro = dinheiro;
        mc.e = eQuadro && ee.estado == Estado::APE; mc.voando = ee.estado == Estado::VOANDO; mc.altura = mc.voando ? aero.voo.altura : 0.f; mc.carro = dirigindo ? ee.carro : nullptr; mc.visto = policia.vendo();
        aero.emprestado = missoes.emprestaAviao();
        { const float cl = std::hypot(camF.x, camF.z) + 1e-4f; mc.fx = camF.x / cl; mc.fz = camF.z / cl; } frota.preencher(mc, transito);
        if (trazido) { const Vector3 v = trazido->position(phys); mc.trazido = true; mc.trazX = v.x; mc.trazZ = v.z; }
        MissionCmd cmd;
        missoes.update(mc, cmd, dt, bus);
        elenco.update(dt, missoes, cp, dirigindo ? std::atan2(ee.carro->forward(phys).x, ee.carro->forward(phys).z) : player.heading, dirigindo, mc.vel, phys, alturaPiso, &piso);
        if (missoes.cena()) { player.heading = elenco.rumoDoJogador(cp, player.heading); player.speed = 0; }
        if (cmd.setProcurado >= 0) { procurado = Wanted{}; procurado.impor(cmd.setProcurado); }
        dinheiro += cmd.dinheiro;
        if (cmd.gesto) { balcao = cmd.gesto; balcaoT = cmd.gesto == 1 ? 1.7f : 3.6f; float lx, lz; domPose.local(cmd.gestoX - cp.x + domPose.x, cmd.gestoZ - cp.z + domPose.z, lx, lz); balcaoRumo = domPose.h + (balcao == 1 ? PI : lx > -0.95f ? PI * 0.5f : -PI * 0.5f); /* quem está do outro lado do caixa vira para o lado de lá */ } // de frente para o balcão do pão ou para a esteira do caixa
        balcaoT = std::max(0.f, balcaoT - dt); player.estica = ee.puxando();
        if (balcaoT > 0 && ee.estado == Estado::APE && !tombo.ativo()) { player.speed = 0; player.heading += std::remainder(balcaoRumo - player.heading, 2 * PI) * std::min(1.f, dt * 9.f); player.estica = balcao == 1 ? 1.f - balcaoT / 1.7f : std::clamp((2.4f - balcaoT) / 1.6f, -1.f, 1.f); if (player.estica < 0 || player.estica >= 1) player.estica = -1; }
        if (cmd.aviso) { std::snprintf(toast, sizeof toast, "%s · %s", cmd.aviso, Hud::reais(-cmd.dinheiro)); toastT = 4; }
        if (cmd.removerTodos) trazido = nullptr;
        if (cmd.traz >= 0) trazido = estacionarPerto(CarType(cmd.traz), cp);
        { const Vector3 f = dirigindo ? ee.carro->forward(phys) : camF; frota.aplicar(cmd, phys, transito, grafo, ter, dt, cp.x, cp.z, f.x, f.z); }
        if (missoes.mudou) { missoes.mudou = false; if (mapa) mapa->busy = true;
          if (testeMissoes) std::printf("[%6.1f s] missao %d/%d etapa %d (tipo %d): %s\n", simT, missoes.missao() + 1, missoes.total(), missoes.etapa(), missoes.tipoEtapa(), missoes.objetivo()), std::fflush(stdout); }
      }
      // Guia: chegou perto de um lugar pela 1ª vez → curiosidade
      if (mapa && int(simT * 2) != int((simT - dt) * 2)) // 2×/s
        for (int i = 0; i < int(guia.lugares.size()) && i < 64; ++i) {
          float lx, lz;
          if (visitado[std::size_t(i)] || !lugaresIdx.get(i, lx, lz) || std::hypot(lx - cp.x, lz - cp.z) > 45.f) continue;
          visitado[std::size_t(i)] = true; ++nVisitados;
          cardLugar = i; cardT = 9.f; bus.push({Ev::LugarVisitado, float(i)});
          if (gpsLugar == i) gpsLugar = -1;
        }
    }

    { // notícias reais: a thread publicou lista nova? (cópia sem alocar)
      int novas = 0;
      if (noticias.sincronizar(novas)) {
        Log::info("RJ: noticias reais: %d na cidade (%d novas)", noticias.n, novas);
        for (int i = 0; i < noticias.n; ++i) Log::info("RJ: noticia %s | %s | %s", noticias.eventos[std::size_t(i)].rotulo, noticias.eventos[std::size_t(i)].localExato ? noticias.eventos[std::size_t(i)].lugar : "local aproximado", noticias.eventos[std::size_t(i)].titulo);
        if (novas > 0 && noticias.n > 0) {
          const Live::EventoReal &e = noticias.eventos[0];
          std::snprintf(toast, sizeof toast, "Acontecendo agora na cidade: %s", e.rotulo); // sem a manchete: nada de pessoas reais na tela
          toastT = 7;
        }
        if (std::getenv("ATJ_NOTICIA_AQUI")) // teste visual: traz as cenas para perto do jogador (anel de 25 m)
          for (int i = 0; i < noticias.n; ++i) { const float a = float(i) * 0.785f; noticias.eventos[std::size_t(i)].x = foco.x + std::cos(a) * 25.f; noticias.eventos[std::size_t(i)].z = foco.z + std::sin(a) * 25.f; noticias.eventos[std::size_t(i)].tipo = Live::TipoEvento(i % int(Live::TipoEvento::N)); }
        nPtsNoticias = CenaReal::pontos(noticias, ptsNoticias, Live::MAX_EVENTOS);
        acontecimentos.reiniciar(phys, transito); // lista nova: o que estiver perto acorda de novo
      }
    }
    if (mapa && !salas.ativa() && (portasT -= dt) <= 0) { // onde ficam as portas dos ambientes fechados, perto do jogador
      if (cidade) if (const char *b = cidade->bairro(foco.x, foco.z); b && b != bairroAntes && simT > 2.f && toastT <= 0) { std::snprintf(toast, sizeof toast, bairroAntes ? "%s" : "Bem-vindo a %s", bairroAntes ? b : cidade->receita().nome.c_str()); toastT = 4.f; bairroAntes = b; }
      if (float ax, az; !cidade && aeroNoMapa(ax, az)) { if (aero.achou()) { const auto &q = aero.onde(); const float s1 = std::sin(q.yaw), c1 = std::cos(q.yaw); ax += s1 * 3.f - c1 * 5.f; az += c1 * 3.f + s1 * 5.f; } missoes.definirPonto("aeroporto", ax, az); } // ao lado da porta do terminal
      portasT = 1.f; if (!cidade) { if (!amb.centro.tem) amb.centro.tem = lugarDoGuia(economia.casaCentro.perto.c_str(), amb.centro.x, amb.centro.z), amb.centro.x += amb.centro.tem ? economia.casaCentro.afastado : 0.f; amb.centro.livre = rotCasas.liberaCentro || comercio.liberado(economia.casaCentro.missao); }
      imoveis.hoje = dia; if (const Imoveis::Imovel *q = imoveis.venceu()) { char t[180]; std::snprintf(t, sizeof t, "O aluguel da casa na %s venceu. Passe lá para pagar mais %d dias.", q->rua.c_str(), imoveis.diasAluguel); cel.receber("Imobiliária", t, dia, hora); vivo.avisar("O aluguel venceu: veja as mensagens do celular", 5.f); }
      if (!cidade) imoveis.procurar(foco.x, foco.z, lugaresIdx, *mapa, grafo, phys, portas);
      amb.procurar(foco.x, foco.z, *mapa, grafo, phys, portas); culto.achar(foco.x, foco.z, amb.ancoraX(), amb.ancoraZ(), lugaresIdx, *mapa, grafo, phys, portas); aero.achar(foco.x, foco.z, amb.ancoraX(), amb.ancoraZ(), lugaresIdx, *mapa, grafo, phys, portas); socorroRua.achar(foco.x, foco.z, interiores.catalogo().id("hospital"), lugaresIdx, *mapa, grafo, phys, portas, salas.noLugar() && salas.porta == PredioRua::HOSPITAL);
      prisaoRua.achar(foco.x, foco.z, interiores.catalogo().id("delegacia"), lugaresIdx, *mapa, grafo, phys, portas, salas.noLugar() && salas.porta == PredioRua::PRISAO);
    }
    Perfil::marca(Perfil::IA);
    if (vida <= 0 && teste && !rotHosp.ligado && !rotAero.ligado) vida = 60.f; // os outros testes não viajam para o hospital
    if (vida <= 0 && !hosp.ocupado() && !trans.ativa()) { // caiu: câmera lenta, tela escura e a cama do hospital
      vida = 0; hosp.cair(); painel.fechar(); Som::batida(0.4f); Log::info("RJ: jogador caiu: %s, %d dia(s)", hosp.motivo(), hosp.dias);
      if (ee.estado == Estado::APE && !tombo.ativo()) tombo.derrubar(player, corpos, multidao, {-std::sin(player.heading) * 1.2f, 0.4f, -std::cos(player.heading) * 1.2f});
    }
    if (hosp.ocupado() && hosp.estado != Hospital::INTERNADO) vida = std::max(vida, 0.f);
    if (hosp.update(dtReal)) trans.iniciar(Transicao::HOSPITAL, "HOSPITAL", 1.2f, 2.4f);
    { const Vector3 q = player.position(); const bool ape = ee.estado == Estado::APE; // as pessoas de cada lugar reparam no jogador
      if (!(temMissoes && missoes.cena()) && !hosp.ocupado()) convivio.update(dt, interiores, salas, salas.baloes, {q.x, q.y, q.z, player.speed, vida, fome.nivel, hora, procurado.level, ape});
      if (convivio.tirarDenuncia()) { procurado.impor(std::max(procurado.level, 1)); procurado.ux = q.x; procurado.uz = q.z; vivo.avisar("Chamaram a polícia!", 5.f); } }
    salas.update(dt, player.position().x, player.position().z); { static int tossiu = 0; if (salas.tosses != tossiu) { tossiu = salas.tosses; Som::tosse(); } }
    if (static const bool demo = teste && std::getenv("ATJ_REACAO"); demo) { static int n = 0; if (n == 0 && simT > 2.f) { n = 1; dinheiro += 50.f; vida -= 25.f; } } // captura do HUD: um ganho e uma pancada
    if (const float d = reacao.update(dt, dinheiro, vida); d != 0) Som::dinheiro(d > 0);
    // ---- eventos → HUD (o HUD não conhece a máquina de estados) ----
    bus.drain([&](const Event &e) {
      jornal.evento(e);
      if (temMissoes) { MissionCmd c2; missoes.onEvent(e, c2); }
      if (const int q = int(e.b); (e.type == Ev::Atropelou || e.type == Ev::Golpe) && q >= 0 && q < Peds::N) percepcao.emitir(e.type == Ev::Golpe ? Est::AGRESSAO : Est::ATROPELO, {pedestres.x[std::size_t(q)], pedestres.y[std::size_t(q)], pedestres.z[std::size_t(q)]}, q, true);
      else if (e.type == Ev::AtropeloRua && q >= 0 && q < Peds::N) percepcao.emitir(Est::ATROPELO, {pedestres.x[std::size_t(q)], pedestres.y[std::size_t(q)], pedestres.z[std::size_t(q)]}, q); // não foi o jogador
      else if (e.type == Ev::Batida) percepcao.emitir(Est::BATIDA, foco, -1, true);
      if (e.type == Ev::Batida || e.type == Ev::Atropelou || e.type == Ev::AtropeloRua || e.type == Ev::Tropecou || e.type == Ev::Golpe) vidaRua.evento(e, pedestres, foco.x, foco.z);
      if (e.type == Ev::Batida || e.type == Ev::Atropelou || e.type == Ev::Golpe) pets.susto(player.position().x, player.position().z, 12.f);
      socorro.evento(e, pedestres);
      if (temCaso) { moradores.evento(e); if (e.type == Ev::Atropelou) moradores.viramAtropelo(foco.x, foco.z); }
      if (e.type == Ev::Batida) ++batidas.batidas;
      if (e.type == Ev::Batida) { taxi.batida(); if (ee.estado == Estado::DIRIGINDO) { trab.batida(e.a); evolui.bateu(); } vida -= std::clamp((e.a - 5.f) * 2.2f, 0.f, 45.f) * Dificuldade::atual().dano; hosp.machucou(Hospital::BATIDA, e.a); } // batida forte machuca
      switch (e.type) {
      case Ev::Golpe: case Ev::Derrubou: case Ev::AtropeloRua: return;
      case Ev::Quebrou: if (e.a > 0.5f) Som::batida(std::clamp(e.a / 28.f, 0.12f, 0.6f)); return;
      case Ev::Explosao: return;
      case Ev::Despedacou: Som::batida(std::clamp(e.a / 20.f, 0.25f, 0.55f)); return;
      case Ev::MissaoOk: {
        std::snprintf(toast, sizeof toast, "MISSÃO CONCLUÍDA! + %s", Hud::reais(e.b));
        if (aero.missaoLibera() == missoes.id(int(e.a))) aero.liberado |= 1; // o avião da escola passa a ser dele
        economia.aplicarEscolhas([](void *u, const char *id) { return static_cast<Missions *>(u)->decisao(id); }, &missoes);
        relogioSalvo.ja(); evolui.usou(Evolucao::RESPEITO, 3.f);
        Som::batida(0.2f);
        break;
      }
      case Ev::MissaoFalhou: Som::dinheiro(false); std::snprintf(toast, sizeof toast, "%s", missoes.objetivo()); break;
      case Ev::Coletou: std::snprintf(toast, sizeof toast, missoes.emprestaAviao() ? "Foto %d de %d" : "Pegou %d de %d", int(e.a), int(e.b)); Som::batida(0.08f); break;
      case Ev::Chegou: case Ev::MissaoInicio: case Ev::MissaoEtapa: return; // sem aviso (o objetivo já mudou)
      case Ev::CorridaOk: std::snprintf(toast, sizeof toast, "Corrida de táxi: %s%s", Hud::reais(e.a), e.b > 0 ? " (com gorjeta)" : ""); break;
      case Ev::LugarVisitado: case Ev::Tropecou: return;
      case Ev::SocorroChegou: std::snprintf(toast, sizeof toast, "A ambulância chegou"); break;
      case Ev::EntrouNoCarro: { const bool comDedos = toque.on || Plataforma::celular(); /* quem joga no toque não tem teclado */ naMoto = ee.carro && duasRodas(ee.carro->type); naBici = ee.carro && pedalada(ee.carro->type); std::snprintf(toast, sizeof toast, ee.carro && pedalada(ee.carro->type) ? (comDedos ? "Subiu na bicicleta (o joystick pedala, freia e vira)" : "Subiu na bicicleta (W pedala, S freia, H toca a campainha)") : ee.carro && ee.carro->type == CarType::CAMINHAO ? "Entrou no caminhão: pesado, demora para frear" : ee.carro && ee.carro->type == CarType::TRATOR ? "Subiu no trator: devagar e forte" : ee.carro && duasRodas(ee.carro->type) ? (comDedos ? "Subiu na moto (o joystick acelera, freia e vira)" : "Subiu na moto (W acelera, S freia, Espaço freio de trás)") : comDedos ? "Entrou no carro (o joystick acelera, dá ré e vira)" : "Entrou no carro (W acelera, S freia/ré, Espaço freio de mão)"); entrou = true; break; }
      case Ev::SaiuDoCarro: std::snprintf(toast, sizeof toast, e.a > 0 ? (naBici ? "Você caiu da bicicleta!" : "Você voou da moto!") : naBici ? "Desceu da bicicleta" : naMoto ? "Desceu da moto" : "Saiu do veículo"); saiu = true; break;
      case Ev::EntradaRecusada: std::snprintf(toast, sizeof toast, "Carro andando rápido demais para entrar (%.0f km/h)", e.a * 3.6f); break;
      case Ev::SaidaBloqueada: std::snprintf(toast, sizeof toast, e.a < 0 ? "Sem espaço para sair dos dois lados" : naMoto ? "Pare a moto para descer" : "Pare o carro para sair"); break;
      case Ev::Batida: Som::batida(std::fmin(1.f, e.a / 15.f)); std::snprintf(toast, sizeof toast, e.b > 0 ? "Bateu na viatura! Procurado +1" : "Batida a %.0f km/h", e.a * 3.6f); break;
      case Ev::Atropelou: std::snprintf(toast, sizeof toast, "%s", e.a < pedestres.ajuste.arremessa ? "Você derrubou uma pessoa! A polícia foi chamada" : "Atropelamento! Chamaram a polícia e a ambulância"); break;
      case Ev::Internado: std::snprintf(toast, sizeof toast, "A ambulância levou a vítima para o hospital"); break;
      case Ev::Preso: std::snprintf(toast, sizeof toast, e.b > 0 ? "Multa de %s · ficou devendo %s" : "Multa de %s paga. Está liberado", Hud::reais(float(e.a)), Hud::reais(float(e.b))); break;
      case Ev::Advertido: std::snprintf(toast, sizeof toast, "Advertência e multa de %s. Pode ir", Hud::reais(e.a)); break;
      case Ev::PoliciaPerdeu: std::snprintf(toast, sizeof toast, "A polícia desistiu da busca"); break;
      default: break;
      }
      toastT = 3;
    });
    toastT -= dt; cardT -= dt;
    if (!teste && relogioSalvo.hora(dt)) salvarJogo();
    if (depurar && IsKeyPressed(KEY_F3)) debugHud = !debugHud;
    if (depurar && IsKeyPressed(KEY_F6)) depura.ligado = !depura.ligado;

    // ---- câmera em terceira pessoa (core/CameraRig, porte do CameraRig.js) ----
    {
      const bool dirigindo = ee.estado == Estado::DIRIGINDO, deCarona = ee.estado == Estado::CARONA && carona.carro() >= 0;
      const Vector3 alvo = dirigindo ? ee.carro->position(phys) : player.position();
      const float vCarro = dirigindo ? std::fabs(ee.carro->speed(phys)) : deCarona ? transito.speed[std::size_t(carona.carro())] : 0.f;
      if (dirigindo) {
        maxSpeed = std::max(maxSpeed, vCarro * 3.6f);
        maxDist = std::max(maxDist, Vector3Distance(alvo, carStart));
      }
      rig.dentro = dirigindo && rig.modo == CameraRig::DENTRO;
      rig.meu = dirigindo ? ee.carro->body : JPH::BodyID();
      rig.porte = dirigindo && duasRodas(ee.carro->type) ? 0.68f : dirigindo && ee.carro->type == CarType::ONIBUS ? 1.75f : dirigindo && ee.carro->type == CarType::CAMINHAO ? 1.5f : dirigindo && ee.carro->type == CarType::TRATOR ? 1.2f : 1.f;
      if (rig.dentro) { if (in.lookYaw != 0 || in.lookPitch != 0) rig.ocioso = 0; rig.updateDentro(dt, ee.carro->banco(phys), vCarro); }
      else rig.update(dt, dirigindo || deCarona, alvo, dirigindo ? ee.carro->forward(phys) : deCarona ? Vector3{std::sin(player.heading), 0, std::cos(player.heading)} : Vector3{0, 0, 1}, vCarro, in.lookYaw != 0 || in.lookPitch != 0, phys,
                 usaMapa && !salas.ativa() && !shopping.naGaragem(alvo) ? +[](const void *m, float x, float z) { return static_cast<const Streamer *>(m)->height(x, z); } : nullptr, mapa.get());
      if (efeitosReduzidos) rig.tremor = std::min(rig.tremor, 0.04f);
      rig.sacudir(dt);
      if (aero.voo.ativo) { static float oy = 0, op = 0; const float volta = std::exp(-dt * (in.lookYaw != 0 || in.lookPitch != 0 ? 0.f : 1.2f)); oy = std::clamp((oy + in.lookYaw) * volta, -2.6f, 2.6f); op = std::clamp((op + in.lookPitch) * volta, -0.3f, 0.7f); aero.voo.camera(cam, dt, oy, op); } // aeronave: câmera própria, que volta sozinha
    }
    const bool naCena = aero.voo.auto_ || (temMissoes && elenco.camera(missoes, rig, phys, player.position(), alturaPiso, &piso)); // conversa da história: câmera de cinema
    // teste no mapa: duas fotos antes do roteiro (vista do alto e a fila de carros)
    bool fotoAlto = false, fotoCarros = false, fotoNoticiaAgora = false;
    if (testeMapa && !semDesenho && !shotAlto && simT > 0.4f) { fotoAlto = true; cam.target = {roadPos.x, roadPos.y, roadPos.z}; cam.position = {roadPos.x + 170, roadPos.y + 130, roadPos.z + 170}; }
    else if (testeMapa && !semDesenho && !shotCarros && simT > 0.8f) {
      fotoCarros = true;
      const Vector3 mid{roadPos.x - fx * 15, roadPos.y + 0.6f, roadPos.z - fz * 15};
      cam.target = mid; cam.position = {mid.x + rx * 9 + fx * 9, mid.y + 3.5f, mid.z + rz * 9 + fz * 9};
    }
    // teste: foto de cada notícia acontecendo (ATJ_FOTO_NOTICIAS=segundos): câmera do alto olhando para a cena
    static int fotoNoticia = -1; static float fotoNoticiaT = 0;
    if (testeMapa && std::getenv("ATJ_FOTO_NOTICIAS") && simT >= float(std::atof(std::getenv("ATJ_FOTO_NOTICIAS"))) && fotoNoticia < Live::MAX_EVENTOS && simT >= fotoNoticiaT) {
      fotoNoticiaT = simT + 0.6f;
      do { ++fotoNoticia; } while (fotoNoticia < Live::MAX_EVENTOS && !acontecimentos.ativo(fotoNoticia));
      if (fotoNoticia < Live::MAX_EVENTOS) {
        const Live::EventoReal &ev = noticias.eventos[std::size_t(fotoNoticia)];
        const int c0 = acontecimentos.carro(fotoNoticia, 0);
        Vector3 alvoF{ev.x, mapa ? mapa->height(ev.x, ev.z) : 0.f, ev.z};
        if (ev.tipo == Live::TipoEvento::Roubo && c0 >= 0 && transito.act[std::size_t(c0)]) alvoF = {transito.x[std::size_t(c0)], transito.y[std::size_t(c0)], transito.z[std::size_t(c0)]};
        cam.target = alvoF; cam.position = {alvoF.x + 11.f, alvoF.y + 24.f, alvoF.z + 11.f}; // do alto (acima dos telhados)
        fotoNoticiaAgora = true;
      }
    }
    if (testeMapa && mapa) { // teste: ATJ_LEVAR=x,z (ou o id de um lugar do Guia, ex.: ponte-torta) leva o jogador a pé para outro lugar do mapa e espera o bloco chegar
      static const char *lv = std::getenv("ATJ_LEVAR"); static float lx = 0, lz = 0; static bool levou = false;
      if (lv && !levou && simT > 0.3f && (std::sscanf(lv, "%f,%f", &lx, &lz) == 2 || lugarDoGuia(lv, lx, lz))) { player.teleport(RVec3(lx, mapa->height(lx, lz) + (mapa->ready(lx, lz) ? 0.4f : 3.f), lz)); levou = mapa->ready(lx, lz); }
    }
    // teste: pessoas da rua (ATJ_FOTO_PESSOAS=segundos) — câmera ao nível da rua olhando o pedestre mais perto
    // teste: prédios exploráveis (ATJ_FOTO_INTERIORES=segundos) — para até 4 tipos diferentes: fachada e lado de dentro
    static int fotoInt = 0; static float fotoIntT = 0; bool fotoIntAgora = false;
    if (testeMapa && mapa && std::getenv("ATJ_FOTO_INTERIORES") && simT >= float(std::atof(std::getenv("ATJ_FOTO_INTERIORES"))) && fotoInt < 8 && simT >= fotoIntT) {
      const InteriorInfo *esc[4]{}; int ne = 0;
      if (fotoInt == 0) mapa->forEachInterior([&](const InteriorInfo &in) { TraceLog(LOG_INFO, "RJ: interior: %s (%s) a %.0f m", in.nome.c_str(), interiores.catalogo().tipos[std::size_t(in.tipo)].id.c_str(), double(std::hypot(in.cx - foco.x, in.cz - foco.z))); });
      static const char *so = std::getenv("ATJ_SO_TIPO"); // só este tipo de lugar
      if (so) mapa->forEachInterior([&](const InteriorInfo &in) { if (interiores.catalogo().tipos[std::size_t(in.tipo)].id == so && (ne == 0 || std::hypot(in.cx - player.position().x, in.cz - player.position().z) < std::hypot(esc[0]->cx - player.position().x, esc[0]->cz - player.position().z))) { esc[0] = &in; ne = 1; } });
      else for (const char *qual : {"farmacia", "padaria", "lanchonete", "mercado", "banco", "bar", "restaurante", "loja"}) // um de cada tipo
        mapa->forEachInterior([&](const InteriorInfo &in) {
          if (ne >= 4 || interiores.catalogo().tipos[std::size_t(in.tipo)].id != qual) return;
          for (int k = 0; k < ne; ++k) if (esc[k]->tipo == in.tipo) return;
          esc[ne++] = &in;
        });
      fotoIntT = simT + 1.5f;
      if (fotoInt / 2 < (so && ne ? 2 : ne)) { // um tipo só: fachada, frente, esquerda e direita
        const InteriorInfo &in = *esc[so ? 0 : fotoInt / 2];
        const float nx = in.nx, nz = in.nz;
        if (fotoInt % 2 == 0) { cam.position = {in.portaX - nx * 9.f + nz * 2.5f, in.chaoY + 3.6f, in.portaZ - nz * 9.f - nx * 2.5f}; cam.target = {in.portaX, in.chaoY + 2.f, in.portaZ}; }
        else { cam.position = {in.portaX + nx * 0.7f, in.chaoY + 2.3f, in.portaZ + nz * 0.7f}; cam.target = {in.portaX + nx * 7.f, in.chaoY + 0.9f, in.portaZ + nz * 7.f}; }
        if (so && fotoInt >= 2) { const float g = fotoInt == 2 ? 1.f : -1.f; cam.position = {in.portaX + nx * 0.7f, in.chaoY + 2.3f, in.portaZ + nz * 0.7f}; cam.target = {in.portaX + nx * 3.5f + nz * 5.f * g, in.chaoY + 0.9f, in.portaZ + nz * 3.5f - nx * 5.f * g}; }
        interiores.update(0.f, in.portaX + nx * 2.f, in.portaZ + nz * 2.f, *mapa); // gente dentro deste prédio
        fotoIntAgora = true;
      } else fotoInt = 8;
    }
    // teste: parque vivo (ATJ_FOTO_PARQUE=segundos) — vista da praça e da pista do parque mais perto
    static int fotoPq = 0; static float fotoPqT = 0; bool fotoPqAgora = false;
    if (testeMapa && mapa && std::getenv("ATJ_FOTO_PARQUE") && simT >= float(std::atof(std::getenv("ATJ_FOTO_PARQUE"))) && fotoPq < 3 && simT >= fotoPqT) {
      const ParqueInfo *pq = nullptr; float bd = 1e9f;
      mapa->forEachParque([&](const ParqueInfo &p) {
        if (fotoPq == 0) TraceLog(LOG_INFO, "RJ: parque: '%s'%s a %.0f m, pista %.0f m, %d bancos", p.nome.c_str(), p.especial ? " (especial)" : "", double(std::hypot(p.cx - foco.x, p.cz - foco.z)), double(p.acum[p.nPista]), p.nBancos);
        const float d = std::hypot(p.cx - foco.x, p.cz - foco.z) - (p.especial ? 1e6f : 0.f); // o especial primeiro
        if (d < bd) { bd = d; pq = &p; }
      });
      fotoPqT = simT + 1.5f;
      if (pq) {
        const float hy = mapa->height(pq->pracaX, pq->pracaZ);
        if (fotoPq == 0) { cam.target = {pq->pracaX, hy + 2.f, pq->pracaZ}; cam.position = {pq->pracaX + 22.f, hy + 12.f, pq->pracaZ + 22.f}; }
        else { float yw; const Vector2 a = pq->naPista(fotoPq == 1 ? 10.f : pq->acum[pq->nPista] * 0.5f, yw);
               cam.position = {a.x - std::sin(yw) * 7.f + std::cos(yw) * 3.f, mapa->height(a.x, a.y) + 2.6f, a.y - std::cos(yw) * 7.f - std::sin(yw) * 3.f};
               cam.target = {a.x + std::sin(yw) * 8.f, mapa->height(a.x, a.y) + 1.f, a.y + std::cos(yw) * 8.f}; }
        parques.update(0.f, pq->pracaX, pq->pracaZ, 15.5f, *mapa);
        fotoPqAgora = true;
      } else fotoPq = 3;
    }
    static int fotoPessoa = 0; static float fotoPessoaT = 0; bool fotoPessoaAgora = false;
    if (testeMapa && std::getenv("ATJ_FOTO_PESSOAS") && simT >= float(std::atof(std::getenv("ATJ_FOTO_PESSOAS"))) && fotoPessoa < 3 && simT >= fotoPessoaT) {
      int melhor = -1; float dm = 1e9f;
      for (int i = 0; i < Peds::N; ++i) {
        if (!pedestres.act[std::size_t(i)] || pedestres.state[std::size_t(i)] == Peds::CAIDO) continue; // quem está andando
        const float dx = pedestres.x[std::size_t(i)] - foco.x, dz = pedestres.z[std::size_t(i)] - foco.z, d = dx * dx + dz * dz + float((i * 37 + fotoPessoa * 101) % 13) - (vidaRua.baloes.falando(i) ? 1e6f : 0.f); // de preferência quem está falando
        if (d < dm) { dm = d; melhor = i; }
      }
      fotoPessoaT = simT + 2.f;
      int carroNovo = -1; // a 3ª foto mostra um SUV ou furgão do trânsito, se houver
      for (int i = 0; i < Traffic::N && fotoPessoa == 2; ++i)
        if (transito.act[std::size_t(i)] && !transito.cop[std::size_t(i)] && int(transito.type[std::size_t(i)]) >= int(CarType::SUV)) { carroNovo = i; break; }
      if (carroNovo >= 0) {
        const std::size_t i = std::size_t(carroNovo);
        const float yw = transito.yaw[i] + 0.9f;
        cam.target = {transito.x[i], transito.y[i] + 0.6f, transito.z[i]};
        cam.position = {transito.x[i] + std::sin(yw) * 8.f, transito.y[i] + 3.f, transito.z[i] + std::cos(yw) * 8.f};
        fotoPessoaAgora = true;
      } else if (melhor >= 0) {
        const std::size_t i = std::size_t(melhor);
        const float yw = pedestres.yaw[i] + 0.6f;
        cam.target = {pedestres.x[i], pedestres.y[i] + 1.0f, pedestres.z[i]};
        cam.position = {pedestres.x[i] + std::sin(yw) * 9.f, pedestres.y[i] + 3.2f, pedestres.z[i] + std::cos(yw) * 9.f}; // aberto: mostra a calçada e quem está em volta
        fotoPessoaAgora = true;
      }
    }
    if (fotoLugarAgora) { // mesmo enquadramento das capturas do jogo JS: de cima, a ~45°
      const float h = mapa->height(fotoLX, fotoLZ);
      if (fotoFase == 0) { cam.target = {fotoLX, h + 6, fotoLZ}; cam.position = {fotoLX + 55, h + 60, fotoLZ + 55}; }
      else { // ao nível da rua: da rua mais perto, olhando para o lugar
        Vector3 rp; float rh;
        if (!mapa->nearestRoad(fotoLX + 20, fotoLZ + 20, rp, rh)) rp = {fotoLX + 20, h, fotoLZ + 20};
        cam.position = {rp.x, mapa->height(rp.x, rp.z) + 2.2f, rp.z}; cam.target = {fotoLX, h + 5, fotoLZ};
      }
    }
    // teste: perseguição — câmera do alto mostrando a viatura mais perto e o jogador
    bool fotoPolicia = false; static int fotoAviao = 0;
    if (testeMapa && !semDesenho && tPerseg > 0 && !shotPolicia && transito.police() > 0 && transito.nearestPolice(foco.x, foco.z) < 45.f) {
      int k = -1; float bd = 1e9f;
      for (int i = 0; i < Traffic::N; ++i) if (transito.act[i] && transito.cop[i]) { const float d = std::hypot(transito.x[i] - foco.x, transito.z[i] - foco.z); if (d < bd) { bd = d; k = i; } }
      if (k >= 0) {
        fotoPolicia = true;
        const Vector3 mid{(transito.x[k] + foco.x) * 0.5f, transito.y[k], (transito.z[k] + foco.z) * 0.5f};
        cam.target = mid; cam.position = {mid.x + 14, mid.y + 11, mid.z + 14};
      }
    }
    if (testeMissoes && temMissoes && missoes.aviao().ha) if (const char *e = std::getenv("ATJ_OLHO"); e && std::strcmp(e, "aviao") == 0) { // teste: de perto, o avião em fuga
      const auto &a = missoes.aviao(); const float ay = alturaPiso(&piso, a.x, a.z) + a.alto;
      cam.target = {a.x, ay + 1.5f, a.z}; cam.position = {a.x + std::sin(a.yaw + 0.7f) * 24.f, std::max(ay + 5.f, alturaPiso(&piso, a.x + std::sin(a.yaw + 0.7f) * 24.f, a.z + std::cos(a.yaw + 0.7f) * 24.f) + 2.f), a.z + std::cos(a.yaw + 0.7f) * 24.f};
      static int feitas = 0; static float desde = simT; const int quer = a.noChao ? 2 : 1; if (feitas < quer && (a.noChao || simT > desde + 3.f) && std::hypot(a.x - foco.x, a.z - foco.z) < 1500.f) { feitas = quer; fotoAviao = quer; }
    }
    { // teste: câmera parada em ATJ_OLHO=x,z,altura,giro,inclinação (metros e graus) — comparar o mesmo lugar antes e depois
      static float v[5]; static int nv = -1;
      if (nv < 0) { const char *e = teste ? std::getenv("ATJ_OLHO") : nullptr; nv = e ? std::sscanf(e, "%f,%f,%f,%f,%f", v, v + 1, v + 2, v + 3, v + 4) : 0;
        if (float gx, gz; e && *e == '@') { if (!lugarDoGuia(e + 1, gx, gz)) nv = -1; else if (nv = std::sscanf(std::strchr(e, ',') ? std::strchr(e, ',') + 1 : "0,0,2,0,0", "%f,%f,%f,%f,%f", v, v + 1, v + 2, v + 3, v + 4); nv == 5) { v[0] += gx; v[1] += gz; } } // "@ponte-torta,dx,dz,altura,giro,inclinação": em volta de um lugar do Guia
        Vector3 rp; float rh; // "r" no fim: vai para a rua mais perto, com o giro contado a partir dela
        if (nv == 5 && e[std::strlen(e) - 1] == 'r' && mapa && mapa->nearestRoad(v[0], v[1], rp, rh)) { v[0] = rp.x; v[1] = rp.z; v[3] += rh * RAD2DEG; } }
      if (nv == 0 && simT > 1.f) if (const char *e = teste ? std::getenv("ATJ_OLHO") : nullptr; e && std::strcmp(e, "ponto") == 0 && mapa) { // o ponto de ônibus mais perto, visto da rua
        float bd = 1e9f; nv = -2;
        mapa->forEachPontoOnibus([&](const PontoOnibus &q) { const float d = std::hypot(q.x - foco.x, q.z - foco.z); if (d < bd) { bd = d; v[0] = q.x + std::sin(q.yaw) * 5.5f + std::cos(q.yaw) * 2.5f; v[1] = q.z + std::cos(q.yaw) * 5.5f - std::sin(q.yaw) * 2.5f; v[2] = 1.8f; v[3] = q.yaw * RAD2DEG + 180.f + 22.f; v[4] = -5.f; nv = 5; } });
        if (nv == 5) { Log::info("RJ: ponto de onibus a %.0f m", double(bd)); for (int k = 0; k < 90; ++k) vidaRua.update(0.05f, pedestres, mapa.get(), grafo, procurado, hora, v[0], v[1], 0, true, 0, false); }
      }
      if (rotRoca.ligado && rotRoca.olha) { cam.position = rotRoca.camP; cam.target = rotRoca.camA; }
      if (const char *e = teste ? std::getenv("ATJ_OLHO") : nullptr; e && std::strncmp(e, "lago", 4) == 0 && lagoVivo.pronto()) { // "lago,lado,frente,altura,paraLado,paraFrente,paraAltura": metros a partir do começo do píer do Parque da Cidade
        float a = 0, b = -12, h = 4, c = 0, d = 20, i = 1; std::sscanf(e, "lago,%f,%f,%f,%f,%f,%f", &a, &b, &h, &c, &d, &i); const Vector3 o = lagoVivo.pier(); const float s = std::sin(lagoVivo.rumoPier()), k = std::cos(lagoVivo.rumoPier());
        cam.position = {o.x + s * b + k * a, o.y + h, o.z + k * b - s * a}; cam.target = {o.x + s * d + k * c, o.y + i, o.z + k * d - s * c}; cam.up = {0, 1, 0};
        if (Vector3 q; std::strncmp(e, "lagob", 5) == 0 && lagoVivo.pontoDeFoto(std::atoi(e + 5), q)) { cam.target = {q.x, q.y + 0.8f, q.z}; const float r = 0.6f + float(std::atoi(e + 5)); cam.position = {q.x + std::sin(r) * 5.f, q.y + 2.2f, q.z + std::cos(r) * 5.f}; } } // "lagobN": 0–10 barco, 20+ pescador, 30+ banco
      if (const char *e = teste ? std::getenv("ATJ_OLHO") : nullptr; e && std::strncmp(e, "emporio", 7) == 0 && dom.pronto()) { // "emporio,x,z,altura,paraX,paraZ,paraAltura": metros a partir da porta do Empório
        float a = 0, b = 20, h = 4, c = 0, d = 0, i = 1.5f; std::sscanf(e, "emporio,%f,%f,%f,%f,%f,%f", &a, &b, &h, &c, &d, &i); domPose.mundo(a, b, cam.position.x, cam.position.z); domPose.mundo(c, d, cam.target.x, cam.target.z); cam.position.y = domPose.y + h; cam.target.y = domPose.y + i;
      }
      if (const char *e = teste ? std::getenv("ATJ_OLHO") : nullptr; e && std::strncmp(e, "shopping", 8) == 0 && mapa) { // "shopping,frente,lado,altura[,inclinação]": metros a partir da entrada do shopping mais perto, olhando para ela
        float fr = 45.f, la = 12.f, al = 8.f, inc = 0.f, bd = 1e9f; std::sscanf(e, "shopping,%f,%f,%f,%f", &fr, &la, &al, &inc);
        mapa->forEachShopping([&](const ShoppingInfo &q) { const float d = std::hypot(q.x - foco.x, q.z - foco.z); if (d > bd) return; bd = d;
          const float nx = std::sin(q.yaw), nz = std::cos(q.yaw); cam.position = {q.x + nx * fr + nz * la, q.y + al, q.z + nz * fr - nx * la}; cam.target = {q.x, q.y + 6.f + inc, q.z}; });
      }
      if (const char *e = teste ? std::getenv("ATJ_OLHO") : nullptr; e && std::strncmp(e, "dentro", 6) == 0) for (const auto &l : shopping.lugar) if (l.ok) { // "dentro,u,v,y,u2,v2,y2": medidas da planta do shopping, olhando de um ponto para o outro
        float a[6] = {0, 2, 1.7f, 0, 14, 1.7f}; std::sscanf(e, "dentro,%f,%f,%f,%f,%f,%f", a, a + 1, a + 2, a + 3, a + 4, a + 5); cam.position = l.f.p(a[0], a[1], l.y + a[2]); cam.target = l.f.p(a[3], a[4], l.y + a[5]); break;
      }
      // "roda,tipo,distância,giro": um veículo parado e inclinado na tela (rodas de longe); "pombo,distância": o bando voando contra o céu
      if (const char *e = teste ? std::getenv("ATJ_OLHO") : nullptr; e && std::strncmp(e, "roda", 4) == 0) { int tp = 0; float d = 20, g = 60; std::sscanf(e, "roda,%d,%f,%f", &tp, &d, &g); Vector3 p = player.position(); float h = 0; if (mapa) mapa->nearestRoad(p.x, p.z, p, h); const float sx = std::sin(h), sz = std::cos(h); p.x -= sz * 3.4f; p.z += sx * 3.4f; rodaFoto = tp; rodaPos = {p.x + sx * d, mapa ? mapa->height(p.x + sx * d, p.z + sz * d) + 1.4f : p.y, p.z + sz * d}; rodaGiro = h + g * DEG2RAD; cam.position = {p.x, (mapa ? mapa->height(p.x, p.z) : p.y) + 1.6f, p.z}; cam.target = {rodaPos.x, rodaPos.y + 0.6f, rodaPos.z}; }
      if (const char *e = teste ? std::getenv("ATJ_OLHO") : nullptr; e && std::strncmp(e, "pombo", 5) == 0) { float d = 15; std::sscanf(e, "pombo,%f", &d); Vector3 p = player.position(); float h = 0; if (mapa) mapa->nearestRoad(p.x, p.z, p, h); const float sx = std::sin(h), sz = std::cos(h); const Vector3 c{p.x + sx * d, p.y + 2.f + d * 0.45f, p.z + sz * d}; pets.revoada(c, simT); cam.position = {p.x, p.y + 1.7f, p.z}; cam.target = c; }
      if (const char *e = teste ? std::getenv("ATJ_OLHO") : nullptr; e && std::strncmp(e, "carro", 5) == 0) { // "carro0".."carro4": de perto, a frente do carro estacionado
        const Vehicle &c = *cars[std::clamp(e[5] - '0', 0, 4)];
        const Vector3 p = c.position(phys), f = c.forward(phys), d = c.right(phys);
        const float tras = e[5] && e[6] == 't' ? -1.f : 1.f; // "carro0t": a traseira
        cam.position = Vector3Add(p, Vector3Add(Vector3Scale(f, 4.3f * tras), Vector3Add(Vector3Scale(d, -2.9f), Vector3{0, 1.0f, 0})));
        cam.target = Vector3Add(p, Vector3Scale(f, -1.2f * tras));
      } else if (e && std::strncmp(e, "jogador", 7) == 0) { // "jogador" de lado e um pouco à frente; "jogadorf" de frente
        const Vector3 p = foco; const float g = player.heading + (e[7] == 'f' ? 0.35f : 1.25f), r = ee.estado == Estado::APE ? 3.0f : 4.6f;
        cam.position = {p.x + std::sin(g) * r, p.y + 1.3f, p.z + std::cos(g) * r}; cam.target = {p.x, p.y + 0.95f, p.z};
      } else if (e && std::strncmp(e, "frota", 5) == 0) { // "frota<tipo>": o carro do trânsito desse CarType mais perto (ATJ_FROTA=<tipo> só sorteia esse); "...t" por trás
        static int k = -1; const int quer = std::atoi(e + 5); float bd = 1e9f;
        if (k < 0 || !transito.act[k] || int(transito.type[k]) != quer) { k = -1; for (int q = 0; q < Traffic::N; ++q) if (transito.act[q] && int(transito.type[q]) == quer) { const float r = std::hypot(transito.x[q] - foco.x, transito.z[q] - foco.z); if (r < bd) { bd = r; k = q; } } }
        if (k >= 0) {
          const float hl = carSpec(transito.type[k]).halfL, g = transito.yaw[k] + (std::strchr(e, 't') && e[5] && std::strlen(e) > 6 && e[std::strlen(e) - 1] == 't' ? 2.5f : 0.65f), r = hl * 1.5f + 2.4f;
          cam.position = {transito.x[k] + std::sin(g) * r, transito.y[k] + 0.9f + hl * 0.25f, transito.z[k] + std::cos(g) * r}; cam.target = {transito.x[k], transito.y[k] + 0.2f + hl * 0.1f, transito.z[k]};
        }
      } else if (e && std::strcmp(e, "sinal") == 0 && sinais.total() > 0) { // o semáforo mais perto, visto da calçada
        const int k = std::max(0, sinais.perto(foco.x, foco.z, 1e6f)); const float X = sinais.x(k), Z = sinais.z(k), y0 = mapa ? mapa->height(X, Z) : 0.f;
        const Vector2 u = sinais.sentido(k); const float px = X - u.x * 21.f - u.y * 2.f, pz = Z - u.y * 21.f + u.x * 2.f;
        cam.position = {px, (mapa ? mapa->height(px, pz) : 0.f) + 2.4f, pz}; cam.target = {X, y0 + 2.6f, Z};
      } else if (e && std::strncmp(e, "monte", 5) == 0 && mapa) { // o montinho de caixotes, tambores ou cones mais perto ("monte1": o segundo mais perto), visto da rua
        static Vector3 m{}; static bool tem = false;
        if (!tem) { float corte = -1; for (int n = std::atoi(e + 5); n >= 0; --n) { float bd = 1e9f; mapa->forEachSolto([&](const Solto &q) { if (q.peca < Mobiliario::CAIXA || q.peca > Mobiliario::CONE) return; const float d = std::hypot(q.x - foco.x, q.z - foco.z); if (d > corte && d < bd) { bd = d; m = {q.x, q.y, q.z}; tem = true; } }); corte = bd + 6.f; } }
        Vector3 r{}; float h; if (tem && mapa->nearestRoad(m.x, m.z, r, h)) { const float g = std::atan2(r.x - m.x, r.z - m.z) + 0.5f; cam.target = {m.x, m.y + 0.45f, m.z}; cam.position = {m.x + std::sin(g) * 4.2f, m.y + 1.7f, m.z + std::cos(g) * 4.2f}; }
      } else if (e && std::strcmp(e, "viatura") == 0) { // chama a polícia e olha a viatura mais perto
        if (procurado.level == 0 && !tombos.ligado && !briga.ligado && !rotPol.ligado && !rotPri.ligado && !rotImo.ligado && !rotTrab.ligado && !rotCarona.ligado && !rotProg.ligado && !rotBar.ligado && !rotLazer.ligado && !rotRoca.ligado && !rotJog.ligado && !rotPre.ligado && !rotSob.ligado && !rotRel.ligado && !rotHud.ligado && !rotNado.ligado && !rotInsp.ligado && !rotQueda.ligado && !rotEvo.ligado && !rotEve.ligado && !rotCol.ligado) procurado.impor(2);
        int k = -1; float bd = 1e9f;
        for (int q = 0; q < Traffic::N; ++q) if (transito.act[q] && transito.cop[q]) { const float r = std::hypot(transito.x[q] - foco.x, transito.z[q] - foco.z); if (r < bd) { bd = r; k = q; } }
        if (k >= 0) {
          const float g = transito.yaw[k] + 0.6f;
          cam.position = {transito.x[k] + std::sin(g) * 5.2f, transito.y[k] + 1.4f, transito.z[k] + std::cos(g) * 5.2f};
          cam.target = {transito.x[k], transito.y[k] + 0.1f, transito.z[k]};
        }
      } else if (e && std::strncmp(e, "andre", 5) == 0) { // o André de perto: "andre<metros>,<graus em volta>,<altura do olhar>"
        float d = 2.6f, g = 25.f, h = 1.0f; std::sscanf(e + 5, "%f,%f,%f", &d, &g, &h); const Vector3 p = player.position(); const float a = player.heading + g * DEG2RAD;
        cam.target = {p.x, p.y + h, p.z}; cam.position = {p.x + std::sin(a) * d, p.y + h + 0.15f, p.z + std::cos(a) * d}; cam.fovy = 40.f;
      } else if (e && std::strcmp(e, "andando") == 0) { // o carro mais rápido do trânsito perto, de lado (farol, água dos pneus)
        static int preso = -1; float bv = 5.f;
        if (preso < 0 || !transito.act[std::size_t(preso)] || std::fabs(transito.speed[std::size_t(preso)]) < 5.f) { preso = -1; for (std::size_t q = 0; q < std::size_t(Traffic::N); ++q) if (transito.act[q] && transito.speed[q] > bv && std::hypot(transito.x[q] - foco.x, transito.z[q] - foco.z) < 110.f) { bv = transito.speed[q]; preso = int(q); } }
        if (preso >= 0) {
          const auto k = std::size_t(preso); const float g = transito.yaw[k] + 1.15f, fx = std::sin(transito.yaw[k]), fz = std::cos(transito.yaw[k]);
          cam.position = {transito.x[k] + std::sin(g) * 8.5f, transito.y[k] + 1.3f, transito.z[k] + std::cos(g) * 8.5f}; cam.target = {transito.x[k] + fx * 2.f, transito.y[k] + 0.1f, transito.z[k] + fz * 2.f};
        }
      } else if (e && std::strncmp(e, "gente", 5) == 0) { // o pedestre mais perto, de frente ("gente4": a 4 m; ATJ_TIPO=gari: só esse tipo na rua)
        int k = -1; float bd = 1e9f;
        for (int q = 0; q < Peds::N; ++q) if (pedestres.act[std::size_t(q)]) { const float r = std::hypot(pedestres.x[std::size_t(q)] - foco.x, pedestres.z[std::size_t(q)] - foco.z); if (r < bd) { bd = r; k = q; } }
        if (k >= 0) {
          const std::size_t q = std::size_t(k);
          const float g = pedestres.yaw[q] + 0.45f;
          const float dc = e[5] ? float(std::atof(e + 5)) : 2.5f; cam.position = {pedestres.x[q] + std::sin(g) * dc, pedestres.y[q] + 1.45f, pedestres.z[q] + std::cos(g) * dc};
          cam.target = {pedestres.x[q], pedestres.y[q] + 1.05f, pedestres.z[q]};
        }
      }
      if (nv == 5) {
        const float g = v[3] * DEG2RAD, i = v[4] * DEG2RAD;
        cam.position = {v[0], (mapa ? mapa->height(v[0], v[1]) : 0.f) + v[2], v[1]};
        cam.target = Vector3Add(cam.position, Vector3Scale({std::sin(g) * std::cos(i), std::sin(i), std::cos(g) * std::cos(i)}, 10.f));
      }
    }
    if (atropelo.ligado && simT > 3.1f) { cam.target = atropelo.camAlvo; cam.position = atropelo.camOlho; }
    if (rotQueda.temCam) { cam.target = rotQueda.alvo; cam.position = rotQueda.olho; }
    if (rotInsp.temCam) { cam.target = rotInsp.alvo; cam.position = rotInsp.olho; }
    if (rotNado.temCam) { cam.target = rotNado.alvo; cam.position = rotNado.olho; }
    if (rotViagem.ligado && rotViagem.temCam) { cam.target = rotViagem.alvo; cam.position = rotViagem.olho; }
    if (rotPri.ligado && rotPri.temCam) { cam.target = rotPri.alvo; cam.position = rotPri.olho; }
    if (rotConv.ligado && rotConv.temCam) { cam.target = rotConv.alvo; cam.position = rotConv.olho; }
    if (rotAero.ligado && rotAero.temCam) { cam.target = rotAero.alvo; cam.position = rotAero.olho; }
    if (rotPol.ligado && rotPol.pronta && rotPol.temCam()) { cam.target = rotPol.alvoCam; cam.position = rotPol.olhoCam; }
    if (briga.ligado && simT > 3.1f) { cam.target = briga.camAlvo; cam.position = briga.camOlho; }
    if (rotPed.ligado && rotPed.camOlho.y != 0) { cam.target = rotPed.camAlvo; cam.position = rotPed.camOlho; }
    if (rotObj.ligado && simT > 3.1f && !std::getenv("ATJ_OLHO")) { cam.target = rotObj.camAlvo; cam.position = rotObj.camOlho; }
    if (tombos.ligado && simT > 3.1f) { cam.target = tombos.camAlvo; cam.position = tombos.camOlho; }
    if (batidas.ligado && simT > 3.1f) { cam.target = batidas.camAlvo; cam.position = batidas.camOlho; }
    if (lojas.ligado && lojas.pronta) { cam.target = lojas.alvo; cam.position = lojas.olho; }
    const bool vendoTv = salas.ativa() && amb.camera(cam, salas);
    static float fovAntes = 0; if (shopping.telaPropria()) { if (fovAntes <= 0) fovAntes = cam.fovy; shopping.camera(cam); } else if (fovAntes > 0) { cam.fovy = fovAntes; fovAntes = 0; } // da poltrona
    if (lazer.ocupado() && mapa) lazer.camera(cam, player, *mapa);
    if (chuvaAos) { const float u = simT - float(std::atof(chuvaAos)); clima.fixar(0.9f * std::clamp(std::min(u / 4.f, (18.f - u) / 4.f), 0.f, 1.f)); }
    vidaRua.chuva = clima.chuva();
    voz.update(cam.position, Vector3Subtract(cam.target, cam.position)); // quem ouve é a câmera
    Fog::frame(fog, cam.position);
    if (const Vector3 p = player.position(); true) Fog::nado(fog, p.x, p.z, player.heading, player.agua <= 0.05f ? 0.f : player.nadando() ? std::min(1.f, 0.35f + player.speed * 0.22f) : std::min(0.6f, 0.12f + player.speed * 0.16f));
    // ---- hora do dia → cores do céu, do sol e da luz ambiente (Timecyc, sem alocar) ----
    const float passaHora = (teste || horaFixa) && !rotRel.ligado ? 0.f : Relogio::passo(dt, cel.aberto || guiaAberto); // lendo o celular ou o Guia, a hora espera
    Relogio::andar(hora, dia, passaHora * shopping.cine.relogio());
    if (pena.ocupado()) fome.comecar(vivo.relogio(), std::max(fome.nivel, 60.f)); // na cadeia servem marmita
    else if (hosp.ocupado()) fome.comecar(vivo.relogio(), hosp.estado == Hospital::INTERNADO ? 100.f : std::max(fome.nivel, 40.f)); // no hospital servem comida
    else if (const Fome::Aviso q = fome.passar(vivo.relogio(), vida); q != Fome::NADA && toastT <= 0.5f) vivo.avisar(q == Fome::VAZIO ? "Você está passando mal de fome. Coma alguma coisa logo!" : "Bateu a fome. Procure uma padaria, um restaurante ou a geladeira de casa.", 6.f);
    if ((!teste || rotRel.ligado) && !explicouFome && fome.nivel < 50.f && toastT <= 0.5f) { explicouFome = true; if (fome.nivel > fome.aj.aviso) vivo.avisar("A barra laranja é a fome: desce com o tempo e, vazia, tira sua saúde. Coma numa padaria, num restaurante ou na geladeira de casa.", 9.f); }
    clima.atualizar(float(dia) * 24.f + hora, passaHora);
    clima.pedir(temMissoes && !cidade ? missoes.chuva() : -1.f, dt);
    const float trovao = clima.tempestade(dt, efeitosReduzidos);
    Timecyc::Amostra tc = Timecyc::sample(hora); clima.colorir(tc);
    tc.ambI *= 1.f + tc.night * ((qualidade == 0 ? 0.60f : 0.12f) + 0.25f * clima.chuva()); // noite com chuva: dá para ver a rua. No BAIXO os postes não iluminam o chão, então a luz ambiente compensa (sem custo)
    const bool naCabine = rig.modo == CameraRig::DENTRO && ee.estado == Estado::DIRIGINDO, abrigado = salas.ativa() || shopping.abriga(cam.position) || interiores.dentroDe() != nullptr || (dom.pronto() && domPose.noPredio(cam.position.x, cam.position.z));
    Fog::floatu(fog.sh, fog.locMolhado, clima.molhado()); Fog::floatu(fog.sh, fog.locChuva, clima.chuva());
    if (trovao > 0) Som::trovao(trovao * (abrigado ? 0.5f : 1.f));
    Som::chuva(clima.chuva() * (abrigado ? 0.25f : naCabine ? 0.5f : 1.f));
    { // carros que passam: vale o mais audível (perto e andando)
      float melhor = 0, v = 0; const Vector3 o = cam.position;
      for (std::size_t i = 0; i < std::size_t(Traffic::N); ++i) if (transito.act[i]) { const float d = std::hypot(transito.x[i] - o.x, transito.y[i] - o.y, transito.z[i] - o.z), q = d < 45.f ? (1.f - d / 45.f) * (1.f - d / 45.f) * std::min(1.f, 0.15f + std::fabs(transito.speed[i]) / 10.f) : 0.f; if (q > melhor) { melhor = q; v = std::fabs(transito.speed[i]); } }
      Som::transito(abrigado ? melhor * 0.2f : naCabine ? melhor * 0.45f : melhor, v);
    }
    for (Vehicle *v : cars) v->aderenciaPista = clima.aderencia() * (v == ee.carro ? evolui.pneu(duasRodas(v->type)) : 1.f);
    transito.ajuste.cautela = 1.f - 0.22f * clima.molhado(); multidao.chuva = clima.chuva();
    const bool soSala = !salas.cidadeVive(); // ambiente embaixo da cidade: nada da rua aparece
    if (soSala) { tc.sunI = 0; tc.night = 0; tc.ambI = 1.f; tc.ambSky = {1.25f, 1.22f, 1.15f}; tc.ambGround = {0.95f, 0.92f, 0.86f}; tc.horizon = tc.skyTop = {0.62f, 0.64f, 0.66f}; } // luz de lâmpada para as pessoas
    const Vector3 sunDir = Timecyc::sunDirection(hora);
    Fog::vec3u(fog.sh, fog.locFogCol, tc.horizon);
    Fog::vec3u(fog.sh, fog.locSun, sunDir);
    Fog::vec3u(fog.sh, fog.locSunCol, Vector3Scale(tc.sun, tc.sunI * 0.40f));
    Fog::vec3u(fog.sh, fog.locAmbGround, Vector3Scale(tc.ambGround, tc.ambI * 0.50f));
    Fog::vec3u(fog.sh, fog.locSkyRefl, Vector3Lerp(tc.horizon, tc.skyTop, 0.45f));
    Fog::floatu(fog.sh, fog.locNight, tc.night);
    Fog::floatu(fog.sh, fog.locTime, simT);
    const float clarao = 0.16f * (1.f - tc.night) * std::clamp(1.3f - sunDir.y * 1.4f, 0.15f, 1.f); // mais forte com o sol baixo
    Fog::floatu(fog.sh, fog.locClarao, clarao * (1.f - 0.9f * clima.chuva()));
    const bool ceuLigado = efeitos.nivel(Efeitos::LUZ_CEU) > 0 && !soSala, ceuReflete = ceuLigado && efeitos.nivel(Efeitos::LUZ_CEU) + (qualidade >= 2) > 1;
    const Ambiente::Cores coresCeu{tc.skyTop, tc.horizon, sunDir, Vector3Scale(tc.sun, tc.sunI * 0.40f), Vector3Scale(tc.ambSky, tc.ambI * 0.50f), Vector3Scale(tc.ambGround, tc.ambI * 0.50f), clarao, tc.night, clima.chuva(), 1.f - 0.55f * clima.chuva()};
    Ambiente::luz(ambiente, fog, coresCeu, ceuLigado, dt);
    float ef[4] = {ceuReflete ? 1.f : 0.f, float(efeitos.nivel(Efeitos::MATERIAIS)), posOn && clima.molhado() > 0.3f && !soSala && ritmo.atual().escala >= 1.f && Post::podeRefletir(post) ? 1.f : 0.f, float(efeitos.nivel(Efeitos::TECIDO))};
    { post.nivelReflexo = clima.molhado() > 0.3f && !soSala ? efeitos.nivel(Efeitos::REFLEXO) : 0;
      { const Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position)), r = Vector3Normalize(Vector3CrossProduct(f, cam.up)); post.cima = {r.y, Vector3CrossProduct(r, f).y, -f.y}; }
      SetShaderValue(fog.sh, fog.locEf, ef, SHADER_UNIFORM_VEC4); }
    Luzes::atualizar(luzes, fog, mapa.get(), cam, tc.night, ritmo.nivel() >= 3 ? 3 : qualidade == 0 ? 3 : qualidade == 1 ? 6 : Luzes::MAX);
    if (ee.estado == Estado::DIRIGINDO && ee.carro) {
      const Vector3 fp = ee.carro->position(phys), ff = ee.carro->forward(phys);
      Luzes::farol(fog, Vector3Add(fp, Vector3Add(Vector3Scale(ff, 1.6f), Vector3{0, 0.35f, 0})), Vector3Add(ff, Vector3{0, -0.10f, 0}), 1.6f * tc.night);
    } else Luzes::farol(fog, Vector3{0, 0, 0}, Vector3{0, 0, 1}, 0.f);

    Perfil::marca(Perfil::CAMERA);
    // testes de comportamento (ATJ_SEM_DESENHO=1): só desenha o quadro que vira foto; a simulação corre muito mais rápido
    // ATJ_DESENHA_CADA=n: roteiros que medem o desenho mostram 1 quadro em cada n (as alocações contam em todos)
    const bool pulaCada = desenhaCada > 1 && frames > 90 && frames % desenhaCada && !fotoEtapa && !fotoAlto && !fotoCarros && !fotoPolicia && !fotoPqAgora && !fotoPessoaAgora && !fotoIntAgora && !fotoLugarAgora && !fotoNoticiaAgora && !(proxFoto < nFotoEm && simT >= fotoEm[proxFoto]);
    const bool aquece = frames % 8 == 0 && (rotHosp.aquece() || rotPri.aquece() || rotImo.aquece() || rotTrab.aquece() || rotCarona.aquece() || (rotProg.aquece() && !prog.aberto()) || rotCasas.aquece() || rotIgreja.aquece() || rotPas.aquece() || rotAero.aquece()); // poses e TV antes de uma foto: 1 quadro em 8 basta
    if (pulaCada) {
      tempo.simulou(); if ((mapa && mapa->busy) || aero.campo.carregou) ++carregando; else { allocLoop += Alloc::count() - a0; poolLoop += Alloc::poolHits() - p0; if (std::getenv("ATJ_RASTREAR") && Alloc::count() != a0) { std::fflush(stdout); Alloc::mostrarQuadro(); } }
      if (++frames; simT < testeSeg) continue;
      break;
    }
    if (semDesenho && frames > 2 && !aquece && !(atropelo.ligado && atropelo.fotoAgora()) && !batidas.pronta && !tombos.pronta && !rotObj.pronta && !rotPed.pronta && !briga.pronta && !rotPol.pronta && !rotCel.pronta && !(cel.aberto && frames % 4 == 0) && tFoto <= 0 && !rotHosp.pronta && !rotPri.pronta && !rotImo.pronta && !rotTrab.pronta && !rotCarona.pronta && !rotProg.pronta && !rotBar.pronta && !rotLazer.pronta && !rotRoca.pronta && !rotJog.pronta && !rotPre.pronta && !rotNado.olhando() && !rotInsp.pronta && !rotQueda.olhando() && !rotEvo.pronta && !rotEve.pronta && !rotCol.pronta && !(rotBar.ligado && bar.aberto() && frames % 12 == 0) && !(rotProg.ligado && prog.aberto() && frames % 24 == 0) && !rotCasas.pronta && !rotConv.pronta && !rotShop.pronta && !rotIgreja.pronta && !rotAero.pronta && !rotViagem.pronta && !rotPas.pronta && !rotRadio.pronta && !(lojas.ligado && lojas.pronta) && !(roteiroCaso.ligado && roteiroCaso.pronta) && !lugares.pronta && !fotoIntAgora && !(proxFoto < nFotoEm && simT >= fotoEm[proxFoto])) {
      Perfil::marca(Perfil::IA); ++frames;
      if (simT >= testeSeg || atropelo.fim || lugares.fim || lojas.fim || batidas.fim || tombos.fim || rotObj.fim || rotPed.fim || briga.fim || (rotPol.fim && !rotPol.pronta) || rotCel.fim || rotNpc.fim || medida.fim || (rotHosp.fim && !rotHosp.pronta) || (rotPri.fim && !rotPri.pronta) || (rotImo.fim && !rotImo.pronta) || (rotTrab.fim && !rotTrab.pronta) || (rotCarona.fim && !rotCarona.pronta) || (rotProg.fim && !rotProg.pronta) || (rotBar.fim && !rotBar.pronta) || (rotLazer.fim && !rotLazer.pronta) || (rotRoca.fim && !rotRoca.pronta) || (rotJog.fim && !rotJog.pronta) || (rotPre.fim && !rotPre.pronta) || rotSob.fim || rotRel.fim || rotHud.fim || (rotNado.fim && !rotNado.pronta) || (rotInsp.fim && !rotInsp.pronta) || (rotQueda.fim && !rotQueda.pronta) || (rotEvo.fim && !rotEvo.pronta) || (rotEve.fim && !rotEve.pronta) || (rotCol.fim && !rotCol.pronta) || (rotCasas.fim && !rotCasas.pronta) || (rotConv.fim && !rotConv.pronta) || (rotShop.fim && !rotShop.pronta) || (rotIgreja.fim && !rotIgreja.pronta) || (rotAero.fim && !rotAero.pronta) || (rotViagem.fim && !rotViagem.pronta) || (rotPas.fim && !rotPas.pronta) || (rotRadio.fim && !rotRadio.pronta) || movimento.fim) break;
      double e = mapa ? mapa->tirarEspera() : 0; if (viagem.naMemoria() && !viagem.cidade()->pronta()) { WaitTime(0.004); e += 0.004; } // cidade sendo criada: o voo dura o que ela leva
      tempo.simulou(e);
      continue;
    }
    // ---- desenho ----
    if (prog.aberto()) notebook.sim.quadro(dtReal, fontes.bold);
    tempo.simulou(); BeginDrawing();
    if (ceuReflete) Ambiente::reflexo(ambiente, fog, coresCeu, simT);
    // sombra do sol: prédios, árvores e carros perto da câmera, vistos do sol (mapa de profundidade)
    const bool semRua = shopping.dentro && shopping.cine.naSala(); if (mapa) mapa->soInterior = semRua; // na sala de cinema não há janela: a rua não é desenhada
    const bool comSombra = sombraOn && !semRua && !soSala && ritmo.atual().sombra && mapa && sombra.ok && sunDir.y > 0.08f;
    if (comSombra) {
      const Vector3 fw = Vector3Normalize(Vector3{cam.target.x - cam.position.x, 0, cam.target.z - cam.position.z});
      const Vector3 fc = Vector3Add(cam.target, Vector3Scale(fw, 60.f));
      if (Shadow::preparar(sombra, fc, sunDir, mapa->version * 4096u + unsigned(mapa->arrancadas))) { // prédios e árvores: só quando algo muda
        Shadow::comecarFixa(sombra); ++Perfil::sombrasFixas;
        mapa->drawCasters(sombra.cam.target, sombra.area * 0.75f, fog.depth);
        dom.drawCasters(fog.depth);
        Shadow::end();
      }
      Shadow::comecarMoveis(sombra);
      for (Vehicle *v : cars) v->draw(phys, sombraMat, true);
      trab.desenhar(pedestres, sombraMat, simT, true);
      transito.drawSombra(sombraMat, fc, sombra.area * 0.75f, cam.position); objetos.desenhar(sombraMat);
      Shadow::end();
    }
    Perfil::marca(Perfil::SOMBRA);
    Shadow::bind(sombra, fog, comSombra, efeitos.nivel(Efeitos::SOMBRA));
    if (shopping.cine.assistindo && shopping.cine.projetor.quadro(dt, fog, fontes)) { Fog::vec3u(fog.sh, fog.locSun, sunDir); Fog::vec3u(fog.sh, fog.locSunCol, Vector3Scale(tc.sun, tc.sunI * 0.40f)); Fog::floatu(fog.sh, fog.locNight, tc.night); SetShaderValueV(fog.sh, fog.locSH, ambiente.sh.data(), SHADER_UNIFORM_VEC3, 4); Fog::frame(fog, cam.position); } // o filme desenha na tela antes da cena
    if (salas.montada()) { amb.telas(dt, fontes, vivo); culto.telao(dt, fontes, vivo); aero.painelVoos(dt, fontes, vivo); } // a TV desenha numa textura antes da cena
    post.noite = tc.night; post.fovy = cam.fovy;
    if (posOn) Post::begin(post, linhasCena > 0 ? std::fmin(1.f, linhasCena / float(GetScreenHeight())) : 1.f, ritmo.atual().escala); // celular: menos linhas, esticadas
    const float telaPx = posOn ? float(post.h) * post.parte : float(GetScreenHeight()), focalPx = telaPx * 0.5f / std::tan(cam.fovy * 0.5f * DEG2RAD);
    Fog::vec3u(fog.sh, fog.locTela, {(posOn ? float(post.w) * post.parte : float(GetScreenWidth())) * 0.5f, telaPx * 0.5f, focalPx});
    ClearBackground(Timecyc::toColor(tc.horizon));
    pintarAndre();
    BeginMode3D(cam);
    // luz de lâmpada só para o que está dentro de um ambiente que divide a cena com a rua (shopping, sala no lugar real)
    const auto luzDentro = [&](bool liga, float lz) { rlDrawRenderBatchActive(); if (liga) { Fog::vec3u(fog.sh, fog.locSunCol, {0, 0, 0}); Fog::floatu(fog.sh, fog.locNight, 0); Fog::luzSimples(fog, {0.62f * lz, 0.61f * lz, 0.58f * lz}, {0.48f * lz, 0.46f * lz, 0.43f * lz}); } else { Fog::vec3u(fog.sh, fog.locSunCol, Vector3Scale(tc.sun, tc.sunI * 0.40f)); Fog::floatu(fog.sh, fog.locNight, tc.night); SetShaderValueV(fog.sh, fog.locSH, ambiente.sh.data(), SHADER_UNIFORM_VEC3, 4); } };
    // passagem da sala no lugar real: quem é desenhado primeiro depende do lado da porta em que a câmera está (render/Passagem)
    const Passagem &vaoSala = salas.vao; int corte[4]{}; const float vJog = salas.noLugar() ? vaoSala.v(player.position()) : -99.f; const Matrix projCheia = rlGetMatrixProjection(); float dtJog = dt;
    const bool camNaSala = salas.noLugar() && salas.filtro.onde != FiltroSala::RUA && vaoSala.v(cam.position) > Passagem::PLANO, porOnde = salas.noLugar() && salas.aberta > 0.02f && (camNaSala || vaoSala.v(cam.position) < Passagem::PLANO) && vaoSala.recorte(posOn ? int(float(post.w) * post.parte) : GetRenderWidth(), posOn ? int(float(post.h) * post.parte) : GetRenderHeight(), corte);
    const auto quadroDaGente = [&] { multidao.olho = cam.position; multidao.nFirme = 0; multidao.eu = ee.estado == Estado::APE ? player.position() : Vector3{1e9f, 0, 0}; multidao.quadro(dt); const Vector3 c = foco; multidao.atencao = ee.estado == Estado::APE ? Vector3{c.x, c.y + 1.6f, c.z} : Vector3{0, -1e6f, 0}; };
    const auto telaDaSala = [&] { return salas.tipo() == Planta::IGREJA ? culto.imagem() : salas.tipo() == Planta::TERMINAL ? aero.imagem() : amb.imagem(); };
    const auto desenharSala = [&] {
      const auto chao = multidao.chao; multidao.chao = nullptr; luzDentro(true, 1.f); salas.fresta = {!camNaSala, vaoSala.f, 0, vaoSala.meia, vaoSala.y0, vaoSala.y1};
      { if (Planta::ehCasa(salas.tipo())) amb.desenharFolha(Ambientes::casaDe(salas.tipo()), salas.aberta); salas.desenhar(cam, fontes.bold, telaDaSala()); aero.desenharDentro(salas, &multidao); } const Vector3 cb = player.position();
      if (ee.estado == Estado::APE && vJog > -0.7f && !vendoTv && Vector3Distance(cam.position, {cb.x, cb.y + 1.55f, cb.z}) > 0.75f) { player.draw(dtJog); dtJog = 0; if (temMissoes && missoes.comMercadoria() && ee.estado == Estado::APE && (balcaoT <= 0 || (balcao == 1 ? balcaoT < 0.85f : balcaoT > 1.6f))) emporioVivo.naMao(multidao, carMat, EmporioVivo::PAO, player.heading); }
      luzDentro(false, 1.f); multidao.chao = chao;
    };
    const bool jogNaRua = !salas.ativa() || vJog < 0.7f; // no meio da porta ele aparece dos dois lados, cada metade cortada pelo lacre
    if (salas.noLugar() && !soSala) quadroDaGente();
    if (porOnde && !camNaSala) { Passagem::cortar(corte); desenharSala(); Passagem::limparFundo(); Passagem::inteiro(); vaoSala.lacrar(); }
    if (porOnde && camNaSala) { Passagem::cortar(corte); rlSetMatrixProjection(vaoSala.obliqua()); }
    const bool dentroSala = soSala; if (dentroSala) { multidao.olho = cam.position; multidao.nFirme = 0; multidao.eu = ee.estado == Estado::APE ? player.position() : Vector3{1e9f, 0, 0}; multidao.quadro(dt); salas.desenhar(cam, fontes.bold, telaDaSala()); aero.desenharDentro(salas, &multidao); const Vector3 cb = player.position(); if (!vendoTv && Vector3Distance(cam.position, {cb.x, cb.y + 1.55f, cb.z}) > 0.75f) player.draw(dt); } // encostada na parede, a câmera entraria na cabeça
    else if (!camNaSala || porOnde) {
    if (mapa) mapa->draw(cam, fog.sh); else world.draw();
    amb.desenharPortas(cam, salas.noLugar() && salas.aberta > 0.02f ? salas.porta : -1);
    { culto.desenharRua(cam, fontes.bold, carMat); socorroRua.desenharRua(cam, fontes.bold); prisaoRua.desenharRua(cam, fontes.bold); aero.desenharRua(cam, fontes.bold, carMat, tc.night, simT); }
    if (mapa && Cenario::comRamos && !semRua) {
      Ramos::quadro(ramos, {cam.position, tc.horizon, sunDir, Vector3Scale(tc.sun, tc.sunI * 0.40f), ambiente.sh.data(), nevoaAtual, tc.night, simT, clarao * (1.f - 0.9f * clima.chuva()), comSombra ? &sombra.vp : nullptr, luzes.v, luzes.nv});
      mapa->drawRamos(cam, ramos.sh);
    }
    Frustum olhar; olhar.daCameraAtual();
    // carros do jogador e estacionados: só os que aparecem na câmera e aquém da névoa
    const auto carroVisivel = [&](const Vehicle &v) {
      const Vector3 p = v.position(phys); const float r = carSpec(v.type).halfL + 1.f, longe = Streamer::distanciaOpaca(nevoaAtual);
      return Vector3DistanceSqr(p, cam.position) < longe * longe && olhar.contem(BoundingBox{{p.x - r, p.y - 2.f, p.z - r}, {p.x + r, p.y + 4.f, p.z + r}});
    };
    // modelo completo: o carro em uso segue a distância da qualidade; os estacionados, no BAIXO, só colados na câmera
    const auto carroDetalhado = [&](const Vehicle &v) { return Vector3Distance(v.position(phys), cam.position) <= (qualidade == 0 && ee.carro != &v ? 5.f : transito.ajuste.detalheAte); };
    if (ef[2] > 0) { rlDrawRenderBatchActive(); ef[2] = 0; SetShaderValue(fog.sh, fog.locEf, ef, SHADER_UNIFORM_VEC4); } // a marca do chão molhado só vale no mapa, desenhado sem mistura
    if (!semRua) dom.draw(cam.position);
    Ceu::desenhar(ceu, cam, float(GetScreenWidth()) / float(GetScreenHeight()), tc.skyTop, tc.horizon, sunDir, Vector3Scale(tc.sun, tc.sunI * 0.40f), clarao, tc.night, simT, qualidade == 0 ? -clima.chuva() : 1.f - 0.55f * clima.chuva());
    for (int k = semDesenho ? 40 : 1; k > 0; --k) serra.quadro(); // um pedaço por quadro; no teste sem desenho, todos de uma vez
    if (!cidade && !semRua) serra.desenhar(cam, float(GetScreenWidth()) / float(GetScreenHeight()), {tc.horizon, sunDir, Vector3Scale(tc.sun, tc.sunI), tc.ambSky, clarao * 0.4f, tc.night, std::clamp(0.9f * clima.chuva() + 1.1f * neblina, 0.f, 1.f), mapa ? mapa->opaca() : 2000.f});
    bichos.desenhar(cam);
    { // sombra de contato embaixo de pessoas e carros (como o BlobShadows do JS)
      auto chao = [&](float x, float z) { return mapa ? mapa->height(x, z) : 0.f; };
      Manchas::begin();
      if (ee.estado == Estado::APE && player.agua <= 0.05f) { const Vector3 pp = player.position(); Manchas::add(manchas, pp.x, chao(pp.x, pp.z), pp.z, 0.95f, 0.95f, 0); }
      for (int i = 0; i < Peds::N; ++i)
        if (pedestres.act[std::size_t(i)] && Vector3Distance(cam.position, Vector3{pedestres.x[std::size_t(i)], cam.position.y, pedestres.z[std::size_t(i)]}) < 90.f)
          Manchas::add(manchas, pedestres.x[std::size_t(i)], chao(pedestres.x[std::size_t(i)], pedestres.z[std::size_t(i)]), pedestres.z[std::size_t(i)], 0.85f, 0.85f, 0);
      for (int i = 0; i < Traffic::N; ++i)
        if (transito.act[std::size_t(i)]) Manchas::add(manchas, transito.x[std::size_t(i)], chao(transito.x[std::size_t(i)], transito.z[std::size_t(i)]), transito.z[std::size_t(i)], carSpec(transito.type[std::size_t(i)]).halfW * 2.5f, carSpec(transito.type[std::size_t(i)]).halfL * 2.25f, transito.yaw[std::size_t(i)]);
      for (Vehicle *v : cars) if (carroVisivel(*v)) { const Vector3 c = v->position(phys), f = v->forward(phys); Manchas::add(manchas, c.x, chao(c.x, c.z), c.z, carSpec(v->type).halfW * 2.5f, carSpec(v->type).halfL * 2.2f, std::atan2(f.x, f.z)); }
      Manchas::end();
    }
    for (Vehicle *v : cars) if (carroVisivel(*v)) v->draw(phys, carMat, !carroDetalhado(*v));
    if (!semRua) { trab.desenhar(pedestres, carMat, simT, false); if (float lx, lz; trab.lixo(lx, lz)) elenco.largado(Missions::SACOLA, carMat, lx, alturaPiso(&piso, lx, lz), lz, simT * 0.6f); }
    if (!salas.noLugar()) quadroDaGente(); acessorios.quadro(dt, cam.position, mapa ? &ter : nullptr);
    if (!semRua) transito.draw(carMat, simT, cam); objetos.desenhar(carMat); pedreira.desenhar(carMat);
    if (!semRua) transito.drawMotoristas(multidao, cam);
    if (ee.carro && ee.noAssento() && !(naCabine && duasRodas(ee.carro->type)) && multidao.pronto() && player.tipoModelo() >= 0) { // André ao volante ou pilotando a moto (na visão do piloto, a câmera fica dentro da cabeça: não desenha)
      multidao.comecar();
      if (pedalada(ee.carro->type)) multidao.pedala = ee.carro->pedal;
      if (duasRodas(ee.carro->type)) multidao.desenharNoBanco(player.tipoModelo(), Multidao::PILOTAR, std::fmod(simT / 3.f, 1.f), ee.carro->banco(phys));
      else multidao.desenharNoBanco(player.tipoModelo(), Multidao::DIRIGIR, std::clamp(0.5f + 0.5f * ee.carro->volante, 0.02f, 0.98f), ee.carro->banco(phys));
      multidao.fim(); player.desenharCabeca();
    }
    if (const auto &d = ee.dono; d.variante >= 0 && d.de && multidao.pronto()) { // quem está sendo tirado do carro
      const int tp = multidao.tipo(d.variante); const float yp = d.p.y + (mapa ? alturaPiso(&piso, d.p.x, d.p.z) - mapa->height(d.p.x, d.p.z) : 0.f) * d.k; multidao.comecar();
      if (d.modo == EnterExit::Dono::TOMBA) multidao.desenharNoBanco(tp, Multidao::PILOTAR, 0.3f, d.de->banco(phys), Multidao::ID_DONO);
      else if (d.fase >= 0.97f) multidao.desenharNoBanco(tp, Multidao::DIRIGIR, 0.5f, d.de->banco(phys));
      else multidao.desenhar(tp, Multidao::ENTRAR, d.fase, d.p.x, yp, d.p.z, d.yaw, Multidao::ID_DONO);
      if (d.carona >= 0) multidao.desenharNoBanco(multidao.tipo(d.carona), Multidao::SENTAR, 0.3f, MatrixMultiply(MatrixTranslate(-2.f * ModelosCarro::banco(d.de->type).x, 0, 0), d.de->banco(phys)));
      multidao.fim();
    }
    if (!semRua) sinais.desenhar(carMat, cam, qualidade == 0 ? 110.f : 180.f);
    gente.comecar(cam.position);
    if (rodaFoto >= 0) { const CarType tp = CarType(std::clamp(rodaFoto, 0, N_TIPOS_CARRO - 1)); const CarSpec &q = carSpec(tp); const float d = Vector3Distance(cam.position, rodaPos); const Matrix m = MatrixMultiply(MatrixRotateY(rodaGiro), MatrixTranslate(rodaPos.x, rodaPos.y + q.wheelR - q.bottom - 0.08f, rodaPos.z)); const int det = d <= transito.ajuste.detalheAte ? ModelosCarro::PERTO : d <= transito.ajuste.meioAte ? ModelosCarro::MEIO : ModelosCarro::LONGE; ModelosCarro::desenharCorpo(tp, Color{200, 40, 40, 255}, carMat, m, det); if (d < transito.ajuste.rodasAte) ModelosCarro::desenharRodas(tp, carMat, m, simT * 3.f, 0.4f, det != ModelosCarro::PERTO); else ModelosCarro::desenharRodasFundo(tp, carMat, m); }
    pets.desenhar(cam, pedestres.acessorios, focalPx); pedestres.draw(carMat); socorro.draw(pedestres); policia.draw(multidao); policia.drawHeli();
    if (mapa && !semRua) mapa->drawSigns(cam, signTex.data(), int(signTex.size()));
    if (mapa && !semRua) letreiros.desenhar(*mapa, cam, fontes.bold, std::clamp(tc.ambI * 0.35f + tc.sunI * 0.25f, 0.f, 1.f) * (1.f - tc.night * 0.5f), tc.night);
    taxi.draw(pedestres, carMat, simT);
    npcs.draw(pedestres, carMat);
    interiores.draw(pedestres, carMat, npcs, cam.position);
    if (mapa) parques.draw(pedestres, carMat, *mapa, cam.position);
    static const bool semLago = teste && std::getenv("ATJ_SEM_VIDA"); if (!semRua && !semLago) { lagoVivo.draw(multidao, carMat, cam.position); if (mapa) vidaRoca.draw(multidao, carMat, cam.position); }
    static const bool semVida = teste && std::getenv("ATJ_SEM_VIDA"); if (!semRua && !semVida) emporioVivo.draw(multidao, pedestres.acessorios, carMat, cam.position, balcaoT > 0 && balcao == 2);
    if (mapa && !semRua && !cidade) { cemiterio.desenhar(cam.position, quedas, vivo.relogio(), multidao); colecao.desenhar(cam.position); eventos.desenhar(multidao, cam.position); }
    if (mapa && !semRua) lazer.desenhar(multidao, player, *mapa, cam.position);
    if (mapa) vidaRua.draw(pedestres, *mapa, cam.position);
    if (temMissoes) elenco.draw(missoes, carMat, player.position(), player.heading, ee.estado == Estado::APE, alturaPiso, &piso);
    CenaReal::desenhar3D(noticias, cam.position, simT, mapa ? +[](void *u, float x, float z) { return static_cast<Streamer *>(u)->height(x, z); } : nullptr, mapa.get());
    { // coluna de luz no destino (missão > táxi > GPS do Guia)
      auto seta = [&](float x, float y, float z, Color c) { // seta que flutua em cima de uma pessoa, objeto ou carro
        const float b = y + 0.25f + std::sin(simT * 3.f) * 0.12f; c.a = 235;
        DrawCylinderEx({x, b, z}, {x, b + 0.5f, z}, 0.f, 0.26f, 4, c);
      };
      for (const Portas::Porta &q : portas.p) if (q.ok && Vector3Distance({q.x, q.y, q.z}, foco) < 60.f) seta(q.x, q.y + 2.3f, q.z, Color{90, 220, 160, 255}); // porta de um ambiente fechado
      if (frames < 5) seta(foco.x, foco.y - 60.f, foco.z, WHITE); // debaixo do chão: o driver prepara este desenho agora, não no meio do jogo
      if (const Vehicle *v = veiculoPerto(); v) { const Vector3 p = v->position(phys); seta(p.x, p.y + carSpec(v->type).roof + 1.1f, p.z, Color{150, 240, 130, 255}); } // o veículo em que o E entra
      for (int k = 0; k < Frota::N; ++k) if (const int i = frota.carro(k, transito); i >= 0) seta(transito.x[std::size_t(i)], transito.y[std::size_t(i)] + (transito.type[std::size_t(i)] == CarType::CAMINHAO ? 3.4f : transito.type[std::size_t(i)] == CarType::TRATOR ? 2.6f : 1.7f), transito.z[std::size_t(i)], frota.cor(k)); // os carros da missão
      if (const int i = carona.carro(); i >= 0 && !carona.dentro()) seta(transito.x[std::size_t(i)], transito.y[std::size_t(i)] + 1.8f, transito.z[std::size_t(i)], Color{255, 212, 0, 255}); // o carro que vem buscar
      float bx, bz; bool tem = temMissoes && verMarcador && missoes.marcador(bx, bz);
      Color bc{255, 212, 0, 110};
      if (trab.atual >= 0 && cars.size() > N_CARROS && cars[N_CARROS] != ee.carro) { const Vector3 v = cars[N_CARROS]->position(phys); bx = v.x; bz = v.z; tem = true; bc = Color{90, 225, 150, 110}; } // o veículo do serviço, até entrar nele
      else if (trab.marcador(bx, bz)) { tem = true; bc = Color{90, 225, 150, 110}; } // o trabalho que ele escolheu vem antes da missão
      if (gpsCel) { tem = true; bx = gpsX; bz = gpsZ; bc = Color{255, 140, 26, 110}; } // o que o jogador marcou no celular vem primeiro
      if (!tem && taxi.marcador(bx, bz)) { tem = true; bc = Color{255, 240, 120, 110}; }
      if (!tem && aero.marcador(bx, bz)) { tem = true; bc = Color{110, 190, 255, 110}; }
      if (!tem && gpsLugar >= 0 && lugaresIdx.get(gpsLugar, bx, bz)) { tem = true; bc = Color{255, 140, 26, 110}; }
      if (temCaso && caderno.marcado >= 0) { const auto q = std::size_t(caderno.marcado); if (const float d = std::hypot(moradores.x[q] - foco.x, moradores.z[q] - foco.z); d > 9.f) DrawCylinder({moradores.x[q], mapa->height(moradores.x[q], moradores.z[q]), moradores.z[q]}, 0.9f, 0.9f, 60.f, 10, Color{232, 96, 190, 105}); } // quem o caderno segue
      const bool deMissao = tem && bc.r == 255 && bc.g == 212;
      const float dm = tem ? std::hypot(bx - foco.x, bz - foco.z) : 0.f;
      if (deMissao && missoes.marcadorPequeno() && dm < 45.f) seta(bx, (mapa ? mapa->height(bx, bz) : 0.f) + 2.5f, bz, bc);
      if (tem) { const float h = mapa ? mapa->height(bx, bz) : 0; if (!deMissao || !missoes.marcadorPequeno() || dm >= 45.f) DrawCylinder({bx, h, bz}, 1.6f, 1.6f, 70.f, 12, bc); marcX = bx; marcZ = bz; temMarc = true; } else temMarc = false;
    }
    shopping.patio().desenhar(cam, fontes.bold);
    if (shopping.ativo || shopping.lugar[0].ok || shopping.lugar[1].ok) { // o shopping: luz de lâmpada só para o que está lá dentro
      const float lz = shopping.luz(cam.position, dia, hora);
      const auto chao = multidao.chao; luzDentro(true, lz); multidao.chao = nullptr; shopping.desenhar(cam, fontes.bold, player); if (shopping.dentro && !shopping.escondeJogador()) player.draw(dt);
      multidao.chao = chao; luzDentro(false, lz);
    }
    if (!shopping.dentro && jogNaRua) { if (lazer.jogo == Lazer::PESCA) multidao.pega = Multidao::DUAS_MAOS; player.draw(dtJog); dtJog = 0; }
    ModelosCarro::comecarVidros(); // vidros dos carros por último: mostram quem está dentro e o que está atrás
    for (Vehicle *v : cars) if (carroVisivel(*v) && carroDetalhado(*v)) v->drawVidros(phys, carMat);
    if (!semRua) transito.drawVidros(carMat, cam);
    ModelosCarro::fimVidros();
    if (!semRua) dom.drawVidro(cam.position);
    if (!abrigado) clima.desenhar(cam, simT, tc, naCabine ? 2.4f : 0.7f);
    if (tc.night > 0.05f) { // halos: postes e faróis
      Luzes::comecarHalos();
      Luzes::halosDosPostes(luzes, cam, tc.night);
      auto farois = [&](Vector3 p, float yw, CarType ty) {
        const float hl = carSpec(ty).halfL + 0.1f, hw = carSpec(ty).halfW * 0.74f; const bool moto = ty == CarType::MOTO;
        if (Vector3Distance(p, cam.position) > 140.f) return;
        const float sx = std::sin(yw), cz = std::cos(yw); const auto a = (unsigned char)(150.f * tc.night);
        const bool deFrente = (cam.position.x - p.x) * sx + (cam.position.z - p.z) * cz > 0;
        for (float l : {-hw, hw}) {
          if (moto) { if (l > 0) break; l = 0; }
          if (deFrente) Luzes::halo(luzes, cam, {p.x + sx * hl + cz * l, p.y + 0.2f, p.z + cz * hl - sx * l}, 1.3f, Color{255, 240, 205, a});
          else Luzes::halo(luzes, cam, {p.x - sx * hl + cz * l, p.y + 0.2f, p.z - cz * hl - sx * l}, 0.7f, Color{255, 40, 30, a});
        }
      };
      if (const int nf = efeitos.nivel(Efeitos::FEIXE)) { // luz do farol no ar
        const float forca = tc.night * (Luzes::AJUSTE_FEIXE.limpo + Luzes::AJUSTE_FEIXE.chuva * clima.chuva() + Luzes::AJUSTE_FEIXE.neblina * neblina), ate = nf > 1 ? 85.f : 45.f;
        const auto par = [&](Vector3 p, Vector3 f, CarType ty) {
          const float d = Vector3Distance(p, cam.position); if (d > ate) return;
          const CarSpec &e = carSpec(ty); const Vector3 l = Vector3Normalize({f.z, 0, -f.x}), dir = Vector3Normalize({f.x, f.y - 0.05f, f.z}); const float k = forca * std::min(1.f, (ate - d) / 15.f);
          for (const float s : {-e.halfW * 0.74f, e.halfW * 0.74f}) { const bool moto = duasRodas(ty); if (moto && s > 0) break; const float q = moto ? 0.f : s; Luzes::feixe(luzes, cam, {p.x + f.x * e.halfL + l.x * q, p.y + 0.2f + f.y * e.halfL, p.z + f.z * e.halfL + l.z * q}, dir, k); }
        };
        for (int i = 0; i < Traffic::N; ++i) if (const auto k = std::size_t(i); transito.act[k]) par({transito.x[k], transito.y[k], transito.z[k]}, {std::sin(transito.yaw[k]), 0, std::cos(transito.yaw[k])}, transito.type[k]);
        if (ee.estado == Estado::DIRIGINDO && ee.carro && !rig.dentro) par(ee.carro->position(phys), ee.carro->forward(phys), ee.carro->type);
      }
      for (int i = 0; i < Traffic::N; ++i) if (transito.act[std::size_t(i)]) farois({transito.x[std::size_t(i)], transito.y[std::size_t(i)], transito.z[std::size_t(i)]}, transito.yaw[std::size_t(i)], transito.type[std::size_t(i)]);
      if (ee.estado == Estado::DIRIGINDO && ee.carro) { const Vector3 f = ee.carro->forward(phys); farois(ee.carro->position(phys), std::atan2(f.x, f.z), ee.carro->type); }
      Luzes::fimHalos();
    }
    pneus.desenhar(cam, 1.f - 0.8f * tc.night); faiscas.desenhar(); explosoes.desenhar(); if (post.bloom) Poeira::desenhar(cam, sunDir, simT, (1.f - tc.night) * (1.f - clima.chuva()));
    }
    if (camNaSala) {
      rlDrawRenderBatchActive(); if (porOnde) { rlSetMatrixProjection(projCheia); Passagem::inteiro(); }
      Passagem::limparFundo(); if (porOnde) vaoSala.lacrar();
      desenharSala();
    }
    if (ee.estado == Estado::VOANDO) aero.desenharNuvens(cam, tc.horizon, tc.night, simT);
    if (mapa) depura.mundo(pedestres, transito, grafo, policia, procurado, cam.position, tc.night);
    EndMode3D();
    if (posOn) { // efeitos de cinema (só no Alto do PC e no Ultra; ver render/Post)
      Post::raios(post, cam, sunDir, salas.ativa() ? 0.f : 0.42f * (1.f - tc.night) * (1.f - clima.chuva()) * Clamp(sunDir.y * 12.f, 0.f, 1.f) * Clamp(1.35f - sunDir.y, 0.35f, 1.f));
      post.rapido = efeitosReduzidos || ee.estado != Estado::DIRIGINDO || rig.dentro || !ee.carro ? 0.f : Clamp((std::fabs(ee.carro->speed(phys)) - 14.f) / 22.f, 0.f, 1.f);
      post.foco = Vector3Distance(cam.position, cam.target); post.desfoca += ((naCena && !aero.voo.auto_ ? 1.f : 0.f) - post.desfoca) * std::min(1.f, dt * 4.f); if (post.desfoca < 0.01f) post.desfoca = 0;
      Post::end(post, simT);
    }
    if (tFoto > 0 && (tFoto -= dtReal) <= 0) { // foto do celular: a cena já está na tela e os botões ainda não
      rlDrawRenderBatchActive(); Image im = LoadImageFromScreen();
      if (im.data) { ExportImage(im, teste ? TextFormat("%s/foto-%d.png", saida, cel.fotos + 1) :
#if defined(__EMSCRIPTEN__)
        "/foto.png"
#else
        TextFormat("%sfoto-%d.png", Plataforma::pastaGravavel().c_str(), cel.fotos % 20 + 1)
#endif
        ); ImageResize(&im, 320, std::max(1, im.height * 320 / std::max(1, im.width))); cel.descarregar(); cel.miniatura = LoadTextureFromImage(im); ++cel.fotos; UnloadImage(im); }
      tClarao = 0.25f; if (selfie) rig.yaw = girouDe; if (mapa) mapa->busy = true; cel.abrir(Celular::CAMERA); dadosCelular(); cel.montar(dc); if (!teste && !toque.on) EnableCursor();
    }
    Perfil::marca(Perfil::CENA);
    BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi}); // HUD no espaço lógico (ver gUi)
    if (comparar.aberto) PainelEfeitos::desenhar(comparar, efeitos, fontes, uiW(), uiH(), nomeQualidade());
    else { // ================= HUD (ui/HudJogo) =================
      buscaMapa = {procurado.ux, procurado.uz, policia.raio(), procurado.level > 0 && !policia.vendo(), policia.x.data(), policia.z.data(), policia.act.data(), Policia::N};
      const char *dicaPerto = dicaDoQuadro();
      static Minimapa::Ponto pts[Live::MAX_EVENTOS + Moradores::N + 7]; int nPts = 0; // notícias e moradores conhecidos (laranja: já sabe o boato)
      if (!cidade) for (int k = 0; k < nPtsNoticias; ++k) pts[nPts++] = ptsNoticias[k];
      if (culto.achou() && !culto.fora) pts[nPts++] = {culto.onde().x, culto.onde().z, Color{236, 226, 196, 255}};
      if (float x, z; aeroNoMapa(x, z)) pts[nPts++] = {x, z, Color{30, 120, 220, 255}, Minimapa::AVIAO};
      if (!cidade) for (const Vector2 &q : interiores.minhas) if (q.x != 0 || q.y != 0) pts[nPts++] = {q.x, q.y, Color{70, 210, 120, 255}}; // casa e garagem do jogador
      if (temCaso && moradores.pronto) for (int k = 0; k < Moradores::N; ++k) if (const auto q = std::size_t(k); moradores.conhecido[q] || caderno.marcado == k) pts[nPts++] = {moradores.x[q], moradores.z[q], caderno.marcado == k ? Color{232, 96, 190, 255} : moradores.jogo.m[q].sabe ? Color{255, 150, 40, 255} : Color{240, 240, 240, 255}};
      if (salas.ativa() && !dicaPerto) dicaPerto = ""; // na sala, nada de "falar com" quem está na rua, atrás da parede
      const char *legTxt[Voz::SIMULTANEAS]{}; int legDono[Voz::SIMULTANEAS]{}, nLeg = 0; // falas que se ouvem de quem não tem balão na tela (atrás da câmera, do outro lado da parede)
      { const char *tx[Voz::SIMULTANEAS]; const int n = voz.tocando(tx, legDono); for (int k = 0; k < n; ++k) if (!Baloes::naTela(legDono[k]) && (legDono[k] < 3000 || legDono[k] >= 4000 || dialogoT <= 0)) legTxt[nLeg++] = tx[k]; } Baloes::nVistos = 0;
      const HudJogo::Ctx hc{fontes, phys, player, ee, mapa.get(), transito, pedestres, grafo, missoes, taxi, guia, lugaresIdx, npcs,
                            procurado, tc, toque, visitado, hora, dia, simT, dt, reacao.mostrado, yaw, debugHud, comSombra, temMissoes, temMarc,
                            marcX, marcZ, nVisitados, cardLugar, cardT, toast, toastT, dialogo, dialogoT, guiaAberto, guiaTopo, guiaSel,
                            gpsLugar, foco, testeMapa && (fotoAlto || fotoCarros || fotoPolicia), rua, sizeof rua, ruaT, pts, nPts,
                            vida, dicaPerto,
                            vendoTv ? nullptr : salas.ativa() ? salas.de().nome : shopping.nome() ? shopping.nome() : interiores.dentroDe() ? interiores.dentroDe() : parques.dentroDe(), salas.ativa() ? salas.de().classe : shopping.nome() ? shopping.nomeAndar() : interiores.dentroDe() ? interiores.tipoDentro() : "Parque",
                            salas.ativa() ? nullptr : policia.aviso(), procurado.level > 0 && !policia.vendo(), &buscaMapa, divida, clima.chuva(), fome.nivel, comandosDoQuadro(), carona.etapa != Carona::NADA ? carona.linha() : trab.linha(), legTxt, naCena ? 0 : nLeg};
      const bool falaPorCima = cardT > 0; // com o nome do lugar na tela, a fala fica por cima dele
      if (mapa && !salas.ativa() && !naCena) depura.tela(fontes.bold, pedestres, transito, policia, procurado, cam, gUi, uiW(), uiH());
      if (salas.ativa()) salas.baloes.desenhar(fontes.bold, cam, gUi, uiW(), uiH());
      else if (shopping.dentro) shopping.gente.baloes.desenhar(fontes.bold, cam, gUi, uiW(), uiH());
      else if (!naCena && !falaPorCima) { if (toastT <= 0) /* o aviso verde e o balão caem no mesmo lugar da tela */ eventos.baloes.desenhar(fontes.bold, cam, gUi, uiW(), uiH()); (interiores.atual() ? convivio.baloes : vidaRua.baloes).desenhar(fontes.bold, cam, gUi, uiW(), uiH()); }
      if (shopping.patio().ok() && !shopping.dentro && !salas.ativa()) shopping.patio().baloes.desenhar(fontes.bold, cam, gUi, uiW(), uiH()); // além dos da rua: o pátio existe o tempo todo, mesmo com o jogador longe dele
      if (temCaso && !naCena && !caderno.aberto() && !salas.ativa()) caderno.nomes(moradores, fontes, cam, gUi, uiW(), uiH());
      if (!naCena) reacao.desenhar(fontes, uiW(), uiH(), Plataforma::celular(), efeitosReduzidos);
      if (shopping.telaPropria()) shopping.hud(fontes, uiW(), uiH(), toque.on || Plataforma::celular());
      if (!aero.voo.auto_ && !shopping.telaPropria() && !lazer.ocupado()) HudJogo::desenhar(hc); // na poltrona, só o filme e a legenda
      if (char ft[48]; rotHud.ligado && rotHud.confere(ft, sizeof ft, voz.falando(RoteiroHud::DONO))) std::snprintf(fotoHud, sizeof fotoHud, "%s", ft);
      cemiterio.hud(fontes, uiW(), uiH(), quedas);
      if (!naCena || aero.voo.auto_) aero.hud(fontes, uiW(), uiH(), toque.on || Plataforma::celular());
      if (!naCena && !guiaAberto && ee.estado == Estado::DIRIGINDO && !pedalada(ee.carro->type)) radio.desenhar(fontes, uiW(), toque.tRadio, toque.on || Plataforma::celular());
      if (!naCena && falaPorCima && !salas.ativa()) (interiores.atual() ? convivio.baloes : vidaRua.baloes).desenhar(fontes.bold, cam, gUi, uiW(), uiH());
      if (temCaso && !naCena && !guiaAberto) { const bool cel = Plataforma::celular(); caderno.cartao(moradores, fontes, foco.x, foco.z, 14, !temMissoes ? 14.f : cel ? 128.f : 92.f, cel ? 210.f : 300.f); }
      CenaReal::desenharCartao(noticias, foco.x, foco.z, fontes, uiW(), uiH());
    }
    if (temCaso && caderno.aberto()) caderno.desenhar(moradores, fontes, uiW(), uiH(), Plataforma::celular());
    else if (toque.on && !comparar.aberto) ToqueUi::desenhar(toque, fontes.bold, guiaAberto && Plataforma::celular());
    if (depurar) Hud::texto(fontes.reg, TextFormat("%d fps", GetFPS()), uiW() * 0.5f - 14.f, 4.f, 9, Color{230, 230, 230, 150}, false); // quadros por segundo (celular)
    if (depurar) { // ---- DIAGNÓSTICO: no Android 11+ a pasta do log fica escondida; aqui o jogador vê (e tira print) do essencial ----
      const Vector2 m = Vector2Scale(GetMousePosition(), 1.f / gUi);
      if (IsKeyPressed(KEY_F4) || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && m.y < 24.f && std::fabs(m.x - uiW() * 0.5f) < 40.f)) diagOn = !diagOn;
      if (diagOn) {
        const float x = 8.f, w = uiW() - 16.f, tam = 8.f, lh = 9.5f;
        const int n = Log::nDiag();
        Hud::cartao(x, 26.f, w, 46.f + lh * float(n), 225);
        float y = 31.f;
        Hud::texto(fontes.bold, "DIAGNOSTICO - tire um print e mande (toque no fps para fechar)", x + 6, y, 9, Color{255, 212, 0, 255}, false); y += 12.f;
        Hud::texto(fontes.reg, TextFormat("versao %s | tela %dx%d | qualidade %d | %d fps | quadro %.1f ms | auto %d", ATJ_VERSAO, GetScreenWidth(), GetScreenHeight(), qualidade, GetFPS(), double(GetFrameTime() * 1000.f), ritmo.nivel()), x + 6, y, tam, WHITE, false); y += lh;
        { static char pb[256]; Hud::texto(fontes.reg, Perfil::linha(pb, sizeof pb), x + 6, y, tam, Color{160, 220, 255, 255}, false); } y += lh + 3.f;
        for (int i = 0; i < n; ++i, y += lh) {
          const char *l = Log::diag(i);
          const Color c = l[0] == 'E' && l[1] == 'R' ? Color{255, 110, 110, 255} : l[0] == 'A' && l[1] == 'V' ? Color{255, 200, 90, 255} : Color{220, 220, 220, 255};
          Hud::texto(fontes.reg, l, x + 6, y, tam, c, false);
        }
      }
    }
    if (const bool preso = pena.estado == Pena::CUMPRINDO; preso || hosp.estado == Hospital::INTERNADO) { // os dias passando
      const int total = preso ? pena.dias : hosp.dias; const float foram = preso ? pena.passaram : hosp.passaram;
      DrawRectangleRec({-2, -2, uiW() + 4, uiH() + 4}, Color{8, 12, 18, 170}); const char *a = TextFormat("Dia %d de %d", std::min(total, 1 + int(foram / 24.f)), total), *b = TextFormat("%02d:%02d", int(hora), int(hora * 60.f) % 60);
      Hud::texto(fontes.bold, a, uiW() * 0.5f - Hud::largura(fontes.bold, a, 24) * 0.5f, uiH() * 0.36f, 24, WHITE, false); Hud::texto(fontes.bold, b, uiW() * 0.5f - Hud::largura(fontes.bold, b, 52) * 0.5f, uiH() * 0.44f, 52, Color{255, 212, 0, 255}, false);
    } else if (hosp.estado == Hospital::CAINDO) DrawRectangleRec({-2, -2, uiW() + 4, uiH() + 4}, Color{90, 10, 14, 60});
    cel.desenhar(dc, fontes, uiW(), uiH(), Plataforma::celular()); treino.hud(fontes, uiW(), uiH()); lazer.hud(fontes, uiW(), uiH(), toque.on || Plataforma::celular()); notebook.desenhar(prog, fontes, uiW(), uiH(), simT); bar.desenhar(fontes, uiW(), uiH(), dinheiro, toque.on || Plataforma::celular());
    if (tClarao > 0) { DrawRectangleRec({-2, -2, uiW() + 4, uiH() + 4}, Color{255, 255, 255, (unsigned char)(std::min(1.f, tClarao * 4.f) * (efeitosReduzidos ? 60.f : 200.f))}); tClarao -= dtReal; }
    listaCid.desenhar(fontes, uiW(), uiH(), nLista, [&](int i) { return viagem.nomeDe(daLista[i]); }, [&](int i) { return aero.listaBrasil ? aero.combustivel(daLista[i]) : viagem.preco(daLista[i]); });
    painel.desenhar(fontes, uiW(), uiH(), Plataforma::celular());
    trans.desenhar(fontes, uiW(), uiH());
    EndMode2D();
    Perfil::marca(Perfil::HUD);
    EndDrawing();
    Perfil::marca(Perfil::TELA);

    // ---- som (só números atômicos para a thread de áudio) ----
    Som::quadro(GetFrameTime());
    Som::update(ee.estado == Estado::DIRIGINDO ? ee.carro->speed(phys) : 0.f, std::max(0.f, in.fwd), ee.estado == Estado::DIRIGINDO,
                menorSirene(procurado.level > 0 ? transito.nearestPolice(foco.x, foco.z) : -1.f, ee.estado == Estado::DIRIGINDO && trab.sirene() && ee.carro->type == CarType::AMBULANCIA ? 6.f : socorro.sirene(transito, foco.x, foco.z)), !teste && (IsKeyDown(KEY_H) || pad.buzina || toque.buzina || transito.buzinando > 0 || shopping.patio().buzina > 0),
                ee.carro ? timbreDe(ee.carro->type) : Som::Timbre{});
    Som::mata(std::max(naMata, salas.cidadeVive() && !shopping.dentro ? regioes.mata : 0.f)); Som::helice(policia.helice(foco.x, foco.z));
    Som::ambiente(ee.estado == Estado::DIRIGINDO || player.agua > 0.1f ? 0.f : player.speed, tc.night > 0.5f);

    // ---- fotos do teste (o PNG é gravado fora da medição de tempo) ----
    { // ATJ_FOTO_EM=2,12: capturas da tela nesses segundos do teste (tela-2.png, tela-12.png) — para comparar o HUD
      if (fotoHud[0]) { screenshot(saida, fotoHud); fotoHud[0] = 0; fotoNoQuadro = true; }
      const char *demo = std::getenv("ATJ_DEMO");
      if (demo && !teste && proxFoto < nFotoEm && simT >= fotoEm[proxFoto]) { screenshot(demo, TextFormat("jogo-%d.png", int(fotoEm[proxFoto]))); if (++proxFoto == nFotoEm) break; }
      static float fv[2]; static int nf = -1, kf = 0; // ATJ_FILME=inicio,passo: uma captura a cada `passo` segundos (até 40), para ver o movimento
      if (nf < 0) { const char *q = teste ? std::getenv("ATJ_FILME") : nullptr; nf = q ? std::sscanf(q, "%f,%f", fv, fv + 1) : 0; }
      if (nf == 2 && kf < 40 && simT >= fv[0] + fv[1] * float(kf)) { screenshot(saida, TextFormat("filme-%02d.png", kf++)); fotoNoQuadro = true; }
      if (teste && proxFoto < nFotoEm && simT >= fotoEm[proxFoto]) { screenshot(saida, TextFormat("tela-%d.png", int(fotoEm[proxFoto]))); ++proxFoto; fotoNoQuadro = true; }
    }
    if (atropelo.ligado && atropelo.fotoAgora()) { screenshot(saida, atropelo.foto); fotoNoQuadro = true; }
    if (rotRadio.pronta) { screenshot(saida, rotRadio.foto); rotRadio.pronta = false; fotoNoQuadro = true; }
    if (rotPas.pronta) { screenshot(saida, rotPas.foto); rotPas.pronta = false; fotoNoQuadro = true; }
    if (rotViagem.pronta) { screenshot(saida, rotViagem.foto); rotViagem.pronta = false; fotoNoQuadro = true; }
    if (rotAero.pronta) { screenshot(saida, rotAero.foto); rotAero.pronta = false; fotoNoQuadro = true; }
    if (rotIgreja.pronta) { screenshot(saida, rotIgreja.foto); rotIgreja.pronta = false; fotoNoQuadro = true; }
    if (rotShop.pronta) { screenshot(saida, rotShop.foto); rotShop.pronta = false; fotoNoQuadro = true; }
    if (rotConv.pronta) { screenshot(saida, rotConv.foto); rotConv.pronta = false; fotoNoQuadro = true; }
    if (rotCasas.pronta) { screenshot(saida, rotCasas.foto); rotCasas.pronta = false; fotoNoQuadro = true; }
    if (rotCol.pronta) { screenshot(saida, rotCol.foto); rotCol.pronta = false; fotoNoQuadro = true; }
    if (rotEve.pronta) { screenshot(saida, rotEve.foto); rotEve.pronta = false; fotoNoQuadro = true; }
    if (rotEvo.pronta) { screenshot(saida, rotEvo.foto); rotEvo.pronta = false; fotoNoQuadro = true; }
    if (rotQueda.pronta) { screenshot(saida, rotQueda.foto); rotQueda.pronta = false; fotoNoQuadro = true; }
    if (rotInsp.hora()) { screenshot(saida, rotInsp.foto); rotInsp.pronta = rotInsp.temCam = false; fotoNoQuadro = true; }
    if (rotNado.pronta) { screenshot(saida, rotNado.foto); rotNado.pronta = false; fotoNoQuadro = true; }
    if (rotPre.pronta) { screenshot(saida, rotPre.foto); rotPre.pronta = false; fotoNoQuadro = true; }
    if (rotJog.pronta) { screenshot(saida, rotJog.foto); rotJog.pronta = false; fotoNoQuadro = true; }
    if (rotRoca.pronta) { screenshot(saida, rotRoca.foto); rotRoca.pronta = false; fotoNoQuadro = true; }
    if (rotLazer.pronta) { screenshot(saida, rotLazer.foto); rotLazer.pronta = false; fotoNoQuadro = true; }
    if (rotBar.pronta) { screenshot(saida, rotBar.foto); rotBar.pronta = false; fotoNoQuadro = true; }
    if (rotProg.pronta) { screenshot(saida, rotProg.foto); rotProg.pronta = false; fotoNoQuadro = true; }
    if (rotCarona.pronta) { screenshot(saida, rotCarona.foto); rotCarona.pronta = false; fotoNoQuadro = true; }
    if (rotTrab.pronta) { screenshot(saida, rotTrab.foto); rotTrab.pronta = false; fotoNoQuadro = true; }
    if (rotImo.pronta) { screenshot(saida, rotImo.foto); rotImo.pronta = false; fotoNoQuadro = true; }
    if (rotPri.pronta) { screenshot(saida, rotPri.foto); rotPri.pronta = false; fotoNoQuadro = true; }
    if (rotHosp.pronta) { screenshot(saida, rotHosp.foto); rotHosp.pronta = false; fotoNoQuadro = true; }
    if (rotCel.pronta) { screenshot(saida, rotCel.foto); rotCel.pronta = false; fotoNoQuadro = true; }
    if (rotPol.pronta) { screenshot(saida, rotPol.foto); rotPol.pronta = false; fotoNoQuadro = true; }
    if (briga.pronta) { screenshot(saida, briga.foto); briga.pronta = false; fotoNoQuadro = true; }
    if (rotPed.pronta) { screenshot(saida, rotPed.foto); rotPed.pronta = false; fotoNoQuadro = true; }
    if (rotObj.pronta) { screenshot(saida, rotObj.foto); rotObj.pronta = false; fotoNoQuadro = true; }
    if (tombos.pronta) { screenshot(saida, tombos.foto); tombos.pronta = false; fotoNoQuadro = true; }
    if (batidas.pronta) { screenshot(saida, batidas.foto); batidas.pronta = false; fotoNoQuadro = true; }
    if (lojas.ligado && lojas.pronta) { screenshot(saida, lojas.foto); fotoNoQuadro = true; }
    if (roteiroCaso.ligado && roteiroCaso.pronta) { screenshot(saida, roteiroCaso.foto); roteiroCaso.pronta = false; fotoNoQuadro = true; }
    if (lugares.pronta) { screenshot(saida, lugares.foto); lugares.pronta = false; fotoNoQuadro = true; }
    if (fotoEtapa) { screenshot(saida, TextFormat(balcaoT > 0 ? "etapa-%02d-%d-balcao%d.png" : "etapa-%02d-%d.png", missoes.missao() + 1, missoes.etapa(), balcao)); fotoNoQuadro = true; }
    if (fotoAviao) { screenshot(saida, TextFormat("aviao-%d.png", fotoAviao)); fotoAviao = 0; fotoNoQuadro = true; }
    if (testeMissoes && missoes.cena()) { // uma foto por fala de cada conversa da história
      static int fm = -1, fe = -1, fl = -1; const Dialogo &d = *missoes.cena();
      if (d.tempo() > 1.2f && (fm != missoes.missao() || fe != missoes.etapa() || fl != d.linha()) && (d.linha() < 2 || missoes.mesa())) { fm = missoes.missao(); fe = missoes.etapa(); fl = d.linha(); screenshot(saida, TextFormat("cena-%02d-%d-%d.png", fm + 1, fe, fl)); fotoNoQuadro = true; }
    }
    if (fotoPessoaAgora) { screenshot(saida, TextFormat("pessoas-%d.png", fotoPessoa++)); fotoNoQuadro = true; }
    if (fotoIntAgora) { screenshot(saida, TextFormat("interior-%d.png", fotoInt++)); fotoNoQuadro = true; }
    if (fotoPqAgora) { screenshot(saida, TextFormat("parque-%d.png", fotoPq++)); fotoNoQuadro = true; }
    if (fotoNoticiaAgora) { screenshot(saida, TextFormat("noticia-%d-%d.png", fotoNoticia, int(noticias.eventos[std::size_t(fotoNoticia)].tipo))); fotoNoQuadro = true; fotoNoticiaAgora = false; }
    if (fotoAlto) { shotAlto = true; screenshot(saida, "mapa-alto.png"); fotoNoQuadro = true; }
    if (fotoCarros) { shotCarros = true; screenshot(saida, "carros.png"); fotoNoQuadro = true; }
    if (teste && !shot0 && simT > scriptStart + 1.1f && ee.estado == Estado::APE && !entrou) { shot0 = true; screenshot(saida, "andando.png"); fotoNoQuadro = true; }
    if (teste && !shot1 && tDrive > 2.0f) { shot1 = true; screenshot(saida, "dirigindo.png"); fotoNoQuadro = true; }
    if (teste && !shotCurva && tDrive > 3.95f) { shotCurva = true; screenshot(saida, "curva.png"); fotoNoQuadro = true; }
    if (teste && !shotMonta && ee.estado == Estado::ENTRANDO && (tMonta += dt) > 0.45f) { shotMonta = true; screenshot(saida, "entrando.png"); fotoNoQuadro = true; }
    if (teste && saiu && !shot2) { shot2 = true; screenshot(saida, "saiu.png"); fotoNoQuadro = true; if (testeMapa && !rotShop.ligado) { procurado.impor(2); tPerseg = simT; } }
    if (testeMapa && tPerseg > 0) { maxPolicia = std::max(maxPolicia, transito.police()); minDistPolicia = std::min(minDistPolicia, transito.nearestPolice(foco.x, foco.z)); }
    if (testeMapa) { maxTransito = std::max(maxTransito, transito.active()); maxPedestres = std::max(maxPedestres, pedestres.active()); }
    if (fotoLugarAgora) {
      screenshot(saida, TextFormat("%02d-%s%s.png", fotoI + 1, guia.lugares[std::size_t(fotoI)].id.c_str(), fotoFase ? "-rua" : ""));
      std::printf("foto %02d %s%s\n", fotoI + 1, guia.lugares[std::size_t(fotoI)].id.c_str(), fotoFase ? " (rua)" : ""); std::fflush(stdout);
      fotoNoQuadro = true;
      if (fotoFase == 0) { fotoFase = 1; fotoEspera = 2.0f; } else { fotoFase = 0; ++fotoI; fotoEspera = 0; }
    }
    if (fotoPolicia) { shotPolicia = true; screenshot(saida, "policia.png"); fotoNoQuadro = true; }

    tempo.desenhou();
    // ---- medições do teste: quadros normais (sem bloco do mapa entrando/saindo) ----
    const double cpu = (GetTime() - t0) * 1000.0;
    const bool carregou = (mapa && mapa->busy) || aero.campo.carregou;
    if (teste && frames == 55) Alloc::vigiarDriver();
    if (++frames > 60) {
      if (carregou) ++carregando;
      else {
        allocLoop += Alloc::count() - a0; poolLoop += Alloc::poolHits() - p0;
        if (rastrear && Alloc::count() != a0 && nRastro++ < 25) std::printf("[aloc] quadro %d simT %.1f: %llu (missao %d etapa %d tipo %d, estado %d, taxi %d)\n", frames, simT, (unsigned long long)(Alloc::count() - a0), missoes.missao(), missoes.etapa(), missoes.tipoEtapa(), int(ee.estado), int(taxi.estado));
        if (rastrear && Alloc::count() != a0 && nRastro <= 25) { std::fflush(stdout); Alloc::mostrarQuadro(); }
        if (!fotoNoQuadro) { cpuSum += cpu; cpuMax = std::max(cpuMax, cpu); ++medidos; }
      }
    }
    { static const int qr = std::getenv("ATJ_RASTREAR_QUADRO") ? std::atoi(std::getenv("ATJ_RASTREAR_QUADRO")) : 200;
      if (frames == qr) Alloc::arm(20); } // diagnóstico opcional (ATJ_RASTREAR=1): pilhas das alocações a partir do quadro qr
    fotoNoQuadro = false;
    if (teste && (simT >= testeSeg || atropelo.fim || batidas.fim || tombos.fim || rotObj.fim || rotPed.fim || briga.fim || (rotPol.fim && !rotPol.pronta) || rotCel.fim || rotNpc.fim || medida.fim || (rotHosp.fim && !rotHosp.pronta) || (rotPri.fim && !rotPri.pronta) || (rotImo.fim && !rotImo.pronta) || (rotTrab.fim && !rotTrab.pronta) || (rotCarona.fim && !rotCarona.pronta) || (rotProg.fim && !rotProg.pronta) || (rotBar.fim && !rotBar.pronta) || (rotLazer.fim && !rotLazer.pronta) || (rotRoca.fim && !rotRoca.pronta) || (rotJog.fim && !rotJog.pronta) || (rotPre.fim && !rotPre.pronta) || rotSob.fim || rotRel.fim || rotHud.fim || (rotNado.fim && !rotNado.pronta) || (rotInsp.fim && !rotInsp.pronta) || (rotQueda.fim && !rotQueda.pronta) || (rotEvo.fim && !rotEvo.pronta) || (rotEve.fim && !rotEve.pronta) || (rotCol.fim && !rotCol.pronta) || (rotCasas.fim && !rotCasas.pronta) || (rotConv.fim && !rotConv.pronta) || (rotShop.fim && !rotShop.pronta) || (rotIgreja.fim && !rotIgreja.pronta) || (rotAero.fim && !rotAero.pronta) || (rotViagem.fim && !rotViagem.pronta) || (rotPas.fim && !rotPas.pronta) || (rotRadio.fim && !rotRadio.pronta) || movimento.fim || (roteiroCaso.ligado && roteiroCaso.fim && !roteiroCaso.pronta))) break;
    if (testeMissoes && (missoes.terminou() || missoes.missao() >= missaoAte) && (fimT += dt) > 2.f) { screenshot(saida, "fim.png"); break; }
  }

  salvarJogo(); tempo.resumo();

  if (teste) std::printf("vozes: %d falas com som, %d só com legenda (longe, sem vaga ou sem gravação)\n", voz.tocadas, voz.mudas);
  int code = 0;
  if (lojas.ligado) code = lojas.resumo();
  else if (lugares.ligado) code = lugares.resumo();
  else if (roteiroCaso.ligado) code = roteiroCaso.resumo(moradores);
  else if (batidas.ligado) code = batidas.resumo();
  else if (briga.ligado) code = briga.resumo();
  else if (rotRadio.ligado) code = rotRadio.resumo();
  else if (rotPas.ligado) code = rotPas.resumo();
  else if (rotViagem.ligado) code = rotViagem.resumo();
  else if (rotAero.ligado) code = rotAero.resumo();
  else if (rotIgreja.ligado) code = rotIgreja.resumo();
  else if (rotShop.ligado) code = rotShop.resumo();
  else if (rotConv.ligado) code = rotConv.resumo();
  else if (rotCasas.ligado) code = rotCasas.resumo();
  else if (rotCol.ligado) code = rotCol.resumo();
  else if (rotEve.ligado) code = rotEve.resumo();
  else if (rotEvo.ligado) code = rotEvo.resumo();
  else if (rotQueda.ligado) code = rotQueda.resumo();
  else if (rotInsp.ligado) code = rotInsp.resumo();
  else if (rotNado.ligado) code = rotNado.resumo();
  else if (rotRoca.ligado) code = rotRoca.resumo();
  else if (rotJog.ligado) code = rotJog.resumo();
  else if (rotPre.ligado) code = rotPre.resumo();
  else if (rotHud.ligado) code = rotHud.resumo();
  else if (rotRel.ligado) code = rotRel.resumo();
  else if (rotSob.ligado) code = rotSob.resumo();
  else if (rotLazer.ligado) code = rotLazer.resumo();
  else if (rotBar.ligado) code = rotBar.resumo();
  else if (rotProg.ligado) code = rotProg.resumo();
  else if (rotCarona.ligado) code = rotCarona.resumo();
  else if (rotTrab.ligado) code = rotTrab.resumo();
  else if (rotImo.ligado) code = rotImo.resumo();
  else if (rotPri.ligado) code = rotPri.resumo();
  else if (rotHosp.ligado) code = rotHosp.resumo();
  else if (rotCel.ligado) code = rotCel.resumo();
  else if (medida.ligado) code = medida.resumo();
  else if (rotNpc.ligado) code = rotNpc.resumo();
  else if (rotPol.ligado) code = rotPol.resumo();
  else if (rotObj.ligado) code = rotObj.resumo();
  else if (rotPed.ligado) code = rotPed.resumo();
  else if (tombos.ligado) code = tombos.resumo();
  else if (movimento.ligado) code = movimento.resumo(pedestres, vidaRua.trabalhos);
  else if (atropelo.ligado) code = atropelo.resumo(pedestres, socorro);
  else if (teste) {
    medidos = std::max(1, medidos);
    std::printf("\n=== TESTE (C++%s) ===\n", testeMapa ? ", mapa real de Jundiai" : ", cidade de teste");
    if (mapa) std::printf("mapa: %d blocos · %d prédios · %d ruas (quadros com bloco entrando/saindo: %d)\n", mapa->chunks(), mapa->buildings(), mapa->roads(), carregando);
    std::printf("quadros: %d · tempo médio do quadro: %.2f ms · pior: %.2f ms\n", frames, cpuSum / medidos, cpuMax);
    { static char pb[512]; std::printf("%s\n", Perfil::linha(pb, sizeof pb)); std::printf("%s\n", Perfil::piores(pb, sizeof pb)); }
    std::printf("entrou no carro: %s · saiu do carro: %s · velocidade máx: %.0f km/h · distância do carro: %.1f m\n", entrou ? "sim" : "NAO", saiu ? "sim" : "NAO", maxSpeed, maxDist);
    if (testeMapa) std::printf("altura máxima do veículo sobre o relevo: %.1f m\n", double(maxAlto));
    std::printf("alocações no SISTEMA nos quadros normais (depois do aquecimento): %llu · do driver de vídeo por software: %llu · blocos do pool reaproveitados: %.1f por quadro\n", (unsigned long long)allocLoop, (unsigned long long)Alloc::driver(), double(poolLoop) / medidos);
    const bool mapaOk = !testeMapa || (mapa && mapa->buildings() > 500 && mapa->roads() > 100);
    const bool vidaOk = !testeMapa || (maxTransito >= 8 && maxPedestres >= 8 && maxPolicia >= 1);
    if (testeMapa) std::printf("vida na rua: %d conversas entre pedestres, %d reações ao jogador, %d no celular, %d entraram em lojas\n", vidaRua.conversas, vidaRua.reacoes, vidaRua.celulares, vidaRua.visitas);
    if (testeMapa) std::printf("trânsito (máx): %d · pedestres (máx): %d · viaturas na perseguição: %d · viatura mais perto: %.0f m\n", maxTransito, maxPedestres, maxPolicia, minDistPolicia);
    if (testeMapa) std::printf("mapa real carregado: %s\n", mapaOk ? "sim" : "NAO");
    float ligeiro = carSpec(car.type).vMax > 0 ? std::min(40.f, carSpec(car.type).vMax * 3.6f * 0.65f) : 40.f; // bicicleta e trator nunca chegam a 40 km/h
    if (carSpec(car.type).massKg > 5000) ligeiro = 28.f; // o caminhão tem só 5 s de pista no roteiro
    code = (entrou && saiu && maxDist > 10 && maxSpeed > ligeiro && maxAlto < 6 && allocLoop == 0 && mapaOk && vidaOk) ? 0 : 1;
    if (testeMissoes) {
      std::printf("missões: %d/%d concluídas · terminou o jogo: %s · lugares do Guia achados: %d/%d · corridas de táxi: %d · dinheiro: %s\n",
                  missoes.missao(), missoes.total(), missoes.terminou() ? "sim" : "NAO", lugaresIdx.found(), int(guia.lugares.size()), taxi.corridas, Hud::reais(dinheiro));
      code = ((missoes.terminou() || missoes.missao() >= missaoAte) && allocLoop == 0) ? 0 : 1;
    }
    if (rotInsp.observa) rotInsp.resumo();
    std::printf("%s\n", code == 0 ? "APROVADO" : "REPROVADO");
  }
  calcadas.parar();
  explosoes.fechar(); objetos.descarregar(); notebook.sim.descarregar(); transito.unload(); pedestres.unload(); sinais.descarregar(); clima.descarregar();
  for (Texture2D &t : signTex) UnloadTexture(t);
  pedreira.descarregar(phys); vidaRoca.descarregar(phys); mapa.reset();
  ModelosCarro::descarregar();
  player.unload();
  if (!usaMapa) world.unload();
  gente.unload();
  multidao.unload(); elenco.unload(); acessorios.unload();
  Ceu::unload(ceu); Luzes::unload(luzes);
  serra.descarregar(); bichos.descarregar(); pets.descarregar(); policia.descarregar();
  UnloadShader(fog.sh); UnloadShader(fog.depth); UnloadShader(ramos.sh); Materiais::soltar(); Post::unload(post); Ambiente::soltar(ambiente); Shadow::unload(sombra); Manchas::unload(manchas); pneus.soltar(); Hud::unload(fontes);
  cemiterio.descarregar(); eventos.descarregar(phys); colecao.descarregar(); lazer.descarregar(); salas.descarregar(phys); shopping.descarregar(phys); cel.descarregar(); amb.descarregar(); culto.descarregar(); socorroRua.descarregar(); prisaoRua.descarregar(); aero.descarregar(phys); radio.descarregar();
  voz.descarregar(); Som::shutdown();
  noticias.parar(); // antes do Http::shutdown (a thread pode estar baixando)
  Http::shutdown();
  CloseWindow();
  Log::encerrar();
  return code;
}
