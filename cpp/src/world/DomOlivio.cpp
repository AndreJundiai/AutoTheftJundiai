#include "world/DomOlivio.hpp"
#include "map/ChunkBuilder.hpp"
#include "physics/Physics.hpp"
#include "render/MeshData.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cstring>
#include <cstdlib>

// ============================================================================ lugar (porte do Game._findDom do JS)
DomPose DomPose::achar(const std::vector<RoadPiece> &pistas, const std::vector<std::string> &nomes, float sx, float sz) {
  DomPose p;
  if (pistas.empty()) return p;
  auto retiro = [&](const RoadPiece &r) { return r.nome >= 0 && std::size_t(r.nome) < nomes.size() && nomes[std::size_t(r.nome)].find("Retiro") != std::string::npos; };
  // trecho mais perto, com preferência (−60 m) para a Rua do Retiro
  int best = -1; float bd = 1e9f, bt = 0;
  for (std::size_t i = 0; i < pistas.size(); ++i) {
    const RoadPiece &r = pistas[i];
    const float vx = r.bx - r.ax, vz = r.bz - r.az, l2 = vx * vx + vz * vz;
    const float t = l2 > 0 ? std::clamp(((sx - r.ax) * vx + (sz - r.az) * vz) / l2, 0.f, 1.f) : 0.f;
    const float d = std::hypot(sx - (r.ax + vx * t), sz - (r.az + vz * t)) - (retiro(r) ? 60.f : 0.f);
    if (d < bd) { bd = d; best = int(i); bt = t; }
  }
  if (best < 0) return p;
  const RoadPiece &r = pistas[std::size_t(best)];
  TraceLog(LOG_INFO, "ATJ: Dom Olivio: rua escolhida '%s' (%.0f m)", r.nome >= 0 && std::size_t(r.nome) < nomes.size() ? nomes[std::size_t(r.nome)].c_str() : "?", double(bd));
  if (std::getenv("ATJ_DOM_DEBUG"))
    for (const RoadPiece &e : pistas) {
      const float d = std::hypot((e.ax + e.bx) / 2 - sx, (e.az + e.bz) / 2 - sz);
      if (d < 150) TraceLog(LOG_INFO, "  trecho %.0f m: %s", double(d), e.nome >= 0 && std::size_t(e.nome) < nomes.size() ? nomes[std::size_t(e.nome)].c_str() : "(sem nome)");
    }
  float dx = r.bx - r.ax, dz = r.bz - r.az;
  const float L = std::hypot(dx, dz);
  if (L < 0.01f) return p;
  dx /= L; dz /= L;
  const float nx0 = r.ax + (r.bx - r.ax) * bt, nz0 = r.az + (r.bz - r.az) * bt; // ponto da rua em frente à loja
  float nx = -dz, nz = dx; // normal da rua apontando para o lado da loja
  if ((sx - nx0) * nx + (sz - nz0) * nz < 0) { nx = -nx; nz = -nz; }
  const float h = std::atan2(-nx, -nz), along0 = (sx - nx0) * dx + (sz - nz0) * dz;
  // quantos pedaços de outras ruas atravessam o prédio nesta posição
  auto intrusoes = [&](float ox, float oz) {
    DomPose q; q.ok = true; q.x = ox; q.z = oz; q.girar(h);
    int k = 0;
    for (const RoadPiece &e : pistas) {
      if (std::hypot(e.ax - ox, e.az - oz) > 160.f && std::hypot(e.bx - ox, e.bz - oz) > 160.f) continue;
      for (int s = 0; s <= 10; ++s) {
        const float t = s / 10.f;
        float lx, lz; q.local(e.ax + (e.bx - e.ax) * t, e.az + (e.bz - e.az) * t, lx, lz);
        if (std::fabs(lx) < DomCfg::W / 2 + 4 && lz < 3 && lz > -DomCfg::D - 4) ++k;
      }
    }
    return k;
  };
  int melhor = 1 << 30;
  for (int off = 0; off <= 70 && melhor > 0; off += 2)
    for (int sg = 1; sg >= -1; sg -= 2) {
      if (off == 0 && sg < 0) continue;
      const float al = along0 + float(off * sg);
      const float ox = nx0 + dx * al + nx * DomCfg::SET, oz = nz0 + dz * al + nz * DomCfg::SET;
      const int k = intrusoes(ox, oz);
      if (k < melhor) { melhor = k; p.x = ox; p.z = oz; }
      if (k == 0) break;
    }
  p.girar(h); p.ok = true;
  return p;
}

