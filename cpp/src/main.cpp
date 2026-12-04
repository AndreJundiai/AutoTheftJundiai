// Auto Theft Jundiaí — versão C++.
// Laço: entrada → máquina entrar/sair → física em passo fixo (Jolt) → mapa em blocos (threads) → câmera →
// desenho (raylib, shader de névoa) → HUD. Nada aloca dentro do laço nos quadros normais (provado nos testes);
// só os quadros em que um bloco do mapa entra/sai alocam (é carregamento) — o teste os separa.
//
// Modos:
//   atj                    mapa real de Jundiaí (Overture + relevo), começa no Dom Olívio
//   atj --cidade-teste     cidade de teste (sem internet)
//   atj --teste N pasta    roteiro automático na cidade de teste (determinístico, sem internet)
//   atj --teste-mapa N p.  roteiro automático no MAPA REAL (precisa de internet na 1ª vez; depois usa o cache)
//   atj --teste-dados      confere a leitura dos dados do mapa (sem janela)
#include "raylib.h"
#include "raymath.h"
#include "core/AllocCounter.hpp"
#include "core/EventBus.hpp"
#include "physics/Physics.hpp"
#include "world/World.hpp"
#include "map/MapConfig.hpp"
#include "map/Projection.hpp"
#include "map/Streamer.hpp"
#include "map/Terrain.hpp"
#include "render/Fog.hpp"
#include "render/Post.hpp"
#include "render/Hud.hpp"
#include "render/Shadow.hpp"
#include "render/Timecyc.hpp"
#include "game/Player.hpp"
#include "game/Vehicle.hpp"
#include "game/EnterExit.hpp"
#include "game/Guia.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "ai/Peds.hpp"
#include "game/Missions.hpp"
#include "game/PlacesIndex.hpp"
#include "game/Taxi.hpp"
#include "game/NamedNpcs.hpp"
#include "net/Http.hpp"
#include "platform/Plataforma.hpp"
#include "audio/Som.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <array>

using JPH::RVec3;

int testeDados(); // tools/TesteDados.cpp

/** Arquivo de dados: no PC em assets/ ao lado do executável (jogo empacotado) ou na pasta do repositório; no celular, dentro do APK. */
static std::string arquivo(const char *nome, const char *pastaRepo) { return Plataforma::arquivoDados(nome, pastaRepo); }

// Escala da interface: no celular a tela tem muitos pixels (ex.: 2400×1080) e o HUD foi desenhado para ~720 de altura;
// o HUD é desenhado num espaço lógico (uiW × uiH) ampliado por gUi. No PC gUi = 1 (nada muda).
static float gUi = 1.f;
static float uiW() { return float(GetScreenWidth()) / gUi; }
static float uiH() { return float(GetScreenHeight()) / gUi; }

// Entrada de um quadro (teclado ou roteiro de teste): o resto do jogo não sabe de onde veio.
struct FrameInput { float fwd = 0, side = 0; bool run = false, pressE = false, handbrake = false; float lookYaw = 0, lookPitch = 0; };

static FrameInput keyboardInput() {
  FrameInput in;
  in.fwd = float(IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) - float(IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN));
  in.side = float(IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - float(IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT));
  in.run = IsKeyDown(KEY_LEFT_SHIFT);
  in.pressE = IsKeyPressed(KEY_E) || IsKeyPressed(KEY_F);
  in.handbrake = IsKeyDown(KEY_SPACE);
  const Vector2 md = GetMouseDelta();
  in.lookYaw = -md.x * 0.0035f; in.lookPitch = md.y * 0.0025f;
  return in;
}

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

/**
 * MINIMAPA (canto inferior esquerdo): ruas reais carregadas girando com a câmera (frente = para cima), jogador no
 * centro, viaturas piscando vermelho/azul, destino amarelo (preso na borda se longe). Só desenho: sem alocação.
 */
/** Corta o segmento p→q ao círculo (centro c, raio R). false se ficar todo de fora. */
static bool cortaCirculo(Vector2 &p, Vector2 &q, Vector2 c, float R) {
  const float dx = q.x - p.x, dy = q.y - p.y, fx = p.x - c.x, fy = p.y - c.y;
  const float A = dx * dx + dy * dy, B = 2 * (fx * dx + fy * dy), C = fx * fx + fy * fy - R * R;
  if (A < 1e-6f) return C <= 0;
  const float disc = B * B - 4 * A * C;
  if (disc <= 0) return false;
  const float sq = std::sqrt(disc), t0 = std::fmax(0.f, (-B - sq) / (2 * A)), t1 = std::fmin(1.f, (-B + sq) / (2 * A));
  if (t0 >= t1) return false;
  const Vector2 a{p.x + dx * t0, p.y + dy * t0}, b{p.x + dx * t1, p.y + dy * t1};
  p = a; q = b; return true;
}
/** Minimapa REDONDO (como o do jogo JS): ruas reais girando com a câmera, viaturas piscando, alvo e destino. */
static void minimapa(const RoadGraph &g, const Traffic &tr, float px, float pz, float yaw, float heading, bool temMarc, float mx, float mz, float simT) {
  const float R = 105.f, cx = 18 + R, cy = uiH() - 30.f - R;
  const float k = R / 240.f, cs = std::cos(yaw), sn = std::sin(yaw);
  auto tela = [&](float x, float z) { const float dx = x - px, dz = z - pz; return Vector2{cx + (dx * cs - dz * sn) * k, cy + (dx * sn + dz * cs) * k}; };
  const Vector2 C{cx, cy};
  DrawCircleV({cx + 2, cy + 3}, R + 4, Color{0, 0, 0, 90});
  DrawCircleV(C, R, Color{32, 44, 40, 235});
  for (const RoadGraph::Edge &e : g.edges) {
    const RoadGraph::Node &A = g.nodes[e.a], &B = g.nodes[e.b];
    if (std::fabs(A.x - px) > 340 || std::fabs(A.z - pz) > 340) continue;
    Vector2 p = tela(A.x, A.z), q = tela(B.x, B.z);
    if (!cortaCirculo(p, q, C, R - 2)) continue;
    DrawLineEx(p, q, std::fmax(2.f, e.w * k * 0.9f), e.w >= 9 ? Color{196, 200, 206, 255} : Color{120, 132, 140, 255});
  }
  const bool pisca = int(simT * 4) % 2;
  for (int i = 0; i < Traffic::N; ++i) if (tr.act[std::size_t(i)] && (tr.cop[std::size_t(i)] || tr.alvo[std::size_t(i)])) {
    const Vector2 p = tela(tr.x[std::size_t(i)], tr.z[std::size_t(i)]);
    if (std::hypot(p.x - cx, p.y - cy) > R - 5) continue;
    DrawCircleV(p, 4.5f, tr.alvo[std::size_t(i)] ? Color{255, 160, 0, 255} : pisca ? Color{255, 50, 50, 255} : Color{60, 100, 255, 255});
  }
  if (temMarc) {
    Vector2 p = tela(mx, mz);
    const float dx = p.x - cx, dy = p.y - cy, d = std::sqrt(dx * dx + dy * dy), Rm = R - 9;
    if (d > Rm) { p.x = cx + dx / d * Rm; p.y = cy + dy / d * Rm; }
    DrawCircleV(p, 6.5f, Color{255, 212, 0, 255}); DrawCircleLinesV(p, 6.5f, Color{60, 40, 0, 255});
  }
  // seta do jogador (rumo relativo à câmera)
  const float a = heading - yaw + 3.14159265f, ax = std::sin(a), az = std::cos(a);
  Hud::tri({cx + ax * 10, cy + az * 10}, {cx - az * 6 - ax * 6, cy + ax * 6 - az * 6}, {cx + az * 6 - ax * 6, cy - ax * 6 - az * 6}, WHITE);
  DrawRing(C, R, R + 3.5f, 0, 360, 48, Color{235, 235, 235, 255});
}

