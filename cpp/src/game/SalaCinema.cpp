#include "core/Dinheiro.hpp"
#include "game/SalaCinema.hpp"
#include "net/Http.hpp"
#include "audio/Som.hpp"
#include "raymath.h"
#include "world/Obra.hpp"
#include "world/PlantaShopping.hpp"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iterator>
#include <thread>
#include <nlohmann/json.hpp>

namespace {
namespace S = PlantaShopping::Sala;
constexpr const char *FALAS[DadosCinema::N_FALAS] = {"bilheteria", "sem_ingresso", "lanterninha", "celular", "riso", "plateia", "fim"};
constexpr const char *IDS[2] = {"jundiai-shopping", "maxi-shopping"}; std::string hoje() { char b[16]; const std::time_t z = std::time(nullptr); std::strftime(b, sizeof b, "%Y-%m-%d", std::localtime(&z)); return b; }
constexpr float ESCONDE = 60.f, TOLERA = 0.34f /* h: quanto depois do começo ainda vende */;
}

bool DadosCinema::carregar(const std::string &arquivo, std::string *erro) {
  std::ifstream a(arquivo, std::ios::binary); if (!a) { if (erro) *erro = "arquivo ausente"; return false; } return ler(std::string(std::istreambuf_iterator<char>(a), {}), erro);
}
bool DadosCinema::ler(const std::string &texto, std::string *erro) {
  const auto falha = [&](const std::string &m) { if (erro) *erro = m; TraceLog(LOG_WARNING, "RJ: cartaz.json: %s", m.c_str()); return false; };
  const auto j = nlohmann::json::parse(texto, nullptr, false); if (j.is_discarded()) return falha("erro de escrita");
  try {
    DadosCinema d; d.versao = j.at("versao"); d.matineAte = j.value("matine_ate", 17.f); d.sessoes = j.at("sessoes").get<std::vector<float>>(); if (d.sessoes.empty() || !std::is_sorted(d.sessoes.begin(), d.sessoes.end())) return falha("sessões fora de ordem");
    for (std::size_t q = 0; q < 2; ++q) if (const auto &s = j.at("salas"); s.contains(IDS[q])) { const auto &x = s[IDS[q]]; d.sala[q] = {x.at("nome"), x.at("comum"), x.at("matine"), x.value("vip", 0.f)}; if (d.sala[q].comum <= 0 || d.sala[q].matine > d.sala[q].comum) return falha("preço do ingresso"); }
    for (const auto &x : j.at("pipoca")) { DadosShopping::Item i; i.nome = x.at("nome"); i.preco = x.at("preco"); i.vida = x.value("vida", 0.f); i.mimo = x.value("mimo", ""); d.pipoca.push_back(i); }
    for (const auto &x : j.at("cartaz")) { Filme f{x.at("filme"), x.value("genero", ""), x.at("roteiro"), x.value("de", ""), x.value("ate", ""), {}}; const std::string s = x.value("shopping", "ambos"); for (std::size_t q = 0; q < 2; ++q) f.em[q] = s == "ambos" || s == IDS[q]; if (f.titulo.empty() || !Cinema::nomeValido(f.roteiro)) return falha("filme sem nome ou roteiro"); d.cartaz.push_back(f); }
    for (const auto &x : j.at("trailers")) d.trailers.push_back({x.at("titulo"), x.at("frases").get<std::vector<std::string>>()});
    for (std::size_t k = 0; k < N_FALAS; ++k) if ((d.falas[k] = j.at("falas").at(FALAS[k]).get<std::vector<std::string>>()).empty()) return falha(std::string("falas vazias: ") + FALAS[k]);
    if (d.cartaz.empty() || d.cartaz.size() > 31) return falha("cartaz vazio ou grande demais"); *this = std::move(d);
  } catch (const std::exception &e) { return falha(e.what()); }
  return true;
}

