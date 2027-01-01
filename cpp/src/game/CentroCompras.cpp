#include "core/Dinheiro.hpp"
#include "game/CentroCompras.hpp"
#include "audio/Som.hpp"
#include "map/Streamer.hpp"
#include "world/Obra.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <algorithm>
#include <cmath>

namespace {
using PlantaShopping::RECUO; using PlantaShopping::SOBE;
constexpr float ESC_POCO = 24.2f, PERTO = 75.f, LONGE = 95.f /* m da porta em que há gente */, CORTINA = 56.f /* daqui para longe o interior não é desenhado */, ESC_L = 0.78f /* meia largura da porta da escada, na garagem */, ESCONDE = 60.f /* m para baixo: onde fica a grade recolhida */;
}

bool CentroCompras::carregar(const std::string &arquivo, const std::string &pastaCinema, bool cache) { if (!dados.carregar(arquivo)) return false; cine.lerCartaz(pastaCinema, cache); for (std::size_t k = 0; k < 2; ++k) dados.centro[k].filmes = cine.naParede(int(k));
  if (const char *d = std::getenv("ATJ_DIA")) diaFesta = d; else if (cache) diaFesta = Festas::hoje(); return true; } // nos testes, sem festa: o resultado não depende do dia

void CentroCompras::criar(const Shader &mundo, Multidao *md, const std::string &pastaSom, const std::string &pastaCinema) {
  gente.criar(md, mundo); for (Estacionamento &e : patios) e.criar(mundo, md); cine.criar(mundo, md, pastaCinema); brinca.criar(mundo); festa.criar(mundo, md, dados, diaFesta); using namespace PlantaShopping; pasta = pastaSom; mat = LoadMaterialDefault(); mat.shader = mundo; std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1};
  { MeshData q; q.param = -1; q.mat = Mat::INTERIOR; Obra o{q, cv, ci, f, 0}; const int n = int((U1 - U0) / DEGRAU + 0.5f); const float alt = SOBE * DEGRAU / (U1 - U0);
    for (int i = -1; i < n; ++i) { const float u = U0 + DEGRAU * (float(i) + 0.5f), y = alt * float(i); o.caixa(u, 0, DEGRAU * 0.5f, MEIA, y - alt - 0.05f, y, Color{118, 124, 130, 255}); o.caixa(u - DEGRAU * 0.46f, 0, 0.03f, MEIA, y, y + 0.006f, Color{232, 196, 60, 255}); } q.indexar(); degraus = q.upload(); }
  { MeshData q; q.param = -1; q.mat = Mat::INTERIOR; Obra o{q, cv, ci, f, 0}; o.caixa(0, 0, 0.75f, 0.014f, -0.014f, 0.014f, Color{196, 200, 206, 255}); for (const float s : {-1.f, 1.f}) for (int k = 0; k < 2; ++k) { const float r = k ? 0.15f : 0.2f, u = s * (0.52f + 0.07f * float(k)); const Color c = k ? Color{196, 52, 44, 255} : Color{34, 36, 42, 255}; o.caixa(u, 0, 0.028f, r, -r * 0.55f, r * 0.55f, c); o.caixa(u, 0, 0.027f, r * 0.55f, -r, r, c); o.caixa(u, 0, 0.026f, r * 0.8f, -r * 0.8f, r * 0.8f, c); } q.indexar(); barra = q.upload(); }
  { MeshData q; q.param = -1; q.mat = Mat::INTERIOR; Obra o{q, cv, ci, f, 0}; o.caixa(0, 0, 0.21f, 0.15f, 0, 0.018f, Color{150, 74, 46, 255}); o.caixa(-0.07f, 0, 0.065f, 0.065f, 0.018f, 0.045f, Color{214, 160, 84, 255}); o.caixa(-0.07f, 0, 0.07f, 0.07f, 0.045f, 0.06f, Color{96, 150, 70, 255}); o.caixa(-0.07f, 0, 0.062f, 0.062f, 0.06f, 0.1f, Color{214, 160, 84, 255}); o.caixa(0.1f, 0.05f, 0.036f, 0.036f, 0.018f, 0.16f, Color{236, 238, 240, 255}); o.caixa(0.1f, -0.06f, 0.05f, 0.03f, 0.018f, 0.075f, Color{196, 52, 44, 255}); for (int k = 0; k < 4; ++k) o.caixa(0.065f + 0.022f * float(k), -0.06f, 0.007f, 0.007f, 0.075f, 0.11f + 0.012f * float(k % 2), Color{244, 206, 96, 255}); q.indexar(); bandeja = q.upload(); }
  { MeshData q; q.param = -1; q.mat = Mat::INTERIOR; Obra o{q, cv, ci, f, 0}; const float a = FOLHA * 0.5f, h = PORTA_ALTO; constexpr Color M{128, 134, 142, 255}; for (const float s : {-1.f, 1.f}) o.caixa(s * (a - 0.03f), 0, 0.03f, 0.025f, 0, h, M); for (const float y : {0.02f, 1.0f, 2.5f, h - 0.06f}) o.caixa(0, 0, a, 0.022f, y, y + 0.05f, M); o.caixa(0, 0, a - 0.1f, 0.006f, 1.35f, 1.43f, Color{214, 236, 240, 255}); q.indexar(); folha = q.upload(); }
  { MeshData q; q.param = -1; q.mat = Mat::INTERIOR; Obra o{q, cv, ci, f, 0}; for (float y = 0.03f; y < PORTA_ALTO; y += 0.13f) o.caixa(0, 0, PORTA, 0.02f, y, y + 0.085f, Color{118, 122, 128, 255}); q.indexar(); grade = q.upload(); }
  { MeshData q; q.param = -1; q.mat = Mat::LUZ_INTERIOR; Obra o{q, cv, ci, f, 0}; o.caixa(0, 0, PORTA, 0.02f, 0, PORTA_ALTO, Color{232, 212, 170, 255}); for (int k = -2; k <= 2; ++k) { q.mat = Mat::INTERIOR; o.caixa(FOLHA * float(k), -0.03f, 0.04f, 0.02f, 0, PORTA_ALTO, Color{96, 100, 108, 255}); } q.indexar(); cortina = q.upload(); }
}
void CentroCompras::descarregar(Physics &phys) { for (auto *bs : {&barreira, &descida}) for (Barreira &b : *bs) if (!b.corpo.IsInvalid()) { phys.bodies().RemoveBody(b.corpo); phys.bodies().DestroyBody(b.corpo); b = {}; }
  for (Estacionamento &e : patios) e.descarregar(phys); cine.descarregar(phys); brinca.descarregar(); festa.descarregar(phys); gente.esvaziar(); for (Mesh *m : {&degraus, &bandeja, &barra, &folha, &grade, &cortina}) { if (m->vertexCount) UnloadMesh(*m); *m = Mesh{}; } musica.fechar(); voz.fechar(); }

// ---------------------------------------------------------------- o lugar no mapa
void CentroCompras::achar(const Streamer &mapa, Physics &phys) {
  bool tem[2]{};
  mapa.forEachShopping([&](const ShoppingInfo &s) {
    if (s.qual < 0 || s.qual > 1 || !s.planta) return; const auto q = std::size_t(s.qual); tem[q] = true; Lugar &l = lugar[q]; if (l.ok && l.planta == s.planta) return;
    if (ativo && centro == s.qual) despovoar(); l = {true, s.x, s.y, s.z, s.yaw, s.f, s.planta}; if (s.patio) patios[q].lugar(s.patio, &dados.centro[q].patio, phys);
    if (Barreira &b = barreira[q]; b.corpo.IsInvalid()) { b.corpo = phys.bodies().CreateAndAddBody(JPH::BodyCreationSettings(new JPH::BoxShape(JPH::Vec3(PlantaShopping::PORTA, PlantaShopping::PORTA_ALTO * 0.5f, 0.12f), 0.02f), JPH::RVec3(s.x, s.y - ESCONDE, s.z), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), s.yaw), JPH::EMotionType::Static, Layer::STATIC), JPH::EActivation::DontActivate); b.fechada = false; b.x = s.x; b.y = s.y; b.z = s.z; }
    if (s.planta->garagem > 0) { Barreira &b = descida[q]; const Vector3 g = s.planta->portaBaixo; b.x = g.x; b.y = g.y; b.z = g.z; b.fechada = false; if (b.corpo.IsInvalid()) b.corpo = phys.bodies().CreateAndAddBody(JPH::BodyCreationSettings(new JPH::BoxShape(JPH::Vec3(ESC_L, 1.3f, 0.1f), 0.02f), JPH::RVec3(g.x, g.y - ESCONDE, g.z), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), s.yaw), JPH::EMotionType::Static, Layer::STATIC), JPH::EActivation::DontActivate); }
  });
  for (int q = 0; q < 2; ++q) if (!tem[q] && lugar[std::size_t(q)].ok) { if (ativo && centro == q) despovoar(); lugar[std::size_t(q)].ok = false; if (dados.centro[std::size_t(q)].patio.tem) patios[std::size_t(q)].lugar(nullptr, nullptr, phys); }
}

