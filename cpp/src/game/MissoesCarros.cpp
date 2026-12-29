// MISSÕES COM OUTROS CARROS: corrida, perseguir, seguir, escoltar e despistar. Só regras: quem põe os carros na rua é game/Frota.
#include "game/CarModels.hpp"
#include "game/Guia.hpp"
#include "game/Missions.hpp"
#include "game/PlacesIndex.hpp"
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
constexpr float TENTA = 1.5f;       // s entre tentativas de pôr um carro na rua (a malha pode estar chegando)
// perseguir
constexpr float SEGURA_M = 7.f, SEGURA_S = 2.5f, PERDEU_M = 420.f;
// corrida: o rival longe do jogador anda só no mapa e volta a ser um carro quando os dois se aproximam
constexpr float FREIA_M = 240.f;    // com `freia`: a esta distância da chegada o rival para
constexpr float V_RIVAL = 15.f, NA_RETA = 0.72f, VIRA_CARRO = 150.f, VIRA_CONTA = 230.f, PASSOU = 45.f; // m/s · ruas não são retas · m
constexpr float ELASTICO = 700.f, V_MIN = 0.72f, V_MAX = 1.18f;  // m de vantagem que mudam 100% da velocidade · limites
// escoltar
constexpr float V_CAMINHAO = 10.5f, V_AGRESSOR = 15.5f, BATE_M = 12.5f, GASTA = 5.f, FECHA_M = 8.5f, FECHA_S = 1.4f, SOLTO_M = 220.f, SOLTO_S = 8.f, ONDA_S = 9.f, PERDIDO_M = 170.f;
// despistar
constexpr float COLADO_M = 9.f, COLADO_GASTA = 7.f, LIVRE_S = 4.f, FUGA_MIN = 12.f;
constexpr int PRETO = 4;            // cor dos carros da Prado Cargas (Traffic, CORES)
}

Missions::Carro Missions::situacao(int k, const MissionCtx &c, float dt) {
  const auto q = std::size_t(k);
  if (c.carroOk[q]) { visto[q] = true; cX[q] = c.carroX[q]; cZ[q] = c.carroZ[q]; return Carro::VIVO; }
  if (visto[q]) return Carro::SUMIU;
  if ((pedT[q] -= dt) > 0) return Carro::ESPERA;
  pedT[q] = TENTA;
  return Carro::PEDIR;
}

/** Perseguir (encostar e segurar) e seguir (nem perto nem longe demais): um carro só, na vaga 0. */
void Missions::atualizarFuga(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus, const char *tempo) {
  const bool seguir = cur.tipo == SEGUIR;
  const char *nome = !cur.nome.empty() ? cur.nome.c_str() : seguir ? "o carro" : "o esportivo";
  float x, z;
  if (!destino(x, z)) { std::snprintf(objBuf, sizeof objBuf, "Localizando o destino..."); t -= dt; return; }
  const Carro s = situacao(0, c, dt);
  if (s == Carro::PEDIR) // aparece na rua, 60 m à frente, e vai para o destino
    cmd.novo[0] = {PapelCarro::ALVO, cur.veiculo >= 0 ? cur.veiculo : int(CarType::ESPORTIVO), 0, MissionCmd::FIXO, cur.v > 0 ? cur.v : 14.f, c.px + c.fx * 60.f, c.pz + c.fz * 60.f, x, z};
  char motivo[96];
  if (s == Carro::SUMIU) { std::snprintf(motivo, sizeof motivo, "Você perdeu %s de vista", nome); falhar(motivo, bus); return; }
  if (s != Carro::VIVO) { std::snprintf(objBuf, sizeof objBuf, "%s", cur.texto.c_str()); return; }
  const float d = std::hypot(cX[0] - c.px, cZ[0] - c.pz);
  if (seguir) {
    const bool colado = d < cur.min && t > 4.f, sumindo = d > cur.max;
    hold = colado || sumindo ? hold + dt : std::max(0.f, hold - dt * 0.7f);
    std::snprintf(objBuf, sizeof objBuf, "%s · %.0f m%s", colado ? "Perto demais! Vão desconfiar" : sumindo ? "Está sumindo! Acelere" : cur.texto.c_str(), double(d), tempo);
    if (c.carroChegou[0]) { bus.push({Ev::Chegou}); concluirEtapa(cmd, bus); }
    else if (hold > 5.f) {
      if (colado) std::snprintf(motivo, sizeof motivo, "Perceberam que você estava seguindo"); else std::snprintf(motivo, sizeof motivo, "Você perdeu %s de vista", nome);
      falhar(motivo, bus);
    }
    return;
  }
  hold = d < SEGURA_M && c.dirigindo ? hold + dt : std::max(0.f, hold - dt * 0.5f);
  cmd.freio[0] = hold > 0.4f;
  std::snprintf(objBuf, sizeof objBuf, "%s · %.0f m · segurando %.1f/2,5 s%s", cur.texto.c_str(), double(d), double(hold), tempo);
  if (hold >= SEGURA_S) { bus.push({Ev::Chegou}); concluirEtapa(cmd, bus); }
  else if (c.carroChegou[0] || d > PERDEU_M) { std::snprintf(motivo, sizeof motivo, c.carroChegou[0] ? "Você não alcançou %s a tempo" : "Você perdeu %s de vista", nome); falhar(motivo, bus); }
}

