#include "game/Festas.hpp"
#include "raymath.h"
#include "render/MeshData.hpp"
#include "rlgl.h"
#include "world/Obra.hpp"
#include "game/Salas.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>

namespace F = PlantaShopping::Festa; namespace C = PlantaShopping::Parque;
namespace {
constexpr float SOBE = PlantaShopping::SOBE, ESCONDE = 60.f; constexpr int ID_QUEM = 139 /* o último da faixa dos atores do cinema */, PEITO = 2, CABECA = 4;
constexpr Color MADEIRA{136, 92, 56, 255}, VERDE{54, 122, 60, 255}, OURO{255, 206, 90, 255}, VERMELHO{200, 36, 42, 255}, BRANCO{248, 246, 240, 255}, UVA{118, 44, 128, 255};
constexpr Color FITA[5] = {{226, 62, 54, 255}, {250, 196, 50, 255}, {52, 140, 84, 255}, {54, 106, 190, 255}, {236, 120, 44, 255}};
/** Peça que brilha sozinha (luzinha, chama, letreiro). */
template <class G> void brilha(Obra &o, G &&g) { o.m.mat = Mat::LUZ_INTERIOR; g(); o.m.mat = Mat::INTERIOR; }
/** Corda frouxa de (u0,v0) a (u1,v1): chama `g(u, v, y, k)` em cada um dos `n` pontos. */
template <class G> void corda(float u0, float v0, float u1, float v1, float y, float barriga, int n, G &&g) { for (int k = 0; k < n; ++k) { const float t = (float(k) + 0.5f) / float(n), s = 2.f * t - 1.f; g(u0 + (u1 - u0) * t, v0 + (v1 - v0) * t, y - barriga * (1.f - s * s), k); } }
void cachoDeUva(Obra &o, float u, float v, float y, Color c) { constexpr float P[7][3] = {{0, 0, 0}, {-0.05f, 0.02f, 0.08f}, {0.05f, 0.02f, 0.08f}, {0, -0.05f, 0.1f}, {-0.05f, -0.03f, 0.17f}, {0.055f, -0.02f, 0.17f}, {0, 0.05f, 0.18f}}; for (const auto &p : P) o.esfera(u + p[0], v + p[1], y + p[2], 0.055f, c, 6); o.caixa(u, v, 0.1f, 0.07f, y + 0.24f, y + 0.27f, VERDE); }

void natal(Obra &o) {
  constexpr float u = F::U, v = F::V; Obra::Anel vaso[4] = {{0.55f, 0, VERMELHO}, {0.7f, 0.5f, OURO}, {0.74f, 0.58f, OURO}, {0.6f, 0.6f, MADEIRA}}; o.torno(u, v, vaso, 4, 16); Obra::Anel tr[2] = {{0.16f, 0.5f, MADEIRA}, {0.12f, 1.3f, MADEIRA}}; o.torno(u, v, tr, 2, 8);
  constexpr int A = 9; for (int k = 0; k < A; ++k) { const float t = float(k) / float(A), y = 1.0f + 7.0f * t, r = 1.55f * (1.f - t) + 0.16f; const Color c{(unsigned char)(34 + 3 * k), (unsigned char)(96 + 5 * k), (unsigned char)(58 + 2 * k), 255}; const Obra::Anel cone[4] = {{r * 0.45f, y - 0.05f, c}, {r, y, c}, {r * 0.82f, y + 0.3f, c}, {r * 0.35f, y + 1.15f, c}}; o.torno(u, v, cone, 4, 16);
    const int n = std::max(4, int(r * 9.f)); for (int i = 0; i < n; ++i) { const float a = 6.2831853f * (float(i) + 0.5f * float(k % 2)) / float(n), s = r * 0.99f; if ((i + k) % 3 == 0) o.esfera(u + s * std::cos(a), v + s * std::sin(a), y - 0.03f, 0.085f, i % 2 ? VERMELHO : OURO, 7); else brilha(o, [&] { o.caixa(u + s * std::cos(a), v + s * std::sin(a), 0.022f, 0.022f, y + 0.02f, y + 0.07f, FITA[std::size_t((i + k) % 5)]); }); } }
  brilha(o, [&] { for (int k = 0; k < 5; ++k) { const float a = 1.2566371f * float(k) + 1.5708f; for (int i = 0; i < 4; ++i) { const float s = 0.07f * float(i) + 0.04f, w = 0.075f - 0.017f * float(i); o.caixa(u + s * std::cos(a), v, w, 0.035f, 8.75f + s * std::sin(a) - w, 8.75f + s * std::sin(a) + w, OURO); } } });
  for (int k = 0; k < 9; ++k) { const float a = 0.7f * float(k) + 0.3f, r = 1.2f + 0.16f * float(k % 3), h = 0.24f + 0.09f * float((k * 5) % 4), w = 0.17f + 0.03f * float(k % 3), pu = u + r * std::cos(a), pv = v + r * std::sin(a); if (pv < v - 0.9f) continue; const Color c = FITA[std::size_t(k % 5)]; o.caixa(pu, pv, w, w, 0, h, c); o.caixa(pu, pv, w + 0.004f, 0.03f, 0, h + 0.004f, BRANCO); o.caixa(pu, pv, 0.03f, w + 0.004f, 0, h + 0.004f, BRANCO); o.caixa(pu, pv, 0.07f, 0.02f, h, h + 0.06f, BRANCO); } // presentes
  // trono, tapete e postes de bengala
  o.caixa(u, F::CADEIRA_V + 0.34f, 0.44f, 0.07f, 0, 1.55f, VERMELHO); o.caixa(u, F::CADEIRA_V + 0.35f, 0.5f, 0.05f, 0, 1.62f, OURO); o.caixa(u, F::CADEIRA_V, 0.36f, 0.3f, 0, 0.44f, VERMELHO); for (const float s : {-1.f, 1.f}) { o.caixa(u + s * 0.43f, F::CADEIRA_V, 0.06f, 0.3f, 0, 0.68f, OURO); o.esfera(u + s * 0.46f, F::CADEIRA_V + 0.35f, 1.68f, 0.07f, OURO, 8); }
  o.caixa(u, 10.9f, 0.62f, 1.05f, 0, 0.012f, Color{168, 28, 34, 255}); for (const float s : {-1.f, 1.f}) for (int k = 0; k < 8; ++k) o.caixa(u + s * 0.8f, 11.9f, 0.045f, 0.045f, 0.18f * float(k), 0.18f * float(k + 1), k % 2 ? BRANCO : VERMELHO);
  // festão com luzinhas nos corrimões do vão
  for (const float w : {11.f, 18.f}) for (float a = 2.4f; a < 12.f; a += 2.1f) corda(a, w - (w < 14 ? 0.05f : -0.05f), a + 2.1f, w - (w < 14 ? 0.05f : -0.05f), SOBE + 1.02f, 0.34f, 12, [&](float x, float z, float y, int k) { o.caixa(x, z, 0.1f, 0.06f, y - 0.05f, y + 0.05f, Color{38, 104, 60, 255}); if (k % 2 == 0) brilha(o, [&] { o.caixa(x, z, 0.02f, 0.075f, y - 0.03f, y + 0.02f, FITA[std::size_t(k / 2 % 5)]); }); });
}
void uva(Obra &o) {
  constexpr float u = F::U, v = F::V; for (const float a : {-1.f, 1.f}) for (const float b : {-1.f, 1.f}) o.caixa(u + a * 1.5f, v + b * 1.35f, 0.07f, 0.07f, 0, 2.6f, MADEIRA); // parreira
  for (const float b : {-1.f, 1.f}) o.caixa(u, v + b * 1.35f, 1.75f, 0.05f, 2.6f, 2.72f, MADEIRA); for (int k = 0; k < 7; ++k) o.caixa(u - 1.5f + 0.5f * float(k), v, 0.04f, 1.6f, 2.72f, 2.8f, MADEIRA);
  for (int k = 0; k < 46; ++k) { const float a = std::fmod(float(k) * 0.618f, 1.f), b = std::fmod(float(k) * 0.387f + 0.2f, 1.f); o.caixa(u - 1.65f + 3.3f * a, v - 1.5f + 3.f * b, 0.2f, 0.16f, 2.8f + 0.03f * float(k % 4), 2.84f + 0.03f * float(k % 4), k % 3 ? VERDE : Color{96, 156, 70, 255}); if (k % 2 == 0) cachoDeUva(o, u - 1.5f + 3.f * b, v - 1.35f + 2.7f * a, 2.32f - 0.04f * float(k % 3), k % 4 ? UVA : Color{196, 92, 122, 255}); }
  for (const float a : {-1.f, 1.f}) { Obra::Anel t[6] = {{0.27f, 0, MADEIRA}, {0.34f, 0.3f, Color{70, 70, 76, 255}}, {0.35f, 0.36f, MADEIRA}, {0.34f, 0.58f, Color{70, 70, 76, 255}}, {0.28f, 0.88f, MADEIRA}, {0.f, 0.881f, MADEIRA}}; o.torno(u + a * 1.0f, v + 0.7f, t, 6, 14); } // tonéis
  o.caixa(u, v - 0.6f, 1.15f, 0.42f, 0, 0.8f, Color{168, 120, 74, 255}); for (int k = 0; k < 4; ++k) { const float x = u - 0.84f + 0.56f * float(k); o.caixa(x, v - 0.6f, 0.25f, 0.34f, 0.8f, 0.92f, MADEIRA); for (int i = 0; i < 4; ++i) cachoDeUva(o, x - 0.1f + 0.2f * float(i % 2), v - 0.74f + 0.28f * float(i / 2), 0.86f, k % 2 ? UVA : i % 2 ? Color{196, 92, 122, 255} : Color{150, 176, 74, 255}); }
  o.caixa(u, F::CADEIRA_V, 0.34f, 0.3f, 0, 0.44f, MADEIRA); // caixote de sentar
  for (const float w : {11.f, 18.f}) for (float a = 2.6f; a < 12.4f; a += 0.95f) { cachoDeUva(o, a, w + (w < 14 ? 0.12f : -0.12f), SOBE - 0.42f, UVA); o.caixa(a + 0.47f, w + (w < 14 ? 0.06f : -0.06f), 0.42f, 0.05f, SOBE - 0.12f, SOBE - 0.06f, VERDE); }
}
void junina(Obra &o) {
  constexpr float u = F::U, v = F::V; for (int k = 0; k < 6; ++k) { const float a = 1.0471976f * float(k); o.caixa(u + 0.42f * std::cos(a), v + 0.42f * std::sin(a), 0.09f, 0.09f, 0, 0.9f - 0.1f * float(k % 2), MADEIRA); } for (int k = 0; k < 4; ++k) { o.caixa(u, v + (k % 2 ? 0.3f : -0.3f), 0.62f, 0.08f, 0.16f * float(k), 0.16f * float(k + 1), Color{112, 74, 44, 255}); } // fogueira de mentira
  brilha(o, [&] { for (int k = 0; k < 7; ++k) { const float a = 0.9f * float(k), r = k ? 0.2f : 0.f, h = k ? 1.1f + 0.14f * float(k % 3) : 1.7f; const Obra::Anel c[3] = {{0.2f, 0.35f, k % 2 ? Color{255, 150, 40, 255} : Color{255, 96, 30, 255}}, {0.15f, 0.8f, Color{255, 196, 70, 255}}, {0.f, h, Color{255, 226, 130, 255}}}; o.torno(u + r * std::cos(a), v + r * std::sin(a), c, 3, 6); } });
  for (const float a : {-1.f, 1.f}) for (const float b : {0.f, 1.f}) o.caixa(u + a * 1.25f, F::CADEIRA_V - 0.55f + 0.95f * b, 0.05f, 0.05f, 0, 2.3f, MADEIRA); for (int k = 0; k < 10; ++k) o.caixa(u - 1.35f + 0.3f * float(k), F::CADEIRA_V - 0.08f, 0.15f, 0.62f, 2.3f, 2.36f, k % 2 ? BRANCO : VERMELHO); for (const float a : {-1.f, 1.f}) { o.caixa(u + a * 0.85f, F::CADEIRA_V - 0.4f, 0.36f, 0.2f, 0, 0.85f, Color{196, 150, 92, 255}); for (int k = 0; k < 4; ++k) o.caixa(u + a * 0.85f - 0.24f + 0.16f * float(k), F::CADEIRA_V - 0.4f, 0.05f, 0.07f, 0.85f, 0.95f, k % 2 ? Color{210, 160, 96, 255} : FITA[1]); } o.caixa(u, F::CADEIRA_V, 0.34f, 0.28f, 0, 0.44f, MADEIRA); // barraca
  for (int l = 0; l < 5; ++l) { const float a = 2.8f + 2.3f * float(l); corda(a, 11.f, a, 18.f, SOBE + 2.7f, 0.5f, 20, [&](float x, float z, float y, int k) { o.caixa(x, z, 0.004f, 0.17f, y, y + 0.01f, BRANCO); const Color c = FITA[std::size_t((k + l * 2) % 5)]; const Vector3 p0 = o.f.p(x, z - 0.12f, y), p1 = o.f.p(x, z + 0.12f, y), p2 = o.f.p(x, z + 0.12f, y - 0.3f), p3 = o.f.p(x, z, y - 0.2f), p4 = o.f.p(x, z - 0.12f, y - 0.3f); for (const auto &q : {std::array<Vector3, 3>{p0, p1, p3}, {p1, p2, p3}, {p0, p3, p4}}) { o.m.tri(q[0], q[1], q[2], c); o.m.tri(q[0], q[2], q[1], c); } }); } // bandeirinhas
  for (const float a : {4.f, 8.6f}) { const Obra::Anel b[6] = {{0.12f, SOBE + 0.2f, FITA[1]}, {0.42f, SOBE + 0.7f, FITA[0]}, {0.5f, SOBE + 0.95f, FITA[3]}, {0.42f, SOBE + 1.2f, FITA[1]}, {0.16f, SOBE + 1.55f, FITA[0]}, {0.f, SOBE + 1.6f, FITA[0]}}; o.torno(a, 16.3f, b, 6, 10); } // balões de enfeite, presos
}
void carrossel(Obra &o) { // origem no eixo; o prato gira
  using C::RAIO; const Obra::Anel p[4] = {{RAIO, 0.16f, Color{250, 226, 170, 255}}, {RAIO, C::BASE, VERMELHO}, {RAIO - 0.12f, C::BASE + 0.001f, Color{236, 206, 150, 255}}, {0.f, C::BASE + 0.002f, Color{236, 206, 150, 255}}}; o.torno(0, 0, p, 4, 24); const Obra::Anel e[2] = {{0.16f, C::BASE, OURO}, {0.16f, 2.75f, OURO}}; o.torno(0, 0, e, 2, 10);
  for (int k = 0; k < 24; ++k) { const float a0 = 0.2617994f * float(k), a1 = a0 + 0.2617994f; const Color c = k / 2 % 2 ? BRANCO : FITA[std::size_t(k / 4 % 5)]; const auto q = [&](float r, float a, float y) { return o.f.p(r * std::cos(a), r * std::sin(a), y); }; const Vector3 topo = o.f.p(0, 0, 3.05f), x = q(RAIO + 0.1f, a0, 2.6f), y = q(RAIO + 0.1f, a1, 2.6f); o.m.tri(topo, y, x, c); o.m.tri(topo, x, y, c); o.m.quad2(x, y, q(RAIO + 0.1f, a1, 2.42f), q(RAIO + 0.1f, a0, 2.42f), c); if (k % 2) brilha(o, [&] { o.caixa((RAIO + 0.11f) * std::cos(a0), (RAIO + 0.11f) * std::sin(a0), 0.03f, 0.03f, 2.48f, 2.54f, OURO); }); }
  for (int k = 0; k < 6; ++k) { const float a = 1.0471976f * float(k), c = std::cos(a), s = std::sin(a), tu = -s, tv = c, y = C::BASE; const auto bola = [&](float fr, float lado, float h, float r, Color q) { o.esfera(1.15f * c + tu * fr + c * lado, 1.15f * s + tv * fr + s * lado, y + h, r, q, 8); }; const Color b{(unsigned char)(150 - 14 * (k % 3)), (unsigned char)(100 - 10 * (k % 3)), 60, 255}, esc{66, 42, 28, 255}; // capivaras em fila
    bola(-0.14f, 0, 0.32f, 0.17f, b); bola(0.02f, 0, 0.32f, 0.18f, b); bola(0.17f, 0, 0.33f, 0.16f, b); bola(0.36f, 0, 0.47f, 0.115f, b); bola(0.46f, 0, 0.44f, 0.08f, Color{118, 78, 46, 255}); for (const float l : {-1.f, 1.f}) { bola(0.3f, l * 0.07f, 0.58f, 0.03f, esc); bola(0.42f, l * 0.08f, 0.5f, 0.016f, esc); for (const float f : {-0.18f, 0.2f}) o.caixa(1.15f * c + tu * f + c * l * 0.09f, 1.15f * s + tv * f + s * l * 0.09f, 0.035f, 0.035f, y, y + 0.2f, esc); } const Obra::Anel h[2] = {{0.018f, y, OURO}, {0.018f, 2.5f, OURO}}; o.torno(1.15f * c + tu * 0.24f, 1.15f * s + tv * 0.24f, h, 2, 6); }
}
}

