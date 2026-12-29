#include "ui/MapaInicio.hpp"
#include "platform/Memoria.hpp"
#include "core/Controle.hpp"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include "map/MapConfig.hpp"
#include "map/Projection.hpp"
#include "platform/Plataforma.hpp"
#include "raymath.h"
#include "ui/Minimapa.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace MapaInicio {
namespace {
constexpr Color BRANCO{255, 255, 255, 255}, TEXTO{32, 33, 36, 255}, CINZA{95, 99, 104, 255}, CINZA_CLARO{154, 160, 166, 255};
constexpr Color SOMBRA{0, 0, 0, 38}, LINHA{232, 234, 237, 255};
constexpr Color LARANJA{232, 113, 10, 255};

double distM(double lon0, double lat0, double lon1, double lat1) {
  const double kx = 111320.0 * std::cos(lat0 * ATJ_PI / 180.0), kz = 110540.0;
  return std::hypot((lon1 - lon0) * kx, (lat1 - lat0) * kz);
}
bool dentro(Vector2 p, Rectangle r) { return CheckCollisionPointRec(p, r); }
/** Cartão branco arredondado com sombra (estilo de app de mapa). */
void cartaoBranco(Rectangle r, float raio) {
  const float k = std::fmin(1.f, raio * 2.f / std::fmin(r.width, r.height));
  DrawRectangleRounded({r.x, r.y + 2, r.width, r.height}, k, 10, SOMBRA);
  DrawRectangleRounded({r.x - 0.5f, r.y + 0.5f, r.width + 1, r.height}, k, 10, Color{0, 0, 0, 14});
  DrawRectangleRounded(r, k, 10, BRANCO);
}
/** Texto que não passa da largura `w` (corta com "…"). */
void textoCabe(const Font &f, const char *s, float x, float y, float tam, float w, Color c) {
  if (MeasureTextEx(f, s, tam, 0).x <= w) { DrawTextEx(f, s, {x, y}, tam, 0, c); return; }
  char buf[128]; std::size_t n = std::strlen(s); if (n > sizeof buf - 4) n = sizeof buf - 4;
  std::memcpy(buf, s, n); buf[n] = 0;
  while (n > 1) {
    --n; while (n > 0 && (static_cast<unsigned char>(buf[n]) & 0xC0) == 0x80) --n; // não corta no meio de um acento (UTF-8)
    std::memcpy(buf + n, "\xE2\x80\xA6", 4); // …
    if (MeasureTextEx(f, buf, tam, 0).x <= w) break;
  }
  DrawTextEx(f, buf, {x, y}, tam, 0, c);
}
/** Alfinete vermelho (gota) com a ponta em (x, y). */
void alfinete(float x, float y, Color c, float s = 1.f) {
  DrawEllipse(int(x), int(y), 7 * s, 2.5f * s, Color{0, 0, 0, 60});
  const float r = 12.f * s, cy = y - 25.f * s;
  Hud::tri({x - r * 0.82f, cy + r * 0.55f}, {x + r * 0.82f, cy + r * 0.55f}, {x, y}, Color{(unsigned char)(c.r * 0.8f), (unsigned char)(c.g * 0.8f), (unsigned char)(c.b * 0.8f), 255});
  DrawCircleV({x, cy}, r + 1.f, Color{(unsigned char)(c.r * 0.8f), (unsigned char)(c.g * 0.8f), (unsigned char)(c.b * 0.8f), 255});
  Hud::tri({x - r * 0.78f, cy + r * 0.5f}, {x + r * 0.78f, cy + r * 0.5f}, {x, y - 1.5f * s}, c);
  DrawCircleV({x, cy}, r, c);
  DrawCircleV({x, cy}, r * 0.38f, Color{(unsigned char)(c.r * 0.55f), (unsigned char)(c.g * 0.4f), (unsigned char)(c.b * 0.4f), 255});
}
/** Lupa. */
void lupa(float x, float y, float s, Color c) {
  DrawRing({x - s * 0.15f, y - s * 0.15f}, s * 0.42f, s * 0.58f, 0, 360, 24, c);
  DrawLineEx({x + s * 0.25f, y + s * 0.25f}, {x + s * 0.62f, y + s * 0.62f}, s * 0.2f, c);
}
Color corCategoria(const std::string &cat) {
  if (cat == "Parque" || cat == "Natureza" || cat == "Rota rural") return Color{52, 168, 83, 255};
  if (cat == "Shopping" || cat == "Comércio") return Color{66, 133, 244, 255};
  if (cat == "Transporte") return Color{25, 118, 210, 255};
  if (cat == "Saúde") return Color{219, 68, 55, 255};
  if (cat == "Esporte") return Color{0, 150, 136, 255};
  return Color{121, 85, 196, 255}; // cultura, museu, igreja, teatro, patrimônio
}
}

// ---------------------------------------------------------------------------------------------------------------
Tela::Tela(const Hud::Fontes &f, const Guia &g, const PlacesIndex &idx, const Projection &p, const char *arquivoEstilo)
    : fontes(f), guia(g), lugaresIdx(idx), proj(p) {
  est.carregar(arquivoEstilo);
  zoom = est.zoomInicial;
  cx = Merc::x(MapConfig::INICIO_LON); cy = Merc::y(MapConfig::INICIO_LAT);
  escolher(MapConfig::INICIO_LON, MapConfig::INICIO_LAT, "Empório da Resenha", "Rua do Retiro · onde a história começa", true);
  Image vazio = GenImageColor(MapaTiles::LADO, MapaTiles::LADO, est.fundo);
  nSlots = Memoria::economia() ? 24 : N_SLOTS;
  for (int i = 0; i < nSlots; ++i) { Slot &s = slots[i]; s.tex = LoadTextureFromImage(vazio); SetTextureFilter(s.tex, TEXTURE_FILTER_BILINEAR); }
  UnloadImage(vazio);
  chegou.rgba.reserve(std::size_t(MapaTiles::LADO) * MapaTiles::LADO * 4u);
  tiles = std::make_unique<MapaTiles>(est);
  tiles->iniciar();
  busca = std::make_unique<BuscaEndereco>(est, &guia, &lugaresIdx, &proj);
  busca->iniciar();
  demoOn = std::getenv("ATJ_DEMO") != nullptr;
  atualizarLugares();
}

