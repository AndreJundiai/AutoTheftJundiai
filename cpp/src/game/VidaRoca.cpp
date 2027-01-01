#include "game/VidaRoca.hpp"
#include "game/CarModels.hpp"
#include "map/Streamer.hpp"
#include "physics/Physics.hpp"
#include "raymath.h"
#include "render/Formas.hpp"
#include "render/Frustum.hpp"
#include "render/Multidao.hpp"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float LIFT = 0.55f, CHAO = 0.16f;          // m: centro do veículo acima do piso (como em ai/Traffic); terra desenhada acima do relevo
constexpr float LONGE = 230.f, VELOCIDADE[4] = {3.6f, 1.9f, 4.2f, 1.25f}; // m; m/s de cada tipo
constexpr float SELA = 1.50f;                         // m: altura do assento do cavalo
unsigned mistura(unsigned v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; return v ^ (v >> 16); }
float parte(unsigned h) { return float(h & 0xffffu) / 65535.f; }
Matrix em(float x, float y, float z, float yaw) { return MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(x, y, z)); }
float suave(float k) { k = std::clamp(k, 0.f, 1.f); return k * k * (3 - 2 * k); }
}

void VidaRoca::iniciar(Physics &phys) {
  using Formas::bola; const Color preto{34, 30, 30, 255}, branco{232, 228, 220, 255}, rosa{206, 160, 146, 255}, chifre{214, 204, 180, 255};
  { Quadrupede &q = forma[VACA]; MeshData c, k, p[2]; // vaca malhada
    bola(c, {0, 1.04f, 0}, 0.36f, 0.40f, 0.86f, branco); bola(c, {0, 1.16f, 0.50f}, 0.30f, 0.33f, 0.36f, preto); bola(c, {0.10f, 1.12f, -0.38f}, 0.30f, 0.34f, 0.34f, preto); bola(c, {0, 1.10f, -0.72f}, 0.30f, 0.33f, 0.22f, branco); bola(c, {0, 0.68f, -0.42f}, 0.15f, 0.13f, 0.19f, rosa);
    bola(c, {0, 0.98f, -0.92f}, 0.025f, 0.36f, 0.03f, branco); bola(c, {0, 0.60f, -0.93f}, 0.05f, 0.11f, 0.05f, preto);
    for (int s = 0; s < 2; ++s) for (int e = 0; e < 2; ++e) { const float px = s == e ? 0.21f : -0.21f, pz = e ? 0.56f : -0.62f; bola(p[s], {px, 0.62f, pz}, 0.105f, 0.32f, 0.13f, s ? preto : branco); bola(p[s], {px, 0.28f, pz}, 0.058f, 0.29f, 0.065f, branco); bola(p[s], {px, 0.045f, pz + 0.02f}, 0.068f, 0.05f, 0.085f, preto); }
    q.pescoco = {0, 1.22f, 0.74f}; bola(k, {0, 0.03f, 0.14f}, 0.15f, 0.19f, 0.32f, preto); bola(k, {0, 0.10f, 0.50f}, 0.135f, 0.15f, 0.22f, preto); bola(k, {0, 0.03f, 0.70f}, 0.095f, 0.095f, 0.15f, rosa); bola(k, {0, 0.13f, 0.60f}, 0.05f, 0.10f, 0.16f, branco);
    for (const float s : {-1.f, 1.f}) { bola(k, {s * 0.21f, 0.15f, 0.40f}, 0.11f, 0.035f, 0.055f, preto); bola(k, {s * 0.13f, 0.28f, 0.42f}, 0.022f, 0.09f, 0.022f, chifre); bola(k, {s * 0.118f, 0.14f, 0.58f}, 0.022f, 0.025f, 0.025f, {12, 10, 10, 255}); }
    q.baixa = 1.02f; q.corpo = c.upload(); q.cabeca = k.upload(); for (int s = 0; s < 2; ++s) q.pernas[s] = p[s].upload(); }
  { Quadrupede &q = forma[CAVALO]; MeshData c, k, p[2]; const Color baio{126, 76, 44, 255}, crina{40, 28, 22, 255}; // cavalo baio
    bola(c, {0, 1.18f, 0}, 0.29f, 0.33f, 0.72f, baio); bola(c, {0, 1.24f, -0.52f}, 0.28f, 0.32f, 0.32f, baio); bola(c, {0, 1.20f, 0.50f}, 0.25f, 0.34f, 0.28f, baio); bola(c, {0, 1.06f, -0.88f}, 0.075f, 0.40f, 0.085f, crina);
    for (int s = 0; s < 2; ++s) for (int e = 0; e < 2; ++e) { const float px = s == e ? 0.17f : -0.17f, pz = e ? 0.50f : -0.58f; bola(p[s], {px, 0.80f, pz}, 0.105f, 0.36f, 0.14f, baio); bola(p[s], {px, 0.36f, pz}, 0.05f, 0.34f, 0.055f, crina); bola(p[s], {px, 0.05f, pz + 0.02f}, 0.062f, 0.055f, 0.08f, {26, 22, 20, 255}); }
    q.pescoco = {0, 1.34f, 0.60f}; bola(k, {0, 0.02f, 0.06f}, 0.15f, 0.24f, 0.24f, baio); bola(k, {0, 0.14f, 0.18f}, 0.125f, 0.20f, 0.20f, baio); bola(k, {0, 0.26f, 0.30f}, 0.105f, 0.17f, 0.17f, baio); bola(k, {0, 0.36f, 0.42f}, 0.095f, 0.13f, 0.15f, baio); bola(k, {0, 0.30f, 0.60f}, 0.07f, 0.085f, 0.20f, baio); bola(k, {0, 0.25f, 0.75f}, 0.055f, 0.06f, 0.075f, {70, 48, 38, 255});
    bola(k, {0, 0.17f, 0.02f}, 0.03f, 0.19f, 0.08f, crina); bola(k, {0, 0.32f, 0.16f}, 0.03f, 0.16f, 0.08f, crina); bola(k, {0, 0.45f, 0.36f}, 0.03f, 0.07f, 0.12f, crina); for (const float s : {-1.f, 1.f}) { bola(k, {s * 0.06f, 0.50f, 0.36f}, 0.024f, 0.07f, 0.028f, baio); bola(k, {s * 0.08f, 0.38f, 0.50f}, 0.018f, 0.022f, 0.024f, {12, 10, 10, 255}); }
    q.baixa = 1.35f; q.corpo = c.upload(); q.cabeca = k.upload(); for (int s = 0; s < 2; ++s) q.pernas[s] = p[s].upload(); }
  { MeshData m; const Color couro{92, 50, 30, 255}, manta{170, 40, 44, 255}; bola(m, {0, 1.42f, -0.02f}, 0.27f, 0.10f, 0.34f, manta); bola(m, {0, 1.47f, -0.02f}, 0.17f, 0.08f, 0.27f, couro); bola(m, {0, 1.54f, 0.22f}, 0.05f, 0.08f, 0.05f, couro); bola(m, {0, 1.53f, -0.27f}, 0.14f, 0.06f, 0.05f, couro);
    for (const float s : {-1.f, 1.f}) { bola(m, {s * 0.30f, 1.10f, 0.08f}, 0.014f, 0.30f, 0.03f, couro); bola(m, {s * 0.31f, 0.80f, 0.08f}, 0.05f, 0.05f, 0.07f, {120, 122, 126, 255}); } sela = m.upload(); }
  { MeshData m; const Color pena{168, 88, 40, 255}; bola(m, {0, 0.20f, 0}, 0.095f, 0.10f, 0.15f, pena); bola(m, {0, 0.30f, -0.15f}, 0.035f, 0.10f, 0.06f, {60, 40, 32, 255}); bola(m, {0, 0.32f, 0.12f}, 0.045f, 0.09f, 0.045f, pena); bola(m, {0, 0.40f, 0.15f}, 0.04f, 0.042f, 0.05f, pena); bola(m, {0, 0.455f, 0.15f}, 0.012f, 0.032f, 0.04f, {206, 36, 30, 255}); bola(m, {0, 0.39f, 0.21f}, 0.014f, 0.014f, 0.035f, {226, 170, 50, 255});
    for (const float s : {-1.f, 1.f}) bola(m, {s * 0.04f, 0.06f, 0.01f}, 0.011f, 0.065f, 0.011f, {214, 160, 50, 255}); galinha = m.upload(); }
  { MeshData m; bola(m, {0, -0.25f, 0}, 0.018f, 0.78f, 0.018f, {150, 112, 72, 255}); bola(m, {0, -1.0f, 0.10f}, 0.09f, 0.025f, 0.13f, {110, 112, 116, 255}); enxada = m.upload(); }
  const auto novo = [&](JPH::Vec3 h, int k) { JPH::BodyCreationSettings s(new JPH::BoxShape(h), JPH::RVec3(0, -700.f - float(k) * 6.f, 0), JPH::Quat::sIdentity(), JPH::EMotionType::Kinematic, Layer::MOVING); return phys.bodies().CreateAndAddBody(s, JPH::EActivation::DontActivate); };
  const CarSpec &tr = carSpec(CarType::TRATOR);
  for (int i = 0; i < N; ++i) { const Tipo k = TIPO[std::size_t(i)]; corpo[std::size_t(i)] = novo(k == TRATORISTA ? JPH::Vec3(tr.halfW, 0.8f, tr.halfL) : k == CAVALEIRO ? JPH::Vec3(0.34f, 0.9f, 1.0f) : k == BICICLETA ? JPH::Vec3(0.28f, 0.8f, 0.85f) : JPH::Vec3(0.24f, 0.85f, 0.24f), i); }
  for (std::size_t i = 0; i < corpoGado.size(); ++i) { corpoGado[i] = novo({0.38f, 0.7f, 0.95f}, N + int(i)); gadoFora[i] = true; }
  listas.reserve(32);
}

