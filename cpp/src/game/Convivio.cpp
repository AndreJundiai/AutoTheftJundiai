#include "game/Convivio.hpp"
#include "game/Interiores.hpp"
#include "game/Salas.hpp"
#include <cstring>
#include <nlohmann/json.hpp>

bool Convivio::carregar(const std::string &arquivo, const Interiores &in) {
  char *txt = LoadFileText(arquivo.c_str()); if (!txt) return false;
  const auto j = nlohmann::json::parse(txt, nullptr, false); UnloadFileText(txt);
  if (!j.is_object() || !j.contains("convivio")) return false;
  const auto lista = [](const nlohmann::json &o, const char *n) { return o.value(n, Lista{}); };
  try {
    const auto &c = j.at("convivio"); constexpr const char *NOME[N_CASOS] = {"correr", "briga", "ligando", "vindo", "ferido", "procurado", "fome", "templo"};
    for (int k = 0; k < N_CASOS; ++k) casos[std::size_t(k)] = lista(c.at("casos"), NOME[k]);
    const auto &h = c.at("pronto_socorro"); hospital = {lista(h, "atende"), lista(h, "clientes"), false, {}}; hospitalCorrer = lista(h, "correr");
    const auto &p = c.at("penitenciaria"); prisao = {lista(p, "atende"), lista(p, "clientes"), false, lista(p, "presos")}; prisaoCorrer = lista(p, "correr");
    lugares.assign(in.catalogo().tipos.size(), {});
    for (std::size_t k = 0; k < lugares.size(); ++k) if (const auto &l = c.at("lugares"); l.contains(in.catalogo().tipos[k].id)) { const auto &q = l.at(in.catalogo().tipos[k].id); lugares[k] = {lista(q, "atende"), lista(q, "clientes"), q.value("templo", false), lista(q, "presos")}; }
  } catch (const nlohmann::json::exception &e) { TraceLog(LOG_WARNING, "RJ: convivio: %s", e.what()); return false; }
  return true;
}

void Convivio::atendente(const InteriorInfo &in, const char *t, float seg) { if (!t) return; baloes.falar(DONO + InteriorInfo::MAX_VAGAS, t, in.atX, in.chaoY, in.atZ, seg); ++falas; }

/** Fala o cliente mais perto do jogador (ou o seguinte, para não ser sempre o mesmo). */
void Convivio::cliente(const Interiores &i, const InteriorInfo &in, const Lista &l, const Olha &j) {
  const int n = i.presentes(in); int q = -1; float bd = 225.f; const int pula = n > 1 ? int(sorte() % unsigned(n)) : -1;
  for (int k = 0; k < n; ++k) { const auto c = i.cliente(in, k); const float d = (c.x - j.x) * (c.x - j.x) + (c.z - j.z) * (c.z - j.z); if (k != pula && d < bd) { bd = d; q = k; } }
  const char *t = q >= 0 ? uma(l) : nullptr; if (!t) return;
  const auto c = i.cliente(in, q); baloes.falar(DONO + q, t, c.x, in.chaoY - (in.vagas[q].pose == InteriorInfo::SENTADO ? 0.45f : 0.f), c.z, 3.6f); ++falas;
}

/** Correndo lá dentro há mais de meio segundo (uma bronca a cada 9 s). */
bool Convivio::correu(float dt, const Olha &j) {
  tCorre -= dt; correndo = j.aPe && j.vel > 4.5f ? correndo + dt : 0.f; if (correndo < 0.6f || tCorre > 0) return false; tCorre = 9.f; ++broncas; return true;
}

