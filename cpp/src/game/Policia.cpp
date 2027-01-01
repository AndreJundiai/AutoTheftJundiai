#include "game/Policia.hpp"
#include "game/Dificuldade.hpp"
#include "ai/Percepcao.hpp"
#include "ai/Peds.hpp"
#include "ai/RoadGraph.hpp"
#include "audio/Som.hpp"
#include "game/VidaRua.hpp"
#include "map/Terrain.hpp"
#include "raymath.h"
#include "render/Formas.hpp"
#include "render/Multidao.hpp"
#include "rlgl.h"
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float ALTURA_HELI = 34.f, OLHO = 1.55f;
constexpr const char *ORDENS[] = {"Parado aí! Polícia!", "Encosta! Mão na cabeça!", "Polícia! Não se mexe!"};
constexpr const char *ALTO[] = {"Para! Para agora!", "Ele tá correndo!", "Cerca ele!"};
}

void Policia::criar(const Multidao *md, const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo;
  if (md && md->pronto()) { mPolM = md->indice("tipo_policial_m"); mPolF = md->indice("tipo_policial_f"); mTat = md->indice("tipo_tatico"); }
  carro.fill(-1);
  MeshData c, h; const Color azul{44, 54, 74, 255}, vidro{24, 32, 42, 255}, cinza{150, 154, 160, 255}, escuro{30, 30, 34, 255};
  Formas::bola(c, {0, 0, 0.4f}, 1.0f, 1.05f, 2.0f, azul); Formas::bola(c, {0, 0.12f, 1.35f}, 0.86f, 0.80f, 1.15f, vidro); Formas::bola(c, {0, 0.25f, -3.2f}, 0.22f, 0.26f, 2.6f, azul);
  Formas::bola(c, {0, 0.85f, -5.5f}, 0.07f, 0.75f, 0.35f, azul); Formas::bola(c, {0, 1.15f, 0.1f}, 0.2f, 0.35f, 0.3f, cinza);
  for (const float e : {-1.f, 1.f}) { Formas::bola(c, {0.9f * e, -1.35f, 0.3f}, 0.06f, 0.06f, 1.9f, cinza); for (const float f : {-0.6f, 1.1f}) Formas::bola(c, {0.72f * e, -1.05f, f}, 0.04f, 0.36f, 0.04f, cinza); }
  Formas::bola(h, {0, 0, 0}, 4.6f, 0.03f, 0.16f, escuro); Formas::bola(h, {0, 0, 0}, 0.16f, 0.03f, 4.6f, escuro);
  corpoHeli = c.upload(); helices = h.upload(); ok = true;
}
void Policia::descarregar() { if (ok) { UnloadMesh(corpoHeli); UnloadMesh(helices); MemFree(mat.maps); mat = {}; } ok = false; } // o shader é o do mundo

bool Policia::livre(const Physics &p, Vector3 a, Vector3 b) const { return Percepcao::livre(p, a, b); }

/** Alguém da polícia enxerga o jogador agora? Viatura, policial a pé e helicóptero, cada um com o seu alcance e sem parede no meio. */
bool Policia::olhar(const Jogador &j, const Traffic &tr, const Physics &phys, const Terrain &ter) const {
  const Vector3 alvo{j.x, j.y + (j.aPe ? 1.4f : 1.1f), j.z};
  const float corte = disfarce ? ajuste.veDisfarce : 1e9f;
  for (int i = 0; i < Traffic::N; ++i) {
    const auto k = std::size_t(i); if (!tr.act[k] || !tr.cop[k] || tr.persegue[k] >= 0) continue;
    const float d = std::hypot(tr.x[k] - j.x, tr.z[k] - j.z); if (d > std::min(ajuste.veCarro, corte)) continue;
    if (estrelas == 0 && d > 14.f) { const float fx = std::sin(tr.yaw[k]), fz = std::cos(tr.yaw[k]); if (((j.x - tr.x[k]) * fx + (j.z - tr.z[k]) * fz) / d < 0.2f) continue; } // em ronda só olha para a frente
    if (livre(phys, {tr.x[k], ter.height(tr.x[k], tr.z[k]) + 1.6f, tr.z[k]}, alvo)) return true;
  }
  for (std::size_t k = 0; k < std::size_t(N); ++k) if (act[k] && acao[k] != CAIDO && std::hypot(x[k] - j.x, z[k] - j.z) < std::min(ajuste.vePe, corte) && livre(phys, {x[k], y[k] + OLHO, z[k]}, alvo)) return true;
  return heli && !j.dentro && Vector3Distance(posHeli, alvo) < std::min(ajuste.veHeli, disfarce ? 0.f : 1e9f) && livre(phys, Vector3Add(posHeli, {0, -2.f, 0}), alvo);
}

