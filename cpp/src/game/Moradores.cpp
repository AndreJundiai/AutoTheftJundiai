#include "game/Moradores.hpp"
#include "ai/Peds.hpp"
#include "ai/RoadGraph.hpp"
#include "map/Streamer.hpp"
#include "render/Multidao.hpp"
#include "ui/Baloes.hpp"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>
using namespace Fofoca;

namespace {
constexpr float APARECE = 78.f, SOME = 115.f, OUVE = 9.f; // m: ganha corpo, perde corpo, distância para escutar a conversa dos outros
constexpr float PAUSA = 60.f, FALA = 5.5f; // s: entre duas fofocas no mesmo balcão; balão de quem atende
bool madrugada(float h) { return h < 5.f || h >= 23.f; }
std::vector<std::string> lista(const nlohmann::json &j, const char *k) { std::vector<std::string> v; for (const auto &s : j.value(k, nlohmann::json::array())) v.push_back(s.get<std::string>()); return v; }
}

bool Moradores::carregar(const std::string &caminho) {
  std::ifstream f(caminho);
  const nlohmann::json j = f ? nlohmann::json::parse(f, nullptr, false) : nlohmann::json();
  if (!j.is_object() || j.value("moradores", nlohmann::json::array()).size() != std::size_t(N)) { TraceLog(LOG_ERROR, "ATJ: caso da fofoca: nao achei %s", caminho.c_str()); return false; }
  for (std::size_t i = 0; i < std::size_t(N); ++i) {
    const auto &m = j["moradores"][i]; Pessoa &p = gente[i];
    p.id = m.value("id", ""); p.nome = m.value("nome", ""); p.com = m.value("com", ""); p.oficio = m.value("oficio", ""); p.oi = m.value("oi", ""); p.mulher = m.value("mulher", false);
    p.voz = {m.value("voz", std::string("f"))[0], m.value("afinacao", 1.f)}; p.modelo = m.value("modelo", "");
    p.prefere[0] = lista(m, "manha"); p.prefere[1] = lista(m, "tarde"); p.prefere[2] = lista(m, "noite");
  }
  for (const auto &b : j["boatos"]) boatos.push_back({b.value("fez", ""), b.value("manchete", "")});
  manias = lista(j, "manias"); dias = lista(j, "dias"); numeros = lista(j, "numeros"); segredos = lista(j, "segredos"); alguem = j.value("alguem", "");
  diz = j.value("diz", ""); radio = j.value("radio", ""); ganhou = j.value("ganhou", ""); coisa = j.value("coisa", ""); fonte = j.value("fonte", ""); retorno = j.value("retorno", "");
  if (const auto b = j.value("balcao", nlohmann::json::object()); b.is_object()) { bcDiz = b.value("diz", ""); bcFoi = b.value("foi", ""); }
  for (const auto &[k, v] : j["falas"].items()) falas.emplace_back(k, v.get<std::string>());
  for (const auto &[k, v] : j["lugares"].items()) ondeTipo.emplace_back(k, v.get<std::string>());
  const auto &bt = j["batida"]; bVoce = bt.value("voce", ""); bFez = bt.value("atropelou", ""); bDia = bt.value("dia", "");
  for (std::size_t k = 0; k < 3; ++k) bQuantos[k] = bt["quantos"][k].get<std::string>();
  const auto &a = j["ajuste"]; const auto &c = a["confianca"];
  raio = a.value("raio_m", raio); velocidade = a.value("velocidade", velocidade); onibusDe = a.value("onibus_a_partir_de_m", onibusDe); velOnibus = a.value("velocidade_onibus", velOnibus);
  ficaMin = a.value("fica_min_s", ficaMin); ficaMax = a.value("fica_max_s", ficaMax); tEncontro = a.value("encontro_s", tEncontro); tHospital = a.value("hospital_s", tHospital);
  Ajuste &g = jogo.aj;
  g.confianca = c.value("inicio", g.confianca); g.espalhou = c.value("espalhou", g.espalhou); g.porMinuto = c.value("por_minuto", g.porMinuto); g.isca = c.value("isca", g.isca);
  g.erroAcusar = c.value("acusar_errado", g.erroAcusar); g.erroContra = c.value("contra_errado", g.erroContra); g.contraMim = c.value("contra_voce", g.contraMim); g.preveniu = c.value("avisou", g.preveniu);
  corpo.fill(-1); ultimo.fill(-1); leg.fill("");
  return !boatos.empty() && dias.size() == std::size_t(DIAS) && manias.size() == std::size_t(MANIAS) && numeros.size() > 30 && segredos.size() >= std::size_t(N);
}