std::string Festas::hoje() { char b[8]; const std::time_t z = std::time(nullptr); std::strftime(b, sizeof b, "%m-%d", std::localtime(&z)); return b; }
int Festas::daData(const DadosShopping &d, const std::string &dia) { for (std::size_t i = 0; i < d.festas.size(); ++i) if (dia.size() == 5 && d.festas[i].de <= dia && dia <= d.festas[i].ate) return int(i); return -1; }

void Festas::criar(const Shader &mundo, Multidao *m, const DadosShopping &d, const std::string &dia) {
  md = m; mat = LoadMaterialDefault(); mat.shader = mundo; std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1}; const auto faz = [&](auto &&g) { MeshData q; q.param = -1; q.mat = Mat::INTERIOR; Obra o{q, cv, ci, f, 0}; g(o); q.indexar(); return q.upload(); };
  prato = faz(carrossel); const int i = daData(d, dia); if (i < 0) return; festa = &d.festas[std::size_t(i)]; modelo = md ? md->indice(festa->modelo.c_str()) : -1;
  enfeite = faz(festa->id == "natal" ? natal : festa->id == "uva" ? uva : junina);
  if (festa->id == "natal") { // casaco, cinto, gorro e barba, presos às juntas do peito e da cabeça
    roupa[0] = faz([](Obra &o) { o.caixa(0, 0.15f, 0.03f, 0.02f, -0.24f, 0.2f, BRANCO); o.caixa(0, 0.02f, 0.215f, 0.17f, -0.27f, -0.20f, Color{30, 28, 30, 255}); o.caixa(0, 0.185f, 0.045f, 0.012f, -0.28f, -0.19f, OURO); });
    roupa[1] = faz([](Obra &o) { const Obra::Anel g[4] = {{0.122f, 0.095f, VERMELHO}, {0.112f, 0.17f, VERMELHO}, {0.06f, 0.25f, VERMELHO}, {0.02f, 0.29f, VERMELHO}}; o.torno(0, 0, g, 4, 14); const Obra::Anel p[4] = {{0.118f, 0.068f, BRANCO}, {0.138f, 0.082f, BRANCO}, {0.134f, 0.112f, BRANCO}, {0.11f, 0.122f, BRANCO}}; o.torno(0, 0.005f, p, 4, 16); o.esfera(0.06f, -0.05f, 0.27f, 0.034f, BRANCO, 8); o.esfera(0, 0.092f, -0.055f, 0.066f, BRANCO, 9); o.esfera(0, 0.10f, -0.115f, 0.05f, BRANCO, 9); for (const float s : {-1.f, 1.f}) { o.esfera(s * 0.055f, 0.075f, -0.04f, 0.045f, BRANCO, 8); o.esfera(s * 0.03f, 0.118f, -0.018f, 0.02f, BRANCO, 7); } });
  }
}
void Festas::descarregar(Physics &phys) { for (Mesh *m : {&enfeite, &prato, &roupa[0], &roupa[1]}) { if (m->vertexCount) UnloadMesh(*m); *m = Mesh{}; } if (!corpo.IsInvalid()) { phys.bodies().RemoveBody(corpo); phys.bodies().DestroyBody(corpo); corpo = {}; } festa = nullptr; }