void SalaCinema::criar(const Shader &mundo, Multidao *md, const std::string &pasta) {
  vistos.reserve(40); projetor.criar(md, mundo, pasta); projetor.trailers = dados.trailers; mat = LoadMaterialDefault(); mat.shader = mundo; horas.reserve(16); quais.reserve(16);
  std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1};
  { MeshData q; q.param = -1; q.mat = Mat::INTERIOR; Obra o{q, cv, ci, f, 0}; for (const float u : {-0.62f, 0.62f}) { o.caixa(u, 0, 0.13f, 0.13f, 0, 0.03f, Color{196, 156, 70, 255}); o.caixa(u, 0, 0.025f, 0.025f, 0.03f, 0.95f, Color{214, 174, 84, 255}); o.caixa(u, 0, 0.045f, 0.045f, 0.95f, 1.02f, Color{226, 190, 104, 255}); } for (int k = 0; k < 8; ++k) { const float t = (float(k) + 0.5f) / 8.f, y = 0.86f - 0.22f * (1.f - (2 * t - 1) * (2 * t - 1)); o.caixa(-0.62f + 1.24f * t, 0, 0.08f, 0.022f, y - 0.022f, y + 0.022f, Color{170, 28, 40, 255}); } q.indexar(); cordao = q.upload(); }
  { MeshData q; q.param = -1; q.mat = Mat::INTERIOR; Obra o{q, cv, ci, f, 0}; for (int k = 0; k < 4; ++k) for (int l = 0; l < 2; ++l) { const float a = -0.0525f + 0.035f * float(k), z = l ? 0.07f : -0.07f; const Color c = k % 2 ? Color{240, 236, 226, 255} : Color{196, 36, 40, 255}; o.caixa(a, z, 0.0175f, 0.004f, -0.09f, 0.07f, c); o.caixa(z, a, 0.004f, 0.0175f, -0.09f, 0.07f, c); } for (int k = 0; k < 26; ++k) { const unsigned h = hashU(unsigned(k) + 3u); o.caixa(-0.055f + 0.11f * float(h % 97u) / 97.f, -0.055f + 0.11f * float(h / 97u % 89u) / 89.f, 0.013f, 0.013f, 0.045f, 0.075f + 0.02f * float(h % 5u) / 5.f, h % 3u ? Color{250, 240, 204, 255} : Color{246, 220, 140, 255}); } q.indexar(); balde = q.upload(); }
}
void SalaCinema::descarregar(Physics &phys) { projetor.descarregar(); if (!corpo.IsInvalid()) { phys.bodies().RemoveBody(corpo); phys.bodies().DestroyBody(corpo); corpo = {}; } for (Mesh *m : {&cordao, &balde}) { if (m->vertexCount) UnloadMesh(*m); *m = Mesh{}; } }

// ---------------------------------------------------------------- bilheteria e pipoca
float SalaCinema::preco(int c, float h) const { const auto &s = dados.sala[std::size_t(c)]; return h < dados.matineAte ? s.matine : s.comum; }
void SalaCinema::bilheteria(int c, Vivo &v) {
  char b[200]; if (bilhete.ativo) { if (bilhete.pos > 1.f) std::snprintf(b, sizeof b, "Seu filme está pausado em %d:%02d. A poltrona %s continua sua.", int(bilhete.pos) / 60, int(bilhete.pos) % 60, poltrona()); else std::snprintf(b, sizeof b, "Você já tem ingresso. Poltrona %s: entre pela porta do fundo.", poltrona()); v.avisar(b, 5.f); return; }
  const auto &F = dados.falas[DadosCinema::BILHETERIA]; std::snprintf(b, sizeof b, "\"%s\"", F[std::size_t(vez++) % F.size()].c_str()); v.painel.abrir(P_FILME, dados.sala[std::size_t(c)].nome.c_str(), b); horas.clear(); quais.clear();
  const std::string dia = hoje();
  int n = 0; for (int i = 0; i < int(dados.cartaz.size()); ++i) if (dados.cartaz[std::size_t(i)].em[std::size_t(c)] && DadosCinema::emCartaz(dados.cartaz[std::size_t(i)], dia.c_str())) ++n; const bool velho = n == 0; /* cartaz vencido e sem internet: passa tudo */ const int cada = n <= 2 ? 3 : n <= 4 ? 2 : 1;
  for (int i = 0; i < int(dados.cartaz.size()); ++i) { const auto &f = dados.cartaz[std::size_t(i)]; if (!f.em[std::size_t(c)] || !(velho || DadosCinema::emCartaz(f, dia.c_str()))) continue; int k = 0; for (const float s : dados.sessoes) if (s > v.hora - TOLERA && k < cada && int(horas.size()) < Painel::MAX) { ++k; const float p = preco(c, s); horas.push_back(s); quais.push_back(i); std::snprintf(b, sizeof b, "%02d:%02d · %s · %s", int(s), int(s * 60.f) % 60, (f.titulo.size() > 28 ? f.titulo.substr(0, f.titulo.find(": ")) : f.titulo).c_str(), Hud::reais(p)); v.painel.botao(int(horas.size()), b, v.dinheiro >= p); } }
  if (horas.empty()) { v.painel.fechar(); v.avisar("Bilheteria: \"A última sessão já começou. Amanhã tem mais.\"", 4.f); }
}
void SalaCinema::pipoca(Vivo &v) { v.painel.abrir(P_PIPOCA, "Pipoca", "\"Quer com manteiga ou com juros?\""); char b[96]; for (int k = 0; k < int(dados.pipoca.size()); ++k) { const auto &i = dados.pipoca[std::size_t(k)]; std::snprintf(b, sizeof b, "%s · %s", i.nome.c_str(), Hud::reais(i.preco)); v.painel.botao(k + 1, b, v.dinheiro >= i.preco); } }
void SalaCinema::opcoes(Vivo &v) { v.painel.abrir(P_OPCOES, projetor.filme().titulo.c_str(), "O filme continua passando."); v.painel.botao(1, telaCheia ? "Voltar para a poltrona" : "Tela cheia"); v.painel.botao(2, legendas ? "Tirar a legenda" : "Pôr a legenda"); v.painel.botao(3, "Continuar vendo"); v.painel.botao(4, "Pausar e levantar"); }