void Convivio::naSala(float dt, const Salas &s, Baloes &b, const Olha &j) {
  const bool cadeia = s.tipo() == Planta::PRISAO; const Lugar &l = cadeia ? prisao : hospital; if (const std::uint32_t q = cadeia ? 2 : 1; onde != q) entrou(q);
  const auto fala = [&](auto &&serve, const char *t) { int q = -1; float bd = 100.f; if (!t) return;
    for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); s.act[k] && serve(s.papel[k]) && !b.falando(i)) if (const float d = (s.x[k] - j.x) * (s.x[k] - j.x) + (s.z[k] - j.z) * (s.z[k] - j.z); d < bd) { bd = d; q = i; }
    if (q >= 0) { const auto k = std::size_t(q); b.falar(q, t, s.x[k], s.y[k] - (s.papel[k] == Papel::ESPERA ? 0.45f : 0.f), s.z[k], 3.6f); ++falas; } };
  const auto equipe = [](std::uint8_t p) { return p == Papel::MEDICO || p == Papel::ENFERMEIRA || p == Papel::CARCEREIRO || p == Papel::ATENDENTE; };
  if (correu(dt, j)) { fala(equipe, uma(cadeia ? prisaoCorrer : hospitalCorrer)); tFala = 4.f; }
  if ((tFala -= dt) > 0) return; tFala = 7.f + float(sorte() % 50u) * 0.1f;
  if (cadeia && sorte() % 2) fala([](std::uint8_t p) { return p == Papel::PRESO; }, uma(l.presos));
  else if (vez % 2) fala(equipe, uma(l.atende)); else fala([](std::uint8_t p) { return p == Papel::ESPERA; }, uma(l.clientes));
}

void Convivio::update(float dt, Interiores &i, const Salas &s, Baloes &sala, const Olha &j) {
  baloes.update(dt);
  if (s.ativa()) { if (s.tipo() == Planta::HOSPITAL || s.tipo() == Planta::PRISAO) naSala(dt, s, sala, j); return; }
  const InteriorInfo *in = i.atual(); if (!in || std::size_t(in->tipo) >= lugares.size() || i.catalogo().tipos[std::size_t(in->tipo)].propria) { if (onde) baloes.limpar(); onde = 0; tLiga = 0; return; } // saiu: a ligação não vai adiante
  const Lugar &l = lugares[std::size_t(in->tipo)]; char b[112];
  if (onde != in->semente) { baloes.limpar(); entrou(in->semente); }
  if (tLiga > 0) { // alguém está ligando para a polícia
    const float antes = tLiga; tLiga -= dt; if (antes > LIGA - 1.5f && tLiga <= LIGA - 1.5f) atendente(*in, uma(casos[LIGANDO]), 4.f);
    if (tLiga <= 0) { denuncia = ligou = true; atendente(*in, uma(casos[VINDO])); }
    tFala = 5.f; return;
  }
  if (i.susto > 0) return; // ninguém puxa conversa abaixado
  if (correu(dt, j)) { atendente(*in, uma(casos[CORRER])); tFala = 4.f; }
  if ((tFala -= dt) > 0) return; tFala = 7.f + float(sorte() % 50u) * 0.1f;
  const auto uvez = [&](unsigned bit) { if (disse & bit) return false; disse |= bit; return true; }; // uma vez por visita
  if (std::hypot(in->atX - j.x, in->atZ - j.z) < 16.f && uvez(1)) { // cumprimento: o balcão vê quem entrou
    const char *t = j.estrelas > 0 ? uma(casos[PROCURADO]) : uma(l.atende); if (!t) return;
    if (j.estrelas > 0) atendente(*in, t); else { std::snprintf(b, sizeof b, "%s! %s", j.hora >= 5 && j.hora < 12 ? "Bom dia" : j.hora >= 12 && j.hora < 18 ? "Boa tarde" : "Boa noite", t); atendente(*in, b); }
  } else if (j.vida < 40.f && uvez(2)) cliente(i, *in, casos[FERIDO], j);
  else if (in->comida && j.fome < 30.f && uvez(4)) atendente(*in, uma(casos[FOME]));
  else if (in->nPresos && sorte() % 2) { const int q = int(sorte() % unsigned(in->nPresos)); if (const char *t = uma(l.presos)) { const auto &g = in->presos[q]; baloes.falar(DONO + InteriorInfo::MAX_VAGAS + 1 + q, t, g.x, in->chaoY - (g.pose == InteriorInfo::SENTADO ? 0.45f : 0.f), g.z, 3.6f); ++falas; } }
  else cliente(i, *in, l.clientes, j);
}

bool Convivio::golpe(Interiores &i) {
  const InteriorInfo *in = i.atual(); if (!in || std::size_t(in->tipo) >= lugares.size() || i.catalogo().tipos[std::size_t(in->tipo)].propria) return false;
  if (lugares[std::size_t(in->tipo)].templo) { atendente(*in, uma(casos[TEMPLO])); return true; }
  i.assustar(SUSTO); if (tLiga <= 0 && !ligou) { tLiga = LIGA; atendente(*in, uma(casos[BRIGA])); }
  return false;
}
