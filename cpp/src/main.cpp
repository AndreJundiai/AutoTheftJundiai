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
#include "net/Http.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

using JPH::RVec3;

int testeDados(); // tools/TesteDados.cpp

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
  const bool teste = testeCidade || testeMapa;
  const bool cidadeTeste = testeCidade || (argc >= 2 && std::strcmp(argv[1], "--cidade-teste") == 0);
  const float testeSeg = teste ? float(std::atof(argv[2])) : 0;
  const char *saida = argc >= 4 ? argv[3] : ".";

  SetConfigFlags(FLAG_MSAA_4X_HINT | (teste ? 0 : FLAG_VSYNC_HINT) | FLAG_WINDOW_RESIZABLE);
  InitWindow(1280, 720, "Auto Theft Jundiai (C++)");
  if (!teste) DisableCursor();
  Http::init();

  Alloc::install(); // pool do Jolt + contador: ANTES de criar o mundo físico (toda memória do Jolt vem da arena)
  Physics phys;
  const Color SKY{165, 196, 222, 255};
  const Fog::State fog = Fog::load(SKY, 1.f / 650.f);
  Material carMat = LoadMaterialDefault();
  carMat.shader = fog.sh;

  // ---- Guia de Jundiaí (mesmo JSON do jogo web) e placas de turismo ----
  Guia guia;
  guia.load(ATJ_DATA "/LugaresJundiai.json");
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

  // ---- jogador e carros (na rua mais perto do início, mão direita) ----
  Vector3 roadPos{4, 0, 0}; float roadH = 0;
  if (usaMapa && !mapa->nearestRoad(0, 0, roadPos, roadH)) roadPos = {4, mapa->height(4, 0), 0};
  const float fx = std::sin(roadH), fz = std::cos(roadH), rx = fz, rz = -fx; // frente e direita do carro
  Player player;
  const Vector3 pStart{roadPos.x + rx * -5.5f - fx * 3, 0, roadPos.z + rz * -5.5f - fz * 3};
  const float pY = usaMapa ? mapa->height(pStart.x, pStart.z) + 0.3f : 0.1f;
  player.create(phys, RVec3(pStart.x, pY, pStart.z), ATJ_ASSETS "/models/nathan/scene.gltf");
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
  float dinheiro = 150.f;
  phys.sys.OptimizeBroadPhase();

  Camera3D cam{}; cam.up = {0, 1, 0}; cam.fovy = 65; cam.projection = CAMERA_PERSPECTIVE;
  float yaw = roadH + PI * 0.5f, pitch = 0.32f, camDist = 5.5f;
  char toast[96] = ""; float toastT = 0;

  const float STEP = 1.f / 60.f;
  float acc = 0, simT = 0;
  // estatísticas do teste
  bool entrou = false, saiu = false; int scriptE = 0; Vector3 carStart = car.position(phys); float maxSpeed = 0, maxDist = 0, tDrive = 0;
  std::uint64_t allocLoop = 0, poolLoop = 0; int frames = 0, medidos = 0, carregando = 0; double cpuSum = 0, cpuMax = 0;
  float tPerseg = 0, minDistPolicia = 1e9f; int maxPolicia = 0, maxTransito = 0, maxPedestres = 0; bool shotPolicia = false;
  bool shotAlto = false, shotCarros = false, shot0 = false, shot1 = false, shot2 = false, fotoNoQuadro = false;
  const float scriptStart = testeMapa ? 1.2f : 0.5f; // no mapa: antes, duas fotos (vista do alto e os carros)

  while (!WindowShouldClose()) {
    const double t0 = GetTime();
    const std::uint64_t a0 = Alloc::count(), p0 = Alloc::poolHits();
    const float dt = teste ? STEP : std::min(GetFrameTime(), 0.05f);
    simT += dt;

    // ---- entrada (teclado ou roteiro de teste) ----
    FrameInput in = teste ? FrameInput{} : keyboardInput();
    if (teste) {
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
    }

    // ---- eventos → HUD (o HUD não conhece a máquina de estados) ----
    bus.drain([&](const Event &e) {
      switch (e.type) {
      case Ev::EntrouNoCarro: std::snprintf(toast, sizeof toast, "Entrou no carro (W acelera, S freia/re, Espaco freio de mao)"); entrou = true; break;
      case Ev::SaiuDoCarro: std::snprintf(toast, sizeof toast, "Saiu do carro"); saiu = true; break;
      case Ev::EntradaRecusada: std::snprintf(toast, sizeof toast, "Carro andando rapido demais para entrar (%.0f km/h)", e.a * 3.6f); break;
      case Ev::SaidaBloqueada: std::snprintf(toast, sizeof toast, e.a < 0 ? "Sem espaco para sair dos dois lados" : "Pare o carro para sair"); break;
      case Ev::Batida: std::snprintf(toast, sizeof toast, e.b > 0 ? "Bateu na viatura! Procurado +1" : "Batida a %.0f km/h", e.a * 3.6f); break;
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
    DrawFPS(GetScreenWidth() - 90, 10);
    EndDrawing();

    // ---- fotos do teste (o PNG é gravado fora da medição de tempo) ----
    if (fotoAlto) { shotAlto = true; screenshot(saida, "mapa-alto.png"); fotoNoQuadro = true; }
    if (fotoCarros) { shotCarros = true; screenshot(saida, "carros.png"); fotoNoQuadro = true; }
    if (teste && !shot0 && simT > scriptStart + 1.1f && ee.estado == Estado::APE && !entrou) { shot0 = true; screenshot(saida, "andando.png"); fotoNoQuadro = true; }
    if (teste && !shot1 && tDrive > 2.0f) { shot1 = true; screenshot(saida, "dirigindo.png"); fotoNoQuadro = true; }
    if (teste && saiu && !shot2) { shot2 = true; screenshot(saida, "saiu.png"); fotoNoQuadro = true; if (testeMapa) { procurado.add(2); tPerseg = simT; } }
    if (testeMapa && tPerseg > 0) { maxPolicia = std::max(maxPolicia, transito.police()); minDistPolicia = std::min(minDistPolicia, transito.nearestPolice(foco.x, foco.z)); }
    if (testeMapa) { maxTransito = std::max(maxTransito, transito.active()); maxPedestres = std::max(maxPedestres, pedestres.active()); }
    if (fotoPolicia) { shotPolicia = true; screenshot(saida, "policia.png"); fotoNoQuadro = true; }

    // ---- medições do teste: quadros normais (sem bloco do mapa entrando/saindo) ----
    const double cpu = (GetTime() - t0) * 1000.0;
    const bool carregou = mapa && mapa->busy;
    if (++frames > 60) {
      if (carregou) ++carregando;
      else {
        allocLoop += Alloc::count() - a0; poolLoop += Alloc::poolHits() - p0;
        if (!fotoNoQuadro) { cpuSum += cpu; cpuMax = std::max(cpuMax, cpu); ++medidos; }
      }
    }
    if (frames == 200) Alloc::arm(4); // diagnóstico opcional (ATJ_RASTREAR=1)
    fotoNoQuadro = false;
    if (teste && simT >= testeSeg) break;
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
    std::printf("%s\n", code == 0 ? "APROVADO" : "REPROVADO");
  }
  transito.unload(); pedestres.unload();
  for (Texture2D &t : signTex) UnloadTexture(t);
  mapa.reset();
  for (Vehicle &v : carros) v.unload();
  player.unload();
  if (!usaMapa) world.unload();
  UnloadShader(fog.sh);
  Http::shutdown();
  CloseWindow();
  return code;
}