void SalaCinema::escolha(int op, int c, Vivo &v) {
  const int q = v.painel.dono; v.painel.fechar(); char b[200];
  if (q == P_FILME && op <= int(horas.size())) { filme = op - 1; v.painel.abrir(P_LUGAR, "Escolha a poltrona", "Todas veem bem. Umas ouvem mais comentário."); v.painel.botao(1, "A7 · na frente"); v.painel.botao(2, "C7 · no meio"); v.painel.botao(3, "F7 · no fundo"); if (const float p = dados.sala[std::size_t(c)].vip; p > 0) { std::snprintf(b, sizeof b, "C7 VIP · reclina e traz pipoca · %s", Hud::reais(p)); v.painel.botao(4, b, v.dinheiro >= p); } }
  else if (q == P_LUGAR && filme < int(horas.size())) { const float h = horas[std::size_t(filme)], p = op == 4 ? dados.sala[std::size_t(c)].vip : preco(c, h); if (v.dinheiro < p) { v.avisar("Dinheiro insuficiente.", 3.f); return; } v.dinheiro -= p; pago = p; Som::dinheiro(false); perdeu = avisou = false;
    passe = float(v.dia) * 24.f + h + 4.f; bilhete = {true, dados.cartaz[std::size_t(quais[std::size_t(filme)])].roteiro, float(v.dia) * 24.f + h, 0, op == 4 ? 1 : op - 1, op == 4}; if (op == 4) temPipoca = true; std::snprintf(b, sizeof b, "Ingresso na mão: %02d:%02d, poltrona %s. A sala é no fundo, à esquerda.", int(h), int(h * 60.f) % 60, poltrona()); v.avisar(b, 6.f); v.salvar = true; }
  else if (q == P_PIPOCA && op <= int(dados.pipoca.size())) { const auto &i = dados.pipoca[std::size_t(op - 1)]; if (v.dinheiro < i.preco) return; v.dinheiro -= i.preco; Som::dinheiro(false); v.comer(2.f * i.vida, i.vida); temPipoca = temPipoca || i.preco > 20; v.avisar(i.mimo.c_str(), 5.f); v.salvar = true; }
  else if (q == P_OPCOES) { if (op == 1) telaCheia = !telaCheia; else if (op == 2) legendas = !legendas; else if (op == 4) { guardar(v, true); levantou = true; } }
}
const char *SalaCinema::poltrona() const { constexpr const char *N[3] = {"A7", "C7", "F7"}; return bilhete.vip ? "C7 VIP" : N[std::clamp(bilhete.lugar, 0, 2)]; }

