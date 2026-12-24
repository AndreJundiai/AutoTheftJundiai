#include "ui/Caderno.hpp"
#include "game/Moradores.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
using namespace Fofoca;

namespace {
constexpr Color CREME{255, 244, 214, 255}, AMARELO{255, 212, 0, 255}, VERDE{130, 224, 140, 255}, VERMELHO{255, 120, 104, 255}, CINZA_{176, 180, 186, 255};
constexpr Color F_BT{58, 66, 80, 235}, F_ACAO{34, 112, 72, 245}, F_PERIGO{140, 40, 34, 245}, F_SEL{120, 92, 16, 245};
Color daConfianca(float c) { return c > 60 ? VERDE : c > 30 ? AMARELO : VERMELHO; }
}

void Caderno::conversar(int i, Moradores &m) {
  tela = CONVERSA; com = i; m.conversando = i; m.conhecido[std::size_t(i)] = true; confirma = false; foco = -1; sel = i;
  const Morador &q = m.jogo.m[std::size_t(i)];
  if (q.fora) m.falar(i, m.jogo.fase == Fase::LIMPA && i == m.jogo.impostor ? "confessa" : "magoado");
  else if (m.jogo.desconfia(i)) m.falar(i, "desconfia");
  else if (!m.falarBatida(i)) m.falarOi(i);
  std::snprintf(resposta, sizeof resposta, "%s", m.ultimaFala(i));
}

void Caderno::fechar(Moradores &m) { tela = FECHADO; m.conversando = -1; com = -1; confirma = false; }

Caderno::Acao Caderno::apertar(int id, Moradores &m) {
  Partida &j = m.jogo;
  const auto k = std::size_t(std::max(0, com));
  if (id != B_ACUSAR) confirma = false;
  const auto disse = [&] { std::snprintf(resposta, sizeof resposta, "%s", m.ultimaFala(com)); };
  switch (id) {
    case B_BOATO:
      if (com < 0) break;
      if (!j.perguntar(com)) m.falar(com, "nada");
      else {
        m.falarVersao(com, j.m[k].disse, false);
        if (j.m[k].alega >= 0) { m.falarFonte(com, j.m[k].alega); m.conhecido[std::size_t(j.m[k].alega)] = true; }
      }
      disse();
      if (j.m[k].ouviRetorno) { const std::size_t n = TextLength(resposta); std::snprintf(resposta + n, sizeof resposta - n, " E tem mais: dizem que você %s.", m.segredos[std::size_t(j.m[k].retorno)].c_str()); }
      break;
    case B_RADIO: if (com >= 0) { m.falarVersao(com, j.recontaFato(com), true); disse(); } break;
    case B_SEGREDO: if (com >= 0 && j.iscar(com)) { m.falar(com, "segredo"); disse(); } break;
    case B_AVISAR: if (com >= 0) { m.falar(com, j.prevenir(com) ? "avisado" : "tarde"); disse(); } break;
    case B_ACUSAR:
      if (com < 0) break;
      if (!confirma) { confirma = true; break; }
      confirma = false;
      if (const Resultado r = j.acusar(com); r == Resultado::CERTO) { m.falar(com, "confessa"); disse(); }
      else if (r == Resultado::ERRADO) { m.falar(com, "injusta"); disse(); }
      break;
    case B_VERDADE: if (com >= 0) { rascunho = j.verdade; tela = CONTRA; foco = -1; } break;
    case B_CADERNO: notas(); break;
    case B_FECHAR: if (tela == NOTAS && com >= 0) { tela = CONVERSA; foco = -1; } else if (tela == CONTRA) { tela = CONVERSA; foco = -1; } else fechar(m); break;
    case B_MANIA_ANT: case B_MANIA_PROX: { int &p = palpite[std::size_t(sel)]; p += id == B_MANIA_PROX ? 1 : -1; if (p >= MANIAS) p = -1; if (p < -1) p = MANIAS - 1; break; }
    case B_GPS: marcado = marcado == sel ? -1 : sel; break;
    case B_ENVIAR: if (m.levar(com, rascunho)) { m.falar(com, "leva"); fechar(m); } break;
    case B_NOVO: return NOVO_CASO;
    default:
      if (id >= B_PESSOA && id < B_PESSOA + N) { sel = id - B_PESSOA; }
      else if (id >= B_CAMPO && id < B_CAMPO + 8) {
        const int c = (id - B_CAMPO) / 2, d = (id - B_CAMPO) % 2 ? 1 : -1;
        if (c == 0) rascunho.quem = (rascunho.quem + N + d) % N;
        if (c == 1) rascunho.numero = std::clamp(rascunho.numero + d, 1, 30);
        if (c == 2) rascunho.lugar = (rascunho.lugar + LUGARES + d) % LUGARES;
        if (c == 3) rascunho.dia = (rascunho.dia + DIAS + d) % DIAS;
      }
  }
  return NENHUMA;
}

