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

/** Arquivo de dados: primeiro em assets/ ao lado do executável (jogo empacotado), senão na pasta do repositório. */
static std::string arquivo(const char *nome, const char *pastaRepo) {
  const std::string pac = std::string(GetApplicationDirectory()) + "assets/" + nome;
  return FileExists(pac.c_str()) ? pac : std::string(pastaRepo) + "/" + nome;
}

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
static void minimapa(const RoadGraph &g, const Traffic &tr, float px, float pz, float yaw, float heading, bool temMarc, float mx, float mz, float simT) {
  const int S = 220, X0 = 16, Y0 = GetScreenHeight() - S - 56;
  const float k = S / 2.f / 260.f, cx = X0 + S / 2.f, cy = Y0 + S / 2.f, cs = std::cos(yaw), sn = std::sin(yaw);
  auto tela = [&](float x, float z) { const float dx = x - px, dz = z - pz; return Vector2{cx + (dx * cs - dz * sn) * k, cy + (dx * sn + dz * cs) * k}; };
  DrawRectangle(X0 - 3, Y0 - 3, S + 6, S + 6, Color{0, 0, 0, 170});
  BeginScissorMode(X0, Y0, S, S);
  DrawRectangle(X0, Y0, S, S, Color{30, 44, 32, 230});
  for (const RoadGraph::Edge &e : g.edges) {
    const RoadGraph::Node &A = g.nodes[e.a], &B = g.nodes[e.b];
    if (std::fabs(A.x - px) > 380 || std::fabs(A.z - pz) > 380) continue;
    DrawLineEx(tela(A.x, A.z), tela(B.x, B.z), std::fmax(1.5f, e.w * k * 0.9f), e.w >= 9 ? Color{200, 200, 190, 255} : Color{130, 136, 140, 255});
  }
  const bool pisca = int(simT * 4) % 2;
  for (int i = 0; i < Traffic::N; ++i) if (tr.act[std::size_t(i)] && (tr.cop[std::size_t(i)] || tr.alvo[std::size_t(i)])) {
    const Vector2 p = tela(tr.x[std::size_t(i)], tr.z[std::size_t(i)]);
    DrawCircleV(p, 4.5f, tr.alvo[std::size_t(i)] ? Color{255, 160, 0, 255} : pisca ? Color{255, 50, 50, 255} : Color{60, 100, 255, 255});
  }
  if (temMarc) {
    Vector2 p = tela(mx, mz);
    const float dx = p.x - cx, dy = p.y - cy, d = std::sqrt(dx * dx + dy * dy), R = S / 2.f - 8;
    if (d > R) { p.x = cx + dx / d * R; p.y = cy + dy / d * R; }
    DrawCircleV(p, 6, Color{255, 212, 0, 255});
  }
  // seta do jogador (rumo relativo à câmera)
  const float a = heading - yaw + 3.14159265f, ax = std::sin(a), az = std::cos(a);
  DrawTriangle({cx + ax * 9, cy - az * -9}, {cx - az * 5 - ax * 5, cy - ax * 5 + az * 5}, {cx + az * 5 - ax * 5, cy + ax * 5 + az * 5}, WHITE);
  EndScissorMode();
}

/** Controles de TOQUE (celular): joystick à esquerda, botões à direita. Ligados por ATJ_TOQUE=1 (ou quando há toque). */
struct Toque { bool on = false; float jx = 0, jy = 0; bool e = false, t = false, freio = false, g = false; };
static void lerToque(Toque &tq, FrameInput &in) {
  const int n = GetTouchPointCount();
  tq.jx = tq.jy = 0; bool eA = false, tA = false, gA = false; tq.freio = false;
  const int W = GetScreenWidth(), H = GetScreenHeight();
  for (int i = 0; i < n; ++i) {
    const Vector2 p = GetTouchPosition(i);
    if (p.x < W * 0.4f && p.y > H * 0.45f) { // joystick
      const float cx = 150, cy = float(H) - 150, dx = (p.x - cx) / 90.f, dy = (p.y - cy) / 90.f;
      tq.jx = std::fmax(-1.f, std::fmin(1.f, dx)); tq.jy = std::fmax(-1.f, std::fmin(1.f, dy));
    } else if (p.x > W - 130 && p.y > H - 130) eA = true;
    else if (p.x > W - 250 && p.y > H - 130) tq.freio = true;
    else if (p.x > W - 130 && p.y > H - 250) tA = true;
    else if (p.x > W - 130 && p.y < 120) gA = true;
  }
  tq.e = eA && !tq.e ? (in.pressE = true, true) : eA; // borda de subida = apertou
  in.fwd = -tq.jy; in.side = tq.jx; in.handbrake = in.handbrake || tq.freio;
  tq.t = tA; tq.g = gA;
}
static void desenharToque(const Toque &tq) {
  const int W = GetScreenWidth(), H = GetScreenHeight();
  DrawCircleLines(150, H - 150, 90, Color{255, 255, 255, 120});
  DrawCircle(int(150 + tq.jx * 70), int(H - 150 + tq.jy * 70), 34, Color{255, 255, 255, 150});
  DrawCircle(W - 65, H - 65, 52, Color{0, 0, 0, 120}); DrawText("E", W - 74, H - 80, 32, WHITE);
  DrawCircle(W - 185, H - 65, 46, Color{0, 0, 0, 120}); DrawText("FREIO", W - 214, H - 72, 16, WHITE);
  DrawCircle(W - 65, H - 185, 40, Color{0, 0, 0, 120}); DrawText("TAXI", W - 86, H - 192, 16, WHITE);
  DrawCircle(W - 65, 60, 34, Color{0, 0, 0, 120}); DrawText("GUIA", W - 86, 52, 16, WHITE);
}

