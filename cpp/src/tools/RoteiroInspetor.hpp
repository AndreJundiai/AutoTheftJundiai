#pragma once
#include "ai/Percepcao.hpp"
#include "ai/Peds.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "core/Entrada.hpp"
#include "game/EnterExit.hpp"
#include "game/Imoveis.hpp"
#include "game/Player.hpp"
#include "game/Vehicle.hpp"
#include "map/Streamer.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
/**
 * INSPETOR (ATJ_INSPETOR=<parte>/<partes> com --teste-mapa): percorre os lugares do Guia e os bairros das casas à venda usando os comandos do
 * jogador — entra no carro com E, dirige pela rua desviando do trânsito, desce, anda e corre pela calçada — e anota o que quebra a física, com
 * lugar, rua e foto. Com --teste-missoes só observa (`observar`). Não conserta nem reprova: escreve linhas ACHADO, que `cpp/inspetor.sh` junta no relatório.
 */
struct RoteiroInspetor {
  enum Tipo : int { CARRO_PRESO, CARRO_VOANDO, CARRO_ENTERRADO, CARRO_TOMBOU, CARRO_SALTOU, NAO_ENTRA, NAO_SAI, PE_PRESO, PE_CAIU_MAPA, PE_FLUTUA, BATI_DENTRO, RUA_FECHADA, RUA_MUITO_INCLINADA, RUA_DEGRAU, SEM_RUA,
    GENTE_FLUTUA, GENTE_NO_CARRO, GENTE_PAREDE, TRANSITO_JUNTO, TRANSITO_PAREDE, TRANSITO_FLUTUA, TRANSITO_PARADO, N_TIPOS };
  bool ligado = false, observa = false, fim = false, pronta = false, temCam = false; char foto[48] = ""; Vector3 olho{}, alvo{};
  void ligar(bool teste, bool missoes) {
    const char *q = teste ? std::getenv("ATJ_INSPETOR") : nullptr; if (!q) return;
    if (missoes) { observa = true; return; }
    ligado = true; if (std::sscanf(q, "%d/%d", &parte, &partes) != 2 || partes < 1) { parte = 0; partes = 1; }
  }
  /** `onde(i, nome, tam, x, z)`: a parada i existe? (o nome vazio marca o fim da lista) */
  template <class Onde> void quadro(float dt, float simT, FrameInput &in, float &yaw, float &vida, Player &pl, EnterExit &ee, Vehicle *carros, int nCarros, const Traffic &tr, const Peds &pe, const RoadGraph &g, Physics &phys, const Terrain &ter, const Streamer &m, bool achou, Onde &&onde) {
    if (simT < 3.f || fim || !achou) return;
    in = FrameInput{}; vida = 100; t += dt; const Vector3 p = pl.position();
    const auto vai = [&](int k) { passo = k; t = 0; preso = 0; };
    switch (passo) {
    case 0: { // próxima parada desta parte
      char n[64] = ""; float x = 0, z = 0; const bool ok = onde(parada, n, int(sizeof n), x, z);
      if (!n[0]) { fim = true; return; }
      if (!ok || parada % partes != parte) { if (!ok && parada % partes == parte) { std::printf("PARADA|%s|nao encontrada no mapa\n", n); ++semMapa; } ++parada; return; }
      std::snprintf(nome, sizeof nome, "%s", n); px = x; pz = z; if (ee.estado == Estado::DIRIGINDO) { in.pressE = t < dt * 1.5f; if (t < 6.f) return; }
      vai(1); } break;
    case 1: { // espera o bairro carregar
      const bool pronto = m.ready(px, pz) && m.pending() == 0;
      if (std::hypot(p.x - px, p.z - pz) > 3.f || !pronto) pl.teleport(JPH::RVec3(px, m.height(px, pz) + 1.2f, pz));
      if (!(pronto && t > 2.f) && t < 90.f) return;
      Vector3 r; float h = 0; if (!m.nearestRoad(px, pz, r, h) || std::hypot(r.x - px, r.z - pz) > 250.f) { anotar(SEM_RUA, {px, m.height(px, pz), pz}, m, 0, "nenhuma rua perto"); fechar(m); ++parada; vai(0); return; }
      h += PI; // o ponto é da faixa esquerda do trecho: na mão certa, o carro aponta para o outro sentido
      carro = &carros[(parada / partes) % nCarros]; carro->erguer(phys); carro->teleport(phys, r.x, m.height(r.x, r.z) + 0.9f, r.z, h); cx = r.x; cz = r.z; varrer(phys, g, ter, m, r);
      if (std::getenv("ATJ_INSPETOR_PARADO")) { const float s = 14.f; carro->teleport(phys, r.x + std::cos(h) * 40.f, m.height(r.x + std::cos(h) * 40.f, r.z - std::sin(h) * 40.f) + 1.f, r.z - std::sin(h) * 40.f, h); fx = r.x - std::cos(h) * s; fz = r.z + std::sin(h) * s; vai(6); return; }
      vai(2); } break;
    case 6: { // parado no acostamento, só olhando o movimento passar
      if (t < 0.5f) pl.teleport(JPH::RVec3(fx, m.height(fx, fz) + 0.4f, fz)); yaw = std::atan2(fx - cx, fz - cz);
      if (t > 60.f) { ++feitas; fechar(m); ++parada; vai(0); } } break;
    case 2: { // ao lado da porta do motorista
      if (t < 0.6f) { apertou = false; const Vector3 c = carro->position(phys), d = carro->right(phys); const float l = carro->halfW() + 0.75f; pl.teleport(JPH::RVec3(c.x + d.x * l, m.height(c.x + d.x * l, c.z + d.z * l) + 0.4f, c.z + d.z * l)); return; }
      if (!apertou || (t > 6.f && t - dt <= 6.f)) in.pressE = apertou = true; // uma vez, e de novo se não deu
      if (ee.estado == Estado::DIRIGINDO) { if (ee.carro) carro = ee.carro; const Vector3 c = carro->position(phys); base = c.y - chao(g, ter, c.x, c.z); ante = c; tAr = tChao = 0; res = 0; tRe = 0; apertou = false; vai(3); }
      else if (t > 12.f) { anotar(NAO_ENTRA, p, m, 0, nomeCarro()); ee.forcar(pl, carro, *bus); }
      } break;
    case 3: { // dirige
      const float v = carro->speed(phys); const Vector3 c = carro->position(phys);
      dirigir(dt, in, pl, tr, pe, g, phys, m, v, c); vigiarCarro(dt, tr, g, ter, phys, m, v, c, in.fwd);
      metros += std::fabs(double(v)) * double(dt); if (t > 26.f || res > 3) vai(4); } break;
    case 4: // para e desce
      in.fwd = 0; in.handbrake = true; if (std::fabs(carro->speed(phys)) < 0.6f && !apertou) { in.pressE = true; apertou = true; tE = 0; } tE += dt; if (apertou && tE > 4.f) apertou = false;
      if (ee.estado == Estado::APE) { apertou = false; antePe = p; tAr = 0; lado = 1; vai(5); }
      else if (t > 16.f) { anotar(NAO_SAI, carro->position(phys), m, 0, nomeCarro()); fechar(m); ++parada; ++forcado; const Vector3 c = carro->position(phys); ee.estado = Estado::APE; ee.carro = nullptr; pl.visible = true; pl.teleport(JPH::RVec3(c.x + 3, m.height(c.x + 3, c.z) + 0.5f, c.z)); vai(0); }
      break;
    case 5: { // anda 14 s, corre 8 s e pula no caminho
      float ax, az; const float hx = std::sin(rumoPe), hz = std::cos(rumoPe); if (t <= dt * 1.5f) rumoPe = pl.heading;
      if (seguir(g, p.x, p.z, hx, hz, 5.f, 1.3f, true, ax, az)) { const float dx = ax - p.x, dz = az - p.z; rumoPe = std::atan2(dx, dz); }
      const float r = rumoPe + (tDesvio > 0 ? 1.25f * lado : 0.f); if (tDesvio > 0) tDesvio -= dt;
      yaw = r + PI; in.fwd = 1; in.run = t > 14.f; in.pular = std::fmod(t, 9.f) < dt && t > 1.f; vigiarPe(dt, pl, g, ter, phys, m, p);
      metrosPe += double(std::hypot(p.x - antePe.x, p.z - antePe.z)); antePe = p;
      if (t > 22.f) { std::printf("PARADA|%s|ok\n", nome); std::fflush(stdout); ++feitas; fechar(m); ++parada; vai(0); } } break;
    }
    olhar(dt, tr, pe, g, phys, ter, m, p);
  }
  /** Só observa a rua em volta (nas missões, quem joga é o roteiro delas). */
  void observar(float dt, const Traffic &tr, const Peds &pe, const RoadGraph &g, const Physics &phys, const Terrain &ter, const Streamer &m, Vector3 p, const char *onde) {
    std::snprintf(nome, sizeof nome, "%s", onde); if (std::hypot(p.x - ultX, p.z - ultZ) > 6.f) quieto = 4.f; // teleporte do roteiro: a rua ainda está enchendo
    ultX = p.x; ultZ = p.z; if ((quieto -= dt) > 0 || m.pending() > 0) return;
    olhar(dt, tr, pe, g, phys, ter, m, p);
  }
  int resumo() const {
    std::printf("INSPETOR|paradas %d|sem lugar no mapa %d|km de carro %.2f|km a pe %.2f|minutos olhando %.1f|ruas varridas km %.1f\n", feitas, semMapa, metros / 1000, metrosPe / 1000, tOlhou / 60, varrido / 1000);
    for (int k = 0; k < 4; ++k) if (viaT[k] > 0) std::printf("VELOCIDADE|%s|media %.0f km/h|maior %.0f km/h|%.0f s de carros vistos\n", k == 0 ? "rodovia" : k == 1 ? "via expressa" : k == 2 ? "avenida" : "rua", 3.6 * viaV[k] / viaT[k], 3.6 * double(viaMax[k]), viaT[k]);
    std::printf("MAO UNICA|%.0f s de carros vistos|%.1f s na contramao\n", unicaT, contraT);
    for (int k = 0; k < N_TIPOS; ++k) std::printf("TOTAL|%s|%d|%.1f\n", NOMES[k], vezes[k], seg[k]);
    return (ligado && !fim) || (ligado && !feitas);
  }
  EventBus<> *bus = nullptr;

private:
  static constexpr const char *NOMES[N_TIPOS] = {"carro_preso", "carro_voando", "carro_enterrado", "carro_tombou", "carro_saltou", "nao_entra_no_carro", "nao_sai_do_carro", "a_pe_preso", "a_pe_caiu_do_mapa", "a_pe_flutua", "meu_carro_dentro_de_outro",
    "rua_fechada_por_parede", "rua_inclinada_demais", "degrau_na_rua", "sem_rua", "pessoa_flutua_ou_enterrada", "pessoa_dentro_de_carro", "pessoa_atravessou_parede", "carros_um_dentro_do_outro", "carro_do_transito_na_parede", "carro_do_transito_flutua", "transito_parado_sem_motivo"};
  static constexpr std::size_t NP = std::size_t(Peds::N), NC = std::size_t(Traffic::N);
  int parte = 0, partes = 1, parada = 0, passo = 0, feitas = 0, semMapa = 0, res = 0, forcado = 0; char nome[64] = "";
  float fx = 0, fz = 0, t = 0, px = 0, pz = 0, cx = 0, cz = 0, base = 0, preso = 0, tAr = 0, tChao = 0, tRe = 0, tE = 0, rumoPe = 0, tDesvio = 0, lado = 1, quieto = 4, ultX = 0, ultZ = 0; bool apertou = false; Vehicle *carro = nullptr; Vector3 ante{}, antePe{};
  double unicaT = 0, contraT = 0; // s de carros vistos em rua de mão única, e quantos na contramão
  double viaT[4]{}, viaV[4]{}; float viaMax[4]{};
  double metros = 0, metrosPe = 0, tOlhou = 0, varrido = 0, seg[N_TIPOS]{}; int vezes[N_TIPOS]{}, fotos[N_TIPOS]{};
  struct Visto { int tipo; float x, z; }; std::array<Visto, 512> visto{}; int nVisto = 0;
  std::array<float, NP> pAr{}, pCarro{}, pax{}, paz{}; std::array<bool, NP> pEra{}; std::array<float, NC> cAr{}, cParou{}, cJunto{}, cPar{};