float Missions::restoCorrida(int p, float x, float z) const {
  float soma = 0, px, pz;
  for (std::size_t k = std::size_t(p); k < cur.lugares.size(); ++k) if (pos(cur.lugares[k], px, pz)) { soma += std::hypot(px - x, pz - z); x = px; z = pz; }
  return soma;
}

void Missions::atualizarCorrida(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus, const char *tempo) {
  const int n = int(cur.lugares.size());
  if (ponto >= n) { concluirEtapa(cmd, bus); return; }
  const int lug = cur.lugares[std::size_t(ponto)];
  float x, z, ax, az; bool todos = pos(lug, x, z);
  if (cur.rivais > 0) for (int k : cur.lugares) todos = todos && pos(k, ax, az);
  if (!todos) { std::snprintf(objBuf, sizeof objBuf, "Corrida: localizando os pontos..."); t -= dt; return; }
  const float d = std::hypot(x - c.px, z - c.pz), meu = d + restoCorrida(ponto + 1, x, z);
  int lugar = 1;
  if (!largou) { largou = true; for (int k = 0; k < cur.rivais; ++k) { const float f = 10.f + 9.f * float(k); cX[std::size_t(k)] = c.px + c.fx * f; cZ[std::size_t(k)] = c.pz + c.fz * f; } }
  for (int k = 0; k < cur.rivais; ++k) {
    const auto q = std::size_t(k);
    pos(cur.lugares[std::size_t(rPonto[q])], ax, az);
    const float resto = restoCorrida(rPonto[q], cX[q], cZ[q]), falta = std::hypot(ax - cX[q], az - cZ[q]);
    const float v = (cur.v > 0 ? cur.v : V_RIVAL) * std::clamp(1.f + (resto - meu) / ELASTICO, V_MIN, V_MAX); // na frente alivia, atrás aperta
    const float aoJogador = std::hypot(cX[q] - c.px, cZ[q] - c.pz);
    const bool parou = cur.freia && rPonto[q] == n - 1 && falta < FREIA_M;
    bool passou = falta < PASSOU && !parou;
    if (parou) { cmd.freio[q] = true; if (!feito[q] && aoJogador < VIRA_CONTA) { feito[q] = true; bus.push({Ev::Chegou}); } }
    if (c.carroOk[q]) {
      cX[q] = c.carroX[q]; cZ[q] = c.carroZ[q]; cmd.vel[q] = v; passou |= c.carroChegou[q] && !parou;
      if (aoJogador > VIRA_CONTA) cmd.tirar[q] = true;
    } else {
      const float a = parou ? 0.f : std::min(falta, v * NA_RETA * dt); // anda no mapa
      if (falta > 1e-3f) { cX[q] += (ax - cX[q]) / falta * a; cZ[q] += (az - cZ[q]) / falta * a; }
      if ((pedT[q] -= dt) <= 0 && aoJogador < VIRA_CARRO) { pedT[q] = TENTA; cmd.novo[q] = {PapelCarro::RIVAL, int(k == 0 ? CarType::ESPORTIVO : k == 1 ? CarType::HATCH : CarType::MOTO), k == 0 ? PRETO : k * 3, MissionCmd::FIXO, v, cX[q], cZ[q], ax, az}; }
    }
    if (passou && ++rPonto[q] >= n) { falhar("Os rivais chegaram primeiro", bus); return; }
    if (passou) { pos(cur.lugares[std::size_t(rPonto[q])], ax, az); cmd.muda[q] = true; cmd.paraX[q] = ax; cmd.paraZ[q] = az; cmd.novo[q].paraX = ax; cmd.novo[q].paraZ = az; }
    lugar += resto < meu;
  }
  char col[24] = ""; if (cur.rivais > 0) std::snprintf(col, sizeof col, " · %dº de %d", lugar, cur.rivais + 1);
  if (feito[0] && cur.freia && ponto == n - 1) { std::snprintf(objBuf, sizeof objBuf, "Ele freou de propósito! Passe e cruze a chegada · %.0f m%s", double(d), tempo); if (d < cur.raio) { ++ponto; bus.push({Ev::Chegou, float(ponto)}); } return; }
  std::snprintf(objBuf, sizeof objBuf, "Corrida %d/%d: %s · %.0f m%s%s", ponto + 1, n, lug >= 0 ? guia.lugares[std::size_t(lug)].nomeAscii.c_str() : "?", double(d), col, tempo);
  if (d < cur.raio) { ++ponto; bus.push({Ev::Chegou, float(ponto)}); }
}