Caderno::Acao Caderno::entrada(Moradores &m, Vector2 mouse, bool clicou, int passo, bool ok, bool voltar) {
  if (m.acabou() && !viuFim && tela != CONVERSA) { viuFim = true; m.conversando = -1; com = -1; tela = FIM; foco = -1; return NENHUMA; }
  if (tela == FECHADO) return NENHUMA;
  if (voltar) return apertar(B_FECHAR, m);
  if (clicou) for (int k = 0; k < nBt; ++k) if (CheckCollisionPointRec(mouse, bt[k].r)) return apertar(bt[k].id, m);
  for (int k = 0; k < nBt && k < 9; ++k) if (IsKeyPressed(KEY_ONE + k)) return apertar(bt[k].id, m);
  if (passo && nBt) foco = (foco < 0 ? (passo > 0 ? 0 : nBt - 1) : (foco + passo + nBt) % nBt);
  if (ok && foco >= 0 && foco < nBt) return apertar(bt[foco].id, m);
  return NENHUMA;
}

bool Caderno::botao(const Font &f, Rectangle r, const char *txt, int id, float tam, Color fundo, bool ativo) {
  const bool aqui = ativo && nBt < 24 && foco == nBt;
  DrawRectangleRounded(r, 0.28f, 6, ativo ? fundo : Color{44, 46, 52, 200});
  if (aqui) DrawRectangleRoundedLinesEx(r, 0.28f, 6, 2, AMARELO);
  if (teclas && ativo && nBt < 9 && txt[0]) Hud::texto(f, TextFormat("%d", nBt + 1), r.x + 9, r.y + 5, tam * 0.75f, Color{255, 255, 255, 130}, false); // a tecla, no PC
  const float lw = std::min(Hud::largura(f, txt, tam), r.width - 10), t = lw < r.width - 10 ? tam : tam * (r.width - 10) / Hud::largura(f, txt, tam);
  Hud::texto(f, txt, r.x + (r.width - Hud::largura(f, txt, t)) / 2, r.y + (r.height - t * 1.2f) / 2, t, ativo ? RAYWHITE : Color{120, 122, 128, 255}, false);
  if (ativo && nBt < 24) bt[nBt++] = {r, id};
  return ativo;
}

