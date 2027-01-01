#include "core/Dinheiro.hpp"
#include "ui/Passatempos.hpp"
#include "audio/Som.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
constexpr Color CLARO{222, 226, 234, 255}, FRACO{160, 166, 178, 255}, OURO{255, 212, 0, 255}, VERDE{34, 122, 84, 255}, AZUL{48, 88, 150, 255}, CINZA{58, 64, 78, 255}, VERM{150, 48, 48, 255}, PANO{24, 108, 78, 255}, MADEIRA{94, 56, 32, 255}, PAPEL{246, 243, 234, 255};
constexpr Color BOLAS[Sinuca::N] = {{248, 246, 238, 255}, {236, 184, 40, 255}, {44, 92, 190, 255}, {204, 48, 44, 255}, {120, 62, 150, 255}, {236, 184, 40, 255}, {44, 92, 190, 255}, {204, 48, 44, 255}, {120, 62, 150, 255}, {24, 24, 28, 255}};
/** Naipes desenhados: a fonte do jogo não tem os símbolos. 0 ouros, 1 espadas, 2 copas, 3 paus. */
void naipe(int q, float x, float y, float s) {
  const Color c = q == 0 || q == 2 ? Color{196, 40, 40, 255} : Color{28, 30, 36, 255};
  if (q == 0) { Hud::tri({x, y - s}, {x + s * 0.72f, y}, {x - s * 0.72f, y}, c); Hud::tri({x, y + s}, {x + s * 0.72f, y}, {x - s * 0.72f, y}, c); return; }
  if (q == 2) { DrawCircleV({x - s * 0.42f, y - s * 0.32f}, s * 0.46f, c); DrawCircleV({x + s * 0.42f, y - s * 0.32f}, s * 0.46f, c); Hud::tri({x - s * 0.84f, y - s * 0.1f}, {x + s * 0.84f, y - s * 0.1f}, {x, y + s * 0.95f}, c); return; }
  if (q == 1) { DrawCircleV({x - s * 0.42f, y + s * 0.2f}, s * 0.46f, c); DrawCircleV({x + s * 0.42f, y + s * 0.2f}, s * 0.46f, c); Hud::tri({x - s * 0.86f, y + s * 0.06f}, {x + s * 0.86f, y + s * 0.06f}, {x, y - s}, c); }
  else { DrawCircleV({x, y - s * 0.48f}, s * 0.42f, c); DrawCircleV({x - s * 0.46f, y + s * 0.16f}, s * 0.42f, c); DrawCircleV({x + s * 0.46f, y + s * 0.16f}, s * 0.42f, c); }
  Hud::tri({x, y}, {x + s * 0.34f, y + s}, {x - s * 0.34f, y + s}, c);
}
void carta(const Hud::Fontes &f, Rectangle r, int c, bool manilha = false) {
  DrawRectangleRounded({r.x + 2, r.y + 3, r.width, r.height}, 0.12f, 6, Color{0, 0, 0, 90});
  if (c < 0) { DrawRectangleRounded(r, 0.12f, 6, Color{150, 42, 46, 255}); DrawRectangleRoundedLinesEx({r.x + 4, r.y + 4, r.width - 8, r.height - 8}, 0.1f, 6, 2, Color{236, 200, 160, 160}); return; }
  DrawRectangleRounded(r, 0.12f, 6, PAPEL); if (manilha) DrawRectangleRoundedLinesEx(r, 0.12f, 6, 3, OURO);
  const Color t = Truco::naipe(c) % 2 == 0 ? Color{196, 40, 40, 255} : Color{28, 30, 36, 255}; Hud::texto(f.bold, Truco::letra(c), r.x + r.width * 0.1f, r.y + r.height * 0.05f, r.height * 0.3f, t, false); naipe(Truco::naipe(c), r.x + r.width * 0.56f, r.y + r.height * 0.64f, r.height * 0.18f);
}
}