/** Comboio nas primeiras vagas (até 10); quem ataca, nas duas últimas. O jogador salva a carga fechando os agressores. */
void Missions::atualizarEscolta(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus, const char *tempo) {
  float x, z;
  if (!destino(x, z)) { std::snprintf(objBuf, sizeof objBuf, "Localizando o destino do comboio..."); t -= dt; return; }
  constexpr std::size_t ATAQUE = FROTA - 2; const int n = std::min(cur.n, int(ATAQUE)); int chegaram = 0, ultimo = -1; float perto = 1e9f, falta = 0;
  for (int k = 0; k < n; ++k) {
    const auto q = std::size_t(k);
    if (feito[q]) { ++chegaram; continue; }
    const Carro s = situacao(k, c, dt);
    if (s == Carro::PEDIR) {
      const float f = n > 2 ? 18.f + 13.f * float(n - 1 - k) : 36.f - 17.f * float(k); // o primeiro mais à frente; fila comprida, toda à frente
      const bool jaAndou = fecha[q] > 0;       // sumiu com um bloco do mapa: volta de onde estava
      cmd.novo[q] = {PapelCarro::COMBOIO, !cur.fila.empty() ? cur.fila[q] : cur.veiculo >= 0 ? cur.veiculo : int(CarType::CAMINHAO), 1 + k, MissionCmd::FIXO, cur.v > 0 ? cur.v : V_CAMINHAO, jaAndou ? cX[q] : c.px + c.fx * f, jaAndou ? cZ[q] : c.pz + c.fz * f, x, z};
    }
    if (s == Carro::SUMIU) { visto[q] = false; continue; }
    if (s != Carro::VIVO) continue;
    fecha[q] = 1;
    const float d = std::hypot(cX[q] - x, cZ[q] - z);
    if (c.carroChegou[q] || d < 30.f) { TraceLog(LOG_INFO, "ATJ: comboio: veiculo %d chegou (carga %.0f%%)", k + 1, double(vida)); feito[q] = true; cmd.tirar[q] = true; ++chegaram; bus.push({Ev::Chegou}); continue; }
    ultimo = k; falta = std::max(falta, d); perto = std::min(perto, std::hypot(cX[q] - c.px, cZ[q] - c.pz));
  }
  if (chegaram >= n) { concluirEtapa(cmd, bus); return; }
  // ---- agressores: vêm de trás do último caminhão, um de cada vez no começo ----
  ondaT -= dt; float ameaca = 1e9f;
  for (std::size_t q = ATAQUE; q < FROTA; ++q) {
    if (c.carroOk[q]) {
      if (!visto[q]) { visto[q] = true; --restam; ondaT = ONDA_S; TraceLog(LOG_INFO, "ATJ: comboio: agressor na rua (faltam %d)", restam); }
      cX[q] = c.carroX[q]; cZ[q] = c.carroZ[q];
      const float d = std::hypot(cX[q] - c.px, cZ[q] - c.pz);
      if (fecha[q] >= FECHA_S) { // fechado: para, e some quando o comboio se afasta
        cmd.freio[q] = true; if ((fecha[q] += dt) > FECHA_S + 5.f || d > 70.f) { cmd.tirar[q] = true; }
        continue;
      }
      if (d < FECHA_M && c.dirigindo) { fecha[q] += dt; cmd.freio[q] = fecha[q] > 0.5f; if (fecha[q] >= FECHA_S) { ondaT = std::max(ondaT, ONDA_S * 0.5f); bus.push({Ev::Chegou}); TraceLog(LOG_INFO, "ATJ: comboio: agressor %d fechado (carga %.0f%%)", int(q), double(vida)); } }
      float aoComboio = 1e9f; for (int k = 0; k < n; ++k) if (c.carroOk[std::size_t(k)]) aoComboio = std::min(aoComboio, std::hypot(cX[q] - cX[std::size_t(k)], cZ[q] - cZ[std::size_t(k)]));
      if (aoComboio < BATE_M) vida -= GASTA * dt;
      if (aoComboio > PERDIDO_M) { cmd.tirar[q] = true; ++restam; } // errou o caminho: outro vem no lugar
      ameaca = std::min(ameaca, d);
    } else if (visto[q] || (restam > 0 && ondaT <= 0 && ultimo >= 0 && c.carroOk[std::size_t(ultimo)])) {
      visto[q] = false; fecha[q] = 0;
      if (restam <= 0 || ondaT > 0 || ultimo < 0 || !c.carroOk[std::size_t(ultimo)]) continue;
      ondaT = TENTA; // se a rua não servir, tenta de novo logo
      const float rx = x - cX[std::size_t(ultimo)], rz = z - cZ[std::size_t(ultimo)], r = std::hypot(rx, rz) + 1e-3f;
      cmd.novo[q] = {PapelCarro::AGRESSOR, int(q == ATAQUE ? CarType::SUV : CarType::PICAPE), PRETO, ultimo, V_AGRESSOR, cX[std::size_t(ultimo)] - rx / r * 70.f, cZ[std::size_t(ultimo)] - rz / r * 70.f, x, z};
    }
  }
  const char *o_que = cur.fila.empty() ? "carga" : "ânimo"; // carreata não leva carga
  longe = perto > SOLTO_M && perto < 1e8f ? longe + dt : std::max(0.f, longe - dt);
  if (ameaca < 1e8f) std::snprintf(objBuf, sizeof objBuf, "Feche o carro preto! · %.0f m · %s %d%%%s", double(ameaca), o_que, int(std::max(0.f, vida)), tempo);
  else if (longe > 0) std::snprintf(objBuf, sizeof objBuf, "Volte para perto do comboio! · %.0f m%s", double(perto), tempo);
  else if (ultimo < 0) std::snprintf(objBuf, sizeof objBuf, "%s", cur.texto.c_str());
  else std::snprintf(objBuf, sizeof objBuf, "%s · faltam %.0f m · %s %d%%%s", cur.texto.c_str(), double(falta), o_que, int(std::max(0.f, vida)), tempo);
  if (vida <= 0) falhar("Pararam o comboio", bus);
  else if (longe > SOLTO_S) falhar("Você deixou o comboio sozinho", bus);
}