CentroCompras::Local CentroCompras::local(int q, const Vector3 &p) const { const Lugar &l = lugar[std::size_t(q)]; const float dx = p.x - l.f.ox, dz = p.z - l.f.oz; return {dx * l.f.ex + dz * l.f.ez, dx * l.f.ix + dz * l.f.iz, p.y - l.y}; }
bool CentroCompras::contem(int q, const Vector3 &p) const { if (!lugar[std::size_t(q)].ok) return false; const Local c = local(q, p); return c.y > -1.f && c.y < 16.f && ((c.v > -RECUO + 0.2f && c.v < PlantaShopping::FUNDO && std::fabs(c.u) < PlantaShopping::L) || naAlaNova(q, c) || naSala(q, c)); }
bool CentroCompras::naAlaNova(int q, const Local &c) const { using namespace PlantaShopping; const auto &pl = lugar[std::size_t(q)].planta; if (!pl || !pl->ala) return false; const Ala a = ALA[q]; const float u = c.u - a.u, v = c.v - a.v; return (std::fabs(u) < L + 0.1f && v > -0.1f && v < FUNDO) || (q == 0 && c.u > GAL_U0 && c.u < GAL_U1 && c.v > FUNDO - 0.1f && c.v < GAL_V1 + 0.1f); }
bool CentroCompras::naSala(int q, const Local &c) const { using namespace PlantaShopping; const auto &pl = lugar[std::size_t(q)].planta; return pl && pl->cinema && c.y > SOBE - 1.f && c.v > FUNDO - 0.1f && c.v < Sala::V1 && c.u > Sala::U0 - 0.3f && c.u < Sala::U1 + 0.3f; }
float CentroCompras::luz(const Vector3 &p, int dia, float hora) const { return contem(centro, p) && naSala(centro, local(centro, p)) ? cine.luz() : aberto(centro, dia, hora) ? 1.f : 0.45f; } // depois das dez só o cinema funciona: corredor à meia-luz
bool CentroCompras::abriga(const Vector3 &p) const { return contem(0, p) || contem(1, p) || naGaragem(p); }
bool CentroCompras::naGaragem(const Vector3 &p, float *y) const { for (std::size_t q = 0; q < 2; ++q) if (const Patio *g = patios[q].mapa(); g && g->coberto && lugar[q].ok && p.y < lugar[q].y - 0.6f && g->dentro(p.x, p.z)) { if (y) { float a, w; g->local(p.x, p.z, a, w); *y = g->alto(a, w); } return true; } return false; }

void CentroCompras::estacionar(float dt, Vivo &v, Vehicle *const *cars, int n, int dirige, const Vector3 &olho, bool fraco) {
  const Vector3 p = dirige >= 0 ? cars[dirige]->position(v.phys) : v.player.position(); float bd = 1e9f; for (int q = 0; q < 2; ++q) if (patios[std::size_t(q)].ok()) if (const float d = std::hypot(p.x - lugar[std::size_t(q)].x, p.z - lugar[std::size_t(q)].z); d < bd) { bd = d; qPatio = q; }
  for (int q = 0; q < 2; ++q) { Estacionamento &e = patios[std::size_t(q)]; const int antes = e.carro; e.update(dt, v, cars, n, dirige, olho, movimento(q, v), almoco(v.dia), dados, fraco); if (e.carro >= 0 && e.carro != antes) patios[std::size_t(1 - q)].esquecer(e.carro);
    if (e.estrela) { estrela = std::max(estrela, e.estrela); e.estrela = 0; } if (e.pedeTaxi) { e.pedeTaxi = false; pedeTaxi = true; }
    if (e.pedeElevador) { e.pedeElevador = false; char b[128]; if (barrado(q, v, procura, b, sizeof b)) v.avisar(b, 4.f); else elevador(q, v); } }
}

bool CentroCompras::aberto(int c, int dia, float hora) const { (void)c; const auto &h = dados.horario; return domingo(dia) ? hora >= h.abreDom && hora < h.fechaDom : hora >= h.abre && hora < h.fecha; }
/** Quem tem ingresso passa pela porta mesmo com as lojas fechadas, até uma hora depois do filme. */
bool CentroCompras::atende(int c, const Vivo &v) const { return aberto(c, v.dia, v.hora) || (lugar[std::size_t(c)].planta && lugar[std::size_t(c)].planta->cinema && cine.vale(v.relogio())); }

/** Por que a porta está fechada para o jogador (vazio = pode entrar). */
bool CentroCompras::barrado(int q, const Vivo &v, int estrelas, char *b, std::size_t n) const {
  const auto &h = dados.horario; const auto &c = dados.centro[std::size_t(q)];
  if (!atende(q, v)) { std::snprintf(b, n, "%s fechado. Abre às %.0f h%s.", c.nome.c_str(), double(domingo(v.dia) ? h.abreDom : h.abre), domingo(v.dia) ? " no domingo" : ""); return true; }
  if (estrelas >= dados.regras.estrelas) { std::snprintf(b, n, "Guarda: \"Com a polícia atrás do senhor, aqui não entra.\""); return true; }
  if (expulsoAte[std::size_t(q)] > v.relogio()) { std::snprintf(b, n, "Guarda: \"O senhor foi convidado a sair. Volte em %d h.\"", int(std::ceil(expulsoAte[std::size_t(q)] - v.relogio()))); return true; }
  return false;
}

/** Portas que correm quando alguém chega e a grade que desce quando o jogador não pode entrar. */
void CentroCompras::portas(float dt, Vivo &v, int estrelas) {
  const Vector3 p = v.player.position(); procura = estrelas;
  for (int q = 0; q < 2; ++q) {
    const Lugar &l = lugar[std::size_t(q)]; Barreira &b = barreira[std::size_t(q)]; if (!l.ok) continue; const float d = std::hypot(p.x - l.x, p.z - l.z); char t[128]; const bool fecha = !(dentro && centro == q) && barrado(q, v, estrelas, t, sizeof t);
    if (fecha != b.fechada && !(fecha && d < 1.2f)) { b.fechada = fecha; v.phys.bodies().SetPosition(b.corpo, JPH::RVec3(l.x - std::sin(l.yaw) * 0.9f, l.y + (fecha ? PlantaShopping::PORTA_ALTO * 0.5f : -ESCONDE), l.z - std::cos(l.yaw) * 0.9f), JPH::EActivation::DontActivate); }
    if (Barreira &e = descida[std::size_t(q)]; l.planta->garagem > 0 && !e.corpo.IsInvalid()) { // a grade lá embaixo desce junto, mas nunca prende quem está na escada
      const Local c = local(q, p); const bool naEscada = c.y < 0.5f && c.y > -l.planta->garagem - 1.f && c.v > ESC_POCO && std::fabs(c.u - 25.f) < 5.2f; const float de = std::hypot(p.x - e.x, p.z - e.z) + std::fabs(p.y - e.y);
      if (fecha != e.fechada && !(fecha && (naEscada || de < 1.f))) { e.fechada = fecha; v.phys.bodies().SetPosition(e.corpo, JPH::RVec3(e.x, e.y + (fecha ? 1.3f : -ESCONDE), e.z), JPH::EActivation::DontActivate); }
      e.desce += ((e.fechada ? 1.f : 0.f) - e.desce) * std::min(1.f, dt * 4.f); if (e.fechada && de < 2.6f && (e.disse -= dt) <= 0) { e.disse = 7.f; v.avisar(t, 4.f); } else if (de > 6.f) e.disse = 0;
    }
    b.desce += ((b.fechada ? 1.f : 0.f) - b.desce) * std::min(1.f, dt * 4.f);
    if (b.fechada && d < 3.2f && (b.disse -= dt) <= 0) { b.disse = 7.f; v.avisar(t, 4.f); } else if (d > 6.f) b.disse = 0;
    bool alguem = !b.fechada && d < 4.2f; if (ativo && centro == q && !b.fechada) for (int i = 0; i < Salas::N && !alguem; ++i) if (const auto k = std::size_t(i); gente.act[k]) alguem = std::hypot(gente.x[k] - l.x, gente.z[k] - l.z) < 3.2f && gente.y[k] < l.y + 2.f;
    b.abre += ((alguem ? 1.f : 0.f) - b.abre) * std::min(1.f, dt * 3.5f);
  }
}