bool Passatempos::carregar(const std::string &arq) {
  std::ifstream a(arq); if (!a) return false; const auto j = nlohmann::json::parse(a, nullptr, false); if (!j.is_object() || !j.contains("passatempos")) return false;
  const auto &q = j["passatempos"]; if (!q.is_object()) return false; const auto num = [&](const char *k, float v) { return q.contains(k) && q[k].is_number() ? std::max(0.f, q[k].get<float>()) : v; }; ficha = num("ficha", ficha); premio = num("premio", premio); return true;
}
void Passatempos::abrir(int d) { tela = MENU; hoje = d; foco = -1; oscila = puxando = false; }
bool Passatempos::comecar(int q, float &din) {
  if (q < 0 || q >= JOGOS || din < ficha) return false; din -= ficha; mudou = true; contou = false; semente = semente * 1664525u + unsigned(GetTime() * 1000.0) + 1013904223u; if (fixa) semente = fixa; foco = -1; oscila = puxando = false; forca = 0; ang = 0;
  if (q == J_SINUCA) { sinuca.comecar(semente, std::clamp(placar[J_SINUCA].vitorias / 2, 0, 2)); tela = SINUCA; } else { truco.comecar(semente); tela = TRUCO; } return true;
}
void Passatempos::fim(int q, bool venci, float &din) {
  if (contou) return; contou = true; mudou = true; ganhou = 0; auto &p = placar[std::size_t(q)]; if (!venci) { ++p.derrotas; return; } ++p.vitorias; if (p.dia != hoje) { p.dia = hoje; ganhou = premio; din += premio; Som::dinheiro(true); }
}
std::string Passatempos::salvo() const { bool tem = false; for (const auto &p : placar) tem |= p.vitorias + p.derrotas > 0; if (!tem) return {}; std::string s; char b[48]; for (const auto &p : placar) { std::snprintf(b, sizeof b, "%d:%d:%d;", p.vitorias, p.derrotas, p.dia); s += b; } return s; }
void Passatempos::abrirSalvo(const std::string &s) { std::size_t p = 0; for (auto &q : placar) { q = {}; int v, d, dd; if (p >= s.size() || std::sscanf(s.c_str() + p, "%d:%d:%d", &v, &d, &dd) != 3) return; q.vitorias = std::max(0, v); q.derrotas = std::max(0, d); q.dia = dd; const auto e = s.find(';', p); if (e == std::string::npos) return; p = e + 1; } }

void Passatempos::apertar(int id, float &din) {
  switch (id) {
  case B_FECHAR: if (tela == MENU) fechar(); else tela = MENU; break; case B_MENU: tela = MENU; break; case B_SINUCA: comecar(J_SINUCA, din); break; case B_TRUCO: comecar(J_TRUCO, din); break; case B_DE_NOVO: comecar(tela == TRUCO ? J_TRUCO : J_SINUCA, din); break;
  case B_TACAR: if (sinuca.fase != Sinuca::MIRA) break; if (!oscila) { oscila = true; fase = 0; } else { oscila = false; sinuca.tacar(ang, forca); } break;
  case B_MENOS: ang -= 0.006f; break; case B_MAIS: ang += 0.006f; break;
  case B_PEDIR: truco.pedir(); break; case B_CORRE: truco.responder(0); break; case B_ACEITA: truco.responder(1); break; case B_AUMENTA: truco.responder(2); break; case B_JOGA_ONZE: truco.onze(true); break; case B_CORRE_ONZE: truco.onze(false); break;
  default: if (id >= B_CARTA && truco.jogar(id - B_CARTA)) Som::batida(0.06f); }
}

void Passatempos::entrada(const Entrada &e, float dt, float &din) {
  if (!aberto()) return; if (tela != telaAntes) { telaAntes = tela; foco = -1; if (e.clicou || e.ok) return; } // o toque que abriu a tela não aperta nela
  if (e.voltar) { apertar(B_FECHAR, din); return; }
  int id = B_NADA; for (int k = 0; k < n; ++k) if (CheckCollisionPointRec(e.m, bt[k].r)) { if (e.clicou) id = bt[k].id; else if (e.segura && (bt[k].id == B_MENOS || bt[k].id == B_MAIS)) ang += (bt[k].id == B_MAIS ? 0.35f : -0.35f) * dt; }
  if (e.passo && n) foco = (foco < 0 ? (e.passo > 0 ? 0 : n - 1) : (foco + e.passo + n) % n); if (e.ok) id = tela == SINUCA && foco < 0 ? int(B_TACAR) : foco >= 0 && foco < n ? bt[foco].id : id;
  if (tela == SINUCA) {
    if (sinuca.fase == Sinuca::MIRA) {
      ang += e.gira * dt * 0.9f; const float s = escala(); const Rectangle perto{mesa.x - 14, mesa.y - 14, mesa.width + 28, mesa.height + 28};
      if (e.segura && s > 1 && CheckCollisionPointRec(e.m, perto) && !puxando) { const float dx = (e.m.x - mesa.x) / s - sinuca.x[0], dy = (e.m.y - mesa.y) / s - sinuca.y[0]; if (std::hypot(dx, dy) > 0.04f) ang = std::atan2(dy, dx); }
      if (e.clicou && CheckCollisionPointRec(e.m, barra)) { puxando = true; oscila = false; }
      if (puxando) { const float v = std::clamp((e.m.x - barra.x) / std::max(1.f, barra.width), 0.f, 1.f); if (e.segura || e.clicou) forca = v; else { puxando = false; if (forca > 0.04f) sinuca.tacar(ang, forca); } } // arrastar a barra e soltar dá a tacada
      if (oscila) { fase += dt * 0.9f; const float u = std::fmod(fase, 2.f); forca = 0.05f + 0.95f * (u < 1 ? u : 2 - u); }
    } else { oscila = puxando = false; }
    sinuca.update(dt); if (sinuca.bateu) Som::batida(0.05f); if (sinuca.caiu) Som::batida(0.12f); sinuca.bateu = sinuca.caiu = false; if (sinuca.fase == Sinuca::ACABOU) fim(J_SINUCA, sinuca.venceu == 0, din);
  } else if (tela == TRUCO) { truco.update(dt); if (truco.fase == Truco::ACABOU) fim(J_TRUCO, truco.venceu == 0, din); }
  if (id != B_NADA) apertar(id, din);
}

