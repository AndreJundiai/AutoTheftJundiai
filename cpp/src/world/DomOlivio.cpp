#include "world/DomOlivio.hpp"
#include "map/ChunkBuilder.hpp"
#include "physics/Physics.hpp"
#include "render/MeshData.hpp"
#include "map/Cenario.hpp"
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
// painéis, folhas, pedra e pisos são do shader (Mat::PAINEL...): aqui só o que tem desenho próprio
constexpr Reg LOGO{0, 0, 1024, 512}, BRANCO{960, 960, 32, 32};
constexpr Reg PRAT[3] = {{0, 512, 512, 128}, {0, 640, 512, 128}, {0, 768, 512, 128}};
inline Reg placa(int k) { return Reg{768, 512 + 64.f * k, 256, 64}; }
const char *PLACAS[6] = {"HORTIFRUTI", "PADARIA", "AÇOUGUE", "BEBIDAS", "MERCEARIA", "CAIXAS"};
const Color COR_PLACA[6] = {{46, 139, 87, 255}, {211, 32, 42, 255}, {211, 32, 42, 255}, {43, 63, 143, 255}, {43, 63, 143, 255}, {211, 32, 42, 255}};
const Color VERMELHO{211, 32, 42, 255}, AZUL{43, 63, 143, 255};

unsigned rnd(unsigned &s) { s = s * 1664525u + 1013904223u; return s >> 8; }
float rf(unsigned &s) { return float(rnd(s) & 0xffff) / 65535.f; }

void rect(Image &im, float x, float y, float w, float h, Color c) { ImageDrawRectangle(&im, int(x), int(y), int(w), int(h), c); }
void texto(Image &im, const Font &f, const char *t, float x, float y, float tam, Color c, bool centro = false, float larg = 0) {
  if (centro) x += (larg - MeasureTextEx(f, t, tam, 0).x) * 0.5f;
  ImageDrawTextEx(&im, f, t, Vector2{x, y}, tam, 0, c);
}

Image gerarAtlas(const Font &f) {
  Image im = GenImageColor(A, A, BLANK);
  // letreiro: selo vermelho "EMPÓRIO", "DOM" azul grande e "olivio" embaixo (fundo transparente, já na cor: a borda não escurece)
  rect(im, LOGO.x, LOGO.y, LOGO.w, LOGO.h, Color{43, 63, 143, 0});
  rect(im, LOGO.x + 120, LOGO.y + 30, 300, 80, VERMELHO);
  texto(im, f, "EMPÓRIO", LOGO.x + 132, LOGO.y + 34, 68, WHITE, true, 276);
  texto(im, f, "DOM", LOGO.x + 90, LOGO.y + 108, 300, AZUL);
  texto(im, f, "olivio", LOGO.x + 360, LOGO.y + 380, 116, AZUL);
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
  // placas das seções
  for (int k = 0; k < 6; ++k) {
    const Reg r = placa(k);
    rect(im, r.x, r.y, r.w, r.h, COR_PLACA[k]);
    texto(im, f, PLACAS[k], r.x, r.y + 12, 38, WHITE, true, r.w);
  }
  rect(im, BRANCO.x - 16, BRANCO.y - 16, 64, 64, WHITE);
  return im;
}