/** Controles de TOQUE (celular): joystick à esquerda, botões à direita. Ligados por ATJ_TOQUE=1 (ou quando há toque). */
struct Toque { bool on = false; float jx = 0, jy = 0; bool e = false, t = false, freio = false, g = false; int camId = -1; Vector2 camAntes{}; };
static void lerToque(Toque &tq, FrameInput &in) {
  const int n = GetTouchPointCount();
  tq.jx = tq.jy = 0; bool eA = false, tA = false, gA = false; tq.freio = false;
  const float W = uiW(), H = uiH();
  bool camViu = false;
  for (int i = 0; i < n; ++i) {
    const Vector2 p = Vector2Scale(GetTouchPosition(i), 1.f / gUi);
    if (p.x < W * 0.4f && p.y > H * 0.45f) { // joystick
      const float cx = 150, cy = float(H) - 150, dx = (p.x - cx) / 90.f, dy = (p.y - cy) / 90.f;
      tq.jx = std::fmax(-1.f, std::fmin(1.f, dx)); tq.jy = std::fmax(-1.f, std::fmin(1.f, dy));
    } else if (p.x > W - 130 && p.y > H - 130) eA = true;
    else if (p.x > W - 250 && p.y > H - 130) tq.freio = true;
    else if (p.x > W - 130 && p.y > H - 250) tA = true;
    else if (p.x > W - 130 && p.y < 120) gA = true;
    else if (p.x > W * 0.4f) { // arrastar o dedo no lado direito gira a câmera
      const int id = GetTouchPointId(i);
      if (tq.camId < 0) { tq.camId = id; tq.camAntes = p; }
      if (id == tq.camId) { in.lookYaw = -(p.x - tq.camAntes.x) * 0.008f; in.lookPitch = (p.y - tq.camAntes.y) * 0.005f; tq.camAntes = p; camViu = true; }
    }
  }
  if (!camViu) tq.camId = -1;
  tq.e = eA && !tq.e ? (in.pressE = true, true) : eA; // borda de subida = apertou
  in.fwd = -tq.jy; in.side = tq.jx; in.handbrake = in.handbrake || tq.freio;
  tq.t = tA; tq.g = gA;
}
static void desenharToque(const Toque &tq) {
  const int W = int(uiW()), H = int(uiH());
  DrawCircleLines(150, H - 150, 90, Color{255, 255, 255, 120});
  DrawCircle(int(150 + tq.jx * 70), int(H - 150 + tq.jy * 70), 34, Color{255, 255, 255, 150});
  DrawCircle(W - 65, H - 65, 52, Color{0, 0, 0, 120}); DrawText("E", W - 74, H - 80, 32, WHITE);
  DrawCircle(W - 185, H - 65, 46, Color{0, 0, 0, 120}); DrawText("FREIO", W - 214, H - 72, 16, WHITE);
  DrawCircle(W - 65, H - 185, 40, Color{0, 0, 0, 120}); DrawText("TAXI", W - 86, H - 192, 16, WHITE);
  DrawCircle(W - 65, 60, 34, Color{0, 0, 0, 120}); DrawText("GUIA", W - 86, 52, 16, WHITE);
}

/** Jogo salvo (texto simples ao lado do executável; no celular, na pasta interna do app): missão, dinheiro e lugares visitados. */
static std::string arquivoSave() { return Plataforma::pastaGravavel() + "atj-save.txt"; }

static void screenshot(const char *dir, const char *name) {
  Image im = LoadImageFromScreen();
  ExportImage(im, TextFormat("%s/%s", dir, name));
  UnloadImage(im);
}

