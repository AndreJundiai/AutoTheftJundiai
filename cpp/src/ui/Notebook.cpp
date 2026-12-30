#include "ui/Notebook.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr Color VERDE{34, 116, 82, 255}, AZUL{44, 88, 150, 255}, CINZA{52, 60, 76, 255}, VERM{150, 46, 46, 255}, AMARELO{255, 212, 0, 255}, LARANJA{188, 104, 50, 255};
constexpr const char *LETRAS = "qwertyuiopasdfghjklçzxcvbnm,"; // 28 teclas; o ç ocupa dois bytes
constexpr int POR_PAGINA = 14;
/** A n-ésima letra do teclado (UTF-8) em `o`. */
void letra(int k, char *o) { const char *p = LETRAS; while (*p) { int m = (static_cast<unsigned char>(*p) & 0xE0) == 0xC0 ? 2 : 1; if (k-- == 0) { std::memcpy(o, p, std::size_t(m)); o[m] = 0; return; } p += m; } o[0] = 0; }
/** Palavras que aparecem em botões: as da encomenda, ou o que dá para criar + cores, tamanhos e quantos. */
int quantas(const Programador &p) { return p.emEncomenda ? int(p.palavras.size()) : int(p.criacoes.size() + p.cores.size() + p.tamanhos.size() + p.quantidades.size()); }
const char *texto(const Programador &p, int k, Color &c) {
  auto i = std::size_t(k);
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
  if (id >= B_LETRA) { letra(id - B_LETRA, l); p.escrever(l[0] ? l : " "); return; }
  if (id >= B_PALAVRA) { Color c; p.palavra(texto(p, id - B_PALAVRA, c)); return; }
  switch (id) {
  case B_FECHAR: fechou = true; p.fechar(); break; case B_ENCOMENDA: p.encomenda(); break; case B_CRIAR: p.criarLivre(); break; case B_ENVIAR: p.enviar(); break; case B_APAGA: p.apagar(false); break; case B_LIMPA: p.apagar(true); break;
  case B_TECLADO: letras = !letras; break; case B_ENTREGAR: p.entregar(); break; case B_CORRIGIR: p.corrigir(); break; case B_OUTRA: p.outra(); break; case B_INICIO: p.abrir(); break; case B_MAIS: ++pagina; break; default: break;
  }
}

