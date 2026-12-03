// Auto Theft Jundiaí — versão C++ (fase 1).
// Laço: entrada → máquina entrar/sair → física em passo fixo (Jolt) → câmera → desenho (raylib) → HUD.
// Nada aloca dentro do laço (provado no modo --teste pelo contador de core/AllocCounter).
#include "raylib.h"
#include "raymath.h"
#include "core/AllocCounter.hpp"
#include "core/EventBus.hpp"
#include "physics/Physics.hpp"
#include "world/World.hpp"
#include "game/Player.hpp"
#include "game/Vehicle.hpp"
#include "game/EnterExit.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>

// só os nomes do Jolt usados aqui (o Jolt também tem Color/Matrix, que colidem com os do raylib)
using JPH::RVec3;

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

int main(int argc, char **argv) {
  const bool teste = argc >= 3 && std::strcmp(argv[1], "--teste") == 0;
  const float testeSeg = teste ? float(std::atof(argv[2])) : 0;
  const char *saida = argc >= 4 ? argv[3] : ".";

  SetConfigFlags(FLAG_MSAA_4X_HINT | (teste ? 0 : FLAG_VSYNC_HINT) | FLAG_WINDOW_RESIZABLE);
  InitWindow(1280, 720, "Auto Theft Jundiai (C++)");
  if (!teste) DisableCursor();

  Alloc::install(); // pool do Jolt + contador: ANTES de criar o mundo físico (toda memória do Jolt vem da arena)
  Physics phys;

  World world; world.build(phys);
  Player player; player.create(phys, RVec3(0, 0.1f, -6), ATJ_ASSETS "/models/nathan/scene.gltf");
  Vehicle car, car2;
  car.create(phys, RVec3(4, 1.0f, 0), 0.0f, Color{200, 30, 30, 255});
  car2.create(phys, RVec3(-6, 1.0f, 8), 1.2f, Color{240, 240, 240, 255});
  Vehicle *cars[] = {&car, &car2};
  EnterExit ee;
  EventBus<> bus;

  Camera3D cam{}; cam.up = {0, 1, 0}; cam.fovy = 65; cam.projection = CAMERA_PERSPECTIVE;
  float yaw = 0, pitch = 0.32f, camDist = 5.5f;
  char toast[96] = ""; float toastT = 0;

  const float STEP = 1.f / 60.f;
  float acc = 0, simT = 0;
  // estatísticas do teste
  bool entrou = false, saiu = false; int scriptE = 0; Vector3 carStart = car.position(phys); float maxSpeed = 0, maxDist = 0;
  std::uint64_t allocLoop = 0, poolLoop = 0; bool fotoNoQuadro = false; int frames = 0; double cpuSum = 0, cpuMax = 0; bool shot0 = false, shot1 = false, shot2 = false;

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
        if (L > 1.2f && simT > 0.5f) { in.fwd = -(d.x * sy + d.z * cy) / L; in.side = (d.x * cy - d.z * sy) / L; }
        if (L <= 1.2f && scriptE == 0) { in.pressE = true; scriptE = 1; }
      } else if (ee.estado == Estado::DIRIGINDO) {
        static float tDrive = 0; tDrive += dt;
        if (tDrive < 3.5f) in.fwd = 1;                                  // acelera
        else if (tDrive < 5.0f) { in.fwd = 0.6f; in.side = 0.5f; }     // curva
        else if (tDrive < 8.0f) { in.fwd = -1; }                        // freia até parar
        if (tDrive >= 6.0f && std::fabs(car.speed(phys)) < 1.0f && scriptE == 1) { in.pressE = true; scriptE = 2; in.fwd = 0; }
        if (tDrive > 2.0f && !shot1) { shot1 = true; fotoNoQuadro = true; Image im = LoadImageFromScreen(); ExportImage(im, TextFormat("%s/dirigindo.png", saida)); UnloadImage(im); } // foto: malloc do raylib, fora da contagem
      }
    }
    yaw += in.lookYaw; pitch = Clamp(pitch + in.lookPitch, 0.05f, 1.2f);

    // ---- entrar/sair (máquina de estados) ----
    ee.update(phys, player, cars, 2, in.pressE, dt, bus);

    // ---- comandos para o carro ou para o jogador, e física em passo fixo ----
    DriveInput drv{};
    if (ee.estado == Estado::DIRIGINDO) { drv.throttle = std::max(0.f, in.fwd); drv.brake = std::max(0.f, -in.fwd); drv.steer = in.side; drv.handbrake = in.handbrake ? 1.f : 0.f; }
    else if (ee.carro) drv.brake = 1; // entrando/saindo: freia
    for (Vehicle *v : cars) v->drive(phys, v == ee.carro ? drv : DriveInput{0, 0, 0.3f, 1});
    // a pé: o comando é relativo à câmera
    FootInput foot{};
    if (ee.estado == Estado::APE) {
      const float cy = std::cos(yaw), sy = std::sin(yaw);
      foot.mx = -sy * in.fwd - cy * in.side * -1; foot.mz = -cy * in.fwd + sy * in.side * -1;
      const float l = std::sqrt(foot.mx * foot.mx + foot.mz * foot.mz); if (l > 1) { foot.mx /= l; foot.mz /= l; }
      foot.run = in.run;
    }
    acc += dt;
    while (acc >= STEP) {
      if (ee.estado == Estado::APE) player.updateFoot(phys, foot, STEP);
      phys.step(STEP);
      acc -= STEP;
    }

    // ---- eventos → HUD (o HUD não conhece a máquina de estados) ----
    bus.drain([&](const Event &e) {
      switch (e.type) {
      case Ev::EntrouNoCarro: std::snprintf(toast, sizeof toast, "Entrou no carro (W acelera, S freia/re, Espaco freio de mao)"); entrou = true; break;
      case Ev::SaiuDoCarro: std::snprintf(toast, sizeof toast, "Saiu do carro"); saiu = true; break;
      case Ev::EntradaRecusada: std::snprintf(toast, sizeof toast, "Carro andando rapido demais para entrar (%.0f km/h)", e.a * 3.6f); break;
      case Ev::SaidaBloqueada: std::snprintf(toast, sizeof toast, e.a < 0 ? "Sem espaco para sair dos dois lados" : "Pare o carro para sair"); break;
      default: break;
      }
      toastT = 3;
    });
    toastT -= dt;

    // ---- câmera em terceira pessoa (atrás do carro ao dirigir) ----
    Vector3 target;
    if (ee.estado == Estado::DIRIGINDO) {
      target = car.position(phys); target.y += 1.2f; camDist = 7.5f;
      const Vector3 f = ee.carro->forward(phys);
      const float want = std::atan2(-f.x, -f.z); // câmera atrás do carro, girando junto
      float diff = want - yaw; while (diff > PI) diff -= 2 * PI; while (diff < -PI) diff += 2 * PI;
      yaw += diff * std::min(1.f, 3.f * dt);
      maxSpeed = std::max(maxSpeed, std::fabs(car.speed(phys)) * 3.6f);
      maxDist = std::max(maxDist, Vector3Distance(car.position(phys), carStart));
    } else { target = player.position(); target.y += 1.5f; camDist = 5.5f; }
    cam.target = target;
    cam.position = {target.x + std::sin(yaw) * std::cos(pitch) * camDist, target.y + std::sin(pitch) * camDist, target.z + std::cos(yaw) * std::cos(pitch) * camDist};

    // ---- desenho ----
    BeginDrawing();
    ClearBackground(Color{165, 196, 222, 255});
    BeginMode3D(cam);
    world.draw();
    for (Vehicle *v : cars) v->draw(phys);
    player.draw(dt);
    EndMode3D();
    const char *est = ee.estado == Estado::APE ? "a pe" : ee.estado == Estado::ENTRANDO ? "entrando no carro" : ee.estado == Estado::DIRIGINDO ? "dirigindo" : "saindo do carro";
    DrawRectangle(10, 10, 430, 74, Color{0, 0, 0, 150});
    DrawText("AUTO THEFT JUNDIAI  (C++ / raylib + Jolt)", 20, 18, 18, Color{255, 212, 0, 255});
    DrawText(TextFormat("Estado: %s   Velocidade: %.0f km/h", est, ee.estado == Estado::DIRIGINDO ? std::fabs(car.speed(phys)) * 3.6f : player.speed * 3.6f), 20, 42, 16, RAYWHITE);
    DrawText("E entrar/sair  WASD mover  Shift correr  Espaco freio de mao", 20, 62, 14, LIGHTGRAY);
    if (toastT > 0) DrawText(toast, 20, GetScreenHeight() - 40, 20, Color{125, 255, 125, 255});
    DrawFPS(GetScreenWidth() - 90, 10);
    EndDrawing();

    // ---- medições do teste ----
    const double cpu = (GetTime() - t0) * 1000.0;
    if (frames == 200) Alloc::arm(4); // diagnóstico opcional (ATJ_RASTREAR=1)
    if (++frames > 60) { allocLoop += Alloc::count() - a0; poolLoop += Alloc::poolHits() - p0; if (!fotoNoQuadro) { cpuSum += cpu; cpuMax = std::max(cpuMax, cpu); } } // o quadro da foto (PNG) não entra no tempo
    fotoNoQuadro = false; // depois do aquecimento
    if (teste && !shot0 && simT > 1.6f && ee.estado == Estado::APE) { shot0 = true; Image im = LoadImageFromScreen(); ExportImage(im, TextFormat("%s/andando.png", saida)); UnloadImage(im); }
    if (teste && saiu && !shot2) { shot2 = true; Image im = LoadImageFromScreen(); ExportImage(im, TextFormat("%s/saiu.png", saida)); UnloadImage(im); }
    if (teste && simT >= testeSeg) break;
  }

  int code = 0;
  if (teste) {
    const int medidos = std::max(1, frames - 60);
    std::printf("\n=== TESTE (C++) ===\nquadros: %d · tempo médio do quadro: %.2f ms · pior: %.2f ms\n", frames, cpuSum / medidos, cpuMax);
    std::printf("entrou no carro: %s · saiu do carro: %s · velocidade máx: %.0f km/h · distância do carro: %.1f m\n", entrou ? "sim" : "NAO", saiu ? "sim" : "NAO", maxSpeed, maxDist);
    std::printf("alocações no SISTEMA dentro do laço (depois do aquecimento): %llu · blocos do pool reaproveitados: %.1f por quadro\n", (unsigned long long)allocLoop, double(poolLoop) / medidos);
    code = (entrou && saiu && maxDist > 10 && allocLoop == 0) ? 0 : 1;
    std::printf("%s\n", code == 0 ? "APROVADO" : "REPROVADO");
  }
  player.unload(); world.unload();
  CloseWindow();
  return code;
}