/** Jogo salvo (texto simples ao lado do executável): missão, dinheiro e lugares visitados. */
static std::string arquivoSave() { return std::string(GetApplicationDirectory()) + "atj-save.txt"; }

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
  const Fog::State fog = Fog::load(SKY, 1.f / 650.f);
  Material carMat = LoadMaterialDefault();
  carMat.shader = fog.sh;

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
  Toque toque; toque.on = std::getenv("ATJ_TOQUE") != nullptr;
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
  int fotoI = 0; float fotoEspera = 0;
  const bool rastrear = std::getenv("ATJ_RASTREAR") != nullptr; int nRastro = 0;
  while (!WindowShouldClose()) {
    const double t0 = GetTime();
    const std::uint64_t a0 = Alloc::count(), p0 = Alloc::poolHits();
    const float dt = teste ? STEP : std::min(GetFrameTime(), 0.05f);
    simT += dt;

    // ---- entrada (teclado ou roteiro de teste) ----
    FrameInput in = teste ? FrameInput{} : keyboardInput();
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
        while (fotoI < int(guia.lugares.size()) && !lugaresIdx.get(fotoI, fotoLX, fotoLZ) && lugaresIdx.finished()) ++fotoI;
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
          std::snprintf(toast, sizeof toast, "%s: %s (%d/%d lugares)", guia.lugares[std::size_t(i)].nomeAscii.c_str(), guia.lugares[std::size_t(i)].textoAscii.c_str(), nVisitados, int(guia.lugares.size()));
          toastT = 7; bus.push({Ev::LugarVisitado, float(i)});
          if (gpsLugar == i) gpsLugar = -1;
        }
    }

    // ---- eventos → HUD (o HUD não conhece a máquina de estados) ----
    bus.drain([&](const Event &e) {
      if (temMissoes) { MissionCmd c2; missoes.onEvent(e, c2); }
      if (e.type == Ev::Batida) taxi.batida();
      switch (e.type) {
      case Ev::MissaoOk: {
        std::snprintf(toast, sizeof toast, "MISSAO CONCLUIDA! + R$ %.0f", e.b);
        if (!teste) { unsigned long long bits = 0; for (int i = 0; i < 64; ++i) if (visitado[std::size_t(i)]) bits |= 1ull << i;
          SaveFileText(arquivoSave().c_str(), TextFormat("missao=%d dinheiro=%.2f visitados=%llu\n", missoes.missao(), dinheiro + e.b, bits)); }
        Som::batida(0.2f);
        break;
      }
      case Ev::MissaoFalhou: std::snprintf(toast, sizeof toast, "%s", missoes.objetivo()); break;
      case Ev::CorridaOk: std::snprintf(toast, sizeof toast, "Corrida de taxi: R$ %.2f%s", e.a, e.b > 0 ? " (com gorjeta)" : ""); break;
      case Ev::LugarVisitado: return;
      case Ev::EntrouNoCarro: std::snprintf(toast, sizeof toast, "Entrou no carro (W acelera, S freia/re, Espaco freio de mao)"); entrou = true; break;
      case Ev::SaiuDoCarro: std::snprintf(toast, sizeof toast, "Saiu do carro"); saiu = true; break;
      case Ev::EntradaRecusada: std::snprintf(toast, sizeof toast, "Carro andando rapido demais para entrar (%.0f km/h)", e.a * 3.6f); break;
      case Ev::SaidaBloqueada: std::snprintf(toast, sizeof toast, e.a < 0 ? "Sem espaco para sair dos dois lados" : "Pare o carro para sair"); break;
      case Ev::Batida: Som::batida(std::fmin(1.f, e.a / 15.f)); std::snprintf(toast, sizeof toast, e.b > 0 ? "Bateu na viatura! Procurado +1" : "Batida a %.0f km/h", e.a * 3.6f); break;
      case Ev::Atropelou: std::snprintf(toast, sizeof toast, "Atropelamento! A policia foi chamada"); break;
      case Ev::Preso: std::snprintf(toast, sizeof toast, "PRESO! Pagou 10%% de fianca"); break;
      case Ev::PoliciaPerdeu: std::snprintf(toast, sizeof toast, "A policia perdeu voce de vista"); break;
      default: break;
      }
      toastT = 3;
    });
    toastT -= dt;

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
      cam.target = {fotoLX, h + 6, fotoLZ}; cam.position = {fotoLX + 55, h + 60, fotoLZ + 55};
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

    // ---- desenho ----
    BeginDrawing();
    ClearBackground(SKY);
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
    const char *est = ee.estado == Estado::APE ? "a pe" : ee.estado == Estado::ENTRANDO ? "entrando no carro" : ee.estado == Estado::DIRIGINDO ? "dirigindo" : "saindo do carro";
    DrawRectangle(10, 10, 470, 94, Color{0, 0, 0, 150});
    DrawText("AUTO THEFT JUNDIAI  (C++ / raylib + Jolt)", 20, 18, 18, Color{255, 212, 0, 255});
    DrawText(TextFormat("Estado: %s   Velocidade: %.0f km/h", est, ee.estado == Estado::DIRIGINDO ? std::fabs(ee.carro->speed(phys)) * 3.6f : player.speed * 3.6f), 20, 42, 16, RAYWHITE);
    if (mapa) DrawText(TextFormat("Mapa real: %d blocos · %d predios · %d ruas · baixando %d", mapa->chunks(), mapa->buildings(), mapa->roads(), mapa->pending()), 20, 62, 14, Color{190, 230, 190, 255});
    DrawText("E entrar/sair  WASD mover  Shift correr  Espaco freio de mao", 20, 82, 14, LIGHTGRAY);
    for (int st = 0; st < 5; ++st) DrawText("*", GetScreenWidth() - 220 + st * 26, 34, 40, st < procurado.level ? Color{255, 212, 0, 255} : Color{60, 60, 60, 200});
    DrawText(TextFormat("R$ %.2f", dinheiro), GetScreenWidth() - 220, 78, 22, Color{125, 255, 125, 255});
    if (mapa) DrawText(TextFormat("transito %d (policia %d) · pedestres %d", transito.active(), transito.police(), pedestres.active()), 20, 106, 14, Color{200, 200, 200, 255});
    if (toastT > 0) DrawText(toast, 20, GetScreenHeight() - 40, 20, Color{125, 255, 125, 255});
    if (temMissoes) { // missão: título + objetivo (topo, centro)
      const int W = GetScreenWidth();
      const char *ti = missoes.terminou() ? "FIM - Auto Theft Jundiai (C++)" : TextFormat("Missao %d/%d - %s", std::min(missoes.missao() + 1, missoes.total()), missoes.total(), missoes.titulo());
      DrawRectangle(W / 2 - 330, 8, 660, 58, Color{0, 0, 0, 150});
      DrawText(ti, W / 2 - MeasureText(ti, 20) / 2, 14, 20, Color{255, 212, 0, 255});
      DrawText(missoes.objetivo(), W / 2 - MeasureText(missoes.objetivo(), 16) / 2, 42, 16, RAYWHITE);
      const auto &op = missoes.opcoes();
      for (std::size_t k = 0; k < op.size(); ++k) DrawText(op[k].c_str(), W / 2 - 300, 80 + int(k) * 26, 20, Color{255, 230, 160, 255});
      if (missoes.ligacaoT > 0) { // ligação no celular
        DrawRectangle(W - 420, 120, 400, 96, Color{17, 29, 17, 220});
        DrawText(TextFormat("Ligacao: %s", missoes.ligacaoDe()), W - 408, 130, 18, Color{125, 255, 125, 255});
        DrawText(missoes.ligacaoTexto(), W - 408, 156, 14, RAYWHITE);
      }
      if (missoes.terminou()) { // tela final
        DrawRectangle(W / 2 - 260, 120, 520, 200, Color{0, 0, 0, 200});
        DrawText("Voce zerou Auto Theft Jundiai!", W / 2 - 200, 140, 24, Color{255, 212, 0, 255});
        DrawText(TextFormat("Tempo: %d min  ·  Ganhou: R$ %.0f", int(missoes.tempoTotal / 60), missoes.ganho), W / 2 - 230, 186, 18, RAYWHITE);
        DrawText(TextFormat("Batidas: %d  ·  Atropelamentos: %d  ·  Prisoes: %d", missoes.batidas, missoes.atropelamentos, missoes.prisoes), W / 2 - 230, 214, 18, RAYWHITE);
        DrawText(TextFormat("Lugares do Guia visitados: %d/%d  ·  Corridas de taxi: %d", nVisitados, int(guia.lugares.size()), taxi.corridas), W / 2 - 230, 242, 18, RAYWHITE);
        DrawText("Modo livre: continue explorando Jundiai", W / 2 - 230, 284, 16, LIGHTGRAY);
      }
    }
    if (taxi.linha()[0]) DrawText(taxi.linha(), 20, 128, 16, Color{255, 240, 120, 255});
    if (temMarc) { const Vector3 pp = ee.estado == Estado::DIRIGINDO ? ee.carro->position(phys) : player.position(); DrawText(TextFormat("Destino: %.0f m", std::hypot(marcX - pp.x, marcZ - pp.z)), 20, 150, 16, Color{255, 200, 120, 255}); }
    if (dialogoT > 0) { dialogoT -= dt; DrawRectangle(20, GetScreenHeight() - 120, GetScreenWidth() - 40, 60, Color{0, 0, 0, 170}); DrawText(dialogo, 32, GetScreenHeight() - 102, 18, RAYWHITE); }
    else if (ee.estado == Estado::APE) { const Vector3 pp = player.position(); const int k = npcs.perto(pp.x, pp.z); if (k >= 0) DrawText(TextFormat("[E] Falar com %s", npcs.quem(k)), 20, GetScreenHeight() - 70, 18, RAYWHITE); }
    if (guiaAberto) { // menu do Guia de Jundiaí
      const int W = GetScreenWidth(), H = GetScreenHeight();
      DrawRectangle(40, 40, W - 80, H - 80, Color{11, 15, 20, 235});
      DrawText(TextFormat("GUIA DE JUNDIAI  (%d/%d visitados)  -  setas escolhem, Enter marca no GPS, G fecha", nVisitados, int(guia.lugares.size())), 60, 56, 18, Color{255, 212, 0, 255});
      const Vector3 pp = ee.estado == Estado::DIRIGINDO ? ee.carro->position(phys) : player.position();
      for (int i = 0; i < int(guia.lugares.size()); ++i) {
        float lx, lz; const bool ok = lugaresIdx.get(i, lx, lz);
        const int yy = 90 + i * 22;
        if (yy > H - 120) break;
        DrawText(TextFormat("%s %s  %s", visitado[std::size_t(i)] ? "[x]" : "[ ]", guia.lugares[std::size_t(i)].nomeAscii.c_str(), ok ? TextFormat("%.1f km", std::hypot(lx - pp.x, lz - pp.z) / 1000.f) : "(procurando...)"), 70, yy, 16, i == guiaSel ? Color{255, 212, 0, 255} : RAYWHITE);
      }
      DrawText(guia.lugares[std::size_t(guiaSel)].textoAscii.c_str(), 60, H - 100, 16, Color{200, 220, 255, 255});
    }
    DrawFPS(GetScreenWidth() - 90, 10);
    if (grafo.edges.size() && !(testeMapa && (fotoAlto || fotoCarros || fotoPolicia))) {
      const float hd = ee.estado == Estado::DIRIGINDO ? std::atan2(ee.carro->forward(phys).x, ee.carro->forward(phys).z) : player.heading;
      minimapa(grafo, transito, foco.x, foco.z, yaw, hd, temMarc, marcX, marcZ, simT);
    }
    if (toque.on) desenharToque(toque);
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
      screenshot(saida, TextFormat("%02d-%s.png", fotoI + 1, guia.lugares[std::size_t(fotoI)].id.c_str()));
      std::printf("foto %02d %s\n", fotoI + 1, guia.lugares[std::size_t(fotoI)].id.c_str()); std::fflush(stdout);
      fotoNoQuadro = true; ++fotoI; fotoEspera = 0;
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
  UnloadShader(fog.sh);
  Som::shutdown();
  Http::shutdown();
  CloseWindow();
  return code;
}