/** Fugir de carros que não são da polícia: abra distância; quem fica colado estraga a carga. */
void Missions::atualizarDespiste(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus, const char *tempo) {
  const int n = std::clamp(cur.agressores, 1, 4); float perto = 1e9f; bool faltam = false;
  for (int k = 0; k < n; ++k) {
    const auto q = std::size_t(k);
    const Carro s = situacao(k, c, dt);
    if (s == Carro::PEDIR) cmd.novo[q] = {PapelCarro::AGRESSOR, cur.veiculo >= 0 ? cur.veiculo : int(k % 2 ? CarType::PICAPE : CarType::SUV), PRETO, MissionCmd::JOGADOR, cur.v > 0 ? cur.v : V_AGRESSOR, c.px - c.fx * (45.f + 14.f * float(k)), c.pz - c.fz * (45.f + 14.f * float(k)), c.px, c.pz};
    faltam |= s == Carro::PEDIR || s == Carro::ESPERA;
    if (s == Carro::VIVO) perto = std::min(perto, std::hypot(cX[q] - c.px, cZ[q] - c.pz));
  }
  if (perto < COLADO_M && c.dirigindo) vida -= COLADO_GASTA * dt;
  if (faltam) { std::snprintf(objBuf, sizeof objBuf, "%s", cur.texto.c_str()); return; }
  hold = perto > cur.max ? hold + dt : 0.f;
  std::snprintf(objBuf, sizeof objBuf, "%s · %s %.0f/%.0f m · aguenta %d%%%s", cur.texto.c_str(), perto < COLADO_M ? "COLADOS!" : "atrás de você:", double(std::min(perto, 999.f)), double(cur.max), int(std::max(0.f, vida)), tempo);
  if (vida <= 0) falhar("Fecharam você", bus);
  else if (hold > LIVRE_S && t > FUGA_MIN) { bus.push({Ev::Chegou}); concluirEtapa(cmd, bus); }
}