// ---------------------------------------------------------------- a sessão
bool SalaCinema::sentar(Vivo &v, Salas &gente) {
  const Vector3 p = v.player.position(); int qual = -1, n = 0; float bd = 1e9f; const Planta::Posto *g = nullptr; for (const Planta::Posto &q : gente.de().postos) if (q.papel == Papel::POLTRONA) { if (const float d = std::hypot(q.x - p.x, q.z - p.z); d < bd) { bd = d; qual = n; g = &q; } ++n; }
  char b[120]; if (!g) return false; if (!bilhete.ativo) { v.avisar("Sem ingresso, a poltrona é só enfeite.", 3.f); return false; } if (qual != bilhete.lugar) { std::snprintf(b, sizeof b, "Esta não é a sua. A sua é a %s.", poltrona()); v.avisar(b, 3.f); return false; }
  assento = {g->x, g->y, g->z}; assentoYaw = g->yaw; const float falta = bilhete.inicio - v.relogio(); if (falta > 0 && falta < 24.f && bilhete.pos < 1.f) { v.hora += falta; while (v.hora >= 24.f) { v.hora -= 24.f; ++v.dia; } } // espera a sessão ali mesmo
  assistindo = true; oy = op = 0; risos = 0; if (!avisou) v.avisar("As luzes vão se apagar. Aperte E para as opções.", 5.f); avisou = true; return true;
}
void SalaCinema::guardar(Vivo &v, bool aviso) { if (!assistindo) return; assistindo = telaCheia = false; bilhete.pos = projetor.voltaPara(); projetor.parar(); char b[140]; if (aviso) { std::snprintf(b, sizeof b, "Filme pausado em %d:%02d. É só voltar à poltrona %s.", int(bilhete.pos) / 60, int(bilhete.pos) % 60, poltrona()); v.avisar(b, 5.f); } v.salvar = true; }
void SalaCinema::saiu(Vivo &v) { guardar(v, true); la = false; temPipoca = false; }

void SalaCinema::plateiaDiz(Salas &g, int tipo, int quantos) { const auto &F = dados.falas[std::size_t(tipo)]; int n = 0; for (const std::uint8_t p : g.papel) n += p == Papel::PLATEIA; if (!n) return; for (int k = 0, i = int(sorte() % unsigned(Salas::N)); k < Salas::N && quantos > 0; ++k, i = (i + 5) % Salas::N) if (const auto w = std::size_t(i); g.act[w] && g.papel[w] == Papel::PLATEIA) { g.baloes.falar(i, F[std::size_t(vez++) % F.size()].c_str(), g.x[w], g.y[w] - 0.4f, g.z[w], 2.6f); --quantos; } }
Vector3 SalaCinema::telaMeio() const { return onde.f.p(S::TELA_U, S::V0 + 0.2f, onde.y + PlantaShopping::SOBE + S::TELA_Y + S::TELA_H * 0.5f); }