  const char *nomeCarro() const { return carro ? nomeTipo(carro->type) : "carro"; }
  static const char *nomeTipo(CarType c) {
    switch (c) { case CarType::SEDAN: return "sedan"; case CarType::TAXI: return "taxi"; case CarType::PICAPE: return "picape"; case CarType::HATCH: return "hatch"; case CarType::ESPORTIVO: return "esportivo"; case CarType::SUV: return "suv"; case CarType::FURGAO: return "furgao";
    case CarType::MOTO: return "moto"; case CarType::BICICLETA: return "bicicleta"; case CarType::CAMINHAO: return "caminhao"; case CarType::TRATOR: return "trator"; default: return "outro tipo"; }
  }
  static float chao(const RoadGraph &g, const Terrain &ter, float x, float z) { return ter.height(x, z) + g.elevacaoRodas(ter, x, z); }
  /** Uma linha por defeito e lugar (30 m); as duas primeiras de cada tipo, e as graves até quatro, ganham foto. */
  void anotar(int k, Vector3 q, const Streamer &m, double s, const char *detalhe) {
    seg[k] += s;
    for (int i = 0; i < nVisto; ++i) if (visto[std::size_t(i)].tipo == k && std::hypot(visto[std::size_t(i)].x - q.x, visto[std::size_t(i)].z - q.z) < 30.f) return;
    if (nVisto < int(visto.size())) visto[std::size_t(nVisto++)] = {k, q.x, q.z};
    ++vezes[k]; char f[48] = "-";
    if (ligado && !pronta && !temCam && fotos[k] < (k <= BATI_DENTRO || k == RUA_FECHADA ? 4 : 2)) {
      ++fotos[k]; std::snprintf(foto, sizeof foto, "insp-%d-%s-%d.png", parte, NOMES[k], fotos[k]); std::snprintf(f, sizeof f, "%s", foto); pronta = temCam = true; esperaFoto = 2;
      alvo = {q.x, q.y + 1.f, q.z}; float a = 0.6f; for (int i = 0; i < 8; ++i, a += PI / 4) { olho = {q.x + std::sin(a) * 9.f, q.y + 4.f, q.z + std::cos(a) * 9.f}; if (!fis || Percepcao::livre(*fis, alvo, olho)) break; }
    }
    const char *r = m.nomeRua(q.x, q.z); std::printf("ACHADO|%s|%.1f|%.1f|%s|%s|%s|%s\n", NOMES[k], double(q.x), double(q.z), nome, r ? r : "-", detalhe, f); std::fflush(stdout);
  }
  void fechar(const Streamer &) { cAr.fill(0); cParou.fill(0); cJunto.fill(0); cPar.fill(0); pAr.fill(0); pCarro.fill(0); pEra.fill(false); quieto = 3; }