void Moradores::vestir(const Multidao &m) { // procura uma variante que caia no modelo pedido
  for (Pessoa &p : gente) {
    const int alvo = m.indice(p.modelo.c_str());
    if (alvo < 0) { TraceLog(LOG_WARNING, "ATJ: caso da fofoca: nao achei o modelo %s", p.modelo.c_str()); continue; }
    for (int v = 1; v < 20000; ++v) if (m.tipo(v) == alvo) { p.variante = v; break; }
  }
}

void Moradores::novoCaso(std::uint32_t semente, int antes) {
  partidas = antes; boato = antes; rng = semente * 747796405u + 7u;
  jogo.nova(semente, antes == 0);
  conhecido.fill(false); jaFalou.fill(0); sabeBatida.fill(false); conversando = -1; contraFase = 0; contraX = contraC = -1; calmaBalcao = 0; novoNoMapa = -1;
  for (Fila &f : fila) f.n = f.k = 0;
  if (pronto) for (int i = 0; i < N; ++i) if (estado[std::size_t(i)] == NO_LUGAR) falta[std::size_t(i)] = 5 + frand() * 20;
}

const char *Moradores::texto(const char *k) const { for (const auto &f : falas) if (f.first == k) return f.second.c_str(); return ""; }

const char *Moradores::frase(char *o, std::size_t cap, const Versao &v, bool r) const {
  const char *q = v.quem >= 0 && v.quem < N ? gente[std::size_t(v.quem)].com.c_str() : v.quem == QUALQUER ? "???" : alguem.c_str();
  std::snprintf(o, cap, "%s %s %s %s %s, %s", r ? radio.c_str() : diz.c_str(), q, r ? ganhou.c_str() : boatos[std::size_t(boato) % boatos.size()].fez.c_str(),
                TextFormat("%s %s", v.numero >= 0 && v.numero < int(numeros.size()) ? numeros[std::size_t(v.numero)].c_str() : TextFormat("%d", v.numero), coisa.c_str()),
                lugares[std::size_t(v.lugar)].onde.c_str(), dias[std::size_t(v.dia)].c_str());
  return o;
}

void Moradores::legenda(int i, float seg) { leg[std::size_t(i)] = legBuf[std::size_t(i)].data(); balaoNovo[std::size_t(i)] = true; balaoSeg[std::size_t(i)] = seg; }

void Moradores::dizer(int i, const char *s) {
  std::snprintf(legBuf[std::size_t(i)].data(), 256, "%s", s); legenda(i, 4.5f);
  Fila &f = fila[std::size_t(i)]; f.n = 1; f.k = 0; f.seg = 0; f.p[0] = s;
}
void Moradores::falar(int i, const char *k) { dizer(i, texto(k)); }

void Moradores::falarVersao(int i, const Versao &v, bool r) {
  frase(legBuf[std::size_t(i)].data(), 256, v, r); legenda(i, 7.5f);
  Fila &f = fila[std::size_t(i)]; f.k = 0; f.seg = 0; f.n = 4; // os mesmos pedaços gravados por tools/voz/gerar.py
  std::snprintf(f.buf[0], 96, "%s %s %s", r ? radio.c_str() : diz.c_str(), v.quem >= 0 ? gente[std::size_t(v.quem)].com.c_str() : alguem.c_str(), r ? ganhou.c_str() : boatos[std::size_t(boato) % boatos.size()].fez.c_str());
  std::snprintf(f.buf[1], 96, "%s %s", v.numero >= 0 && v.numero < int(numeros.size()) ? numeros[std::size_t(v.numero)].c_str() : "", coisa.c_str());
  f.p[0] = f.buf[0]; f.p[1] = f.buf[1]; f.p[2] = lugares[std::size_t(v.lugar)].onde.c_str(); f.p[3] = dias[std::size_t(v.dia)].c_str();
}
void Moradores::falarFonte(int i, int q) {
  Fila &f = fila[std::size_t(i)]; std::snprintf(f.buf[4], 96, "%s %s.", fonte.c_str(), gente[std::size_t(q)].com.c_str());
  if (f.n > 0 && f.n < 6 && f.k < f.n) f.p[f.n++] = f.buf[4]; else { f.n = 1; f.k = 0; f.p[0] = f.buf[4]; }
  char *b = legBuf[std::size_t(i)].data(); const std::size_t n = std::strlen(b); std::snprintf(b + n, 256 - n, " %s", f.buf[4]); legenda(i, 9.f);
}
void Moradores::falarSegredo(int i, int s) {
  Fila &f = fila[std::size_t(i)]; f.k = 0; f.n = 1; std::snprintf(f.buf[4], 96, "%s %s.", retorno.c_str(), segredos[std::size_t(s)].c_str()); f.p[0] = f.buf[4];
  std::snprintf(legBuf[std::size_t(i)].data(), 256, "%s", f.buf[4]); legenda(i, 5.f);
}