// ---------------------------------------------------------------- gente
int CentroCompras::postoLivre(std::uint8_t p, float y) { const auto &g = gente.de().postos; const int n = int(g.size()); int outro = -1; if (!n) return -1; const float raio = p == Papel::PORTA_LOJAS ? 1e9f : 34.f; for (int t = 0, i = int(sorte() % unsigned(n)); t < n; ++t, i = (i + 1) % n) if (g[std::size_t(i)].papel == p && gente.livre(i) && ate(g[std::size_t(i)]) < raio) { if (y < -1e8f || std::fabs(g[std::size_t(i)].y - y) < 1.5f) return i; if (outro < 0) outro = i; } return outro; }
/** Próximo lugar de quem passeia: vitrine, banco ou mesa; de vez em quando, no outro andar. */
int CentroCompras::destino(float y) { if (sorte() % 5u == 0) y = -1e9f; const unsigned d = sorte() % 10u; int p = -1; if (d < 3) p = postoLivre(Papel::MESA, y); else if (d == 3) p = postoLivre(Papel::BANCO, y); else if (d == 4) p = postoLivre(Papel::PEDIDO, y); return p >= 0 ? p : postoLivre(Papel::VITRINE, y); }
float CentroCompras::movimento(int q, const Vivo &v) const { const auto &p = dados.publico; return aberto(q, v.dia, v.hora) ? std::clamp(float(alvoDePublico(v)) / float(std::max(1, p.maximo)), 0.f, 1.f) : 0.f; }
int CentroCompras::alvoDePublico(const Vivo &v) const {
  const auto &p = dados.publico; const auto &h = dados.horario; const float abre = domingo(v.dia) ? h.abreDom : h.abre, t = std::clamp(v.hora - abre, 0.f, float(p.horas.size()) - 1.f); const auto i = std::size_t(t); const float a = p.horas[i], b = p.horas[std::min(i + 1, p.horas.size() - 1)];
  return std::min(p.maximo, int(float(p.minimo) + (a + (b - a) * (t - float(i))) * (sabado(v.dia) ? p.sabado : 1.f) * float(p.maximo - p.minimo)));
}
void CentroCompras::dizer(int i, const char *t, float seg) { if (i < 0) return; const auto k = std::size_t(i); gente.baloes.falar(i, t, gente.x[k], gente.y[k], gente.z[k], seg); }
void CentroCompras::falar(int i, int tipo, float seg) { const auto &F = dados.falas[std::size_t(tipo)]; dizer(i, F[std::size_t(vez++) % F.size()].c_str(), seg); }
int CentroCompras::guardaPerto(const Vector3 &p) const { int b = -1; float bd = 1e9f; for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); gente.act[k] && gente.papel[k] == Papel::GUARDA) if (const float d = std::hypot(gente.x[k] - p.x, gente.z[k] - p.z) + 5.f * std::fabs(gente.y[k] - p.y); d < bd) { bd = d; b = i; } return b; }
int CentroCompras::pessoaPerto(const Vector3 &p) const { int b = -1; float bd = 1.7f; for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); gente.act[k] && !gente.rola[k] && std::fabs(gente.y[k] - p.y) < 1.5f && (gente.papel[k] == Papel::VITRINE || gente.papel[k] == Papel::GUARDA || gente.papel[k] == Papel::FAXINA)) if (const float d = std::hypot(gente.x[k] - p.x, gente.z[k] - p.z); d < bd) { bd = d; b = i; } return b; }
bool CentroCompras::temJogo(int q, int tipo) const { for (const auto &a : dados.centro[std::size_t(q)].andares) for (const auto &l : a.lojas) if (l.tipo == tipo && l.aberta) return true; return false; }
const DadosShopping::Loja *CentroCompras::naVaga(int n) const { const auto &c = dados.centro[std::size_t(centro)]; const auto a = std::size_t(n / DadosShopping::VAGAS); if (n < 0 || a >= c.andares.size()) return nullptr; for (const auto &l : c.andares[a].lojas) if (l.vaga == n % DadosShopping::VAGAS) return &l; return nullptr; }
/** Quem atende na loja: a pessoa do balcão mais perto da ação dela. */
int CentroCompras::donoDaVaga(int n) const { for (const Planta::Acao &a : gente.de().acoes) if (a.id == AcaoSala::BALCAO + n) { int b = -1; float bd = 4.f; for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); gente.act[k] && gente.papel[k] == Papel::VENDEDOR && std::fabs(gente.y[k] - a.y) < 1.5f) if (const float d = std::hypot(gente.x[k] - a.x, gente.z[k] - a.z); d < bd) { bd = d; b = i; } return b; } return -1; }

/** O jogador chegou perto: funcionários nos lugares e o público da hora, já espalhado. */
void CentroCompras::povoar(int q, Vivo &v, int limite) {
  centro = q; ativo = true; gente.habitar(lugar[std::size_t(q)].planta.get(), limite); rumo.fill(PASSEIA); fica.fill(0); tChega = 2; tFala = 3; tGuarda = 0;
  const Multidao *md = v.player.modelos(); const auto mod = [&](const char *n) { return md ? md->indice(n) : -1; }; const int pm = mod("tipo_policial_m"), pf = mod("tipo_policial_f"), gari = mod("tipo_gari"); const auto &g = gente.de().postos; const bool fraco = limite < Salas::N;
  olho = contem(q, v.player.position()) ? v.player.position() : Vector3{lugar[std::size_t(q)].x, lugar[std::size_t(q)].y, lugar[std::size_t(q)].z}; quantosTrabalham = 0; for (int i = 0; i < Salas::N; ++i) { tTrab = 0; trabalhadores(1.f, v, limite); }
  const float base = lugar[std::size_t(q)].y; for (int k = 0; k < (fraco ? 2 : 3); ++k) if (const int p = postoLivre(Papel::GUARDA, base + SOBE * float(k % int(dados.centro[std::size_t(q)].andares.size()))); p >= 0) gente.nascer(p, Papel::GUARDA, k % 2 ? pf : pm);
  if (const int f = postoLivre(Papel::FAXINA, base); f >= 0) gente.nascer(f, Papel::FAXINA, gari);
  if (festa.ativa()) { festa.ocupar(vao(q), v.phys); int n = fraco ? 2 : 4; for (int i = 0; i < int(g.size()) && n > 0; ++i) if (g[std::size_t(i)].papel == Papel::FILA_FESTA) { if (const int k = gente.nascer(i, Papel::FILA_FESTA, -1); k >= 0) gente.gesto[std::size_t(k)] = n % 2 ? Gesto::CONVERSA : Gesto::NADA; --n; } }
  { int n = fraco ? 1 : 3; for (int i = 0; i < int(g.size()) && n > 0; ++i) if (g[std::size_t(i)].papel == Papel::CARROSSEL) { gente.nascer(i, Papel::CARROSSEL, -1); --n; } }
  encher(v, limite);
}
/** Público da hora, já espalhado. */
void CentroCompras::encher(Vivo &v, int limite) {
  const auto &g = gente.de().postos; const int alvo = std::min(alvoDePublico(v), limite - gente.vivos()); for (int n = 0; n < alvo; ++n) if (const int p = destino(-1e9f); p >= 0) if (const int k = gente.nascer(p, Papel::VITRINE, -1); k >= 0) { const auto w = std::size_t(k); fica[w] = 3.f + acaso() * 22.f; gente.gesto[w] = g[std::size_t(p)].pose == Planta::SENTADO && k % 3 == 0 ? Gesto::SENTA : Gesto::NADA; }
}
/** Chama o trabalhador que falta mais perto do jogador, um de cada vez; no limite, o mais longe cede o lugar. */
void CentroCompras::trabalhadores(float dt, Vivo &, int limite) {
  if ((tTrab -= dt) > 0) return; tTrab = 0.1f; const auto &g = gente.de().postos; const int teto = limite * 2 / 5; int falta = -1, longe = -1; float bd = 40.f, bl = 0; int n = 0;
  for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); gente.act[k] && trabalha(gente.papel[k])) { ++n; if (const float d = ate(g[std::size_t(gente.posto[k])]); d > bl) { bl = d; longe = i; } } quantosTrabalham = n;
  for (int i = 0; i < int(g.size()); ++i) if (const auto &q = g[std::size_t(i)]; trabalha(q.papel) && gente.livre(i)) if (const float d = ate(q); d < bd) { bd = d; falta = i; }
  if (longe >= 0 && (bl > 50.f || (n >= teto && falta >= 0 && bl > bd + 5.f))) { gente.tirar(longe); --n; }
  if (falta < 0 || n >= teto) return; if (gente.vivos() >= limite) { int b = -1; float f = 30.f; for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); gente.act[k] && gente.papel[k] == Papel::VITRINE) if (const float d = std::hypot(gente.x[k] - olho.x, gente.z[k] - olho.z) + 4.f * std::fabs(gente.y[k] - olho.y); d > f) { f = d; b = i; } if (b < 0) return; gente.tirar(b); }
  const auto &q = g[std::size_t(falta)]; if (const int k = gente.nascer(falta, q.papel, -1); k >= 0) gente.gesto[std::size_t(k)] = q.papel == Papel::ARTISTA ? (std::fmod(q.y - lugar[std::size_t(centro)].y + 0.1f, SOBE) > 0.3f /* no palco; no chão é aluno de dança */ ? (falta % 2 ? Gesto::CANTA : Gesto::VIOLAO) : falta % 2 ? Gesto::DUAS_MAOS : Gesto::CANTA_PALMA) : falta % 3 == 0 ? Gesto::FALA : Gesto::NADA;
}
void CentroCompras::despovoar() { if (dentro) return; ativo = false; gente.esvaziar(); }

void CentroCompras::entrou(Vivo &v) { dentro = true; ++visitas; nivel = 0; calmo = correndo = fechou = 0; if (!pasta.empty() && !musica.aberto()) musica.abrir(pasta.c_str(), "shopping.ogg", 0, true); v.avisar(dados.centro[std::size_t(centro)].frase.c_str(), 3.5f); }
void CentroCompras::saiu(Vivo &v) {
  cine.saiu(v); brinca.parar(v); brinca.nLances = 0; dentro = false; levantar(v); v.player.esteira = {}; musica.fechar(); voz.fechar(); fechou = 0; PlantaShopping::senha[0] = 0;
  if (pedido == FAZENDO || pedido == PRONTO || pedido == MESA) { v.dinheiro += prato.preco; v.avisar("Você saiu sem o pedido: a loja devolveu o dinheiro.", 4.f); } else if (pedido != SEM) { pronto(v, prato); v.avisar("Você terminou de comer no caminho.", 3.f); } pedido = SEM; garcom = false;
}