// ============================================================================ geometria (em coordenadas locais do Dom)
struct Obra {
  const DomPose &p;
  MeshData *M = nullptr;
  Vector3 W(float lx, float ly, float lz) const { float x, z; p.mundo(lx, lz, x, z); return Vector3{x, p.y + ly, z}; }
  /** Material do shader (uv em metros) nas próximas faces de `liso`; volta para a textura no fim. */
  void liso(float mat, float x, float y, float z, float hx, float hy, float hz, Color c, int faces = 0x37, float param = 0) {
    M->mat = mat; M->param = param; metros = true; box(x, y, z, hx, hy, hz, BRANCO, 0, c, faces); metros = false; M->mat = Mat::LISO; M->param = -1;
  }
  bool metros = false;
  /** Parede de folhas: malha de nu × nv com calombos para fora; as bordas ficam no lugar. Canto o, eixos u e v, normal n (unitários, locais). */
  void folhas(Vector3 o, Vector3 u, Vector3 v, float U, float V, Vector3 n, float fundo, Color c, unsigned semente, bool bordaSolta = false) {
    const int nu = std::max(2, int(U / 0.45f)), nv = std::max(2, int(V / 0.45f)); unsigned s = semente;
    std::vector<float> h(std::size_t((nu + 1) * (nv + 1)));
    for (int j = 0; j <= nv; ++j) for (int i = 0; i <= nu; ++i) h[std::size_t(j * (nu + 1) + i)] = !bordaSolta && (i == 0 || j == 0 || i == nu || j == nv) ? 0.f : fundo * rf(s);
    auto H = [&](int i, int j) { return h[std::size_t(std::clamp(j, 0, nv) * (nu + 1) + std::clamp(i, 0, nu))]; };
    const float du = U / nu, dv = V / nv;
    M->mat = Mat::VERDE; M->param = 0;
    for (int j = 0; j < nv; ++j) for (int i = 0; i < nu; ++i) {
      Vector3 P[4], N[4]; Vector2 T[4];
      const int I[4] = {i, i + 1, i + 1, i}, J[4] = {j, j, j + 1, j + 1};
      for (int k = 0; k < 4; ++k) {
        const float a = I[k] * du, b = J[k] * dv, q = H(I[k], J[k]), gu = (H(I[k] + 1, J[k]) - H(I[k] - 1, J[k])) / (2 * du), gv = (H(I[k], J[k] + 1) - H(I[k], J[k] - 1)) / (2 * dv);
        P[k] = W(o.x + u.x * a + v.x * b + n.x * q, o.y + u.y * a + v.y * b + n.y * q, o.z + u.z * a + v.z * b + n.z * q);
        const float nx = n.x - u.x * gu - v.x * gv, ny = n.y - u.y * gu - v.y * gv, nz = n.z - u.z * gu - v.z * gv, l = 1.f / std::sqrt(nx * nx + ny * ny + nz * nz);
        N[k] = Vector3{(nx * p.c + nz * p.s) * l, ny * l, (-nx * p.s + nz * p.c) * l}; T[k] = {o.x + o.z + a, o.y + b};
      }
      const float cx = u.y * v.z - u.z * v.y, cy = u.z * v.x - u.x * v.z, cz = u.x * v.y - u.y * v.x; const bool vira = cx * n.x + cy * n.y + cz * n.z < 0;
      static const int A1[6] = {0, 1, 2, 0, 2, 3}, B1[6] = {0, 2, 1, 0, 3, 2};
      for (int k = 0; k < 6; ++k) { const int q = vira ? B1[k] : A1[k]; M->vert(P[q], N[q], T[q], c); }
    }
    M->mat = Mat::LISO; M->param = -1;
  }
  /** Letreiro com espessura: camadas recortadas pela textura, da parede para fora; as de trás escuras fazem a lateral das letras. */
  void letreiro(Vector3 o, Vector3 u, float U, float V, Vector3 n, Reg r) {
    constexpr int CAM = 6;
    for (int k = 0; k < CAM; ++k) {
      const float d = 0.02f + 0.02f * float(k); M->param = k == CAM - 1 ? -2.f : -1.f;
      face({o.x + n.x * d, o.y, o.z + n.z * d}, u, {0, 1, 0}, U, V, n, r, 0, 0, k == CAM - 1 ? WHITE : Color{178, 178, 186, 255});
    }
    M->param = -1;
  }
  // retângulo: canto o, eixos u (U m) e v (V m), normal para fora n (tudo local); a textura repete a cada tu × tv metros
  // (0 = estica a região uma vez). Cada célula repetida vira um quad (a atlas não repete sozinha).
  void face(Vector3 o, Vector3 u, Vector3 v, float U, float V, Vector3 n, Reg r, float tu, float tv, Color c) {
    const Vector3 cr{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
    const bool vira = cr.x * n.x + cr.y * n.y + cr.z * n.z < 0;
    if (metros) { // material do shader: uma face só, uv em metros a partir do chão
      const float b0 = std::fabs(v.y) > 0.5f ? o.y : 0.f;
      auto Q = [&](float a, float b) { return W(o.x + u.x * a + v.x * b, o.y + u.y * a + v.y * b, o.z + u.z * a + v.z * b); };
      const Vector3 A0 = Q(0, 0), B0 = Q(U, 0), C0 = Q(U, V), D0 = Q(0, V); const Vector2 tA{0, b0}, tB{U, b0}, tC{U, b0 + V}, tD{0, b0 + V};
      if (!vira) M->quadUV(A0, B0, C0, D0, tA, tB, tC, tD, c); else M->quadUV(A0, D0, C0, B0, tA, tD, tC, tB, c);
      return;
    }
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
  GenTextureMipmaps(&atlas); SetTextureFilter(atlas, TEXTURE_FILTER_TRILINEAR); // sem mipmap, letreiro e embalagens cintilavam de longe
  MeshData mFora, mDentro, mVidro;
  for (MeshData *m : {&mFora, &mDentro, &mVidro}) m->param = -1;
  Obra o{pose};
  std::vector<float> col; // colisores: (lx, lz, hx, hz)
  auto colisor = [&](float lx, float lz, float hx, float hz) { col.insert(col.end(), {lx, lz, hx, hz}); };

  // ================= EXTERIOR =================
  o.M = &mFora;
  const float T = 0.3f, DOOR = 7, AW = 4;
  const Color branco = WHITE, painel = hex(0xdad7d0);
  o.cor(0, -0.75f, -D / 2, W / 2 + 0.2f, 0.75f, D / 2 + 0.2f, hex(0xa9a59c), 0x33); // embasamento (esconde o relevo nas bordas)
  o.liso(Mat::PAINEL, 0, 3.4f + (H - 3.4f) / 2, -T / 2, W / 2, (H - 3.4f) / 2, T / 2, painel, TODAS);  // frente, acima da vitrine
  o.liso(Mat::PAINEL, -W / 2 + T / 2, H / 2, -D / 2, T / 2, H / 2, D / 2, painel, TODAS);              // laterais e fundo
  o.liso(Mat::PAINEL, W / 2 - T / 2, H / 2, -D / 2, T / 2, H / 2, D / 2, painel, TODAS);
  o.liso(Mat::PAINEL, 0, H / 2, -D + T / 2, W / 2, H / 2, T / 2, painel, TODAS);
  o.liso(Mat::PAINEL, -W / 2 + 6, 1.7f, -T / 2, 6, 1.7f, T / 2, painel, TODAS);                          // trecho cego atrás do jardim
  // platibanda, cantoneiras e teto branco
  const Color platib = hex(0xf2f2ee);
  o.cor(0, H + 0.1f, 0, W / 2 + 0.3f, 0.3f, 0.3f, platib, TODAS); o.cor(0, H + 0.1f, -D, W / 2 + 0.3f, 0.3f, 0.3f, platib, TODAS);
  o.cor(-W / 2, H + 0.1f, -D / 2, 0.3f, 0.3f, D / 2, platib, TODAS); o.cor(W / 2, H + 0.1f, -D / 2, 0.3f, 0.3f, D / 2, platib, TODAS);
  o.cor(0, H - 0.1f, -D / 2, W / 2, 0.1f, D / 2, hex(0xe9e9e4), 4);
  // marquise de chapa vermelha (frente + lateral esquerda): pintura que reflete, friso branco, forro claro com luminárias e colunas finas
  o.liso(Mat::LATARIA, 6, 3.58f, AW / 2, (W - 12) / 2, 0.275f, AW / 2, VERMELHO, 0x17);
  o.liso(Mat::LATARIA, -W / 2 - AW / 2, 3.58f, -D * 0.4f, AW / 2, 0.275f, D * 0.4f, VERMELHO, 0x37);
  o.cor(6, 3.29f, AW / 2, (W - 12) / 2 - 0.04f, 0.03f, AW / 2 - 0.04f, hex(0xcfccc4), TODAS);
  o.cor(-W / 2 - AW / 2, 3.29f, -D * 0.4f, AW / 2 - 0.04f, 0.03f, D * 0.4f - 0.04f, hex(0xcfccc4), TODAS);
  o.cor(6, 3.87f, AW - 0.03f, (W - 12) / 2 + 0.03f, 0.03f, 0.06f, hex(0xf2f2ee), TODAS);
  o.cor(-W / 2 - AW + 0.03f, 3.87f, -D * 0.4f, 0.06f, 0.03f, D * 0.4f + 0.03f, hex(0xf2f2ee), TODAS);
  for (float x = -W / 2 + 14; x <= W / 2 - 2; x += 8) {
    o.cor(x, 1.65f, AW - 0.3f, 0.07f, 1.65f, 0.07f, hex(0xdedede), 0x33); o.cor(x, 0.12f, AW - 0.3f, 0.16f, 0.03f, 0.16f, hex(0x8d8f92), 0x37);
    o.liso(Mat::POSTE_LUZ, x + 4, 3.25f, 1.9f, 0.55f, 0.012f, 0.12f, hex(0xf6f2e6), TODAS);
  }
  for (float z = -4; z >= -D * 0.8f; z -= 8) { o.cor(-W / 2 - AW + 0.3f, 1.65f, z, 0.07f, 1.65f, 0.07f, hex(0xdedede), 0x33); o.liso(Mat::POSTE_LUZ, -W / 2 - 1.9f, 3.25f, z - 3.f, 0.12f, 0.012f, 0.55f, hex(0xf6f2e6), TODAS); }
  // montantes da vitrine
  const float gx0 = -W / 2 + 12;
  for (float x = gx0; x <= W / 2; x += 2.5f) if (std::fabs(x) > DOOR / 2) o.cor(x, 1.65f, -0.05f, 0.035f, 1.65f, 0.05f, hex(0x2a2d31), 0x33);
  o.cor(6, 3.32f, -0.05f, (W - 12) / 2, 0.05f, 0.06f, hex(0x2a2d31), TODAS);
  o.cor(gx0 / 2 - DOOR / 4, 0.12f, -0.05f, (-DOOR / 2 - gx0) / 2, 0.12f, 0.07f, hex(0x2a2d31), 0x37); o.cor(W / 4 + DOOR / 4, 0.12f, -0.05f, (W / 2 - DOOR / 2) / 2, 0.12f, 0.07f, hex(0x2a2d31), 0x37); // rodapé do caixilho
  for (float x : {-DOOR / 2, DOOR / 2}) o.cor(x, 1.6f, 0.f, 0.1f, 1.6f, 0.22f, hex(0x9a9da1), TODAS); // pórtico da entrada e o trilho da porta automática
  o.cor(0, 3.05f, 0.f, DOOR / 2, 0.2f, 0.22f, hex(0x9a9da1), TODAS);
  // jardim vertical na quina (frente e lateral)
  const Color folha = hex(0xffffff), folhaSebe = hex(0xc4d8b8);
  o.folhas({-W / 2 + 0.2f, 0, 0.05f}, {1, 0, 0}, {0, 1, 0}, 10, H - 0.6f, {0, 0, 1}, 0.42f, folha, 11);
  o.folhas({-W / 2 - 0.05f, 0, -7.1f}, {0, 0, 1}, {0, 1, 0}, 7, H - 0.6f, {-1, 0, 0}, 0.42f, folha, 23);
  // letreiro nas duas fachadas (na lateral, o eixo do texto corre para a rua: ao contrário ele saía espelhado)
  o.letreiro({-W / 2 + 15, 4.3f, 0.f}, {1, 0, 0}, 14, 7, {0, 0, 1}, LOGO);
  o.letreiro({-W / 2, 4.3f, -D * 0.45f - 7}, {0, 0, 1}, 14, 7, {-1, 0, 0}, LOGO);
  // muro de pedra com sebe junto à calçada (com o caminho da entrada aberto)
  const float z0 = SET - 8.5f;
  const float segs[2][2] = {{-W / 2, -4}, {4, W / 2}};
  for (const auto &sg : segs) {
    const float a = sg[0], b = sg[1];
    o.liso(Mat::PEDRA, (a + b) / 2, 0.2f, z0, (b - a) / 2, 0.65f, 0.8f, branco, TODAS); o.cor((a + b) / 2, 0.88f, z0, (b - a) / 2 + 0.04f, 0.035f, 0.85f, hex(0xa39c90), TODAS); // pingadeira
    const float L = b - a, y0 = 0.9f, y1 = 1.85f, hz = 0.55f; // sebe podada com calombos: frente, fundo, topo e pontas
    o.folhas({a, y0, z0 + hz}, {1, 0, 0}, {0, 1, 0}, L, y1 - y0, {0, 0, 1}, 0.16f, folhaSebe, 31); o.folhas({a, y0, z0 - hz}, {1, 0, 0}, {0, 1, 0}, L, y1 - y0, {0, 0, -1}, 0.16f, folhaSebe, 37);
    o.folhas({a, y1, z0 - hz}, {1, 0, 0}, {0, 0, 1}, L, 2 * hz, {0, 1, 0}, 0.18f, folhaSebe, 41);
    o.folhas({a, y0, z0 - hz}, {0, 0, 1}, {0, 1, 0}, 2 * hz, y1 - y0, {-1, 0, 0}, 0.1f, folhaSebe, 43); o.folhas({b, y0, z0 - hz}, {0, 0, 1}, {0, 1, 0}, 2 * hz, y1 - y0, {1, 0, 0}, 0.1f, folhaSebe, 47);
    colisor((a + b) / 2, z0, (b - a) / 2, 0.8f);
  }
  // calçada interna (concreto) do muro até a fachada
  o.liso(Mat::CALCADA, 0, 0.0f, (z0 - 0.8f) / 2, (W + 8) / 2, 0.1f, (z0 - 0.8f) / 2, branco, 0x34);
  o.cor(0, 0.06f, -0.16f, DOOR / 2, 0.062f, 0.2f, hex(0x8d8f92), 4); // soleira
  o.cor(0, 0.108f, 1.3f, 2.6f, 0.01f, 0.9f, hex(0x34363a), 4); // capacho
  // vasos ao lado da porta, bancos e a fila de carrinhos, encostados na vitrine
  for (float x : {-5.2f, 5.2f}) {
    o.cor(x, 0.42f, 0.95f, 0.42f, 0.32f, 0.42f, hex(0x6d6e70), TODAS); colisor(x, 0.95f, 0.42f, 0.42f);
    o.folhas({x - 0.4f, 0.72f, 1.3f}, {1, 0, 0}, {0, 1, 0}, 0.8f, 0.9f, {0, 0, 1}, 0.2f, folha, 53); o.folhas({x - 0.4f, 0.72f, 0.6f}, {1, 0, 0}, {0, 1, 0}, 0.8f, 0.9f, {0, 0, -1}, 0.2f, folha, 59);
    o.folhas({x - 0.35f, 0.72f, 0.55f}, {0, 0, 1}, {0, 1, 0}, 0.8f, 0.9f, {-1, 0, 0}, 0.2f, folha, 61); o.folhas({x + 0.35f, 0.72f, 0.55f}, {0, 0, 1}, {0, 1, 0}, 0.8f, 0.9f, {1, 0, 0}, 0.2f, folha, 67);
    o.folhas({x - 0.4f, 1.6f, 0.55f}, {1, 0, 0}, {0, 0, 1}, 0.8f, 0.8f, {0, 1, 0}, 0.25f, folha, 71);
  }
  for (float x : {-13.f, -20.f}) { // banco de ripas
    for (int k = 0; k < 4; ++k) o.cor(x, 0.52f, 0.75f + 0.13f * float(k), 0.9f, 0.025f, 0.05f, hex(0x8a5a34), TODAS);
    for (float d : {-0.7f, 0.7f}) o.cor(x + d, 0.3f, 0.95f, 0.04f, 0.2f, 0.22f, hex(0x3a3d42), TODAS);
    colisor(x, 0.95f, 0.9f, 0.25f);
  }
  { const Color aro = hex(0xb9bec4); // carrinhos encaixados um no outro: grade de arame, alça vermelha e rodas
    for (int k = 0; k < 9; ++k) {
      const float x = 11.f + 0.32f * float(k), z = 1.15f, y = 0.1f;
      for (float zz : {z - 0.28f, z + 0.28f}) {
        for (float yy : {0.52f, 0.68f, 0.84f, 1.0f}) o.cor(x, y + yy, zz, 0.42f, 0.008f, 0.008f, aro, TODAS);
        for (int i = 0; i < 6; ++i) o.cor(x - 0.4f + 0.16f * float(i), y + 0.76f, zz, 0.006f, 0.24f, 0.006f, aro, 0x33);
        o.cor(x, y + 0.2f, zz, 0.4f, 0.014f, 0.014f, aro, TODAS); o.cor(x - 0.36f, y + 0.35f, zz, 0.014f, 0.16f, 0.014f, aro, 0x33);
        for (float d : {-0.36f, 0.36f}) o.cor(x + d, y + 0.07f, zz, 0.06f, 0.06f, 0.018f, hex(0x222427), TODAS);
      }
      o.cor(x, y + 0.52f, z, 0.4f, 0.006f, 0.27f, hex(0x9aa0a6), TODAS); o.cor(x - 0.46f, y + 1.02f, z, 0.022f, 0.022f, 0.3f, VERMELHO, TODAS);
    }
    colisor(12.3f, 1.15f, 1.75f, 0.32f); }
  // estacionamentos laterais
  const float lots[2] = {-W / 2 - LOT / 2 - 4, W / 2 + LOT / 2};
  for (float lx : lots) {
    o.liso(Mat::ASFALTO, lx, -0.5f, -D / 2 + 3, LOT / 2, 0.58f, (D + 6) / 2, branco, 4);
    for (float zf : {0.f, -21.f}) // duas fileiras de vagas de 2,5 × 5 m, costas com costas, com corredor de 6 m
      for (int k = 0; k <= 12; ++k) { const float x = lx - LOT / 2 + 0.06f + 2.49f * float(k); o.cor(x, 0.09f, zf - 5.f, 0.05f, 0.012f, 5.f, hex(0xdcdcd6), 4); if (k == 0) o.cor(lx, 0.09f, zf - 5.f, LOT / 2, 0.012f, 0.05f, hex(0xdcdcd6), 4); }
    o.cor(lx, -0.5f, -D / 2 + 3, LOT / 2, 0.58f, (D + 6) / 2, hex(0x5a5b5e), 0x33);
  }
  // palmeiras: as mesmas do resto da cidade (map/Cenario), só na versão detalhada
  const float palmX[4] = {-W / 2 - 6, -W / 2 - LOT, W / 2 + 4, W / 2 + LOT - 2}, palmZ[3] = {2, -14, -30};
  { const std::size_t v0 = mFora.uv.size() / 2; const float mat0 = mFora.mat, param0 = mFora.param;
    MeshData descarte; int ip = 0;
    for (float px : palmX) for (float pz : palmZ) { const Vector3 q = o.W(px, 0, pz); Cenario::palmeira({mFora, descarte}, q.x, q.y, q.z, 1.1f, 0.12f + 0.035f * float(ip++)); }
    for (std::size_t v = v0; v < mFora.uv.size() / 2; ++v) { mFora.uv[v * 2] = (BRANCO.x + 16) / A; mFora.uv[v * 2 + 1] = (BRANCO.y + 16) / A; } // esta malha usa o atlas: aponta para o branco
    mFora.mat = mat0; mFora.param = param0; }
  // paredes como colisão (frente com o vão da porta)
  const float t2 = T / 2;
  colisor(-W / 2 + t2, -D / 2, t2, D / 2); colisor(W / 2 - t2, -D / 2, t2, D / 2); colisor(0, -D + t2, W / 2, t2);
  colisor((-W / 2 - DOOR / 2) / 2, -t2, (W / 2 - DOOR / 2) / 2, t2); colisor((W / 2 + DOOR / 2) / 2, -t2, (W / 2 - DOOR / 2) / 2, t2);

  // ================= INTERIOR =================
  o.M = &mDentro; mDentro.mat = Mat::INTERIOR; mDentro.param = 1; // luz das lâmpadas, com a textura das embalagens e placas
  const Color luz = hex(0xfff8ee);
  o.metros = true; // porcelanato que espelha o teto; o teto escuro com linhas de luz a cada 4 × 7 m (as mesmas contas do shader)
  mDentro.mat = Mat::POLIDO; mDentro.param = IH - 0.12f;
  o.face({-W / 2 + 0.3f, 0.12f, -0.3f}, {1, 0, 0}, {0, 0, -1}, W - 0.6f, D - 0.6f, {0, 1, 0}, BRANCO, 0, 0, hex(0xe6e0d4));
  o.metros = false; mDentro.mat = Mat::INTERIOR; mDentro.param = 1;
  o.face({-W / 2 + 0.3f, IH, -D + 0.3f}, {1, 0, 0}, {0, 0, 1}, W - 0.6f, D - 0.6f, {0, -1, 0}, BRANCO, 0, 0, hex(0x55585d));
  for (float x = -W / 2 + 2.3f; x < W / 2 - 1; x += 4) for (float z = -3.8f; z > -D + 3; z -= 7) { mDentro.mat = Mat::LUZ_INTERIOR; o.cor(x, IH - 0.05f, z, 0.16f, 0.04f, 2.8f, luz, TODAS); mDentro.mat = Mat::INTERIOR; }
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
  mVidro.mat = Mat::VITRINE; o.metros = true;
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