bool Moradores::fofocaDoBalcao(std::uint32_t ponto, Vector3 quem, Voz::Jeito v) {
  if (!pronto || acabou() || (ponto == pontoBalcao && calmaBalcao > 0)) return false;
  const auto onde = [&](std::size_t k) -> const Lugar & { return lugares[std::size_t(estado[k] == NO_LUGAR ? lugar[k] : destino[k])]; };
  int m = -1; // quem está em casa ou no hospital ninguém viu; quem está neste mesmo lugar o jogador já vê
  for (int q = 0; q < N; ++q) {
    const auto k = std::size_t((vezBalcao + q) % N);
    if (estado[k] == EM_CASA || estado[k] == HOSPITAL || std::hypot(onde(k).x - quem.x, onde(k).z - quem.z) < 40.f) continue;
    if (!conhecido[k]) { m = int(k); break; }
    if (m < 0) m = int(k);
  }
  if (m < 0) return false;
  const auto k = std::size_t(m); vezBalcao = m + 1; pontoBalcao = ponto; calmaBalcao = PAUSA; ++contadas;
  Fila &f = fila[BALCAO]; f.n = 2; f.k = 0; f.seg = 0; // os mesmos pedaços gravados por tools/voz/gerar.py
  std::snprintf(f.buf[0], 96, "%s %s %s", bcDiz.c_str(), gente[k].com.c_str(), bcFoi.c_str());
  f.p[0] = f.buf[0]; f.p[1] = onde(k).onde.c_str();
  std::snprintf(legBuf[BALCAO].data(), 256, "%s %s.", f.p[0], f.p[1]); legenda(BALCAO, FALA);
  posBalcao = quem; vozBalcao = v;
  if (!conhecido[k]) { conhecido[k] = true; novoNoMapa = m; }
  return true;
}

void Moradores::viramAtropelo(float px, float pz) {
  if (!pronto) return;
  bool viu = false; float bd = 1e9f;
  for (int i = 0; i < N; ++i) { const auto k = std::size_t(i); if (estado[k] != EM_CASA && estado[k] != HOSPITAL && std::hypot(x[k] - px, z[k] - pz) < 55.f) sabeBatida[k] = viu = true; }
  if (!viu) return;
  for (int l = 0; l < LUGARES; ++l) if (const float d = std::hypot(lugares[std::size_t(l)].x - px, lugares[std::size_t(l)].z - pz); d < bd) { bd = d; lugarBatida = l; }
}
bool Moradores::falarBatida(int i) {
  const auto k = std::size_t(i);
  if (!sabeBatida[k] || lugarBatida < 0) return false;
  sabeBatida[k] = false;
  int n = 0, l = lugarBatida; const char *q = bVoce.c_str();
  switch (jogo.m[k].mania) { // a mesma mania do boato, aplicada ao que ele viu ou ouviu
    case Mania::DOBRA: n = 1; break;
    case Mania::MAIS_CINCO: n = 2; break;
    case Mania::TROCA_LUGAR: l = (l + 1) % LUGARES; break;
    case Mania::CULPA_VIZINHO: q = gente[(k + 1) % std::size_t(N)].com.c_str(); break;
    case Mania::ESCONDE_NOME: q = alguem.c_str(); break;
    case Mania::ADIANTA_DIA: break;
  }
  Fila &f = fila[k]; f.k = 0; f.n = 4;
  std::snprintf(f.buf[0], 96, "%s %s %s", diz.c_str(), q, bFez.c_str());
  f.p[0] = f.buf[0]; f.p[1] = bQuantos[std::size_t(n)].c_str(); f.p[2] = lugares[std::size_t(l)].onde.c_str(); f.p[3] = bDia.c_str();
  std::snprintf(legBuf[k].data(), 256, "%s %s %s, %s", f.p[0], f.p[1], f.p[2], f.p[3]); legenda(i, 6.f);
  return true;
}