/** Crime recente ainda sem estrela: vale se a polícia viu; senão, uma testemunha perto precisa conseguir ligar. */
void Policia::crime(float dt, Wanted &w, const Jogador &j, Peds &pe, VidaRua &rua) {
  if (w.pendente <= 0) { testemunha = -1; tPend = 0; return; }
  if (visto || w.flagrante) { w.level = std::min(5, w.level + w.pendente); w.pendente = 0; w.flagrante = false; testemunha = -1; w.ux = j.x; w.uz = j.z; if (estado == PATRULHA) estado = PERSEGUIR; return; }
  if (testemunha >= 0) {
    const auto k = std::size_t(testemunha);
    if (!pe.act[k] || pe.state[k] == Peds::CAIDO || pe.morto[k]) { testemunha = -1; if (++tentativas > 1) w.pendente = 0; return; } // não conseguiu: talvez outra pessoa
    if (pe.state[k] == Peds::FUGINDO) { fugindo = true; return; } // correndo não dá para ligar: só depois que se sentir a salvo
    if (fugindo) { fugindo = false; pe.parar(testemunha, Multidao::LIGACAO, tLiga + 1.f, pe.yaw[k]); }
    if ((tLiga -= dt) > 0) return;
    ++denuncias; w.level = std::min(5, w.level + w.pendente); w.pendente = 0; w.ux = crimeX; w.uz = crimeZ; testemunha = -1;
    if (estado == PATRULHA || estado == PROCURAR) { estado = INVESTIGAR; busca = ajuste.busca[w.level] * Dificuldade::atual().busca + ajuste.chegar; }
    return;
  }
  if (tPend == 0) { crimeX = j.x; crimeZ = j.z; }
  const float antes = tPend; tPend += dt;
  if (percepcao && antes < 0.15f && tPend >= 0.15f && percepcao->desdeCrime() > 1.f) percepcao->emitir(Est::AGRESSAO, {crimeX, j.y, crimeZ}, -1, true); // crime de missão ou de batida, sem estímulo próprio
  if (tPend < ajuste.notar) return; // quem viu ainda está entendendo o que houve
  float bd = 1e9f;
  for (int i = 0; i < Peds::N; ++i) { // só quem VIU: de preferência quem já pegou o telefone, depois o mais perto
    const auto k = std::size_t(i); if (!pe.act[k] || pe.state[k] == Peds::CAIDO || pe.state[k] == Peds::BRIGANDO || pe.state[k] == Peds::NALOJA || pe.socorrido[k] || pe.vida[k] < 100.f || (percepcao && !percepcao->viuCrime(i))) continue;
    const float d = std::hypot(pe.x[k] - crimeX, pe.z[k] - crimeZ), nota = d - (pe.state[k] == Peds::PARADO && pe.gesto[k] == Multidao::LIGACAO ? 1000.f : 0.f);
    if (d < ajuste.testemunhaAte && d > 1.5f && nota < bd) { bd = nota; testemunha = i; }
  }
  if (testemunha < 0) { w.pendente = 0; tentativas = 0; tPend = 0; return; } // ninguém viu
  tLiga = ajuste.ligacao; const auto k = std::size_t(testemunha);
  if (!pe.guiado[k] && !pe.ocupado(testemunha) && pe.state[k] != Peds::FUGINDO) pe.parar(testemunha, Multidao::LIGACAO, ajuste.ligacao + 1.f, std::atan2(j.x - pe.x[k], j.z - pe.z[k]));
  rua.denunciar(testemunha, pe);
}

void Policia::sair(int k, Traffic &tr) {
  const auto q = std::size_t(k); act[q] = false; const int c = carro[q]; carro[q] = -1; if (c < 0) return;
  for (std::size_t i = 0; i < std::size_t(N); ++i) if (act[i] && carro[i] == c) return; // o parceiro ainda está fora
  if (tr.act[std::size_t(c)] && tr.cop[std::size_t(c)] && c != bloq[0] && c != bloq[1]) tr.parado[std::size_t(c)] = tr.freando[std::size_t(c)] = false;
}

/** Viatura que chegou: os policiais descem (um por porta). */
void Policia::descer(const Wanted &w, const Jogador &j, Traffic &tr, const Terrain &ter) {
  if (aPe() >= ajuste.policiais[w.level]) return;
  for (int i = 0; i < Traffic::N; ++i) {
    const auto c = std::size_t(i); if (!tr.act[c] || !tr.cop[c] || tr.persegue[c] >= 0 || tr.speed[c] > 1.6f || tr.fis[c] != Traffic::NA_FAIXA) continue;
    if (std::hypot(tr.x[c] - w.ux, tr.z[c] - w.uz) > (i == bloq[0] || i == bloq[1] ? 60.f : tr.chegou[c] ? 170.f : 20.f) || (!j.aPe && j.vel > 3.f && i != bloq[0] && i != bloq[1])) continue;
    int fora = 0, vaga = -1; for (int k = 0; k < N; ++k) { fora += act[std::size_t(k)] && carro[std::size_t(k)] == i; if (!act[std::size_t(k)]) vaga = k; }
    if (vaga < 0 || fora >= (w.level >= 2 ? 2 : 1)) continue;
    const auto k = std::size_t(vaga); const float s = fora ? 1.35f : -1.35f, fx = std::sin(tr.yaw[c]), fz = std::cos(tr.yaw[c]);
    act[k] = true; carro[k] = i; x[k] = tr.x[c] - fz * s + fx * 0.4f; z[k] = tr.z[c] + fx * s + fz * 0.4f; y[k] = ter.height(x[k], z[k]) + 0.15f; yaw[k] = tr.yaw[c]; acao[k] = INDO; t[k] = 0; vel[k] = desvio[k] = semAvanco[k] = 0; melhorD[k] = 1e9f; proxTiro[k] = 1.2f + frand();
    modelo[k] = w.level >= 5 && mTat >= 0 ? mTat : (vaga + i) % 3 == 0 && mPolF >= 0 ? mPolF : mPolM; alvoX[k] = w.ux; alvoZ[k] = w.uz;
    tr.parado[c] = tr.freando[c] = true; tr.speed[c] = 0;
    return;
  }
}