void Tela::encerrar() {
  if (tiles) tiles->mandarParar();
  if (busca) busca->mandarParar();
  for (Slot &s : slots) { if (s.tex.id) UnloadTexture(s.tex); s.tex = {}; s.ok = false; }
}

Tela::~Tela() {
  if (tiles) tiles->parar();
  if (busca) busca->parar();
  for (Slot &s : slots) if (s.tex.id) UnloadTexture(s.tex);
}

void Tela::escolher(double lon, double lat, const char *titulo, const char *sub, bool padrao) {
  selLon = lon; selLat = lat; selPadrao = padrao; temPino = true;
  std::snprintf(selTitulo, sizeof selTitulo, "%s", titulo);
  std::snprintf(selSub, sizeof selSub, "%s", sub);
}

// ---------------------------------------------------------------------------------------------------------------
// Vista
// ---------------------------------------------------------------------------------------------------------------
int Tela::nivel(float escala) const {
  // o ladrilho de 512 pixels fica perto de 512 pixels da tela (nítido no PC e no celular)
  const int L = int(std::lround(zoom + std::log2(std::fmax(escala, 0.5f) / 2.f)));
  return std::clamp(L, 11, 17);
}
Vector2 Tela::telaDe(double mx, double my, float W, float H) const {
  const double ppu = 256.0 * std::exp2(double(zoom));
  return {float(W * 0.5 + (mx - cx) * ppu), float(H * 0.5 + (my - cy) * ppu)};
}
void Tela::mercDe(Vector2 p, float W, float H, double &mx, double &my) const {
  const double ppu = 256.0 * std::exp2(double(zoom));
  mx = cx + (double(p.x) - W * 0.5) / ppu; my = cy + (double(p.y) - H * 0.5) / ppu;
}
void Tela::zoomEm(float novo, Vector2 p, float W, float H) {
  novo = std::clamp(novo, est.zoomMin, est.zoomMax);
  double mx, my; mercDe(p, W, H, mx, my);
  zoom = novo;
  double nx, ny; mercDe(p, W, H, nx, ny);
  cx += mx - nx; cy += my - ny; // o ponto sob o dedo fica parado
  limitar();
}
void Tela::limitar() {
  zoom = std::clamp(zoom, est.zoomMin, est.zoomMax);
  cx = std::clamp(cx, Merc::x(est.oeste), Merc::x(est.leste));
  cy = std::clamp(cy, Merc::y(est.norte), Merc::y(est.sul));
}

/** Voa até (lon, lat) no zoom `z`, com o alfinete na parte livre da tela (entre a busca e o cartão de baixo). */
void Tela::voarPara(double lon, double lat, float z) {
  const float W = ultW, H = ultH;
  const float cw = std::fmin(W - 24, 470.f), ch = selPadrao ? 150.f : 196.f;
  const bool largo = W > cw + 120;
  const float px = largo ? (cw + 24 + W) * 0.5f : W * 0.5f;
  const float py = largo ? H * 0.5f + 20 : (62.f + (H - ch - 24)) * 0.5f + 20; // a ponta do alfinete fica abaixo do círculo
  const double ppu = 256.0 * std::exp2(double(std::clamp(z, est.zoomMin, est.zoomMax)));
  vooX = Merc::x(lon) - (px - W * 0.5) / ppu; vooY = Merc::y(lat) - (py - H * 0.5) / ppu; vooZ = z; vooT = 0;
}

// ---------------------------------------------------------------------------------------------------------------
// Ladrilhos
// ---------------------------------------------------------------------------------------------------------------
int Tela::acharSlot(int L, int x, int y) const {
  for (int i = 0; i < nSlots; ++i) if (slots[i].ok && slots[i].k.L == L && slots[i].k.x == x && slots[i].k.y == y) return i;
  return -1;
}

void Tela::receber() {
  for (int n = 0; n < 2 && tiles->pegar(chegou); ++n) { // até 2 por quadro (envio para a GPU)
    if (chegou.rgba.size() != std::size_t(MapaTiles::LADO) * MapaTiles::LADO * 4u) continue;
    int s = acharSlot(chegou.k.L, chegou.k.x, chegou.k.y);
    if (s < 0) { // um livre, senão o usado há mais tempo que não está na tela agora
      unsigned menor = ~0u;
      for (int i = 0; i < nSlots; ++i) {
        if (!slots[i].ok) { s = i; break; }
        if (slots[i].usado + 1 < relogio && slots[i].usado < menor) { menor = slots[i].usado; s = i; }
      }
    }
    if (s < 0) continue;
    Slot &sl = slots[s];
    UpdateTexture(sl.tex, chegou.rgba.data());
    sl.k = chegou.k; sl.ok = true; sl.usado = relogio;
    sl.nRot = chegou.nRot;
    for (int i = 0; i < chegou.nRot; ++i) sl.rot[i] = chegou.rot[i];
  }
}