void Festas::ocupar(const Lugar &l, Physics &phys) {
  if (!festa || !l.ok) return; const Vector3 p = l.f.p(F::U, (F::V + 1.35f + F::CADEIRA_V - 0.35f) * 0.5f, l.y + 1.3f); const JPH::RVec3 q(p.x, p.y, p.z); const JPH::Quat g = JPH::Quat::sRotation(JPH::Vec3::sAxisY(), l.f.yaw(0, 1));
  if (corpo.IsInvalid()) corpo = phys.bodies().CreateAndAddBody(JPH::BodyCreationSettings(new JPH::BoxShape(JPH::Vec3(1.2f, 1.3f, (F::V + 1.7f - F::CADEIRA_V) * 0.5f), 0.02f), q, g, JPH::EMotionType::Static, Layer::STATIC), JPH::EActivation::DontActivate); else phys.bodies().SetPositionAndRotation(corpo, q, g, JPH::EActivation::DontActivate);
}
void Festas::acao(Vivo &v, int &presentes) {
  if (!festa) return; char b[200]; const bool ganha = diaGanhou != v.dia; const std::string &t = ganha ? festa->ganha : festa->falas[std::size_t(vez++) % festa->falas.size()]; std::snprintf(b, sizeof b, "%s: \"%s\"", festa->quem.c_str(), t.c_str()); v.avisar(b, 5.f);
  if (ganha) { diaGanhou = v.dia; v.vida = std::min(100.f, v.vida + festa->vida); presentes = std::min(20, presentes + festa->presente); v.salvar = true; }
}
void Festas::passageiro(const Lugar &l, int i, float &x, float &y, float &z, float &yaw) const { const float a = 2.0943951f * float(i) + giro(), c = std::cos(a), s = std::sin(a); const Vector3 p = l.f.p(C::U + 1.15f * c + s * 0.1f, C::V + 1.15f * s - c * 0.1f, l.y + C::BASE + 0.06f); x = p.x; y = p.y; z = p.z; yaw = l.f.yaw(-s, c); }