/** Anda até (ax,az) contornando parede, poste e carro: testa o rumo e, se bater, abre o ângulo aos poucos para o mesmo lado. true = chegou. */
bool Policia::andar(int k, float ax, float az, float v, float dt, const Physics &phys, const RoadGraph &g, const Terrain &ter, const Traffic &tr) {
  const auto q = std::size_t(k); const float dx = ax - x[q], dz = az - z[q], d = std::hypot(dx, dz);
  if (d < 0.35f) { vel[q] += (0 - vel[q]) * std::min(1.f, dt * 8.f); return true; }
  if (d < melhorD[q] - 0.5f || d > melhorD[q] + 6.f) { melhorD[q] = d; semAvanco[q] = 0; } else semAvanco[q] += dt; // ia e voltava entre carros parados: depois de 3 s passa espremido, depois de 8 s passa por cima do capô
  const float margem = semAvanco[q] > 3.f ? 0.02f : 0.35f; const bool porCima = semAvanco[q] > 8.f;
  const float base = std::atan2(dx, dz), olha = std::min(d, 1.7f); float r = base; bool achou = false;
  const auto passa = [&](float a) {
    const Vector3 o{x[q], y[q] + 0.75f, z[q]}, f{x[q] + std::sin(a) * olha, y[q] + 0.75f, z[q] + std::cos(a) * olha};
    if (!livre(phys, o, f)) return false;
    if (!porCima) for (int c = 0; c < Traffic::N; ++c) { const auto i = std::size_t(c); if (!tr.act[i] || std::fabs(tr.x[i] - x[q]) + std::fabs(tr.z[i] - z[q]) > 11.f) continue;
      const CarSpec &s = carSpec(tr.type[i]); const float sx = std::sin(tr.yaw[i]), sz = std::cos(tr.yaw[i]), ux = f.x - tr.x[i], uz = f.z - tr.z[i]; if (std::fabs(ux * sx + uz * sz) < s.halfL + margem && std::fabs(ux * sz - uz * sx) < s.halfW + margem) return false; }
    return true;
  };
  const float lado = desvio[q] != 0 ? (desvio[q] > 0 ? 1.f : -1.f) : (k & 1 ? 1.f : -1.f);
  for (int i = 0; i < 9 && !achou; ++i) { const float a = base + (i == 0 ? 0.f : float((i + 1) / 2) * 0.55f * (i & 1 ? lado : -lado)); if (passa(a)) { r = a; achou = true; desvio[q] = i == 0 ? desvio[q] * 0.96f : a - base; } }
  if (std::fabs(desvio[q]) < 0.05f) desvio[q] = 0;
  const float quer = achou ? v : 0.f; vel[q] += (quer - vel[q]) * std::min(1.f, dt * 6.f);
  yaw[q] += std::remainder(r - yaw[q], 2 * PI) * std::min(1.f, dt * 9.f);
  float px = x[q] + std::sin(r) * std::min(vel[q] * dt, d), pz = z[q] + std::cos(r) * std::min(vel[q] * dt, d);
  for (std::size_t i = 0; i < std::size_t(N); ++i) if (i != q && act[i]) { const float ox = px - x[i], oz = pz - z[i], o = std::hypot(ox, oz); if (o < 0.8f && o > 1e-3f) { px += ox / o * (0.8f - o) * 0.5f; pz += oz / o * (0.8f - o) * 0.5f; } }
  x[q] = px; z[q] = pz; passo[q] += vel[q] * dt;
  const float chao = ter.height(px, pz) + g.elevacaoRodas(ter, px, pz); y[q] = std::fabs(chao - y[q]) > 2.f ? chao : y[q] + (chao - y[q]) * std::min(1.f, dt * 10.f);
  return false;
}

