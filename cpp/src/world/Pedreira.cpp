#include "world/Pedreira.hpp"
#include "core/AllocCounter.hpp"
#include "core/Log.hpp"
#include "game/Player.hpp"
#include "map/Streamer.hpp"
#include "net/Http.hpp"
#include "raymath.h"
#include "render/Frustum.hpp"
#include "rlgl.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <bit>
#include <chrono>
#include <cstdio>

Pedreira::~Pedreira() { parar(); }
void Pedreira::parar() {
  if (!th.joinable()) return;
  { std::lock_guard<std::mutex> lk(m); fim = true; } cheio = false; cv.notify_all(); th.join();
}

void Pedreira::iniciar(Streamer &s, std::uint32_t sem) {
  mapa = &s; semente = sem; arquivo = Http::cacheDir() + "/pedreira-1.txt"; alturas.assign(std::size_t(Rocha::NX) * Rocha::NZ, 0.f); alturasNovas = alturas;
  std::vector<std::uint8_t> b; Cava c;
  if (Http::readFile(arquivo, b)) { b.push_back(0); c.ok = std::sscanf(reinterpret_cast<const char *>(b.data()), "%f %f %f %f %f", &c.x, &c.z, &c.piso, &c.ex, &c.ez) == 5; }
  if (c.ok) { cava = c; afundada = s.abrirCava(c); } else procurar = true; // já conhecida: o relevo afunda antes do primeiro bloco
  th = std::thread([this] { Alloc::threadDeFundo(); laco(); });
}

void Pedreira::laco() {
  if (procurar) {
    for (int k = 0; k < 40 && !fim; ++k) std::this_thread::sleep_for(std::chrono::milliseconds(100)); // o mapa de perto do jogador vem primeiro
    Cava c; if (!fim && mapa->acharPedreira(c)) {
      char t[120]; const int n = std::snprintf(t, sizeof t, "%.2f %.2f %.2f %.0f %.0f\n", double(c.x), double(c.z), double(c.piso), double(c.ex), double(c.ez));
      Http::writeFile(arquivo, std::vector<std::uint8_t>(t, t + n)); achada = c; temAchada = true;
    }
  }
  std::uint32_t sujos = 0; bool pedras = false, cairam = false; int abertos = 0; std::chrono::steady_clock::time_point t0{};
  for (;;) {
    Pedido p[FILA]; int n = 0; bool monta = false;
    {
      std::unique_lock<std::mutex> lk(m); cv.wait(lk, [&] { return fim || (!cheio && (sujos || pedras || nFila > 0 || tudo)); });
      if (fim) return;
      if (!sujos && !pedras) { n = nFila; std::copy_n(fila.begin(), n, p); nFila = 0; monta = tudo; tudo = false; t0 = std::chrono::steady_clock::now(); abertos = 0; }
    }
    if (monta) {
      if (!rocha.pronta()) rocha.gerar(cava, semente, [this](float x, float z) { return mapa->alturaNatural(x, z); });
      sujos = ~0u; pedras = true;
    }
    for (int k = 0; k < n; ++k) if (const std::uint32_t b = rocha.cavar(p[k].p, p[k].r)) { sujos |= b; ++abertos; }
    if (abertos && !cairam) { Vector3 q; int c; if (const std::uint32_t b = rocha.desabar(q, c)) { sujos |= b; caiuOnde = q; caiu = c; } cairam = true; }
    if (abertos) pedras = true;
    if (!sujos && !pedras) { pedidos -= n; continue; } // golpe que não tirou nada
    int k = 0;
    while (k < LOTE && sujos) { const int q = std::countr_zero(sujos); sujos &= sujos - 1; rocha.malhar(q, lote[std::size_t(k++)]); }
    if (k < LOTE && pedras) { rocha.malhar(Rocha::SOLTAS, lote[std::size_t(k++)]); pedras = false; }
    if (!sujos && !pedras) { rocha.topos(alturasNovas.data()); buracosNovos = abertos; cairam = false; msNovo = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count(); }
    nLote = k; ultimo = !sujos && !pedras; pedidosDoLote += n; cheio = true;
  }
}

void Pedreira::cavar(Vector3 p, float r) {
  if (!montada) return;
  { std::lock_guard<std::mutex> lk(m); if (nFila == FILA) return; fila[std::size_t(nFila++)] = {p, r}; ++pedidos; }
  cv.notify_one();
}

