#include "ui/Simulador.hpp"
#include "game/Programador.hpp"
#include "render/Glsl.hpp"
#include "render/MeshData.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
using P = Programador;
constexpr Color BR{255, 255, 255, 255}; 
constexpr const char *VS = R"(#version 330
in vec3 vertexPosition; in vec3 vertexNormal; in vec4 vertexColor; in vec2 vertexTexCoord2;
uniform mat4 mvp; uniform mat4 matModel; uniform vec4 colDiffuse; out vec3 cor;
void main() { vec3 n = normalize(mat3(matModel) * vertexNormal); float p = vertexTexCoord2.y;
  vec3 base = vertexColor.rgb * (p < -0.5 ? vec3(1.0) : colDiffuse.rgb);
  float luz = p < -1.5 ? 1.15 : 0.42 + 0.62 * max(0.0, dot(n, normalize(vec3(0.42, 0.78, 0.46)))) + 0.10 * n.y;
  cor = base * luz; gl_Position = mvp * vec4(vertexPosition, 1.0); }
)";
constexpr const char *FS = R"(#version 330
in vec3 cor; out vec4 finalColor;
void main() { finalColor = vec4(cor, 1.0); }
)";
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

void Simulador::carregar() {
  if (tela.id) return;
  tela = LoadRenderTexture(LARG, ALT); SetTextureFilter(tela.texture, TEXTURE_FILTER_BILINEAR);
  sh = LoadShaderFromMemory(Glsl::fonte(VS).c_str(), Glsl::fonte(FS).c_str()); mat = LoadMaterialDefault(); mat.shader = sh;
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
  { MeshData m; caixa(m, 0, 0.32f, 0, 0.42f, 0.18f, 0.9f); caixa(m, 0, 0.62f, -0.1f, 0.34f, 0.15f, 0.45f, {60, 80, 100, 255}); m.param = -1; for (const float a : {-1.f, 1.f}) for (const float b : {-0.55f, 0.55f}) caixa(m, a * 0.42f, 0.18f, b, 0.07f, 0.18f, 0.18f, {24, 24, 28, 255}); carrinho = m.upload(); }
}

void Simulador::descarregar() {
  for (Mesh &m : malha) { if (m.vertexCount) UnloadMesh(m); m = Mesh{}; }
  if (braco.vertexCount) { UnloadMesh(braco); UnloadMesh(carrinho); UnloadRenderTexture(tela); UnloadMaterial(mat); /* leva o shader junto */ }
  braco = carrinho = Mesh{}; tela = RenderTexture2D{};
}

int Simulador::por(int tipo, int quantos, float tam, Color cor, const char *texto) {
  int n = 0;
  for (Coisa &c : coisa) if (c.tipo < 0 && n < quantos) { c = Coisa{}; c.tipo = tipo; c.tam = tam; c.cor = cor; c.nasceu = t; c.giro = 0.25f; std::snprintf(c.texto, sizeof c.texto, "%s", texto); ++n; }
  // arruma tudo em até duas fileiras, com espaço para a maior
  const int total = quantas(), porLinha = total > 5 ? (total + 1) / 2 : total; float maior = 1; for (const Coisa &c : coisa) if (c.tipo >= 0) maior = std::max(maior, c.tam);
  const float vao = (total == 1 ? 0.f : 3.6f) * maior; int k = 0;
  for (Coisa &c : coisa) if (c.tipo >= 0) { const int col = k % porLinha, lin = k / porLinha; c.x = (float(col) - float(porLinha - 1) * 0.5f) * vao; c.z = total > 5 ? (float(lin) - 0.5f) * vao * 1.5f : 0.f; ++k; }
  float alta = 0; for (const Coisa &c : coisa) if (c.tipo == P::TORRE || c.tipo == P::FOGOS) alta = std::max(alta, 5.f * c.tam); // a câmera recua para caber
  longe = 7.5f * maior + float(porLinha) * vao * 0.75f + alta; return n;
}