bool Policia::genteNaLinha(int k, const Jogador &j, const Peds &pe) const {
  const auto q = std::size_t(k); const float dx = j.x - x[q], dz = j.z - z[q], d = std::hypot(dx, dz) + 1e-3f, ux = dx / d, uz = dz / d;
  const auto na = [&](float px, float pz) { const float a = (px - x[q]) * ux + (pz - z[q]) * uz; return a > 0.3f && a < d - 0.3f && std::fabs((px - x[q]) * uz - (pz - z[q]) * ux) < 0.45f + a * 0.02f; };
  for (std::size_t i = 0; i < std::size_t(N); ++i) if (i != q && act[i] && acao[i] != CAIDO && na(x[i], z[i])) return true;
  for (std::size_t i = 0; i < std::size_t(Peds::N); ++i) if (pe.act[i] && pe.state[i] != Peds::CAIDO && pe.state[i] != Peds::NALOJA && na(pe.x[i], pe.z[i])) return true;
  return false;
}

void Policia::atirar(int k, const Jogador &j) {
  const auto q = std::size_t(k); const float d = std::hypot(j.x - x[q], j.z - z[q]), chance = std::clamp(ajuste.acerta - d * ajuste.erraPorM - j.vel * ajuste.erraPorVel - (j.aPe ? 0.f : ajuste.erraCarro), ajuste.acertaMin, ajuste.acertaMax);
  const bool acerta = frand() < chance; const float e = acerta ? 0.f : ajuste.erroMin + ajuste.erroVar * frand();
  tiro[iTiro] = {{x[q] + std::sin(yaw[q]) * 0.6f, y[q] + 1.38f, z[q] + std::cos(yaw[q]) * 0.6f}, {j.x + (frand() - 0.5f) * 2 * e, j.y + 1.1f + (frand() - 0.3f) * e, j.z + (frand() - 0.5f) * 2 * e}, 0.09f}; iTiro = (iTiro + 1) % MAX_TIRO;
  if (percepcao) percepcao->emitir(Est::TIRO, {x[q], y[q], z[q]}); ++tiros; tirosComGente += gente && genteNaLinha(k, j, *gente); Som::tiro(std::clamp(1.f - d / 90.f, 0.2f, 1.f)); proxTiro[q] = ajuste.tiroCada * (0.8f + 0.7f * frand());
  if (acerta) dano += ajuste.danoTiro * (j.aPe ? 1.f : 0.5f);
}