void CentroCompras::publico(float dt, Vivo &v) {
  const auto &g = gente.de().postos; int n = 0; const bool abre = aberto(centro, v.dia, v.hora); const float base = lugar[std::size_t(centro)].y; const int aqui = parte(olho);
  for (int i = 0; i < Salas::N; ++i) { const auto k = std::size_t(i); if (!gente.act[k]) continue; const std::uint8_t papel = gente.papel[k];
    if (const float d = std::hypot(gente.x[k] - olho.x, gente.z[k] - olho.z) + 4.f * std::fabs(gente.y[k] - olho.y); papel == Papel::VITRINE && !cine.naSala() && (d > 44.f || (d > 24.f && aqui != 2 && parte({gente.x[k], gente.y[k], gente.z[k]}) != aqui))) { gente.tirar(i); continue; } // longe demais para ser visto: a vaga é de quem está perto
    if (gente.estado[k] != Salas::FICA) { gente.baloes.mover(i, gente.x[k], gente.y[k], gente.z[k]); n += papel == Papel::VITRINE; continue; }
    const Planta::Posto &onde = g[std::size_t(gente.posto[k])];
    if (papel == Papel::VITRINE) {
      ++n; if (onde.papel == Papel::PORTA_LOJAS && rumo[k] == SAINDO) { gente.tirar(i); continue; }
      if (fica[k] <= 0) { fica[k] = (onde.papel == Papel::MESA ? 25.f : onde.papel == Papel::BANCO ? 18.f : 7.f) + acaso() * 16.f; gente.y[k] = onde.y; } // acabou de chegar
      else if ((fica[k] -= abre ? dt : dt * 6.f) <= 0) { const bool vai = !abre || sorte() % 6u == 0; const int p = vai ? postoLivre(Papel::PORTA_LOJAS, base) : destino(gente.y[k]); if (p >= 0) { gente.gesto[k] = Gesto::NADA; rumo[k] = vai ? SAINDO : PASSEIA; gente.mandar(i, p); } else fica[k] = 2; }
    } else if (papel == Papel::GUARDA || papel == Papel::FAXINA) { gente.pressa[k] = false; if ((fica[k] -= dt) <= 0) { fica[k] = 6.f + acaso() * 9.f; if (!(nivel >= 2 && papel == Papel::GUARDA)) if (const int p = postoLivre(papel, sorte() % 4u ? gente.y[k] : -1e9f); p >= 0) gente.mandar(i, p); } }
  }
  if ((tChega -= dt) < 0) { tChega = 2.6f; if (abre && n < alvoDePublico(v) && gente.vivos() < gente.limite()) { const Vector3 porta{lugar[std::size_t(centro)].x, base, lugar[std::size_t(centro)].z}; if (std::hypot(porta.x - olho.x, porta.z - olho.z) + 4.f * std::fabs(base - olho.y) > 32.f) { tChega = 0.35f; // longe da rua: chega de outra parte do shopping, fora da vista
      for (int vez2 = 0; vez2 < 8; ++vez2) if (const int p = destino(vez2 < 6 ? olho.y : -1e9f /* primeiro no andar de quem olha, num canto fora da vista: a ala não fica vazia */); p >= 0) { const auto &o = g[std::size_t(p)]; const float dx = o.x - olho.x, dz = o.z - olho.z; if (std::fabs(o.y - olho.y) > 2.f || std::hypot(dx, dz) > 33.f || (std::hypot(dx, dz) > 14.f && dx * std::sin(v.camYaw) + dz * std::cos(v.camYaw) > -0.5f * std::hypot(dx, dz))) { if (const int i = gente.nascer(p, Papel::VITRINE, -1); i >= 0) { fica[std::size_t(i)] = 3.f + acaso() * 9.f; rumo[std::size_t(i)] = PASSEIA; } break; } } } else if (const int p = postoLivre(Papel::PORTA_LOJAS, base); p >= 0) if (const int i = gente.nascer(p, Papel::VITRINE, -1); i >= 0) { const auto k = std::size_t(i); fica[k] = 0; rumo[k] = PASSEIA; if (const int d = destino(-1e9f); d >= 0) gente.mandar(i, d); else gente.tirar(i); } } } // chega alguém da rua
}

// ---------------------------------------------------------------- guardas
void CentroCompras::ofensa(int peso, Vivo &v) {
  if (nivel >= 3) return; const Vector3 p = v.player.position(); nivel = std::min(3, nivel + peso); calmo = dados.regras.some; const int i = guardaPerto(p);
  const int tipo = nivel == 1 ? DadosShopping::F_AVISO : nivel == 2 ? DadosShopping::F_ACOMPANHA : DadosShopping::F_EXPULSA; const auto &F = dados.falas[std::size_t(tipo)]; const char *t = F[std::size_t(vez++) % F.size()].c_str(); char b[160]; std::snprintf(b, sizeof b, "Guarda: \"%s\"", t); v.avisar(b, 4.f); dizer(i, t, 4.f); Som::apito(); tGuarda = 0;
  if (nivel == 3) { expulsoAte[std::size_t(centro)] = v.relogio() + dados.regras.expulso; if (peso > 1) estrela = 1; fechou = PRAZO; v.painel.fechar(); levantar(v); v.salvar = true; }
}

void CentroCompras::vigiar(float dt, const FrameInput &in, Vivo &v) {
  const Vector3 p = v.player.position();
  if (fechou > 0) { // tem um tempo para sair andando; depois o guarda leva até a porta
    if ((fechou -= dt) <= 0) { const Lugar &l = lugar[std::size_t(centro)]; const float s = std::sin(l.yaw), c = std::cos(l.yaw); pedeLevar = true; destinoP = {l.x + s * 4.2f, l.y + 0.3f, l.z + c * 4.2f}; destinoYaw = l.yaw; } return; }
  if (!atende(centro, v)) { v.avisar("O shopping está fechando. Saia pela porta da frente.", 6.f); fechou = PRAZO * 2.f; return; }
  correndo = in.run && v.player.speed > 3.6f ? correndo + dt : std::max(0.f, correndo - dt * 2.f); if (correndo > dados.regras.correr) { correndo = 0; ofensa(1, v); }
  if (in.golpe || in.chutar || in.empurrar) if (const int i = pessoaPerto(p); i >= 0) { const auto k = std::size_t(i); gente.yaw[k] = std::atan2(p.x - gente.x[k], p.z - gente.z[k]); dizer(i, "Ei! Que é isso?!", 2.5f); ofensa(2, v); }
  if (nivel > 0 && nivel < 3 && (calmo -= dt) <= 0) { --nivel; calmo = dados.regras.some; }
  if (nivel > 0 && (tGuarda -= dt) <= 0) { tGuarda = 2.5f; if (const int i = guardaPerto(p); i >= 0) { const auto &g = gente.de().postos; int b = -1; float bd = 1e9f; for (int q = 0; q < int(g.size()); ++q) if (g[std::size_t(q)].papel == Papel::GUARDA && std::fabs(g[std::size_t(q)].y - p.y) < 1.5f) if (const float d = std::hypot(g[std::size_t(q)].x - p.x, g[std::size_t(q)].z - p.z); d < bd) { bd = d; b = q; } const auto k = std::size_t(i); if (b >= 0 && b != gente.posto[k] && gente.livre(b)) { gente.mandar(i, b); gente.pressa[k] = nivel > 1; } else if (gente.estado[k] == Salas::FICA) gente.yaw[k] = std::atan2(p.x - gente.x[k], p.z - gente.z[k]); } }
}

// ---------------------------------------------------------------- compras
void CentroCompras::balcao(int n, Vivo &v) {
  const auto *pl_ = naVaga(n); if (!pl_) return; const auto &l = *pl_; if (l.tipo == DadosShopping::CINEMA) { cine.bilheteria(centro, v); return; }
  char b[180]; const float h = v.hora; if (l.comida() && !(h >= dados.horario.comidaAbre && h < dados.horario.comidaFecha)) { std::snprintf(b, sizeof b, "%s abre às %.0f h.", l.nome.c_str(), double(dados.horario.comidaAbre)); v.avisar(b, 3.f); return; }
  if (pedido == PRONTO && vagaPedido == n) { pedido = BANDEJA; PlantaShopping::senha[0] = 0; v.avisar("Bandeja na mão. Escolha uma mesa e sente para comer.", 4.f); return; }
  if (l.comida() && pedido != SEM) { v.avisar(pedido == MESA ? "Sua mesa ainda não vagou. O bip avisa." : pedido == FAZENDO && garcom ? "Já está na cozinha. Sente à mesa que o garçom leva." : pedido == FAZENDO ? "Seu pedido ainda está sendo feito. Olhe a senha no painel." : pedido == PRONTO ? "Seu pedido está pronto na outra loja." : "Termine de comer o que você já pegou.", 3.f); return; }
  std::snprintf(b, sizeof b, "\"%s\"", l.fala.c_str()); v.painel.abrir(P_BALCAO, l.nome.c_str(), b); vagaPedido = n; for (int k = 0; k < int(l.itens.size()); ++k) { const auto &i = l.itens[std::size_t(k)]; if (i.preco > 0) std::snprintf(b, sizeof b, "%s · %s", i.nome.c_str(), Hud::reais(i.preco)); else std::snprintf(b, sizeof b, "%s", i.nome.c_str()); v.painel.botao(k + 1, b, v.dinheiro >= i.preco); }
  if (const int d = donoDaVaga(n); d >= 0) gente.gesto[std::size_t(d)] = Gesto::CONVERSA;
}