void VidaRoca::descarregar(Physics &phys) {
  for (Quadrupede &q : forma) { UnloadMesh(q.corpo); UnloadMesh(q.cabeca); for (Mesh &m : q.pernas) UnloadMesh(m); } UnloadMesh(sela); UnloadMesh(galinha); UnloadMesh(enxada);
  const auto tira = [&](JPH::BodyID b) { phys.bodies().RemoveBody(b); phys.bodies().DestroyBody(b); }; for (const JPH::BodyID b : corpo) tira(b); for (const JPH::BodyID b : corpoGado) tira(b);
}

void VidaRoca::sair(int i, Physics &phys) {
  const auto k = std::size_t(i); act[k] = false; phys.bodies().SetPosition(corpo[k], JPH::RVec3(0, -700.f - float(i) * 6.f, 0), JPH::EActivation::DontActivate); phys.bodies().SetLinearAndAngularVelocity(corpo[k], JPH::Vec3::sZero(), JPH::Vec3::sZero());
}

bool VidaRoca::nascer(int i, Vector3 j, float de, float ate, const Streamer &mapa) {
  const auto k = std::size_t(i);
  for (int v = 0; v < 6; ++v) {
    const auto e = std::min(std::size_t(frand() * float(g.edges.size())), g.edges.size() - 1); const RoadGraph::Edge &E = g.edges[e]; if (E.len < 4.f) continue;
    const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b]; const float u = frand(), px = A.x + (B.x - A.x) * u, pz = A.z + (B.z - A.z) * u, d = std::hypot(px - j.x, pz - j.z);
    if (d < de || d > ate || !mapa.ready(px, pz)) continue;
    bool livre = true; for (int q = 0; q < N; ++q) if (act[std::size_t(q)]) livre &= std::hypot(x[std::size_t(q)] - px, z[std::size_t(q)] - pz) > 14.f; if (!livre) continue;
    aresta[k] = int(e); t[k] = u * E.len; sentido[k] = (B.x - A.x) * (j.x - px) + (B.z - A.z) * (j.z - pz) > 0 ? 1 : -1; // vem para o lado do jogador
    const float s = float(sentido[k]); yaw[k] = std::atan2((B.x - A.x) * s, (B.z - A.z) * s); lado[k] = 0.7f; x[k] = px - std::cos(yaw[k]) * 0.7f; z[k] = pz + std::sin(yaw[k]) * 0.7f; y[k] = mapa.height(x[k], z[k]) + CHAO;
    vel[k] = VELOCIDADE[TIPO[k]]; passo[k] = frand() * 6.f; inclina[k] = 0; act[k] = true; return true;
  }
  return false;
}