void Policia::policial(int k, float dt, Wanted &w, const Jogador &j, Traffic &tr, const Physics &phys, const RoadGraph &g, const Terrain &ter, VidaRua &rua, EventBus<> &bus) {
  const auto q = std::size_t(k); const float dx = j.x - x[q], dz = j.z - z[q], d = std::hypot(dx, dz), rumo = std::atan2(dx, dz); t[q] += dt; proxTiro[q] -= dt; (void)bus;
  const auto encara = [&] { yaw[q] += std::remainder(rumo - yaw[q], 2 * PI) * std::min(1.f, dt * 8.f); vel[q] = 0; };
  const auto ordena = [&](const char *f) { rua.baloes.falar(3100 + k, f, x[q], y[q], z[q], 2.4f); };
  if (acao[q] == CAIDO) { if (t[q] > 4.6f) { acao[q] = INDO; t[q] = 0; } return; }
  const int c = carro[q]; const bool temCarro = c >= 0 && tr.act[std::size_t(c)] && tr.cop[std::size_t(c)];
  if (!temCarro) carro[q] = -1;
  const bool atras = (x[q] - j.x) * j.camF.x + (z[q] - j.z) * j.camF.z < 0;
  if (w.level == 0 || (d > 60.f && !visto) || (!j.aPe && j.vel > 6.f && d > 18.f)) { if (acao[q] != VOLTA) t[q] = 0; acao[q] = VOLTA; } else if (acao[q] == VOLTA) acao[q] = INDO;
  if (acao[q] == VOLTA) { // volta para a viatura e vai embora com ela
    if (!temCarro) { if (d > 70.f || (d > 25.f && atras)) sair(k, tr); else andar(k, x[q] - dx, z[q] - dz, 1.6f, dt, phys, g, ter, tr); return; }
    const auto cc = std::size_t(c); if (std::hypot(tr.x[cc] - x[q], tr.z[cc] - z[q]) < 2.6f || (t[q] > 60.f && atras && d > 14.f)) { sair(k, tr); return; }
    andar(k, tr.x[cc] - std::cos(tr.yaw[cc]) * 1.5f, tr.z[cc] + std::sin(tr.yaw[cc]) * 1.5f, w.level ? 5.f : 1.7f, dt, phys, g, ter, tr); return;
  }
  if (!visto && !rendendo) { // procura em volta da última posição vista
    if (acao[q] != INDO) { acao[q] = INDO; alvoX[q] = w.ux; alvoZ[q] = w.uz; }
    if (andar(k, alvoX[q], alvoZ[q], w.level == 1 ? 2.f : 3.f, dt, phys, g, ter, tr) || t[q] > 9.f) { t[q] = 0; const float a = frand() * 2 * PI, r = 6.f + frand() * 20.f; alvoX[q] = w.ux + std::sin(a) * r; alvoZ[q] = w.uz + std::cos(a) * r; }
    return;
  }
  if (rendendo || (w.level == 1 && !hostil)) { // aborda: manda parar, chega perto devagar
    if (rendendo && d < 1.65f) { acao[q] = ALGEMA; encara(); tAlgema += dt; return; }
    if (d > (rendendo ? 1.2f : 3.2f)) { andar(k, j.x - dx / d, j.z - dz / d, d > 9.f || rendendo ? ajuste.vCorre[2] * 0.8f : 1.8f, dt, phys, g, ter, tr); acao[q] = INDO; } else { encara(); acao[q] = ORDEM; }
    if (d < 14.f) { if (tOrdem == 0) { ordena(ORDENS[int(frand() * 2.99f)]); ++abordagens; } tOrdem = std::max(tOrdem, 0.01f); if (d < 7.f && acao[q] != ORDEM) { acao[q] = ORDEM; } }
    return;
  }
  // 2 estrelas ou mais: corre e agarra; com motivo (reagiu, ou 4 estrelas), atira de trás da viatura
  const bool fogo = (w.level >= 4 || (w.level >= 3 && hostil > 0)) && d < ajuste.tiroAte && d > 2.6f;
  if (fogo) {
    if (temCarro && std::hypot(tr.x[std::size_t(c)] - x[q], tr.z[std::size_t(c)] - z[q]) < 9.f) { // cobertura: o lado da viatura oposto ao jogador
      const auto cc = std::size_t(c); const float cx = tr.x[cc] - j.x, cz = tr.z[cc] - j.z, cd = std::hypot(cx, cz) + 1e-3f, s = k & 1 ? 0.9f : -0.9f, ax = tr.x[cc] + cx / cd * 1.9f + cz / cd * s, az = tr.z[cc] + cz / cd * 1.9f - cx / cd * s;
      if (cd > 6.f && std::hypot(ax - x[q], az - z[q]) > 0.7f && t[q] < 6.f) { acao[q] = COBERTURA; andar(k, ax, az, 4.5f, dt, phys, g, ter, tr); return; }
    }
    if (abre[q] > 0) { // tem gente na linha de tiro: segura o fogo e abre para o lado até ter ângulo
      abre[q] -= dt; acao[q] = COBERTURA; andar(k, x[q] + dz / d * abreLado[q] * 3.f, z[q] - dx / d * abreLado[q] * 3.f, 2.6f, dt, phys, g, ter, tr); return;
    }
    encara(); if (acao[q] != ATIRA && acao[q] != COBERTURA) t[q] = 0;
    acao[q] = proxTiro[q] < 0.5f || proxTiro[q] > ajuste.tiroCada * 0.75f ? ATIRA : COBERTURA;
    if (proxTiro[q] <= 0) { int juntos = 0; for (std::size_t i = 0; i < std::size_t(N); ++i) juntos += act[i] && i < q && acao[i] == ATIRA && proxTiro[i] < 0.5f; if (juntos < 2 && livre(phys, {x[q], y[q] + 1.4f, z[q]}, {j.x, j.y + 1.2f, j.z})) {
      if (gente && genteNaLinha(k, j, *gente)) { ++segurou; abre[q] = 0.8f; abreLado[q] = abreLado[q] == 0 ? (k & 1 ? 1.f : -1.f) : segurou % 3 ? abreLado[q] : -abreLado[q]; proxTiro[q] = 0.3f; } else atirar(k, j);
    } else proxTiro[q] = 0.4f; }
    if (d > 16.f && t[q] > 5.f + float(k)) { if (t[q] > 6.6f + float(k)) t[q] = 0; andar(k, j.x, j.z, ajuste.vCorre[w.level] * 0.8f, dt, phys, g, ter, tr); } // avança por 1,6 s e volta a mirar
    return;
  }
  acao[q] = INDO; if (t[q] > 7.f && d < 25.f) { t[q] = 0; ordena(ALTO[int(frand() * 2.99f)]); }
  if (d < 1.6f) { encara(); if (j.aPe && j.vel < 2.4f) { acao[q] = ALGEMA; tAlgema += dt; } return; }
  andar(k, j.x, j.z, ajuste.vCorre[w.level], dt, phys, g, ter, tr);
}