/** Sanduíche em três escolhas: pão, queijo e salada. */
void CentroCompras::montar(Vivo &v) { const auto *l = naVaga(vagaPedido); if (!l) return; constexpr const char *T[3] = {"Qual pão?", "Qual queijo?", "E de salada?"}; v.painel.abrir(P_MONTAR, l->nome.c_str(), T[passo]); const auto &o = l->montar[std::size_t(passo)]; for (int k = 0; k < int(o.size()); ++k) v.painel.botao(k + 1, o[std::size_t(k)].c_str()); }

void CentroCompras::comprar(const DadosShopping::Loja &l, int i, Vivo &v) {
  const auto &q = l.itens[std::size_t(i)]; char b[180]; if (v.dinheiro < q.preco) { v.avisar("Dinheiro insuficiente.", 3.f); return; }
  if (q.raspadinha) { if (diaRaspou == v.dia) { v.avisar("Atendente: \"Uma por dia! Volte amanhã.\"", 3.f); return; } diaRaspou = v.dia; v.dinheiro -= q.preco; ++vendas; const bool ganhou = sorte() % 3u == 0; if (ganhou) v.vida = std::min(100.f, v.vida + 6.f); v.avisar(ganhou ? "Três uvas iguais! Você ganhou um bombom." : "Uva, uva… cebola. Não foi desta vez.", 4.f); v.salvar = true; return; }
  if (q.alarme) { Som::apito(); const auto &F = dados.falas[DadosShopping::F_ALARME]; dizer(donoDaVaga(vagaPedido), F[std::size_t(vez++) % F.size()].c_str(), 4.f); ofensa(1, v); return; }
  if (q.roupa) { pedeRoupa = true; return; } if (q.preco > 0) { v.dinheiro -= q.preco; Som::dinheiro(false); ++vendas; v.salvar = true; }
  brinca.fichas = std::min(99, brinca.fichas + q.fichas); brinca.partidas = std::min(99, brinca.partidas + q.partidas);
  if (l.comida() && v.hora >= 12.f && v.hora < 14.f && !sabado(v.dia) && !domingo(v.dia)) { if (diaAlmoco != v.dia) { diaAlmoco = v.dia; gastoAlmoco = 0; } gastoAlmoco += q.preco; }
  if (l.comida()) { // senha, bandeja e mesa (no restaurante, o garçom leva)
    prato = q; pedido = FAZENDO; garcom = l.tipo == DadosShopping::RESTAURANTE; tMesa = l.bip ? 9.f + acaso() * 8.f : 0.f; int fila = 0; for (int k = 0; k < Salas::N; ++k) if (const auto n = std::size_t(k); gente.act[n] && gente.estado[n] == Salas::FICA && gente.de().postos[std::size_t(gente.posto[n])].papel == Papel::PEDIDO && std::fabs(gente.y[n] - v.player.position().y) < 2.f && std::hypot(gente.x[n] - v.player.position().x, gente.z[n] - v.player.position().z) < 5.f) ++fila;
    tPedido = dados.regras.esperaMin + acaso() * (dados.regras.esperaMax - dados.regras.esperaMin) + 1.5f * float(fila); senha = senha % 99 + 1; if (l.bip) { pedido = MESA; v.avisar("Fila! Leve o bip e dê uma volta: ele toca quando a mesa vagar.", 5.f); } else if (garcom) v.avisar("Sente à mesa: o garçom leva o prato.", 4.f); else { std::snprintf(b, sizeof b, "Pedido feito! Sua senha é %02d. Olhe o painel.", senha); v.avisar(b, 4.f); std::snprintf(PlantaShopping::senha, sizeof PlantaShopping::senha, "PREPARANDO %02d", senha); } return; }
  if (q.tempo > 0) { fazer(q, v); return; }
  pronto(v, q); if (!q.mimo.empty()) v.avisar(q.mimo.c_str(), 5.f); else { std::snprintf(b, sizeof b, q.presente ? "%s: guardado para dar de presente." : "%s: feito!", q.nome.c_str()); v.avisar(b, 3.5f); }
}

void CentroCompras::fazer(const DadosShopping::Item &i, Vivo &v) {
  const Vector3 p = v.player.position(); const Planta::Posto *g = nullptr; float bd = 9.f; for (const Planta::Posto &o : gente.de().postos) if (o.papel == Papel::ATIVIDADE && std::fabs(o.y - p.y) < 1.5f) if (const float d = std::hypot(o.x - p.x, o.z - p.z) + (i.faz == DadosShopping::PESOS || i.faz == DadosShopping::CORRE ? 20.f * std::fabs(o.y - p.y - (i.faz == DadosShopping::CORRE ? 0.18f : 0.f)) : 0.f) /* a esteira é mais alta que o chão dos pesos */; d < bd) { bd = d; g = &o; }
  faz.item = i; faz.tipo = i.faz; faz.fala = 1.5f; faz.passo = 0; faz.volta = p; if (!g) { acabarDeFazer(v, true); return; } faz.falta = i.tempo;
  if (g->pose == Planta::SENTADO) sentarEm(*g, v);
  else { v.player.teleport(JPH::RVec3(g->x, g->y + 0.05f, g->z)); v.player.heading = g->yaw; v.player.speed = 0; v.player.recuo = 0; v.player.clipeForcado = Multidao::PARADO; v.camYaw = g->yaw + 0.45f; } // de frente, para ver a cena
  char b[96]; std::snprintf(b, sizeof b, "%s. Ande para parar.", i.nome.c_str()); v.avisar(b, 3.f);
}
void CentroCompras::seguirFazendo(float dt, FrameInput &in, Vivo &v) {
  const float antes = faz.falta; if (std::fabs(in.fwd) + std::fabs(in.side) > 0.5f && faz.item.tempo - faz.falta > 0.8f) { acabarDeFazer(v, false); return; } in.fwd = in.side = 0; in.pular = in.golpe = in.chutar = in.empurrar = in.run = false; v.player.speed = 0;
  faz.passo += dt; const float t = faz.passo; Player &j = v.player;
  switch (faz.tipo) {
  case DadosShopping::CORRE: j.gesto(Gesto::NADA); j.clipeForcado = t < 2.f ? Multidao::ANDAR : Multidao::CORRER; j.faseForcada = std::fmod(t / (t < 2.f ? 1.f : 0.67f), 1.f); break;
  case DadosShopping::CANTA: j.gesto(int(t / 5.f) % 3 == 2 ? Gesto::CANTA_PALMA : Gesto::CANTA); break;
  case DadosShopping::DANCA_: { constexpr int G[4] = {Gesto::CANTA_PALMA, Gesto::DUAS_MAOS, Gesto::ACENA, Gesto::UMA_MAO}; j.gesto(G[int(t / 2.f) % 4]); j.heading += dt * (int(t / 4.f) % 2 ? -1.6f : 1.6f); break; }
  case DadosShopping::JOGA: j.gesto(int(t / 3.5f) % 2 ? Gesto::NADA : Gesto::TECLA); j.faseForcada = 0.5f; break;
  case DadosShopping::PESOS: j.clipeForcado = Multidao::PARADO; j.gesto(erguendo() ? Gesto::DUAS_MAOS : Gesto::NADA); break;
  case DadosShopping::POSA: j.gesto(int(t / 2.f) % 2 ? Gesto::ACENA : Gesto::UMA_MAO); break;
  default: break; }
  if ((faz.fala -= dt) <= 0) { faz.fala = 3.2f; const auto &F = dados.plateia[std::size_t(faz.tipo)]; const int i = alguemPerto(j.position(), 9.f); if (i >= 0) { const auto k = std::size_t(i); dizer(i, F[std::size_t(vez++) % F.size()].c_str(), 2.8f); if (faz.tipo == DadosShopping::CANTA || faz.tipo == DadosShopping::DANCA_) if (gente.estado[k] == Salas::FICA && gente.de().postos[std::size_t(gente.posto[k])].pose == Planta::EM_PE) gente.gesto[k] = Gesto::CANTA_PALMA; } if (faz.tipo == DadosShopping::POSA) Som::apito(); }
  faz.falta = std::max(0.f, antes - dt); if (faz.falta <= 0) acabarDeFazer(v, true);
}
/** Interrompida, não devolve o dinheiro nem dá o efeito. */
void CentroCompras::acabarDeFazer(Vivo &v, bool ateOFim) {
  const bool presa = faz.falta > 0 || faz.passo > 0; faz.falta = 0; faz.passo = 0; if (presa) { sentado = false; v.player.gesto(Gesto::NADA); v.player.clipeForcado = -1; v.player.recuo = 0; v.player.teleport(JPH::RVec3(faz.volta.x, faz.volta.y + 0.05f, faz.volta.z)); }
  if (!ateOFim) { v.avisar("Você parou no meio.", 2.5f); return; } ++feitas; treinou = faz.item.treino; pronto(v, faz.item); v.salvar = true; if (!faz.item.mimo.empty()) v.avisar(faz.item.mimo.c_str(), 5.f);
}
/** O que o item faz com o jogador. */
void CentroCompras::pronto(Vivo &v, const DadosShopping::Item &i) { v.comer(i.perfume > 0 ? 0.f : 2.f * (i.vida - vidaComida), i.vida - vidaComida); vidaComida = 0; if (i.rapido > 0) rapido = std::max(rapido, i.rapido); if (i.perfume > 0) perfume = std::max(perfume, i.perfume); presentes = std::min(20, presentes + i.presente); if (i.coroa) coroa = true; if (i.presente || i.coroa) v.salvar = true; }