void Pedreira::receber(Physics &p) {
  if (!cheio) return;
  auto &bi = p.bodies(); BoundingBox mexeu{{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
  if (!comGpu) { sumirLote(); return; }
  for (int k = 0; k < nLote; ++k) {
    Rocha::Malha &q = lote[std::size_t(k)]; Gpu &g = gpu[std::size_t(q.pedaco)]; g.nI = int(q.i.size()); g.caixa = q.caixa;
    if (g.nI) {
      rlUpdateVertexBuffer(g.vbo, q.v.data(), int(q.v.size() * sizeof(Rocha::Vert)), 0);
      rlUpdateVertexBufferElements(g.ibo, q.i.data(), g.nI * int(sizeof(std::uint16_t)), 0);
      mexeu.min = Vector3Min(mexeu.min, q.caixa.min); mexeu.max = Vector3Max(mexeu.max, q.caixa.max);
    }
    if (q.pedaco == Rocha::SOLTAS) continue;
    if (q.forma) { bi.SetShape(g.corpo, q.forma, false, JPH::EActivation::DontActivate); if (!g.noMundo) { bi.AddBody(g.corpo, JPH::EActivation::DontActivate); g.noMundo = true; } }
    else if (g.noMundo) { bi.RemoveBody(g.corpo); g.noMundo = false; }
    q.forma = nullptr; ++refeitos;
  }
  rlDisableVertexBuffer(); rlDisableVertexBufferElement();
  if (ultimo) {
    std::swap(alturas, alturasNovas); ++nVersao; buracos += buracosNovos; msLote = msNovo;
    if (caiu) { quedaOnde = caiuOnde; quedaVol = float(caiu) * Rocha::V * Rocha::V * Rocha::V; quedas += 1; caiu = 0; }
    if (montada) bi.ActivateBodiesInAABox(JPH::AABox(JPH::Vec3(mexeu.min.x - 1, mexeu.min.y - 1, mexeu.min.z - 1), JPH::Vec3(mexeu.max.x + 1, mexeu.max.y + 2, mexeu.max.z + 1)), {}, {}); // o que estava apoiado cai
    montada = true;
  }
  sumirLote();
}

void Pedreira::sumirLote() {
  if (ultimo) { pedidos -= pedidosDoLote; pedidosDoLote = 0; }
  { std::lock_guard<std::mutex> lk(m); cheio = false; } cv.notify_one();
}

void Pedreira::update(Physics &p, Streamer &s, float x, float z) {
  if (temAchada) { temAchada = false; cava = achada; }
  if (!cava.ok) return;
  if (!afundada) { if (!s.abrirCava(cava)) return; afundada = true; Log::info("ATJ: pedreira pronta para abrir, a %.1f km do jogador", double(std::hypot(cava.x - x, cava.z - z)) * 0.001); }
  const float d = std::max(std::fabs(cava.x - x), std::fabs(cava.z - z));
  if (!comGpu && d < ajuste.perto && s.ready(cava.x, cava.z)) {
    s.busy = true; // quadro de carregamento: cria os buffers
    for (std::size_t k = 0; k < gpu.size(); ++k) {
      Gpu &g = gpu[k]; const int dobro = k == Rocha::SOLTAS ? 2 : 1; g.vao = rlLoadVertexArray(); rlEnableVertexArray(g.vao);
      g.vbo = rlLoadVertexBuffer(nullptr, Rocha::MAX_V * dobro * int(sizeof(Rocha::Vert)), true);
      const auto atributo = [&](unsigned loc, int comp, int tipo, bool norm, int desl) { rlSetVertexAttribute(loc, comp, tipo, norm, sizeof(Rocha::Vert), desl); rlEnableVertexAttribute(loc); };
      atributo(RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, 3, 0x1406, false, 0); atributo(RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, 4, 0x8D9F, true, 12);
      atributo(RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, 4, 0x1401, true, 16); atributo(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD, 2, 0x140B, false, 20); atributo(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD2, 2, 0x140B, false, 24);
      g.ibo = rlLoadVertexBufferElement(nullptr, Rocha::MAX_I * dobro * int(sizeof(std::uint16_t)), true);
      if (k == Rocha::SOLTAS) continue;
      if (g.corpo.IsInvalid()) {
        JPH::BodyCreationSettings b(new JPH::BoxShape(JPH::Vec3::sReplicate(0.5f)), JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC); b.mFriction = ATRITO_CHAO;
        if (JPH::Body *c = p.bodies().CreateBody(b)) g.corpo = c->GetID();
      }
    }
    rlDisableVertexArray(); rlDisableVertexBuffer(); rlDisableVertexBufferElement(); comGpu = true;
    { std::lock_guard<std::mutex> lk(m); tudo = true; } cv.notify_one();
  }
  if (comGpu && d > ajuste.longe) sumir(p);
  const bool antes = montada; receber(p); if (!antes && comGpu) s.busy = true;
}

void Pedreira::sumir(Physics &p) {
  for (Gpu &g : gpu) {
    if (g.vbo) { rlUnloadVertexArray(g.vao); rlUnloadVertexBuffer(g.vbo); rlUnloadVertexBuffer(g.ibo); }
    g.vao = g.vbo = g.ibo = 0; g.nI = 0; if (g.noMundo) { p.bodies().RemoveBody(g.corpo); g.noMundo = false; }
  }
  comGpu = montada = false;
}
void Pedreira::descarregar(Physics &p) { parar(); sumir(p); }

bool Pedreira::golpear(Physics &p, Vector3 pe, float rumo, int golpe, Vector3 &ponto) {
  if (!montada || golpe == Player::EMPURRAO || cava.dentro(pe.x, pe.z) < Cava::BEIRA - 3.f) return false;
  const float s = std::sin(rumo), c = std::cos(rumo), baixo = golpe == Player::CHUTE ? -0.75f : 0.12f, L = 1.f / std::sqrt(1.f + baixo * baixo);
  const Vector3 de{pe.x, pe.y + (golpe == Player::CHUTE ? 0.8f : 1.05f), pe.z}, dir{s * L, baixo * L, c * L};
  const JPH::RRayCast raio(JPH::RVec3(de.x, de.y, de.z), JPH::Vec3(dir.x, dir.y, dir.z) * ajuste.alcance); JPH::RayCastResult r;
  struct Parado final : JPH::ObjectLayerFilter { bool ShouldCollide(JPH::ObjectLayer l) const override { return l == Layer::STATIC; } } so;
  if (!p.sys.GetNarrowPhaseQuery().CastRay(raio, r, {}, so)) return false;
  bool minha = false; for (const Gpu &g : gpu) minha |= g.noMundo && g.corpo == r.mBodyID;
  if (!minha) return false;
  const JPH::RVec3 q = raio.GetPointOnRay(r.mFraction); ponto = {float(q.GetX()), float(q.GetY()), float(q.GetZ())};
  cavar(Vector3Add(ponto, Vector3Scale(dir, 0.35f)), ajuste.golpe); return true;
}

float Pedreira::topo(float x, float z) const {
  const float a = std::clamp((x - cava.x + Cava::MEIO) / Rocha::V, 0.f, float(Rocha::CX) - 0.001f), b = std::clamp((z - cava.z + Cava::MEIO) / Rocha::V, 0.f, float(Rocha::CZ) - 0.001f);
  const int i = int(a), k = int(b); const float u = a - float(i), v = b - float(k); const auto H = [&](int q, int w) { return alturas[std::size_t((k + w) * Rocha::NX + i + q)]; };
  return (H(0, 0) * (1 - u) + H(1, 0) * u) * (1 - v) + (H(0, 1) * (1 - u) + H(1, 1) * u) * v;
}
bool Pedreira::tirarQueda(Vector3 &onde, float &volume) { if (quedaVol <= 0) return false; onde = quedaOnde; volume = quedaVol; quedaVol = 0; return true; }

void Pedreira::desenhar(const Material &mat) const {
  if (!montada) return;
  Frustum fr; fr.daCameraAtual();
  Mesh q{}; unsigned vbo[9]{}; static unsigned short tem = 0; q.vboId = vbo; q.indices = &tem; q.vertexCount = 3;
  for (const Gpu &g : gpu) if (g.nI && fr.contem(g.caixa)) { q.vaoId = g.vao; q.triangleCount = g.nI / 3; DrawMesh(q, mat, MatrixIdentity()); }
}
