#include "game/Radio.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

bool Radio::carregar(const std::string &p) {
  pasta = p + "/"; std::ifstream f(pasta + "estacoes.json"); if (!f) return false;
  const auto j = nlohmann::json::parse(f, nullptr, false); if (j.is_discarded() || !j.contains("estacoes")) { TraceLog(LOG_WARNING, "RJ: radio: estacoes.json com erro de escrita"); return false; }
  est.clear(); struct Anuncio { std::string nome, arquivo; }; std::vector<Anuncio> anuncios; // rodam por todas as estações: cada uma começa onde a outra parou
  if (const auto a = j.find("propagandas"); a != j.end()) for (const auto &q : *a) anuncios.push_back({q.value("nome", ""), "propaganda_" + std::to_string(anuncios.size() + 1) + ".ogg"});
  std::size_t vez = 0; const auto anuncio = [&]() -> const Anuncio * { return anuncios.empty() ? nullptr : &anuncios[vez++ % anuncios.size()]; };
  for (const auto &q : j["estacoes"]) {
    Estacao e; e.id = q.value("id", ""); e.nome = q.value("nome", "Rádio"); e.freq = q.value("freq", ""); e.genero = q.value("genero", ""); e.link = q.value("link", "");
    const auto poe = [&](const std::string &tit, const std::string &art, const std::string &arq) { Parte a{tit, art, arq, Tocador::duracao(pasta + arq), 0}; if (a.dur > 0.5f) { e.total += a.dur; e.grade.push_back(std::move(a)); } else TraceLog(LOG_WARNING, "RJ: radio: nao abri %s", arq.c_str()); };
    poe(e.nome, "vinheta", "slogan_" + e.id + ".ogg");
    if (q.value("noticias", false)) {
      for (int k = 0; k < 6; ++k) { e.grade.push_back({k == 2 ? "Previsão do tempo" : "Notícias da hora", e.nome, "", NOTICIA, k == 2 ? 2 : 1}); e.total += NOTICIA; if (k == 1 || k == 4) if (const Anuncio *a = anuncio()) poe(a->nome, "propaganda", a->arquivo); if (k == 3) for (const auto &m : q["faixas"]) poe(m.value("titulo", ""), m.value("artista", ""), m.value("arquivo", "")); }
    } else { int i = 0; for (const auto &m : q["faixas"]) { poe(m.value("titulo", ""), m.value("artista", ""), m.value("arquivo", "")); if (const int n = int(q["falas"].size()); n > 0) poe("Locutor", e.nome, "fala_" + e.id + std::to_string(i % n + 1) + ".ogg"); if (const Anuncio *a = i % 3 != 2 ? anuncio() : nullptr) poe(a->nome, "propaganda", a->arquivo); ++i; } }
    e.comeca = float(est.size()) * 61.f; if (!e.grade.empty()) est.push_back(std::move(e));
  }
  TraceLog(LOG_INFO, "RJ: radio: %d estacoes", int(est.size())); return !est.empty();
}
void Radio::descarregar() { toc.fechar(); link("", 0); }

void Radio::achar(int &p, float &onde) const { // onde a estação está agora, pelo relógio
  const Estacao &e = est[std::size_t(atual)]; float t = float(std::fmod(rel + double(e.comeca), double(e.total))); p = 0;
  while (p + 1 < int(e.grade.size()) && t >= e.grade[std::size_t(p)].dur) { t -= e.grade[std::size_t(p)].dur; ++p; }
  onde = std::min(t, e.grade[std::size_t(p)].dur);
}

void Radio::apertar(int b) {
  const int n = int(est.size()); if (!n) return; tMostra = 4;
  switch (b) {
  case ANTERIOR: atual = (atual + n - 1) % n; ligada = true; break;
  case PROXIMA: atual = (atual + 1) % n; ligada = true; break;
  case MENOS: vol = std::max(0.f, vol - 0.1f); break;
  case MAIS: vol = std::min(1.f, vol + 0.1f); ligada = true; break;
  case LIGA: ligada = !ligada; break;
  default: break;
  }
}

/** Rádio de verdade por link: só no navegador, com o tocador dele. */
void Radio::link(const char *url, float v) {
#ifdef __EMSCRIPTEN__
  if (linkAtual != url) { linkAtual = url; volLink = -1; MAIN_THREAD_EM_ASM({ var u = UTF8ToString($0); if (Module.atjRadio) { Module.atjRadio.pause(); Module.atjRadio = null; } if (u) { var a = new Audio(); a.crossOrigin = 'anonymous'; a.src = u; a.volume = 0; a.play().catch(function () {}); Module.atjRadio = a; } }, url); }
  if (*url && std::fabs(v - volLink) > 0.02f) { volLink = v; MAIN_THREAD_EM_ASM({ if (Module.atjRadio) Module.atjRadio.volume = $0; }, double(std::clamp(v, 0.f, 1.f))); }
#else
  (void)url; (void)v;
#endif
}