void CentroCompras::refeicao(float dt, Vivo &v) {
  char b[160]; Salas &s = gente;
  if (pedido == MESA) { if ((tMesa -= dt) <= 0) { pedido = FAZENDO; Som::apito(); const auto *l = naVaga(vagaPedido); std::snprintf(b, sizeof b, "Bip! Bip! Sua mesa no %s vagou. Sente que o garçom leva.", l ? l->nome.c_str() : "restaurante"); v.avisar(b, 6.f); } }
  else if (pedido == FAZENDO) {
    if (garcom) { const Planta::Posto *g = garcomDa(vagaPedido); const Vector3 p = v.player.position(); if (!sentado || !g || std::hypot(g->x - p.x, g->z - p.z) > 3.2f) return; if ((tPedido -= dt) > 0) return; for (int i = 0; i < Salas::N; ++i) if (s.act[std::size_t(i)] && s.papel[std::size_t(i)] == Papel::GARCOM && std::hypot(s.x[std::size_t(i)] - g->x, s.z[std::size_t(i)] - g->z) < 2.f) dizer(i, "Bom apetite!", 3.f); pedido = COMENDO; comeu = vidaComida = 0; return; }
    if ((tPedido -= dt) <= 0) { pedido = PRONTO; std::snprintf(PlantaShopping::senha, sizeof PlantaShopping::senha, "SENHA %02d", senha); std::snprintf(b, sizeof b, "Senha %02d! Pegue a bandeja no balcão.", senha); v.avisar(b, 5.f); Som::apito(); dizer(donoDaVaga(vagaPedido), "Pedido pronto!", 3.f); }
  } else if (pedido == BANDEJA && sentado) { pedido = COMENDO; comeu = vidaComida = 0; }
  else if (pedido == COMENDO) {
    if (!sentado) { pedido = garcom ? COMENDO : BANDEJA; if (garcom) { pronto(v, prato); pedido = SEM; } return; } // levantou no meio: leva a bandeja
    const float antes = vidaComida; comeu += dt; vidaComida = prato.vida * std::min(1.f, comeu / dados.regras.comer); v.comer(2.f * (vidaComida - antes), vidaComida - antes);
    if (comeu >= dados.regras.comer) { const bool c = prato.coroa && !coroa; pronto(v, prato); pedido = SEM; if (prato.divide) if (const int i = alguemPerto(v.player.position(), 9.f); i >= 0) dizer(i, "Sobrou? Então deixa que eu ajudo!", 4.f);
      if (!c && !prato.mimo.empty()) std::snprintf(b, sizeof b, "%s", prato.mimo.c_str()); else std::snprintf(b, sizeof b, c ? "Que delícia! A coroa de papel é sua, majestade." : prato.presente ? "Que delícia! O brinde ficou para dar de presente." : "Que delícia!"); v.avisar(b, 4.f); }
  }
}

// ---------------------------------------------------------------- sentar
void CentroCompras::sentar(Vivo &v) {
  const Vector3 p = v.player.position(); if (const Planta::Posto *g = gente.lugarPerto(Papel::ASSENTO, p.x, p.z, p.y)) sentarEm(*g, v);
}
void CentroCompras::sentarEm(const Planta::Posto &onde, Vivo &v) {
  const Planta::Posto *g = &onde; sentado = true; v.player.teleport(JPH::RVec3(g->x + std::sin(g->yaw) * 0.72f, g->y + 0.05f, g->z + std::cos(g->yaw) * 0.72f)); v.player.heading = g->yaw; v.player.speed = 0; v.player.clipeForcado = Multidao::SENTAR; v.player.faseForcada = 0.5f; v.player.recuo = 0.72f; v.camYaw = g->yaw + PI;
}
void CentroCompras::levantar(Vivo &v) { if (fazendo()) { acabarDeFazer(v, false); return; } if (sentado) { sentado = false; v.player.clipeForcado = -1; v.player.recuo = 0; } }

bool CentroCompras::acao(Vivo &v) {
  if (!dentro || !ativo) return false; if (fazendo()) { acabarDeFazer(v, false); return true; } const Vector3 p = v.player.position(); char b[400]; const auto &c = dados.centro[std::size_t(centro)]; if (cine.assistindo) { cine.opcoes(v); return true; } if (brinca.jogando()) { brinca.aperta(); return true; } if (sentado) { levantar(v); return true; }
  int a = gente.acao(p.x, p.z, nullptr, p.y); if (a == AcaoSala::FESTA && !festa.ativa()) a = 0;
  if (a == 0) { const int i = pessoaPerto(p); if (i < 0) return false; const auto k = std::size_t(i); if (gente.estado[k] == Salas::FICA && gente.de().postos[std::size_t(gente.posto[k])].pose == Planta::EM_PE) gente.yaw[k] = std::atan2(p.x - gente.x[k], p.z - gente.z[k]);
    if (gente.papel[k] == Papel::VITRINE && presentes > 0) { --presentes; dizer(i, "Pra mim? Que gentileza! Muito obrigado!", 4.f); if (nivel > 0 && nivel < 3) --nivel; v.salvar = true; return true; }
    falar(i, gente.papel[k] == Papel::GUARDA ? DadosShopping::F_GUARDA : gente.papel[k] == Papel::FAXINA ? DadosShopping::F_LIMPEZA : DadosShopping::F_PUBLICO, 4.f); return true; }
  if (a >= AcaoSala::BALCAO) { balcao(a - AcaoSala::BALCAO, v); return true; }
  switch (a) {
  case AcaoSala::SENTAR: sentar(v); return true;
  case AcaoSala::BOLICHE: case AcaoSala::BASQUETE: case AcaoSala::GARRA: brinca.comecar(a == AcaoSala::BOLICHE ? Brincadeiras::BOLICHE : a == AcaoSala::BASQUETE ? Brincadeiras::BASQUETE : Brincadeiras::GARRA, canto(centro), dados, v); return true;
  case AcaoSala::FESTA: festa.acao(v, presentes); return true;
  case AcaoSala::QUADRO: v.avisar(dados.quadros[std::size_t(std::fabs(p.x * 0.31f + p.z * 0.23f) + float(andar)) % dados.quadros.size()].c_str(), 4.f); return true;
  case AcaoSala::PIPOCA: cine.pipoca(v); return true;
  case AcaoSala::POLTRONA: if (cine.sentar(v, gente)) { if (const Planta::Posto *g = gente.lugarPerto(Papel::POLTRONA, p.x, p.z, p.y)) sentarEm(*g, v); for (int i = 0; i < Salas::N; ++i) if (gente.act[std::size_t(i)] && gente.papel[std::size_t(i)] == Papel::VITRINE) gente.tirar(i); musica.fechar(); voz.fechar(); } return true; // o público dos corredores ninguém vê daqui
  case AcaoSala::ELEVADOR: elevador(centro, v); return true;
  case AcaoSala::MAPA: { int n = std::snprintf(b, sizeof b, "Você está no %s.", c.andares[std::size_t(andar)].nome.c_str()); for (const auto &an : c.andares) { if (&an != &c.andares[std::size_t(andar)]) { int ab = 0; for (const auto &l : an.lojas) ab += l.aberta; n += std::snprintf(b + n, sizeof b - std::size_t(n), "\n%s: %d lojas.", an.nome.c_str(), ab); continue; } n += std::snprintf(b + n, sizeof b - std::size_t(n), "\nAqui: "); bool pri = true; for (const auto &l : an.lojas) if (l.aberta && l.tipo != DadosShopping::GALERIA && n < int(sizeof b) - 90) { n += std::snprintf(b + n, sizeof b - std::size_t(n), pri ? "%s" : ", %s", l.nome.c_str()); pri = false; } } v.painel.abrir(P_MAPA, c.nome.c_str(), b); v.painel.botao(1, "Fechar o mapa"); return true; }
  case AcaoSala::BEBEDOURO: v.vida = std::min(100.f, v.vida + 2.f); v.avisar("Água gelada. De graça, que é o melhor preço do shopping.", 3.f); return true;
  case AcaoSala::CAIXA: std::snprintf(b, sizeof b, "Saldo na carteira: %s. O caixa cobrou a consulta com um olhar.", Hud::reais(v.dinheiro)); v.avisar(b, 4.f); return true;
  default: return false;
  }
}
/** Elevador: no shopping com garagem escolhe-se o andar; sem ela, sobe ou desce direto. */
void CentroCompras::elevador(int q, Vivo &v) {
  centro = q; const auto &c = dados.centro[std::size_t(q)]; const Estacionamento &e = patios[std::size_t(q)]; if (!e.ok() || !e.mapa()->coberto) { irDeElevador(q, andar ? andar - 1 : std::min(1, int(c.andares.size()) - 1), v); return; }
  char b[80]; v.painel.abrir(P_ELEVADOR, "Elevador", "Para onde?"); std::snprintf(b, sizeof b, "%s · Garagem", c.patio.andar.c_str()); v.painel.botao(1, b); for (int k = 0; k < int(c.andares.size()); ++k) v.painel.botao(k + 2, c.andares[std::size_t(k)].nome.c_str());
}
void CentroCompras::irDeElevador(int q, int para, Vivo &) {
  const Lugar &l = lugar[std::size_t(q)]; if (!l.ok) return; destinoP = l.f.p(PlantaShopping::ELEV_U, PlantaShopping::ELEV_V, l.y + SOBE * float(std::max(0, para)) + 0.1f); destinoYaw = l.f.yaw(-1, 0);
  if (para < 0) if (const Patio *g = patios[std::size_t(q)].mapa()) { destinoP = {g->elevador.x, g->elevador.y + 0.1f, g->elevador.z}; destinoYaw = g->rumo(0, -1); } pedeLevar = true; Som::apito();
}
int CentroCompras::alguemPerto(const Vector3 &p, float raio) { int b = -1, n = 0; for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); gente.act[k] && gente.papel[k] == Papel::VITRINE && std::fabs(gente.y[k] - p.y) < 2.f && std::hypot(gente.x[k] - p.x, gente.z[k] - p.z) < raio && sorte() % unsigned(++n) == 0) b = i; return b; }
/** O garçom do restaurante da vaga: o posto mais perto do balcão dele. */
const Planta::Posto *CentroCompras::garcomDa(int n) const { const Planta::Posto *b = nullptr; float bd = 9.f; for (const Planta::Acao &a : gente.de().acoes) if (a.id == AcaoSala::BALCAO + n) for (const Planta::Posto &g : gente.de().postos) if (g.papel == Papel::GARCOM && std::fabs(g.y - a.y) < 1.5f) if (const float d = std::hypot(g.x - a.x, g.z - a.z); d < bd) { bd = d; b = &g; } return b; }
void CentroCompras::chegar(Vivo &v) { pedeLevar = false; const bool fora = !contem(centro, destinoP); v.player.teleport(JPH::RVec3(destinoP.x, destinoP.y, destinoP.z)); v.player.speed = 0; v.player.heading = destinoYaw; v.camYaw = destinoYaw + PI; if (fora && dentro) saiu(v); }