void SalaCinema::update(float dt, const FrameInput &in, Vivo &v, Salas &g, const Lugar &l, bool dentro, int limite, bool celular, int linhas) {
  onde = l; if (!l.ok) return; trocarCartaz(); const Vector3 p = v.player.position(); const float dx = p.x - l.f.ox, dz = p.z - l.f.oz, w = dx * l.f.ix + dz * l.f.iz; const bool antes = la; const float u = dx * l.f.ex + dz * l.f.ez; la = dentro && w > S::V0 && w < S::V1 + 1.f && u > S::U0 - 0.3f && u < S::U1 + 0.3f && p.y > l.y + PlantaShopping::SOBE - 1.f; /* atrás das lojas também há a galeria e a ala nova */
  { // cordão na porta: sem ingresso, só até o tapete
    if (corpo.IsInvalid()) { corpo = v.phys.bodies().CreateAndAddBody(JPH::BodyCreationSettings(new JPH::BoxShape(JPH::Vec3(0.75f, 1.1f, 0.08f), 0.02f), JPH::RVec3(p.x, p.y - ESCONDE, p.z), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC), JPH::EActivation::DontActivate); fechado = false; }
    const bool f = !bilhete.ativo && !la; if (f != fechado || (f && dt == 0)) { fechado = f; const Vector3 q = l.f.p(S::PORTA_U, PlantaShopping::FUNDO - 0.35f, l.y + PlantaShopping::SOBE + (f ? 1.1f : -ESCONDE)); v.phys.bodies().SetPositionAndRotation(corpo, JPH::RVec3(q.x, q.y, q.z), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), l.f.yaw(0, 1)), JPH::EActivation::DontActivate); }
    const Vector3 q = l.f.p(S::PORTA_U, PlantaShopping::FUNDO - 0.35f, p.y); disse -= dt; if (fechado && dentro && p.y > l.y + 3.f && std::hypot(p.x - q.x, p.z - q.z) < 1.0f && disse <= 0) { disse = 8.f; const auto &F = dados.falas[DadosCinema::SEM_INGRESSO]; v.avisar(F[std::size_t(vez++) % F.size()].c_str(), 4.f); } }
  if (bilhete.ativo && dentro) {
    if (projetor.fase == Cinema::NADA) projetor.preparar(bilhete.roteiro, linhas);
    if (projetor.fase == Cinema::FALHOU && !perdeu) { perdeu = true; bilhete = {}; assistindo = false; levantou = true; v.avisar("O projetor quebrou. A bilheteria devolveu o seu dinheiro.", 5.f); v.dinheiro += pago; v.salvar = true; return; }
    int n = 0; for (int i = 0; i < Salas::N; ++i) n += g.act[std::size_t(i)] && g.papel[std::size_t(i)] == Papel::PLATEIA; const int quer = std::min(PLATEIA, std::max(6, limite / 3));
    if (n < quer && !la) { const auto &ps = g.de().postos; for (int i = 0; i < int(ps.size()) && n < quer; ++i) if (ps[std::size_t(i)].papel == Papel::PLATEIA && g.livre(i)) { if (g.vivos() >= limite) for (int k = 0; k < Salas::N; ++k) if (g.act[std::size_t(k)] && g.papel[std::size_t(k)] == Papel::VITRINE) { g.tirar(k); break; } if (g.nascer(i, Papel::PLATEIA, -1) < 0) break; ++n; } }
  } else if (!dentro && !bilhete.ativo && projetor.fase != Cinema::NADA) projetor.soltar();
  if (la && !antes && bilhete.ativo) { const auto &F = dados.falas[DadosCinema::LANTERNINHA]; const std::string &t = F[std::size_t(vez++) % F.size()]; const std::size_t k = std::min(t.find("%s"), t.size()); char c[180]; std::snprintf(c, sizeof c, "Lanterninha: \"%.*s%s%s\"", int(k), t.c_str(), k < t.size() ? poltrona() : "", k < t.size() ? t.c_str() + k + 2 : ""); v.avisar(c, 5.f); }
  if (assistindo && projetor.fase == Cinema::PRONTO) projetor.comecar(bilhete.pos, true);
  const bool passa = projetor.fase == Cinema::FILME || projetor.fase == Cinema::TRAILER; claro += ((la ? passa ? 0.11f : 0.72f : 1.f) - claro) * std::min(1.f, dt * (la == antes ? 1.4f : 60.f));
  if ((tPalmas > 0) && (tPalmas -= dt) <= 0) for (int i = 0; i < Salas::N; ++i) if (g.papel[std::size_t(i)] == Papel::PLATEIA) g.gesto[std::size_t(i)] = Gesto::NADA;
  if (!assistindo) { if (projetor.fase == Cinema::CARREGANDO) projetor.update(0, p, telaMeio()); return; }
  const float volta = std::exp(-dt * (in.lookYaw != 0 || in.lookPitch != 0 ? 0.f : 1.4f)); oy = std::clamp((oy + in.lookYaw) * volta, -1.5f, 1.5f); op = std::clamp((op + in.lookPitch) * volta, -0.5f, 0.6f);
  projetor.update(dt, {assento.x, assento.y + 1.2f, assento.z}, telaMeio()); bilhete.pos = projetor.fase == Cinema::FILME ? projetor.t : bilhete.pos;
  if (projetor.risos != risos) { risos = projetor.risos; plateiaDiz(g, DadosCinema::RISO, 2); }
  if (celular && passa && (tCel -= dt) <= 0) { tCel = 6.f; ++reclamacoes; plateiaDiz(g, DadosCinema::CELULAR, reclamacoes % 3 ? 1 : 3); } else if (!celular) tCel = 0.6f;
  if (passa && (tPapo -= dt) <= 0) { tPapo = 38.f + float(sorte() % 30u); plateiaDiz(g, DadosCinema::PLATEIA, 1); }
  if (projetor.fase == Cinema::FIM) {
    ganhou = std::find(vistos.begin(), vistos.end(), bilhete.roteiro) == vistos.end(); if (ganhou && vistos.size() < 40) vistos.push_back(bilhete.roteiro); v.vida = 100.f; bilhete = {}; passe = v.relogio() + 1.f; assistindo = telaCheia = temPipoca = false; levantou = true; projetor.parar(); v.salvar = true; tPalmas = 7.f; for (int i = 0; i < Salas::N; ++i) if (g.act[std::size_t(i)] && g.papel[std::size_t(i)] == Papel::PLATEIA) g.gesto[std::size_t(i)] = Gesto::CANTA_PALMA; plateiaDiz(g, DadosCinema::FIM, 3);
    v.avisar(ganhou ? "Fim! Vida cheia e um brinde do filme: dois chaveiros para dar de presente." : "Fim! Nada como um filme: vida cheia.", 7.f); }
}