int VidaRoca::seguinte(int i, std::uint32_t no) {
  const RoadGraph::Node &n = g.nodes[no]; int sai = -1, vistos = 0;
  for (std::uint32_t q = n.first; q < n.first + n.count; ++q) if (int(g.adj[q]) != aresta[std::size_t(i)] && g.edges[g.adj[q]].len > 0.3f && frand() * float(++vistos) < 1.f) sai = int(g.adj[q]);
  return sai;
}

Vector3 VidaRoca::gado(int s, int k, float &rumo, float &anda, float &come) const { // fica num canto do pasto, pasta um tempo e caminha até outro ponto do seu pedaço
  const SitioInfo &S = perto[std::size_t(s)]; const unsigned h = S.sem + unsigned(k) * 977u; const float ciclo = 26.f + 8.f * parte(mistura(h)), q = relogio / ciclo + parte(mistura(h + 5u)), n = std::floor(q), f = (q - n) * ciclo, vai = 7.f;
  const auto ponto = [&](float c) { const unsigned r = mistura(h * 31u + unsigned(int(c)) * 7919u); return Vector2{-19.5f + 4.6f * float(k & 1) + (k > 1 ? 1.4f : 0.f) + 2.2f * parte(r), (k > 1 ? 19.5f : 10.5f) + 6.f * parte(r >> 9)}; };
  const Vector2 a = ponto(n), b = ponto(n + 1.f), c = ponto(n - 1.f); const float w = std::clamp((f - (ciclo - vai)) / vai, 0.f, 1.f), u = a.x + (b.x - a.x) * w, d = a.y + (b.y - a.y) * w;
  const auto dir = [&](Vector2 p, Vector2 r) { return std::atan2(S.ux * (r.x - p.x) + S.nx * (r.y - p.y), S.uz * (r.x - p.x) + S.nz * (r.y - p.y)); };
  const float r0 = dir(c, a), r1 = dir(a, b), gira = suave((f - (ciclo - vai - 2.5f)) / 2.5f); rumo = r0 + std::remainder(r1 - r0, 2 * PI) * gira; anda = w > 0 && w < 1 ? std::hypot(b.x - a.x, b.y - a.y) / vai : 0.f;
  come = suave((f - 1.f) / 2.f) * suave((ciclo - vai - 3.f - f) / 2.f) * (std::sin(relogio * 0.11f + float(k) * 2.f) > -0.6f ? 1.f : 0.25f);
  const float X = S.px(u, d), Z = S.pz(u, d); return {X, mapa_ ? mapa_->height(X, Z) : 0.f, Z};
}

