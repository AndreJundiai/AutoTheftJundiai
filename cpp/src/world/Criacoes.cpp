#include "world/Criacoes.hpp"
#include "game/Programador.hpp"
#include "render/MeshData.hpp"
#include "raymath.h"
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
using P = Programador;
constexpr Color BR{255, 255, 255, 255}; constexpr float VIDA_FOGOS = 9.f;
/** Meia largura, altura e meio comprimento com tamanho 1. */
constexpr Vector3 MEDIDA[P::CHUVA] = {{1.7f, 1.2f, 3.2f}, {0.6f, 1.2f, 0.6f}, {0.8f, 7.f, 0.8f}, {0.8f, 1.6f, 0.8f}, {2.2f, 3.2f, 0.12f}, {0.4f, 1.9f, 0.3f}, {2.6f, 0.6f, 1.8f}, {0, 0, 0}, {0, 0, 0}, {0.55f, 2.9f, 0.55f}, {1.5f, 0.7f, 1.5f}};
void caixa(MeshData &m, float x, float y, float z, float hx, float hy, float hz, Color c = BR) {
  const Vector3 o{x, y, z}, p[8] = {{x - hx, y - hy, z - hz}, {x + hx, y - hy, z - hz}, {x + hx, y + hy, z - hz}, {x - hx, y + hy, z - hz}, {x - hx, y - hy, z + hz}, {x + hx, y - hy, z + hz}, {x + hx, y + hy, z + hz}, {x - hx, y + hy, z + hz}};
  constexpr int f[6][4] = {{4, 5, 6, 7}, {1, 0, 3, 2}, {5, 1, 2, 6}, {0, 4, 7, 3}, {7, 6, 2, 3}, {0, 1, 5, 4}};
  for (const auto &q : f) m.quadOut(p[q[0]], p[q[1]], p[q[2]], p[q[3]], c, o);
}
/** Sólido de revolução: perfil (raio, altura) de baixo para cima; `faixa`: gomos alternados de branco. */
void torno(MeshData &m, const Vector2 *p, int n, int lados, Color c = BR, bool faixa = false, bool esfera = false) {
  for (int k = 0; k + 1 < n; ++k) for (int i = 0; i < lados; ++i) {
    const float a = 2 * PI * float(i) / float(lados), b = 2 * PI * float(i + 1) / float(lados), sa = std::sin(a), ca = std::cos(a), sb = std::sin(b), cb = std::cos(b);
    const Vector3 q[4] = {{p[k].x * sa, p[k].y, p[k].x * ca}, {p[k].x * sb, p[k].y, p[k].x * cb}, {p[k + 1].x * sb, p[k + 1].y, p[k + 1].x * cb}, {p[k + 1].x * sa, p[k + 1].y, p[k + 1].x * ca}};
    const float dr = p[k].x - p[k + 1].x, dy = p[k + 1].y - p[k].y, l = std::sqrt(dr * dr + dy * dy) + 1e-6f; const Vector3 na{sa * dy / l, dr / l, ca * dy / l}, nb{sb * dy / l, dr / l, cb * dy / l};
    m.param = faixa && (i * 6 / lados) % 2 ? -1.f : 0.f; const int v[6] = {0, 1, 2, 0, 2, 3}; for (int j : v) m.vert(q[j], esfera ? Vector3Normalize(q[j]) : j == 0 || j == 3 ? na : nb, {0, 0}, c);
  }
  m.param = 0;
}
void boneco(MeshData &m, bool bracos) { // robô e estátua
  for (const float s : {-1.f, 1.f}) { caixa(m, s * 0.15f, 0.36f, 0, 0.10f, 0.36f, 0.12f); caixa(m, s * 0.15f, 0.05f, 0.05f, 0.12f, 0.05f, 0.18f); if (bracos) caixa(m, s * 0.40f, 1.05f, 0, 0.07f, 0.34f, 0.08f); }
  caixa(m, 0, 1.06f, 0, 0.31f, 0.34f, 0.18f); caixa(m, 0, 1.64f, 0, 0.21f, 0.18f, 0.19f); caixa(m, 0, 1.43f, 0, 0.07f, 0.05f, 0.07f);
}
}