void SalaCinema::camera(Camera3D &cam) const {
  const Vector3 o{assento.x, assento.y + (bilhete.vip ? 1.08f : 1.24f) /* a VIP reclina */, assento.z}, m = telaMeio(); const float d = std::max(1.f, Vector3Distance(o, m)), a = std::atan2(m.x - o.x, m.z - o.z) + oy, i = std::asin((m.y - o.y) / d) - op;
  cam.position = o; cam.target = {o.x + std::sin(a) * std::cos(i), o.y + std::sin(i), o.z + std::cos(a) * std::cos(i)}; cam.up = {0, 1, 0}; cam.fovy = std::clamp(2.f * std::atan((S::TELA_H * 0.5f + 1.15f) / d) * RAD2DEG, 40.f, 72.f);
}
void SalaCinema::desenhar() const {
  if (!onde.ok) return; const auto em = [&](const Vector3 &p, float e) { const float s = std::sin(e), c = std::cos(e); Matrix m = MatrixIdentity(); m.m0 = c; m.m2 = -s; m.m8 = s; m.m10 = c; m.m12 = p.x; m.m13 = p.y; m.m14 = p.z; return m; };
  if (fechado) DrawMesh(cordao, mat, em(onde.f.p(S::PORTA_U, PlantaShopping::FUNDO - 0.35f, onde.y + PlantaShopping::SOBE), onde.f.yaw(0, 1)));
  if (assistindo && temPipoca) { const float a = assentoYaw; DrawMesh(balde, mat, em({assento.x + std::sin(a) * 0.52f - std::cos(a) * 0.3f, assento.y + 0.88f, assento.z + std::cos(a) * 0.52f + std::sin(a) * 0.3f}, a)); }
}
void SalaCinema::hud(const Hud::Fontes &f, float W, float H, bool toque) const {
  if (!assistindo) return; const Texture2D *t = imagem(); float baixo = H;
  if (telaCheia && t) { DrawRectangle(0, 0, int(W) + 1, int(H) + 1, BLACK); const float e = std::min(W / float(t->width), H / float(t->height)), w = float(t->width) * e, h = float(t->height) * e; DrawTexturePro(*t, {0, 0, float(t->width), -float(t->height)}, {(W - w) * 0.5f, (H - h) * 0.5f, w, h}, {0, 0}, 0, WHITE); }
  if (projetor.fase == Cinema::CARREGANDO) Hud::textoCentro(f.bold, "O projetor está esquentando…", W * 0.5f, H * 0.8f, 20, WHITE);
  const char *nome = "", *txt = projetor.legenda(&nome); const float tm = std::clamp(H / 24.f, 16.f, 30.f), w = std::min(W - (toque ? 260.f : 40.f), tm * 34.f);
  if (legendas && *txt) { const float unica = Hud::largura(f.bold, txt, tm), lw = std::min(w, unica + 2.f), h = Hud::quebrar(f.bold, txt, 0, 0, lw, tm, WHITE, false) + (*nome ? tm * 0.95f : 0.f), x = (W - lw) * 0.5f, y = baixo - h - 16.f; DrawRectangleRounded({x - 12, y - 6, lw + 24, h + 12}, 0.18f, 6, Color{6, 8, 12, 190}); if (*nome) Hud::texto(f.bold, nome, x, y - 1.f, tm * 0.74f, Color{255, 204, 84, 255}, false); Hud::quebrar(f.bold, txt, x, y + (*nome ? tm * 0.95f : 0.f), lw, tm, WHITE); }
  const char *op_ = toque ? "E: opções" : "[E] opções"; Hud::texto(f.reg, op_, W - 24.f - Hud::largura(f.reg, op_, 14), 14.f, 14, Color{220, 224, 232, 170});
}