void CentroCompras::escolha(int op, Vivo &v) {
  if (v.painel.dono == P_ELEVADOR) { v.painel.fechar(); irDeElevador(centro, op - 2, v); return; }
  if (v.painel.dono == Estacionamento::P_MANOBRISTA) { patio().escolha(op, v, dados); return; }
  if (v.painel.dono >= SalaCinema::P_FILME) { cine.escolha(op, centro, v); return; }
  if (v.painel.dono >= Estacionamento::P_TOTEM) { patio().escolha(op, v, dados); return; }
  const int q = v.painel.dono; v.painel.fechar();
  if (q == P_BALCAO) { const auto *l = naVaga(vagaPedido); if (!l || op > int(l->itens.size())) return; if (l->itens[std::size_t(op - 1)].montar) { comprada = op - 1; passo = 0; montar(v); } else comprar(*l, op - 1, v); }
  else if (q == P_MONTAR) { escolhas[passo] = op - 1; if (++passo < 3) montar(v); else if (const auto *l = naVaga(vagaPedido)) comprar(*l, comprada, v); }
}

void CentroCompras::update(float dt, FrameInput &in, Vivo &v, bool aPe, int estrelas, int limite, bool celular, int linhasFilme) {
  if (v.dia != diaVisto) { if (diaVisto >= 0 && coroa) { coroa = false; v.avisar("A coroa de papel não aguentou a noite.", 4.f); } diaVisto = v.dia; } v.player.coroa = coroa;
  if (rapido > 0) rapido -= dt; if (perfume > 0) perfume -= dt * 0.5f; /* 2 min de verdade = 1 h */ v.player.turbo = rapido > 0 ? 1.35f : 1.f; tempo += dt; const Vector3 p = v.player.position();
  int q = -1; float d = 1e9f; for (int k = 0; k < 2; ++k) if (lugar[std::size_t(k)].ok) if (const float e = std::hypot(p.x - lugar[std::size_t(k)].x, p.z - lugar[std::size_t(k)].z); e < d) { d = e; q = k; }
  if (q < 0) { if (dentro) saiu(v); return; }
  if (!ativo && d < PERTO && (atende(q, v) || contem(q, p))) povoar(q, v, limite); else if (ativo && !dentro && d > LONGE) despovoar();
  portas(dt, v, estrelas); if (!ativo) return; olho = contem(centro, p) ? p : Vector3{lugar[std::size_t(centro)].x, lugar[std::size_t(centro)].y, lugar[std::size_t(centro)].z}; if (!cine.assistindo) trabalhadores(dt, v, limite);
  const bool la = aPe && contem(centro, p); if (la != dentro) { if (la) entrou(v); else saiu(v); }
  { const Lugar &l = lugar[std::size_t(centro)]; cine.update(dt, in, v, gente, {l.ok && l.planta && l.planta->cinema, l.f, l.y}, dentro, limite, celular, linhasFilme); }
  if (cine.levantou) { cine.levantou = false; levantar(v); encher(v, limite); if (!pasta.empty() && dentro) musica.abrir(pasta.c_str(), "shopping.ogg", 0, true); } if (cine.ganhou) { cine.ganhou = false; presentes = std::min(20, presentes + 2); }
  if (cine.assistindo) { gente.update(dt, p.x, p.z); v.player.esteira = {}; in.fwd = in.side = 0; in.pular = in.golpe = in.chutar = in.empurrar = false; return; } // na poltrona o shopping espera lá fora, mesmo depois das dez
  if (brinca.jogando()) { if (fechou > 0 || !dentro) brinca.parar(v); else { brinca.update(dt, in, v); in.fwd = in.side = in.lookYaw = in.lookPitch = 0; in.run = in.pular = in.golpe = in.chutar = in.empurrar = in.agachar = false; } if (brinca.presentes) { presentes = std::min(20, presentes + brinca.presentes); brinca.presentes = 0; } }
  festa.update(dt); { int n = 0; for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); gente.act[k] && gente.papel[k] == Papel::CARROSSEL) festa.passageiro(vao(centro), n++, gente.x[k], gente.y[k], gente.z[k], gente.yaw[k]); }
  publico(dt, v); gente.update(dt, p.x, p.z); v.player.esteira = {}; if (!dentro) return;
  const Local c = local(centro, p); andar = std::clamp(int((c.y + 0.6f) / SOBE), 0, int(dados.centro[std::size_t(centro)].andares.size()) - 1);
  if (fazendo()) { if (fechou > 0) acabarDeFazer(v, false); else { seguirFazendo(dt, in, v); musica.update(dt, faz.tipo == DadosShopping::CANTA || faz.tipo == DadosShopping::DANCA_ ? 0.4f : 0.15f, 0); return; } }
  for (int w = 0; w < (lugar[std::size_t(centro)].planta->ala ? 2 : 1); ++w) for (int e = 0; e + 1 < int(dados.centro[std::size_t(centro)].andares.size()); ++e) { using namespace PlantaShopping; const Ala o = w ? ALA[centro] : Ala{0, 0}; const Local c{local(centro, p).u - o.u, local(centro, p).v - o.v, local(centro, p).y - SOBE * float(e)}; const float E0 = LANCE[e][0], E1 = LANCE[e][1], sobe = (c.u - E0) / (E1 - E0) * SOBE; // no degrau: a escada leva
    if (c.u > E0 - 0.1f && c.u < E1 + 0.15f && std::fabs(c.y - sobe) < 0.7f) for (int k = 0; k < 2; ++k) if (std::fabs(c.v - V[k]) < MEIA + 0.05f) { const float w = k ? -0.87f : 0.87f; const Moldura &f = lugar[std::size_t(centro)].f; v.player.esteira = {f.ex * w, 0, f.ez * w}; } }
  if (sentado) { if (std::fabs(in.fwd) + std::fabs(in.side) > 0.3f) levantar(v); in.fwd = in.side = 0; in.pular = false; }
  vigiar(dt, in, v); refeicao(dt, v); musica.update(dt, voz.aberto() && !voz.acabou() ? 0.10f : 0.22f, 0); voz.update(dt, 0.8f, 0);
  if ((tFala -= dt) < 0) { tFala = 5.5f; const bool cheira = perfume > 0 && sorte() % 2u; const int b = alguemPerto(p, cheira ? 5.f : 9.f); if (b >= 0) falar(b, cheira ? DadosShopping::F_PERFUME : DadosShopping::F_PUBLICO, 3.8f); }
  if ((tProvoca -= dt) < 0) { tProvoca = 17.f; for (const auto &l : dados.centro[std::size_t(centro)].andares[std::size_t(andar)].lojas) if (!l.provoca.empty() && sorte() % 2u) if (const int k = donoDaVaga(PlantaShopping::numero(andar, l.vaga)); k >= 0 && std::hypot(gente.x[std::size_t(k)] - p.x, gente.z[std::size_t(k)] - p.z) < 18.f) { dizer(k, l.provoca.c_str(), 4.f); break; } }
  if ((tSom -= dt) < 0) { tSom = 55.f; const auto &F = dados.falas[DadosShopping::F_SOM]; const auto i = std::size_t(sorte()) % F.size(); if (v.avisoT <= 0) v.avisar(F[i].c_str(), 6.f); char a[32]; std::snprintf(a, sizeof a, "shopping_som_%d.ogg", int(i) + 1); if (!pasta.empty()) voz.abrir(pasta.c_str(), a); }
}