void Simulador::quadro(float dt, const Font &fonte) {
  if (!tela.id || vazio()) return;
  t += dt;
  for (Coisa &c : coisa) {
    if (c.tipo < 0) continue;
    const float idade = t - c.nasceu, nasce = std::min(1.f, idade * 1.6f), e = c.tam * nasce * (2.f - nasce); // cresce ao aparecer
    Matrix R = MatrixRotateY(c.giro); Vector3 p{c.x, 0, c.z};
    if (c.tipo == P::BOLA) { p.y = 0.8f * e + 2.4f * c.tam * std::fabs(std::cos(t * 2.1f + c.x)); R = MatrixMultiply(MatrixRotateX(t * 1.3f), MatrixRotateY(t * 0.5f)); }
    else if (c.tipo == P::DISCO) { R = MatrixRotateY(t * 0.9f); p.y = 2.4f * c.tam + 0.35f * std::sin(t * 1.1f); p.x += 0.7f * std::sin(t * 0.6f); }
    else if (c.tipo == P::ROBO) { R = MatrixMultiply(MatrixRotateZ(0.10f * std::sin(t * 6.f)), MatrixRotateY(c.giro + 0.5f * std::sin(t * 3.f))); p.y = 0.07f * std::fabs(std::sin(t * 6.f)); }
    c.pose = MatrixMultiply(MatrixMultiply(MatrixScale(e, e, e), R), MatrixTranslate(p.x, p.y, p.z));
  }
  BeginTextureMode(tela); const Color a = chuva > 0 ? Color{66, 78, 96, 255} : chuva < 0 ? Color{92, 176, 240, 255} : Color{40, 62, 104, 255}, b = chuva > 0 ? Color{120, 130, 142, 255} : chuva < 0 ? Color{246, 226, 170, 255} : Color{116, 146, 188, 255};
  ClearBackground(a); DrawRectangleGradientV(0, 0, LARG, ALT, a, b); if (chuva < 0) DrawCircle(LARG - 90, 70, 34, Color{255, 236, 140, 255});
  const float g = 0.35f * std::sin(t * 0.35f), alto = std::max(2.f, longe * 0.16f); Camera3D cam{{std::sin(g) * longe, alto + longe * 0.22f, std::cos(g) * longe}, {0, alto, 0}, {0, 1, 0}, 46.f, CAMERA_PERSPECTIVE};
  BeginMode3D(cam); DrawPlane({0, 0, 0}, {80, 80}, chuva > 0 ? Color{54, 60, 70, 255} : Color{62, 74, 92, 255}); for (int k = -10; k <= 10; ++k) { DrawLine3D({float(k) * 3.f, 0.01f, -30}, {float(k) * 3.f, 0.01f, 30}, Color{104, 122, 150, 255}); DrawLine3D({-30, 0.01f, float(k) * 3.f}, {30, 0.01f, float(k) * 3.f}, Color{104, 122, 150, 255}); }
  cena(fonte); brilhos(); EndMode3D();
  if (chuva > 0) for (int k = 0; k < 140; ++k) { const float x = std::fmod(float(k) * 73.7f, float(LARG)), y = std::fmod(float(k) * 131.3f + t * 620.f, float(ALT)); DrawLineV({x, y}, {x - 3, y + 16}, Color{200, 220, 240, 130}); }
  EndTextureMode();
}

void Simulador::desenhar(Rectangle r) const { // corta para caber sem esticar
  if (!tela.id) return;
  const float k = std::min(float(LARG) / r.width, float(ALT) / r.height), w = r.width * k, h = r.height * k;
  DrawTexturePro(tela.texture, {(float(LARG) - w) * 0.5f, (float(ALT) - h) * 0.5f, w, -h}, r, {0, 0}, 0, WHITE);
}