void Caderno::desenhar(const Moradores &m, const Hud::Fontes &f, float W, float H, bool celular) {
  nBt = 0; teclas = !celular && tela != NOTAS;
  if (tela == FECHADO) return;
  const Partida &j = m.jogo;
  const float e = celular ? 1.f : std::clamp(std::min(W / 900.f, H / 460.f), 1.f, 1.8f); // no PC as letras crescem com a janela
  const float w = std::min(W - 16, 780 * e), h = std::min(H - 16, 384 * e), x0 = (W - w) / 2, y0 = (H - h) / 2, t = 14 * e;
  DrawRectangle(0, 0, int(W) + 1, int(H) + 1, Color{0, 0, 0, 110});
  DrawRectangleRounded({x0, y0, w, h}, 0.04f, 8, Color{22, 25, 32, 244});
  DrawRectangleRounded({x0, y0, w, 34 * e}, 0.3f, 8, Color{40, 46, 58, 255});
  static char b[256], b2[320];
  const auto texto = [&](const char *s, float x, float &y, float larg, Color c, bool forte = false) { y += Hud::quebrar(forte ? f.bold : f.reg, s, x, y, larg, t, c) + 4 * e; };
  { // confiança da cidade, sempre no alto
    std::snprintf(b, sizeof b, "Confiança da cidade: %.0f%%", double(j.confianca));
    Hud::texto(f.bold, b, x0 + w - Hud::largura(f.bold, b, t) - 14 * e, y0 + 9 * e, t, daConfianca(j.confianca), false);
  }
  const float x = x0 + 16 * e; float y = y0 + 44 * e; const float L = w - 32 * e;

  if (tela == CONVERSA && com >= 0) {
    const auto &p = m.gente[std::size_t(com)]; const Morador &q = j.m[std::size_t(com)];
    std::snprintf(b, sizeof b, "%s · %s", p.nome.c_str(), p.oficio.c_str());
    Hud::texto(f.bold, b, x, y0 + 8 * e, 17 * e, CREME, false);
    std::snprintf(b2, sizeof b2, "“%s”", resposta);
    y += Hud::quebrar(f.reg, b2, x, y, L, 17 * e, RAYWHITE) + 6 * e;
    const float bw = (L - 10 * e) / 2, bh = 44 * e; y = std::max(y, y0 + h - 4 * (bh + 8 * e) - 8 * e);
    int n = 0; const auto pos = [&] { const Rectangle r{x + float(n % 2) * (bw + 10 * e), y + float(n / 2) * (bh + 8 * e), bw, bh}; ++n; return r; };
    const bool inv = j.fase == Fase::INVESTIGA, fala = !q.fora;
    if (j.fase == Fase::LIMPA) botao(f.bold, pos(), m.mensageiro() >= 0 ? "A verdade já está a caminho" : "Espalhar a verdade por aqui", B_VERDADE, t, F_ACAO, fala && m.mensageiro() < 0);
    else botao(f.bold, pos(), "O que andam dizendo por aí?", B_BOATO, t, F_ACAO, inv && fala);
    botao(f.bold, pos(), "E a notícia do rádio?", B_RADIO, t, F_ACAO, fala);
    botao(f.bold, pos(), q.isca >= 0 ? "Segredo já contado" : TextFormat("Contar segredo falso (custa %.0f%%)", double(j.aj.isca)), B_SEGREDO, t, F_BT, inv && fala && q.isca < 0);
    botao(f.bold, pos(), q.prevenido ? "Já está avisado" : "Não acredite em fofoca", B_AVISAR, t, F_BT, inv && fala && !q.prevenido && !q.ouvi);
    botao(f.bold, pos(), confirma ? TextFormat("Tem certeza? Errar custa %.0f%%", double(j.aj.erroAcusar)) : "Foi você que inventou!", B_ACUSAR, t, confirma ? Color{200, 60, 40, 255} : F_PERIGO, inv && fala);
    botao(f.bold, pos(), "Abrir o caderno", B_CADERNO, t, F_BT);
    botao(f.bold, pos(), "Tchau", B_FECHAR, t, F_BT);
    return;
  }

  if (tela == NOTAS) {
    Hud::texto(f.bold, "Caderno da fofoca", x, y0 + 8 * e, 17 * e, CREME, false);
    const float cw = 168 * e, ph = 46 * e;
    for (int i = 0; i < N; ++i) { // quem é quem, na ordem dos vizinhos
      const auto k = std::size_t(i); const Morador &q = j.m[k];
      const Rectangle r{x, y + float(i) * (ph + 6 * e), cw, ph};
      botao(f.bold, r, "", B_PESSOA + i, t, i == sel ? F_SEL : F_BT);
      Hud::texto(f.bold, m.gente[k].nome.c_str(), r.x + 10 * e, r.y + 5 * e, t, RAYWHITE, false);
      std::snprintf(b, sizeof b, "%s%s%s", q.fora ? "não fala mais com você" : q.ouvi ? "contou o boato" : m.conhecido[k] ? "ainda não perguntou" : "não conhece ainda", q.ouviFato ? " · rádio" : "", palpite[k] >= 0 ? " · mania" : "");
      Hud::texto(f.reg, b, r.x + 10 * e, r.y + 25 * e, 11 * e, q.ouvi ? AMARELO : CINZA_, false);
    }
    const float xd = x + cw + 16 * e, ld = L - cw - 16 * e; const auto s = std::size_t(sel); const Morador &q = j.m[s]; const auto &p = m.gente[s];
    float yd = y;
    if (m.conhecido[s]) { m.paradeiro(sel, b, sizeof b); std::snprintf(b2, sizeof b2, "%s · %s · %s", p.nome.c_str(), p.oficio.c_str(), b); } else std::snprintf(b2, sizeof b2, "%s · você ainda não conhece", p.nome.c_str());
    texto(b2, xd, yd, ld, CREME, true);
    m.frase(b, sizeof b, j.fato, true); std::snprintf(b2, sizeof b2, "Rádio (verdade): %s", b); texto(b2, xd, yd, ld, CINZA_);
    if (q.ouviFato) { m.frase(b, sizeof b, distorce(q.mania, j.fato), true); std::snprintf(b2, sizeof b2, "Recontou assim: %s", b); texto(b2, xd, yd, ld, RAYWHITE); }
    else texto("Recontou assim: (pergunte sobre a notícia do rádio)", xd, yd, ld, CINZA_);
    const int g = palpite[s];
    { // a mania que o jogador marcou
      const float bh = 30 * e, bw = 36 * e;
      botao(f.bold, {xd, yd, bw, bh}, "<", B_MANIA_ANT, 17 * e, F_BT); botao(f.bold, {xd + ld - bw, yd, bw, bh}, ">", B_MANIA_PROX, 17 * e, F_BT);
      const bool sabe = q.ouviFato && g >= 0, serve = sabe && distorce(Mania(g), j.fato) == distorce(q.mania, j.fato);
      std::snprintf(b, sizeof b, "Mania: %s%s", g < 0 ? "? (escolha com as setas)" : m.manias[std::size_t(g)].c_str(), !sabe ? "" : serve ? "  (explica)" : "  (não explica)");
      Hud::texto(f.bold, b, xd + (ld - Hud::largura(f.bold, b, t)) / 2, yd + 7 * e, t, !sabe ? AMARELO : serve ? VERDE : VERMELHO, false);
      yd += bh + 7 * e;
    }
    if (q.ouvi) {
      m.frase(b, sizeof b, q.disse); std::snprintf(b2, sizeof b2, "Do boato, disse: %s", b); texto(b2, xd, yd, ld, RAYWHITE);
      Versao a; const bool deu = g >= 0 && desfaz(Mania(g), q.disse, a);
      if (deu) { m.frase(b, sizeof b, a); std::snprintf(b2, sizeof b2, "Sem a mania, ouviu: %s", b); texto(b2, xd, yd, ld, AMARELO, true); }
      else texto(g < 0 ? "Sem a mania, ouviu: (marque a mania dessa pessoa)" : "Sem a mania: essa mania não combina com o que foi dito", xd, yd, ld, CINZA_);
      if (q.alega >= 0) {
        const Morador &o = j.m[std::size_t(q.alega)]; const char *on = m.gente[std::size_t(q.alega)].nome.c_str();
        if (!o.ouvi) { std::snprintf(b2, sizeof b2, "Aponta %s. Vá ouvir a versão dessa pessoa para comparar.", on); texto(b2, xd, yd, ld, CREME); }
        else { m.frase(b, sizeof b, o.disse); std::snprintf(b2, sizeof b2, "Aponta %s, que disse: %s", on, b); texto(b2, xd, yd, ld, deu ? bate(a, o.disse) ? VERDE : VERMELHO : CREME); }
      }
      if (q.ouviRetorno && q.retorno >= 0) { std::snprintf(b2, sizeof b2, "Repetiu o segredo que você só contou para %s!", m.gente[std::size_t(q.retorno)].nome.c_str()); texto(b2, xd, yd, ld, VERMELHO, true); }
    } else texto("Do boato: ainda não ouvi essa pessoa.", xd, yd, ld, CINZA_);
    std::snprintf(b2, sizeof b2, "Lugares, em ordem: %s > %s > %s > %s > %s", m.lugares[0].onde.c_str() + 4, m.lugares[1].onde.c_str() + 4, m.lugares[2].onde.c_str() + 4, m.lugares[3].onde.c_str() + 4, m.lugares[4].onde.c_str() + 4);
    const float yb = y0 + h - 40 * e;
    Hud::quebrar(f.reg, b2, xd, yb - 18 * e, ld, 11 * e, CINZA_);
    botao(f.bold, {xd, yb, ld * 0.55f, 32 * e}, marcado == sel ? "Parar de seguir no mapa" : "Seguir no mapa", B_GPS, t, F_ACAO, m.conhecido[s]);
    botao(f.bold, {xd + ld * 0.58f, yb, ld * 0.42f, 32 * e}, "Fechar", B_FECHAR, t, F_BT);
    return;
  }

  if (tela == CONTRA && com >= 0) {
    Hud::texto(f.bold, "A verdade precisa chegar certa", x, y0 + 8 * e, 17 * e, CREME, false);
    const int c = j.confidente(com);
    m.frase(b, sizeof b, j.verdade); std::snprintf(b2, sizeof b2, "Na banca (%s) tem de chegar assim: %s", m.lugares[std::size_t(m.bancaDe())].onde.c_str(), b); texto(b2, x, y, L, VERDE, true);
    std::snprintf(b2, sizeof b2, "%s vai contar para %s, que leva à banca. Cada um põe a sua mania. Diga a frase já trocada para as duas manias se anularem.", m.gente[std::size_t(com)].nome.c_str(), c >= 0 ? m.gente[std::size_t(c)].nome.c_str() : "ninguém"); texto(b2, x, y, L, RAYWHITE);
    for (const int q : {com, c}) if (q >= 0) { const int g = palpite[std::size_t(q)]; std::snprintf(b2, sizeof b2, "%s: %s", m.gente[std::size_t(q)].nome.c_str(), g < 0 ? "mania ainda não marcada no caderno" : m.manias[std::size_t(g)].c_str()); texto(b2, x, y, L, g < 0 ? VERMELHO : AMARELO); }
    const float bh = 36 * e, bw = 40 * e, cw = (L - 10 * e) / 2; y += 4 * e;
    for (int k = 0; k < 4; ++k) {
      const float xx = x + float(k % 2) * (cw + 10 * e), yy = y + float(k / 2) * (bh + 7 * e);
      const char *v = k == 0 ? m.gente[std::size_t(rascunho.quem)].com.c_str() : k == 1 ? TextFormat("%d %s", rascunho.numero, "caixas") : k == 2 ? m.lugares[std::size_t(rascunho.lugar)].onde.c_str() : TextFormat("%.*s", int(m.dias[std::size_t(rascunho.dia)].size()) - 1, m.dias[std::size_t(rascunho.dia)].c_str());
      DrawRectangleRounded({xx, yy, cw, bh}, 0.2f, 6, Color{34, 38, 48, 255});
      Hud::texto(f.bold, v, xx + (cw - Hud::largura(f.bold, v, t)) / 2, yy + 10 * e, t, CREME, false);
      botao(f.bold, {xx, yy, bw, bh}, "<", B_CAMPO + k * 2, 17 * e, F_BT); botao(f.bold, {xx + cw - bw, yy, bw, bh}, ">", B_CAMPO + k * 2 + 1, 17 * e, F_BT);
    }
    const float yb = y0 + h - 46 * e;
    botao(f.bold, {x, yb, L * 0.62f, 38 * e}, "Mandar assim", B_ENVIAR, 16 * e, F_ACAO); botao(f.bold, {x + L * 0.65f, yb, L * 0.35f, 38 * e}, "Voltar", B_FECHAR, t, F_BT);
    return;
  }

  if (tela == FIM) {
    const bool bom = j.fase == Fase::FINAL_BOM; const auto &p = m.gente[std::size_t(j.impostor)];
    Hud::texto(f.bold, bom ? "Fim: a festa foi salva!" : "Fim: a mentira venceu", x, y0 + 8 * e, 17 * e, bom ? VERDE : VERMELHO, false);
    texto(bom ? "A verdade chegou certa à banca, e o bairro inteiro foi para a rua comemorar." : "Ninguém mais confia em ninguém. A festa foi cancelada e as portas se fecharam.", x, y, L, RAYWHITE, true);
    std::snprintf(b2, sizeof b2, "Quem inventou: %s (%s). Mania: %s.", p.nome.c_str(), p.oficio.c_str(), m.manias[std::size_t(int(j.m[std::size_t(j.impostor)].mania))].c_str()); texto(b2, x, y, L, AMARELO);
    texto("O caminho da fofoca:", x, y, L, CREME, true);
    for (int i = 0; i < N; ++i) { const Morador &q = j.m[std::size_t(i)]; if (!q.sabe || q.fonte < 0) continue; std::snprintf(b2, sizeof b2, "%s contou para %s, %s.", m.gente[std::size_t(q.fonte)].nome.c_str(), m.gente[std::size_t(i)].nome.c_str(), m.lugares[std::size_t(q.lugar)].onde.c_str()); texto(b2, x, y, L, RAYWHITE); }
    std::snprintf(b2, sizeof b2, "Tempo: %d min %02d s · acusações injustas: %d · confiança: %.0f%%", int(j.tempo) / 60, int(j.tempo) % 60, j.erros, double(j.confianca)); texto(b2, x, y, L, CINZA_);
    const float yb = y0 + h - 46 * e;
    botao(f.bold, {x, yb, L * 0.62f, 38 * e}, bom ? "Outro caso: outra pessoa inventou" : "Tentar de novo", B_NOVO, 16 * e, F_ACAO); botao(f.bold, {x + L * 0.65f, yb, L * 0.35f, 38 * e}, "Passear", B_FECHAR, t, F_BT);
  }
}

