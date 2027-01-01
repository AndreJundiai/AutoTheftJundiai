#include "core/Dinheiro.hpp"
#include "ui/Notebook.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include "ui/Mundos.hpp"
#include "raymath.h"

namespace {
constexpr Color VERDE{34, 116, 82, 255}, AZUL{44, 88, 150, 255}, CINZA{52, 60, 76, 255}, VERM{150, 46, 46, 255}, AMARELO{255, 212, 0, 255}, LARANJA{188, 104, 50, 255};
constexpr const char *LETRAS = "qwertyuiopasdfghjklçzxcvbnm,"; // 28 teclas; o ç ocupa dois bytes
constexpr int POR_PAGINA = 14;
/** A n-ésima letra do teclado (UTF-8) em `o`. */
void letra(int k, char *o) { const char *p = LETRAS; while (*p) { int m = (static_cast<unsigned char>(*p) & 0xE0) == 0xC0 ? 2 : 1; if (k-- == 0) { std::memcpy(o, p, std::size_t(m)); o[m] = 0; return; } p += m; } o[0] = 0; }
/** Palavras que aparecem em botões: as da encomenda, ou o que dá para criar + cores, tamanhos e quantos. */
int quantas(const Programador &p) { return p.tela == Programador::CONVERSA ? int(p.as.perguntas.size()) : p.emEncomenda ? int(p.palavras.size()) : int(p.criacoes.size() + p.cores.size() + p.tamanhos.size() + p.quantidades.size()); }
const char *texto(const Programador &p, int k, Color &c) {
  auto i = std::size_t(k); if (p.tela == Programador::CONVERSA) { c = i % 3 ? CINZA : AZUL; return p.as.perguntas[i].c_str(); }
  if (p.emEncomenda) { const auto &q = p.palavras[i]; c = q.grupo == "oque" ? AZUL : q.grupo == "detalhe" ? CINZA : q.grupo == "estilo" ? Color{104, 66, 140, 255} : VERDE; return q.texto.c_str(); }
  if (i < p.criacoes.size()) { c = AZUL; return p.criacoes[i].texto.c_str(); } i -= p.criacoes.size();
  if (i < p.cores.size()) { const Color q = p.cores[i].c; c = {(unsigned char)(q.r * 0.6f), (unsigned char)(q.g * 0.6f), (unsigned char)(q.b * 0.6f), 255}; return p.cores[i].texto.c_str(); } i -= p.cores.size();
  if (i < p.tamanhos.size()) { c = CINZA; return p.tamanhos[i].texto.c_str(); } i -= p.tamanhos.size();
  c = VERDE; return p.quantidades[i].texto.c_str();
}
}

void Notebook::botao(const Hud::Fontes &f, Rectangle r, const char *t, int id, Color c, float tam, bool ativo) {
  if (n >= 72) return;
  DrawRectangleRounded(r, 0.25f, 6, ativo ? c : Color{40, 42, 48, 255}); if (foco == n) DrawRectangleRoundedLinesEx(r, 0.25f, 6, 2, AMARELO);
  float w = Hud::largura(f.bold, t, tam); if (w > r.width - 10) { tam *= (r.width - 10) / w; w = r.width - 10; }
  Hud::texto(f.bold, t, r.x + (r.width - w) * 0.5f, r.y + (r.height - tam * 1.2f) * 0.5f, tam, ativo ? WHITE : Color{118, 122, 130, 255}, false);
  bt[n++] = {r, ativo ? id : B_NADA};
}

void Notebook::apertar(Programador &p, int id, bool &fechou) {
  char l[4];
  if (id >= B_REGRA) { p.mudarRegra(id - B_REGRA); return; }
  if (id >= B_MUNDO) { p.mundo = id - B_MUNDO; p.aviso[0] = 0; return; }
  if (id >= B_PERGUNTA) { p.apagar(true); p.escrever(id == B_PERGUNTA ? "sim" : id == B_PERGUNTA + 1 ? "não" : p.as.perguntas[std::size_t(id - B_PERGUNTA - 2)].c_str()); p.enviar(); return; }
  if (id >= B_LETRA) { letra(id - B_LETRA, l); p.escrever(l[0] ? l : " "); return; }
  if (id >= B_PALAVRA) { Color c; p.palavra(texto(p, id - B_PALAVRA, c)); return; }
  switch (id) {
  case B_FECHAR: fechou = true; p.fechar(); break; case B_ENCOMENDA: p.encomenda(); break; case B_CRIAR: p.criarLivre(); break; case B_ENVIAR: p.enviar(); break; case B_APAGA: p.apagar(false); break; case B_LIMPA: p.apagar(true); break;
  case B_TECLADO: letras = !letras; break; case B_ENTREGAR: p.entregar(); break; case B_CORRIGIR: p.corrigir(); break; case B_OUTRA: p.outra(); break; case B_INICIO: p.inicio(); break; case B_CONVERSA: p.conversarTela(); break; case B_MUNDOS: p.mundosTela(); break; case B_APRENDI: p.aprendiTela(); break; case B_TESTAR: p.experimentar = !p.experimentar; break; case B_MAIS: ++pagina; break; default: break;
  }
}