int Moradores::semGravacao(const Voz &v, int &total) {
  int falta = 0; total = 0;
  const auto ver = [&](int i) { const Fila &f = fila[std::size_t(i)]; for (int k = 0; k < f.n; ++k) { ++total; if (v.duracao(f.p[k], i == BALCAO ? vozBalcao : gente[std::size_t(i)].voz) <= 0) { ++falta; TraceLog(LOG_WARNING, "ATJ: sem voz: %s", f.p[k]); } } };
  for (std::size_t l = 0; l < std::size_t(LUGARES) && l < ondeTipo.size(); ++l) lugares[l].onde = ondeTipo[l].second;
  for (int i = 0; i < N; ++i) {
    for (boato = 0; boato < int(boatos.size()); ++boato) for (int q = -1; q < N; ++q) { falarVersao(i, {q, 3 + (q + 1) * 4, (q + 1) % LUGARES, q + 1}, false); if (q >= 0) falarFonte(i, q); ver(i); falarVersao(i, {q, 30 - std::max(q, 0), 0, 0}, true); ver(i); }
    for (const auto &f : falas) { falar(i, f.first.c_str()); ver(i); }
    for (int s = 0; s < N; ++s) { falarSegredo(i, s); ver(i); }
    falarOi(i); ver(i);
    for (int m = 0; m < MANIAS; ++m) { jogo.m[std::size_t(i)].mania = Mania(m); sabeBatida[std::size_t(i)] = true; lugarBatida = 0; falarBatida(i); ver(i); }
  }
  pronto = true; // quem atende pode ter qualquer uma das três vozes
  for (const char t : {'f', 'm', 's'}) for (int i = 0; i < N; ++i) { calmaBalcao = 0; if (fofocaDoBalcao(1, {1e4f, 0, 1e4f}, {t, 1.f})) ver(BALCAO); }
  pronto = false; boato = 0;
  return falta;
}

void Moradores::avisar(const char *fmt, ...) { va_list a; va_start(a, fmt); std::vsnprintf(recado, sizeof recado, fmt, a); va_end(a); temRecado = true; }

const char *Moradores::paradeiro(int i, char *o, std::size_t cap) const {
  const auto k = std::size_t(i);
  const char *l = lugares[std::size_t(estado[k] == NO_LUGAR ? lugar[k] : destino[k])].onde.c_str();
  switch (estado[k]) {
    case NO_LUGAR: std::snprintf(o, cap, "está %s", l); break;
    case ANDANDO: std::snprintf(o, cap, "vai a pé e logo chega %s", l); break;
    case ONIBUS: std::snprintf(o, cap, "vem de ônibus e logo chega %s", l); break;
    case EM_CASA: std::snprintf(o, cap, "está em casa, dormindo"); break;
    case HOSPITAL: std::snprintf(o, cap, "está no hospital, já volta"); break;
  }
  return o;
}

bool Moradores::escolherLugares(const Streamer &mapa, const RoadGraph &g, float ax, float az) {
  if (g.empty() || ondeTipo.empty()) return false;
  if (tipos.empty()) return false;
  // de cada tipo, o mais perto; ficam os LUGARES tipos mais perto do centro do bairro
  struct C { float d = 1e9f; Lugar l; }; std::vector<C> c(tipos.size());
  mapa.forEachInterior([&](const InteriorInfo &in) {
    if (in.tipo < 0 || std::size_t(in.tipo) >= c.size()) return;
    if (std::none_of(ondeTipo.begin(), ondeTipo.end(), [&](const auto &o) { return o.first == tipos[std::size_t(in.tipo)]; })) return; // hospital, teatro, a casa do jogador…: não entram no caso
    const float d = std::hypot(in.portaX - ax, in.portaZ - az); C &q = c[std::size_t(in.tipo)];
    if (d >= q.d || d > raio) return;
    q.d = d; q.l.x = in.foraX; q.l.z = in.foraZ; q.l.rumo = std::atan2(in.foraX - in.portaX, in.foraZ - in.portaZ); q.l.tipo = in.tipo; std::snprintf(q.l.nome, sizeof q.l.nome, "%s", in.nome.c_str());
  });
  std::sort(c.begin(), c.end(), [](const C &a, const C &b) { return a.d < b.d; });
  if (c.size() < std::size_t(LUGARES) || c[LUGARES - 1].d > 1e8f) return false;
  std::sort(c.begin(), c.begin() + LUGARES, [](const C &a, const C &b) { return a.l.tipo < b.l.tipo; }); // ordem fixa: a mania "troca o lugar pelo seguinte" segue esta lista
  for (std::size_t k = 0; k < std::size_t(LUGARES); ++k) {
    lugares[k] = c[k].l;
    for (const auto &o : ondeTipo) if (o.first == tipos[std::size_t(c[k].l.tipo)]) lugares[k].onde = o.second;
    TraceLog(LOG_INFO, "ATJ: caso da fofoca: lugar %d: %s (%s) a %.0f m do centro do bairro", int(k), lugares[k].onde.c_str(), lugares[k].nome, double(c[k].d));
  }
  for (int i = 0; i < N; ++i) {
    const auto k = std::size_t(i);
    lugar[k] = destino[k] = i % LUGARES; estado[k] = NO_LUGAR; falta[k] = 15 + frand() * 30; chegouHa[k] = 0;
    x[k] = vaga(i, true); z[k] = vaga(i, false);
    float ox, oz, r; const float an = float(i) * 1.047f, d = 110.f + 25.f * float(i % 3);
    if (!g.naCalcada(ax + std::cos(an) * d, az + std::sin(an) * d, 60.f, ox, oz, r)) { ox = x[k]; oz = z[k]; }
    casaX[k] = ox; casaZ[k] = oz;
  }
  return true;
}

