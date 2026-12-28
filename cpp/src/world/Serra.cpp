#include "world/Serra.hpp"
#include "core/AllocCounter.hpp"
#include "map/Terrain.hpp"
#include "raymath.h"
#include "render/Fog.hpp"
#include "render/Glsl.hpp"
#include <algorithm>
#include <cmath>

namespace {
const char *VS = R"(#version 330
in vec3 vertexPosition; in vec3 vertexNormal; uniform mat4 mvp; uniform vec3 uCam; uniform float uProf; out vec3 pos; out vec3 nor; out float alt2;
void main() {
  pos = vertexPosition; nor = vertexNormal; vec3 w = vertexPosition;
  w.y *= 1.0 + 0.9 * smoothstep(3000.0, 7000.0, distance(w.xz, uCam.xz)); // estilizada: ao longe a serra sobe quase o dobro; de perto, a altura é a real
  vec4 p = mvp * vec4(w, 1.0); alt2 = w.y;
  // profundidade própria (o plano de corte do mapa da rua é de 2 km): fica logo atrás do ponto em que a névoa já cobre o mapa da rua (uProf);
  // o que o mapa desenha além dali é só branco e gravaria profundidade na frente dos morros
  p.z = uProf * p.w - 0.045; gl_Position = p;
})";
const char *FS = R"(#version 330
in vec3 pos; in vec3 nor; in float alt2; out vec4 finalColor;
uniform vec3 uCam; uniform vec3 uHoriz; uniform vec3 uSol; uniform vec3 uSolCor; uniform vec3 uCeu; uniform vec4 uPar; uniform float uMar; uniform float uIni;
float vn(vec2 p) { vec2 i = floor(p), f = p - i; f = f * f * (3.0 - 2.0 * f);
  vec4 a = fract((i.x + vec4(0.0, 1.0, 0.0, 1.0)) * 0.1031), b = fract((i.y + vec4(0.0, 0.0, 1.0, 1.0)) * 0.1031);
  vec4 d = a * (b + 33.33) + b * (a + 33.33) + a * (a + 33.33), h = fract((a + b + 2.0 * d) * (a + d));
  return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y); }
void main() {
  vec3 v = vec3(pos.x, alt2, pos.z) - uCam; float d = length(v); if (d < uIni) discard; v /= d; // perto, quem manda é o mapa da rua
  vec3 n = normalize(nor);
  float alt = pos.y + uMar, g = vn(pos.xz * 0.011), g2 = vn(pos.xz * 0.034 + 7.0);
  vec3 campo = vec3(0.30, 0.34, 0.16), mata = vec3(0.066, 0.112, 0.056), altaMata = vec3(0.112, 0.140, 0.080), pedra = vec3(0.36, 0.34, 0.31);
  vec3 c = mix(campo, mata, smoothstep(780.0, 860.0, alt + 90.0 * (g - 0.5)));
  c = mix(c, altaMata, smoothstep(1040.0, 1160.0, alt + 60.0 * (g - 0.5)));
  c = mix(c, pedra, smoothstep(1130.0, 1230.0, alt) * smoothstep(0.60, 0.72, g2) * 0.8); // lajedos: manchas perto do topo
  c *= 0.82 + 0.36 * g2;
  vec3 luz = uCeu * (0.6 + 0.4 * n.y) + uSolCor * max(dot(n, uSol), 0.0) * 0.8;
  float s = max(dot(v, uSol), 0.0); s *= s; s *= s;
  vec3 h = uHoriz + uSolCor * uPar.x * s;                       // o mesmo horizonte do céu: sem emenda
  float ar = 1.0 - exp(-d / uPar.y);                            // azul da distância
  // a cor entra aos poucos com a distância: a planície sai da névoa da cidade e chega ao pé do morro sem falha (antes só o topo tinha cor e boiava no céu)
  float nebl = 1.0 - smoothstep(60.0, 330.0, pos.y + 170.0 * (vn(pos.xz * vec2(0.0011, 0.0016)) - 0.5)); // neblina rala nos vales
  float ve = smoothstep(uIni, uIni + 5500.0, d) * (1.0 - 0.38 * nebl) * (1.0 - uPar.z);
  finalColor = vec4(mix(h, mix(c * luz, h * vec3(0.60, 0.72, 0.84), ar), ve), 1.0);
})";
}

void Serra::iniciar(const Projection &p) {
  const Shader sh = LoadShaderFromMemory(Glsl::fonte(VS).c_str(), Glsl::fonte(FS).c_str());
  ok = IsShaderValid(sh); if (!ok) return;
  auto L = [&](const char *n) { return GetShaderLocation(sh, n); };
  uCam = L("uCam"); uHoriz = L("uHoriz"); uSol = L("uSol"); uSolCor = L("uSolCor"); uCeu = L("uCeu"); uPar = L("uPar"); uMar = L("uMar"); uIni = L("uIni"); uProf = L("uProf");
  mat = LoadMaterialDefault(); mat.shader = sh;
  th = std::thread([this, &p] { Alloc::threadDeFundo(); montar(p); feito = true; });
}