bool Notebook::entrada(Programador &p, Vector2 m, bool clicou, int passo, bool ok, bool voltar, bool teclado) {
  if (!p.aberto()) return false;
  bool fechou = false; if (p.tela != telaAntes) { telaAntes = p.tela; foco = -1; pagina = 0; }
  const bool escreve = p.tela == Programador::ENCOMENDA || p.tela == Programador::CRIAR || p.tela == Programador::CONVERSA;
  if (teclado) {
    for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) if (escreve && c >= 32) { int nb = 0; const char *u = CodepointToUTF8(c, &nb); char b[8] = {}; std::memcpy(b, u, std::size_t(nb)); p.escrever(b); foco = -1; }
    if (escreve && (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))) p.apagar(false);
    if (escreve && foco < 0 && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) { p.enviar(); return false; }
  }
  if (voltar) { if (p.tela == Programador::INICIO) { p.fechar(); return true; } if (p.tela != Programador::PENSANDO) p.inicio(); return false; }
  int id = B_NADA; if (clicou) for (int k = 0; k < n; ++k) if (CheckCollisionPointRec(m, bt[k].r)) id = bt[k].id;
  if (passo && n) foco = foco < 0 ? (passo > 0 ? 0 : n - 1) : (foco + passo + n) % n;
  if (ok && foco >= 0 && foco < n) id = bt[foco].id;
  if (id) apertar(p, id, fechou);
  return fechou;
}