void Tela::desenharMapa(float W, float H, float escala) {
  ClearBackground(est.fundo);
  DrawRectangle(0, 0, int(W) + 1, int(H) + 1, est.fundo);
  const int L = nivel(escala), n = 1 << L;
  const double ppu = 256.0 * std::exp2(double(zoom)), tam = ppu / n;
  const int x0 = int(std::floor((cx - W * 0.5 / ppu) * n)), x1 = int(std::floor((cx + W * 0.5 / ppu) * n));
  const int y0 = int(std::floor((cy - H * 0.5 / ppu) * n)), y1 = int(std::floor((cy + H * 0.5 / ppu) * n));
  float dist[96]; nQuero = 0;
  for (int ty = y0; ty <= y1; ++ty)
    for (int tx = x0; tx <= x1; ++tx) {
      const Vector2 p = telaDe(double(tx) / n, double(ty) / n, W, H);
      const Rectangle dst{std::floor(p.x), std::floor(p.y), float(std::ceil(tam)) + 1.f, float(std::ceil(tam)) + 1.f};
      const int s = acharSlot(L, tx, ty);
      if (s >= 0) { DrawTexturePro(slots[s].tex, {0, 0, float(MapaTiles::LADO), float(MapaTiles::LADO)}, dst, {0, 0}, 0, WHITE); slots[s].usado = relogio; continue; }
      // ainda não chegou: um nível acima, ampliado (como os apps de mapa fazem)
      for (int up = 1; up <= 5 && L - up >= 11; ++up) {
        const int sp = acharSlot(L - up, tx >> up, ty >> up);
        if (sp < 0) continue;
        const float sub = float(MapaTiles::LADO >> up);
        const float sx = float(tx - ((tx >> up) << up)) * sub, sy = float(ty - ((ty >> up) << up)) * sub;
        DrawTexturePro(slots[sp].tex, {sx, sy, sub, sub}, dst, {0, 0}, 0, WHITE);
        slots[sp].usado = relogio;
        break;
      }
      if (nQuero < 96) { // pede, do centro para fora
        const float dx = p.x + float(tam) * 0.5f - W * 0.5f, dy = p.y + float(tam) * 0.5f - H * 0.5f, d = dx * dx + dy * dy;
        int i = nQuero++;
        while (i > 0 && dist[i - 1] > d) { quero[i] = quero[i - 1]; dist[i] = dist[i - 1]; --i; }
        quero[i] = {L, tx, ty}; dist[i] = d;
      }
    }
  // o nível de cima inteiro também (o "ampliado" de reserva quando o dedo se move rápido)
  if (nQuero == 0 && L > 11) {
    const int Lc = L - 1, nc = 1 << Lc;
    for (int ty = int(std::floor((cy - H * 0.5 / ppu) * nc)); ty <= int(std::floor((cy + H * 0.5 / ppu) * nc)) && nQuero < 96; ++ty)
      for (int tx = int(std::floor((cx - W * 0.5 / ppu) * nc)); tx <= int(std::floor((cx + W * 0.5 / ppu) * nc)) && nQuero < 96; ++tx)
        if (acharSlot(Lc, tx, ty) < 0) quero[nQuero++] = {Lc, tx, ty};
  }
  tiles->desejar(quero, nQuero);
}

void Tela::desenharRotulos(float W, float H, float escala) {
  const int L = nivel(escala), n = 1 << L;
  if (L < 14) return;
  const double ppu = 256.0 * std::exp2(double(zoom));
  const float tam = float(ppu / n), k = tam / float(MapaTiles::LADO);
  struct Feito { float x, y, r; const char *nome; };
  static Feito feitos[96]; int nf = 0;
  for (const Slot &s : slots) {
    if (!s.ok || s.k.L != L || s.usado != relogio) continue;
    const Vector2 o = telaDe(double(s.k.x) / n, double(s.k.y) / n, W, H);
    for (int i = 0; i < s.nRot && nf < 96; ++i) {
      const MapaTiles::Rotulo &r = s.rot[i];
      const float px = o.x + r.x * k, py = o.y + r.y * k;
      if (px < -50 || py < -20 || px > W + 50 || py > H + 20) continue;
      const float t = r.cat >= MapaEstilo::PRINCIPAL ? 13.f : r.cat == MapaEstilo::AVENIDA ? 12.5f : 11.5f;
      const float w = MeasureTextEx(fontes.reg, r.nome, t, 0).x;
      if (w > r.comp * k * 1.15f) continue; // não cabe no trecho reto
      bool pula = false;
      for (int j = 0; j < nf && !pula; ++j) {
        const float dx = feitos[j].x - px, dy = feitos[j].y - py, d = std::sqrt(dx * dx + dy * dy);
        if (d < feitos[j].r + w * 0.5f + 4.f) pula = true;                               // encostaria em outro nome
        if (d < 320.f && std::strcmp(feitos[j].nome, r.nome) == 0) pula = true;         // a mesma rua logo ali
      }
      if (pula) continue;
      feitos[nf++] = {px, py, w * 0.5f, r.nome};
      float deg = r.ang * 57.29578f;
      if (deg > 90.f) deg -= 180.f; else if (deg < -90.f) deg += 180.f; // sempre de pé
      const Vector2 orig{w * 0.5f, t * 0.55f};
      for (int a = 0; a < 8; ++a) { // contorno branco (halo)
        const float an = float(a) * 0.785398f;
        DrawTextPro(fontes.reg, r.nome, {px + std::cos(an) * 1.4f, py + std::sin(an) * 1.4f}, orig, deg, t, 0, Color{255, 255, 255, 235});
      }
      DrawTextPro(fontes.reg, r.nome, {px, py}, orig, deg, t, 0, est.textoRua);
    }
  }
}

void Tela::atualizarLugares() {
  nLug = std::min<int>(MAX_LUG, int(guia.lugares.size()));
  for (int i = 0; i < nLug; ++i) {
    float x, z;
    if (!lugaresIdx.get(i, x, z)) { lugOk[i] = false; continue; }
    double lon, lat; proj.toLonLat(x, z, lon, lat);
    lugX[i] = Merc::x(lon); lugY[i] = Merc::y(lat); lugOk[i] = true;
  }
  if (float x, z; lugaresIdx.aeroporto(x, z)) { double lon, lat; proj.toLonLat(x, z, lon, lat); aeroX = Merc::x(lon); aeroY = Merc::y(lat); temAero = true; }
}