void Criacoes::malhas() {
  if (malha[0].vertexCount) return;
  const auto pronta = [&](int k, MeshData &m) { malha[k] = m.upload(); };
  { MeshData m; const float w = 1.7f, h = 1.2f, l = 3.2f; const Vector3 o{0, 0.3f, 0.8f}; // sobe para a frente
    m.quadOut({-w, 0, -l}, {w, 0, -l}, {w, h, l}, {-w, h, l}, BR, o); m.quadOut({-w, 0, l}, {w, 0, l}, {w, h, l}, {-w, h, l}, BR, o); m.quadOut({-w, 0, -l}, {w, 0, -l}, {w, 0, l}, {-w, 0, l}, BR, o);
    for (const float s : {-1.f, 1.f}) { m.quadOut({s * w, 0, -l}, {s * w, 0, l}, {s * w, h, l}, {s * w, 0.01f, -l}, BR, o); }
    m.param = -1; for (int k = 0; k < 3; ++k) { const float z = -2.2f + float(k) * 1.6f, y = h * (z + l) / (2 * l) + 0.012f, y1 = h * (z + 0.35f + l) / (2 * l) + 0.012f; m.quadOut({-w * 0.9f, y, z}, {w * 0.9f, y, z}, {w * 0.9f, y1, z + 0.35f}, {-w * 0.9f, y1, z + 0.35f}, Color{245, 245, 240, 255}, o); } // faixas
    pronta(P::RAMPA, m); }
  { MeshData m; caixa(m, 0, 0.6f, 0, 0.6f, 0.6f, 0.6f); m.param = -1; for (const float s : {-1.f, 1.f}) { caixa(m, s * 0.56f, 0.6f, 0, 0.05f, 0.62f, 0.62f, {236, 236, 230, 255}); caixa(m, 0, 0.6f + s * 0.56f, 0, 0.62f, 0.05f, 0.62f, {236, 236, 230, 255}); } pronta(P::BLOCO, m); }
  { MeshData m; for (int k = 0; k < 7; ++k) { const float r = 0.8f - 0.07f * float(k); m.param = 0; caixa(m, 0, 0.5f + float(k) * 0.95f, 0, r, 0.42f, r); m.param = -1; caixa(m, 0, 0.95f + float(k) * 0.95f, 0, r + 0.06f, 0.05f, r + 0.06f, {230, 230, 226, 255}); } m.param = 0; caixa(m, 0, 6.85f, 0, 0.06f, 0.45f, 0.06f); pronta(P::TORRE, m); }
  { MeshData m; Vector2 p[13]; for (int k = 0; k <= 12; ++k) { const float a = PI * float(k) / 12.f; p[k] = {0.8f * std::sin(a), -0.8f * std::cos(a)}; } torno(m, p, 13, 24, BR, true, true); pronta(P::BOLA, m); } // centro na origem: gira com o corpo
  { MeshData m; m.param = -1; for (const float s : {-1.f, 1.f}) caixa(m, s * 1.8f, 1.f, 0, 0.07f, 1.f, 0.07f, {96, 100, 108, 255}); caixa(m, 0, 2.6f, 0, 2.2f, 0.62f, 0.10f, {24, 26, 34, 255}); m.param = 0; for (const float s : {-1.f, 1.f}) { caixa(m, 0, 2.6f + s * 0.60f, 0, 2.24f, 0.05f, 0.13f); caixa(m, s * 2.2f, 2.6f, 0, 0.05f, 0.62f, 0.13f); } pronta(P::LETREIRO, m); }
  { MeshData m; boneco(m, false); m.param = -1; for (const float s : {-1.f, 1.f}) caixa(m, s * 0.09f, 1.68f, 0.19f, 0.045f, 0.045f, 0.012f, {120, 240, 255, 255}); caixa(m, 0, 1.10f, 0.185f, 0.16f, 0.11f, 0.012f, {30, 34, 44, 255}); caixa(m, 0, 1.92f, 0, 0.015f, 0.10f, 0.015f, {60, 62, 70, 255}); pronta(P::ROBO, m); }
  { MeshData m; caixa(m, 0, -0.30f, 0, 0.065f, 0.32f, 0.075f); m.param = -1; caixa(m, 0, -0.66f, 0, 0.08f, 0.07f, 0.09f, {60, 62, 70, 255}); braco = m.upload(); } // pendurado do ombro
  { MeshData m; caixa(m, 0, 0.28f, 0, 2.6f, 0.28f, 1.8f); m.param = -1; caixa(m, 0, 0.58f, 0, 2.6f, 0.03f, 1.8f, {74, 56, 44, 255}); for (const float s : {-1.f, 1.f}) { caixa(m, s * 2.45f, 2.1f, -1.6f, 0.07f, 1.5f, 0.07f, {60, 62, 70, 255}); caixa(m, s * 1.9f, 1.15f, -1.2f, 0.35f, 0.55f, 0.3f, {26, 27, 32, 255}); } caixa(m, 0, 3.6f, -1.6f, 2.5f, 0.07f, 0.07f, {60, 62, 70, 255}); m.param = -2; for (int k = 0; k < 6; ++k) caixa(m, -2.f + 0.8f * float(k), 3.45f, -1.55f, 0.10f, 0.10f, 0.10f, k % 2 ? Color{255, 214, 90, 255} : Color{255, 110, 170, 255}); pronta(P::PALCO, m); }
  { MeshData m; constexpr Vector2 p[] = {{0.3f, -0.35f}, {1.2f, -0.28f}, {2.2f, 0.f}, {1.3f, 0.26f}, {0.95f, 0.34f}}; torno(m, p, 5, 28); m.param = -1; constexpr Vector2 q[] = {{0.95f, 0.34f}, {0.80f, 0.68f}, {0.48f, 0.92f}, {0.01f, 1.0f}}; for (int k = 0; k < 3; ++k) { const Vector2 d[2] = {q[k], q[k + 1]}; MeshData c; torno(c, d, 2, 20, {150, 214, 236, 255}); for (float &v : c.inf) (void)v; for (std::size_t v = 0; v < c.inf.size(); v += 2) c.inf[v + 1] = -1; m.pos.insert(m.pos.end(), c.pos.begin(), c.pos.end()); m.nrm.insert(m.nrm.end(), c.nrm.begin(), c.nrm.end()); m.uv.insert(m.uv.end(), c.uv.begin(), c.uv.end()); m.inf.insert(m.inf.end(), c.inf.begin(), c.inf.end()); m.col.insert(m.col.end(), c.col.begin(), c.col.end()); }
    m.param = -2; for (int k = 0; k < 10; ++k) { const float a = 0.628f * float(k); caixa(m, 1.75f * std::sin(a), -0.10f, 1.75f * std::cos(a), 0.09f, 0.06f, 0.09f, k % 2 ? Color{255, 230, 120, 255} : Color{140, 255, 190, 255}); } pronta(P::DISCO, m); }
  { MeshData m; m.param = -1; caixa(m, 0, 0.3f, 0, 0.55f, 0.3f, 0.55f, {190, 188, 182, 255}); caixa(m, 0, 0.68f, 0, 0.45f, 0.08f, 0.45f, {206, 204, 198, 255}); MeshData b; boneco(b, true); for (std::size_t k = 1; k < b.pos.size(); k += 3) b.pos[k] += 0.76f; m.pos.insert(m.pos.end(), b.pos.begin(), b.pos.end()); m.nrm.insert(m.nrm.end(), b.nrm.begin(), b.nrm.end()); m.uv.insert(m.uv.end(), b.uv.begin(), b.uv.end()); m.inf.insert(m.inf.end(), b.inf.begin(), b.inf.end()); m.col.insert(m.col.end(), b.col.begin(), b.col.end()); pronta(P::ESTATUA, m); }
  { MeshData m; constexpr Vector2 p[] = {{1.5f, 0}, {1.5f, 0.55f}, {1.32f, 0.55f}, {1.30f, 0.30f}}; torno(m, p, 4, 28); constexpr Vector2 h[] = {{0.16f, 0.2f}, {0.13f, 1.1f}, {0.62f, 1.32f}, {0.58f, 1.38f}, {0.02f, 1.28f}}; torno(m, h, 5, 18); constexpr Vector2 g[] = {{1.31f, 0.42f}, {0.01f, 0.42f}}; MeshData a; torno(a, g, 2, 24, {92, 168, 206, 255}); for (std::size_t v = 0; v < a.inf.size(); v += 2) a.inf[v + 1] = -1; m.pos.insert(m.pos.end(), a.pos.begin(), a.pos.end()); m.nrm.insert(m.nrm.end(), a.nrm.begin(), a.nrm.end()); m.uv.insert(m.uv.end(), a.uv.begin(), a.uv.end()); m.inf.insert(m.inf.end(), a.inf.begin(), a.inf.end()); m.col.insert(m.col.end(), a.col.begin(), a.col.end()); pronta(P::FONTE, m); }
}