void VidaRoca::update(float dt, float hora, float chuva, Vector3 j, float vx, float vz, bool dirigindo, const Streamer &mapa, Physics &phys) {
  relogio += dt; hora_ = hora; chuva_ = chuva; mapa_ = &mapa; if (std::hypot(j.x - jog.x, j.z - jog.z) > 60.f) encher = true; jog = j; // chegou de longe de uma vez: a estrada já tem gente
  if (versao != mapa.version) { // bloco entrou ou saiu (quadro de carregamento): malha nova e cada um volta para a estrada em que estava
    versao = mapa.version; mapa.listasDeTerra(listas); g.build(listas);
    for (int i = 0; i < N; ++i) if (const auto k = std::size_t(i); act[k]) { float u; const int e = g.empty() ? -1 : g.nearestEdge(x[k], z[k], u, 4.f); if (e < 0) { sair(i, phys); continue; } const RoadGraph::Edge &E = g.edges[std::size_t(e)]; aresta[k] = e; t[k] = u; sentido[k] = std::sin(yaw[k]) * (g.nodes[E.b].x - g.nodes[E.a].x) + std::cos(yaw[k]) * (g.nodes[E.b].z - g.nodes[E.a].z) > 0 ? 1 : -1; }
  }
  // ---- sítios mais perto ----
  nS = 0; std::array<float, SITIOS> dist{};
  mapa.forEachSitio([&](const SitioInfo &s) { const float d = std::hypot(s.px(0, 20) - j.x, s.pz(0, 20) - j.z); if (d > 260.f) return; int q = nS < SITIOS ? nS++ : SITIOS - 1; if (q == SITIOS - 1 && nS == SITIOS && dist[std::size_t(q)] > 0 && dist[std::size_t(q)] < d) return;
    while (q > 0 && dist[std::size_t(q - 1)] > d) { dist[std::size_t(q)] = dist[std::size_t(q - 1)]; perto[std::size_t(q)] = perto[std::size_t(q - 1)]; --q; } dist[std::size_t(q)] = d; perto[std::size_t(q)] = s; });
  const auto vira = [](float a) { return JPH::Quat::sRotation(JPH::Vec3::sAxisY(), a); };
  for (int s = 0; s < SITIOS; ++s) for (int k = 0; k < GADO; ++k) { const auto q = std::size_t(s * GADO + k);
    if (s >= nS || dist[std::size_t(s)] > 90.f) { if (!gadoFora[q]) { phys.bodies().SetPosition(corpoGado[q], JPH::RVec3(0, -700.f - float(N + int(q)) * 6.f, 0), JPH::EActivation::DontActivate); phys.bodies().SetLinearAndAngularVelocity(corpoGado[q], JPH::Vec3::sZero(), JPH::Vec3::sZero()); gadoFora[q] = true; } continue; }
    float r, a, c; const Vector3 p = gado(s, k, r, a, c); const JPH::RVec3 o(p.x, p.y + 0.72f, p.z); const JPH::RVec3 era = phys.bodies().GetPosition(corpoGado[q]);
    if (gadoFora[q] || (o - era).LengthSq() > 4.f) { phys.bodies().SetPositionAndRotation(corpoGado[q], o, vira(r), JPH::EActivation::DontActivate); gadoFora[q] = false; } else phys.bodies().MoveKinematic(corpoGado[q], o, vira(r), std::max(dt, 1e-3f)); }
  if (g.empty()) { encher = false; return; }
  // ---- quem passa na estrada ----
  const float cheio = std::clamp(std::min(hora - 4.8f, 20.f - hora), 0.f, 1.f) * (1.f - 0.7f * std::min(1.f, chuva * 1.5f)); const int querem = int(float(N) * cheio + 0.5f);
  for (int i = 0; i < N; ++i) if (const auto k = std::size_t(i); act[k] && std::hypot(x[k] - j.x, z[k] - j.z) > (i < querem ? LONGE : 120.f)) sair(i, phys);
  if (encher && mapa.pending() == 0) { encher = false; for (int i = 0; i < querem; ++i) if (!act[std::size_t(i)]) for (int v = 0; v < 12 && !nascer(i, j, 18.f, 170.f, mapa); ++v) {} }
  else if ((espera -= dt) <= 0) { espera = 1.2f; for (int i = 0; i < querem; ++i) if (!act[std::size_t(i)]) { nascer(i, j, 130.f, LONGE - 20.f, mapa); break; } }
  const float vj = std::hypot(vx, vz);
  for (int i = 0; i < N; ++i) {
    const auto k = std::size_t(i); if (!act[k]) continue;
    const Tipo tp = TIPO[k]; const float fx = std::sin(yaw[k]), fz = std::cos(yaw[k]), dx = j.x - x[k], dz = j.z - z[k], dj = std::hypot(dx, dz), frente = dx * fx + dz * fz, ladoJ = dz * fx - dx * fz; // ladoJ > 0: à direita de quem anda
    float alvo = VELOCIDADE[tp] * (0.9f + 0.03f * float(i)), beira = 0.7f;
    if (dirigindo && vj > 2.f && dj < 34.f && -(dx * vx + dz * vz) > dj * vj * 0.6f) { beira = 2.35f; alvo *= 0.45f; } // vem um carro: encosta na beira e diminui
    if (frente > 0 && frente < (tp == TRATORISTA ? 7.f : 4.2f) && std::fabs(ladoJ) < (dirigindo ? 1.9f : 1.1f)) alvo = 0; // jogador no caminho: para
    for (int q = 0; q < N; ++q) if (const auto o = std::size_t(q); q != i && act[o]) { const float ox = x[o] - x[k], oz = z[o] - z[k], a = ox * fx + oz * fz, b = oz * fx - ox * fz; if (a < 0 || a > 12.f || std::fabs(b) > 2.6f) continue;
      const bool contra = std::sin(yaw[o]) * fx + std::cos(yaw[o]) * fz < 0; if (contra) beira = std::max(beira, 1.75f); else if (a < 7.f) { if (vel[o] < VELOCIDADE[tp] * 0.8f) { if (a < 4.5f) alvo = std::min(alvo, vel[o]); } } }
    vel[k] += std::clamp(alvo - vel[k], -4.f * dt, 1.5f * dt); lado[k] += std::clamp(beira - lado[k], -0.7f * dt, 1.3f * dt) * std::min(1.f, vel[k]);
    float s = vel[k] * dt; passo[k] += s;
    for (int v = 0; v < 8; ++v) { const RoadGraph::Edge &E = g.edges[std::size_t(aresta[k])]; t[k] += s * float(sentido[k]); s = 0; if (t[k] >= 0 && t[k] <= E.len) break;
      const float sobra = t[k] < 0 ? -t[k] : t[k] - E.len; const std::uint32_t no = t[k] < 0 ? E.a : E.b; const int e = seguinte(i, no); if (e < 0) { sentido[k] = -sentido[k]; t[k] = std::clamp(t[k], 0.f, E.len); break; } // fim da estrada: volta
      aresta[k] = e; const RoadGraph::Edge &O = g.edges[std::size_t(e)]; sentido[k] = O.a == no ? 1 : -1; t[k] = sentido[k] > 0 ? 0.f : O.len; s = sobra; }
    const RoadGraph::Edge &E = g.edges[std::size_t(aresta[k])]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b]; const float u = t[k] / E.len, sg = float(sentido[k]), ex = (B.x - A.x) / E.len * sg, ez = (B.z - A.z) / E.len * sg;
    const float qx = A.x + (B.x - A.x) * u - ez * lado[k], qz = A.z + (B.z - A.z) * u + ex * lado[k], mx = qx - x[k], mz = qz - z[k], ml = std::hypot(mx, mz), pode = std::min(ml, (vel[k] * 1.25f + 0.02f) * dt + ml * std::min(1.f, dt * 1.2f) * std::min(1.f, vel[k])); // alcança a linha sem saltar na esquina
    const float nx = x[k] + (ml > 1e-5f ? mx / ml * pode : 0.f), nz = z[k] + (ml > 1e-5f ? mz / ml * pode : 0.f);
    yaw[k] += std::clamp(std::remainder((ml > 0.6f ? std::atan2(mx, mz) : std::atan2(ex, ez)) - yaw[k], 2 * PI), -2.2f * dt, 2.2f * dt);
    x[k] = nx; z[k] = nz; const float h = mapa.height(nx, nz), c = 0.9f, fr = mapa.height(nx + fx * c, nz + fz * c), tr = mapa.height(nx - fx * c, nz - fz * c); y[k] = std::max(h, (fr + tr) * 0.5f) + CHAO * std::clamp(1.9f - std::fabs(lado[k]), 0.f, 1.f); inclina[k] += (-std::atan2(fr - tr, 2 * c) - inclina[k]) * std::min(1.f, dt * 6.f);
    const JPH::RVec3 o(x[k], y[k] + 0.95f, z[k]); if ((o - phys.bodies().GetPosition(corpo[k])).LengthSq() > 4.f) phys.bodies().SetPositionAndRotation(corpo[k], o, vira(yaw[k]), JPH::EActivation::DontActivate); else phys.bodies().MoveKinematic(corpo[k], o, vira(yaw[k]), std::max(dt, 1e-3f));
  }
}