const char *Caderno::dica(const Moradores &m, float px, float pz, int &quem) const {
  static char d[224], o[96]; quem = -1;
  const Partida &j = m.jogo;
  const auto nome = [&](int i) { return m.gente[std::size_t(i)].nome.c_str(); };
  if (j.fase == Fase::LIMPA) {
    if (const int a = m.mensageiro(); a >= 0) { quem = a; std::snprintf(d, sizeof d, "A verdade vai com %s, %s", nome(a), m.paradeiro(a, o, sizeof o)); return d; }
    return "Agora conte a verdade a um morador, já descontando as manias";
  }
  if (j.fase != Fase::INVESTIGA) return j.fase == Fase::FINAL_BOM ? "A cidade voltou a confiar" : "A mentira venceu. Tente de novo pelo caderno";
  float bd = 1e9f; int perto = -1, ouvidos = 0;
  for (int i = 0; i < N; ++i) { const auto k = std::size_t(i); ouvidos += j.m[k].ouvi; const float q = std::hypot(m.x[k] - px, m.z[k] - pz); if (j.m[k].sabe && !j.m[k].ouvi && !j.m[k].fora && q < bd) { bd = q; perto = i; } }
  if (m.partidas > 0) { std::snprintf(d, sizeof d, "Você ouviu %d de %d versões. Descubra quem inventou", ouvidos, N); return d; }
  // primeiro caso: ensina um passo de cada vez
  if (!ouvidos) { quem = perto; if (perto < 0) return "Fale com os moradores"; std::snprintf(d, sizeof d, "Ache %s, que %s, e pergunte o que andam dizendo", nome(perto), m.paradeiro(perto, o, sizeof o)); return d; }
  for (int i = 0; i < N; ++i) if (const Morador &q = j.m[std::size_t(i)]; q.ouvi && !q.ouviFato && !q.fora) { quem = i; std::snprintf(d, sizeof d, "Pergunte a %s da notícia do rádio: o que mudar é a mania", nome(i)); return d; }
  for (int i = 0; i < N; ++i) if (const Morador &q = j.m[std::size_t(i)]; q.ouviFato && palpite[std::size_t(i)] < 0) { std::snprintf(d, sizeof d, "Abra o caderno e marque a mania de %s", nome(i)); return d; }
  for (int i = 0; i < N; ++i) if (const Morador &q = j.m[std::size_t(i)]; q.ouvi && q.alega >= 0 && !j.m[std::size_t(q.alega)].ouvi && !j.m[std::size_t(q.alega)].fora) { quem = q.alega; std::snprintf(d, sizeof d, "%s aponta %s, que %s. Confira", nome(i), nome(q.alega), m.paradeiro(q.alega, o, sizeof o)); return d; }
  if (perto >= 0) { quem = perto; std::snprintf(d, sizeof d, "%s também já ouviu. Vá conferir", nome(perto)); return d; }
  return "No caderno, uma história fica vermelha: não fecha. Ache a pessoa e acuse";
}