float Moradores::vaga(int i, bool eixoX) const {
  const auto k = std::size_t(i); const Lugar &l = lugares[std::size_t(estado[k] == NO_LUGAR ? lugar[k] : destino[k])];
  const float lado = (float(i) - 2.5f) * 0.95f + (i >= 3 ? 0.5f : -0.5f); // deixa a porta livre
  return eixoX ? l.x + std::cos(l.rumo) * lado : l.z - std::sin(l.rumo) * lado;
}

int Moradores::escolherDestino(int i, float hora) {
  const auto k = std::size_t(i);
  const int atual = lugar[k];
  if (frand() < 0.55f) for (int q = int(frand() * N), n = 0; n < N; ++n, q = (q + 1) % N) { // vai onde tem gente
    const auto o = std::size_t(q);
    if (q == i || estado[o] == EM_CASA || estado[o] == HOSPITAL) continue;
    const int l = estado[o] == NO_LUGAR ? lugar[o] : destino[o];
    if (l != atual) return l;
  }
  const auto &pf = gente[k].prefere[hora < 11.5f ? 0 : hora < 18.f ? 1 : 2];
  if (!pf.empty()) { const std::string &t = pf[std::size_t(frand() * float(pf.size())) % pf.size()]; for (int l = 0; l < LUGARES; ++l) if (l != atual && tipos[std::size_t(lugares[std::size_t(l)].tipo)] == t) return l; }
  return (atual + 1 + int(frand() * (LUGARES - 1))) % LUGARES;
}

void Moradores::tracar(int i, float dx, float dz, RoadGraph &g) {
  const auto k = std::size_t(i);
  static int nos[CAMINHO]; int n = 0; nPts[k] = 0; kPt[k] = 0;
  const int a = g.empty() ? -1 : g.nearestNode(x[k], z[k]), b = g.empty() ? -1 : g.nearestNode(dx, dz);
  if (a >= 0 && b >= 0 && a != b) n = g.astar(a, b, nos, CAMINHO - 1);
  for (int q = n - 1; q >= 0; --q) { // do começo para o fim, pela calçada da direita
    const RoadGraph::Node &N0 = g.nodes[std::size_t(nos[q])], &Np = g.nodes[std::size_t(nos[q < n - 1 ? q + 1 : q])], &Nn = g.nodes[std::size_t(nos[q > 0 ? q - 1 : q])];
    const float vx = Nn.x - Np.x, vz = Nn.z - Np.z, L = std::hypot(vx, vz);
    if (L < 0.1f) continue;
    float w = 7.f; for (std::uint32_t e = N0.first; e < N0.first + N0.count; ++e) { const RoadGraph::Edge &E = g.edges[g.adj[e]]; if (q > 0 && (E.a == std::uint32_t(nos[q - 1]) || E.b == std::uint32_t(nos[q - 1]))) w = E.w; }
    const float off = w * 0.5f + 1.4f; const Vector2 pt{N0.x - vz / L * off, N0.z + vx / L * off};
    pts[k][std::size_t(nPts[k]++)] = pt;
  }
  // o nó das pontas pode ficar depois da porta ou atrás de quem sai: sem o corte, a pessoa ia até a esquina e voltava
  const auto d = [](Vector2 a, Vector2 b) { return std::hypot(a.x - b.x, a.y - b.y); };
  const Vector2 aqui{x[k], z[k]}, fim{dx, dz}; auto &P = pts[k];
  while (nPts[k] > 0) { const std::size_t u = std::size_t(nPts[k] - 1); const Vector2 antes = u ? P[u - 1] : aqui; if (d(antes, fim) >= d(antes, P[u]) || d(P[u], fim) < 6.f) break; --nPts[k]; }
  while (kPt[k] < nPts[k]) { const std::size_t c0 = std::size_t(kPt[k]); const Vector2 prox = c0 + 1 < std::size_t(nPts[k]) ? P[c0 + 1] : fim; if (d(aqui, prox) >= d(P[c0], prox)) break; ++kPt[k]; }
  P[std::size_t(nPts[k]++)] = fim;
  if (rua && corpo[k] >= 0) rua->guiar(corpo[k], g, P[std::size_t(kPt[k])].x, P[std::size_t(kPt[k])].y); // o corpo segue a rota nova já
}

void Moradores::irPara(int i, int l, RoadGraph &g, float dJog) {
  const auto k = std::size_t(i);
  destino[k] = l; estado[k] = ANDANDO; jaFalou[k] = 0;
  for (unsigned &j : jaFalou) j &= ~(1u << i);
  const float dx = vaga(i, true), dz = vaga(i, false);
  tracar(i, dx, dz, g);
  if (std::hypot(dx - x[k], dz - z[k]) > onibusDe && dJog > APARECE && corpo[k] < 0) estado[k] = ONIBUS;
}