bool Notebook::entrada(Programador &p, Vector2 m, bool clicou, int passo, bool ok, bool voltar, bool teclado) {
  if (!p.aberto()) return false;
  bool fechou = false; if (p.tela != telaAntes) { telaAntes = p.tela; foco = -1; pagina = 0; }
  const bool escreve = p.tela == Programador::ENCOMENDA || p.tela == Programador::CRIAR;
  if (teclado) {
    for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) if (escreve && c >= 32) { int nb = 0; const char *u = CodepointToUTF8(c, &nb); char b[8] = {}; std::memcpy(b, u, std::size_t(nb)); p.escrever(b); foco = -1; }
    if (escreve && (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))) p.apagar(false);
    if (escreve && foco < 0 && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) { p.enviar(); return false; }
  }
  if (voltar) { if (p.tela == Programador::INICIO) { p.fechar(); return true; } if (p.tela != Programador::PENSANDO) p.abrir(); return false; }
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
  const bool escreve = p.tela == Programador::ENCOMENDA || p.tela == Programador::CRIAR;
  DrawRectangleRec({0, 0, W, topo - 4}, Color{24, 27, 36, 255}); DrawRectangleRounded({marg + 2, 10, 20, 20}, 0.4f, 6, LARANJA); Hud::texto(f.bold, "C", marg + 7.5f, 11, 15, WHITE, false);
  Hud::texto(f.bold, "Cláudio Code", marg + 30, 9, 18, WHITE, false);
  if (!p.niveis.empty()) { const int nv = p.nivel(); const bool fim = nv + 1 >= int(p.niveis.size()); const char *s = fim ? TextFormat("%s · %d projetos", p.niveis[std::size_t(nv)].nome.c_str(), p.projetos) : TextFormat("%s · %d de %d pontos · %d projetos", p.niveis[std::size_t(nv)].nome.c_str(), p.pontos, p.niveis[std::size_t(nv) + 1].pontos, p.projetos);
    const float x0 = marg + 146, w = Hud::largura(f.reg, s, 13); if (x0 + w < W - 56) Hud::texto(f.reg, s, W - 58 - w, 12, 13, Color{190, 198, 210, 255}, false); }
  const Rectangle con = pe ? Rectangle{marg, topo, W - 2 * marg, (H - topo) * 0.42f} : Rectangle{marg, topo, W * 0.5f - 1.5f * marg, H - topo - marg}, lad = pe ? Rectangle{marg, con.y + con.height + marg, W - 2 * marg, H - con.y - con.height - 2 * marg} : Rectangle{W * 0.5f + marg * 0.5f, topo, W * 0.5f - 1.5f * marg, H - topo - marg};
  // ---- conversa ----
  DrawRectangleRounded(con, 0.03f, 6, Color{14, 16, 22, 255}); const float tam = 13.f * e, larg = con.width - 20;
  float hp = 0; if (escreve) hp = std::max(34.f * e, Hud::quebrar(f.reg, TextFormat("> %s_", p.prompt), 0, 0, larg, tam, WHITE, false) + 14.f);
  float y = con.y + con.height - hp - 8; // de baixo para cima: o mais novo sempre aparece
  for (int k = p.nLinhas - 1; k >= 0; --k) { const auto &l = p.linhas[std::size_t(k)]; const float h = Hud::quebrar(f.reg, l.t, 0, 0, larg, tam, WHITE, false); y -= h + 4; if (y < con.y + 6) break; Hud::quebrar(f.reg, l.t, con.x + 10, y, larg, tam, l.c); }
  if (escreve) { const Rectangle r{con.x + 4, con.y + con.height - hp - 2, con.width - 8, hp}; DrawRectangleRounded(r, 0.12f, 6, Color{30, 35, 46, 255}); Hud::quebrar(f.reg, TextFormat("> %s%s", p.prompt[0] ? p.prompt : "toque nas palavras ou digite", std::fmod(t, 1.f) < 0.5f ? "_" : ""), con.x + 10, r.y + 6, larg, tam, p.prompt[0] ? WHITE : Color{130, 138, 152, 255}); }
  if (p.tela == Programador::PENSANDO) for (int k = 0; k < 3; ++k) DrawCircleV({con.x + 20 + 14.f * float(k), con.y + con.height - 12 - 3.f * std::fabs(std::sin(t * 4.f + float(k) * 0.6f))}, 3.5f, LARANJA);
  // ---- botões ----
  botao(f, {W - 48, 0, 48, topo - 4}, "X", B_FECHAR, CINZA, 18);
  const float hb = 46.f * std::min(e, 1.2f), vao = 6;
  if (p.tela == Programador::INICIO) {
    if (!p.nLinhas) Hud::quebrar(f.reg, "Você é programador. Conte ao Cláudio, com as suas palavras, o que precisa ser feito. Quanto melhor o pedido, melhor fica o programa.", con.x + 10, con.y + 12, larg, 15.f * e, Color{206, 212, 222, 255});
    float yb = lad.y; const auto grande = [&](const char *a, const char *b, int id, Color c) { const Rectangle r{lad.x, yb, lad.width, hb * 1.45f}; botao(f, r, "", id, c); const auto cabe = [&](const Font &q, const char *s, float tm) { const float w = Hud::largura(q, s, tm); return w > r.width - 24 ? tm * (r.width - 24) / w : tm; }; Hud::texto(f.bold, a, r.x + 14, r.y + 8, cabe(f.bold, a, 17.f * e), WHITE, false); Hud::texto(f.reg, b, r.x + 14, r.y + 12 + 18.f * e, cabe(f.reg, b, 12.5f * e), Color{226, 232, 240, 230}, false); yb += r.height + vao; };
    const auto *a = p.atual(); if (a) grande("Pegar uma encomenda", TextFormat("%s · até R$ %.0f", a->cliente.c_str(), double(p.valorCheio() * 1.2f)), B_ENCOMENDA, VERDE);
    grande("Criar algo na rua", "Rampa, letreiro, robô, fogos…", B_CRIAR, AZUL); return;
  }
  if (p.tela == Programador::RESPOSTA) {
    float yb = lad.y; const auto linha = [&](const char *s, int id, Color c, bool at = true) { botao(f, {lad.x, yb, lad.width, hb}, s, id, c, 16.f * std::min(e, 1.2f), at); yb += hb + vao; };
    if (p.emEncomenda) { linha("Entregar ao cliente", B_ENTREGAR, VERDE, p.podeEntregar()); linha(p.podeCorrigir() ? "Pedir uma correção" : p.nTem == p.nPrecisa && p.testou ? "Nada para corrigir" : "Sem mais correções", B_CORRIGIR, AZUL, p.podeCorrigir()); linha("Trocar de cliente", B_OUTRA, CINZA); }
    else { linha("Criar outra coisa", B_CORRIGIR, AZUL); linha("Fechar e ver na rua", B_FECHAR, VERDE); }
    linha("Voltar ao início", B_INICIO, CINZA); return;
  }
  if (!escreve) return;
  const float hr = 42.f * std::min(e, 1.2f), yr = lad.y + lad.height - hr, w4 = (lad.width - 3 * vao) / 4.f;
  botao(f, {lad.x, yr, w4, hr}, letras ? "PALAVRAS" : "TECLADO", B_TECLADO, CINZA, 13.f * e); botao(f, {lad.x + w4 + vao, yr, w4, hr}, "APAGAR", B_APAGA, CINZA, 13.f * e, p.prompt[0]); botao(f, {lad.x + 2 * (w4 + vao), yr, w4, hr}, "LIMPAR", B_LIMPA, VERM, 13.f * e, p.prompt[0]); botao(f, {lad.x + 3 * (w4 + vao), yr, w4, hr}, "ENVIAR", B_ENVIAR, VERDE, 14.f * e, p.prompt[0]);
  const float alt = yr - vao - lad.y;
  if (letras) { // teclado da tela: 3 fileiras e a barra de espaço
    const float kh = (alt - 3 * vao) / 4.f, kw = (lad.width - 9 * 4.f) / 10.f; char l[4];
    for (int k = 0; k < 28; ++k) { const int li = k / 10, co = k % 10; letra(k, l); botao(f, {lad.x + float(co) * (kw + 4.f) + (li == 2 ? kw + 4.f : 0.f), lad.y + float(li) * (kh + vao), kw, kh}, l, B_LETRA + k, CINZA, 17); }
    botao(f, {lad.x, lad.y + 3 * (kh + vao), lad.width, kh}, "espaço", B_LETRA + 99, CINZA, 15); return;
  }
  const int total = quantas(p), pags = (total + POR_PAGINA - 1) / POR_PAGINA, de = (pagina % std::max(1, pags)) * POR_PAGINA; const float cw = (lad.width - 2 * vao) / 3.f, ch = (alt - 4 * vao) / 5.f;
  for (int k = 0; k < POR_PAGINA && de + k < total; ++k) { Color c; const char *s = texto(p, de + k, c); botao(f, {lad.x + float(k % 3) * (cw + vao), lad.y + float(k / 3) * (ch + vao), cw, ch}, s, B_PALAVRA + de + k, c, 13.5f * e); }
  if (pags > 1) botao(f, {lad.x + 2 * (cw + vao), lad.y + 4 * (ch + vao), cw, ch}, TextFormat("MAIS (%d/%d)", pagina % pags + 1, pags), B_MAIS, LARANJA, 14.f * e);
}