void Caderno::cartao(const Moradores &m, const Hud::Fontes &f, float px, float pz, float x, float y, float w) {
  if (!m.pronto || tela != FECHADO) return;
  int quem; const char *d = dica(m, px, pz, quem);
  if (m.partidas == 0) marcado = quem; // no primeiro caso o mapa acompanha a dica
  const float h = Hud::quebrar(f.reg, d, 0, 0, w - 20, 13, WHITE, false) + 34;
  Hud::cartao(x, y, w, h, 185);
  Hud::texto(f.bold, "FOFOCA", x + 10, y + 6, 13, AMARELO, false);
  const float c = m.jogo.confianca / 100.f, bx = x + 74, bw = w - 84;
  DrawRectangleRounded({bx, y + 10, bw, 8}, 1, 4, Color{255, 255, 255, 50});
  if (c > 0.02f) DrawRectangleRounded({bx, y + 10, bw * c, 8}, 1, 4, daConfianca(m.jogo.confianca));
  Hud::quebrar(f.reg, d, x + 10, y + 25, w - 20, 13, RAYWHITE);
}

void Caderno::nomes(const Moradores &m, const Hud::Fontes &f, const Camera3D &cam, float escala, float W, float H) const {
  const Vector3 fr = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
  for (int i = 0; i < N; ++i) {
    const auto k = std::size_t(i);
    if (m.corpo[k] < 0) continue;
    const Vector3 topo{m.x[k], m.y[k] + 1.98f, m.z[k]}, v = Vector3Subtract(topo, cam.position); const float d = Vector3Length(v);
    if (d > 45.f || Vector3DotProduct(v, fr) < 0.5f) continue;
    const Vector2 s = Vector2Scale(GetWorldToScreen(topo, cam), 1.f / escala);
    if (s.x < 0 || s.x > W || s.y < 0 || s.y > H) continue;
    const char *n = m.conhecido[k] ? m.gente[k].nome.c_str() : "?"; const float t = std::clamp(15.f - d * 0.12f, 10.f, 14.f), lw = Hud::largura(f.bold, n, t);
    const Color c = m.conhecido[k] && m.jogo.m[k].sabe ? Color{255, 168, 50, 255} : RAYWHITE;
    DrawRectangleRounded({s.x - lw / 2 - 7, s.y - t - 5, lw + 14, t + 7}, 0.5f, 6, Color{16, 18, 24, 190});
    Hud::texto(f.bold, n, s.x - lw / 2, s.y - t - 3, t, c, false);
  }
}