bool Moradores::levar(int xis, const Versao &v) {
  const int c = jogo.confidente(xis);
  if (jogo.fase != Fase::LIMPA || contraFase || c < 0 || jogo.m[std::size_t(xis)].fora) return false;
  contraX = xis; contraC = c; contraV = v; contraFase = 1;
  return true;
}

void Moradores::evento(const Event &e) {
  if (e.type != Ev::Internado) return;
  int i = doPedestre(int(e.b)); // o corpo já foi recolhido pela ambulância
  for (int q = 0; q < N && i < 0; ++q) if (ultimo[std::size_t(q)] == int(e.b)) i = q;
  if (i < 0) return;
  const auto k = std::size_t(i);
  corpo[k] = -1; estado[k] = HOSPITAL; falta[k] = tHospital; if (conversando == i) conversando = -1;
  if (hospX < 1e8f) { x[k] = hospX; z[k] = hospZ; }
  avisar("%s foi para o hospital. Logo volta para o bairro.", gente[k].nome.c_str());
}

int Moradores::perto(const Peds &p, float px, float pz) const {
  int m = -1; float bd = 3.f;
  for (int i = 0; i < N; ++i) {
    const auto k = std::size_t(i); const int c = corpo[k];
    if (c < 0 || p.state[std::size_t(c)] == Peds::CAIDO || p.state[std::size_t(c)] == Peds::FUGINDO) continue;
    const float d = std::hypot(x[k] - px, z[k] - pz); if (d < bd) { bd = d; m = i; }
  }
  return m;
}

void Moradores::encontros(Baloes &, Peds &p, float px, float pz) {
  for (int a = 0; a < N; ++a) for (int b = a + 1; b < N; ++b) {
    const auto i = std::size_t(a), j = std::size_t(b);
    if (estado[i] != NO_LUGAR || estado[j] != NO_LUGAR || lugar[i] != lugar[j] || chegouHa[i] < tEncontro || chegouHa[j] < tEncontro || (jaFalou[i] >> b & 1u) || a == conversando || b == conversando) continue;
    if (sabeBatida[i] || sabeBatida[j]) sabeBatida[i] = sabeBatida[j] = true;
    jaFalou[i] |= 1u << b; jaFalou[j] |= 1u << a;
    const int novo = jogo.encontro(a, b, lugar[i]);
    falta[i] = std::max(falta[i], 9.f); falta[j] = std::max(falta[j], 9.f); // terminam a conversa antes de sair
    if (novo < 0) continue;
    const int fala = novo == a ? b : a; const auto f = std::size_t(fala);
    const bool escutou = corpo[f] >= 0 && std::hypot(x[f] - px, z[f] - pz) < OUVE;
    if (corpo[f] >= 0 && std::hypot(x[f] - px, z[f] - pz) < 28.f) falarVersao(fala, jogo.m[f].disse, false);
    (void)p;
    if (escutou) { conhecido[f] = conhecido[std::size_t(novo)] = true; jogo.perguntar(fala); avisar("Você ouviu a conversa: %s contou para %s. Está no caderno.", gente[f].nome.c_str(), gente[std::size_t(novo)].nome.c_str()); }
    else if (conhecido[std::size_t(novo)]) avisar("A fofoca chegou primeiro: %s já ouviu o boato %s.", gente[std::size_t(novo)].nome.c_str(), lugares[std::size_t(lugar[i])].onde.c_str());
  }
}

