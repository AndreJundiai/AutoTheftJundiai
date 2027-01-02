#include "ui/HudJogo.hpp"
#include "ui/Escala.hpp"
#include "ui/Minimapa.hpp"
#include "ui/Toque.hpp"
#include "physics/Physics.hpp"
#include "game/Player.hpp"
#include "game/Vehicle.hpp"
#include "game/EnterExit.hpp"
#include "game/Missions.hpp"
#include "game/Taxi.hpp"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include "game/NamedNpcs.hpp"
#include "map/Streamer.hpp"
#include "ai/Traffic.hpp"
#include "ai/Peds.hpp"
#include "ai/RoadGraph.hpp"
#include "render/Timecyc.hpp"
#include "platform/Plataforma.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace HudJogo {
namespace {
Rectangle opRet[4]; int nOp = 0; // cartões das opções no último quadro (toque)
Caixa cx_[40]; int nCx = 0; // o que foi desenhado no último quadro (teste: nada em cima de nada)
void marca(const char *nome, float x, float y, float w, float h) { if (nCx < 40) cx_[nCx++] = {nome, {x, y, w, h}}; }
void opcao(float x, float y, float w, float h) { if (nOp < 4) opRet[nOp++] = {x, y, w, h}; }

/** Conversa da história: faixas de cinema, nome de quem fala e o texto letra a letra. */
void desenharCena(const Hud::Fontes &fontes, const Missions &m, const Dialogo &d, float W, float H, bool cel, bool toque) {
  const float faixa = H * 0.11f * std::fmin(1.f, (d.linha() == 0 ? d.tempo() * 3.f : 1.f));
  DrawRectangleRec({0, 0, W, faixa}, BLACK); DrawRectangleRec({0, H - faixa, W, faixa}, BLACK);
  static char txt[512];
  const Fala &f = d.atual(); const std::size_t n = std::min(d.revelado(), sizeof txt - 1);
  std::copy_n(f.texto.c_str(), n, txt); txt[n] = 0;
  const float tam = cel ? 17.f : 22.f, tn = cel ? 15.f : 18.f, w = std::fmin(W * 0.78f, 900.f), x = W / 2 - w / 2;
  const float h = Hud::quebrar(fontes.reg, f.texto.c_str(), 0, 0, w - 40, tam, WHITE, false) + tn + 26, y = H - faixa - h - 14;
  Hud::cartao(x, y, w, h, 205);
  const Color cor = f.quem < 0 ? Color{125, 210, 255, 255} : Color{255, 212, 0, 255};
  DrawRectangleRounded({x, y, 5, h}, 1.f, 4, cor);
  Hud::texto(fontes.bold, m.nomeDe(f.quem), x + 20, y + 9, tn, cor, false);
  Hud::quebrar(fontes.reg, txt, x + 20, y + 14 + tn, w - 40, tam, RAYWHITE);
  if (d.completo()) { const char *s = toque ? "E ▶" : "[E] continuar"; Hud::texto(fontes.bold, s, x + w - 16 - Hud::largura(fontes.bold, s, 13), y + 10, 13, Color{200, 200, 200, 220}, false); }
}
}
const Caixa *caixas(int &n) { n = nCx; return cx_; }
int opcaoEm(float x, float y) { for (int k = 0; k < nOp; ++k) if (CheckCollisionPointRec({x, y}, opRet[k])) return k + 1; return 0; }