/** Bloqueio: duas viaturas atravessadas na rua, longe à frente (nunca a menos de 90 m nem à vista), enquanto o jogador foge de carro. */
void Policia::bloquear(float dt, const Wanted &w, const Jogador &j, Traffic &tr, Physics &phys, RoadGraph &g, const Terrain &ter) {
  for (int &b : bloq) if (b >= 0 && (!tr.act[std::size_t(b)] || w.level < 3 || std::hypot(tr.x[std::size_t(b)] - j.x, tr.z[std::size_t(b)] - j.z) > 190.f)) { if (tr.act[std::size_t(b)]) tr.liberar(phys, b); b = -1; }
  if (w.level < 3 || j.aPe || j.vel < 6.f || !visto || (bloqT -= dt) > 0 || bloq[0] >= 0 || bloq[1] >= 0) return;
  bloqT = 6.f;
  for (const float r : {120.f, 145.f, 100.f}) {
    const float a = j.rumo + (frand() - 0.5f) * 0.5f, bx = j.x + std::sin(a) * r, bz = j.z + std::cos(a) * r; float tt; const int e = g.nearestEdge(bx, bz, tt, 30.f);
    if (e < 0 || g.edges[std::size_t(e)].w < 6.f) continue;
    const RoadGraph::Edge &E = g.edges[std::size_t(e)]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b]; const float u = tt / E.len, qx = A.x + (B.x - A.x) * u, qz = A.z + (B.z - A.z) * u, d = std::hypot(qx - j.x, qz - j.z);
    if (d < 90.f || (d < 130.f && !tr.escondido(phys, ter, j.cam.x, j.cam.z, qx, qz))) continue;
    for (int k = 0; k < MAX_BLOQ; ++k) bloq[std::size_t(k)] = tr.spawnParado(phys, g, ter, qx, qz, true, PI * 0.42f, k ? 2.3f : -2.3f, k ? 1.2f : -1.2f);
    if (bloq[0] >= 0 || bloq[1] >= 0) { ++bloqueios; bloqT = 28.f; }
    return;
  }
}

void Policia::voar(float dt, const Wanted &w, const Jogador &j, const Terrain &ter) {
  if (w.level >= 4 && !heli) { heli = true; const float a = std::atan2(-j.camF.x, -j.camF.z); posHeli = {j.x + std::sin(a) * 190.f, ter.height(j.x, j.z) + 60.f, j.z + std::cos(a) * 190.f}; heliA = a; }
  if (!heli) return;
  giro += dt * 26.f; heliA += dt * 0.32f; const bool vai = w.level < 4; // acabou: vai embora pelo alto
  const float ax = vai ? posHeli.x + std::sin(heliA) * 60.f : w.ux + std::sin(heliA) * 24.f, az = vai ? posHeli.z + std::cos(heliA) * 60.f : w.uz + std::cos(heliA) * 24.f, ay = ter.height(posHeli.x, posHeli.z) + (vai ? 90.f : ALTURA_HELI);
  if (vai) heliA -= dt * 0.32f;
  const float dx = ax - posHeli.x, dz = az - posHeli.z, d = std::hypot(dx, dz), v = std::min(26.f, d * 0.8f); if (d > 0.1f) { posHeli.x += dx / d * v * dt; posHeli.z += dz / d * v * dt; }
  posHeli.y += std::clamp(ay - posHeli.y, -6.f * dt, 7.f * dt);
  if (vai && std::hypot(posHeli.x - j.x, posHeli.z - j.z) > 260.f) heli = false;
}