// ============================================================================ textura-atlas (gerada em código, como o canvas do JS)
namespace {
constexpr int A = 1024;
struct Reg { float x, y, w, h; };
constexpr Reg FACHADA{0, 0, 512, 256}, LOGO{512, 0, 512, 256}, FOLHA{0, 256, 256, 256}, PEDRA{256, 256, 256, 128}, SEBE{256, 384, 256, 128},
              PISO{512, 256, 256, 256}, TETO{768, 256, 256, 256}, VAGA{512, 512, 256, 256}, BRANCO{1000, 1000, 16, 16};
constexpr Reg PRAT[3] = {{0, 512, 512, 128}, {0, 640, 512, 128}, {0, 768, 512, 128}};
inline Reg placa(int k) { return Reg{768, 512 + 64.f * k, 256, 64}; }
const char *PLACAS[6] = {"HORTIFRUTI", "PADARIA", "AÇOUGUE", "BEBIDAS", "MERCEARIA", "CAIXAS"};
const Color COR_PLACA[6] = {{46, 139, 87, 255}, {211, 32, 42, 255}, {211, 32, 42, 255}, {43, 63, 143, 255}, {43, 63, 143, 255}, {211, 32, 42, 255}};
const Color VERMELHO{211, 32, 42, 255}, AZUL{43, 63, 143, 255};

unsigned rnd(unsigned &s) { s = s * 1664525u + 1013904223u; return s >> 8; }
float rf(unsigned &s) { return float(rnd(s) & 0xffff) / 65535.f; }

void rect(Image &im, float x, float y, float w, float h, Color c) { ImageDrawRectangle(&im, int(x), int(y), int(w), int(h), c); }
// sujeira/variação em pontinhos (como os Math.random do canvas)
void pontos(Image &im, Reg r, int n, int v0, int dv, int alpha, unsigned &s, int tam = 2) {
  for (int i = 0; i < n; ++i) {
    const unsigned char v = (unsigned char)(v0 + int(rf(s) * dv));
    rect(im, r.x + rf(s) * (r.w - tam), r.y + rf(s) * (r.h - tam), float(tam), float(tam), Color{v, v, (unsigned char)std::max(0, v - 4), (unsigned char)alpha});
  }
}
void texto(Image &im, const Font &f, const char *t, float x, float y, float tam, Color c, bool centro = false, float larg = 0) {
  if (centro) x += (larg - MeasureTextEx(f, t, tam, 0).x) * 0.5f;
  ImageDrawTextEx(&im, f, t, Vector2{x, y}, tam, 0, c);
}

Image gerarAtlas(const Font &f) {
  Image im = GenImageColor(A, A, BLANK);
  unsigned s = 12345;
  // painéis de concreto claro com juntas e as diagonais em "V"
  rect(im, FACHADA.x, FACHADA.y, FACHADA.w, FACHADA.h, Color{217, 215, 210, 255});
  pontos(im, FACHADA, 2600, 200, 30, 90, s);
  for (int k = 0; k < 4; ++k) rect(im, 0, k * 64.f, 512, 2, Color{120, 118, 112, 190});
  for (int k = 0; k < 8; ++k) rect(im, k * 64.f, 0, 2, 256, Color{120, 118, 112, 190});
  ImageDrawLineEx(&im, Vector2{0, 0}, Vector2{256, 256}, 5, Color{150, 148, 142, 230});
  ImageDrawLineEx(&im, Vector2{256, 256}, Vector2{512, 0}, 5, Color{150, 148, 142, 230});
  // letreiro: selo vermelho "EMPÓRIO", "DOM" azul grande e "olivio" embaixo (fundo transparente)
  rect(im, LOGO.x + 60, LOGO.y + 15, 150, 40, VERMELHO);
  texto(im, f, "EMPÓRIO", LOGO.x + 66, LOGO.y + 17, 34, WHITE, true, 138);
  texto(im, f, "DOM", LOGO.x + 49, LOGO.y + 58, 150, Color{0, 0, 0, 60});
  texto(im, f, "DOM", LOGO.x + 45, LOGO.y + 54, 150, AZUL);
  texto(im, f, "olivio", LOGO.x + 180, LOGO.y + 190, 58, AZUL);
  // jardim vertical
  rect(im, FOLHA.x, FOLHA.y, FOLHA.w, FOLHA.h, Color{61, 93, 34, 255});
  for (int i = 0; i < 1600; ++i) {
    const float r = rf(s);
    const Color c = r < 0.35f ? Color{185, 194, 90, 255} : r < 0.7f ? Color{110, 143, 44, 255} : Color{47, 77, 27, 255};
    ImageDrawCircle(&im, int(FOLHA.x + 3 + rf(s) * 250), int(FOLHA.y + 3 + rf(s) * 250), int(2 + rf(s) * 3), c);
  }
  // muro de pedra
  rect(im, PEDRA.x, PEDRA.y, PEDRA.w, PEDRA.h, Color{106, 90, 72, 255});
  for (int row = 0; row < 4; ++row)
    for (int x = (row % 2) * -20; x < 256; x += 44) {
      const unsigned char v = (unsigned char)(rf(s) * 40);
      const float x0 = std::max(0.f, float(x + 2)), x1 = std::min(254.f, float(x + 42));
      if (x1 > x0) rect(im, PEDRA.x + x0, PEDRA.y + row * 32.f + 2, x1 - x0, 28, Color{(unsigned char)(120 + v), (unsigned char)(100 + v), (unsigned char)(78 + v), 255});
    }
  // sebe
  rect(im, SEBE.x, SEBE.y, SEBE.w, SEBE.h, Color{47, 84, 32, 255});
  for (int i = 0; i < 1800; ++i) { const float v = rf(s); rect(im, SEBE.x + rf(s) * 252, SEBE.y + rf(s) * 125, 3, 2, Color{(unsigned char)(40 + v * 50), (unsigned char)(80 + v * 60), (unsigned char)(30 + v * 20), 255}); }
  // piso cerâmico
  rect(im, PISO.x, PISO.y, PISO.w, PISO.h, Color{232, 228, 220, 255});
  pontos(im, PISO, 900, 210, 30, 128, s);
  for (int i = 0; i <= 4; ++i) { rect(im, PISO.x + std::min(254, i * 64), PISO.y, 2, 256, Color{189, 182, 170, 255}); rect(im, PISO.x, PISO.y + std::min(254, i * 64), 256, 2, Color{189, 182, 170, 255}); }
  // teto com luminárias
  rect(im, TETO.x, TETO.y, TETO.w, TETO.h, Color{74, 76, 80, 255});
  for (int x : {40, 160}) rect(im, TETO.x + x, TETO.y + 20, 56, 216, Color{255, 250, 240, 255});
  // prateleiras cheias de embalagens (3 variações)
  const Color pal[3][7] = {{{217, 75, 75, 255}, {240, 180, 41, 255}, {46, 139, 87, 255}, {63, 127, 214, 255}, {255, 255, 255, 255}, {229, 122, 161, 255}, {255, 122, 0, 255}},
                           {{30, 158, 158, 255}, {107, 79, 163, 255}, {255, 255, 255, 255}, {63, 127, 214, 255}, {155, 209, 75, 255}, {242, 242, 242, 255}, {240, 180, 41, 255}},
                           {{138, 28, 28, 255}, {58, 90, 42, 255}, {212, 160, 23, 255}, {91, 45, 142, 255}, {192, 192, 192, 255}, {29, 63, 143, 255}, {217, 75, 75, 255}}};
  for (int sd = 0; sd < 3; ++sd) {
    const Reg r = PRAT[sd];
    rect(im, r.x, r.y, r.w, r.h, Color{42, 42, 42, 255});
    int x = 0, k = sd * 7;
    while (x < 512) {
      const int bw = 14 + (k * 13) % 22, bh = 60 + (k * 29) % 62, w = std::min(bw - 2, 511 - x);
      const Color c = pal[sd][k % 7];
      if (w > 0) {
        rect(im, r.x + x + 1, r.y + 128 - bh, float(w), float(bh), c);
        rect(im, r.x + x + 3, r.y + 128 - bh * 0.62f, float(std::max(1, w - 4)), bh * 0.18f, Color{255, 255, 255, 140}); // rótulo
      }
      x += bw; ++k;
    }
  }
  // estacionamento: asfalto com as linhas das vagas (2,5 m de largura numa textura de 10 m)
  rect(im, VAGA.x, VAGA.y, VAGA.w, VAGA.h, Color{70, 71, 74, 255});
  pontos(im, VAGA, 1400, 60, 40, 160, s);
  for (int k = 0; k < 4; ++k) rect(im, VAGA.x + 2 + k * 64.f, VAGA.y + 8, 4, 104, Color{225, 225, 220, 255});
  for (int k = 0; k < 4; ++k) rect(im, VAGA.x + 2 + k * 64.f, VAGA.y + 144, 4, 104, Color{225, 225, 220, 255});
  // placas das seções
  for (int k = 0; k < 6; ++k) {
    const Reg r = placa(k);
    rect(im, r.x, r.y, r.w, r.h, COR_PLACA[k]);
    texto(im, f, PLACAS[k], r.x, r.y + 12, 38, WHITE, true, r.w);
  }
  rect(im, BRANCO.x - 8, BRANCO.y - 8, 32, 32, WHITE);
  return im;
}

// ============================================================================ geometria (em coordenadas locais do Dom)
struct Obra {
  const DomPose &p;
  MeshData *M = nullptr;
  Vector3 W(float lx, float ly, float lz) const { float x, z; p.mundo(lx, lz, x, z); return Vector3{x, p.y + ly, z}; }
  // retângulo: canto o, eixos u (U m) e v (V m), normal para fora n (tudo local); a textura repete a cada tu × tv metros
  // (0 = estica a região uma vez). Cada célula repetida vira um quad (a atlas não repete sozinha).
  void face(Vector3 o, Vector3 u, Vector3 v, float U, float V, Vector3 n, Reg r, float tu, float tv, Color c) {
    const Vector3 cr{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
    const bool vira = cr.x * n.x + cr.y * n.y + cr.z * n.z < 0;
    const float su = tu > 0 ? tu : U, sv = tv > 0 ? tv : V;
    const int nu = std::max(1, int(std::ceil(U / su - 1e-3f))), nv = std::max(1, int(std::ceil(V / sv - 1e-3f)));
    const float px = 1.f / A;
    for (int i = 0; i < nu; ++i) for (int j = 0; j < nv; ++j) {
      const float a0 = i * su, a1 = std::min(U, (i + 1) * su), b0 = j * sv, b1 = std::min(V, (j + 1) * sv);
      const float fu = (a1 - a0) / su, fv = (b1 - b0) / sv;
      const float u0 = (r.x + 1) * px, u1 = (r.x + 1 + (r.w - 2) * fu) * px;
      const float vb = (r.y + r.h - 1) * px, vt = (r.y + r.h - 1 - (r.h - 2) * fv) * px; // imagem: y para baixo
      auto P = [&](float a, float b) { return W(o.x + u.x * a + v.x * b, o.y + u.y * a + v.y * b, o.z + u.z * a + v.z * b); };
      const Vector3 A0 = P(a0, b0), B0 = P(a1, b0), C0 = P(a1, b1), D0 = P(a0, b1);
      const Vector2 tA{u0, vb}, tB{u1, vb}, tC{u1, vt}, tD{u0, vt};
      // o giro do mundo é uma rotação (não espelha): a ordem local vale no mundo
      if (!vira) M->quadUV(A0, B0, C0, D0, tA, tB, tC, tD, c);
      else M->quadUV(A0, D0, C0, B0, tA, tD, tC, tB, c);
    }
  }
  // caixa de centro (x,y,z) e meias medidas; faces: bit 0 +x, 1 −x, 2 +y, 3 −y, 4 +z, 5 −z
  void box(float x, float y, float z, float hx, float hy, float hz, Reg r, float tile, Color c, int faces = 0x37, float tileV = -1) {
    const float tv = tileV < 0 ? tile : tileV;
    if (faces & 1) face({x + hx, y - hy, z + hz}, {0, 0, -1}, {0, 1, 0}, 2 * hz, 2 * hy, {1, 0, 0}, r, tile, tv, c);
    if (faces & 2) face({x - hx, y - hy, z - hz}, {0, 0, 1}, {0, 1, 0}, 2 * hz, 2 * hy, {-1, 0, 0}, r, tile, tv, c);
    if (faces & 4) face({x - hx, y + hy, z + hz}, {1, 0, 0}, {0, 0, -1}, 2 * hx, 2 * hz, {0, 1, 0}, r, tile, tile, c);
    if (faces & 8) face({x - hx, y - hy, z - hz}, {1, 0, 0}, {0, 0, 1}, 2 * hx, 2 * hz, {0, -1, 0}, r, tile, tile, c);
    if (faces & 16) face({x - hx, y - hy, z + hz}, {1, 0, 0}, {0, 1, 0}, 2 * hx, 2 * hy, {0, 0, 1}, r, tile, tv, c);
    if (faces & 32) face({x + hx, y - hy, z - hz}, {-1, 0, 0}, {0, 1, 0}, 2 * hx, 2 * hy, {0, 0, -1}, r, tile, tv, c);
  }
  void cor(float x, float y, float z, float hx, float hy, float hz, Color c, int faces = 0x37) { box(x, y, z, hx, hy, hz, BRANCO, 0, c, faces); }
};
Color hex(unsigned h, unsigned char a = 255) { return Color{(unsigned char)(h >> 16), (unsigned char)(h >> 8), (unsigned char)h, a}; }
constexpr int TODAS = 0x3f;
} // namespace

bool DomOlivio::build(const DomPose &p, Physics &phys, const Shader &fog, const Font &fonte) {
  if (!p.ok) return false;
  pose = p;
  using namespace DomCfg;
  // ---- textura ----
  Image im = gerarAtlas(fonte);
  atlas = LoadTextureFromImage(im);
  UnloadImage(im);
  SetTextureFilter(atlas, TEXTURE_FILTER_BILINEAR);
  MeshData mFora, mDentro, mVidro;
  Obra o{pose};
  std::vector<float> col; // colisores: (lx, lz, hx, hz)
  auto colisor = [&](float lx, float lz, float hx, float hz) { col.insert(col.end(), {lx, lz, hx, hz}); };

  // ================= EXTERIOR =================
  o.M = &mFora;
  const float T = 0.3f, DOOR = 7, AW = 4;
  const Color branco = WHITE;
  o.cor(0, -0.75f, -D / 2, W / 2 + 0.2f, 0.75f, D / 2 + 0.2f, hex(0xa9a59c), 0x33); // embasamento (esconde o relevo nas bordas)
  o.box(0, 3.4f + (H - 3.4f) / 2, -T / 2, W / 2, (H - 3.4f) / 2, T / 2, FACHADA, 12, branco, TODAS, 6);  // frente, acima da vitrine
  o.box(-W / 2 + T / 2, H / 2, -D / 2, T / 2, H / 2, D / 2, FACHADA, 12, branco, TODAS, 6);              // laterais e fundo
  o.box(W / 2 - T / 2, H / 2, -D / 2, T / 2, H / 2, D / 2, FACHADA, 12, branco, TODAS, 6);
  o.box(0, H / 2, -D + T / 2, W / 2, H / 2, T / 2, FACHADA, 12, branco, TODAS, 6);
  o.box(-W / 2 + 6, 1.7f, -T / 2, 6, 1.7f, T / 2, FACHADA, 12, branco, TODAS, 6);                          // trecho cego atrás do jardim
  // platibanda, cantoneiras e teto branco
  const Color platib = hex(0xf2f2ee);
  o.cor(0, H + 0.1f, 0, W / 2 + 0.3f, 0.3f, 0.3f, platib, TODAS); o.cor(0, H + 0.1f, -D, W / 2 + 0.3f, 0.3f, 0.3f, platib, TODAS);
  o.cor(-W / 2, H + 0.1f, -D / 2, 0.3f, 0.3f, D / 2, platib, TODAS); o.cor(W / 2, H + 0.1f, -D / 2, 0.3f, 0.3f, D / 2, platib, TODAS);
  o.cor(0, H - 0.1f, -D / 2, W / 2, 0.1f, D / 2, hex(0xe9e9e4), 4);
  // marquise vermelha (frente + lateral esquerda) com colunas finas
  o.cor(6, 3.55f, AW / 2, (W - 12) / 2, 0.275f, AW / 2, VERMELHO, TODAS);
  o.cor(-W / 2 - AW / 2, 3.55f, -D * 0.4f, AW / 2, 0.275f, D * 0.4f, VERMELHO, TODAS);
  for (float x = -W / 2 + 14; x <= W / 2 - 2; x += 8) o.cor(x, 1.65f, AW - 0.3f, 0.09f, 1.65f, 0.09f, hex(0xdedede), 0x33);
  for (float z = -4; z >= -D * 0.8f; z -= 8) o.cor(-W / 2 - AW + 0.3f, 1.65f, z, 0.09f, 1.65f, 0.09f, hex(0xdedede), 0x33);
  // montantes da vitrine
  const float gx0 = -W / 2 + 12;
  for (float x = gx0; x <= W / 2; x += 2.5f) if (std::fabs(x) > DOOR / 2) o.cor(x, 1.65f, -0.05f, 0.035f, 1.65f, 0.05f, hex(0x2a2d31), 0x33);
  o.cor(6, 3.32f, -0.05f, (W - 12) / 2, 0.05f, 0.06f, hex(0x2a2d31), TODAS);
  // jardim vertical na quina (frente e lateral)
  o.box(-W / 2 + 5.2f, (H - 0.6f) / 2, 0.15f, 5, (H - 0.6f) / 2, 0.125f, FOLHA, 3, branco, TODAS);
  o.box(-W / 2 - 0.15f, (H - 0.6f) / 2, -3.6f, 0.125f, (H - 0.6f) / 2, 3.5f, FOLHA, 3, branco, TODAS);
  // letreiro nas duas fachadas
  o.face({-W / 2 + 15, 4.1f, 0.06f}, {1, 0, 0}, {0, 1, 0}, 14, 7, {0, 0, 1}, LOGO, 0, 0, branco);
  o.face({-W / 2 - 0.36f, 4.1f, -D * 0.45f + 7}, {0, 0, -1}, {0, 1, 0}, 14, 7, {-1, 0, 0}, LOGO, 0, 0, branco);
  // muro de pedra com sebe junto à calçada (com o caminho da entrada aberto)
  const float z0 = SET - 8.5f;
  const float segs[2][2] = {{-W / 2, -4}, {4, W / 2}};
  for (const auto &sg : segs) {
    const float a = sg[0], b = sg[1];
    o.box((a + b) / 2, 0.2f, z0, (b - a) / 2, 0.65f, 0.8f, PEDRA, 2, branco, TODAS);
    o.box((a + b) / 2, 1.45f, z0, (b - a) / 2, 0.55f, 0.65f, SEBE, 2, branco, TODAS);
    colisor((a + b) / 2, z0, (b - a) / 2, 0.8f);
  }
  // calçada interna (concreto) do muro até a fachada
  o.cor(0, 0.0f, (z0 - 0.8f) / 2, (W + 8) / 2, 0.1f, (z0 - 0.8f) / 2, hex(0xb8b4ab), 0x34);
  // estacionamentos laterais
  const float lots[2] = {-W / 2 - LOT / 2 - 4, W / 2 + LOT / 2};
  for (float lx : lots) {
    o.box(lx, -0.5f, -D / 2 + 3, LOT / 2, 0.58f, (D + 6) / 2, VAGA, 10, branco, 4);
    o.cor(lx, -0.5f, -D / 2 + 3, LOT / 2, 0.58f, (D + 6) / 2, hex(0x5a5b5e), 0x33);
  }
  // palmeiras: tronco sextavado + 9 folhas
  const float palmX[4] = {-W / 2 - 6, -W / 2 - LOT, W / 2 + 4, W / 2 + LOT - 2}, palmZ[3] = {2, -14, -30};
  int ip = 0;
  for (float px : palmX) for (float pz : palmZ) {
    const float giro = ip++ * 1.7f;
    for (int k = 0; k < 6; ++k) {
      const float a0 = k * PI / 3, a1 = (k + 1) * PI / 3;
      const Vector3 A0 = o.W(px + std::cos(a0) * 0.26f, 0, pz + std::sin(a0) * 0.26f), B0 = o.W(px + std::cos(a1) * 0.26f, 0, pz + std::sin(a1) * 0.26f);
      const Vector3 C0 = o.W(px + std::cos(a1) * 0.16f, 7, pz + std::sin(a1) * 0.16f), D0 = o.W(px + std::cos(a0) * 0.16f, 7, pz + std::sin(a0) * 0.16f);
      const Vector2 t{(BRANCO.x + 8) / A, (BRANCO.y + 8) / A};
      mFora.quadUV(A0, D0, C0, B0, t, t, t, t, hex(0x8a7a60));
    }
    for (int k = 0; k < 9; ++k) { // folha: plano inclinado saindo do topo, visível dos dois lados
      const float a = giro + k * 2 * PI / 9, ca = std::cos(a), sa = std::sin(a);
      const float r1 = 3.4f * std::sin(1.15f), y1 = 7 + 3.4f * std::cos(1.15f) - 1.2f;
      auto P = [&](float along, float side, float y) { return o.W(px + ca * along - sa * side, y, pz + sa * along + ca * side); };
      const Vector3 A0 = P(0, -0.4f, 7), B0 = P(0, 0.4f, 7), C0 = P(r1, 0.4f, y1), D0 = P(r1, -0.4f, y1);
      const Vector2 t{(BRANCO.x + 8) / A, (BRANCO.y + 8) / A};
      mFora.quadUV(A0, B0, C0, D0, t, t, t, t, hex(0x4f8a35)); mFora.quadUV(A0, D0, C0, B0, t, t, t, t, hex(0x4f8a35));
    }
  }
  // paredes como colisão (frente com o vão da porta)
  const float t2 = T / 2;
  colisor(-W / 2 + t2, -D / 2, t2, D / 2); colisor(W / 2 - t2, -D / 2, t2, D / 2); colisor(0, -D + t2, W / 2, t2);
  colisor((-W / 2 - DOOR / 2) / 2, -t2, (W / 2 - DOOR / 2) / 2, t2); colisor((W / 2 + DOOR / 2) / 2, -t2, (W / 2 - DOOR / 2) / 2, t2);

  // ================= INTERIOR =================
  o.M = &mDentro;
  const Color luz = hex(0xfff8ee);
  o.face({-W / 2 + 0.3f, 0.12f, -0.3f}, {1, 0, 0}, {0, 0, -1}, W - 0.6f, D - 0.6f, {0, 1, 0}, PISO, 4, 4, luz);   // piso
  o.face({-W / 2 + 0.3f, IH, -D + 0.3f}, {1, 0, 0}, {0, 0, 1}, W - 0.6f, D - 0.6f, {0, -1, 0}, TETO, 6, 6, branco); // teto com luminárias
  const Color parede = hex(0xefe9dc);
  o.cor(0, IH / 2, -D + 0.36f, W / 2 - 0.35f, IH / 2, 0.03f, parede, 16);
  o.cor(-W / 2 + 0.36f, IH / 2, -D / 2, 0.03f, IH / 2, D / 2 - 0.35f, parede, 1);
  o.cor(W / 2 - 0.36f, IH / 2, -D / 2, 0.03f, IH / 2, D / 2 - 0.35f, parede, 2);
  o.cor(0, 3.4f + (IH - 3.4f) / 2, -0.36f, W / 2 - 0.35f, (IH - 3.4f) / 2, 0.03f, parede, 32);
  // gôndolas com produtos (uma faixa de embalagens por prateleira)
  const float gz0 = -16, gz1 = -40, GL = gz0 - gz1, gzc = (gz0 + gz1) / 2;
  for (float x = -18; x <= 30; x += 4.2f) {
    o.cor(x, 0.98f, gzc, 0.11f, 0.98f, GL / 2, hex(0xf4f4f2), TODAS);
    for (int side = -1; side <= 1; side += 2)
      for (int lv = 0; lv < 4; ++lv) {
        o.cor(x + side * 0.36f, 0.08f + lv * 0.45f, gzc, 0.25f, 0.02f, GL / 2, hex(0xf4f4f2), TODAS);
        const int sd = (((int(std::lround(x * 3)) + lv + (side > 0 ? 1 : 0)) % 3) + 3) % 3;
        o.box(x + side * 0.38f, 0.27f + lv * 0.45f, gzc, 0.17f, 0.18f, GL / 2 - 0.1f, PRAT[sd], 3.2f, branco, side > 0 ? 1 : 2, 0.36f);
      }
    colisor(x, gzc, 0.6f, GL / 2);
  }
  // padaria, açougue e geladeiras de bebidas
  o.cor(-26, 0.55f, -44, 8, 0.55f, 0.6f, hex(0xf4f4f2)); o.cor(14, 0.55f, -46, 8, 0.55f, 0.6f, hex(0xf4f4f2));
  colisor(-26, -44, 8, 0.6f); colisor(14, -46, 8, 0.6f);
  o.cor(19, 1.2f, -D + 1.1f, 15, 1.2f, 0.45f, hex(0x9cc8e6));
  for (float x = 4.5f; x < 34; x += 2.5f) o.cor(x, 1.2f, -D + 1.54f, 0.04f, 1.2f, 0.02f, hex(0x5c6b78), 16);
  colisor(19, -D + 1.1f, 15, 0.45f);
  // hortifruti: bancas com frutas e verduras
  unsigned s = 777;
  const Color fruta[5] = {hex(0xe23b2b), hex(0xffb020), hex(0x5aa02c), hex(0xf6e04d), hex(0x8c3a6b)};
  for (float x = -34; x <= -22; x += 4)
    for (float z : {-10.f, -16.f}) {
      o.cor(x, 0.45f, z, 1.6f, 0.45f, 1.1f, hex(0x8a6440));
      colisor(x, z, 1.6f, 1.1f);
      for (int i = 0; i < 40; ++i) o.cor(x + (rf(s) - 0.5f) * 2.8f, 0.98f + rf(s) * 0.1f, z + (rf(s) - 0.5f) * 1.8f, 0.09f, 0.08f, 0.09f, fruta[i % 5], 0x3f);
    }
  // 6 caixas perto da entrada, à direita
  for (int i = 0; i < 6; ++i) {
    const float x = 8 + i * 4.2f, z = -7;
    o.cor(x, 0.48f, z, 0.45f, 0.48f, 1.7f, hex(0x3a3d42));
    o.cor(x, 1.12f, z - 1.1f, 0.25f, 0.18f, 0.2f, hex(0x22252a));
    o.cor(x + 0.3f, 1.5f, z - 1.4f, 0.03f, 0.5f, 0.03f, hex(0x22252a));
    o.cor(x + 0.5f, 0.98f, -6.4f, 0.3f, 0.02f, 1.1f, hex(0x111111), 4); // esteira
    colisor(x, z, 0.45f, 1.7f);
  }
  // placas penduradas das seções (dos dois lados)
  auto pendurar = [&](int k, float x, float z, float w) {
    o.face({x - w / 2, IH - 1.6f - w / 8, z}, {1, 0, 0}, {0, 1, 0}, w, w / 4, {0, 0, 1}, placa(k), 0, 0, branco);
    o.face({x + w / 2, IH - 1.6f - w / 8, z}, {-1, 0, 0}, {0, 1, 0}, w, w / 4, {0, 0, -1}, placa(k), 0, 0, branco);
  };
  pendurar(0, -28, -13, 7); pendurar(1, -26, -41, 6); pendurar(2, 14, -43, 6); pendurar(3, 19, -D + 3, 6); pendurar(4, 6, -28, 7); pendurar(5, 18, -3.5f, 6);

  // ================= VIDRO (transparente, desenhado por último) =================
  o.M = &mVidro;
  mVidro.alpha = 140;
  const Color vidroCor = hex(0x4a6070);
  const float left = (0 - DOOR / 2) - gx0, right = W / 2 - DOOR / 2;
  o.face({gx0, 0, -0.05f}, {1, 0, 0}, {0, 1, 0}, left, 3.3f, {0, 0, 1}, BRANCO, 0, 0, vidroCor);
  o.face({DOOR / 2, 0, -0.05f}, {1, 0, 0}, {0, 1, 0}, right, 3.3f, {0, 0, 1}, BRANCO, 0, 0, vidroCor);
  o.face({gx0 + left, 0, -0.07f}, {-1, 0, 0}, {0, 1, 0}, left, 3.3f, {0, 0, -1}, BRANCO, 0, 0, vidroCor);
  o.face({W / 2, 0, -0.07f}, {-1, 0, 0}, {0, 1, 0}, right, 3.3f, {0, 0, -1}, BRANCO, 0, 0, vidroCor);

  auto mk = [&](const MeshData &d) { Model m{}; if (!d.verts()) return m; m = LoadModelFromMesh(d.upload()); m.materials[0].shader = fog; m.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = atlas; return m; };
  fora = mk(mFora); dentro = mk(mDentro); vidro = mk(mVidro);

  // ---- colisão: caixas giradas com o prédio ----
  for (std::size_t i = 0; i < col.size(); i += 4) {
    float wx, wz; pose.mundo(col[i], col[i + 1], wx, wz);
    corpos.push_back(phys.addStaticBox(JPH::Vec3(col[i + 2], 2.5f, col[i + 3]), JPH::RVec3(wx, pose.y + 1.5f, wz), pose.h));
  }
  TraceLog(LOG_INFO, "ATJ: Dom Olivio em (%.0f, %.0f), giro %.2f: %d + %d + %d triangulos, %d colisores", pose.x, pose.z, pose.h,
           fora.meshCount ? fora.meshes[0].triangleCount : 0, dentro.meshCount ? dentro.meshes[0].triangleCount : 0, vidro.meshCount ? vidro.meshes[0].triangleCount : 0, int(corpos.size()));
  return fora.meshCount > 0;
}

void DomOlivio::unload(Physics &phys) {
  auto &bi = phys.bodies();
  for (JPH::BodyID id : corpos) { bi.RemoveBody(id); bi.DestroyBody(id); }
  corpos.clear();
  for (Model *m : {&fora, &dentro, &vidro}) if (m->meshCount) { m->materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = rlGetTextureIdDefault(); UnloadModel(*m); *m = Model{}; }
  if (atlas.id) UnloadTexture(atlas);
  atlas = Texture2D{};
  pose.ok = false;
}

void DomOlivio::draw(Vector3 cam) const {
  if (!pronto()) return;
  const float d = std::hypot(cam.x - pose.x, cam.z - pose.z);
  if (d > 900.f) return;
  DrawModel(fora, {0, 0, 0}, 1.f, WHITE);
  if (d < 160.f && dentro.meshCount) DrawModel(dentro, {0, 0, 0}, 1.f, WHITE);
}

void DomOlivio::drawVidro(Vector3 cam) const {
  if (!pronto() || std::hypot(cam.x - pose.x, cam.z - pose.z) > 900.f) return;
  if (vidro.meshCount) { // transparente, por último e sem gravar profundidade
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    DrawModel(vidro, {0, 0, 0}, 1.f, WHITE);
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
  }
}

void DomOlivio::drawCasters(const Shader &depth) const {
  if (!pronto()) return;
  Model m = fora; // cópia rasa: só troca o shader neste desenho
  Material mat = m.materials[0];
  mat.shader = depth;
  DrawMesh(m.meshes[0], mat, m.transform);
}