// ---------------------------------------------------------------- salvo
/** ativo,início,lugar,ponto do filme,0,roteiro[,visto+visto...]. Antes da versão com vários filmes o 5º campo era 1 para quem viu o primeiro. */
std::string SalaCinema::salvo() const {
  if (!bilhete.ativo && vistos.empty()) return {}; char b[128]; std::snprintf(b, sizeof b, "%d,%.2f,%d,%.1f,0,%s", int(bilhete.ativo), double(bilhete.inicio), bilhete.lugar + (bilhete.vip ? 3 : 0), double(assistindo ? projetor.voltaPara() : bilhete.pos), bilhete.ativo ? bilhete.roteiro.c_str() : "-");
  std::string r = b; for (std::size_t i = 0; i < vistos.size(); ++i) r += (i ? "+" : ",") + vistos[i]; return r;
}
/** Os filmes mudaram de nome em 2026-12-29: o ingresso e os filmes vistos de um jogo salvo antes continuam valendo. */
static std::string idNovo(const std::string &q) {
  static constexpr const char *TROCA[][2] = {{"vizinhadores", "plantao"}, {"dona", "areia"}, {"marmiteiros", "praia"}, {"enfarinhadas", "padaria"}, {"latinha", "figo"}, {"noite", "apagao"}, {"fomes", "pastel"}};
  for (const auto &t : TROCA) if (q == t[0]) return t[1];
  return q;
}
void SalaCinema::abrir(const std::string &t) {
  int a = 0, l = 0, w = 0, n = 0; float i = 0, p = 0; if (std::sscanf(t.c_str(), "%d,%f,%d,%f,%d,%n", &a, &i, &l, &p, &w, &n) < 5 || !n) return;
  const std::size_t v = t.find(',', std::size_t(n)); const std::string r = idNovo(t.substr(std::size_t(n), v == std::string::npos ? v : v - std::size_t(n))); vistos.clear(); if (w & 1) vistos.push_back("plantao");
  for (std::size_t k = v; k != std::string::npos && vistos.size() < 40;) { const std::size_t f = t.find('+', ++k); const std::string q = idNovo(t.substr(k, f == std::string::npos ? f : f - k)); if (Cinema::nomeValido(q)) vistos.push_back(q); k = f; }
  passe = i + 4.f; if (a && Cinema::nomeValido(r) && r != "-") bilhete = {true, r, i, std::max(0.f, p), std::clamp(l, 0, 5) % 3, l >= 3 && l <= 5}; else if (a) bilhete = {};
}

// ---------------------------------------------------------------- cartaz da internet
void SalaCinema::lerCartaz(const std::string &pasta, bool cache) { dados.carregar(pasta + "cartaz.json"); if (DadosCinema d; cache && d.carregar(Http::cacheDir() + "/cinema/cartaz.json") && d.versao > dados.versao) dados = std::move(d); }
std::array<DadosShopping::Centro::Cartaz, 3> SalaCinema::naParede(int c) const {
  std::array<DadosShopping::Centro::Cartaz, 3> r; const std::string dia = hoje(); std::size_t n = 0;
  for (const auto &f : dados.cartaz) if (n < 3 && f.em[std::size_t(c)] && DadosCinema::emCartaz(f, dia.c_str())) { const std::size_t k = f.titulo.find(": "); r[n++] = {k == std::string::npos ? f.titulo : f.titulo.substr(k + 2), f.genero}; } return r;
}
void SalaCinema::buscarCartaz() {
  const std::string guardado = Http::cacheDir() + "/cinema/cartaz.json";
  novo = std::make_shared<Novo>(); std::thread([n = novo, guardado, tem = dados.versao] { // solta: fechar o jogo não espera a internet
    std::vector<std::uint8_t> t; if (Http::get(Cinema::endereco() + "cartaz.json", t) != 200 || t.size() > 200000 || !n->d.ler(std::string(t.begin(), t.end())) || n->d.versao <= tem) return;
    Http::writeFile(guardado, t); n->estado = 1; }).detach();
}
bool SalaCinema::trocarCartaz() { // só sem ingresso na mão: quem comprou vê o filme que comprou
  if (!novo || !novo->estado || bilhete.ativo || assistindo) return false; TraceLog(LOG_INFO, "RJ: cartaz novo do cinema: versão %d, %d filmes", novo->d.versao, int(novo->d.cartaz.size())); dados = std::move(novo->d); projetor.trailers = dados.trailers; novo.reset(); quais.clear(); horas.clear(); return true;
}