void Simulador::cena(const Font &fonte) const {
  Material m = mat; MaterialMap mapas[12]; std::copy_n(mat.maps, 12, mapas); m.maps = mapas; // só a cor muda
  for (const Coisa &c : coisa) {
    if (c.tipo < 0 || c.tipo == P::FOGOS) continue;
    mapas[MATERIAL_MAP_DIFFUSE].color = c.cor; DrawMesh(malha[c.tipo], m, c.pose);
    if (c.tipo == P::ROBO) for (const float s : {-1.f, 1.f}) DrawMesh(braco, m, MatrixMultiply(MatrixMultiply(MatrixRotateX(-1.4f - 1.2f * std::sin(t * 6.f + s)), MatrixTranslate(s * 0.39f, 1.34f, 0)), c.pose));
    if (c.tipo == P::RAMPA) { // um carrinho sobe, salta e volta
      const float u = std::fmod(t * 0.45f, 1.f), z = -5.5f + 13.f * u, rampa = std::clamp((z + 3.2f) / 6.4f, 0.f, 1.f), voo = z > 3.2f ? z - 3.2f : 0.f, y = z > 3.2f ? std::max(0.f, 1.2f + 0.34f * voo - 0.2f * voo * voo) : 1.2f * rampa;
      mapas[MATERIAL_MAP_DIFFUSE].color = Color{250, 205, 60, 255}; DrawMesh(carrinho, m, MatrixMultiply(MatrixMultiply(MatrixRotateX(z > -3.2f && z < 3.2f ? -0.19f : 0.f), MatrixTranslate(0, y, z)), c.pose));
    }
    if (c.tipo != P::LETREIRO) continue;
    rlDrawRenderBatchActive(); const Vector2 q = MeasureTextEx(fonte, c.texto, 64, 0); const float e = std::min(0.92f / 64.f, 3.9f / std::max(1.f, q.x));
    const Color k{(unsigned char)std::min(255, c.cor.r + 60), (unsigned char)std::min(255, c.cor.g + 60), (unsigned char)std::min(255, c.cor.b + 60), 255};
    rlPushMatrix(); rlMultMatrixf(MatrixToFloat(c.pose)); rlTranslatef(0, 2.6f, 0.125f); rlScalef(e, -e, e); DrawTextEx(fonte, c.texto, {-q.x * 0.5f, -32.f}, 64, 0, k); rlPopMatrix();
    rlDisableBackfaceCulling(); rlDrawRenderBatchActive(); rlEnableBackfaceCulling();
  }
}

void Simulador::brilhos() const {
  for (const Coisa &c : coisa) {
    if (c.tipo == P::FONTE) for (int k = 0; k < 40; ++k) { // jatos em arco
      const float f = std::fmod(t * 0.9f + float(k) * 0.137f, 1.f), a = float(k % 8) * 0.785f, r = 0.95f * f * c.tam; DrawCube({c.x + std::sin(a) * r, (1.35f + 2.4f * f - 3.3f * f * f) * c.tam, c.z + std::cos(a) * r}, 0.05f, 0.08f, 0.05f, Color{206, 236, 250, 210}); }
    if (c.tipo != P::FOGOS) continue;
    for (int b = 0; b < 3; ++b) { // três rojões que se repetem
      const float u = std::fmod(t - c.nasceu + 0.9f * float(b), 2.7f), ox = c.x + 1.8f * std::sin(float(b) * 2.4f), topo = (3.4f + 0.7f * float(b)) * c.tam;
      if (u < 0.7f) { DrawCube({ox, topo * u / 0.7f, c.z}, 0.05f, 0.22f, 0.05f, Color{255, 226, 150, 255}); continue; }
      const float q = u - 0.7f, r = 1.9f * c.tam * (1.f - std::exp(-2.4f * q)); const unsigned char al = (unsigned char)(255.f * std::max(0.f, 1.f - q / 2.f)); const Color k = b == 0 ? c.cor : b == 1 ? Color{255, 214, 90, 255} : Color{255, 110, 170, 255};
      for (int i = 0; i < 48; ++i) { const float y = 1.f - 2.f * (float(i) + 0.5f) / 48.f, s = std::sqrt(1.f - y * y), a = 2.39996f * float(i); DrawCube({ox + s * std::sin(a) * r, topo + y * r - 0.3f * q * q, c.z + s * std::cos(a) * r}, 0.07f, 0.07f, 0.07f, Color{k.r, k.g, k.b, al}); }
    }
  }
}