const char *CentroCompras::dica(const Vector3 &p) const {
  if (!dentro || !ativo) return nullptr; if (telaPropria()) return nullptr; if (sentado) return "ande para levantar"; const char *t = nullptr; const int a = gente.acao(p.x, p.z, &t, p.y);
  if (a == AcaoSala::FESTA && festa.ativa()) return festa.dica(); if (a && a != AcaoSala::FESTA) return pedido == PRONTO && a == AcaoSala::BALCAO + vagaPedido ? "[E] pegar a bandeja" : t; const int i = pessoaPerto(p); if (i < 0) return nullptr; return presentes > 0 && gente.papel[std::size_t(i)] == Papel::VITRINE ? "[E] dar o presente" : "[E] conversar";
}

void CentroCompras::desenhar(const Camera3D &cam, const Font &fonte, const Player &pl) {
  using namespace PlantaShopping;
  for (int q = 0; q < 2; ++q) {
    const Lugar &l = lugar[std::size_t(q)]; if (!l.ok) continue; const float d = std::hypot(cam.position.x - l.x, cam.position.z - l.z); if (d > 400.f) continue; const Barreira &b = barreira[std::size_t(q)];
    const auto em = [&](float u, float v, float y) { const Vector3 p = l.f.p(u, v, l.y + y); Matrix m = MatrixIdentity(); m.m0 = l.f.ex; m.m2 = l.f.ez; m.m8 = l.f.ix; m.m10 = l.f.iz; m.m12 = p.x; m.m13 = p.y; m.m14 = p.z; return m; };
    if (d > CORTINA && !contem(q, cam.position)) { DrawMesh(cortina, mat, em(0, 0.12f - RECUO, 0)); if (const int n = int(dados.centro[std::size_t(q)].andares.size()); temTerraco(n)) DrawMesh(cortina, mat, em(0, -0.1f, SOBE * float(n - 1))); }
    if (d > 90.f && !contem(q, cam.position)) continue;
    for (const float s : {-1.f, 1.f}) DrawMesh(folha, mat, em(s * FOLHA * (0.5f + 0.94f * b.abre), 0.2f - RECUO, 0));
    if (const Barreira &e = descida[std::size_t(q)]; e.desce > 0.02f && !e.corpo.IsInvalid()) { const float kx = ESC_L / PORTA, ky = 2.6f / PORTA_ALTO; Matrix m = em(0, 0, 0); m.m0 *= kx; m.m2 *= kx; m.m5 = ky; m.m12 = e.x; m.m13 = e.y + (1.f - e.desce) * 2.6f; m.m14 = e.z; DrawMesh(grade, mat, m); }
    if (b.desce > 0.02f) DrawMesh(grade, mat, em(0, 0.9f - RECUO, (1.f - b.desce) * PORTA_ALTO));
    const float f = tempo * ROLANTE_POR_S, t = f - std::floor(f), sobe = SOBE * DEGRAU / (U1 - U0); const Local c = local(q, cam.position); for (int al = 0; al < (l.planta->ala ? 2 : 1); ++al) for (int e = 0; e + 1 < int(dados.centro[std::size_t(q)].andares.size()); ++e) { const Ala o = al ? ALA[q] : Ala{0, 0}; if (std::hypot(c.u - o.u, c.v - o.v - 14.5f) > CORTINA * 0.8f) continue; for (int k = 0; k < 2; ++k) { const float w = k ? 1.f - t : t; DrawMesh(degraus, mat, em(o.u + LANCE[e][0] - U0 + DEGRAU * w, o.v + V[k], SOBE * float(e) + sobe * w)); } }
  }
  if (!ativo) return; if (const Lugar &l = lugar[std::size_t(centro)]; std::hypot(cam.position.x - l.x, cam.position.z - l.z) > CORTINA + 4.f && !contem(centro, cam.position)) return;
  { const Lugar &l = lugar[std::size_t(centro)]; gente.fresta = {!contem(centro, cam.position), l.f, -RECUO, PORTA, l.y, l.y + PORTA_ALTO}; }
  gente.desenhar(cam, fonte, cine.imagem()); cine.desenhar(); if (!cine.naSala()) { festa.desenhar(vao(centro), cam, fonte, centro == 1);
    const Local c = local(centro, cam.position); if (c.y > SOBE - 0.5f && std::hypot(c.u - 25.f, c.v - 26.f) < 24.f) for (const int t : {int(DadosShopping::BOLICHE), int(DadosShopping::FLIPERAMA)}) if (temJogo(centro, t)) brinca.desenhar(canto(centro), t == DadosShopping::BOLICHE); }
  if (treinando() == 2) { const Vector3 p = pl.position(); const float a = pl.heading, f = erguendo() ? 0.12f : 0.24f; DrawMesh(barra, mat, MatrixMultiply(MatrixRotateY(a), MatrixTranslate(p.x + std::sin(a) * f, p.y + (erguendo() ? 1.98f : 0.86f), p.z + std::cos(a) * f))); }
  if (pedido == BANDEJA || pedido == COMENDO) { const Vector3 p = pl.position(); const float a = pl.heading; Vector3 q{p.x + std::sin(a) * 0.42f, p.y + 1.08f, p.z + std::cos(a) * 0.42f}; if (pedido == COMENDO) if (const auto *m = gente.lugarPerto(Papel::ASSENTO, p.x, p.z, p.y)) q = {m->x + std::sin(m->yaw) * 0.68f, m->y + 0.765f, m->z + std::cos(m->yaw) * 0.68f}; DrawMesh(bandeja, mat, MatrixMultiply(MatrixRotateY(a), MatrixTranslate(q.x, q.y, q.z))); }
}

// ---------------------------------------------------------------- salvo
std::string CentroCompras::salvo() const { // "loja|pátio do Míni|cinema|garagem do JundiAQUI|brincadeiras"
  char b[128] = ""; if (expulsoAte[0] > 0 || expulsoAte[1] > 0 || presentes || coroa || diaRaspou >= 0 || diaAlmoco >= 0 || perfume > 0) std::snprintf(b, sizeof b, "%.1f,%.1f,%d,%d,%d,%d,%.0f,%.0f", double(expulsoAte[0]), double(expulsoAte[1]), presentes, int(coroa), diaRaspou, diaAlmoco, double(gastoAlmoco), double(std::max(0.f, perfume)));
  std::string j = brinca.salvo(); if (festa.diaGanhou >= 0) { if (j.empty()) j = "0,0,0,0,0"; j += "," + std::to_string(festa.diaGanhou); } const std::array<std::string, 4> parte{patios[1].salvo(), cine.salvo(), patios[0].salvo(), j};
  std::size_t n = parte.size(); while (n && parte[n - 1].empty()) --n; std::string r = b; for (std::size_t i = 0; i < n; ++i) r += "|" + parte[i]; return r;
}
void CentroCompras::abrir(const std::string &t) {
  float a, b, g = 0, h = 0; int p, c, d, e = -1; if (std::sscanf(t.c_str(), "%f,%f,%d,%d,%d,%d,%f,%f", &a, &b, &p, &c, &d, &e, &g, &h) >= 5) { expulsoAte = {a, b}; presentes = std::clamp(p, 0, 20); coroa = c != 0; diaRaspou = d; diaAlmoco = e; gastoAlmoco = g; perfume = std::clamp(h, 0.f, 1440.f); }
  std::array<std::string, 5> parte; std::size_t de = 0; for (std::string &q : parte) { const auto k = t.find('|', de); q = t.substr(de, k == std::string::npos ? k : k - de); if (k == std::string::npos) break; de = k + 1; }
  if (!parte[1].empty()) patios[1].abrir(parte[1]); if (!parte[2].empty()) cine.abrir(parte[2]); if (!parte[3].empty()) patios[0].abrir(parte[3]); if (!parte[4].empty()) { brinca.abrir(parte[4]); int dia = -1; if (std::sscanf(parte[4].c_str(), "%*d,%*d,%*d,%*d,%*d,%d", &dia) == 1) festa.diaGanhou = dia; }
}