void Tela::escolherAeroporto() {
  escolher(Merc::lon(aeroX), Merc::lat(aeroY), "Aeroporto de Jundiaí", "É daqui que saem as viagens", false); esperaRev = false;
}

void Tela::desenharLugares(float W, float H) {
  // Empório da Resenha (o ponto de partida da história): sempre
  const Vector2 d = telaDe(Merc::x(MapConfig::INICIO_LON), Merc::y(MapConfig::INICIO_LAT), W, H);
  if (zoom >= 12.f) {
    DrawCircleV(d, 10, BRANCO); DrawCircleV(d, 8.5f, LARANJA);
    DrawRectangleRec({d.x - 4, d.y - 1, 8, 5}, BRANCO); Hud::tri({d.x - 5.5f, d.y - 1}, {d.x + 5.5f, d.y - 1}, {d.x, d.y - 5.5f}, BRANCO); // casinha
    if (zoom >= 13.5f) {
      const char *t = "Empório da Resenha";
      for (int a = 0; a < 8; ++a) { const float an = float(a) * 0.785398f; DrawTextEx(fontes.bold, t, {d.x + 14 + std::cos(an) * 1.4f, d.y - 8 + std::sin(an) * 1.4f}, 13, 0, BRANCO); }
      DrawTextEx(fontes.bold, t, {d.x + 14, d.y - 8}, 13, 0, Color{196, 88, 0, 255});
    }
  }
  if (temAero) { // sempre à vista, em qualquer zoom: é de lá que saem as viagens
    const Vector2 p = telaDe(aeroX, aeroY, W, H); Minimapa::aviao(p, 13.f, est.azul); const char *t = "AEROPORTO";
    for (int a = 0; a < 8; ++a) { const float an = float(a) * 0.785398f; DrawTextEx(fontes.bold, t, {p.x + 19 + std::cos(an) * 1.6f, p.y - 8 + std::sin(an) * 1.6f}, 15, 0, BRANCO); }
    DrawTextEx(fontes.bold, t, {p.x + 19, p.y - 8}, 15, 0, Color{20, 84, 170, 255});
  }
  if (zoom < 13.f) return;
  for (int i = 0; i < nLug; ++i) {
    if (!lugOk[i]) continue;
    const Vector2 p = telaDe(lugX[i], lugY[i], W, H);
    if (p.x < -20 || p.y < -20 || p.x > W + 200 || p.y > H + 20) continue;
    const Lugar &l = guia.lugares[std::size_t(i)];
    const Color c = corCategoria(l.categoria);
    DrawCircleV(p, 8, BRANCO); DrawCircleV(p, 6.5f, c); DrawCircleV(p, 2.2f, BRANCO);
    if (zoom >= 14.5f) {
      for (int a = 0; a < 8; ++a) { const float an = float(a) * 0.785398f; DrawTextEx(fontes.reg, l.nome.c_str(), {p.x + 12 + std::cos(an) * 1.3f, p.y - 7 + std::sin(an) * 1.3f}, 12, 0, BRANCO); }
      DrawTextEx(fontes.reg, l.nome.c_str(), {p.x + 12, p.y - 7}, 12, 0, c);
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Interface: barra de busca, resultados, cartão do lugar, teclado
// ---------------------------------------------------------------------------------------------------------------
void Tela::desenharBusca(float W, float /*H*/, bool toque) {
  rBusca = {12, 12, std::fmin(W - 24, 470.f), 50};
  cartaoBranco(rBusca, 25);
  rVoltar = {rBusca.x, rBusca.y, 46, rBusca.height};
  // seta de voltar (para o título)
  const float vx = rBusca.x + 22, vy = rBusca.y + 25;
  DrawLineEx({vx - 7, vy}, {vx + 8, vy}, 2.4f, CINZA);
  DrawLineEx({vx - 7.8f, vy + 0.6f}, {vx - 1, vy - 6.5f}, 2.4f, CINZA);
  DrawLineEx({vx - 7.8f, vy - 0.6f}, {vx - 1, vy + 6.5f}, 2.4f, CINZA);
  const float tx = rBusca.x + 48, tw = rBusca.width - 48 - 46;
  if (texto[0]) {
    textoCabe(fontes.reg, texto, tx, rBusca.y + 15, 17, tw, TEXTO);
    if (digitando && std::fmod(GetTime(), 1.0) < 0.55) {
      const float cxur = tx + std::fmin(tw, MeasureTextEx(fontes.reg, texto, 17, 0).x) + 1.5f;
      DrawRectangleRec({cxur, rBusca.y + 14, 2, 22}, est.azul);
    }
  } else {
    DrawTextEx(fontes.reg, "Pesquise um endereço em Jundiaí", {tx, rBusca.y + 15}, 17, 0, CINZA);
    if (digitando && std::fmod(GetTime(), 1.0) < 0.55) DrawRectangleRec({tx - 1, rBusca.y + 14, 2, 22}, est.azul);
  }
  rLimpar = {rBusca.x + rBusca.width - 46, rBusca.y, 46, rBusca.height};
  if (texto[0] && digitando) { // ×
    const float lx = rLimpar.x + 22, ly = rLimpar.y + 25;
    DrawLineEx({lx - 6, ly - 6}, {lx + 6, ly + 6}, 2.2f, CINZA); DrawLineEx({lx - 6, ly + 6}, {lx + 6, ly - 6}, 2.2f, CINZA);
  } else lupa(rLimpar.x + 21, rLimpar.y + 24, 18, est.azul);
  (void)toque;
  rAero = {0, 0, 0, 0};
  if (temAero && !mostraRes && !digitando) { // atalho: leva o mapa até o aeroporto
    rAero = {rBusca.x, rBusca.y + rBusca.height + 8, 142, 40}; cartaoBranco(rAero, 20); Minimapa::aviao({rAero.x + 21, rAero.y + 20}, 10.f, est.azul); DrawTextEx(fontes.bold, "Aeroporto", {rAero.x + 40, rAero.y + 12}, 16, 0, TEXTO);
  }
  // resultados
  rLista = {0, 0, 0, 0};
  if (!mostraRes) return;
  const bool ocupado = busca->ocupado();
  const int linhas = nRes > 0 ? nRes : 1;
  const float lh = 60;
  rLista = {rBusca.x, rBusca.y + rBusca.height + 8, rBusca.width, lh * float(linhas) + 8};
  cartaoBranco(rLista, 12);
  if (nRes == 0) {
    const char *msg = ocupado ? "Buscando…" : verRes > 0 ? "Nada encontrado. Tente a rua e o número, ou toque no mapa." : "Digite e toque em Buscar";
    DrawTextEx(fontes.reg, msg, {rLista.x + 18, rLista.y + 22}, 15, 0, CINZA);
    if (ocupado) DrawRing({rLista.x + rLista.width - 28, rLista.y + 32}, 7, 9.5f, float(std::fmod(GetTime() * 360.0, 360.0)), float(std::fmod(GetTime() * 360.0, 360.0)) + 270.f, 20, est.azul);
    return;
  }
  const Vector2 mp = Vector2Scale(GetMousePosition(), 1.f / esc);
  for (int i = 0; i < nRes; ++i) {
    const float y = rLista.y + 4 + lh * float(i);
    const Rectangle rr{rLista.x, y, rLista.width, lh};
    if (dentro(mp, rr) && !toque) DrawRectangleRec({rr.x + 4, rr.y, rr.width - 8, rr.height}, Color{241, 243, 244, 255});
    const bool erro = res[i].lon == 0 && res[i].lat == 0;
    DrawCircleV({rr.x + 28, y + lh * 0.5f}, 15, Color{241, 243, 244, 255});
    if (!erro) alfinete(rr.x + 28, y + lh * 0.5f + 9, res[i].exato ? est.pino : CINZA_CLARO, 0.55f);
    textoCabe(fontes.bold, res[i].titulo, rr.x + 54, y + 11, 15, rr.width - 66, TEXTO);
    textoCabe(fontes.reg, res[i].sub, rr.x + 54, y + 32, 13, rr.width - 66, CINZA);
    if (i + 1 < nRes) DrawRectangleRec({rr.x + 54, y + lh - 1, rr.width - 66, 1}, LINHA);
  }
  if (ocupado) DrawRing({rLista.x + rLista.width - 20, rLista.y + 18}, 5, 7, float(std::fmod(GetTime() * 360.0, 360.0)), float(std::fmod(GetTime() * 360.0, 360.0)) + 270.f, 16, est.azul);
}

void Tela::desenharCartao(float W, float H, bool toque) {
  const float cw = std::fmin(W - 24, 470.f), ch = selPadrao ? 150.f : 196.f;
  rCartao = {12, H - ch - 12, cw, ch};
  cartaoBranco(rCartao, 18);
  DrawRectangleRounded({rCartao.x + cw * 0.5f - 18, rCartao.y + 7, 36, 4}, 1, 4, LINHA); // "puxador"
  textoCabe(fontes.bold, selTitulo, rCartao.x + 20, rCartao.y + 20, 20, cw - 40, TEXTO);
  textoCabe(fontes.reg, selSub, rCartao.x + 20, rCartao.y + 47, 14, cw - 40, CINZA);
  const double d = distM(MapConfig::INICIO_LON, MapConfig::INICIO_LAT, selLon, selLat);
  char dist[64];
  if (selPadrao) std::snprintf(dist, sizeof dist, "Ponto de partida padrão");
  else if (d < 1000) std::snprintf(dist, sizeof dist, "a %d m do Empório da Resenha", int(d / 10) * 10);
  else std::snprintf(dist, sizeof dist, "a %.1f km do Empório da Resenha", d / 1000.0);
  for (char *c = dist; *c; ++c) if (*c == '.' && c[1] >= '0' && c[1] <= '9') *c = ','; // 2,3 km
  DrawTextEx(fontes.reg, dist, {rCartao.x + 20, rCartao.y + 68}, 13, 0, CINZA_CLARO);
  // JOGAR AQUI
  rJogar = {rCartao.x + 16, rCartao.y + 92, cw - 32, 44};
  const Vector2 mp = Vector2Scale(GetMousePosition(), 1.f / esc);
  const bool sobre = dentro(mp, rJogar) && !toque;
  DrawRectangleRounded(rJogar, 1, 12, sobre ? Color{25, 103, 210, 255} : est.azul);
  const char *jt = esperaRev ? "Procurando o endereço…" : "JOGAR AQUI";
  const float jw = MeasureTextEx(fontes.bold, jt, 17, 0).x;
  const float jx = rJogar.x + rJogar.width * 0.5f - jw * 0.5f + 10;
  Hud::tri({jx - 22, rJogar.y + 14}, {jx - 22, rJogar.y + 30}, {jx - 9, rJogar.y + 22}, BRANCO);
  DrawTextEx(fontes.bold, jt, {jx, rJogar.y + 12}, 17, 0, BRANCO);
  rDom = {0, 0, 0, 0};
  if (!selPadrao) {
    rDom = {rCartao.x + 16, rCartao.y + 144, cw - 32, 40};
    const bool sd = dentro(mp, rDom) && !toque;
    DrawRectangleRounded(rDom, 1, 12, sd ? Color{232, 240, 254, 255} : BRANCO);
    DrawRectangleRoundedLinesEx(rDom, 1, 12, 1.2f, Color{218, 220, 224, 255});
    const char *t = "Começar no Empório da Resenha";
    DrawTextEx(fontes.bold, t, {rDom.x + rDom.width * 0.5f - MeasureTextEx(fontes.bold, t, 15, 0).x * 0.5f, rDom.y + 11}, 15, 0, est.azul);
  }
  // zoom + e −, à direita, acima do cartão (ou no canto, na tela larga)
  const float bx = W - 12 - 46, by = (W > cw + 120 ? H - 12 : rCartao.y - 12) - 100;
  rMais = {bx, by, 46, 48}; rMenos = {bx, by + 50, 46, 48};
  cartaoBranco({bx, by, 46, 98}, 10);
  DrawRectangleRec({bx + 8, by + 49, 30, 1}, LINHA);
  DrawLineEx({bx + 15, by + 24}, {bx + 31, by + 24}, 2.4f, CINZA); DrawLineEx({bx + 23, by + 16}, {bx + 23, by + 32}, 2.4f, CINZA);
  DrawLineEx({bx + 15, by + 74}, {bx + 31, by + 74}, 2.4f, CINZA);
  // créditos dos dados
  const char *cr = "Mapa: Overture Maps · busca: OpenStreetMap";
  const float crw = MeasureTextEx(fontes.reg, cr, 10, 0).x;
  const float crx = W > cw + 120 ? W - crw - 70 : W - crw - 8, cry = W > cw + 120 ? H - 16 : rCartao.y - 16;
  DrawRectangleRec({crx - 4, cry - 2, crw + 8, 14}, Color{255, 255, 255, 170});
  DrawTextEx(fontes.reg, cr, {crx, cry}, 10, 0, CINZA);
}

namespace {
const char *LINHAS_TECLADO[4] = {"1234567890", "qwertyuiop", "asdfghjkl,", "zxcvbnm"};
}

bool Tela::teclado(float W, float H, bool desenha) {
  const float kh = 46, gap = 5, topo = H - (kh + gap) * 5 - 8;
  if (desenha) DrawRectangleRec({0, topo - 6, W, H - topo + 6}, Color{232, 234, 237, 255});
  const Vector2 mp = Vector2Scale(GetMousePosition(), 1.f / esc);
  const bool toque = !desenha && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
  if (toque && mp.y < topo - 6) return false;
  auto tecla1 = [&](Rectangle r, const char *rot, const char *valor, bool escura) {
    if (desenha) {
      DrawRectangleRounded({r.x, r.y + 1.5f, r.width, r.height}, 0.2f, 6, Color{0, 0, 0, 40});
      DrawRectangleRounded(r, 0.2f, 6, escura ? Color{189, 193, 198, 255} : BRANCO);
      const float tw = MeasureTextEx(fontes.reg, rot, 19, 0).x;
      DrawTextEx(fontes.reg, rot, {r.x + r.width * 0.5f - tw * 0.5f, r.y + 12}, 19, 0, TEXTO);
    } else if (toque && dentro(mp, r)) tecla(valor);
  };
  for (int l = 0; l < 4; ++l) {
    const char *s = LINHAS_TECLADO[l];
    const int n = int(std::strlen(s));
    const float kw = (W - gap * 11) / 10.f;
    float x = gap + (10 - n - (l == 3 ? 3 : 0)) * (kw + gap) * 0.5f;
    if (l == 3) { // Aa (maiúscula) à esquerda
      const Rectangle r{gap, topo + l * (kh + gap), kw * 1.4f, kh};
      tecla1(r, shift ? "ABC" : "abc", "\x01", true);
      x = gap + kw * 1.4f + gap + (10 - n - 3) * (kw + gap) * 0.5f;
    }
    for (int i = 0; i < n; ++i) {
      char rot[2] = {shift && s[i] >= 'a' && s[i] <= 'z' ? char(s[i] - 32) : s[i], 0};
      tecla1({x, topo + l * (kh + gap), kw, kh}, rot, rot, false);
      x += kw + gap;
    }
    if (l == 3) { // apagar à direita
      const Rectangle r{W - gap - kw * 1.4f, topo + l * (kh + gap), kw * 1.4f, kh};
      tecla1(r, "apagar", "\x08", true);
    }
  }
  const float y = topo + 4 * (kh + gap), kw = (W - gap * 11) / 10.f;
  tecla1({gap, y, kw * 1.4f, kh}, "-", "-", true);
  tecla1({gap * 2 + kw * 1.4f, y, W - (gap * 2 + kw * 1.4f) - gap * 2 - kw * 2.6f, kh}, "espaço", " ", false);
  const Rectangle rb{W - gap - kw * 2.6f, y, kw * 2.6f, kh};
  if (desenha) {
    DrawRectangleRounded(rb, 0.2f, 6, est.azul);
    const float tw = MeasureTextEx(fontes.bold, "Buscar", 18, 0).x;
    DrawTextEx(fontes.bold, "Buscar", {rb.x + rb.width * 0.5f - tw * 0.5f, rb.y + 13}, 18, 0, BRANCO);
  } else if (toque && dentro(mp, rb)) tecla("\n");
  return toque;
}

void Tela::tecla(const char *t) {
  std::size_t n = std::strlen(texto);
  if (t[0] == '\x01') { shift = !shift; return; }
  if (t[0] == '\x08') { // apaga um caractere (UTF-8)
    while (n > 0) { --n; const bool cont = (static_cast<unsigned char>(texto[n]) & 0xC0) == 0x80; texto[n] = 0; if (!cont) break; }
    return;
  }
  if (t[0] == '\n') {
    if (texto[0]) { busca->buscar(texto); mostraRes = true; nRes = 0; }
    digitando = false;
    return;
  }
  const std::size_t k = std::strlen(t);
  if (n + k + 1 >= sizeof texto) return;
  std::memcpy(texto + n, t, k + 1);
  if (shift && k == 1 && t[0] >= 'A' && t[0] <= 'Z') shift = false;
}

// ---------------------------------------------------------------------------------------------------------------
// ATJ_DEMO: abre, procura ATJ_MAPA_BUSCA (padrão "Rua do Retiro 663"), escolhe o 1º resultado e joga
// ---------------------------------------------------------------------------------------------------------------
void Tela::demo(float dt) {
  demoT += dt;
  static float tPasso = 0;
  switch (demoPasso) {
  case 0: if (demoT > 2.5f) { foto = "mapa-inicio.png"; demoPasso = 1; } break;
  case 1: {
    if (std::getenv("ATJ_MAPA_TOQUE")) { // toque num ponto do mapa (sem digitar): o endereço vem dos dados do mapa
      double mx, my; mercDe({ultW * 0.66f, ultH * 0.42f}, ultW, ultH, mx, my);
      escolher(Merc::lon(mx), Merc::lat(my), "Procurando o endereço…", "Jundiaí", false);
      busca->ondeFica(selLon, selLat); esperaRev = true; demoPasso = 6; tPasso = demoT - 3.f;
      break;
    }
    const char *q = std::getenv("ATJ_MAPA_BUSCA");
    std::snprintf(texto, sizeof texto, "%s", q ? q : "Rua do Retiro 663");
    digitando = true; demoPasso = 2; tPasso = demoT;
  } break;
  case 2: if (demoT - tPasso > 1.f) { foto = "mapa-digitando.png"; demoPasso = 3; } break;
  case 3: tecla("\n"); demoPasso = 4; tPasso = demoT; break;
  case 4: if ((nRes > 0 && !busca->ocupado() && demoT - tPasso > 1.5f) || demoT - tPasso > 25.f) { foto = "mapa-busca.png"; demoPasso = 5; } break;
  case 5:
    if (nRes > 0 && !(res[0].lon == 0 && res[0].lat == 0)) {
      escolher(res[0].lon, res[0].lat, res[0].titulo, res[0].sub, false);
      voarPara(res[0].lon, res[0].lat, std::fmax(zoom, 17.f));
    }
    mostraRes = false; demoPasso = 6; tPasso = demoT; break;
  case 6: if (demoT - tPasso > 6.f) { foto = "mapa-escolhido.png"; demoPasso = 7; } break;
  case 7: if (demoT - tPasso > 7.f) demoPasso = 8; break;
  default: break;
  }
}

// ---------------------------------------------------------------------------------------------------------------
Acao Tela::quadro(float W, float H, float escala, float dt) {
  esc = std::fmax(0.01f, escala);
  if (ultW == 0) { // 1ª vez: o Empório na parte livre da tela
    ultW = W; ultH = H; voarPara(selLon, selLat, zoom); cx = vooX; cy = vooY; vooT = -1;
  }
  ultW = W; ultH = H;
  ++relogio;
  const bool toque = Plataforma::celular() || std::getenv("ATJ_TOQUE") != nullptr;
  if (demoOn) { demo(dt); if (demoPasso == 8) return Acao::JOGAR; }
  receber();
  lugT += dt;
  if (lugT > 1.f) { lugT = 0; atualizarLugares(); }
  // resultados da busca e do ponto tocado
  if (busca->versao() != verRes) { verRes = busca->versao(); nRes = busca->resultados(res, BuscaEndereco::MAX_RES); mostraRes = true; }
  BuscaEndereco::Resultado rv;
  if (busca->reverso(rv) && esperaRev && std::fabs(rv.lon - selLon) < 1e-9 && std::fabs(rv.lat - selLat) < 1e-9) {
    std::snprintf(selTitulo, sizeof selTitulo, "%s", rv.titulo); std::snprintf(selSub, sizeof selSub, "%s", rv.sub); esperaRev = false;
  }
  // voo até o resultado escolhido
  if (vooT >= 0.f) {
    vooT = std::fmin(1.f, vooT + dt / 0.7f);
    const float s = vooT * vooT * (3 - 2 * vooT);
    cx += (vooX - cx) * s; cy += (vooY - cy) * s; zoom += (vooZ - zoom) * s;
    if (vooT >= 1.f) vooT = -1.f;
  }

  // ---------------- entrada ----------------
  Acao acao = Acao::NADA;
  const Vector2 mp = Vector2Scale(GetMousePosition(), 1.f / escala);
  const bool tecladoNaTela = digitando && toque;
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    naUi = false;
    if (tecladoNaTela && teclado(W, H, false)) naUi = true;
    else if (dentro(mp, rBusca)) {
      naUi = true;
      if (dentro(mp, rVoltar)) acao = Acao::VOLTAR;
      else if (dentro(mp, rLimpar) && texto[0] && digitando) { texto[0] = 0; nRes = 0; mostraRes = false; }
      else if (dentro(mp, rLimpar) && texto[0]) tecla("\n");
      else { digitando = true; mostraRes = nRes > 0 || texto[0]; }
    } else if (temAero && rAero.width > 0 && dentro(mp, rAero)) { naUi = true; escolherAeroporto(); voarPara(selLon, selLat, 15.5f);
    } else if (mostraRes && dentro(mp, rLista)) {
      naUi = true;
      const int i = int((mp.y - rLista.y - 4) / 60.f);
      if (i >= 0 && i < nRes && !(res[i].lon == 0 && res[i].lat == 0)) {
        escolher(res[i].lon, res[i].lat, res[i].titulo, res[i].sub, false);
        voarPara(res[i].lon, res[i].lat, std::fmax(zoom, 17.f));
        mostraRes = false; digitando = false; esperaRev = false;
      }
    } else if (!tecladoNaTela && dentro(mp, rJogar)) { naUi = true; acao = Acao::JOGAR; }
    else if (!tecladoNaTela && dentro(mp, rDom)) {
      naUi = true;
      escolher(MapConfig::INICIO_LON, MapConfig::INICIO_LAT, "Empório da Resenha", "Rua do Retiro · onde a história começa", true);
      voarPara(selLon, selLat, std::fmax(zoom, 16.f)); esperaRev = false;
    } else if (dentro(mp, rMais)) { naUi = true; vooT = -1; zoomEm(zoom + 1, {W * 0.5f, H * 0.5f}, W, H); }
    else if (dentro(mp, rMenos)) { naUi = true; vooT = -1; zoomEm(zoom - 1, {W * 0.5f, H * 0.5f}, W, H); }
    else if (!tecladoNaTela && dentro(mp, rCartao)) naUi = true;
    if (!naUi) { arrastando = true; moveu = false; ini = ult = mp; pinca0 = 0; if (!tecladoNaTela) { digitando = false; } mostraRes = false; }
  }
  if (arrastando && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
    if (GetTouchPointCount() >= 2) { // pinça
      const Vector2 a = Vector2Scale(GetTouchPosition(0), 1.f / escala), b = Vector2Scale(GetTouchPosition(1), 1.f / escala);
      const float d = std::hypot(a.x - b.x, a.y - b.y);
      if (pinca0 <= 0) { pinca0 = std::fmax(d, 1.f); zoomPinca0 = zoom; }
      else zoomEm(zoomPinca0 + std::log2(std::fmax(d, 1.f) / pinca0), {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f}, W, H);
      moveu = true; ult = mp; vooT = -1;
    } else {
      if (pinca0 > 0) { pinca0 = 0; ult = mp; } // tirou um dedo: não pula
      if (std::hypot(mp.x - ini.x, mp.y - ini.y) > 7.f) moveu = true;
      if (moveu) {
        const double ppu = 256.0 * std::exp2(double(zoom));
        cx -= double(mp.x - ult.x) / ppu; cy -= double(mp.y - ult.y) / ppu;
        limitar(); vooT = -1;
      }
      ult = mp;
    }
  }
  if (arrastando && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
    arrastando = false; pinca0 = 0;
    if (!moveu) {
      const bool duplo = GetTime() - tocouT < 0.32 && std::hypot(mp.x - tocouP.x, mp.y - tocouP.y) < 24.f;
      tocouT = GetTime(); tocouP = mp;
      if (duplo) { vooT = -1; zoomEm(zoom + 1, mp, W, H); }
      else {
        // um lugar do Guia sob o dedo?
        int achou = -1; float melhor = 16.f;
        for (int i = 0; i < nLug && zoom >= 13.f; ++i) {
          if (!lugOk[i]) continue;
          const Vector2 p = telaDe(lugX[i], lugY[i], W, H);
          const float d = std::hypot(p.x - mp.x, p.y - mp.y);
          if (d < melhor) { melhor = d; achou = i; }
        }
        const Vector2 dp = telaDe(Merc::x(MapConfig::INICIO_LON), Merc::y(MapConfig::INICIO_LAT), W, H);
        if (std::hypot(dp.x - mp.x, dp.y - mp.y) < 16.f) {
          escolher(MapConfig::INICIO_LON, MapConfig::INICIO_LAT, "Empório da Resenha", "Rua do Retiro · onde a história começa", true); esperaRev = false;
        } else if (const Vector2 ap = telaDe(aeroX, aeroY, W, H); temAero && std::hypot(ap.x - mp.x, ap.y - mp.y) < 24.f) {
          escolherAeroporto();
        } else if (achou >= 0) {
          const Lugar &l = guia.lugares[std::size_t(achou)];
          char sub[112]; std::snprintf(sub, sizeof sub, "%s · Guia de Jundiaí", l.categoria.c_str());
          escolher(Merc::lon(lugX[achou]), Merc::lat(lugY[achou]), l.nome.c_str(), sub, false); esperaRev = false;
        } else {
          double mx, my; mercDe(mp, W, H, mx, my);
          escolher(Merc::lon(mx), Merc::lat(my), "Procurando o endereço…", "Jundiaí", false);
          busca->ondeFica(selLon, selLat); esperaRev = true;
        }
      }
    }
  }
  if (const float roda = GetMouseWheelMove(); roda != 0.f) { vooT = -1; zoomEm(zoom + roda * 0.5f, mp, W, H); }
  // teclado físico (PC, ou celular com teclado)
  if (digitando) {
    for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) { int nb = 0; const char *u = CodepointToUTF8(c, &nb); char b[8] = {}; std::memcpy(b, u, std::size_t(nb)); tecla(b); }
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) tecla("\x08");
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) tecla("\n");
  } else {
    while (GetCharPressed() > 0) {}
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) acao = Acao::JOGAR;
    if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) zoomEm(zoom + 1, {W * 0.5f, H * 0.5f}, W, H);
    if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) zoomEm(zoom - 1, {W * 0.5f, H * 0.5f}, W, H);
  }
  if (const int g = Controle::ligado(); g >= 0) { // controle: A joga daqui, B volta; o direcional passeia pelo mapa
    if (IsGamepadButtonPressed(g, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) acao = Acao::JOGAR;
    if (IsGamepadButtonPressed(g, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) acao = Acao::VOLTAR;
  }
  if (esperaRev && acao == Acao::JOGAR) acao = Acao::NADA; // espera o endereço chegar (é rápido)

  // ---------------- desenho ----------------
  desenharMapa(W, H, escala);
  desenharRotulos(W, H, escala);
  desenharLugares(W, H);
  if (temPino) { const Vector2 p = telaDe(Merc::x(selLon), Merc::y(selLat), W, H); alfinete(p.x, p.y, est.pino); }
  if (!tecladoNaTela) desenharCartao(W, H, toque);
  else { rCartao = rJogar = rDom = rMais = rMenos = Rectangle{0, 0, 0, 0}; }
  desenharBusca(W, H, toque);
  if (tecladoNaTela) teclado(W, H, true);
  return acao;
}
}