void Passatempos::botao(const Hud::Fontes &f, Rectangle r, const char *t, int id, Color c, float tam, bool ativo) {
  DrawRectangleRounded(r, 0.2f, 6, ativo ? c : Color{40, 43, 52, 255}); if (n < 16 && foco == n && ativo) DrawRectangleRoundedLinesEx(r, 0.2f, 6, 2, OURO);
  float s = tam; const float l = Hud::largura(f.bold, t, s); if (l > r.width - 12) s *= (r.width - 12) / l; Hud::texto(f.bold, t, r.x + (r.width - Hud::largura(f.bold, t, s)) * 0.5f, r.y + (r.height - s) * 0.5f, s, ativo ? WHITE : FRACO, false); if (ativo && n < 16) bt[n++] = {r, id};
}

void Passatempos::desenharSinuca(const Hud::Fontes &f, Rectangle r, float e, bool toque) {
  const float hb = 46 * e, vao = 8 * e, borda = 12 * e, sobraH = r.height - 3 * vao - 2 * hb - 26 * e; const float s = std::min((r.width - 2 * borda) / Sinuca::C, (sobraH - 2 * borda) / Sinuca::L);
  mesa = {r.x + (r.width - s * Sinuca::C) * 0.5f, r.y + 24 * e + borda, s * Sinuca::C, s * Sinuca::L}; const auto px = [&](float x, float y) { return Vector2{mesa.x + x * s, mesa.y + y * s}; };
  DrawRectangleRounded({mesa.x - borda, mesa.y - borda, mesa.width + 2 * borda, mesa.height + 2 * borda}, 0.06f, 8, MADEIRA); DrawRectangleRec(mesa, PANO); DrawLineEx(px(0.5f, 0), px(0.5f, 1), 1, Color{255, 255, 255, 40});
  for (int k = 0; k < 6; ++k) DrawCircleV(px(Sinuca::bocaX(k), Sinuca::bocaY(k)), Sinuca::BOCA * s, Color{10, 12, 12, 255});
  const bool minha = sinuca.fase == Sinuca::MIRA;
  if (minha) { const auto m = sinuca.mirar(ang); DrawLineEx(px(sinuca.x[0], sinuca.y[0]), px(m.x, m.y), 1.5f, Color{255, 255, 255, 170}); DrawCircleLinesV(px(m.x, m.y), Sinuca::R * s, Color{255, 255, 255, 200});
    if (m.bola > 0) { const bool certa = sinuca.faltam(0) == 0 ? m.bola == Sinuca::PRETA : Sinuca::lado(m.bola) == 0; const auto b = std::size_t(m.bola); DrawLineEx(px(sinuca.x[b], sinuca.y[b]), px(sinuca.x[b] + m.dx * 0.28f, sinuca.y[b] + m.dy * 0.28f), 2, certa ? Color{130, 240, 150, 220} : Color{250, 120, 110, 220}); }
    const float c = std::cos(ang), q = std::sin(ang), de = Sinuca::R * 1.6f + forca * 0.22f; DrawLineEx(px(sinuca.x[0] - c * de, sinuca.y[0] - q * de), px(sinuca.x[0] - c * (de + 0.75f), sinuca.y[0] - q * (de + 0.75f)), std::max(3.f, 0.022f * s), Color{214, 168, 104, 255}); }
  for (int b = Sinuca::N - 1; b >= 0; --b) if (const auto q = std::size_t(b); !sinuca.fora[q]) { const Vector2 p = px(sinuca.x[q], sinuca.y[q]); const float R = Sinuca::R * s; DrawCircleV({p.x + R * 0.2f, p.y + R * 0.3f}, R, Color{0, 0, 0, 80}); DrawCircleV(p, R, Sinuca::lado(b) == 1 ? BOLAS[0] : BOLAS[q]);
      if (Sinuca::lado(b) == 1) DrawRectangleRec({p.x - R * 0.86f, p.y - R * 0.45f, R * 1.72f, R * 0.9f}, BOLAS[q]); DrawCircleV({p.x - R * 0.3f, p.y - R * 0.35f}, R * 0.22f, Color{255, 255, 255, 150}); }
  Hud::texto(f.bold, TextFormat("Você: lisas (%d)", sinuca.faltam(0)), mesa.x - borda, r.y, 15 * e, sinuca.vez == 0 ? OURO : FRACO, false); const char *d = TextFormat("Zeca: listradas (%d)", sinuca.faltam(1)); Hud::texto(f.bold, d, mesa.x + mesa.width + borda - Hud::largura(f.bold, d, 15 * e), r.y, 15 * e, sinuca.vez == 1 ? OURO : FRACO, false);
  if (sinuca.tRecado > 0) { const float l = Hud::largura(f.bold, sinuca.recado, 16 * e) + 22 * e; DrawRectangleRounded({mesa.x + (mesa.width - l) * 0.5f, mesa.y + 8 * e, l, 28 * e}, 0.4f, 6, Color{10, 12, 18, 220}); Hud::texto(f.bold, sinuca.recado, mesa.x + (mesa.width - l) * 0.5f + 11 * e, mesa.y + 14 * e, 16 * e, WHITE, false); }
  const float y1 = std::min(mesa.y + mesa.height + borda + vao, r.y + r.height - 2 * hb - vao), x0 = r.x, w = r.width; barra = {x0 + 62 * e, y1, w - 124 * e, hb};
  botao(f, {x0, y1, 54 * e, hb}, "<", B_MENOS, CINZA, 20 * e, minha); botao(f, {x0 + w - 54 * e, y1, 54 * e, hb}, ">", B_MAIS, CINZA, 20 * e, minha);
  DrawRectangleRounded(barra, 0.25f, 6, Color{40, 44, 54, 255}); if (forca > 0.01f && minha) DrawRectangleRounded({barra.x + 3, barra.y + 3, std::max(10.f, (barra.width - 6) * forca), barra.height - 6}, 0.25f, 6, ColorLerp(Color{60, 170, 100, 255}, Color{216, 70, 50, 255}, forca));
  const char *t = !minha ? sinuca.fase == Sinuca::PENSANDO ? "Zeca está mirando..." : "..." : toque ? "Força: arraste e solte" : "Força: arraste e solte, ou aperte Tacar duas vezes"; float tb = 15 * e; if (const float l = Hud::largura(f.reg, t, tb); l > barra.width - 16) tb *= (barra.width - 16) / l; Hud::texto(f.reg, t, barra.x + (barra.width - Hud::largura(f.reg, t, tb)) * 0.5f, barra.y + (hb - tb) * 0.5f, tb, CLARO);
  botao(f, {x0, y1 + hb + vao, w, hb}, oscila ? "Agora!" : "Tacar", B_TACAR, VERDE, 17 * e, minha);
}