void Criacoes::descarregar() { limpar(); for (Mesh &m : malha) { if (m.vertexCount) UnloadMesh(m); m = Mesh{}; } if (braco.vertexCount) UnloadMesh(braco); braco = Mesh{}; }

Vector2 Criacoes::meia(int t, float tam) { return t >= 0 && t < P::CHUVA && MEDIDA[t].x > 0 ? Vector2{MEDIDA[t].x * tam, std::max(0.3f, MEDIDA[t].z) * tam} : Vector2{0, 0}; }

bool Criacoes::por(int tipo, float x, float y, float z, float giro, float tam, Color cor, const char *texto) {
  if (tipo < 0 || tipo >= P::CHUVA || !fis) return false;
  Coisa *c = nullptr; for (Coisa &q : coisa) if (q.tipo < 0) { c = &q; break; }
  if (!c) return false;
  *c = Coisa{}; c->tipo = tipo; c->x = x; c->y = y; c->z = z; c->giro = giro; c->tam = tam; c->cor = cor; c->nasceu = t; std::snprintf(c->texto, sizeof c->texto, "%s", texto);
  const Vector3 m = Vector3Scale(MEDIDA[tipo], tam); if (m.x <= 0) return true;
  JPH::RefConst<JPH::Shape> forma; bool bola = tipo == P::BOLA;
  if (bola) forma = new JPH::SphereShape(m.x);
  else if (tipo == P::RAMPA) { const JPH::Vec3 v[6] = {{-m.x, 0, -m.z}, {m.x, 0, -m.z}, {-m.x, 0, m.z}, {m.x, 0, m.z}, {-m.x, m.y, m.z}, {m.x, m.y, m.z}}; JPH::ConvexHullShapeSettings s(v, 6, 0.01f); if (auto r = s.Create(); r.IsValid()) forma = r.Get(); }
  else forma = new JPH::RotatedTranslatedShape(JPH::Vec3(0, m.y * 0.5f, 0), JPH::Quat::sIdentity(), new JPH::BoxShape(JPH::Vec3(m.x, m.y * 0.5f, std::max(0.08f, m.z)), 0.02f));
  if (!forma) return true;
  JPH::BodyCreationSettings s(forma, JPH::RVec3(x, y + (bola ? m.x + 0.3f : 0.f), z), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), giro), bola ? JPH::EMotionType::Dynamic : JPH::EMotionType::Static, bola ? Layer::MOVING : Layer::STATIC);
  s.mFriction = 0.7f; if (bola) { s.mRestitution = 0.55f; s.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia; s.mMassPropertiesOverride.mMass = 14.f * tam; s.mLinearDamping = 0.25f; s.mAngularDamping = 0.3f; }
  c->corpo = fis->bodies().CreateAndAddBody(s, bola ? JPH::EActivation::Activate : JPH::EActivation::DontActivate); return true;
}