int main(int argc, char **argv) {
  const bool testeDadosModo = argc >= 2 && std::strcmp(argv[1], "--teste-dados") == 0;
  if (testeDadosModo) { Http::init(); const int r = testeDados(); Http::shutdown(); return r; }
  const bool testeCidade = argc >= 3 && std::strcmp(argv[1], "--teste") == 0;
  const bool testeMapa = argc >= 3 && std::strcmp(argv[1], "--teste-mapa") == 0;
  const bool testeMissoes = argc >= 3 && std::strcmp(argv[1], "--teste-missoes") == 0;
  const bool testeFotos = argc >= 3 && std::strcmp(argv[1], "--fotos-lugares") == 0; // uma foto do alto de cada lugar do Guia
  const bool teste = testeCidade || testeMapa || testeMissoes || testeFotos;
  const bool cidadeTeste = testeCidade || (argc >= 2 && std::strcmp(argv[1], "--cidade-teste") == 0);
  const float testeSeg = teste ? float(std::atof(argv[2])) : 0;
  const char *saida = argc >= 4 ? argv[3] : ".";

  SetConfigFlags(FLAG_MSAA_4X_HINT | (teste ? 0 : FLAG_VSYNC_HINT) | FLAG_WINDOW_RESIZABLE);
  InitWindow(1280, 720, "Auto Theft Jundiai (C++)");
  if (!teste) DisableCursor();
  Http::init();
  if (!teste) Som::init();

  Alloc::install(); // pool do Jolt + contador: ANTES de criar o mundo físico (toda memória do Jolt vem da arena)
  Physics phys;
  const Color SKY{165, 196, 222, 255};
  const Fog::State fog = Fog::load(SKY, 1.f / 520.f);
  Material carMat = LoadMaterialDefault();
  carMat.shader = fog.sh;
  Material sombraMat = LoadMaterialDefault(); // carros na passada da sombra
  sombraMat.shader = fog.depth;
  Shadow::State sombra; Shadow::load(sombra);
  const bool sombraOn = !(std::getenv("ATJ_SOMBRA") && std::getenv("ATJ_SOMBRA")[0] == '0');
  Post::State post; Post::load(post);
  const bool posOn = !(std::getenv("ATJ_FILTRO") && std::getenv("ATJ_FILTRO")[0] == '0'); // filtro de cor (PC fraco: ATJ_FILTRO=0)
  Hud::Fontes fontes = Hud::load(arquivo("fonts/Inter-SemiBold.otf", ATJ_MISSOES).c_str(), arquivo("fonts/Inter-Bold.otf", ATJ_MISSOES).c_str());
  // hora do dia: começa às 15:30 (como as capturas do jogo JS); no jogo anda 1 hora a cada 2 minutos; ATJ_HORA fixa
  float hora = std::getenv("ATJ_HORA") ? float(std::atof(std::getenv("ATJ_HORA"))) : 15.5f;
  const bool horaFixa = std::getenv("ATJ_HORA") != nullptr;

  // ---- Guia de Jundiaí (mesmo JSON do jogo web) e placas de turismo ----
  Guia guia;
  guia.load(arquivo("LugaresJundiai.json", ATJ_DATA));
  std::vector<Texture2D> signTex;
  // a fonte padrão do raylib não tem acentos: placa em MAIÚSCULAS sem acento (ex.: ESTACAO JUNDIAI)
  auto placa = [](const std::string &t) { std::string u = Guia::semAcento(t); for (char &ch : u) ch = char(std::toupper((unsigned char)ch)); return u; };
  for (const Lugar &l : guia.lugares) signTex.push_back(signTexture(placa(l.placa1.empty() ? l.nome : l.placa1), placa(l.placa2)));

  // ---- mundo: mapa real em blocos (padrão) ou cidade de teste ----
  Projection proj(MapConfig::INICIO_LON, MapConfig::INICIO_LAT);
  Terrain ter(proj);
  { float cx, cz; proj.toXZ(MapConfig::CENTRO_LON, MapConfig::CENTRO_LAT, cx, cz); const float cc[2] = {cx, cz}; SetShaderValue(fog.sh, fog.locCentro, cc, SHADER_UNIFORM_VEC2); } // mosaico português no Centro
  std::unique_ptr<Streamer> mapa;
  World world;
  bool usaMapa = !cidadeTeste;
  if (usaMapa) {
    // tela de carregamento: relevo da origem (altura 0 = ponto inicial) e o 1º bloco, sem travar a janela
    BeginDrawing(); ClearBackground(SKY); DrawText("Carregando Jundiai (Overture Maps + relevo)...", 40, 40, 26, DARKGRAY); EndDrawing();
    ter.ensure(-60, -60, 60, 60);
    ter.setOrigin();
    mapa = std::make_unique<Streamer>(phys, proj, ter, 2);
    mapa->setGuia(&guia);
    const double t0 = GetTime();
    while (!mapa->ready(0, 0) && GetTime() - t0 < 120 && !WindowShouldClose()) {
      mapa->update(0, 0);
      BeginDrawing(); ClearBackground(SKY);
      DrawText("Carregando Jundiai (Overture Maps + relevo)...", 40, 40, 26, DARKGRAY);
      DrawText(TextFormat("blocos prontos: %d · baixando: %d · %.0f s", mapa->chunks(), mapa->pending(), GetTime() - t0), 40, 80, 20, GRAY);
      EndDrawing();
    }
    if (!mapa->ready(0, 0)) { TraceLog(LOG_WARNING, "ATJ: mapa real nao carregou (sem internet?) — usando a cidade de teste"); mapa.reset(); usaMapa = false; }
  }
  if (!usaMapa) world.build(phys);
  // ---- fase 4: índice dos lugares do Guia (thread), missões em Lua, táxi, NPCs com nome ----
  PlacesIndex lugaresIdx(proj, guia);
  if (usaMapa) lugaresIdx.start();
  Missions missoes(guia, lugaresIdx);
  const bool temMissoes = usaMapa && missoes.load(arquivo("missoes.lua", ATJ_MISSOES)) && !testeMapa && !testeFotos;
  Taxi taxi;
  NamedNpcs npcs;
  int alvoIdx = -1, alvoDest = -1;
  std::array<bool, 64> visitado{}; int nVisitados = 0;
  bool guiaAberto = false; int guiaSel = 0, gpsLugar = -1;
  float dinheiro = 150.f, dinheiroSalvo = -1;
  Toque toque; toque.on = Plataforma::celular() || std::getenv("ATJ_TOQUE") != nullptr;
  // jogo salvo: missão, dinheiro e lugares visitados (não nos testes)
  if (!teste && temMissoes) {
    if (char *txt = LoadFileText(arquivoSave().c_str())) {
      int m = 0, vis = 0; float din = 0; unsigned long long bits = 0;
      if (std::sscanf(txt, "missao=%d dinheiro=%f visitados=%llu", &m, &din, &bits) >= 2) {
        missoes.comecarEm(m); dinheiroSalvo = din;
        for (int i = 0; i < 64; ++i) if (bits >> i & 1ull) { visitado[std::size_t(i)] = true; ++vis; }
        nVisitados = vis;
      }
      UnloadFileText(txt);
    }
  }
  char dialogo[200] = ""; float dialogoT = 0;

  // ---- jogador e carros (na rua mais perto do início, mão direita) ----
  Vector3 roadPos{4, 0, 0}; float roadH = 0;
  if (usaMapa && !mapa->nearestRoad(0, 0, roadPos, roadH)) roadPos = {4, mapa->height(4, 0), 0};
  const float fx = std::sin(roadH), fz = std::cos(roadH), rx = fz, rz = -fx; // frente e direita do carro
  Player player;
  const Vector3 pStart{roadPos.x + rx * -5.5f - fx * 3, 0, roadPos.z + rz * -5.5f - fz * 3};
  const float pY = usaMapa ? mapa->height(pStart.x, pStart.z) + 0.3f : 0.1f;
  player.create(phys, RVec3(pStart.x, pY, pStart.z), arquivo("models/nathan/scene.gltf", ATJ_ASSETS).c_str());
  player.setShader(fog.sh);
  // fila de carros estacionados ao longo da rua: um de cada modelo
  const CarType tipos[] = {CarType::SEDAN, CarType::TAXI, CarType::PICAPE, CarType::HATCH, CarType::ESPORTIVO};
  const Color cores[] = {{196, 28, 32, 255}, {242, 242, 242, 255}, {40, 72, 120, 255}, {236, 196, 40, 255}, {20, 20, 22, 255}};
  Vehicle carros[5];
  Vehicle *cars[5];
  for (int i = 0; i < 5; ++i) {
    const float back = -7.5f * i, x = roadPos.x + fx * back, z = roadPos.z + fz * back;
    const float y = (usaMapa ? mapa->height(x, z) : 0.f) + 1.0f;
    carros[i].create(phys, RVec3(x, y, z), roadH, tipos[i], cores[i]);
    cars[i] = &carros[i];
  }
  Vehicle &car = carros[0];
  EnterExit ee;
  EventBus<> bus;
  // ---- fase 3: malha viária, trânsito + polícia, pedestres, procurado ----
  RoadGraph grafo; std::uint32_t grafoVer = ~0u;
  std::vector<const std::vector<RoadPiece> *> listas; listas.reserve(32);
  Traffic transito; transito.init(phys);
  Peds pedestres; pedestres.init();
  Wanted procurado;
  phys.sys.OptimizeBroadPhase();

  Camera3D cam{}; cam.up = {0, 1, 0}; cam.fovy = 65; cam.projection = CAMERA_PERSPECTIVE;
  float yaw = roadH + PI * 0.5f, pitch = 0.32f, camDist = 5.5f;
  char toast[240] = ""; float toastT = 0;
  int cardLugar = -1; float cardT = 0; // cartão do Guia (curiosidade do lugar visitado)
  char rua[96] = "Jundiaí"; float ruaT = 0;
  bool debugHud = std::getenv("ATJ_DEBUG") != nullptr; int dia = 1;

  const float STEP = 1.f / 60.f;
  float acc = 0, simT = 0;
  // estatísticas do teste
  bool entrou = false, saiu = false; int scriptE = 0; Vector3 carStart = car.position(phys); float maxSpeed = 0, maxDist = 0, tDrive = 0;
  std::uint64_t allocLoop = 0, poolLoop = 0; int frames = 0, medidos = 0, carregando = 0; double cpuSum = 0, cpuMax = 0;
  float fimT = 0, segurarT = 0, fugaT = 0, marcX = 0, marcZ = 0; bool temMarc = false;
  float tPerseg = 0, minDistPolicia = 1e9f; int maxPolicia = 0, maxTransito = 0, maxPedestres = 0; bool shotPolicia = false;
  bool shotAlto = false, shotCarros = false, shot0 = false, shot1 = false, shot2 = false, fotoNoQuadro = false;
  const float scriptStart = testeMapa ? 1.2f : 0.5f; // no mapa: antes, duas fotos (vista do alto e os carros)

  if (dinheiroSalvo >= 0) dinheiro = dinheiroSalvo;
  int fotoI = 0, fotoFase = 0; float fotoEspera = 0;
  const bool rastrear = std::getenv("ATJ_RASTREAR") != nullptr; int nRastro = 0;
  while (!WindowShouldClose()) {
    const double t0 = GetTime();
    const std::uint64_t a0 = Alloc::count(), p0 = Alloc::poolHits();
    const float dt = teste ? STEP : std::min(GetFrameTime(), 0.05f);
    simT += dt;

    // ---- entrada (teclado ou roteiro de teste) ----
    FrameInput in = teste ? FrameInput{} : keyboardInput();
    if (Plataforma::celular()) { in.lookYaw = in.lookPitch = 0; gUi = std::fmax(1.f, float(GetScreenHeight()) / 720.f); }
    if (teste && !testeMissoes) {
      if (ee.estado == Estado::APE && !entrou) { // anda até a porta do motorista e aperta E
        const Vector3 p = player.position(), c = car.position(phys), r = car.right(phys);
        const Vector3 door = {c.x - r.x * 1.6f, 0, c.z - r.z * 1.6f}, d = {door.x - p.x, 0, door.z - p.z};
        const float L = std::sqrt(d.x * d.x + d.z * d.z);
        const float cy = std::cos(yaw), sy = std::sin(yaw); // mundo → comandos relativos à câmera
        if (L > 1.2f && simT > scriptStart) { in.fwd = -(d.x * sy + d.z * cy) / L; in.side = (d.x * cy - d.z * sy) / L; }
        if (L <= 1.2f && scriptE == 0) { in.pressE = true; scriptE = 1; }
      } else if (ee.estado == Estado::DIRIGINDO) {
        tDrive += dt;
        if (tDrive < 3.5f) in.fwd = 1;                                  // acelera
        else if (tDrive < 5.0f) { in.fwd = 0.6f; in.side = 0.5f; }     // curva
        else if (tDrive < 8.0f) { in.fwd = -1; }                        // freia até parar
        if (tDrive >= 6.0f && std::fabs(car.speed(phys)) < 1.0f && scriptE == 1) { in.pressE = true; scriptE = 2; in.fwd = 0; }
      }
    }
    yaw += in.lookYaw; pitch = Clamp(pitch + in.lookPitch, 0.05f, 1.2f);
    int tecla = 0; bool teclaT = false;
    if (!teste && (toque.on || GetTouchPointCount() > 1)) { toque.on = true; const bool tAntes = toque.t, gAntes = toque.g; lerToque(toque, in); if (toque.t && !tAntes) teclaT = true; if (toque.g && !gAntes) guiaAberto = !guiaAberto; }
    if (!teste) {
      teclaT = IsKeyPressed(KEY_T);
      if (IsKeyPressed(KEY_G)) guiaAberto = !guiaAberto;
      if (guiaAberto) {
        const int n = int(guia.lugares.size());
        if (IsKeyPressed(KEY_DOWN)) guiaSel = (guiaSel + 1) % n;
        if (IsKeyPressed(KEY_UP)) guiaSel = (guiaSel + n - 1) % n;
        if (IsKeyPressed(KEY_ENTER)) { gpsLugar = guiaSel; guiaAberto = false; }
        if (toque.on && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { // tocou numa linha do Guia: marca no GPS
          const Vector2 m = Vector2Scale(GetMousePosition(), 1.f / gUi);
          const int i = int((m.y - 116.f) / 22.f);
          if (m.y >= 116.f && m.x > 50 && m.x < uiW() - 50 && i >= 0 && i < n && 118.f + i * 22.f <= uiH() - 130) { guiaSel = i; gpsLugar = i; guiaAberto = false; }
        }
        in.fwd = in.side = 0; in.pressE = false; // menu aberto: o jogador fica parado
      }
      if (IsKeyPressed(KEY_ONE)) tecla = 1;
      if (IsKeyPressed(KEY_TWO)) tecla = 2;
    }
    // E perto de um NPC com nome (a pé e sem porta de carro perto): conversa em vez de entrar no carro
    if (in.pressE && ee.estado == Estado::APE) {
      const Vector3 pp = player.position();
      const int k = npcs.perto(pp.x, pp.z);
      bool portaPerto = false;
      for (Vehicle *v : cars) if (Vector3Distance(v->position(phys), pp) < 3.2f) portaPerto = true;
      if (k >= 0 && !portaPerto) { std::snprintf(dialogo, sizeof dialogo, "%s: \"%s\"", npcs.quem(k), npcs.falar(k)); dialogoT = 6; in.pressE = false; }
    }

    // ---- roteiro automático das missões (--teste-missoes): atalhos de teleporte para cumprir cada etapa ----
    if (testeMissoes && temMissoes) {
      const int te = missoes.tipoEtapa();
      Vehicle *meu = ee.estado == Estado::DIRIGINDO ? ee.carro : nullptr;
      auto levar = [&](float x, float z, float hd) { // teleporta o carro e segura no ar até o bloco do destino carregar
        if (!meu) return;
        const bool pronto = mapa->ready(x, z);
        meu->teleport(phys, x, mapa->height(x, z) + (pronto ? 1.1f : 3.f), z, hd);
        if (pronto) segurarT = 0.3f;
      };
      if (segurarT > 0) segurarT -= dt; // depois de pousar, espera parar
      else if (te == 0 && !meu) ee.forcar(player, missoes.pedeTaxi() ? &carros[1] : &carros[0], bus);
      else if ((te == 1 || te == 3) && meu) { float mx, mz; if (missoes.marcador(mx, mz)) levar(mx + 3, mz + 3, 0); }
      else if (te == 4 && meu && alvoIdx >= 0) { // encosta atrás do fujão
        const float hx = std::sin(transito.yaw[std::size_t(alvoIdx)]), hz = std::cos(transito.yaw[std::size_t(alvoIdx)]);
        meu->teleport(phys, transito.x[std::size_t(alvoIdx)] - hx * 5.5f, transito.y[std::size_t(alvoIdx)] + 0.6f, transito.z[std::size_t(alvoIdx)] - hz * 5.5f, transito.yaw[std::size_t(alvoIdx)]);
      }
      else if (te == 5 && procurado.level > 0 && (fugaT += dt) > 2.f) { procurado = Wanted{}; fugaT = 0; }
      else if (te == 6 && meu) {
        if (!taxi.on) taxi.toggle(true, bus);
        else if (taxi.estado == Taxi::BUSCANDO) levar(taxi.paxX + 2, taxi.paxZ + 2, 0);
        else if (taxi.estado == Taxi::LEVANDO) levar(taxi.destX + 3, taxi.destZ + 3, 0);
      }
      else if (te == 7) tecla = 2; // escolhe ficar com a maleta (cobre a fuga + esconderijo)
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
    ee.update(phys, player, cars, 5, in.pressE, dt, bus);

    // ---- comandos para o carro ou para o jogador, e física em passo fixo ----
    DriveInput drv{};
    if (ee.estado == Estado::DIRIGINDO) { drv.throttle = std::max(0.f, in.fwd); drv.brake = std::max(0.f, -in.fwd); drv.steer = in.side; drv.handbrake = in.handbrake ? 1.f : 0.f; }
    else if (ee.carro) drv.brake = 1; // entrando/saindo: freia
    for (Vehicle *v : cars) v->drive(phys, v == ee.carro ? drv : DriveInput{0, 0, 0.3f, 1});
    FootInput foot{};
    if (ee.estado == Estado::APE) { // a pé: o comando é relativo à câmera
      const float cy = std::cos(yaw), sy = std::sin(yaw);
      foot.mx = -sy * in.fwd + cy * in.side; foot.mz = -cy * in.fwd - sy * in.side;
      const float l = std::sqrt(foot.mx * foot.mx + foot.mz * foot.mz); if (l > 1) { foot.mx /= l; foot.mz /= l; }
      foot.run = in.run;
    }
    acc += dt;
    while (acc >= STEP) {
      if (ee.estado == Estado::APE) player.updateFoot(phys, foot, STEP);
      phys.step(STEP);
      acc -= STEP;
    }

    // ---- mapa: pede/solta blocos em volta de quem está jogando (threads fazem o trabalho pesado) ----
    const Vector3 foco = ee.estado == Estado::DIRIGINDO ? car.position(phys) : player.position();
    if (mapa) mapa->update(foco.x, foco.z);
    // malha viária refeita só quando um bloco entrou/saiu (quadro de carregamento)
    if (mapa && mapa->version != grafoVer) { grafoVer = mapa->version; mapa->roadLists(listas); grafo.build(listas); mapa->busy = true; }
    {
      const Vector3 camF = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
      const bool dirigindo = ee.estado == Estado::DIRIGINDO;
      const Vector3 cp = dirigindo ? ee.carro->position(phys) : player.position();
      const float cv = dirigindo ? ee.carro->speed(phys) : -1.f;
      if (mapa) {
        transito.update(phys, grafo, ter, procurado, bus, dt, foco.x, foco.z, cv, camF, simT);
        pedestres.update(grafo, ter, procurado, bus, dt, foco.x, foco.z, cp.x, cp.z, cv, camF);
      }
      // procurado: preso se ficar 3 s parado com viatura colada; a polícia perde o rastro longe por 12 s
      if (procurado.level > 0) {
        const float dp = transito.nearestPolice(foco.x, foco.z);
        const float vel = dirigindo ? std::fabs(cv) : player.speed;
        procurado.cercado = (dp < 7.f && vel < 2.f) ? procurado.cercado + dt : std::max(0.f, procurado.cercado - dt);
        if (procurado.cercado > 3.f) { procurado = Wanted{}; dinheiro *= 0.9f; bus.push({Ev::Preso}); }
        procurado.semPolicia = dp > 140.f ? procurado.semPolicia + dt : 0.f;
        if (procurado.semPolicia > 12.f) { --procurado.level; procurado.semPolicia = 0; if (procurado.level == 0) bus.push({Ev::PoliciaPerdeu}); }
      }
      // NPCs com nome nos lugares por perto (nascer monta textos: quadro de troca)
      if (mapa && npcs.update(dt, foco.x, foco.z, *mapa, grafo, ter)) mapa->busy = true;
      // táxi
      const bool noTaxi = dirigindo && ee.carro->type == CarType::TAXI;
      if (teclaT) taxi.toggle(noTaxi, bus);
      if (mapa) dinheiro += taxi.update(dt, noTaxi, cp.x, cp.z, cv < 0 ? 0 : cv, procurado.level, grafo, ter, lugaresIdx, guia, bus);
      // missões: contexto → motor (Lua só nas transições) → comandos de volta
      if (temMissoes) {
        MissionCtx mc; mc.px = cp.x; mc.pz = cp.z; mc.dirigindo = dirigindo; mc.tipoCarro = dirigindo ? int(ee.carro->type) : -1;
        mc.vel = dirigindo ? std::fabs(cv) : player.speed; mc.procurado = procurado.level; mc.corridasTaxi = taxi.corridas; mc.tecla = tecla;
        if (alvoIdx >= 0 && transito.act[std::size_t(alvoIdx)] && transito.alvo[std::size_t(alvoIdx)]) {
          mc.alvoIdx = alvoIdx; mc.alvoX = transito.x[std::size_t(alvoIdx)]; mc.alvoZ = transito.z[std::size_t(alvoIdx)];
          if (alvoDest >= 0) mc.alvoChegou = std::hypot(mc.alvoX - grafo.nodes[std::size_t(alvoDest)].x, mc.alvoZ - grafo.nodes[std::size_t(alvoDest)].z) < 25.f;
        }
        MissionCmd cmd;
        missoes.update(mc, cmd, dt, bus);
        if (cmd.setProcurado >= 0) { procurado = Wanted{}; procurado.level = cmd.setProcurado; }
        dinheiro += cmd.dinheiro;
        if (cmd.removerAlvo && alvoIdx >= 0) { transito.removeAlvo(phys, alvoIdx); alvoIdx = -1; }
        if (cmd.spawnAlvo) { // o fujão sai 60 m à frente, na rua, e corre para o destino
          alvoDest = grafo.nearestNode(cmd.alvoAteX, cmd.alvoAteZ);
          alvoIdx = transito.spawnAlvo(phys, grafo, ter, cmd.alvoDeX + camF.x * 60.f, cmd.alvoDeZ + camF.z * 60.f, alvoDest);
        }
        if (alvoIdx >= 0) transito.freio[std::size_t(alvoIdx)] = cmd.freioAlvo;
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

    // ---- eventos → HUD (o HUD não conhece a máquina de estados) ----
    bus.drain([&](const Event &e) {
      if (temMissoes) { MissionCmd c2; missoes.onEvent(e, c2); }
      if (e.type == Ev::Batida) taxi.batida();
      switch (e.type) {
      case Ev::MissaoOk: {
        std::snprintf(toast, sizeof toast, "MISSÃO CONCLUÍDA! + R$ %.0f", e.b);
        if (!teste) { unsigned long long bits = 0; for (int i = 0; i < 64; ++i) if (visitado[std::size_t(i)]) bits |= 1ull << i;
          SaveFileText(arquivoSave().c_str(), TextFormat("missao=%d dinheiro=%.2f visitados=%llu\n", missoes.missao(), dinheiro + e.b, bits)); }
        Som::batida(0.2f);
        break;
      }
      case Ev::MissaoFalhou: std::snprintf(toast, sizeof toast, "%s", missoes.objetivo()); break;
      case Ev::CorridaOk: std::snprintf(toast, sizeof toast, "Corrida de táxi: R$ %.2f%s", e.a, e.b > 0 ? " (com gorjeta)" : ""); break;
      case Ev::LugarVisitado: return;
      case Ev::EntrouNoCarro: std::snprintf(toast, sizeof toast, "Entrou no carro (W acelera, S freia/ré, Espaço freio de mão)"); entrou = true; break;
      case Ev::SaiuDoCarro: std::snprintf(toast, sizeof toast, "Saiu do carro"); saiu = true; break;
      case Ev::EntradaRecusada: std::snprintf(toast, sizeof toast, "Carro andando rápido demais para entrar (%.0f km/h)", e.a * 3.6f); break;
      case Ev::SaidaBloqueada: std::snprintf(toast, sizeof toast, e.a < 0 ? "Sem espaço para sair dos dois lados" : "Pare o carro para sair"); break;
      case Ev::Batida: Som::batida(std::fmin(1.f, e.a / 15.f)); std::snprintf(toast, sizeof toast, e.b > 0 ? "Bateu na viatura! Procurado +1" : "Batida a %.0f km/h", e.a * 3.6f); break;
      case Ev::Atropelou: std::snprintf(toast, sizeof toast, "Atropelamento! A polícia foi chamada"); break;
      case Ev::Preso: std::snprintf(toast, sizeof toast, "PRESO! Pagou 10%% de fiança"); break;
      case Ev::PoliciaPerdeu: std::snprintf(toast, sizeof toast, "A polícia perdeu você de vista"); break;
      default: break;
      }
      toastT = 3;
    });
    toastT -= dt; cardT -= dt;
    if (IsKeyPressed(KEY_F3)) debugHud = !debugHud;

    // ---- câmera em terceira pessoa (atrás do carro ao dirigir) ----
    Vector3 target;
    if (ee.estado == Estado::DIRIGINDO) {
      target = ee.carro->position(phys); target.y += 1.4f; camDist = 7.5f;
      const Vector3 f = ee.carro->forward(phys);
      const float want = std::atan2(-f.x, -f.z); // câmera atrás do carro, girando junto
      float diff = want - yaw; while (diff > PI) diff -= 2 * PI; while (diff < -PI) diff += 2 * PI;
      yaw += diff * std::min(1.f, 3.f * dt);
      maxSpeed = std::max(maxSpeed, std::fabs(car.speed(phys)) * 3.6f);
      maxDist = std::max(maxDist, Vector3Distance(car.position(phys), carStart));
    } else { target = player.position(); target.y += 1.5f; camDist = 5.5f; }
    cam.target = target;
    cam.position = {target.x + std::sin(yaw) * std::cos(pitch) * camDist, target.y + std::sin(pitch) * camDist, target.z + std::cos(yaw) * std::cos(pitch) * camDist};
    if (usaMapa) { const float g = mapa->height(cam.position.x, cam.position.z) + 0.5f; if (cam.position.y < g) cam.position.y = g; } // não entra no morro
    // teste no mapa: duas fotos antes do roteiro (vista do alto e a fila de carros)
    bool fotoAlto = false, fotoCarros = false;
    if (testeMapa && !shotAlto && simT > 0.4f) { fotoAlto = true; cam.target = {roadPos.x, roadPos.y, roadPos.z}; cam.position = {roadPos.x + 170, roadPos.y + 130, roadPos.z + 170}; }
    else if (testeMapa && !shotCarros && simT > 0.8f) {
      fotoCarros = true;
      const Vector3 mid{roadPos.x - fx * 15, roadPos.y + 0.6f, roadPos.z - fz * 15};
      cam.target = mid; cam.position = {mid.x + rx * 9 + fx * 9, mid.y + 3.5f, mid.z + rz * 9 + fz * 9};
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
    bool fotoPolicia = false;
    if (testeMapa && tPerseg > 0 && !shotPolicia && transito.police() > 0 && transito.nearestPolice(foco.x, foco.z) < 45.f) {
      int k = -1; float bd = 1e9f;
      for (int i = 0; i < Traffic::N; ++i) if (transito.act[i] && transito.cop[i]) { const float d = std::hypot(transito.x[i] - foco.x, transito.z[i] - foco.z); if (d < bd) { bd = d; k = i; } }
      if (k >= 0) {
        fotoPolicia = true;
        const Vector3 mid{(transito.x[k] + foco.x) * 0.5f, transito.y[k], (transito.z[k] + foco.z) * 0.5f};
        cam.target = mid; cam.position = {mid.x + 14, mid.y + 11, mid.z + 14};
      }
    }
    Fog::frame(fog, cam.position);
    // ---- hora do dia → cores do céu, do sol e da luz ambiente (Timecyc, sem alocar) ----
    if (!teste && !horaFixa) { hora += dt / 120.f; if (hora >= 24.f) { hora -= 24.f; ++dia; } }
    const Timecyc::Amostra tc = Timecyc::sample(hora);
    const Vector3 sunDir = Timecyc::sunDirection(hora);
    Fog::vec3u(fog.sh, fog.locFogCol, tc.horizon);
    Fog::vec3u(fog.sh, fog.locSun, sunDir);
    Fog::vec3u(fog.sh, fog.locSunCol, Vector3Scale(tc.sun, tc.sunI * 0.40f));
    Fog::vec3u(fog.sh, fog.locAmbSky, Vector3Scale(tc.ambSky, tc.ambI * 0.50f));
    Fog::vec3u(fog.sh, fog.locAmbGround, Vector3Scale(tc.ambGround, tc.ambI * 0.50f));
    Fog::vec3u(fog.sh, fog.locSkyRefl, Vector3Lerp(tc.horizon, tc.skyTop, 0.45f));
    Fog::floatu(fog.sh, fog.locNight, tc.night);
    Fog::floatu(fog.sh, fog.locTime, simT);

    // ---- desenho ----
    BeginDrawing();
    // sombra do sol: prédios, árvores e carros perto da câmera, vistos do sol (mapa de profundidade)
    const bool comSombra = sombraOn && mapa && sombra.ok && sunDir.y > 0.08f;
    if (comSombra) {
      const Vector3 fw = Vector3Normalize(Vector3{cam.target.x - cam.position.x, 0, cam.target.z - cam.position.z});
      const Vector3 fc = Vector3Add(cam.target, Vector3Scale(fw, 60.f));
      Shadow::begin(sombra, fc, sunDir);
      mapa->drawCasters(fc, Shadow::AREA * 0.75f, fog.depth);
      for (Vehicle *v : cars) v->draw(phys, sombraMat);
      transito.draw(sombraMat, simT);
      Shadow::end();
    }
    Shadow::bind(sombra, fog, comSombra);
    if (posOn) Post::begin(post, Plataforma::celular() ? std::fmin(1.f, 720.f / float(GetScreenHeight())) : 1.f);
    ClearBackground(Timecyc::toColor(tc.horizon));
    DrawRectangleGradientV(0, 0, posOn ? post.w : GetScreenWidth(), (posOn ? post.h : GetScreenHeight()) / 2, Timecyc::toColor(tc.skyTop), Timecyc::toColor(tc.horizon)); // céu
    BeginMode3D(cam);
    if (mapa) mapa->draw(cam, fog.sh); else world.draw();
    for (Vehicle *v : cars) v->draw(phys, carMat);
    transito.draw(carMat, simT);
    pedestres.draw(carMat);
    if (mapa) mapa->drawSigns(cam, signTex.data(), int(signTex.size()));
    taxi.draw(pedestres, carMat, simT);
    npcs.draw(pedestres, carMat);
    { // coluna de luz no destino (missão > táxi > GPS do Guia)
      float bx, bz; bool tem = temMissoes && missoes.marcador(bx, bz);
      Color bc{255, 212, 0, 110};
      if (!tem && taxi.marcador(bx, bz)) { tem = true; bc = Color{255, 240, 120, 110}; }
      if (!tem && gpsLugar >= 0 && lugaresIdx.get(gpsLugar, bx, bz)) { tem = true; bc = Color{255, 140, 26, 110}; }
      if (tem) { const float h = mapa ? mapa->height(bx, bz) : 0; DrawCylinder({bx, h, bz}, 1.6f, 1.6f, 70.f, 12, bc); marcX = bx; marcZ = bz; temMarc = true; } else temMarc = false;
    }
    player.draw(dt);
    EndMode3D();
    if (posOn) Post::end(post, simT);
    BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi}); // HUD no espaço lógico (ver gUi)
    // ================= HUD (estilo do jogo JS: Inter, cartões escuros, relógio, estrelas, minimapa redondo) =================
    {
      const Font &FR = fontes.reg, &FB = fontes.bold;
      const int W = int(uiW()), H = int(uiH());
      const Vector3 pp = ee.estado == Estado::DIRIGINDO ? ee.carro->position(phys) : player.position();
      // relógio (topo, centro): hora do jogo · dia · sol/lua
      {
        const int hh = int(hora), mm = int((hora - hh) * 60.f);
        const char *rel = TextFormat("%02d:%02d  ·  Dia %d", hh, mm, dia);
        const float lw = Hud::largura(FB, rel, 19) + 58;
        Hud::cartao(W / 2.f - lw / 2, 10, lw, 32, 170);
        Hud::texto(FB, rel, W / 2.f - lw / 2 + 14, 16, 19, RAYWHITE, false);
        const float ix = W / 2.f + lw / 2 - 20, iy = 26;
        if (tc.night < 0.5f) { DrawCircleV({ix, iy}, 6.5f, Color{255, 214, 90, 255}); for (int k = 0; k < 8; ++k) { const float a = k * 0.785f; DrawLineEx({ix + std::cos(a) * 8.5f, iy + std::sin(a) * 8.5f}, {ix + std::cos(a) * 11.f, iy + std::sin(a) * 11.f}, 1.6f, Color{255, 214, 90, 255}); } }
        else { DrawCircleV({ix, iy}, 7.f, Color{230, 232, 240, 255}); DrawCircleV({ix + 3.5f, iy - 2.5f}, 6.f, Color{18, 20, 24, 255}); }
      }
      // procurado (estrelas) e dinheiro (topo, direita)
      for (int st = 0; st < 5; ++st) {
        const float sx = W - 156 + st * 30.f, sy = 30;
        Hud::estrela(sx + 1.5f, sy + 1.5f, 13, Color{0, 0, 0, 110});
        const bool on = st < procurado.level, pisca = on && procurado.semPolicia < 1.f && int(simT * 3) % 2;
        Hud::estrela(sx, sy, 13, on ? (pisca ? Color{255, 255, 255, 255} : Color{255, 212, 0, 255}) : Color{40, 42, 46, 200});
      }
      { const char *rs = Hud::reais(dinheiro); Hud::texto(FB, rs, W - 22 - Hud::largura(FB, rs, 30), 52, 30, Color{120, 214, 96, 255}); }
      Hud::texto(FR, TextFormat("%d FPS  ·  F3 info", GetFPS()), W - 22 - Hud::largura(FR, TextFormat("%d FPS  ·  F3 info", GetFPS()), 14), 90, 14, Color{220, 220, 220, 190});
      // painel de depuração (F3)
      if (debugHud) {
        const char *est = ee.estado == Estado::APE ? "a pé" : ee.estado == Estado::ENTRANDO ? "entrando no carro" : ee.estado == Estado::DIRIGINDO ? "dirigindo" : "saindo do carro";
        Hud::cartao(14, 56, 430, 110, 190);
        Hud::texto(FB, "Auto Theft Jundiaí (C++ · raylib + Jolt)", 26, 64, 17, Color{255, 212, 0, 255}, false);
        Hud::texto(FR, TextFormat("Estado: %s   Velocidade: %.0f km/h", est, ee.estado == Estado::DIRIGINDO ? std::fabs(ee.carro->speed(phys)) * 3.6f : player.speed * 3.6f), 26, 88, 15, RAYWHITE, false);
        if (mapa) Hud::texto(FR, TextFormat("Mapa: %d blocos · %d prédios · %d ruas · baixando %d", mapa->chunks(), mapa->buildings(), mapa->roads(), mapa->pending()), 26, 108, 14, Color{190, 230, 190, 255}, false);
        if (mapa) Hud::texto(FR, TextFormat("trânsito %d (polícia %d) · pedestres %d · sombra %s", transito.active(), transito.police(), pedestres.active(), comSombra ? "sim" : "não"), 26, 128, 14, Color{200, 200, 200, 255}, false);
        Hud::texto(FR, "E entrar/sair · WASD · Shift correr · Espaço freio · T táxi · G Guia · H buzina", 26, 146, 13, LIGHTGRAY, false);
      }
      // táxi e destino (esquerda, topo)
      float yEsq = debugHud ? 176.f : 56.f;
      if (taxi.linha()[0]) { const float lw = Hud::largura(FR, taxi.linha(), 16) + 28; Hud::cartao(14, yEsq, lw, 30, 180); Hud::texto(FR, taxi.linha(), 28, yEsq + 6, 16, Color{255, 240, 120, 255}, false); yEsq += 38; }
      if (temMarc) { const char *d = TextFormat("Destino: %.0f m", std::hypot(marcX - pp.x, marcZ - pp.z)); const float lw = Hud::largura(FR, d, 16) + 28; Hud::cartao(14, yEsq, lw, 30, 180); Hud::texto(FR, d, 28, yEsq + 6, 16, Color{255, 200, 120, 255}, false); }
      // missão: título + objetivo (topo, centro, abaixo do relógio)
      if (temMissoes) {
        const char *ti = missoes.terminou() ? "FIM — Auto Theft Jundiaí" : TextFormat("Missão %d/%d · %s", std::min(missoes.missao() + 1, missoes.total()), missoes.total(), missoes.titulo());
        const float lw = std::fmax(Hud::largura(FB, ti, 20), Hud::largura(FR, missoes.objetivo(), 16)) + 40;
        Hud::cartao(W / 2.f - lw / 2, 50, lw, 62, 185);
        Hud::textoCentro(FB, ti, W / 2.f, 57, 20, Color{255, 212, 0, 255});
        Hud::textoCentro(FR, missoes.objetivo(), W / 2.f, 84, 16, RAYWHITE);
        const auto &op = missoes.opcoes();
        for (std::size_t k = 0; k < op.size(); ++k) { Hud::cartao(W / 2.f - 300, 122 + k * 40.f, 600, 34, 190); Hud::texto(FR, op[k].c_str(), W / 2.f - 286, 129 + k * 40.f, 18, Color{255, 230, 160, 255}, false); }
        if (missoes.terminou()) { // tela final
          Hud::cartao(W / 2.f - 290, 130, 580, 220, 215);
          Hud::textoCentro(FB, "Você zerou Auto Theft Jundiaí!", W / 2.f, 148, 28, Color{255, 212, 0, 255});
          Hud::textoCentro(FR, TextFormat("Tempo: %d min  ·  Ganhou: %s", int(missoes.tempoTotal / 60), Hud::reais(missoes.ganho)), W / 2.f, 200, 18, RAYWHITE);
          Hud::textoCentro(FR, TextFormat("Batidas: %d  ·  Atropelamentos: %d  ·  Prisões: %d", missoes.batidas, missoes.atropelamentos, missoes.prisoes), W / 2.f, 230, 18, RAYWHITE);
          Hud::textoCentro(FR, TextFormat("Lugares do Guia visitados: %d/%d  ·  Corridas de táxi: %d", nVisitados, int(guia.lugares.size()), taxi.corridas), W / 2.f, 260, 18, RAYWHITE);
          Hud::textoCentro(FR, "Modo livre: continue explorando Jundiaí", W / 2.f, 306, 16, LIGHTGRAY);
        }
      }
      // cartão da direita: ligação da missão ou curiosidade do Guia
      if (temMissoes && missoes.ligacaoT > 0) {
        const float cw = 360, th = Hud::quebrar(FR, missoes.ligacaoTexto(), 0, 0, cw - 32, 16, WHITE, false);
        Hud::cartao(W - cw - 18, 118, cw, th + 50, 210);
        Hud::texto(FB, TextFormat("Ligação · %s", missoes.ligacaoDe()), W - cw - 2, 128, 18, Color{125, 230, 110, 255}, false);
        Hud::quebrar(FR, missoes.ligacaoTexto(), W - cw - 2, 154, cw - 32, 16, Color{235, 235, 235, 255});
      } else if (cardT > 0 && cardLugar >= 0) {
        const auto &Lg = guia.lugares[std::size_t(cardLugar)];
        const char *rod = TextFormat("(%d/%d lugares de Jundiaí visitados)", nVisitados, int(guia.lugares.size()));
        const float cw = 330, t1 = Hud::quebrar(FB, Lg.nome.c_str(), 0, 0, cw - 54, 18, WHITE, false), t2 = Hud::quebrar(FR, Lg.texto.c_str(), 0, 0, cw - 32, 15, WHITE, false);
        const float ch = t1 + t2 + 46, x = W - cw - 18, y = 118;
        Hud::cartao(x, y, cw, ch, 215);
        DrawCircleV({x + 22, y + 20}, 6.5f, Color{226, 60, 52, 255}); Hud::tri({x + 16.5f, y + 22}, {x + 22, y + 31}, {x + 27.5f, y + 22}, Color{226, 60, 52, 255}); DrawCircleV({x + 22, y + 20}, 2.4f, WHITE);
        Hud::quebrar(FB, Lg.nome.c_str(), x + 38, y + 10, cw - 54, 18, Color{125, 230, 110, 255});
        Hud::quebrar(FR, Lg.texto.c_str(), x + 16, y + 16 + t1, cw - 32, 15, Color{235, 235, 235, 255});
        Hud::texto(FR, rod, x + 16, y + 20 + t1 + t2, 13, Color{190, 190, 190, 255}, false);
      }
      // aviso rápido (baixo, centro)
      if (toastT > 0 && toast[0]) { const float lw = Hud::largura(FR, toast, 18) + 36; Hud::cartao(W / 2.f - lw / 2, H - 150, lw, 36, 200); Hud::textoCentro(FR, toast, W / 2.f, H - 142, 18, Color{150, 240, 130, 255}); }
      // diálogo com NPC / convite para falar
      if (dialogoT > 0) { dialogoT -= dt; Hud::cartao(W / 2.f - 420, H - 104, 840, 60, 210); Hud::quebrar(FR, dialogo, W / 2.f - 404, H - 94, 808, 17, RAYWHITE); }
      else if (ee.estado == Estado::APE) { const int k = npcs.perto(pp.x, pp.z); if (k >= 0) { const char *t = TextFormat("[E] Falar com %s", npcs.quem(k)); const float lw = Hud::largura(FR, t, 18) + 32; Hud::cartao(W / 2.f - lw / 2, H - 96, lw, 34, 200); Hud::textoCentro(FR, t, W / 2.f, H - 89, 18, RAYWHITE); } }
      // menu do Guia de Jundiaí
      if (guiaAberto) {
        Hud::cartao(40, 40, W - 80.f, H - 80.f, 235);
        Hud::texto(FB, TextFormat("Guia de Jundiaí  (%d/%d visitados)", nVisitados, int(guia.lugares.size())), 64, 56, 24, Color{255, 212, 0, 255}, false);
        Hud::texto(FR, toque.on ? "toque num lugar para marcar no GPS · GUIA fecha" : "setas escolhem · Enter marca no GPS · G fecha", 64, 88, 15, LIGHTGRAY, false);
        for (int i = 0; i < int(guia.lugares.size()); ++i) {
          float lx, lz; const bool ok = lugaresIdx.get(i, lx, lz);
          const float yy = 118.f + i * 22.f;
          if (yy > H - 130) break;
          if (i == guiaSel) DrawRectangleRounded({58, yy - 2, W - 116.f, 22}, 0.4f, 6, Color{255, 212, 0, 40});
          Hud::texto(FR, TextFormat("%s  %s", visitado[std::size_t(i)] ? "✓" : "•", guia.lugares[std::size_t(i)].nome.c_str()), 70, yy, 16, i == guiaSel ? Color{255, 212, 0, 255} : RAYWHITE, false);
          const char *dd = ok ? TextFormat("%.1f km", std::hypot(lx - pp.x, lz - pp.z) / 1000.f) : "procurando…";
          Hud::texto(FR, dd, W - 90 - Hud::largura(FR, dd, 16), yy, 16, Color{200, 200, 200, 255}, false);
        }
        Hud::quebrar(FR, guia.lugares[std::size_t(guiaSel)].texto.c_str(), 64, H - 120.f, W - 140.f, 16, Color{200, 220, 255, 255});
      }
      // minimapa redondo + nome da rua
      if (grafo.edges.size() && !(testeMapa && (fotoAlto || fotoCarros || fotoPolicia))) {
        const float hd = ee.estado == Estado::DIRIGINDO ? std::atan2(ee.carro->forward(phys).x, ee.carro->forward(phys).z) : player.heading;
        minimapa(grafo, transito, foco.x, foco.z, yaw, hd, temMarc, marcX, marcZ, simT);
      }
      if (mapa) {
        if ((ruaT -= dt) <= 0) { ruaT = 0.5f; const char *n = mapa->nomeRua(foco.x, foco.z); std::snprintf(rua, sizeof rua, "%s", n ? n : "Jundiaí"); }
        Hud::texto(FB, rua, 250, H - 62.f, 20, RAYWHITE);
      }
      // créditos dos dados (pequeno, rodapé)
      Hud::texto(FR, "Mapa © colaboradores do OpenStreetMap · Overture Maps Foundation · Relevo: AWS Terrain Tiles · Modelo humano \"Nathan Animated 003\" por Renderpeople (CC-BY 4.0) · Fonte Inter (OFL)", 14, H - 18.f, 11, Color{230, 230, 230, 150}, false);
    }
    if (toque.on) desenharToque(toque);
    EndMode2D();
    EndDrawing();

    // ---- som (só números atômicos para a thread de áudio) ----
    Som::update(ee.estado == Estado::DIRIGINDO ? ee.carro->speed(phys) : 0.f, std::max(0.f, in.fwd), ee.estado == Estado::DIRIGINDO,
                procurado.level > 0 ? transito.nearestPolice(foco.x, foco.z) : -1.f, !teste && IsKeyDown(KEY_H));

    // ---- fotos do teste (o PNG é gravado fora da medição de tempo) ----
    if (fotoAlto) { shotAlto = true; screenshot(saida, "mapa-alto.png"); fotoNoQuadro = true; }
    if (fotoCarros) { shotCarros = true; screenshot(saida, "carros.png"); fotoNoQuadro = true; }
    if (teste && !shot0 && simT > scriptStart + 1.1f && ee.estado == Estado::APE && !entrou) { shot0 = true; screenshot(saida, "andando.png"); fotoNoQuadro = true; }
    if (teste && !shot1 && tDrive > 2.0f) { shot1 = true; screenshot(saida, "dirigindo.png"); fotoNoQuadro = true; }
    if (teste && saiu && !shot2) { shot2 = true; screenshot(saida, "saiu.png"); fotoNoQuadro = true; if (testeMapa) { procurado.add(2); tPerseg = simT; } }
    if (testeMapa && tPerseg > 0) { maxPolicia = std::max(maxPolicia, transito.police()); minDistPolicia = std::min(minDistPolicia, transito.nearestPolice(foco.x, foco.z)); }
    if (testeMapa) { maxTransito = std::max(maxTransito, transito.active()); maxPedestres = std::max(maxPedestres, pedestres.active()); }
    if (fotoLugarAgora) {
      screenshot(saida, TextFormat("%02d-%s%s.png", fotoI + 1, guia.lugares[std::size_t(fotoI)].id.c_str(), fotoFase ? "-rua" : ""));
      std::printf("foto %02d %s%s\n", fotoI + 1, guia.lugares[std::size_t(fotoI)].id.c_str(), fotoFase ? " (rua)" : ""); std::fflush(stdout);
      fotoNoQuadro = true;
      if (fotoFase == 0) { fotoFase = 1; fotoEspera = 2.0f; } else { fotoFase = 0; ++fotoI; fotoEspera = 0; }
    }
    if (fotoPolicia) { shotPolicia = true; screenshot(saida, "policia.png"); fotoNoQuadro = true; }

    // ---- medições do teste: quadros normais (sem bloco do mapa entrando/saindo) ----
    const double cpu = (GetTime() - t0) * 1000.0;
    const bool carregou = mapa && mapa->busy;
    if (++frames > 60) {
      if (carregou) ++carregando;
      else {
        allocLoop += Alloc::count() - a0; poolLoop += Alloc::poolHits() - p0;
        if (rastrear && Alloc::count() != a0 && nRastro++ < 25) std::printf("[aloc] quadro %d simT %.1f: %llu (missao %d etapa %d tipo %d, estado %d, taxi %d)\n", frames, simT, (unsigned long long)(Alloc::count() - a0), missoes.missao(), missoes.etapa(), missoes.tipoEtapa(), int(ee.estado), int(taxi.estado));
        if (!fotoNoQuadro) { cpuSum += cpu; cpuMax = std::max(cpuMax, cpu); ++medidos; }
      }
    }
    { static const int qr = std::getenv("ATJ_RASTREAR_QUADRO") ? std::atoi(std::getenv("ATJ_RASTREAR_QUADRO")) : 200;
      if (frames == qr) Alloc::arm(20); } // diagnóstico opcional (ATJ_RASTREAR=1): pilhas das alocações a partir do quadro qr
    fotoNoQuadro = false;
    if (teste && simT >= testeSeg) break;
    if (testeMissoes && missoes.terminou() && (fimT += dt) > 2.f) { screenshot(saida, "fim.png"); break; }
  }

  int code = 0;
  if (teste) {
    medidos = std::max(1, medidos);
    std::printf("\n=== TESTE (C++%s) ===\n", testeMapa ? ", mapa real de Jundiai" : ", cidade de teste");
    if (mapa) std::printf("mapa: %d blocos · %d prédios · %d ruas (quadros com bloco entrando/saindo: %d)\n", mapa->chunks(), mapa->buildings(), mapa->roads(), carregando);
    std::printf("quadros: %d · tempo médio do quadro: %.2f ms · pior: %.2f ms\n", frames, cpuSum / medidos, cpuMax);
    std::printf("entrou no carro: %s · saiu do carro: %s · velocidade máx: %.0f km/h · distância do carro: %.1f m\n", entrou ? "sim" : "NAO", saiu ? "sim" : "NAO", maxSpeed, maxDist);
    std::printf("alocações no SISTEMA nos quadros normais (depois do aquecimento): %llu · blocos do pool reaproveitados: %.1f por quadro\n", (unsigned long long)allocLoop, double(poolLoop) / medidos);
    const bool mapaOk = !testeMapa || (mapa && mapa->buildings() > 500 && mapa->roads() > 100);
    const bool vidaOk = !testeMapa || (maxTransito >= 8 && maxPedestres >= 8 && maxPolicia >= 1);
    if (testeMapa) std::printf("trânsito (máx): %d · pedestres (máx): %d · viaturas na perseguição: %d · viatura mais perto: %.0f m\n", maxTransito, maxPedestres, maxPolicia, minDistPolicia);
    if (testeMapa) std::printf("mapa real carregado: %s\n", mapaOk ? "sim" : "NAO");
    code = (entrou && saiu && maxDist > 10 && allocLoop == 0 && mapaOk && vidaOk) ? 0 : 1;
    if (testeMissoes) {
      std::printf("missões: %d/%d concluídas · terminou o jogo: %s · lugares do Guia achados: %d/%d · corridas de táxi: %d · dinheiro: R$ %.0f\n",
                  missoes.missao(), missoes.total(), missoes.terminou() ? "sim" : "NAO", lugaresIdx.found(), int(guia.lugares.size()), taxi.corridas, dinheiro);
      code = (missoes.terminou() && allocLoop == 0) ? 0 : 1;
    }
    std::printf("%s\n", code == 0 ? "APROVADO" : "REPROVADO");
  }
  transito.unload(); pedestres.unload();
  for (Texture2D &t : signTex) UnloadTexture(t);
  mapa.reset();
  for (Vehicle &v : carros) v.unload();
  player.unload();
  if (!usaMapa) world.unload();
  UnloadShader(fog.sh); UnloadShader(fog.depth); Post::unload(post); Shadow::unload(sombra); Hud::unload(fontes);
  Som::shutdown();
  Http::shutdown();
  CloseWindow();
  return code;
}