void Passatempos::desenharTruco(const Hud::Fontes &f, Rectangle r, float e) {
  const Truco &t = truco; const float hb = 46 * e, vao = 8 * e, hc = std::min(std::clamp((r.height - hb - 5 * vao - 26 * e) / 2.7f, 54.f, 150.f * e), (r.width - 70 * e) / 2.45f), wc = hc * 0.7f, cx = r.x + r.width * 0.5f; DrawRectangleRounded(r, 0.03f, 6, Color{26, 84, 62, 255});
  Hud::texto(f.bold, TextFormat("Você %d", t.pontos[0]), r.x + 10 * e, r.y + 6 * e, 17 * e, OURO, false); const char *d = TextFormat("Zeca %d", t.pontos[1]); Hud::texto(f.bold, d, r.x + r.width - 10 * e - Hud::largura(f.bold, d, 17 * e), r.y + 6 * e, 17 * e, OURO, false);
  const char *v = TextFormat("Vale %d", t.vale); Hud::texto(f.bold, v, cx - Hud::largura(f.bold, v, 15 * e) * 0.5f, r.y + 7 * e, 15 * e, WHITE, false);
  const float he = hc * 0.7f, we = wc * 0.7f, y1 = r.y + 28 * e, yb = r.y + r.height - hb - vao, y3 = yb - vao - hc, y2 = (y1 + he + y3 - hc) * 0.5f; const auto xm = [&](int k) { return cx + (float(k) - 1) * (wc + vao) - wc * 0.5f; };
  for (int k = 0; k < 3; ++k) { if (t.mao[1][std::size_t(k)] >= 0) carta(f, {cx + (float(k) - 1) * (we + vao) - we * 0.5f, y1, we, he}, -1); }
  carta(f, {r.x + 10 * e, y1, we, he}, t.vira); Hud::texto(f.reg, "vira", r.x + 10 * e, y1 + he + 3 * e, 12 * e, CLARO, false);
  for (int q = 0; q < 2; ++q) if (t.mesa[std::size_t(q)] >= 0) carta(f, {cx + (q ? vao : -wc - vao), y2, wc, hc}, t.mesa[std::size_t(q)], Truco::valor(t.mesa[std::size_t(q)]) == t.manilha());
  for (int k = 0; k < 3; ++k) { const int q = t.vaza[std::size_t(k)]; const Vector2 p{r.x + r.width - 18 * e - float(2 - k) * 20 * e, y1 + 12 * e}; DrawCircleV(p, 7 * e, q == 0 ? Color{110, 230, 140, 255} : q == 1 ? Color{236, 96, 84, 255} : q == 2 ? Color{230, 210, 90, 255} : Color{0, 0, 0, 90}); }
  if (t.recado[0]) { float tm = 15 * e; float l = Hud::largura(f.bold, t.recado, tm); if (l > r.width - 40 * e) { tm *= (r.width - 40 * e) / l; l = r.width - 40 * e; } const float yy = y2 + (t.mesa[0] < 0 && t.mesa[1] < 0 ? hc * 0.42f : hc - 10 * e); DrawRectangleRounded({cx - l * 0.5f - 10 * e, yy, l + 20 * e, tm + 12 * e}, 0.4f, 6, Color{10, 12, 18, 225}); Hud::texto(f.bold, t.recado, cx - l * 0.5f, yy + 6 * e, tm, WHITE, false); }
  for (int k = 0; k < 3; ++k) if (const int c = t.mao[0][std::size_t(k)]; c >= 0) { const Rectangle q{xm(k), y3, wc, hc}; carta(f, q, c, Truco::valor(c) == t.manilha()); if (t.fase == Truco::JOGAR && n < 16) { if (foco == n) DrawRectangleRoundedLinesEx(q, 0.12f, 6, 4, OURO); bt[n++] = {q, B_CARTA + k}; } else DrawRectangleRounded(q, 0.12f, 6, Color{0, 0, 0, 60}); }
  const float w = r.width - 2 * vao, x = r.x + vao, w3 = (w - 2 * vao) / 3.f, w2 = (w - vao) / 2.f;
  if (t.fase == Truco::RESPONDER) { botao(f, {x, yb, w3, hb}, "Correr", B_CORRE, VERM, 16 * e); botao(f, {x + w3 + vao, yb, w3, hb}, "Aceitar", B_ACEITA, VERDE, 16 * e); botao(f, {x + 2 * (w3 + vao), yb, w3, hb}, t.pedido < 12 ? TextFormat("Pedir %s", Truco::nome(Truco::proximo(t.pedido))) : "Já é doze", B_AUMENTA, AZUL, 16 * e, t.pedido < 12); }
  else if (t.fase == Truco::ONZE) { botao(f, {x, yb, w2, hb}, "Jogar valendo 3", B_JOGA_ONZE, VERDE, 16 * e); botao(f, {x + w2 + vao, yb, w2, hb}, "Correr", B_CORRE_ONZE, VERM, 16 * e); }
  else { const bool pode = t.fase == Truco::JOGAR && t.podePedir(0); const int px = t.vale < 12 ? Truco::proximo(t.vale) : 12; botao(f, {x, yb, w, hb}, t.fase == Truco::ELE || t.fase == Truco::ESPERA ? "Vez do Zeca..." : TextFormat("Pedir %s (vale %d)", Truco::nome(px), px), B_PEDIR, AZUL, 16 * e, pode); }
}