  /** Ponto `frente` m adiante seguindo a rua mais alinhada com (hx,hz), sempre em frente nas esquinas; `folga` m para dentro da mão (ou, a pé, para fora do meio-fio). */
  bool seguir(const RoadGraph &g, float x, float z, float hx, float hz, float frente, float folga, bool calcada, float &ox, float &oz) const {
    int e = -1; float melhor = 1e9f, te = 0;
    for (std::size_t i = 0; i < g.edges.size(); ++i) {
      const RoadGraph::Edge &a = g.edges[i]; const RoadGraph::Node &A = g.nodes[a.a], &B = g.nodes[a.b]; if (a.len < 0.5f || a.w < 4.f) continue;
      const float ux = (B.x - A.x) / a.len, uz = (B.z - A.z) / a.len, k = std::clamp((x - A.x) * ux + (z - A.z) * uz, 0.f, a.len), d = std::hypot(A.x + ux * k - x, A.z + uz * k - z);
      if (const float c = d + 9.f * (1.f - std::fabs(ux * hx + uz * hz)); d < 18.f && c < melhor) { melhor = c; e = int(i); te = k; }
    }
    if (e < 0) return false;
    naRodovia = g.edges[std::size_t(e)].w >= 11.5f;
    const RoadGraph::Edge *a = &g.edges[std::size_t(e)]; float ux = (g.nodes[a->b].x - g.nodes[a->a].x) / a->len, uz = (g.nodes[a->b].z - g.nodes[a->a].z) / a->len; bool vaiB = ux * hx + uz * hz >= 0; float resta = vaiB ? a->len - te : te;
    std::uint32_t no = vaiB ? a->b : a->a; if (!vaiB) { ux = -ux; uz = -uz; } float bx = g.nodes[no].x - ux * resta, bz = g.nodes[no].z - uz * resta;
    for (int i = 0; i < 12 && frente > resta; ++i) {
      frente -= resta; bx = g.nodes[no].x; bz = g.nodes[no].z; const RoadGraph::Edge *n = nullptr; float c0 = -0.2f, vx = 0, vz = 0; std::uint32_t outro = 0; const RoadGraph::Node &N = g.nodes[no];
      for (std::uint32_t k = N.first; k < N.first + N.count; ++k) { const RoadGraph::Edge &q = g.edges[g.adj[k]]; if (&q == a || q.len < 0.3f || q.w < 4.f) continue; const std::uint32_t o = q.a == no ? q.b : q.a; const float wx = (g.nodes[o].x - N.x) / q.len, wz = (g.nodes[o].z - N.z) / q.len; if (const float c = wx * ux + wz * uz; c > c0) { c0 = c; n = &q; vx = wx; vz = wz; outro = o; } }
      if (!n) { acabou = true; frente = 0; resta = 1; break; }
      a = n; ux = vx; uz = vz; no = outro; resta = a->len;
    }
    const float s = calcada ? a->w * 0.5f + folga : std::min(a->w * 0.25f, folga); ox = bx + ux * frente - uz * s; oz = bz + uz * frente + ux * s; return true;
  }
  mutable bool acabou = false, naRodovia = false; const Physics *fis = nullptr; int esperaFoto = 0;
public:
  void ver(const Physics *f) { fis = f; }
  /** A câmera precisa de dois quadros no lugar antes da foto. */
  bool hora() { return pronta && --esperaFoto <= 0; }
private:
  void dirigir(float dt, FrameInput &in, const Player &, const Traffic &tr, const Peds &pe, const RoadGraph &g, Physics &phys, const Streamer &m, float v, Vector3 c) {
    const Vector3 f = carro->forward(phys), e = carro->right(phys), r{-e.x, -e.y, -e.z}; acabou = false; // Vehicle::right é o lado do motorista (esquerda de quem dirige)
    float ax, az;
    if (tRe > 0) { tRe -= dt; in.fwd = -1; in.side = 0.6f * lado; return; }
    if (!seguir(g, c.x, c.z, f.x, f.z, 6.f + std::fabs(v) * 0.7f, 1.9f, false, ax, az) || acabou) { if (std::fabs(v) < 1.f) t = std::max(t, 26.1f); else in.fwd = -1; return; } // rua sem saída: encerra o trecho
    const float dx = ax - c.x, dz = az - c.z, l = std::hypot(dx, dz) + 1e-4f, frente = (dx * f.x + dz * f.z) / l, de = (dx * r.x + dz * r.z) / l;
    in.side = std::clamp(de * 2.2f, -1.f, 1.f); float quer = (naRodovia ? 26.f : 12.f) * std::clamp(frente, 0.35f, 1.f); // na rodovia acompanha o fluxo
    if (std::fabs(de) > 0.35f) quer = std::min(quer, 5.f);
    bool alguem = false; const float ver = carro->massa() > 3000 ? 11.f : 7.f, ate = ver + std::fabs(v) * 1.1f + (v > 15.f ? v * 1.5f : 0.f);
    const auto naReta = [&](float x, float z, float meia) { const float ex = x - c.x, ez = z - c.z, a = ex * f.x + ez * f.z, b = ex * r.x + ez * r.z; return a > 0 && a < ate && std::fabs(b) < meia; };
    for (std::size_t i = 0; i < NC; ++i) if (tr.act[i] && naReta(tr.x[i], tr.z[i], 1.9f)) alguem = true;
    for (std::size_t i = 0; i < NP; ++i) if (pe.act[i] && naReta(pe.x[i], pe.z[i], 1.5f)) alguem = true;
    if (alguem) quer = 0; in.fwd = v < quer - 0.3f ? 1.f : v > quer + 1.5f && v > 0.8f ? -0.7f : 0.f; if (alguem && v < 0.8f) in.handbrake = true;
    tFila = alguem && v < 0.5f ? tFila + dt : 0.f; if (tFila > 12.f) { tFila = 0; tRe = 1.5f; lado = -lado; ++res; }
    if (in.fwd > 0.5f && std::fabs(v) < 0.35f) preso += dt; else preso = 0;
    if (preso > 4.f) { // acelera e não sai do lugar, sem ninguém na frente
      const Vector3 a{c.x, c.y + 0.4f, c.z}, b{c.x + f.x * 5.f, c.y + 0.4f + f.y * 5.f, c.z + f.z * 5.f}; char d[64]; std::snprintf(d, sizeof d, "%s, %s", nomeCarro(), Percepcao::livre(phys, a, b) ? "sem parede na frente" : "parede ou objeto fixo na frente");
      anotar(CARRO_PRESO, c, m, 4, d); preso = 0; tRe = 1.8f; lado = -lado; ++res; }
  }
  float tFila = 0;
  void vigiarCarro(float dt, const Traffic &tr, const RoadGraph &g, const Terrain &ter, Physics &phys, const Streamer &m, float v, Vector3 c, float) {
    const bool cai = carro->caida(); const float alt = (cai ? carro->alturaDesenhada() - Vehicle::DEITADA : c.y - base) - chao(g, ter, c.x, c.z); char d[64]; // deitada, a moto não fica na altura de quando está em pé: vale onde ela é desenhada
    if (std::hypot(c.x - ante.x, c.z - ante.z) > std::max(1.5f, 50.f * dt)) { std::snprintf(d, sizeof d, "%s pulou %.1f m num quadro", nomeCarro(), double(std::hypot(c.x - ante.x, c.z - ante.z))); anotar(CARRO_SALTOU, c, m, 0, d); } ante = c;
    tAr = alt > 0.9f ? tAr + dt : 0; if (tAr > 0.7f) { std::snprintf(d, sizeof d, "%s a %.1f m do chao, %.0f km/h", nomeCarro(), double(alt), double(v) * 3.6); anotar(CARRO_VOANDO, c, m, double(dt), d); }
    tChao = alt < -0.6f ? tChao + dt : 0; if (tChao > 0.7f) { std::snprintf(d, sizeof d, "%s %.1f m abaixo do chao", nomeCarro(), double(-alt)); anotar(CARRO_ENTERRADO, c, m, double(dt), d); }
    if (!duasRodas(carro->type) && std::fabs(carro->right(phys).y) > 0.75f) anotar(CARRO_TOMBOU, c, m, double(dt), nomeCarro());
    const Vector3 f = carro->forward(phys); const CarSpec &e = carSpec(carro->type); const Caixa2D eu{c.x, c.z, f.x, f.z, e.halfW * 0.95f, e.halfL * 0.95f};
    for (std::size_t i = 0; i < NC; ++i) if (tr.act[i] && std::fabs(tr.x[i] - c.x) + std::fabs(tr.z[i] - c.z) < 14.f) { const CarSpec &s = carSpec(tr.type[i]); if (const float q = Caixa2D::folga(eu, {tr.x[i], tr.z[i], std::sin(tr.yaw[i]), std::cos(tr.yaw[i]), s.halfW * 0.95f, s.halfL * 0.95f}); q < -0.45f) { std::snprintf(d, sizeof d, "%.1f m para dentro", double(-q)); anotar(BATI_DENTRO, c, m, double(dt), d); } }
  }
  void vigiarPe(float dt, const Player &pl, const RoadGraph &g, const Terrain &ter, const Physics &phys, const Streamer &m, Vector3 p) {
    const float alt = p.y - ter.height(p.x, p.z); char d[64]; const float andou = std::hypot(p.x - antePe.x, p.z - antePe.z) / dt; (void)g;
    if (alt < -1.2f) anotar(PE_CAIU_MAPA, p, m, double(dt), "abaixo do terreno");
    tAr = alt > 2.2f ? tAr + dt : 0; if (tAr > 1.5f && Percepcao::livre(phys, {p.x, p.y + 0.5f, p.z}, {p.x, p.y - 1.2f, p.z})) { std::snprintf(d, sizeof d, "%.1f m acima do terreno sem nada embaixo", double(alt)); anotar(PE_FLUTUA, p, m, double(dt), d); }
    if (andou < 0.25f && !pl.nadando()) preso += dt; else preso = std::max(0.f, preso - dt * 2);
    if (preso > 2.5f) { const float s = std::sin(pl.heading), c = std::cos(pl.heading); const bool par = !Percepcao::livre(phys, {p.x, p.y + 0.9f, p.z}, {p.x + s * 1.2f, p.y + 0.9f, p.z + c * 1.2f}); anotar(PE_PRESO, p, m, 2.5, par ? "parede na calcada" : "barrado por objeto baixo, carro ou pessoa"); preso = 0; tDesvio = 1.6f; lado = -lado; }
  }
  /** Varre as ruas em volta: parede no leito, rampa impossível e degrau. */
  void varrer(const Physics &phys, const RoadGraph &g, const Terrain &ter, const Streamer &m, Vector3 o) {
    for (const RoadGraph::Edge &e : g.edges) {
      const RoadGraph::Node &A = g.nodes[e.a], &B = g.nodes[e.b]; if (e.w < 5.f || e.len < 3.f || std::hypot((A.x + B.x) * 0.5f - o.x, (A.z + B.z) * 0.5f - o.z) > 170.f || !m.ready(A.x, A.z) || !m.ready(B.x, B.z)) continue;
      const float ux = (B.x - A.x) / e.len, uz = (B.z - A.z) / e.len; varrido += double(e.len); float antes = ter.height(A.x, A.z);
      for (float s = 0; s + 3.f <= e.len; s += 3.f) {
        const float x0 = A.x + ux * s, z0 = A.z + uz * s, x1 = x0 + ux * 3.f, z1 = z0 + uz * 3.f, h1 = ter.height(x1, z1), sobe = std::fabs(h1 - antes) / 3.f; char d[64];
        int fechados = 0; for (int k = -1; k <= 1; ++k) { const float q = float(k) * e.w * 0.25f, ox = -uz * q, oz = ux * q, a0 = ter.height(x0 + ox, z0 + oz), a1 = ter.height(x1 + ox, z1 + oz); bool livre = false; for (const float h : {1.0f, 1.6f}) livre |= Percepcao::livre(phys, {x0 + ox, a0 + h, z0 + oz}, {x1 + ox, a1 + h, z1 + oz}); fechados += !livre; }
        if (fechados >= 2) { std::snprintf(d, sizeof d, "%d de 3 faixas fechadas, rua de %.0f m", fechados, double(e.w)); anotar(RUA_FECHADA, {(x0 + x1) * 0.5f, h1, (z0 + z1) * 0.5f}, m, 0, d); }
        if (sobe > 0.6f) { std::snprintf(d, sizeof d, "%.1f m em 3 m", double(sobe * 3)); anotar(RUA_DEGRAU, {x1, h1, z1}, m, 0, d); } else if (sobe > 0.35f) { std::snprintf(d, sizeof d, "%.0f%% de subida", double(sobe) * 100); anotar(RUA_MUITO_INCLINADA, {x1, h1, z1}, m, 0, d); }
        antes = h1;
      }
    }
  }
  /** O trânsito e as pessoas em volta. */
  void olhar(float dt, const Traffic &tr, const Peds &pe, const RoadGraph &g, const Physics &phys, const Terrain &ter, const Streamer &m, Vector3 p) {
    if (ligado && (quieto -= dt) > 0) return;
    tOlhou += double(dt); char d[72];
    const auto caixa = [&](std::size_t i) { const CarSpec &s = carSpec(tr.type[i]); return Caixa2D{tr.x[i], tr.z[i], std::sin(tr.yaw[i]), std::cos(tr.yaw[i]), s.halfW * 0.92f, s.halfL * 0.95f}; };
    for (std::size_t i = 0; i < NP; ++i) {
      const bool conta = pe.act[i] && pe.state[i] != Peds::CAIDO && pe.state[i] != Peds::NALOJA && !pe.pulo_(int(i)) && std::hypot(pe.x[i] - p.x, pe.z[i] - p.z) < 60.f;
      if (!conta) { pEra[i] = false; pAr[i] = pCarro[i] = 0; continue; }
      const Vector3 q{pe.x[i], pe.y[i], pe.z[i]}; const float alt = q.y - chao(g, ter, q.x, q.z);
      pAr[i] = std::fabs(alt) > 0.35f ? pAr[i] + dt : 0; if (pAr[i] > 0.6f) { std::snprintf(d, sizeof d, "%.1f m %s, estado %d", double(std::fabs(alt)), alt > 0 ? "acima" : "abaixo", int(pe.state[i])); anotar(GENTE_FLUTUA, q, m, double(dt), d); }
      const float mx = q.x - pax[i], mz = q.z - paz[i], a = std::hypot(mx, mz);
      if (pEra[i] && a > 0.005f && a < 20.f * dt) { bool livre = false; for (const float h : {0.6f, 0.9f, 1.3f}) livre |= Percepcao::livre(phys, {pax[i], q.y + h, paz[i]}, {q.x + mx * 0.5f, q.y + h, q.z + mz * 0.5f}); if (!livre) { std::snprintf(d, sizeof d, "estado %d", int(pe.state[i])); anotar(GENTE_PAREDE, q, m, 0, d); } }
      pax[i] = q.x; paz[i] = q.z; pEra[i] = true; bool dentro = false;
      for (std::size_t c = 0; c < NC && !dentro; ++c) if (tr.act[c] && std::fabs(tr.x[c] - q.x) + std::fabs(tr.z[c] - q.z) < 9.f && Caixa2D::folga(caixa(c), {q.x, q.z, 0, 1, 0.15f, 0.15f}) < -0.2f) dentro = true;
      pCarro[i] = dentro ? pCarro[i] + dt : 0; if (pCarro[i] > 0.4f) { std::snprintf(d, sizeof d, "estado %d", int(pe.state[i])); anotar(GENTE_NO_CARRO, q, m, double(dt), d); }
    }
    for (std::size_t i = 0; i < NC; ++i) {
      if (!tr.act[i] || tr.cena[i] || std::hypot(tr.x[i] - p.x, tr.z[i] - p.z) > 90.f) { cAr[i] = cParou[i] = cJunto[i] = cPar[i] = 0; continue; }
      if (!tr.parado[i] && !tr.cop[i] && tr.edge[i] >= 0 && std::size_t(tr.edge[i]) < g.edges.size()) { const float w = g.edges[std::size_t(tr.edge[i])].w; const int v = w >= 13 ? 0 : w >= 11.5f ? 1 : w >= 8 ? 2 : 3; viaT[v] += double(dt); viaV[v] += double(tr.speed[i] * dt); viaMax[v] = std::max(viaMax[v], tr.speed[i]); if (g.edges[std::size_t(tr.edge[i])].unica) { unicaT += double(dt); if (tr.dir[i] < 0) contraT += double(dt); } }
      const Vector3 q{tr.x[i], tr.y[i], tr.z[i]}; const float alt = q.y - Traffic::LIFT + tr.piso[i] - chao(g, ter, q.x, q.z); // a altura das rodas como são desenhadas
      cAr[i] = std::fabs(alt) > 0.35f ? cAr[i] + dt : 0; if (cAr[i] > 0.7f) { std::snprintf(d, sizeof d, "%.1f m %s, tipo %d", double(std::fabs(alt)), alt > 0 ? "acima" : "abaixo", int(tr.type[i])); anotar(TRANSITO_FLUTUA, q, m, double(dt), d); }
      const float s = std::sin(tr.yaw[i]), c = std::cos(tr.yaw[i]), l = carSpec(tr.type[i]).halfL * 0.85f; const bool par = !Percepcao::livre(phys, {q.x - s * l, chao(g, ter, q.x - s * l, q.z - c * l) + 1.0f, q.z - c * l}, {q.x + s * l, chao(g, ter, q.x + s * l, q.z + c * l) + 1.0f, q.z + c * l});
      cPar[i] = par ? cPar[i] + dt : 0; if (cPar[i] > 0.5f) { std::snprintf(d, sizeof d, "tipo %d, %s", int(tr.type[i]), tr.parado[i] ? "estacionado" : "andando"); anotar(TRANSITO_PAREDE, q, m, double(dt), d); }
      cParou[i] = tr.parado[i] || tr.vermelho[i] || tr.cop[i] || tr.speed[i] > 0.5f || tr.fis[i] == Traffic::AVARIADO ? 0 : cParou[i] + dt; if (cParou[i] > 25.f) anotar(TRANSITO_PARADO, q, m, double(dt), "mais de 25 s");
      bool junto = false; for (std::size_t k = i + 1; k < NC && !junto; ++k) junto = tr.act[k] && !tr.cena[k] && std::fabs(tr.x[k] - q.x) + std::fabs(tr.z[k] - q.z) < 14.f && Caixa2D::folga(caixa(i), caixa(k)) < -0.35f;
      cJunto[i] = junto ? cJunto[i] + dt : 0; if (cJunto[i] > 0.4f) anotar(TRANSITO_JUNTO, q, m, double(dt), "");
    }
  }
};
