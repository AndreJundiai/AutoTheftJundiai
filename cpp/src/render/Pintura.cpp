#include "render/Pintura.hpp"
#include "raymath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <nlohmann/json.hpp>

namespace {
enum Parte { NADA, CAMISA, CALCA, TENIS, CABELO, BARBA, BRACO_D, BRACO_E, PARTES };
constexpr float ALTO = 1.85f, BRACO = 0.28f, VOLTA = 0.27f; // m: o que G=1 vale no corpo · comprimento e volta do antebraço
constexpr Vector3 PELE{0.74f, 0.48f, 0.39f};
Vector3 vec(Color c) { return {float(c.r) / 255.f, float(c.g) / 255.f, float(c.b) / 255.f}; }
float suave(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
float faixa(float x, float a, float b, float m) { return suave(a - m, a + m, x) * (1.f - suave(b - m, b + m, x)); }
float disco(float x, float y, float r) { return 1.f - suave(r - 0.0012f, r + 0.0012f, std::hypot(x, y)); }

/** Tinta (0..1) da tatuagem a `s` m do cotovelo e `c` m em volta do antebraço. */
float desenho(int padrao, float s, float c) {
  const float a = c / VOLTA * 2.f * PI;
  if (padrao == Estilo::FAIXAS) return std::max({faixa(s, 0.055f, 0.075f, 0.0012f), faixa(s, 0.085f, 0.090f, 0.001f), faixa(s, 0.180f, 0.186f, 0.001f)});
  if (padrao == Estilo::TRIBAL) { // duas ondas pontudas que se cruzam, entre dois traços
    const float o = std::fabs(std::fmod(a * 3.f / (2.f * PI) + 6.f, 1.f) * 2.f - 1.f), p = std::fabs(std::fmod(a * 3.f / (2.f * PI) + 6.5f, 1.f) * 2.f - 1.f);
    const float f1 = faixa(s, 0.050f + 0.055f * o * o, 0.072f + 0.060f * o, 0.0012f), f2 = faixa(s, 0.120f + 0.050f * p * p, 0.138f + 0.052f * p, 0.0012f);
    return std::max({f1, f2, faixa(s, 0.036f, 0.041f, 0.001f), faixa(s, 0.202f, 0.207f, 0.001f)});
  }
  if (padrao != Estilo::UVA || s < 0.03f || s > 0.23f) return 0;
  // ramo que sobe dando uma volta, com cachos e folhas dos dois lados
  const auto volta = [](float d) { d = std::fmod(d + VOLTA * 4.5f, VOLTA); return d - VOLTA * 0.5f; };
  const float eixo = 0.05f + (s - 0.03f) * 0.75f + 0.012f * std::sin(s * 60.f), d = volta(c - eixo); float t = faixa(d, -0.0018f, 0.0018f, 0.0008f);
  for (int k = 0; k < 4; ++k) {
    const float s0 = 0.055f + float(k) * 0.047f, lado = k % 2 ? 1.f : -1.f, c0 = 0.05f + (s0 - 0.03f) * 0.75f + lado * 0.022f, x = s - s0, y = volta(c - c0);
    for (int f = 0; f < 4; ++f) for (int g = 0; g <= f; ++g) { const float gx = x - (0.012f - float(f) * 0.0082f) , gy = y - (float(g) - float(f) * 0.5f) * 0.0090f, r = std::hypot(gx, gy); t = std::max(t, faixa(r, 0.0030f, 0.0046f, 0.0006f)); if (gx < 0 && r < 0.003f) t = std::max(t, 0.55f); } // cacho
    const float fx = x - 0.022f, fy = y + lado * 0.050f, r = std::hypot(fx, fy), an = std::atan2(fy, fx), borda = 0.013f * (0.72f + 0.28f * std::fabs(std::cos(an * 2.5f))); // folha recortada
    t = std::max({t, disco(fx, fy, borda) * 0.55f, faixa(r, borda - 0.0016f, borda, 0.0006f)});
  }
  return t;
}
}

void Pintura::pintar(Image &im, const Image &mapa, const Estilo &e) {
  if (!im.data || !mapa.data || im.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 || mapa.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) return;
  const Color *mp = static_cast<const Color *>(mapa.data); Color *px = static_cast<Color *>(im.data);
  const auto parte = [&](int x, int y) -> const Color & { return mp[std::size_t(y * mapa.height / im.height) * std::size_t(mapa.width) + std::size_t(x * mapa.width / im.width)]; };
  const auto lum = [](Color c) { return (0.30f * float(c.r) + 0.59f * float(c.g) + 0.11f * float(c.b)) / 255.f; };
  std::array<double, PARTES> soma{}; std::array<int, PARTES> qtd{}; // claridade média de cada parte: a cor nova varia em volta dela
  for (int y = 0; y < im.height; ++y) for (int x = 0; x < im.width; ++x) { const auto p = std::size_t(parte(x, y).r / 32); if (p < PARTES) { soma[p] += double(lum(px[y * im.width + x])); ++qtd[p]; } }
  const auto &camisa = *e.usando(Estilo::CAMISA), &calca = *e.usando(Estilo::CALCA), &tenis = *e.usando(Estilo::TENIS), &cabelo = *e.usando(Estilo::CABELO), &barba = *e.usando(Estilo::BARBA), &tatu = *e.usando(Estilo::TATUAGEM);
  const Vector3 fio = e.qual(Estilo::CABELO) && cabelo.padrao != Estilo::RASPADO ? vec(cabelo.cor) : Vector3{0.20f, 0.15f, 0.13f};
  const auto liga = [&](int g) { return e.qual(g) != 0; };
  for (int y = 0; y < im.height; ++y) for (int x = 0; x < im.width; ++x) {
    const Color q = parte(x, y); const auto p = std::size_t(q.r / 32); if (p == NADA || p >= PARTES || !qtd[p]) continue;
    Color &d = px[y * im.width + x]; const Vector3 antes = vec(d); const float f = std::clamp(lum(d) / std::max(0.02f, float(soma[p] / qtd[p])), 0.25f, 2.2f), h = float(q.g) / 255.f * ALTO;
    Vector3 c = antes;
    if (p == CAMISA && liga(Estilo::CAMISA)) {
      float k = 0; if (camisa.padrao == Estilo::LISTRAS) { const float r = std::fmod(h, 0.07f) / 0.07f; k = suave(0.46f, 0.54f, r) * (1.f - suave(0.94f, 1.f, r)); } else if (camisa.padrao == Estilo::FAIXA) k = faixa(h, 1.20f, 1.31f, 0.004f); else if (camisa.padrao == Estilo::OMBROS) k = suave(1.355f, 1.365f, h);
      c = Vector3Scale(Vector3Lerp(vec(camisa.cor), vec(camisa.cor2), k), 0.35f + 0.65f * f * f); // a dobra do tecido claro é fraca: reforça
    } else if (p == CALCA && liga(Estilo::CALCA)) c = Vector3Scale(vec(calca.cor), 0.45f + 0.55f * f);
    else if (p == TENIS && liga(Estilo::TENIS)) c = f > 1.75f ? antes : Vector3Scale(vec(tenis.cor), 0.45f + 0.60f * f); // as listras brancas ficam
    else if (p == CABELO && liga(Estilo::CABELO)) c = cabelo.padrao == Estilo::RASPADO ? Vector3Scale(PELE, 0.66f + 0.10f * f) : Vector3Scale(vec(cabelo.cor), 0.30f + 0.70f * f);
    else if (p == BARBA && liga(Estilo::BARBA)) {
      const float meio = float(q.b) / 255.f * 0.1f; const bool fica = barba.padrao == Estilo::CHEIA || (barba.padrao == Estilo::CAVANHAQUE && meio < 0.026f);
      c = fica ? Vector3Lerp(antes, Vector3Scale(fio, 0.55f + 0.55f * f), 0.78f) : Vector3Lerp(antes, Vector3Scale(PELE, 0.82f + 0.18f * f), 0.80f);
    } else if ((p == BRACO_E || p == BRACO_D) && liga(Estilo::TATUAGEM)) {
      if (tatu.padrao != Estilo::TRIBAL || p == BRACO_D) { const float s = (float(q.g) / 255.f * 1.6f - 0.6f) * BRACO, t = desenho(tatu.padrao, s, float(q.b) / 255.f * VOLTA) * 0.80f; c = Vector3Lerp(antes, Vector3Scale(Vector3{0.10f, 0.15f, 0.19f}, 0.5f + 0.5f * f), t); }
    }
    if (p == CABELO || p == BARBA) c = Vector3Lerp(antes, c, float(q.g) / 255.f); // borda macia
    d = {(unsigned char)(std::clamp(c.x, 0.f, 1.f) * 255.f + 0.5f), (unsigned char)(std::clamp(c.y, 0.f, 1.f) * 255.f + 0.5f), (unsigned char)(std::clamp(c.z, 0.f, 1.f) * 255.f + 0.5f), d.a};
  }
}

/** A imagem da cor de dentro do .glb (a primeira). */
static Image fotoDoGlb(const std::string &arq) {
  int n = 0; unsigned char *b = LoadFileData(arq.c_str(), &n); Image im{}; if (!b) return im;
  std::uint32_t tj = 0; if (n > 28) std::memcpy(&tj, b + 12, 4);
  if (n > 28 && std::memcmp(b, "glTF", 4) == 0 && tj < std::uint32_t(n) - 28u) {
    const auto j = nlohmann::json::parse(reinterpret_cast<const char *>(b) + 20, reinterpret_cast<const char *>(b) + 20 + tj, nullptr, false);
    if (j.is_object() && j.contains("images") && !j["images"].empty() && j["images"][0].contains("bufferView")) {
      const auto &v = j["bufferViews"][j["images"][0]["bufferView"].get<std::size_t>()]; const std::size_t de = 28u + tj + v.value("byteOffset", std::size_t(0)), tam = v.value("byteLength", std::size_t(0));
      if (de + tam <= std::size_t(n)) im = LoadImageFromMemory(j["images"][0].value("mimeType", std::string()) == "image/png" ? ".png" : ".jpg", b + de, int(tam));
    }
  }
  UnloadFileData(b); return im;
}

bool Pintura::vestir(Texture2D &t, const std::string &glb, const std::string &mapa, const Estilo &e) {
  if (e.grupos.size() != Estilo::GRUPOS || !t.id) return false;
  Image im = fotoDoGlb(glb), mp = LoadImage(mapa.c_str()); bool ok = im.data && mp.data;
  if (ok) {
    ImageFormat(&im, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8); ImageFormat(&mp, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    if (im.width != t.width || im.height != t.height) ImageResize(&im, t.width, t.height); // aparelho modesto: a textura foi reduzida
    pintar(im, mp, e); Texture2D nova = LoadTextureFromImage(im); ok = nova.id != 0;
    if (ok) { GenTextureMipmaps(&nova); SetTextureFilter(nova, TEXTURE_FILTER_TRILINEAR); UnloadTexture(t); t = nova; }
  } else TraceLog(LOG_WARNING, "ATJ: roupa: faltou a foto ou o mapa do personagem");
  if (im.data) UnloadImage(im);
  if (mp.data) UnloadImage(mp);
  return ok;
}