void Passatempos::desenhar(const Hud::Fontes &f, float W, float H, float din, bool toque) {
  if (!aberto()) return; n = 0; const float e = std::clamp(std::min(W / 700.f, H / 390.f), 0.9f, 1.7f), m = 10 * e, hc = 42 * e; DrawRectangleRec({0, 0, W, H}, Color{16, 13, 12, 246}); DrawRectangleRec({0, 0, W, hc}, Color{46, 30, 22, 255});
  Hud::texto(f.bold, tela == SINUCA ? "Sinuca" : tela == TRUCO ? "Truco" : "Passatempos do bar", m, (hc - 20 * e) * 0.5f, 20 * e, OURO, false); const char *d = TextFormat("%s", Hud::reais(din)); Hud::texto(f.bold, d, W - 58 * e - Hud::largura(f.bold, d, 16 * e), (hc - 16 * e) * 0.5f, 16 * e, Color{120, 220, 130, 255}, false); botao(f, {W - 50 * e, 0, 50 * e, hc}, "X", B_FECHAR, CINZA, 18 * e);
  const float larg = std::min(W - 2 * m, 900 * e); Rectangle r{(W - larg) * 0.5f, hc + m, larg, H - hc - 2 * m}; const bool fimS = tela == SINUCA && sinuca.fase == Sinuca::ACABOU, fimT = tela == TRUCO && truco.fase == Truco::ACABOU;
  if (tela == SINUCA) desenharSinuca(f, r, e, toque); else if (tela == TRUCO) { r.width = std::min(r.width, 560 * e); r.x = (W - r.width) * 0.5f; desenharTruco(f, r, e); }
  else {
    float y = r.y + Hud::quebrar(f.reg, TextFormat("O Zeca está sempre por aqui. A ficha custa %s. A primeira vitória do dia em cada jogo vale %s.", Hud::reais(ficha), Hud::reais(premio)), r.x, r.y, r.width, 15 * e, CLARO) + 12 * e; const bool pode = din >= ficha; static constexpr const char *T[] = {"Sinuca", "Truco"}, *S[] = {"Mate as quatro lisas e depois a preta", "Paulista, até 12 pontos, com blefe e tudo"};
    for (int k = 0; k < JOGOS; ++k) { const auto &p = placar[std::size_t(k)]; botao(f, {r.x, y, r.width, 56 * e}, T[k], B_SINUCA + k, k ? AZUL : VERDE, 20 * e, pode); y += 60 * e; Hud::texto(f.reg, TextFormat("%s · %d vitórias, %d derrotas", S[k], p.vitorias, p.derrotas), r.x + 4, y, 13 * e, FRACO, false); y += 28 * e; }
    if (!pode) Hud::texto(f.bold, "Você não tem dinheiro para a ficha", r.x, y, 15 * e, Color{250, 130, 110, 255}, false);
  }
  if (fimS || fimT) { // resultado por cima: só estes dois botões (e o X) valem
    n = 1; const bool venci = fimS ? sinuca.venceu == 0 : truco.venceu == 0; const float w = std::min(W - 30, 380 * e), h = 150 * e, x = (W - w) * 0.5f, y = (H - h) * 0.5f, lb = (w - 38 * e) * 0.5f; DrawRectangleRec({0, hc, W, H - hc}, Color{0, 0, 0, 120}); DrawRectangleRounded({x, y, w, h}, 0.08f, 8, Color{20, 24, 34, 250}); Hud::texto(f.bold, venci ? "Você ganhou!" : "O Zeca ganhou", x + 14 * e, y + 12 * e, 22 * e, venci ? OURO : CLARO, false);
    Hud::quebrar(f.reg, venci ? ganhou > 0 ? TextFormat("Prêmio de hoje: %s", Hud::reais(ganhou)) : "O prêmio de hoje já foi seu. Valeu a partida!" : "Quer a revanche?", x + 14 * e, y + 46 * e, w - 28 * e, 15 * e, CLARO); botao(f, {x + 14 * e, y + h - 58 * e, lb, 46 * e}, TextFormat("De novo (%s)", Hud::reais(ficha)), B_DE_NOVO, VERDE, 16 * e, din >= ficha); botao(f, {x + 24 * e + lb, y + h - 58 * e, lb, 46 * e}, "Sair da mesa", B_MENU, CINZA, 16 * e);
  }
}