void Notebook::desenhar(const Programador &p, const Hud::Fontes &f, float W, float H, float t) {
  n = 0; if (!p.aberto()) return;
  DrawRectangleRec({-2, -2, W + 4, H + 4}, Color{6, 8, 12, 236});
  const bool pe = H > W; const float marg = 8, topo = 44, e = std::clamp(std::min(W, H) / 380.f, 1.f, 1.45f); // em pé: conversa em cima, botões embaixo
  const bool escreve = p.tela == Programador::ENCOMENDA || p.tela == Programador::CRIAR || p.tela == Programador::CONVERSA;
  DrawRectangleRec({0, 0, W, topo - 4}, Color{24, 27, 36, 255}); DrawRectangleRounded({marg + 2, 10, 20, 20}, 0.4f, 6, LARANJA); Hud::texto(f.bold, "C", marg + 7.5f, 11, 15, WHITE, false);
  Hud::texto(f.bold, "Craudinho Códi", marg + 30, 9, 18, WHITE, false);
  if (!p.niveis.empty()) { const int nv = p.nivel(); const bool fim = nv + 1 >= int(p.niveis.size()); const char *s = fim ? TextFormat("%s · %d projetos", p.niveis[std::size_t(nv)].nome.c_str(), p.projetos) : TextFormat("%s · %d de %d pontos · %d projetos", p.niveis[std::size_t(nv)].nome.c_str(), p.pontos, p.niveis[std::size_t(nv) + 1].pontos, p.projetos);
    const float x0 = marg + 168, w = Hud::largura(f.reg, s, 13); if (x0 + w < W - 56) Hud::texto(f.reg, s, W - 58 - w, 12, 13, Color{190, 198, 210, 255}, false); }
  if (p.tela == Programador::FINAL) { Mundos::singularidade(p, f, W, H, p.noFinal()); botao(f, {W * 0.5f - 90, H - 54, 180, 44}, "Voltar ao trabalho", B_INICIO, LARANJA, 16); return; }
  Rectangle con = pe ? Rectangle{marg, topo, W - 2 * marg, (H - topo) * 0.42f} : Rectangle{marg, topo, W * 0.5f - 1.5f * marg, H - topo - marg}, lad = pe ? Rectangle{marg, con.y + con.height + marg, W - 2 * marg, H - con.y - con.height - 2 * marg} : Rectangle{W * 0.5f + marg * 0.5f, topo, W * 0.5f - 1.5f * marg, H - topo - marg};
  // ---- o programa rodando ----
  if (p.tela == Programador::MUNDOS) { mundos(p, f, con, lad, e, t, W); return; }
  if (p.tela == Programador::APRENDI) { Mundos::aprendeu(p, f, con, e); const float h = 44.f * std::min(e, 1.2f); Mundos::fases(p, f, {lad.x, lad.y, lad.width, lad.height - h - 6}, std::min(e, lad.height / 320.f)); botao(f, {W - 48, 0, 48, topo - 4}, "X", B_FECHAR, CINZA, 18); botao(f, {lad.x, lad.y + lad.height - h, lad.width, h}, "Voltar ao início", B_INICIO, CINZA, 16); return; }
  const bool cena = !p.emEncomenda && p.tela != Programador::INICIO && p.tela != Programador::CONVERSA && !sim.vazio(), cliente = p.emEncomenda && p.tela == Programador::RESPOSTA && p.nTem > 0;
  if (cena || cliente) {
    const Rectangle j{con.x, con.y, con.width, con.height * (escreve ? 0.42f : 0.56f)}; con.y += j.height + 6; con.height -= j.height + 6;
    DrawRectangleRounded(j, 0.03f, 6, Color{44, 48, 60, 255}); const Rectangle d{j.x + 3, j.y + 18, j.width - 6, j.height - 21};
    for (int k = 0; k < 3; ++k) DrawCircleV({j.x + 11 + 11.f * float(k), j.y + 9.5f}, 3.2f, k == 0 ? Color{236, 96, 88, 255} : k == 1 ? Color{240, 190, 70, 255} : Color{98, 200, 110, 255});
    Hud::texto(f.reg, cena ? "simulação" : p.testou ? "programa do cliente · testado" : "programa do cliente · não testado", j.x + 46, j.y + 2, 12, Color{200, 206, 218, 255}, false);
    if (cena) sim.desenhar(d); else previa(p, f, d, t);
  }
  // ---- conversa ----
  DrawRectangleRounded(con, 0.03f, 6, Color{14, 16, 22, 255}); const float tam = 13.f * e, larg = con.width - 20;
  float hp = 0; if (escreve) hp = std::max(34.f * e, Hud::quebrar(f.reg, TextFormat("> %s_", p.prompt), 0, 0, larg, tam, WHITE, false) + 14.f);
  float y = con.y + con.height - hp - 8; // de baixo para cima: o mais novo sempre aparece
  for (int k = p.nLinhas - 1; k >= 0; --k) { const auto &l = p.linhas[std::size_t(k)]; const float h = Hud::quebrar(f.reg, l.t, 0, 0, larg, tam, WHITE, false); y -= h + 4; if (y < con.y + 6) break; Hud::quebrar(f.reg, l.t, con.x + 10, y, larg, tam, l.c); }
  if (escreve) { const Rectangle r{con.x + 4, con.y + con.height - hp - 2, con.width - 8, hp}; DrawRectangleRounded(r, 0.12f, 6, Color{30, 35, 46, 255}); Hud::quebrar(f.reg, TextFormat("> %s%s", p.prompt[0] ? p.prompt : p.tela == Programador::CONVERSA ? "toque numa pergunta ou digite" : "toque nas palavras ou digite", std::fmod(t, 1.f) < 0.5f ? "_" : ""), con.x + 10, r.y + 6, larg, tam, p.prompt[0] ? WHITE : Color{130, 138, 152, 255}); }
  if (p.tela == Programador::PENSANDO) { // quanto fez e quanto falta
    const Rectangle b{lad.x, lad.y, lad.width, 66.f * e}; DrawRectangleRounded(b, 0.1f, 6, Color{24, 27, 36, 255}); const float w = b.width - 24;
    Hud::texto(f.bold, TextFormat("Trabalhando · %.0f%%", double(100.f * p.progresso())), b.x + 12, b.y + 8, 15.f * e, WHITE, false); { const char *s = TextFormat("falta uns %.0f s", double(std::ceil(p.falta()))); Hud::texto(f.reg, s, b.x + b.width - 12 - Hud::largura(f.reg, s, 13.f * e), b.y + 10, 13.f * e, Color{190, 198, 210, 255}, false); }
    DrawRectangleRounded({b.x + 12, b.y + 38.f * e, w, 12}, 0.9f, 6, Color{48, 54, 68, 255}); DrawRectangleRounded({b.x + 12, b.y + 38.f * e, std::max(12.f, w * p.progresso()), 12}, 0.9f, 6, LARANJA);
  }
  // ---- botões ----
  botao(f, {W - 48, 0, 48, topo - 4}, "X", B_FECHAR, CINZA, 18);
  const float hb = 46.f * std::min(e, 1.2f), vao = 6;
  if (p.tela == Programador::INICIO) {
    if (!p.nLinhas) Hud::quebrar(f.reg, "Você é programador. Conte ao Craudinho, com as suas palavras, o que precisa ser feito. Quanto melhor o pedido, melhor fica o programa.", con.x + 10, con.y + 12, larg, 15.f * e, Color{206, 212, 222, 255}); 
    float yb = lad.y; const auto grande = [&](const char *a, const char *b, int id, Color c) { const Rectangle r{lad.x, yb, lad.width, std::min(hb * 1.45f, (lad.height - 4 * vao) / 5.f)}; botao(f, r, "", id, c); const auto cabe = [&](const Font &q, const char *s, float tm) { const float w = Hud::largura(q, s, tm); return w > r.width - 24 ? tm * (r.width - 24) / w : tm; }; Hud::texto(f.bold, a, r.x + 14, r.y + 8, cabe(f.bold, a, 17.f * e), WHITE, false); Hud::texto(f.reg, b, r.x + 14, r.y + 12 + 18.f * e, cabe(f.reg, b, 12.5f * e), Color{226, 232, 240, 230}, false); yb += r.height + vao; };
    const auto *a = p.atual(); if (a) grande("Pegar uma encomenda", TextFormat("%s · até %s", a->cliente.c_str(), Hud::reais(float(p.valorCheio() * 1.2f))), B_ENCOMENDA, VERDE);
    grande("Conversar com o Craudinho", "Cidade, dinheiro, casas e pistas da missão", B_CONVERSA, LARANJA);
    grande("Multiverso", TextFormat("%d Jundiaís simuladas vivendo aqui", int(p.mv.mundos.size())), B_MUNDOS, Color{104, 66, 140, 255});
    grande("O que o Craudinho aprendeu", TextFormat("%s · %d padrões · %d conclusões", p.as.nomeFase[std::size_t(p.as.fase)].c_str(), p.mem.padroes(), p.mv.conclusoes()), B_APRENDI, CINZA);
    grande("Projeto livre", "O Craudinho programa e roda na simulação", B_CRIAR, AZUL); return;
  }
  if (p.tela == Programador::RESPOSTA) {
    float yb = lad.y; const auto linha = [&](const char *s, int id, Color c, bool at = true) { botao(f, {lad.x, yb, lad.width, hb}, s, id, c, 16.f * std::min(e, 1.2f), at); yb += hb + vao; };
    if (p.emEncomenda) { linha("Entregar ao cliente", B_ENTREGAR, VERDE, p.podeEntregar()); linha(p.podeCorrigir() ? "Pedir uma correção" : p.nTem == p.nPrecisa && p.testou ? "Nada para corrigir" : "Sem mais correções", B_CORRIGIR, AZUL, p.podeCorrigir()); linha("Trocar de cliente", B_OUTRA, CINZA); }
    else { linha(p.falou ? "Continuar a conversa" : "Pedir mais uma coisa", B_CORRIGIR, AZUL); }
    linha("Voltar ao início", B_INICIO, CINZA); return;
  }
  if (!escreve) return;
  const float hr = 42.f * std::min(e, 1.2f), yr = lad.y + lad.height - hr, w4 = (lad.width - 3 * vao) / 4.f;
  botao(f, {lad.x, yr, w4, hr}, letras ? "PALAVRAS" : "TECLADO", B_TECLADO, CINZA, 13.f * e); botao(f, {lad.x + w4 + vao, yr, w4, hr}, "APAGAR", B_APAGA, CINZA, 13.f * e, p.prompt[0]); if (p.tela == Programador::CONVERSA) botao(f, {lad.x + 2 * (w4 + vao), yr, w4, hr}, "VOLTAR", B_INICIO, CINZA, 13.f * e); else botao(f, {lad.x + 2 * (w4 + vao), yr, w4, hr}, "LIMPAR", B_LIMPA, VERM, 13.f * e, p.prompt[0]); botao(f, {lad.x + 3 * (w4 + vao), yr, w4, hr}, "ENVIAR", B_ENVIAR, VERDE, 14.f * e, p.prompt[0]);
  const float alt = yr - vao - lad.y;
  if (letras) { // teclado da tela: 3 fileiras e a barra de espaço
    const float kh = (alt - 3 * vao) / 4.f, kw = (lad.width - 9 * 4.f) / 10.f; char l[4];
    for (int k = 0; k < 28; ++k) { const int li = k / 10, co = k % 10; letra(k, l); botao(f, {lad.x + float(co) * (kw + 4.f) + (li == 2 ? kw + 4.f : 0.f), lad.y + float(li) * (kh + vao), kw, kh}, l, B_LETRA + k, CINZA, 17); }
    botao(f, {lad.x, lad.y + 3 * (kh + vao), lad.width, kh}, "espaço", B_LETRA + 99, CINZA, 15); return;
  }
  if (p.tela == Programador::CONVERSA) { // perguntas prontas: um toque já pergunta; se ele propôs algo, sim ou não primeiro
    float y0 = lad.y; if (p.as.proposta) { const float w2 = (lad.width - vao) * 0.5f; botao(f, {lad.x, y0, w2, hb}, "SIM", B_PERGUNTA, VERDE, 17.f * e); botao(f, {lad.x + w2 + vao, y0, w2, hb}, "NÃO", B_PERGUNTA + 1, VERM, 17.f * e); y0 += hb + vao; }
    const int porPag = p.as.proposta ? 5 : 7, tot = quantas(p), pg = (tot + porPag - 1) / porPag, ini = (pagina % pg) * porPag, fil = (porPag + 2) / 2; const float cw = (lad.width - vao) * 0.5f, ch = (yr - y0 - vao * float(fil)) / float(fil);
    for (int k = 0; k < porPag && ini + k < tot; ++k) { Color c; const char *s = texto(p, ini + k, c); botao(f, {lad.x + float(k % 2) * (cw + vao), y0 + float(k / 2) * (ch + vao), cw, ch}, s, B_PERGUNTA + 2 + ini + k, c, 13.5f * e); }
    botao(f, {lad.x + cw + vao, y0 + float(fil - 1) * (ch + vao), cw, ch}, TextFormat("MAIS (%d/%d)", pagina % pg + 1, pg), B_MAIS, LARANJA, 14.f * e); return; }
  const int total = quantas(p), pags = (total + POR_PAGINA - 1) / POR_PAGINA, de = (pagina % std::max(1, pags)) * POR_PAGINA; const float cw = (lad.width - 2 * vao) / 3.f, ch = (alt - 4 * vao) / 5.f;
  for (int k = 0; k < POR_PAGINA && de + k < total; ++k) { Color c; const char *s = texto(p, de + k, c); botao(f, {lad.x + float(k % 3) * (cw + vao), lad.y + float(k / 3) * (ch + vao), cw, ch}, s, B_PALAVRA + de + k, c, 13.5f * e); }
  if (pags > 1) botao(f, {lad.x + 2 * (cw + vao), lad.y + 4 * (ch + vao), cw, ch}, TextFormat("MAIS (%d/%d)", pagina % pags + 1, pags), B_MAIS, LARANJA, 14.f * e);
}