void Policia::update(float dt, Wanted &w, const Jogador &j, Traffic &tr, Peds &pe, Physics &phys, RoadGraph &g, const Terrain &ter, VidaRua &rua, EventBus<> &bus) {
  if (g.empty()) return;
  gente = &pe;
  hostil = std::max(0.f, hostil - dt); for (Tiro &s : tiro) s.t -= dt;
  if (w.level > 0 && estado == PATRULHA) { estado = INVESTIGAR; tVisto = 0; busca = ajuste.busca[w.level] * Dificuldade::atual().busca + ajuste.chegar; w.ux = j.x; w.uz = j.z; } // estrela dada por missão
  if ((tOlha -= dt) <= 0) { tOlha = 0.2f; const bool antes = visto; visto = olhar(j, tr, phys, ter); if (visto && !antes && w.level > 0) Som::apito(); if (visto && std::hypot(w.ux - j.x, w.uz - j.z) < 40.f) disfarce = disfarce && !visto; }
  estrelas = w.level; crime(dt, w, j, pe, rua); estrelas = w.level;
  tr.viaturas = std::max(1, ajuste.viaturas[w.level]); if (w.level == 0) tr.viaturas = ajuste.viaturas[0]; tr.polVisto = visto;
  if (tCham > 0) { // chamado do jogador; presa no trânsito a uma quadra, a viatura atende dali mesmo
    tCham = w.level > 0 ? 0.f : tCham - dt;
    if (tCham <= 0 && w.level == 0 && !atendeu && tProrroga > 0) for (std::size_t i = 0; i < std::size_t(Traffic::N); ++i) if (tr.act[i] && tr.cop[i] && !tr.parado[i]) { tCham = dt; tProrroga -= dt; break; } // presa na fila, ela não esquece de quem chamou
    if (!atendeu) for (std::size_t i = 0; i < std::size_t(Traffic::N); ++i) if (tr.act[i] && tr.cop[i] && std::hypot(tr.x[i] - w.ux, tr.z[i] - w.uz) < (tr.travado[i] > 5.f ? 75.f : 32.f) && tr.speed[i] < 3.f) { atendeu = true; tCham = 12.f; Som::apito(); break; }
  }
  tr.chamada = tCham > 0; tr.alerta = w.level > 0 || tr.chamada;
  if (w.level > 0) {
    if (visto) { w.ux = j.x; w.uz = j.z; tVisto = 0; carroVisto = j.carro; busca = ajuste.busca[w.level] * Dificuldade::atual().busca; estado = w.level >= 3 ? CERCAR : PERSEGUIR; disfarce = false; }
    else {
      tVisto += dt; if (!j.aPe && j.carro != carroVisto && estado == PROCURAR && !disfarce) disfarce = true; // trocou de carro sem ninguém ver
      if (tVisto > 1.5f && estado != INVESTIGAR) estado = PROCURAR;
      const bool fora = std::hypot(j.x - w.ux, j.z - w.uz) > raio();
      busca -= dt * (fora ? ajuste.foraDoCirculo : 1.f) * (disfarce ? ajuste.comDisfarce : 1.f);
      if (busca <= 0) { fim = DESISTIU; w = Wanted{}; estado = PATRULHA; disfarce = false; }
    }
  } else { estado = PATRULHA; tOrdem = tAlgema = 0; rendendo = false; }
  tr.polX = w.ux; tr.polZ = w.uz;
  tDesce -= dt; if (w.level > 0 && tDesce <= 0) { tDesce = 0.5f; descer(w, j, tr, ter); }
  const float algemaAntes = tAlgema;
  for (int k = 0; k < N; ++k) if (act[std::size_t(k)]) policial(k, dt, w, j, tr, phys, g, ter, rua, bus);
  if (tAlgema == algemaAntes) tAlgema = std::max(0.f, tAlgema - dt * 2.f);
  bloquear(dt, w, j, tr, phys, g, ter); voar(dt, w, j, ter);
  if (w.level == 0) return;
  // ---- fim da perseguição ----
  const float dv = tr.nearestPolice(j.x, j.z); valor = ajuste.multa[w.level];
  if (rendendo && (j.vel > 1.2f || tVisto > 6.f)) { rendendo = false; }
  if (w.level == 1 && !hostil && tOrdem > 0 && !rendendo) { // obedeceu à ordem: advertência e multa; correu: agora é fuga
    float dp = 1e9f; for (std::size_t k = 0; k < std::size_t(N); ++k) if (act[k]) dp = std::min(dp, std::hypot(x[k] - j.x, z[k] - j.z));
    if (j.vel < 0.8f && dp < 6.f) { fugaOrdem = 0; if ((tOrdem += dt) > 3.2f) { fim = ADVERTIDO; w = Wanted{}; estado = PATRULHA; tOrdem = 0; return; } }
    else if (j.vel > 3.f && (fugaOrdem += dt) > 2.5f) { fugaOrdem = 0; tOrdem = 0; w.level = 2; }
  }
  tParado = !j.aPe && dv < 8.f && j.vel < 2.f && visto ? tParado + dt : std::max(0.f, tParado - dt); w.cercado = std::max(tParado, tAlgema * 2.5f);
  if (tAlgema > (rendendo ? 1.6f : 1.1f) || tParado > 3.f) {
    const bool r = rendendo; fim = r ? RENDEU : PRESO; if (r) valor = int(float(valor) * ajuste.descontoRendicao); tParado = tAlgema = 0;
  }
}

bool Policia::podeRender(const Wanted &w, const Jogador &j) const {
  if (w.level < 1 || !j.aPe || !visto || rendendo || j.dentro) return false;
  for (std::size_t k = 0; k < std::size_t(N); ++k) if (act[k] && acao[k] != CAIDO && std::hypot(x[k] - j.x, z[k] - j.z) < 14.f) return true;
  return false;
}

bool Policia::golpear(float px, float pz, float rumo, int golpe, Wanted &w, EventBus<> &bus) {
  int b = -1; float bd = golpe == 3 ? 1.65f : 1.4f;
  for (int k = 0; k < N; ++k) { const auto q = std::size_t(k); if (!act[q] || acao[q] == CAIDO) continue; const float dx = x[q] - px, dz = z[q] - pz, d = std::hypot(dx, dz); if (d < bd && dx * std::sin(rumo) + dz * std::cos(rumo) > 0.5f * d) { bd = d; b = k; } }
  if (b < 0) return false;
  const auto q = std::size_t(b); hostil = 25.f; tAlgema = 0; rendendo = false; ++res; w.add(1); w.flagrante = true;
  if (golpe >= 3 || frand() < 0.35f) { acao[q] = CAIDO; t[q] = 0; vel[q] = 0; yaw[q] = rumo + PI; x[q] += std::sin(rumo) * 0.5f; z[q] += std::cos(rumo) * 0.5f; }
  bus.push({Ev::Golpe, float(golpe), -1.f}); return true;
}