void VidaRoca::bicho(int b, const Material &mat, const Matrix &m, float p, float anda, float come) const {
  const Quadrupede &q = forma[std::size_t(b)]; const float a = std::sin(p * 3.4f) * 0.34f * std::min(1.f, anda), topo = b == CAVALO ? 1.02f : 0.92f;
  DrawMesh(q.corpo, mat, m);
  for (int s = 0; s < 2; ++s) { const float k = s ? -a : a; DrawMesh(q.pernas[s], mat, MatrixMultiply(Matrix{1, 0, 0, 0, 0, 1, 0, 0, 0, k, 1, -k * topo, 0, 0, 0, 1}, m)); } // as diagonais balançam juntas, presas na altura do quadril
  DrawMesh(q.cabeca, mat, MatrixMultiply(MatrixMultiply(MatrixRotateX(q.baixa * come + 0.05f * std::sin(p * 3.4f) * std::min(1.f, anda)), MatrixTranslate(q.pescoco.x, q.pescoco.y, q.pescoco.z)), m));
}

void VidaRoca::draw(Multidao &md, const Material &mat, Vector3 cam) {
  if (!mapa_) return; Frustum olhar; olhar.daCameraAtual(); const bool fraco = md.detalheAte <= 10.f; const float ateGente = fraco ? 60.f : 120.f, ateBicho = fraco ? 110.f : 200.f;
  const auto d2 = [&](float px, float pz) { return (px - cam.x) * (px - cam.x) + (pz - cam.z) * (pz - cam.z); };
  const auto naTela = [&](float px, float py, float pz, float r, float alto) { return olhar.contem(BoundingBox{{px - r, py - 0.5f, pz - r}, {px + r, py + alto, pz + r}}); };
  Color &tinta = mat.maps[MATERIAL_MAP_DIFFUSE].color; const Color antes = tinta; tinta = WHITE;
  struct NoBanco { Matrix m; int i; }; std::array<NoBanco, N> banco; int nB = 0;
  for (int i = 0; i < N; ++i) {
    const auto k = std::size_t(i); if (!act[k] || TIPO[k] == A_PE || d2(x[k], z[k]) > ateBicho * ateBicho || !naTela(x[k], y[k], z[k], 2.2f, 2.8f)) continue;
    const Matrix inc = MatrixRotateX(inclina[k]);
    if (TIPO[k] == CAVALEIRO) { const Matrix m = MatrixMultiply(inc, em(x[k], y[k] + 0.02f * std::fabs(std::sin(passo[k] * 3.4f)), z[k], yaw[k])); bicho(CAVALO, mat, m, passo[k], vel[k], 0); DrawMesh(sela, mat, m); banco[std::size_t(nB++)] = {MatrixMultiply(MatrixTranslate(0, SELA, -0.02f), m), i}; }
    else { const CarType c = TIPO[k] == TRATORISTA ? CarType::TRATOR : CarType::BICICLETA; const float giro = passo[k] / carSpec(c).wheelR; const Matrix m = MatrixMultiply(inc, em(x[k], y[k] + LIFT, z[k], yaw[k])); const int det = d2(x[k], z[k]) < 40.f * 40.f ? ModelosCarro::PERTO : ModelosCarro::LONGE;
      ModelosCarro::desenharCorpo(c, i & 1 ? Color{52, 96, 62, 255} : Color{178, 44, 40, 255}, mat, m, det); ModelosCarro::desenharRodas(c, mat, m, giro, 0, det != ModelosCarro::PERTO); if (c == CarType::BICICLETA) ModelosCarro::desenharPedivela(mat, m, std::fmod(giro * 0.48f, 2 * PI));
      const Vector3 b = ModelosCarro::banco(c); banco[std::size_t(nB++)] = {MatrixMultiply(MatrixTranslate(b.x, b.y, b.z), m), i}; }
  }
  // ---- bichos dos sítios ----
  for (int s = 0; s < nS; ++s) { const SitioInfo &S = perto[std::size_t(s)];
    for (int k = 0; k < GADO; ++k) { float r, a, c; const Vector3 p = gado(s, k, r, a, c); if (d2(p.x, p.z) > ateBicho * ateBicho || !naTela(p.x, p.y, p.z, 1.6f, 2.2f)) continue; const int b = k == 3 ? CAVALO : VACA; bicho(b, mat, em(p.x, p.y, p.z, r), relogio * std::max(a, 0.01f), a * 1.6f, c); }
    for (int k = 0; k < GALINHAS; ++k) { const unsigned h = S.sem + 311u * unsigned(k + 1); const float q = relogio / 3.4f + parte(mistura(h)), n = std::floor(q), w = suave((q - n) * 3.f); // corre um pouco, para e cisca
      const auto ponto = [&](float c) { const unsigned r = mistura(h * 13u + unsigned(int(c)) * 5471u); return Vector2{12.6f + 7.f * parte(r), 33.f + 3.6f * parte(r >> 9)}; }; const Vector2 a = ponto(n), b = ponto(n + 1.f); float X = S.px(a.x + (b.x - a.x) * w, a.y + (b.y - a.y) * w), Z = S.pz(a.x + (b.x - a.x) * w, a.y + (b.y - a.y) * w);
      if (const float jx = X - jog.x, jz = Z - jog.z, l = std::hypot(jx, jz); l < 2.2f && l > 0.01f) { X += jx / l * (2.2f - l); Z += jz / l * (2.2f - l); } // abre caminho para quem chega
      if (d2(X, Z) > 70.f * 70.f) continue; const float Y = mapa_->height(X, Z); if (!naTela(X, Y, Z, 0.4f, 0.6f)) continue; const float r = std::atan2(S.ux * (b.x - a.x) + S.nx * (b.y - a.y), S.uz * (b.x - a.x) + S.nz * (b.y - a.y)); DrawMesh(galinha, mat, MatrixMultiply(MatrixRotateX(w > 0.99f ? 0.45f + 0.35f * std::sin(relogio * 7.f + float(k)) : 0.f), em(X, Y, Z, r))); } }
  if (!md.pronto()) { tinta = antes; return; }
  // ---- gente ----
  std::array<Matrix, SITIOS> enxadas; int nE = 0; md.comecar();
  for (int q = 0; q < nB; ++q) { const auto i = std::size_t(banco[std::size_t(q)].i); if (d2(x[i], z[i]) > ateGente * ateGente) continue; const int var = int(mistura(unsigned(i) * 71u + 9001u) % 97u);
    if (TIPO[i] == BICICLETA) md.pedala = std::fmod(passo[i] / carSpec(CarType::BICICLETA).wheelR * 0.48f, 2 * PI); else if (TIPO[i] == CAVALEIRO) md.montaria = true;
    md.desenharNoBanco(md.tipo(var), TIPO[i] == TRATORISTA ? Multidao::DIRIGIR : Multidao::PILOTAR, TIPO[i] == TRATORISTA ? 0.5f : std::fmod(relogio / 3.f + float(i) * 0.17f, 1.f), banco[std::size_t(q)].m); }
  const auto pessoa = [&](int var, Multidao::Clipe c, float fase, float px, float py, float pz, float r, float corpoA = 0) { if (d2(px, pz) > ateGente * ateGente || !naTela(px, py, pz, 0.7f, 2.2f)) return false; md.jeito = 1701u + unsigned(var) * 13u; md.desenhar(md.tipo(var), c, fase, px, py, pz, r, -1, corpoA); return true; };
  for (int i = 0; i < N; ++i) if (const auto k = std::size_t(i); act[k] && TIPO[k] == A_PE) { const int var = int(mistura(unsigned(i) * 71u + 9001u) % 97u); const bool anda = vel[k] > 0.25f; pessoa(var, anda ? Multidao::ANDAR : Multidao::PARADO, anda ? passo[k] / md.passada(md.tipo(var), Multidao::ANDAR) : relogio / 3.2f, x[k], y[k], z[k], yaw[k]); }
  if (hora_ > 5.5f && hora_ < 21.f) for (int s = 0; s < nS; ++s) { const SitioInfo &S = perto[std::size_t(s)]; const float dentro = std::atan2(S.nx, S.nz), piso = S.piso; const int v = int(mistura(S.sem) % 89u);
    { const float u = Sitios::CASA_U + 2.3f, d = Sitios::CASA_D - Sitios::CASA_HD - 0.45f; pessoa(v, Multidao::SENTAR, 0.5f, S.px(u, d), piso, S.pz(u, d), dentro + PI); } // descansa na varanda
    if (chuva_ < 0.2f && hora_ > 6.f && hora_ < 18.5f) { const float X = S.px(-16.5f, 33.4f), Z = S.pz(-16.5f, 33.4f), bate = std::sin(relogio * 2.1f + float(s)); md.pega = Multidao::DUAS_MAOS; const float r = std::atan2(-S.ux, -S.uz); // capina a horta
      if (pessoa(v + 5, Multidao::PARADO, relogio / 3.2f, X, mapa_->height(X, Z), Z, r, 0.30f + 0.16f * bate)) { const Vector3 m = md.mao(true); enxadas[std::size_t(nE++)] = MatrixMultiply(MatrixRotateX(-0.42f + 0.22f * bate), em(m.x, m.y, m.z, r)); } md.pega = Multidao::NADA;
      const float gx = S.px(Sitios::PORTEIRA + 1.3f, 6.2f), gz = S.pz(Sitios::PORTEIRA + 1.3f, 6.2f), dj = std::hypot(jog.x - gx, jog.z - gz); const bool acena = dj < 16.f && dj > 2.f && std::fmod(relogio, 9.f) < 3.2f; // na porteira, cumprimenta quem chega
      pessoa(v + 3, acena ? Multidao::ACENAR : Multidao::ESPERA, relogio / (acena ? 1.6f : 5.f), gx, mapa_->height(gx, gz), gz, dj < 30.f ? std::atan2(jog.x - gx, jog.z - gz) : dentro + PI); } }
  md.fim(); for (int i = 0; i < nE; ++i) DrawMesh(enxada, mat, enxadas[std::size_t(i)]);
  tinta = antes;
}