void Notebook::mundos(const Programador &p, const Hud::Fontes &f, Rectangle con, Rectangle lad, float e, float t, float W) {
  const auto &w = p.mv.mundos[std::size_t(p.mundo)]; const float hb = 40.f * std::min(e, 1.2f), vao = 5, hc = con.height * 0.62f; char b[170]; botao(f, {W - 48, 0, 48, 40}, "X", B_FECHAR, CINZA, 18);
  Mundos::cidade(p.mv, p.mundo, f, {con.x, con.y, con.width, hc}, t);
  const Rectangle d{con.x, con.y + hc + vao, con.width, con.height - hc - vao}; DrawRectangleRounded(d, 0.05f, 6, Color{14, 16, 22, 255}); float y = d.y + 6; const float fim = d.y + d.height - 4, L = d.width - 20;
  const auto linha = [&](const char *s, Color c) { const float h = Hud::quebrar(f.reg, s, 0, 0, L, 12.5f * e, WHITE, false); if (y + h > fim) return; Hud::quebrar(f.reg, s, d.x + 10, y, L, 12.5f * e, c); y += h + 3; };
  if (p.aviso[0]) linha(p.aviso, Color{236, 170, 110, 255}); else linha(w.sobre.c_str(), Color{190, 198, 210, 255});
  for (int k = w.nFatos - 1; k >= 0; --k) { p.mv.contar(w, w.fatos[std::size_t(k)], b, sizeof b); linha(TextFormat("Dia %d: %s.", w.fatos[std::size_t(k)].dia, b), k == w.nFatos - 1 ? WHITE : Color{160, 168, 182, 255}); }
  // mundos, medidas, regras e o que o Craudinho faz sozinho
  const float c3 = (lad.width - 2 * vao) / 3.f; for (int k = 0; k < int(p.mv.mundos.size()); ++k) { const char *n = p.mv.mundos[std::size_t(k)].nome.c_str(); if (std::strncmp(n, "Jundiaí ", 9) == 0) n += 9; botao(f, {lad.x + float(k % 3) * (c3 + vao), lad.y + float(k / 3) * (hb * 0.85f + vao), c3, hb * 0.85f}, n, B_MUNDO + k, k == p.mundo ? LARANJA : CINZA, 13.f * e); }
  float yb = lad.y + 2 * (hb * 0.85f + vao) + 2; const float resto = lad.y + lad.height - yb, em = std::min(e, resto / 270.f); yb += Mundos::medidas(p.mv, p.mundo, f, lad.x + 4, yb, lad.width - 8, em) + 3;
  const float c2 = (lad.width - vao) * 0.5f, hr = (lad.y + lad.height - yb - 4 * vao) / 5.f; for (int k = 0; k < Multiverso::REGRAS; ++k) { const bool on = p.mv.tem(w, k); botao(f, {lad.x + float(k % 2) * (c2 + vao), yb + float(k / 2) * (hr + vao), c2, hr}, TextFormat("%s: %s", p.mv.regras[std::size_t(k)].c_str(), on ? "SIM" : "não"), B_REGRA + k, w.testando == k ? LARANJA : on ? VERDE : CINZA, 13.f * e); }
  botao(f, {lad.x + c2 + vao, yb + 3 * (hr + vao), c2, hr}, p.experimentar ? "Parar os testes dele" : "Deixar o Craudinho testar", B_TESTAR, p.experimentar ? VERM : AZUL, 13.f * e);
  botao(f, {lad.x, yb + 4 * (hr + vao), lad.width, hr}, "Voltar ao início", B_INICIO, CINZA, 14.f * e);
}