void Radio::update(float dt, bool dentro, float dist, const Noticiario &nt, bool chove) {
  if (est.empty()) return;
  rel += double(dt); if (tMostra > 0) tMostra -= dt;
  const float perto = dentro ? 1.f : dist < 14.f ? 0.45f * (1.f - dist / 14.f) : 0.f, v = ligada ? vol * vol * perto : 0.f;
  int p; achar(p, pos);
#ifdef __EMSCRIPTEN__
  if (const Estacao &e = est[std::size_t(atual)]; !e.link.empty()) { parte = p; naEstacao = atual; toc.fechar(); link(v > 0.004f ? e.link.c_str() : "", v); return; }
#endif
  link("", 0);
  if (v <= 0.0001f && toc.volume() < 0.01f) { toc.fechar(); parte = p; naEstacao = -1; return; } // longe ou desligada: só o relógio anda
  if (v > 0.0001f && (naEstacao != atual || p != parte)) { // entrou no ar outra parte da grade (ou outra estação, no meio do que já tocava)
    parte = p; naEstacao = atual; const Parte &a = est[std::size_t(atual)].grade[std::size_t(p)]; const Noticiario::Item *q = a.noticia == 2 ? &nt.previsao(chove) : a.noticia == 1 ? nt.da(seq++) : nullptr;
    toc.abrir(pasta.c_str(), q ? q->som.c_str() : a.arquivo.c_str(), pos);
  }
  toc.update(dt, v, dentro ? 0.f : 1.f);
}

void Radio::botoes(Rectangle *r, float W) { // ◄ [nome] ► − + liga: em cima, no meio
  const float w = std::min(430.f, W - 480.f), x = std::max(244.f, (W - w) * 0.5f), y = 8, b = 44; const float px[BOTOES] = {x, x + w - 4 * b, x + w - 3 * b, x + w - 2 * b, x + w - b}; for (int i = 0; i < BOTOES; ++i) r[i] = {px[i], y, b, ALTO};
}

void Radio::desenhar(const Hud::Fontes &f, float W, int apertado, bool toque) const {
  if (est.empty()) return;
  Rectangle r[BOTOES]; botoes(r, W); const float x = r[0].x, w = r[4].x + r[4].width - x; const Estacao &e = est[std::size_t(atual)]; const Color am{255, 212, 0, 255};
  const bool estreita = w < 300.f; // celular: o nome da estação não cabe entre as setas e desce para uma segunda linha
  DrawRectangleRounded({x, r[0].y, w, ALTO + (estreita ? LINHA : 0.f)}, 0.3f, 8, Color{14, 17, 24, 190});
  for (int i = 0; i < BOTOES; ++i) {
    if (apertado == i + 1) DrawRectangleRounded(r[i], 0.3f, 6, Color{255, 212, 0, 90});
    const float cx = r[i].x + r[i].width * 0.5f, cy = r[i].y + ALTO * 0.5f;
    if (i == 4) { const Color c = ligada ? Color{110, 226, 130, 255} : Color{226, 110, 100, 255}; DrawRing({cx, cy + 1}, 8, 10.5f, -60, 240, 24, c); DrawRectangleRec({cx - 1.3f, cy - 12, 2.6f, 11}, c); }
    else if (i < 2) { const float d = i ? 1.f : -1.f; Hud::tri({cx - 5 * d, cy - 9}, {cx + 7 * d, cy}, {cx - 5 * d, cy + 9}, WHITE); } // setas e sinais desenhados: a fonte não tem
    else { DrawRectangleRec({cx - 8, cy - 1.5f, 16, 3}, WHITE); if (i == 3) DrawRectangleRec({cx - 1.5f, cy - 8, 3, 16}, WHITE); }
  }
  const float tx = r[0].x + (estreita ? 8.f : 46.f), tw = estreita ? w - 16.f : r[1].x - tx - 4, ty = r[0].y + (estreita ? ALTO - 7.f : 5.f); const Parte *q = tocando(); char a[96], b[128]; std::snprintf(a, sizeof a, "%s %s", e.nome.c_str(), e.freq.c_str());
  if (!ligada) std::snprintf(b, sizeof b, "rádio desligado"); else if (tMostra > 0 && tMostra < 4.1f && int(vol * 10.f + 0.5f) != 7) std::snprintf(b, sizeof b, "%s · volume %d", e.genero.c_str(), int(vol * 10.f + 0.5f)); else if (!q) b[0] = 0; else std::snprintf(b, sizeof b, "%s · %s", q->titulo.c_str(), q->artista.c_str());
  float s = 15; const float la = Hud::largura(f.bold, a, s); if (la > tw) s *= tw / la; Hud::texto(f.bold, a, tx + (tw - Hud::largura(f.bold, a, s)) * 0.5f, ty, s, am, false);
  s = 13; const float lb = Hud::largura(f.reg, b, s); if (lb > tw) s *= tw / lb; Hud::texto(f.reg, b, tx + (tw - Hud::largura(f.reg, b, s)) * 0.5f, ty + (estreita ? 17.f : 20.f), s, Color{226, 230, 236, 255}, false);
  if (!toque && !estreita) Hud::texto(f.reg, "R troca   B liga   , .  volume", x + w * 0.5f - Hud::largura(f.reg, "R troca   B liga   , .  volume", 11) * 0.5f, r[0].y + ALTO + 2, 11, Color{255, 255, 255, 150});
}