void Criacoes::limpar() { for (Coisa &c : coisa) { if (!c.corpo.IsInvalid() && fis) { fis->bodies().RemoveBody(c.corpo); fis->bodies().DestroyBody(c.corpo); } c = Coisa{}; } }

void Criacoes::update(float dt) {
  t += dt;
  for (Coisa &c : coisa) {
    if (c.tipo == P::FOGOS && t - c.nasceu > VIDA_FOGOS) c = Coisa{};
    if (c.tipo < 0) continue;
    const float idade = t - c.nasceu, nasce = std::min(1.f, idade * 2.2f), e = c.tam * nasce * (2.f - nasce); // brota do chão
    Matrix R = MatrixRotateY(c.giro); Vector3 p{c.x, c.y, c.z};
    if (c.tipo == P::BOLA && !c.corpo.IsInvalid()) { const auto q = fis->bodies().GetRotation(c.corpo); const auto r = fis->bodies().GetPosition(c.corpo); R = QuaternionToMatrix({q.GetX(), q.GetY(), q.GetZ(), q.GetW()}); p = {float(r.GetX()), float(r.GetY()), float(r.GetZ())}; c.x = p.x; c.z = p.z; if (p.y > c.y - 6.f) c.y = p.y - MEDIDA[P::BOLA].x * c.tam; else fis->bodies().SetPositionAndRotation(c.corpo, JPH::RVec3(c.x, c.y + 2.f, c.z), JPH::Quat::sIdentity(), JPH::EActivation::Activate); }
    else if (c.tipo == P::DISCO) { R = MatrixRotateY(t * 0.9f); p.y += 5.f + 0.35f * std::sin(t * 1.1f) + 1.2f * c.tam; p.x += 1.6f * std::sin(t * 0.4f); p.z += 1.6f * std::cos(t * 0.33f); }
    else if (c.tipo == P::ROBO) { R = MatrixMultiply(MatrixRotateZ(0.10f * std::sin(t * 6.f)), MatrixRotateY(c.giro + 0.5f * std::sin(t * 3.f))); p.y += 0.07f * std::fabs(std::sin(t * 6.f)); }
    c.pose = MatrixMultiply(MatrixMultiply(MatrixScale(e, e, e), R), MatrixTranslate(p.x, p.y, p.z));
  }
}