void Policia::abalar(Vector3 c, float raio, bool jogador, Wanted &w) {
  for (std::size_t q = 0; q < std::size_t(N); ++q) if (act[q] && acao[q] != CAIDO) {
    const float dx = x[q] - c.x, dz = z[q] - c.z, d = std::hypot(dx, dz); if (d > 45.f) continue;
    if (jogador) { w.flagrante = true; hostil = 25.f; }
    if (d < raio * 0.75f) { acao[q] = CAIDO; t[q] = 0; vel[q] = 0; yaw[q] = std::atan2(-dx, -dz); }
  }
}

void Policia::encerrar(Wanted &w, Traffic &tr, Physics &phys) {
  for (int k = 0; k < N; ++k) if (act[std::size_t(k)]) sair(k, tr);
  for (int &b : bloq) { if (b >= 0 && tr.act[std::size_t(b)]) tr.liberar(phys, b); b = -1; }
  w = Wanted{}; estado = PATRULHA; visto = heli = disfarce = rendendo = false; tOrdem = tAlgema = tParado = hostil = 0; testemunha = -1; tr.alerta = false; estrelas = 0;
}

const char *Policia::aviso() const {
  static char b[80];
  if (testemunha >= 0) return "Uma testemunha está ligando para a polícia";
  if (estrelas == 0) return nullptr;
  if (rendendo) return "Você se rendeu. Fique parado";
  if (estado == INVESTIGAR) return "A polícia está indo ao local do crime";
  if (estado == PROCURAR) { std::snprintf(b, sizeof b, disfarce ? "Disfarçado: a polícia desiste em %d s" : "Fora de vista: a polícia desiste em %d s", std::max(1, int(busca + 0.9f))); return b; }
  if (estrelas == 1) return tOrdem > 0 ? "Pare e espere o policial" : "A polícia quer falar com você";
  return nullptr;
}

float Policia::helice(float px, float pz) const { return heli ? std::clamp(1.f - std::hypot(posHeli.x - px, posHeli.z - pz) / 230.f, 0.f, 1.f) : 0.f; }

void Policia::draw(Multidao &md) const {
  if (!ok) return;
  if (md.pronto() && aPe() > 0) {
    static Vector3 mao[N]; bool arma[N]{};
    md.comecar();
    for (int k = 0; k < N; ++k) {
      const auto q = std::size_t(k); if (!act[q]) continue;
      const int m = modelo[q] >= 0 ? modelo[q] : md.tipo(k * 5 + 3, 0), id = Multidao::ID_LIVRE + 44 + k; const Acao a = acao[q]; float f = 0; Multidao::Clipe c = Multidao::PARADO;
      if (a == CAIDO) { c = Multidao::LEVANTAR; f = std::clamp((t[q] - 2.8f) / Multidao::duracao(Multidao::LEVANTAR), 0.f, 1.f); }
      else if (vel[q] > 3.f) { c = Multidao::CORRER; f = passo[q] / md.passada(m, c); }
      else if (vel[q] > 0.3f) { c = Multidao::ANDAR; f = passo[q] / md.passada(m, c); }
      else if (a == ATIRA || a == ORDEM) { c = Multidao::APONTAR; f = 0.5f; arma[k] = a == ATIRA; }
      else if (a == COBERTURA) { c = Multidao::AGACHAR; f = 0.6f; arma[k] = true; }
      else if (a == ALGEMA) { md.pega = Multidao::EMPURRA; }
      md.desenhar(m, c, f, x[q], y[q], z[q], yaw[q], id); mao[k] = md.mao(true);
    }
    md.fim();
    bool alguma = false; for (int k = 0; k < N; ++k) if (arma[k]) { alguma = true; const auto q = std::size_t(k); rlPushMatrix(); rlTranslatef(mao[k].x, mao[k].y + 0.03f, mao[k].z); rlRotatef(yaw[q] * RAD2DEG, 0, 1, 0); DrawCube({0, 0.03f, 0.08f}, 0.03f, 0.045f, 0.19f, Color{26, 26, 30, 255}); rlPopMatrix(); }
    if (alguma) rlDrawRenderBatchActive();
  }
  for (const Tiro &s : tiro) if (s.t > 0) { DrawLine3D(s.a, s.b, Color{255, 226, 150, (unsigned char)(220.f * s.t / 0.09f)}); if (s.t > 0.05f) DrawSphereEx(s.a, 0.07f, 4, 5, Color{255, 220, 120, 230}); }
}

void Policia::drawHeli() const {
  if (!ok || !heli) return;
  const float a = heliA + PI * 0.5f; const Matrix m = MatrixMultiply(MatrixMultiply(MatrixRotateX(0.08f), MatrixRotateY(a)), MatrixTranslate(posHeli.x, posHeli.y, posHeli.z));
  DrawMesh(corpoHeli, mat, m); DrawMesh(helices, mat, MatrixMultiply(MatrixMultiply(MatrixRotateY(giro), MatrixTranslate(0, 1.55f, 0.1f)), m));
  DrawMesh(helices, mat, MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(0.17f, 0.17f, 0.17f), MatrixRotateX(giro * 1.3f)), MatrixTranslate(0.25f, 0.95f, -5.5f)), m));
}
