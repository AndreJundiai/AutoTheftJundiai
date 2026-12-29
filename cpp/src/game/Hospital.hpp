#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
/**
 * MORTE E HOSPITAL (as regras; o prédio por dentro é world/Salas, a viagem é game/Transicao):
 *   vida acaba → CAINDO (câmera lenta) → viagem com a tela preta → ESCOLHA na cama → INTERNADO (os dias passam) ou alta.
 * O que machucou nos últimos segundos decide se foi leve (alta na hora, conta pequena) ou grave (1 a 5 dias, conforme a pancada).
 * Quem não tem dinheiro fica devendo: nunca trava o jogador.
 */
class Hospital {
public:
  struct Ajuste {
    float camaLenta = 0.28f, queda = 2.1f;         // velocidade do tempo e duração da queda (s reais)
    float memoria = 12.f;                          // s: o que machucou há mais tempo não conta
    float atropelo = 10.f, altura = 8.f, batida = 18.f; int tiros = 4; // a partir daqui é grave: m/s, m, m/s, tiros
    float contaLeve = 60.f, diaria = 90.f, sairFixo = 250.f, sairDia = 170.f; // R$: ficar = diária × dias; sair = fixo + por dia (sempre mais caro)
    float vidaLeve = 85.f, vidaSair = 60.f, vidaFicar = 100.f, horasPorSegundo = 30.f;
  } aj;
  enum Causa : int { NENHUMA, ATROPELADO, QUEDA, BATIDA, TIRO, BRIGA, EXPLOSAO };
  enum Estado : int { FORA, CAINDO, LEVANDO, ESCOLHA, INTERNADO };
  Estado estado = FORA; bool grave = false; int dias = 0; Causa causa = NENHUMA;
  bool ocupado() const { return estado != FORA; }
  /** Cada pancada: a força na unidade da causa (m/s, metros, nº de tiros). */
  void machucou(Causa c, float forca) {
    if (ocupado()) return;
    if (c == TIRO) { tiros += forca; tTiro = 0; forca = tiros; }
    const float lim = c == ATROPELADO ? aj.atropelo : c == QUEDA ? aj.altura : c == BATIDA || c == EXPLOSAO ? aj.batida : c == TIRO ? float(aj.tiros) : 1e9f;
    const float passo = c == ATROPELADO ? 3.f : c == QUEDA ? 1.6f : c == BATIDA || c == EXPLOSAO ? 4.f : 2.f; // quanto a mais por dia de cama
    const int d = forca < lim ? 0 : std::clamp(1 + int((forca - lim) / passo), 1, 5);
    if (d >= pior || t > aj.memoria) { pior = d; ultima = c; t = 0; }
  }
  void cair() { estado = CAINDO; tq = 0; if (t > aj.memoria) { pior = 0; ultima = NENHUMA; } dias = pior; grave = dias > 0; causa = ultima; }
  /** Tempo do jogo durante a queda. */
  float ritmo() const { return estado == CAINDO ? aj.camaLenta : 1.f; }
  /** `dtReal`: sem a câmera lenta. Devolve true quando é hora de escurecer. */
  bool update(float dtReal) {
    t += dtReal; if ((tTiro += dtReal) > aj.memoria) tiros = 0;
    if (estado == CAINDO && (tq += dtReal) > aj.queda) { estado = LEVANDO; return true; }
    return false;
  }
  float contaFicar() const { return grave ? aj.diaria * float(dias) : aj.contaLeve; }
  float contaSair() const { return aj.sairFixo + aj.sairDia * float(dias); }
  void acordou() { estado = ESCOLHA; }
  void internar() { estado = INTERNADO; faltam = float(dias) * 24.f; passaram = 0; }
  /** Os dias passando: horas de jogo a somar neste quadro; quando acaba, `faltam` = 0. */
  float passar(float dtReal) { const float h = std::min(faltam, aj.horasPorSegundo * dtReal); faltam -= h; passaram += h; return h; }
  float faltam = 0, passaram = 0;
  void alta() { estado = FORA; pior = 0; tiros = 0; t = 1e9f; ultima = NENHUMA; }
  const char *motivo() const { static const char *const M[] = {"Você passou mal", "Atropelamento", "Queda de altura", "Batida de carro", "Ferimentos de tiro", "Briga na rua", "Explosão"}; return M[causa]; }
private:
  float t = 1e9f, tq = 0, tiros = 0, tTiro = 0; int pior = 0; Causa ultima = NENHUMA;
};