void Criacoes::desenhar(const Material &mat, const Camera3D &cam, const Font &fonte) const {
  Material m = mat; MaterialMap mapas[12]; std::copy_n(mat.maps, 12, mapas); m.maps = mapas; // só a cor muda
  for (const Coisa &c : coisa) {
    if (c.tipo < 0 || c.tipo == P::FOGOS || Vector3Distance(cam.position, {c.x, c.y, c.z}) > 260.f) continue;
    mapas[MATERIAL_MAP_DIFFUSE].color = c.cor; DrawMesh(malha[c.tipo], m, c.pose);
    if (c.tipo == P::ROBO) for (const float s : {-1.f, 1.f}) DrawMesh(braco, m, MatrixMultiply(MatrixMultiply(MatrixRotateX(-1.4f - 1.2f * std::sin(t * 6.f + s)), MatrixTranslate(s * 0.39f, 1.34f, 0)), c.pose));
    if (c.tipo != P::LETREIRO) continue;
    rlDrawRenderBatchActive(); const Vector2 q = MeasureTextEx(fonte, c.texto, 64, 0); const float e = std::min(0.92f / 64.f, 3.9f / std::max(1.f, q.x));
    const Color k{(unsigned char)std::min(255, c.cor.r + 60), (unsigned char)std::min(255, c.cor.g + 60), (unsigned char)std::min(255, c.cor.b + 60), 255};
    for (int f = 0; f < 2; ++f) { rlPushMatrix(); rlMultMatrixf(MatrixToFloat(c.pose)); if (f) rlRotatef(180, 0, 1, 0); rlTranslatef(0, 2.6f, 0.115f); rlScalef(e, -e, e); DrawTextEx(fonte, c.texto, {-q.x * 0.5f, -32.f}, 64, 0, k); rlPopMatrix(); }
    rlDisableBackfaceCulling(); rlDrawRenderBatchActive(); rlEnableBackfaceCulling();
  }
}