void Festas::desenhar(const Lugar &l, const Camera3D &cam, const Font &fonte, bool comParque) const {
  if (!l.ok) return; const auto em = [&](float u, float v, float y, float g) { const float c = std::cos(g), s = std::sin(g); const Vector3 p = l.f.p(u, v, l.y + y); Matrix m = MatrixIdentity(); m.m0 = l.f.ex * c + l.f.ix * s; m.m2 = l.f.ez * c + l.f.iz * s; m.m8 = l.f.ix * c - l.f.ex * s; m.m10 = l.f.iz * c - l.f.ez * s; m.m12 = p.x; m.m13 = p.y; m.m14 = p.z; return m; };
  if (comParque) DrawMesh(prato, mat, em(C::U, C::V, 0, giro())); if (!festa) return; DrawMesh(enfeite, mat, em(0, 0, 0, 0)); const Vector3 q = l.f.p(F::U, F::CADEIRA_V, l.y); const float d = Vector3Distance(q, cam.position);
  if (md && md->pronto() && modelo >= 0 && d < 34.f) { const float g = l.f.yaw(0, -1); md->comecar(); md->desenhar(modelo, Multidao::SENTAR, 0.5f, q.x, q.y, q.z, g, ID_QUEM); const Matrix a = md->naJunta(PEITO), b = md->naJunta(CABECA); md->fim(); if (roupa[0].vertexCount) { rlDisableBackfaceCulling(); DrawMesh(roupa[0], mat, a); DrawMesh(roupa[1], mat, b); rlEnableBackfaceCulling(); } }
  if (d > 30.f) return; rlDrawRenderBatchActive(); rlDisableBackfaceCulling(); for (const float s : {-1.f, 1.f}) { const Vector3 p = l.f.p(7.0f, 14.5f + s * 3.62f, l.y + SOBE - 0.24f); if ((cam.position.x - p.x) * l.f.ix * s + (cam.position.z - p.z) * l.f.iz * s > 0) Salas::escrever(fonte, {p.x, p.y, p.z, l.f.yaw(0, s), 0.36f, OURO, festa->titulo.c_str()}); } rlDrawRenderBatchActive(); rlEnableBackfaceCulling();
}