void Moradores::update(float dt, float hora, RoadGraph &g, const Streamer &mapa, Peds &p, Voz *voz, Baloes &bal, float px, float pz, float ax, float az) {
  rua = &p;
  if (!pronto) {
    if ((tProcura -= dt) > 0) return;
    tProcura = 1.f;
    if (!escolherLugares(mapa, g, ax, az)) return;
    pronto = true;
  }
  const bool noite = madrugada(hora);
  if (!noite && !acabou()) jogo.passar(dt);
  for (int i = 0; i < N; ++i) {
    const auto k = std::size_t(i);
    int &c = corpo[k];
    if (c >= 0 && (!p.act[std::size_t(c)] || !p.guiado[std::size_t(c)])) { ultimo[k] = c; c = -1; semCorpo[k] = 0.5f; } else if (c >= 0) ultimo[k] = -1; // a rua foi refeita e ele sumiu: volta já
    if (c >= 0) { x[k] = p.x[std::size_t(c)]; y[k] = p.y[std::size_t(c)]; z[k] = p.z[std::size_t(c)]; }
    const float dj = std::hypot(x[k] - px, z[k] - pz);
    if (c >= 0 && dj > SOME && !p.socorrido[std::size_t(c)] && p.state[std::size_t(c)] != Peds::CAIDO) { p.largarGuiado(c); c = -1; }
    const bool visivel = estado[k] == NO_LUGAR || estado[k] == ANDANDO || (estado[k] == EM_CASA && !noite);
    if (c >= 0 && !visivel && !p.socorrido[std::size_t(c)] && p.state[std::size_t(c)] != Peds::CAIDO && p.foraDeVista(c)) { p.largarGuiado(c); c = -1; }
    semCorpo[k] -= dt;
    if (c < 0 && visivel && dj < APARECE && semCorpo[k] <= 0) {
      c = p.nascerGuiado(g, x[k], z[k], mapa.height(x[k], z[k]), gente[k].variante, velocidade);
      semCorpo[k] = 1.f; paradoHa[k] = 0;
      if (c >= 0 && estado[k] == ANDANDO && kPt[k] < nPts[k]) p.guiar(c, g, pts[k][std::size_t(kPt[k])].x, pts[k][std::size_t(kPt[k])].y);
    }
    const bool livre = c < 0 || p.state[std::size_t(c)] == Peds::ANDANDO || p.state[std::size_t(c)] == Peds::PARADO;
    if (conversando == i) { // de frente para o jogador até a conversa acabar
      if (c >= 0 && livre) p.parar(c, Multidao::CONVERSAR, 0.5f, std::atan2(px - x[k], pz - z[k]), true);
      continue;
    }
    if (contraFase && (estado[k] == NO_LUGAR || estado[k] == ANDANDO)) { // quem leva a verdade não passeia: vai direto
      const auto C = std::size_t(contraC); const int meu = estado[k] == NO_LUGAR ? lugar[k] : destino[k];
      const int la = contraFase == 1 && i == contraX && estado[C] != EM_CASA && estado[C] != HOSPITAL ? (estado[C] == NO_LUGAR ? lugar[C] : destino[C]) : contraFase == 2 && i == contraC ? bancaDe() : meu;
      if (la != meu) irPara(i, la, g, dj);
    }
    switch (estado[k]) {
      case NO_LUGAR: {
        chegouHa[k] += dt;
        if (c >= 0 && livre) {
          const float vx = vaga(i, true), vz = vaga(i, false);
          if (std::hypot(vx - x[k], vz - z[k]) > 3.f && p.state[std::size_t(c)] == Peds::ANDANDO) { if (p.chegou(c) || chegouHa[k] < dt * 1.5f || std::fmod(chegouHa[k], 3.f) < dt) p.guiar(c, g, vx, vz); }
          else if (p.state[std::size_t(c)] == Peds::ANDANDO) {
            const Lugar &l = lugares[std::size_t(lugar[k])]; int outro = -1;
            for (int o = 0; o < N; ++o) if (o != i && estado[std::size_t(o)] == NO_LUGAR && lugar[std::size_t(o)] == lugar[k]) outro = o;
            const bool prosa = outro >= 0; const float r = prosa ? std::atan2(x[std::size_t(outro)] - x[k], z[std::size_t(outro)] - z[k]) : l.rumo;
            p.parar(c, jogo.fase == Fase::FINAL_BOM ? Multidao::COMEMORAR : prosa && (int(chegouHa[k] / 3.f) + i) % 2 ? Multidao::CONVERSAR : Multidao::ESPERA, 2.5f, r, true);
          }
        }
        const bool preso = contraFase && ((contraFase == 1 && i == contraC) || (contraFase == 2 && i == contraX));
        if ((falta[k] -= dt) <= 0 && livre && !preso && !(contraFase == 1 && i == contraX)) {
          if (noite) { destino[k] = lugar[k]; estado[k] = ANDANDO; tracar(i, casaX[k], casaZ[k], g); jaFalou[k] = 0; }
          else irPara(i, escolherDestino(i, hora), g, dj);
        }
        break;
      }
      case ANDANDO: case ONIBUS: {
        const Vector2 fim = pts[k][std::size_t(std::max(0, nPts[k] - 1))];
        const bool paraCasa = std::hypot(fim.x - casaX[k], fim.y - casaZ[k]) < 0.5f;
        if (c >= 0) {
          if (p.state[std::size_t(c)] == Peds::ANDANDO && p.chegou(c)) { if (++kPt[k] < nPts[k]) p.guiar(c, g, pts[k][std::size_t(kPt[k])].x, pts[k][std::size_t(kPt[k])].y); }
          // caminho fechado: pula para o próximo ponto; longe dos olhos, vira só um ponto de novo
          if (std::hypot(x[k] - refX[k], z[k] - refZ[k]) > 2.f) { refX[k] = x[k]; refZ[k] = z[k]; paradoHa[k] = 0; }
          else if (p.state[std::size_t(c)] == Peds::ANDANDO && (paradoHa[k] += dt) > 6.f) {
            paradoHa[k] = 0;
            if (dj > 35.f && p.foraDeVista(c)) { p.largarGuiado(c); c = -1; semCorpo[k] = 8.f; }
            else if (kPt[k] + 1 < nPts[k]) { ++kPt[k]; p.guiar(c, g, pts[k][std::size_t(kPt[k])].x, pts[k][std::size_t(kPt[k])].y); }
            else kPt[k] = nPts[k]; // já está na porta
          }
        } else {
          float anda = (rapido ? 60.f : estado[k] == ONIBUS ? velOnibus : velocidade) * dt;
          while (anda > 0 && kPt[k] < nPts[k]) {
            const Vector2 q = pts[k][std::size_t(kPt[k])]; const float d = std::hypot(q.x - x[k], q.y - z[k]);
            if (d <= anda) { x[k] = q.x; z[k] = q.y; anda -= d; ++kPt[k]; } else { x[k] += (q.x - x[k]) / d * anda; z[k] += (q.y - z[k]) / d * anda; anda = 0; }
          }
        }
        if (kPt[k] >= nPts[k]) {
          chegouHa[k] = 0;
          if (paraCasa) estado[k] = EM_CASA; // na porta; de noite, entra quando ninguém está olhando
          else { estado[k] = NO_LUGAR; lugar[k] = destino[k]; falta[k] = ficaMin + frand() * (ficaMax - ficaMin); }
        }
        break;
      }
      case EM_CASA: if (!noite || contraFase) irPara(i, escolherDestino(i, hora), g, dj); break;
      case HOSPITAL: if ((falta[k] -= dt) <= 0) { irPara(i, escolherDestino(i, hora), g, 1e9f); estado[k] = ONIBUS; if (std::hypot(x[k] - vaga(i, true), z[k] - vaga(i, false)) > 900.f) { x[k] = casaX[k]; z[k] = casaZ[k]; tracar(i, vaga(i, true), vaga(i, false), g); } avisar("%s saiu do hospital e está voltando.", gente[k].nome.c_str()); } break;
    }
  }
  if (!noite) encontros(bal, p, px, pz);
  if (contraFase) { // o contra-boato anda com as pernas dos dois
    const auto X = std::size_t(contraX), C = std::size_t(contraC);
    if (contraFase == 1 && estado[X] == NO_LUGAR && estado[C] == NO_LUGAR && lugar[X] == lugar[C] && chegouHa[X] > tEncontro && chegouHa[C] > tEncontro) { contraFase = 2; avisar("%s contou para %s, que vai levar à banca.", gente[X].nome.c_str(), gente[C].nome.c_str()); }
    else if (contraFase == 2 && estado[C] == NO_LUGAR && lugar[C] == bancaDe() && chegouHa[C] > tEncontro) {
      contraFase = 0;
      const bool certo = jogo.contraBoato(contraX, contraV) == Resultado::CERTO;
      falar(contraC, certo ? "certo" : "errado");
      if (!certo) { char b[200]; frase(b, sizeof b, jogo.chegaNaBanca(contraX, contraV)); avisar("Chegou trocado: \"%s\" Refaça a conta e tente de novo.", b); }
    }
  }
  // vozes: um pedaço depois do outro; o balão e o som acompanham a pessoa
  if ((calmaBalcao -= dt) < PAUSA - FALA && novoNoMapa >= 0) { avisar("%s agora aparece no seu mapa.", gente[std::size_t(novoNoMapa)].nome.c_str()); novoNoMapa = -1; }
  for (int i = 0; i <= BALCAO; ++i) {
    const auto k = std::size_t(i); Fila &f = fila[k]; const int c = i < N ? corpo[k] : -1, dono = DONO + i;
    if (i < N ? c < 0 : std::hypot(posBalcao.x - px, posBalcao.z - pz) > Voz::ALCANCE) { f.n = f.k = 0; balaoNovo[k] = false; continue; }
    const Vector3 pos = i < N ? Vector3{x[k], p.y[std::size_t(c)], z[k]} : posBalcao;
    if (balaoNovo[k]) { bal.falar(dono, leg[k], pos.x, pos.y, pos.z, balaoSeg[k]); balaoNovo[k] = false; if (voz) voz->calar(dono); }
    bal.mover(dono, pos.x, pos.y, pos.z);
    if (!voz) continue;
    voz->mover(dono, {pos.x, pos.y + 1.6f, pos.z});
    if (f.k < f.n && !voz->falando(dono) && voz->vaga()) voz->dizer(dono, f.p[f.k++], i < N ? gente[k].voz : vozBalcao, {pos.x, pos.y + 1.6f, pos.z}, 1.15f);
  }
}