void Criacoes::brilhos(const Camera3D &cam) const {
  for (const Coisa &c : coisa) {
    if (Vector3Distance(cam.position, {c.x, c.y, c.z}) > 200.f) continue;
    if (c.tipo == P::FONTE) for (int k = 0; k < 40; ++k) { // jatos em arco
      const float f = std::fmod(t * 0.9f + float(k) * 0.137f, 1.f), a = float(k % 8) * 0.785f, r = 0.95f * f * c.tam; DrawCube({c.x + std::sin(a) * r, c.y + (1.35f + 2.4f * f - 3.3f * f * f) * c.tam, c.z + std::cos(a) * r}, 0.05f, 0.08f, 0.05f, Color{206, 236, 250, 210}); }
    if (c.tipo != P::FOGOS) continue;
    for (int b = 0; b < 6; ++b) { // seis rojões em sequência
      const float u = t - c.nasceu - 0.3f - 1.1f * float(b); if (u < 0 || u > 2.7f) continue;
      const float ox = c.x + 4.f * std::sin(float(b) * 2.4f), oz = c.z + 4.f * std::cos(float(b) * 2.4f), topo = c.y + 17.f + 3.f * float(b % 3);
      if (u < 0.9f) { DrawCube({ox, c.y + (topo - c.y) * u / 0.9f, oz}, 0.12f, 0.5f, 0.12f, Color{255, 226, 150, 255}); continue; }
      const float q = u - 0.9f, r = 6.5f * c.tam * (1.f - std::exp(-2.4f * q)); const unsigned char al = (unsigned char)(255.f * std::max(0.f, 1.f - q / 1.8f));
      const Color k = b % 3 == 0 ? c.cor : b % 3 == 1 ? Color{255, 214, 90, 255} : Color{255, 110, 170, 255};
      for (int i = 0; i < 48; ++i) { const float y = 1.f - 2.f * (float(i) + 0.5f) / 48.f, s = std::sqrt(1.f - y * y), a = 2.39996f * float(i); DrawCube({ox + s * std::sin(a) * r, topo + y * r - 1.4f * q * q, oz + s * std::cos(a) * r}, 0.17f, 0.17f, 0.17f, Color{k.r, k.g, k.b, al}); }
    }
  }
}

std::string Criacoes::salvo() const { // tipo:x:y:z:giro:tam:rrggbb:texto;…
  std::string s; char b[110];
  for (const Coisa &c : coisa) if (c.tipo >= 0 && c.tipo != P::FOGOS) { char q[20]; std::snprintf(q, sizeof q, "%s", c.texto); for (char *p = q; *p; ++p) if (*p == ' ' || *p == ';' || *p == ':') *p = '_'; std::snprintf(b, sizeof b, "%d:%.1f:%.1f:%.1f:%.2f:%.1f:%02x%02x%02x:%s;", c.tipo, double(c.x), double(c.y), double(c.z), double(c.giro), double(c.tam), c.cor.r, c.cor.g, c.cor.b, c.tipo == P::LETREIRO && q[0] ? q : "-"); s += b; }
  return s;
}

void Criacoes::abrir(const std::string &s) {
  for (std::size_t a = 0; a < s.size();) {
    std::size_t f = s.find(';', a); if (f == std::string::npos) f = s.size();
    int tipo; float x, y, z, g, e; unsigned cor; char q[20] = "";
    if (std::sscanf(s.substr(a, f - a).c_str(), "%d:%f:%f:%f:%f:%f:%x:%19s", &tipo, &x, &y, &z, &g, &e, &cor, q) == 8 && e > 0.3f && e < 3.f && tipo != P::FOGOS) { for (char *p = q; *p; ++p) if (*p == '_') *p = ' '; por(tipo, x, y, z, g, e, Color{(unsigned char)(cor >> 16), (unsigned char)(cor >> 8), (unsigned char)cor, 255}, q); }
    a = f + 1;
  }
}