void desenhar(const Ctx &c) {
  // nomes iguais aos do laço do jogo (o desenho veio de lá sem mudar)
  const Hud::Fontes &fontes = c.fontes; Physics &phys = c.phys; const Player &player = c.player; const EnterExit &ee = c.ee;
  const Streamer *mapa = c.mapa; const Traffic &transito = c.transito; const Peds &pedestres = c.pedestres; const RoadGraph &grafo = c.grafo;
  const Missions &missoes = c.missoes; const Taxi &taxi = c.taxi; const Guia &guia = c.guia; const PlacesIndex &lugaresIdx = c.lugaresIdx;
  const NamedNpcs &npcs = c.npcs; const Wanted &procurado = c.procurado; const Timecyc::Amostra &tc = c.tc; const Toque &toque = c.toque;
  const std::array<bool, 64> &visitado = c.visitado;
  const float hora = c.hora, simT = c.simT, dt = c.dt, dinheiro = c.dinheiro, yaw = c.yaw, marcX = c.marcX, marcZ = c.marcZ, cardT = c.cardT, toastT = c.toastT, guiaTopo = c.guiaTopo;
  const int dia = c.dia, nVisitados = c.nVisitados, cardLugar = c.cardLugar, guiaSel = c.guiaSel, gpsLugar = c.gpsLugar;
  const bool debugHud = c.debugHud, comSombra = c.comSombra, temMissoes = c.temMissoes, temMarc = c.temMarc, guiaAberto = c.guiaAberto;
  const char *toast = c.toast; const char *dialogo = c.dialogo; float &dialogoT = c.dialogoT; char *rua = c.rua; float &ruaT = c.ruaT;
  const Vector3 foco = c.foco;
  const Font &FR = fontes.reg, &FB = fontes.bold;
  const int W = int(Ui::uiW()), H = int(Ui::uiH());
  // celular: layout do JS no celular (hud.css, "pointer: coarse"); PC: layout do JS no PC
  const bool cel = Plataforma::celular();
  nOp = nCx = 0;
  if (temMissoes) if (const Dialogo *d = missoes.cena()) { desenharCena(fontes, missoes, *d, float(W), float(H), cel, toque.on); return; } // cena: só a conversa na tela
  const Vector3 pp = ee.estado == Estado::DIRIGINDO ? ee.carro->position(phys) : player.position();
  const float desceRadio = !cel && ee.estado == Estado::DIRIGINDO ? (W < 800 ? 82.f : 62.f) : 0.f; // no carro a barra do rádio ocupa o alto do centro: relógio e avisos descem
  // relógio (topo, centro): hora do jogo · dia · sol/lua
  {
    const int hh = int(hora), mm = int((hora - hh) * 60.f);
    const char *rel = TextFormat("%02d:%02d  ·  Dia %d", hh, mm, dia);
    const float tr = cel ? 14.f : 19.f, ch = cel ? 24.f : 32.f, y0 = cel ? H - 30.f - ch : 10.f + desceRadio; // celular: embaixo, no centro
    const float lw = Hud::largura(FB, rel, tr) + (cel ? 44 : 58);
    const float cx = cel && ee.estado == Estado::DIRIGINDO ? W / 2.f - 48.f : W / 2.f; // no celular o velocímetro fica à direita dele
    marca("relogio", cx - lw / 2, y0, lw, ch); Hud::cartao(cx - lw / 2, y0, lw, ch, 170);
    Hud::texto(FB, rel, cx - lw / 2 + (cel ? 10 : 14), y0 + (ch - tr) / 2 - 1, tr, RAYWHITE, false);
    const float ix = cx + lw / 2 - (cel ? 15 : 20), iy = y0 + ch / 2;
    if (c.chuva > 0.15f) { // chovendo: nuvem com três pingos
      const Color nuvem{196, 204, 214, 255};
      DrawCircleV({ix - 4.f, iy - 1.f}, 4.2f, nuvem); DrawCircleV({ix + 1.f, iy - 3.5f}, 5.2f, nuvem); DrawCircleV({ix + 5.5f, iy - 0.5f}, 3.8f, nuvem);
      DrawRectangleRec({ix - 4.f, iy - 1.f, 9.5f, 4.2f}, nuvem);
      for (int k = 0; k < 3; ++k) DrawLineEx({ix - 3.5f + k * 4.f, iy + 5.f}, {ix - 5.f + k * 4.f, iy + 9.f}, 1.6f, Color{110, 180, 240, 255});
    } else if (tc.night < 0.5f) { DrawCircleV({ix, iy}, 6.5f, Color{255, 214, 90, 255}); for (int k = 0; k < 8; ++k) { const float a = k * 0.785f; DrawLineEx({ix + std::cos(a) * 8.5f, iy + std::sin(a) * 8.5f}, {ix + std::cos(a) * 11.f, iy + std::sin(a) * 11.f}, 1.6f, Color{255, 214, 90, 255}); } }
    else { DrawCircleV({ix, iy}, 7.f, Color{230, 232, 240, 255}); DrawCircleV({ix + 3.5f, iy - 2.5f}, 6.f, Color{18, 20, 24, 255}); }
  }
  // PC em janela estreita: a barra do rádio (até ~230 do meio) encosta nas estrelas, que descem para baixo dela
  const bool estreito = !cel && W < 900; const float dDir = !cel && ee.estado == Estado::DIRIGINDO && W < 800 ? 82.f : 0.f; constexpr float ZONA_DIR = 186.f; // largura das estrelas, do dinheiro e da vida
  // procurado (estrelas) e dinheiro (topo, direita)
  for (int st = 0; st < 5; ++st) {
    const float er = cel ? 9.5f : 13.f, sx = cel ? W - 18 - er - (4 - st) * 24.f : W - 156 + st * 30.f, sy = (cel ? 28.f : 30.f) + dDir;
    Hud::estrela(sx + 1.5f, sy + 1.5f, er, Color{0, 0, 0, 110});
    const bool on = st < procurado.level, pisca = on && c.procurando && int(simT * 3) % 2;
    Hud::estrela(sx, sy, er, on ? (pisca ? Color{120, 112, 80, 255} : Color{255, 212, 0, 255}) : Color{40, 42, 46, 200});
  }
  { const char *rs = Hud::reais(dinheiro); const float tm = cel ? 22.f : 30.f; Hud::texto(FB, rs, W - (cel ? 18 : 22) - Hud::largura(FB, rs, tm), (cel ? 44.f : 52.f) + dDir, tm, Color{120, 214, 96, 255}); }
  const bool comFome = c.fome < 50.f;
  { // vida: barra embaixo do dinheiro (vermelha quando baixa)
    const float bw = cel ? 110.f : 150.f, bh = cel ? 7.f : 9.f, bx = W - (cel ? 18 : 22) - bw, by = (cel ? 90.f : 112.f) + dDir; // abaixo da linha do FPS/F3
    const float v = std::fmax(0.f, std::fmin(1.f, c.vida / 100.f));
    DrawRectangleRounded({bx - 2, by - 2, bw + 4, bh + 4}, 0.5f, 6, Color{0, 0, 0, 150});
    DrawRectangleRounded({bx, by, bw * v, bh}, 0.5f, 6, v < 0.3f ? Color{226, 64, 52, 255} : Color{232, 88, 96, 255});
    if (comFome) { // barriga: só aparece quando está na hora de comer
      const float fy = by + bh + (cel ? 4.f : 7.f), f = std::fmax(0.f, c.fome / 100.f), tm = cel ? 11.f : 13.f; DrawRectangleRounded({bx - 2, fy - 2, bw + 4, bh}, 0.5f, 6, Color{0, 0, 0, 150});
      DrawRectangleRounded({bx, fy, bw * f, bh - 4}, 0.5f, 6, c.fome <= 0.5f && int(simT * 2) % 2 ? Color{120, 70, 20, 255} : Color{240, 160, 60, 255}); Hud::texto(FB, "fome", bx - 8 - Hud::largura(FB, "fome", tm), fy - tm * 0.4f, tm, Color{255, 196, 120, 255});
    }
  }
  if (c.divida > 0.5f) { const char *q = TextFormat("dívida %s", Hud::reais(c.divida)); const float tm = cel ? 11.f : 13.f; Hud::texto(FB, q, W - (cel ? 18 : 22) - Hud::largura(FB, q, tm), (cel ? 72.f : comFome ? 142.f : 126.f) + dDir, tm, Color{255, 140, 110, 255}); }
  // PC: abaixo do quadro da missão (62 de altura) e das opções; senão o aviso da polícia e o nome do lugar ficam atrás dele
  const float fimDir = cel ? 0.f : 127.f + dDir + (comFome ? 16.f : 0.f) + (c.divida > 0.5f ? 18.f : 0.f); // fim da coluna da direita: os cartões começam abaixo dela
  if (!cel) marca("dinheiro e vida", W - ZONA_DIR + 8.f, 14.f + dDir, ZONA_DIR - 8.f, fimDir - 18.f - dDir);
  const char *tiPc = missoes.terminou() ? "FIM — Resenha Jundiaí" : temMissoes ? TextFormat("Missão %d/%d · %s", std::min(missoes.missao() + 1, missoes.total()), missoes.total(), missoes.titulo()) : "";
  const float yMis = 50.f + desceRadio, misMax = estreito ? W - 14.f - ZONA_DIR : W - 2.f * ZONA_DIR; float misTw = 0, misW = 0, misH = 0, misX = 0;
  if (!cel && temMissoes) { // o cartão da missão nunca entra na coluna do dinheiro: texto comprido quebra a linha
    misTw = std::fmin(misMax - 40.f, std::fmax(Hud::largura(FB, tiPc, 20), Hud::largura(FR, missoes.objetivo(), 16)) + 1.f); misW = misTw + 40.f;
    misH = Hud::quebrar(FB, tiPc, 0, 0, misTw, 20, WHITE, false) + Hud::quebrar(FR, missoes.objetivo(), 0, 0, misTw, 16, WHITE, false) + 17.f; misX = estreito ? 14.f : W / 2.f - misW / 2.f;
  }
  const float lo0 = !cel && !missoes.opcoes().empty() ? [&] { float l = 600; for (const auto &o : missoes.opcoes()) l = std::fmax(l, Hud::largura(FR, o.c_str(), 18) + 28); return std::fmin(W - 40.f, l); }() : 0.f;
  const float yOp = std::fmax(yMis + misH + 10.f, lo0 * 0.5f > W * 0.5f - ZONA_DIR ? fimDir + 4.f : 0.f);
  const float desceMissao = desceRadio + (!cel && temMissoes ? (lo0 > 0 ? yOp - yMis + 40.f * float(missoes.opcoes().size()) : misH + 6.f) : 0.f);
  if (c.avisoPolicia) { // o que a polícia está fazendo (topo, centro)
    const float tm = cel ? 13.f : 16.f, lw = Hud::largura(FB, c.avisoPolicia, tm) + 26, xp = (cel && ee.estado != Estado::DIRIGINDO ? W * 0.66f : W * 0.5f) - lw * 0.5f, yp = c.lugarDentro ? (cel ? 96.f : 104.f + desceMissao) : cel ? (ee.estado == Estado::DIRIGINDO ? 88.f : 18.f) : 50.f + desceMissao;
    marca("policia", xp, yp, lw, tm + 14); DrawRectangleRounded({xp, yp, lw, tm + 14}, 0.4f, 6, Color{20, 34, 70, 215}); DrawRectangleRec({xp + 8, yp + tm + 10, lw - 16, 2}, int(simT * 3) % 2 ? Color{230, 60, 60, 255} : Color{70, 120, 255, 255});
    Hud::texto(FB, c.avisoPolicia, xp + 13, yp + 6, tm, WHITE, false);
  }
  // nome do lugar em que o jogador entrou (prédio explorável)
  if (c.lugarDentro) {
    const float tp = cel ? 15.f : 18.f, ts = cel ? 11.f : 13.f, lw = std::fmax(Hud::largura(FB, c.lugarDentro, tp), c.tipoDentro ? Hud::largura(FR, c.tipoDentro, ts) : 0.f) + 36, yp = cel ? 52.f : 50.f + desceMissao;
    marca("lugar", W / 2.f - lw / 2, yp, lw, tp + (c.tipoDentro ? ts + 20 : 15)); Hud::cartao(W / 2.f - lw / 2, yp, lw, tp + (c.tipoDentro ? ts + 20 : 15), 190);
    Hud::textoCentro(FB, c.lugarDentro, W / 2.f, yp + 7, tp, Color{255, 212, 0, 255});
    if (c.tipoDentro) Hud::textoCentro(FR, c.tipoDentro, W / 2.f, yp + 11 + tp, ts, LIGHTGRAY);
  }
  // painel de depuração (F3)
  if (debugHud) {
    const char *est = ee.estado == Estado::APE ? "a pé" : ee.estado == Estado::ENTRANDO ? "entrando no carro" : ee.estado == Estado::DIRIGINDO ? "dirigindo" : "saindo do carro";
    Hud::cartao(14, 56, 430, 110, 190);
    Hud::texto(FB, "Resenha Jundiaí · depuração", 26, 64, 17, Color{255, 212, 0, 255}, false);
    Hud::texto(FR, TextFormat("Estado: %s   Velocidade: %.0f km/h", est, ee.estado == Estado::DIRIGINDO ? std::fabs(ee.carro->speed(phys)) * 3.6f : player.speed * 3.6f), 26, 88, 15, RAYWHITE, false);
    if (mapa) Hud::texto(FR, TextFormat("Mapa: %d blocos · %d prédios · %d ruas · baixando %d", mapa->chunks(), mapa->buildings(), mapa->roads(), mapa->pending()), 26, 108, 14, Color{190, 230, 190, 255}, false);
    if (mapa) Hud::texto(FR, TextFormat("trânsito %d (polícia %d) · pedestres %d · sombra %s", transito.active(), transito.police(), pedestres.active(), comSombra ? "sim" : "não"), 26, 128, 14, Color{200, 200, 200, 255}, false);
    Hud::texto(FR, "E entrar/sair · WASD · Shift correr · Espaço freio e pulo · C abaixar · X soco · Z chute · Q empurrão · T táxi · G Guia · H buzina · V câmera do carro · roda do mouse: zoom", 26, 146, 13, LIGHTGRAY, false);
  }
  const float fimMeio = cel ? 0.f : 50.f + desceMissao + (c.lugarDentro ? 58.f : 0.f) + (c.avisoPolicia ? 38.f : 0.f); // fim do que está no alto, no centro
  float yEsq = debugHud ? 176.f : 56.f; if (!cel && (temMissoes || c.lugarDentro || c.avisoPolicia) && (estreito || (misW > 0 && misX < 360.f))) yEsq = std::fmax(yEsq, fimMeio);
  if (cel && temMissoes) { // #mission do JS: max 46vw, borda amarela à esquerda, título 15, objetivo 14
    const char *ti = missoes.terminou() ? "FIM — Resenha Jundiaí" : TextFormat("Missão %d/%d — %s", std::min(missoes.missao() + 1, missoes.total()), missoes.total(), missoes.titulo());
    const float mw = std::fmin(460.f, W * 0.46f), tw = mw - 28;
    const float h1 = Hud::quebrar(FB, ti, 0, 0, tw, 15, WHITE, false), h2 = Hud::quebrar(FR, missoes.objetivo(), 0, 0, tw, 14, WHITE, false);
    const float mh = h1 + h2 + 16;
    marca("missao", 18, 16, mw, mh); Hud::cartao(18, 16, mw, mh, 140);
    DrawRectangleRounded({18, 16, 4, mh}, 1.f, 4, Color{255, 212, 0, 255});
    Hud::quebrar(FB, ti, 32, 22, tw, 15, Color{255, 212, 0, 255});
    Hud::quebrar(FR, missoes.objetivo(), 32, 24 + h1, tw, 14, RAYWHITE);
    yEsq = 16 + mh + 8;
    const auto &op = missoes.opcoes();
    for (std::size_t k = 0; k < op.size(); ++k) {
      const float oh = Hud::quebrar(FR, op[k].c_str(), 0, 0, tw, 14, WHITE, false) + 12;
      Hud::cartao(18, yEsq, mw, oh, 175); opcao(18, yEsq, mw, oh); Hud::quebrar(FR, op[k].c_str(), 32, yEsq + 6, tw, 14, Color{255, 230, 160, 255}); yEsq += oh + 6;
    }
  }
  // táxi e destino (esquerda, topo)
  if (taxi.linha()[0]) { const float tw = std::min(cel ? W * 0.42f : W * 0.5f - 40.f, Hud::largura(FR, taxi.linha(), 16) + 2), th = Hud::quebrar(FR, taxi.linha(), 0, 0, tw, 16, WHITE, false) + 11; marca("taxi", 14, yEsq, tw + 28, th); Hud::cartao(14, yEsq, tw + 28, th, 180); Hud::quebrar(FR, taxi.linha(), 28, yEsq + 6, tw, 16, Color{255, 240, 120, 255}); yEsq += th + 8; }
  if (c.trabalho[0]) { const float tw = std::min(W * 0.42f, Hud::largura(FR, c.trabalho, 15) + 2), th = Hud::quebrar(FR, c.trabalho, 0, 0, tw, 15, WHITE, false) + 12; marca("trabalho", 14, yEsq, tw + 28, th); Hud::cartao(14, yEsq, tw + 28, th, 180); Hud::quebrar(FR, c.trabalho, 28, yEsq + 6, tw, 15, Color{160, 235, 190, 255}); yEsq += th + 8; }
  if (temMarc) { const char *d = TextFormat("Destino: %.0f m", std::hypot(marcX - pp.x, marcZ - pp.z)); const float lw = Hud::largura(FR, d, 16) + 28; marca("destino", 14, yEsq, lw, 30); Hud::cartao(14, yEsq, lw, 30, 180); Hud::texto(FR, d, 28, yEsq + 6, 16, Color{255, 200, 120, 255}, false); yEsq += 38; }
  // missão: título + objetivo (topo, centro, abaixo do relógio)
  if (temMissoes && (missoes.terminou() ? missoes.telaFinal() : !cel)) {
    if (!cel) {
      marca("missao", misX, yMis, misW, misH); Hud::cartao(misX, yMis, misW, misH, 185); const float cxM = misX + misW / 2.f, h1 = Hud::quebrar(FB, tiPc, 0, 0, misTw, 20, WHITE, false);
      if (h1 < 30.f) Hud::textoCentro(FB, tiPc, cxM, yMis + 7, 20, Color{255, 212, 0, 255}); else Hud::quebrar(FB, tiPc, misX + 20, yMis + 7, misTw, 20, Color{255, 212, 0, 255});
      if (Hud::largura(FR, missoes.objetivo(), 16) <= misTw) Hud::textoCentro(FR, missoes.objetivo(), cxM, yMis + 9 + h1, 16, RAYWHITE); else Hud::quebrar(FR, missoes.objetivo(), misX + 20, yMis + 9 + h1, misTw, 16, RAYWHITE);
    }
    const auto &op = missoes.opcoes();
    for (std::size_t k = 0; !cel && k < op.size(); ++k) { const float y = yOp + float(k) * 40.f; marca("opcao", W / 2.f - lo0 / 2, y, lo0, 34); Hud::cartao(W / 2.f - lo0 / 2, y, lo0, 34, 190); opcao(W / 2.f - lo0 / 2, y, lo0, 34); Hud::texto(FR, op[k].c_str(), W / 2.f - lo0 / 2 + 14, y + 7, 18, Color{255, 230, 160, 255}, false); }
    if (missoes.terminou()) { // tela final
      const int final = missoes.decisao("dono_da_cidade");
      Hud::cartao(W / 2.f - 290, 130, 580, 220, 215);
      Hud::textoCentro(FB, "Você zerou Resenha Jundiaí!", W / 2.f, 148, 28, Color{255, 212, 0, 255});
      Hud::textoCentro(FR, TextFormat("Tempo: %d min  ·  Ganhou: %s", int(missoes.tempoTotal / 60), Hud::reais(missoes.ganho)), W / 2.f, 200, 18, RAYWHITE);
      Hud::textoCentro(FR, TextFormat("Batidas: %d  ·  Atropelamentos: %d  ·  Prisões: %d", missoes.batidas, missoes.atropelamentos, missoes.prisoes), W / 2.f, 230, 18, RAYWHITE);
      Hud::textoCentro(FR, TextFormat("Lugares do Guia visitados: %d/%d  ·  Corridas de táxi: %d", nVisitados, int(guia.lugares.size()), taxi.corridas), W / 2.f, 260, 18, RAYWHITE);
      Hud::textoCentro(FR, final == 1 ? "A cidade é de todo mundo. Modo livre: continue explorando Jundiaí" : final == 2 ? "A empresa é sua. Modo livre: continue explorando Jundiaí" : "Modo livre: continue explorando Jundiaí", W / 2.f, 306, 16, LIGHTGRAY);
    }
  }
  // celular: os cartões de baixo ficam entre o joystick e os botões
  float yRua = H - 62.f;
  const ToqueUi::FaixaLivre fx = ToqueUi::faixaLivre(H - 230.f, H - 64.f); const float cxLivre = (fx.x0 + fx.x1) / 2.f, larLivre = fx.x1 - fx.x0;
  float cardX = W, cardFim = 0; // o cartão da direita, para as legendas não entrarem nele
  // cartão da direita: ligação da missão ou curiosidade do Guia. No PC começa abaixo da vida, da fome e da dívida, e do que mais estiver no caminho
  const auto yCartao = [&](float cw) { float y = fimDir + 8.f; if (W - cw - 18.f < W / 2.f + std::fmax(misW / 2.f, 170.f)) y = std::fmax(y, fimMeio + 4.f); if (W - cw - 18.f < 380.f) y = std::fmax(y, yEsq + 4.f); return y; };
  if (temMissoes && missoes.ligacaoT > 0) {
    const float cw = cel ? std::fmin(420.f, larLivre) : std::fmin(W - 36.f, 360.f), tt = cel ? 14.f : 16.f, th = Hud::quebrar(FR, missoes.ligacaoTexto(), 0, 0, cw - 32, tt, WHITE, false);
    const float x = cel ? cxLivre - cw / 2 : W - cw - 18, y = cel ? H - 64 - (th + 44) : yCartao(cw);
    cardX = x; cardFim = y + th + 50; marca("ligacao", x, y, cw, th + (cel ? 44 : 50));
    Hud::cartao(x, y, cw, th + (cel ? 44 : 50), 210);
    Hud::texto(FB, TextFormat("Ligação · %s", missoes.ligacaoDe()), x + 16, y + 10, cel ? 15 : 18, Color{125, 230, 110, 255}, false);
    Hud::quebrar(FR, missoes.ligacaoTexto(), x + 16, y + (cel ? 32 : 36), cw - 32, tt, Color{235, 235, 235, 255});
  } else if (cardT > 0 && cardLugar >= 0) {
    const auto &Lg = guia.lugares[std::size_t(cardLugar)];
    const char *rod = TextFormat("(%d/%d lugares de Jundiaí visitados)", nVisitados, int(guia.lugares.size()));
    const float cw = cel ? std::fmin(420.f, larLivre) : std::fmin(W - 36.f, 330.f), t1 = Hud::quebrar(FB, Lg.nome.c_str(), 0, 0, cw - 54, 18, WHITE, false), t2 = Hud::quebrar(FR, Lg.texto.c_str(), 0, 0, cw - 32, 15, WHITE, false);
    const float ch = t1 + t2 + 46, x = cel ? cxLivre - cw / 2 : W - cw - 18, y = cel ? H - 64 - ch : yCartao(cw);
    cardX = x; cardFim = y + ch; marca("curiosidade", x, y, cw, ch);
    Hud::cartao(x, y, cw, ch, 215);
    DrawCircleV({x + 22, y + 20}, 6.5f, Color{226, 60, 52, 255}); Hud::tri({x + 16.5f, y + 22}, {x + 22, y + 31}, {x + 27.5f, y + 22}, Color{226, 60, 52, 255}); DrawCircleV({x + 22, y + 20}, 2.4f, WHITE);
    Hud::quebrar(FB, Lg.nome.c_str(), x + 38, y + 10, cw - 54, 18, Color{125, 230, 110, 255});
    Hud::quebrar(FR, Lg.texto.c_str(), x + 16, y + 16 + t1, cw - 32, 15, Color{235, 235, 235, 255});
    Hud::texto(FR, rod, x + 16, y + 20 + t1 + t2, 13, Color{190, 190, 190, 255}, false);
  }
  // PC, parte de baixo: ao lado do minimapa, de baixo para cima — comandos, rua, pergunta ou conversa, aviso e legendas. Cada um começa onde o de baixo acaba
  constexpr float X0 = 240.f; const float larg = W - X0 - 12.f; float yBaixo = H - 42.f;
  const auto meioX = [&](float w) { return std::fmax(X0 + w / 2.f, std::fmin(W / 2.f, W - 12.f - w / 2.f)); };
  const auto caixa = [&](const char *nome, const Font &f, const char *t, float tam, float max, Color cor, unsigned char fundo) { // um texto empilhado; devolve por onde começa o próximo
    float tw = std::fmin(std::fmin(max, larg) - 32.f, Hud::largura(f, t, tam) + 1.f), h = Hud::quebrar(f, t, 0, 0, tw, tam, WHITE, false) + 14.f, x = meioX(tw + 32.f) - tw / 2.f - 16.f;
    if (yBaixo - h - 6.f < cardFim + 4.f && x + tw + 32.f > cardX - 6.f && cardX > X0 + 180.f) { tw = std::fmin(tw, cardX - 6.f - X0 - 32.f); h = Hud::quebrar(f, t, 0, 0, tw, tam, WHITE, false) + 14.f; x = cardX - 6.f - tw - 32.f; } // ao lado do cartão da direita
    yBaixo -= h + 6.f; marca(nome, x, yBaixo, tw + 32.f, h); Hud::cartao(x, yBaixo, tw + 32.f, h, fundo); Hud::quebrar(f, t, x + 16.f, yBaixo + 7.f, tw, tam, cor);
  };
  if (!cel && !guiaAberto) {
    if (c.comandos) { const float tc2 = 14.f, tw = std::fmin(larg - 20.f, Hud::largura(FR, c.comandos, tc2) + 1.f), hc = Hud::quebrar(FR, c.comandos, 0, 0, tw, tc2, WHITE, false) + 10.f, x = meioX(tw + 20.f) - tw / 2.f - 10.f;
      marca("comandos", x, H - 12.f - hc, tw + 20.f, hc); Hud::cartao(x, H - 12.f - hc, tw + 20.f, hc, 190); Hud::quebrar(FR, c.comandos, x + 10.f, H - 8.f - hc, tw, tc2, Color{235, 235, 235, 255}); yBaixo = H - 12.f - hc; }
    if (mapa) { yBaixo -= 24.f; marca("rua", 250, yBaixo, std::fmin(larg, Hud::largura(FB, rua, 20)), 20); }
    yRua = yBaixo;
    char fala[96]; const int perto = ee.estado == Estado::APE && !c.dicaAcao ? npcs.perto(pp.x, pp.z) : -1; if (perto >= 0) std::snprintf(fala, sizeof fala, "[E] Falar com %s", npcs.quem(perto));
    if (dialogoT > 0) { dialogoT -= dt; caixa("conversa", FR, dialogo, 17, 840.f, RAYWHITE, 210); }
    else if (ee.estado == Estado::APE && c.dicaAcao) { if (*c.dicaAcao) caixa("pergunta", FR, c.dicaAcao, 18, 840.f, Color{150, 240, 130, 255}, 200); }
    else if (perto >= 0) caixa("pergunta", FR, fala, 18, 840.f, RAYWHITE, 200);
    if (toastT > 0 && toast[0]) caixa("aviso", FR, toast, 18, 840.f, Color{150, 240, 130, 255}, 200);
    for (int k = 0; k < c.nLegendas; ++k) if (c.legendas[k]) caixa("legenda", FR, c.legendas[k], 16, 560.f, Color{240, 236, 220, 255}, 150); // quem fala fora da tela
  } else if (cel && !guiaAberto && c.nLegendas > 0 && c.legendas[0] && !(temMissoes && (missoes.legenda() || missoes.ligacaoT > 0)) && cardT <= 0 && dialogoT <= 0) { // no toque: uma linha, entre o joystick e os botões
    const float tw = std::fmin(std::fmin(420.f, larLivre) - 24.f, Hud::largura(FR, c.legendas[0], 13) + 1.f), h = Hud::quebrar(FR, c.legendas[0], 0, 0, tw, 13, WHITE, false) + 10.f; marca("legenda", cxLivre - tw / 2 - 12, H - 64 - h, tw + 24, h);
    Hud::cartao(cxLivre - tw / 2 - 12, H - 64 - h, tw + 24, h, 150); Hud::quebrar(FR, c.legendas[0], cxLivre - tw / 2, H - 59 - h, tw, 13, Color{240, 236, 220, 255});
  }
  // legenda: conversa durante a direção (embaixo, no centro)
  if (temMissoes) if (const Dialogo *d = missoes.legenda()) {
    const Fala &f = d->atual(); const char *quem = missoes.nomeDe(f.quem);
    const float tl = cel ? 15.f : 19.f, tn = cel ? 13.f : 15.f, wl = cel ? std::fmin(larLivre, 480.f) : std::fmin(larg, 640.f), xl = cel ? cxLivre : meioX(wl), hl = Hud::quebrar(FR, f.texto.c_str(), 0, 0, wl - 28, tl, WHITE, false) + tn + 16;
    const float yl = cel ? H - 64 - hl : yBaixo - hl - 6.f; marca("historia", xl - wl / 2, yl, wl, hl);
    Hud::cartao(xl - wl / 2, yl, wl, hl, 170);
    Hud::texto(FB, quem, xl - wl / 2 + 14, yl + 7, tn, f.quem < 0 ? Color{125, 210, 255, 255} : Color{255, 212, 0, 255}, false);
    Hud::quebrar(FR, f.texto.c_str(), xl - wl / 2 + 14, yl + 9 + tn, wl - 28, tl, RAYWHITE);
  }
  // aviso rápido (baixo, centro)
  if (cel && toastT > 0 && toast[0]) { // #toast do JS: letra grande no alto, abaixo do cartão da missão
    const float ty = c.lugarDentro ? H * (cardT > 0 || (temMissoes && missoes.ligacaoT > 0) ? 0.3f /* embaixo está o cartão */ : 0.74f) : std::fmax(ee.estado == Estado::DIRIGINDO ? 90.f /* embaixo do rádio */ : H * 0.18f, yEsq + 4);
    const ToqueUi::FaixaLivre ft = ToqueUi::faixaLivre(ty, ty + 48.f); const float lw = std::fmin(std::fmin(W * 0.56f, ft.x1 - ft.x0), Hud::largura(FB, toast, 18)), xt = std::fmax(ft.x0, std::fmin(W / 2.f - lw / 2, ft.x1 - lw)); // dentro de um lugar, embaixo: no alto ficam o nome dele e as falas
    Hud::quebrar(FB, toast, xt, ty, lw + 1, 18, Color{150, 240, 130, 255}, true, true); }
  // diálogo com NPC / convite para falar
  if (!cel) {} // no PC: na pilha de baixo
  else if (dialogoT > 0) {
    dialogoT -= dt;
    const float dw = cel ? std::fmin(420.f, W * 0.42f) : 840.f, dtm = cel ? 14.f : 17.f, dh = Hud::quebrar(FR, dialogo, 0, 0, dw - 32, dtm, WHITE, false) + 22;
    const float dy = cel ? H - 64 - dh : H - 104.f;
    Hud::cartao(W / 2.f - dw / 2, dy, dw, dh, 210); Hud::quebrar(FR, dialogo, W / 2.f - dw / 2 + 16, dy + 10, dw - 32, dtm, RAYWHITE);
  }
  else if (ee.estado == Estado::APE && c.dicaAcao) { if (*c.dicaAcao) { const float tp = cel ? 16.f : 18.f, lw = Hud::largura(FR, c.dicaAcao, tp) + 32, yp = cel ? H * 0.6f : H - 96.f; Hud::cartao(W / 2.f - lw / 2, yp, lw, tp + 16, 200); Hud::textoCentro(FR, c.dicaAcao, W / 2.f, yp + 7, tp, Color{150, 240, 130, 255}); } }
  else if (ee.estado == Estado::APE) { const int k = npcs.perto(pp.x, pp.z); if (k >= 0) { const char *t = TextFormat("[E] Falar com %s", npcs.quem(k)); const float tp = cel ? 16.f : 18.f, lw = Hud::largura(FR, t, tp) + 32, yp = cel ? H * 0.6f : H - 96.f; Hud::cartao(W / 2.f - lw / 2, yp, lw, tp + 16, 200); Hud::textoCentro(FR, t, W / 2.f, yp + 7, tp, RAYWHITE); } }
  // menu do Guia de Jundiaí
  if (guiaAberto) {
    // celular: tela cheia escura (#guia do JS), linhas de 30 px com rolagem; PC: cartão com a descrição embaixo
    const float gy0 = cel ? 74.f : 118.f, gh = cel ? 30.f : 22.f, gfim = cel ? H - 24.f : H - 130.f, gt = cel ? 15.f : 16.f, gx = cel ? 22.f : 70.f;
    DrawRectangle(0, 0, W, H, Color{11, 15, 20, 245}); // tela cheia: nada do jogo atrás da lista nem da descrição
    Hud::texto(FB, TextFormat("Guia de Jundiaí  (%d/%d visitados)", nVisitados, int(guia.lugares.size())), cel ? 22.f : 64.f, cel ? 16.f : 56.f, cel ? 22.f : 24.f, Color{255, 212, 0, 255}, false);
    Hud::texto(FR, toque.on ? "arraste para rolar · toque num lugar para marcar no GPS · GUIA fecha" : "setas escolhem · Enter marca no GPS · G fecha", cel ? 22.f : 64.f, cel ? 46.f : 88.f, cel ? 13.f : 15.f, LIGHTGRAY, false);
    const int t0 = int(guiaTopo);
    for (int i = t0; i < int(guia.lugares.size()); ++i) {
      float lx, lz; const bool ok = lugaresIdx.get(i, lx, lz);
      const float yy = gy0 + (i - t0) * gh;
      if (yy + gh > gfim + 1) break;
      if (cel) DrawRectangleRounded({gx - 8, yy + 1, W - 2 * gx - 50.f, gh - 4}, 0.35f, 6, i == gpsLugar ? Color{255, 140, 26, 60} : Color{255, 255, 255, 18});
      else if (i == guiaSel) DrawRectangleRounded({58, yy - 2, W - 116.f, 22}, 0.4f, 6, Color{255, 212, 0, 40});
      const float ty = cel ? yy + (gh - 4 - gt) / 2 : yy;
      Hud::texto(FR, TextFormat("%s  %s", visitado[std::size_t(i)] ? "✓" : "•", guia.lugares[std::size_t(i)].nome.c_str()), gx, ty, gt, !cel && i == guiaSel ? Color{255, 212, 0, 255} : visitado[std::size_t(i)] ? Color{140, 220, 120, 255} : RAYWHITE, false);
      const char *dd = ok ? TextFormat("%.1f km", std::hypot(lx - pp.x, lz - pp.z) / 1000.f) : lugaresIdx.finished() ? "fora do mapa" : "procurando…";
      Hud::texto(FR, dd, (cel ? W - 2 * gx - 50.f + gx - 16 : W - 90.f) - Hud::largura(FR, dd, gt), ty, gt, Color{200, 200, 200, 255}, false);
    }
    if (!cel) Hud::quebrar(FR, guia.lugares[std::size_t(guiaSel)].texto.c_str(), 64, H - 120.f, W - 140.f, 16, Color{200, 220, 255, 255});
  }
  // minimapa redondo + nome da rua
  const bool guiaTela = guiaAberto; // o Guia ocupa a tela: minimapa, rua e velocímetro saem
  if (!guiaTela && grafo.edges.size() && !c.escondeMinimapa) {
    const float hd = ee.estado == Estado::DIRIGINDO ? std::atan2(ee.carro->forward(phys).x, ee.carro->forward(phys).z) : player.heading;
    if (cel) Minimapa::desenhar(grafo, transito, foco.x, foco.z, yaw, hd, temMarc, marcX, marcZ, simT, W - 14 - 60.f, 104 + 60.f, 60.f, c.pontos, c.nPontos, c.busca, &fontes); // topo, direita, 120 px
    else marca("minimapa", 11, H - 30 - 212.f, 224, 212), Minimapa::desenhar(grafo, transito, foco.x, foco.z, yaw, hd, temMarc, marcX, marcZ, simT, 18 + 105.f, H - 30 - 105.f, 105.f, c.pontos, c.nPontos, c.busca, &fontes);
  }
  if (mapa && !guiaTela) {
    if ((ruaT -= dt) <= 0) { ruaT = 0.5f; const char *n = mapa->nomeRua(foco.x, foco.z); const char *b = mapa->nomeBairro(foco.x, foco.z); if (b) std::snprintf(rua, c.ruaCap, n ? "%s · %s" : "%s", n ? n : b, b); else std::snprintf(rua, c.ruaCap, "%s", n ? n : mapa->nomeCidade()); }
    if (cel) Hud::textoCentro(FB, rua, W / 2.f, H - 8 - 16.f, 14, RAYWHITE); // embaixo, no centro (abaixo do relógio)
    else Hud::texto(FB, rua, 250, yRua, 20, RAYWHITE);
  }
  if (cel && !guiaTela && ee.estado == Estado::DIRIGINDO) { // velocímetro (#speed do JS no celular)
    const char *v = TextFormat("%d", int(std::fabs(ee.carro->speed(phys)) * 3.6f + 0.5f));
    const float vw = Hud::largura(FB, v, 30), uw = Hud::largura(FR, " km/h", 12);
    const float vx = W - 260.f; Hud::texto(FB, v, vx - vw - uw, H - 26 - 34.f, 30, RAYWHITE); Hud::texto(FR, " km/h", vx - uw, H - 26 - 18.f, 12, RAYWHITE);
  }
  // créditos dos dados (pequeno, rodapé)
  Hud::texto(FR, "Mapa © colaboradores do OpenStreetMap · Overture Maps", cel ? 18 : 14, H - (cel ? 10.f : 18.f), cel ? 7 : 11, Color{230, 230, 230, cel ? (unsigned char)120 : (unsigned char)150}, false);
}
}