void Serra::montar(const Projection &p) {
  Terrain t(p, 11);
  if (!t.ensure(-LADO - 400, -LADO - 400, LADO + 400, LADO + 400)) return; // sem rede: horizonte limpo, como antes
  t.setOrigin(); mar = t.origem();
  const float passo = 2 * LADO / float(PED * CEL);
  for (int a = 0; a < PED; ++a) for (int b = 0; b < PED; ++b) {
    const float x0 = -LADO + float(a * CEL) * passo, z0 = -LADO + float(b * CEL) * passo;
    Pedaco q; constexpr int V = CEL + 1; Mesh &m = q.m;
    m.vertexCount = V * V; m.triangleCount = CEL * CEL * 2;
    m.vertices = static_cast<float *>(MemAlloc(unsigned(V * V * 3) * sizeof(float))); m.normals = static_cast<float *>(MemAlloc(unsigned(V * V * 3) * sizeof(float)));
    m.indices = static_cast<unsigned short *>(MemAlloc(unsigned(CEL * CEL * 6) * sizeof(unsigned short)));
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < V; ++i) for (int k = 0; k < V; ++k) {
      const float x = x0 + float(i) * passo, z = z0 + float(k) * passo, h = t.height(x, z), e = 60.f;
      const Vector3 n = Vector3Normalize({t.height(x - e, z) - t.height(x + e, z), 2 * e, t.height(x, z - e) - t.height(x, z + e)});
      float *v = m.vertices + (i * V + k) * 3, *w = m.normals + (i * V + k) * 3;
      v[0] = x; v[1] = h; v[2] = z; w[0] = n.x; w[1] = n.y; w[2] = n.z;
      lo = std::min(lo, h); hi = std::max(hi, h);
      if (h + mar > pico) { pico = h + mar; picoX = x; picoZ = z; }
    }
    unsigned short *I = m.indices;
    for (int i = 0; i < CEL; ++i) for (int k = 0; k < CEL; ++k) {
      const auto A = static_cast<unsigned short>(i * V + k), B = static_cast<unsigned short>(A + V), C = static_cast<unsigned short>(A + 1), D = static_cast<unsigned short>(B + 1);
      for (const unsigned short u : {A, C, B, B, C, D}) *I++ = u;
    }
    q.c = {x0 + float(CEL) * passo / 2, (lo + hi) / 2, z0 + float(CEL) * passo / 2}; q.r = std::hypot(float(CEL) * passo * 0.7072f, (hi - lo) / 2);
    pedacos.push_back(q);
  }
  TraceLog(LOG_INFO, "ATJ: serra: %d pedacos, pico de %.0f m em (%.0f, %.0f)", int(pedacos.size()), double(pico), double(picoX), double(picoZ));
}

void Serra::quadro() {
  if (!feito || subidos >= pedacos.size()) return;
  Mesh &m = pedacos[subidos++].m;
  UploadMesh(&m, false); tris += m.triangleCount;
  MemFree(m.vertices); MemFree(m.normals); m.vertices = m.normals = nullptr; // já está na placa (os índices ficam: DrawMesh só desenha indexado se o ponteiro existir)
}

void Serra::desenhar(const Camera3D &cam, float aspecto, const Luz &l) const {
  if (!ok || !subidos || l.nevoa > 0.98f) return;
  const Shader &sh = mat.shader;
  Fog::vec3u(sh, uCam, cam.position); Fog::vec3u(sh, uHoriz, l.horizonte); Fog::vec3u(sh, uSol, l.sol); Fog::vec3u(sh, uSolCor, l.solCor); Fog::vec3u(sh, uCeu, l.ceu); Fog::floatu(sh, uMar, mar);
  // depois da distância opaca o mapa da rua é branco; 0,78 dela no eixo da câmera cobre também os cantos da tela
  constexpr float PERTO = 0.3f, LONGE = 2000.f; // planos de corte do jogo (rlSetClipPlanes)
  const float ini = std::min(l.opaca, 0.97f * LONGE), w = 0.78f * ini;
  Fog::floatu(sh, uIni, ini); Fog::floatu(sh, uProf, (LONGE + PERTO) / (LONGE - PERTO) - 2 * LONGE * PERTO / (LONGE - PERTO) / w + 0.045f / w);
  const Vector4 par{l.clarao, 11000.f, l.nevoa, 0}; SetShaderValue(sh, uPar, &par, SHADER_UNIFORM_VEC4);
  const Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
  const float ty = std::tan(cam.fovy * 0.5f * DEG2RAD), meio = std::atan(ty * std::sqrt(1 + aspecto * aspecto)); // cone que contém a tela
  for (std::size_t i = 0; i < subidos; ++i) {
    const Vector3 v = Vector3Subtract(pedacos[i].c, cam.position); const float d = Vector3Length(v), r = pedacos[i].r;
    if (d > r && std::acos(std::clamp(Vector3DotProduct(v, f) / d, -1.f, 1.f)) > meio + std::asin(r / d)) continue;
    DrawMesh(pedacos[i].m, mat, MatrixIdentity());
  }
}

void Serra::descarregar() {
  if (th.joinable()) th.join();
  for (Pedaco &q : pedacos) UnloadMesh(q.m);
  pedacos.clear(); subidos = 0;
  if (ok) UnloadMaterial(mat);
  ok = false;
}