void Notebook::simular(Programador &p) {
  const auto &q = p.criar;
  if (q.tipo == Programador::LIMPAR) { sim.limpar(); p.responder("Apaguei a cena. Projeto novo, folha em branco!", true); return; }
  if (q.tipo == Programador::CHUVA || q.tipo == Programador::SOL) { sim.chuva = q.tipo == Programador::CHUVA ? 1.f : -1.f; p.responder(sim.chuva > 0 ? "Está chovendo na simulação. Lá fora eu não mando no tempo." : "Sol forte na simulação. Lá fora eu não mando no tempo.", true); return; }
  const int n = sim.por(q.tipo, q.quantos, q.tam, q.cor, q.texto);
  if (n == q.quantos) p.responder("Pronto, está rodando aí em cima. É uma simulação: na rua de verdade não aparece nada.", true);
  else p.responder(n ? "A cena encheu: coube só uma parte. Peça para apagar tudo se quiser recomeçar." : "A cena está cheia, com 10 coisas. Peça para apagar tudo e tente de novo.", n > 0);
}

void Notebook::previa(const Programador &p, const Hud::Fontes &f, Rectangle r, float t) const {
  const bool jogo = p.pediu("jogo"), robo = p.pediu("robo_msg"), caixa = p.pediu("planilha"); const float e = std::clamp(r.height / 170.f, 0.7f, 1.6f);
  const Color tema = p.pediu("roxo") ? Color{122, 62, 170, 255} : p.pediu("azul") ? Color{38, 102, 196, 255} : p.pediu("verde") ? Color{36, 138, 78, 255} : Color{196, 104, 46, 255}, fundo{244, 242, 236, 255}, tinta{44, 46, 54, 255}, cinza{206, 204, 198, 255};
  DrawRectangleRec(r, fundo); DrawRectangleRec({r.x, r.y, r.width, 24 * e}, tema); Hud::texto(f.bold, p.atual()->cliente.c_str(), r.x + 8, r.y + 4 * e, 13 * e, WHITE, false);
  const float y0 = r.y + 24 * e, h = r.height - 24 * e;
  // cada função pedida é um quadro
  static constexpr const char *ID[] = {"cardapio", "preco", "mapa", "agenda", "fotos", "pagamento", "estoque", "aviso", "placar", "busca"}; int n = 0, qual[12]; if (jogo) qual[n++] = 20; if (robo) qual[n++] = 21; if (caixa) qual[n++] = 22;
  for (int k = 0; k < 10 && n < 6; ++k) if (p.pediu(ID[k])) qual[n++] = k;
  if (!n) { Hud::texto(f.reg, "Página em branco: falta dizer o que ela tem.", r.x + 10, y0 + 12 * e, 12 * e, tinta, false); return; }
  const int col = n > 3 ? 3 : n, lin = (n + col - 1) / col; const float cw = (r.width - 6.f * float(col + 1)) / float(col), ch = (h - 6.f * float(lin + 1)) / float(lin);
  for (int k = 0; k < n; ++k) {
    const Rectangle c{r.x + 6 + float(k % col) * (cw + 6), y0 + 6 + float(k / col) * (ch + 6), cw, ch}; DrawRectangleRounded(c, 0.08f, 6, WHITE); const float x = c.x + 7, w = c.width - 14, y = c.y + 20 * e, a = c.height - 26 * e, tm = 10.5f * e;
    const auto titulo = [&](const char *s) { Hud::texto(f.bold, s, x, c.y + 4 * e, 11 * e, tema, false); }; const auto item = [&](int i, const char *s, const char *v) { const float yy = y + float(i) * 14 * e; if (yy + 12 * e > c.y + c.height) return; Hud::texto(f.reg, s, x, yy, tm, tinta, false); if (v) Hud::texto(f.bold, v, x + w - Hud::largura(f.bold, v, tm), yy, tm, tema, false); };
    switch (qual[k]) {
    case 0: titulo("Cardápio"); item(0, "Pão na chapa", nullptr); item(1, "Café coado", nullptr); item(2, "Bolo do dia", nullptr); item(3, "Suco de uva", nullptr); break;
    case 1: titulo("Preços"); item(0, "Pequeno", "R$ 6"); item(1, "Médio", "R$ 9"); item(2, "Grande", "R$ 12"); break;
    case 2: titulo("Como chegar"); DrawRectangleRec({x, y, w, a}, Color{222, 232, 214, 255}); DrawLineEx({x, y + a * 0.7f}, {x + w, y + a * 0.35f}, 5, WHITE); DrawLineEx({x + w * 0.4f, y}, {x + w * 0.55f, y + a}, 5, WHITE); DrawCircleV({x + w * 0.49f, y + a * 0.5f - 3.f * std::fabs(std::sin(t * 3.f))}, 5 * e, Color{216, 60, 56, 255}); break;
    case 3: titulo("Horários"); for (int i = 0; i < 6; ++i) { const Rectangle b{x + float(i % 3) * w / 3.f, y + float(i / 3) * a * 0.5f, w / 3.f - 3, a * 0.5f - 3}; const bool eu = int(t * 0.8f) % 6 == i; DrawRectangleRounded(b, 0.2f, 4, eu ? tema : Color{230, 228, 222, 255}); const char *s = TextFormat("%dh", 9 + i); Hud::texto(f.bold, s, b.x + (b.width - Hud::largura(f.bold, s, tm)) * 0.5f, b.y + b.height * 0.5f - tm * 0.6f, tm, eu ? WHITE : tinta, false); } break;
    case 4: titulo("Fotos"); for (int i = 0; i < 3; ++i) { const Rectangle b{x + float(i) * w / 3.f, y, w / 3.f - 3, a}; DrawRectangleGradientV(int(b.x), int(b.y), int(b.width), int(b.height), Color{150, 200, 236, 255}, i == 1 ? Color{136, 92, 168, 255} : Color{120, 176, 104, 255}); DrawCircleV({b.x + b.width * 0.7f, b.y + b.height * 0.3f}, 3.5f * e, Color{255, 232, 140, 255}); } break;
    case 5: titulo("Pagamento"); item(0, "Total", "R$ 38"); { const Rectangle b{x, y + 17 * e, w, 18 * e}; const bool pago = std::fmod(t, 4.f) > 2.4f; DrawRectangleRounded(b, 0.4f, 6, pago ? VERDE : tema); const char *s = pago ? "Pago!" : "Pagar"; Hud::texto(f.bold, s, b.x + (w - Hud::largura(f.bold, s, 12 * e)) * 0.5f, b.y + 2 * e, 12 * e, WHITE, false); } break;
    case 6: titulo("Estoque"); for (int i = 0; i < 3; ++i) { const float yy = y + float(i) * 14 * e, v = i == 1 ? 0.18f : 0.55f + 0.2f * float(i % 2); DrawRectangleRec({x, yy, w, 8 * e}, cinza); DrawRectangleRec({x, yy, w * v, 8 * e}, i == 1 ? Color{216, 72, 60, 255} : tema); } break;
    case 7: titulo("Aviso"); { const float s = std::fmod(t, 3.f) < 2.f ? 1.f : 0.5f; DrawRectangleRounded({x, y, w, 32 * e}, 0.25f, 6, Fade(tema, s)); Hud::texto(f.bold, "Está pronto!", x + 6, y + 3 * e, tm, WHITE, false); Hud::texto(f.reg, "Pode vir buscar", x + 6, y + 16 * e, tm, WHITE, false); } break;
    case 8: titulo("Placar"); { const char *s = TextFormat("%d x 2", int(t / 3.f) % 5); Hud::texto(f.bold, s, x + (w - Hud::largura(f.bold, s, 22 * e)) * 0.5f, y + 4 * e, 22 * e, tinta, false); } break;
    case 9: titulo("Busca"); DrawRectangleRounded({x, y, w, 16 * e}, 0.5f, 6, Color{232, 230, 224, 255}); { static constexpr const char *B = "arroz"; Hud::texto(f.reg, TextFormat("%.*s|", int(t * 2.f) % 6, B), x + 6, y + 1.5f * e, tm, tinta, false); } if (int(t * 2.f) % 6 == 5) Hud::texto(f.reg, "Arroz: corredor 3", x, y + 20 * e, tm, tinta, false); break;
    case 20: { const float u = std::fmod(t, 2.2f) / 1.1f, k1 = std::min(1.f, u); DrawRectangleRec({c.x + 3, c.y + 3, c.width - 6, c.height - 6}, Color{74, 156, 84, 255}); DrawRectangleLinesEx({c.x + c.width * 0.2f, c.y + 8, c.width * 0.6f, c.height * 0.42f}, 3, WHITE); const float lado = int(t / 2.2f) % 2 ? 1.f : -1.f; DrawCircleV({c.x + c.width * (0.5f - lado * 0.16f * k1), c.y + c.height * 0.36f}, 6 * e, Color{250, 206, 60, 255}); DrawCircleV({c.x + c.width * (0.5f + lado * 0.2f * k1), c.y + c.height * (0.88f - 0.6f * k1)}, (6.f - 2.5f * k1) * e, WHITE); break; }
    case 21: { const int m = 1 + int(t * 0.8f) % 4; static constexpr const char *MS[] = {"Oi! O que tem hoje?", "Olá! Já te conto.", "Quanto fica?", "Prontinho, anotado!"}; for (int i = 0; i < m; ++i) { const bool eu = i % 2; const float ww = std::min(w, Hud::largura(f.reg, MS[i], tm) + 12), yy = c.y + 6 + float(i) * 19 * e; if (yy + 16 * e > c.y + c.height) break; DrawRectangleRounded({eu ? x + w - ww : x, yy, ww, 16 * e}, 0.4f, 6, eu ? tema : Color{232, 230, 224, 255}); Hud::texto(f.reg, MS[i], (eu ? x + w - ww : x) + 6, yy + 1.5f * e, tm, eu ? WHITE : tinta, false); } break; }
    case 22: titulo("Caixa de hoje"); item(0, "Entrou", "R$ 320"); item(1, "Saiu", "R$ 140"); item(2, "Sobrou", "R$ 180"); break;
    default: break;
    }
  }
}
