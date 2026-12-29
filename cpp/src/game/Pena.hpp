#pragma once
#include <algorithm>
#include <cmath>
/**
 * PENITENCIÁRIA (as regras; o prédio é world/PlantaPrisao, a viagem é game/Transicao). Só para crime extremamente grave: quem é preso com
 * `estrelas` ou mais não sai da delegacia com multa e conselho. Vai para a cela e escolhe a defesa; os dias passam de verdade (relógio, data, prazos).
 *   LEVADO (tela preta) → ESCOLHA (na cela) → CUMPRINDO → FORA (na portaria, livre)
 * Quem não tem dinheiro para o advogado fica devendo ou usa a defensoria pública: nunca trava o jogador. Valores em data/economia.json ("pena").
 */
class Pena {
public:
  struct Ajuste { int estrelas = 5, dias = 10, diasRendido = 6; float advogado = 1500.f, comAdvogado = 0.3f, comDefensor = 0.7f, horasPorSegundo = 30.f; } aj; // comAdvogado/comDefensor: parte da pena que sobra
  enum Estado : int { FORA, LEVADO, ESCOLHA, CUMPRINDO };
  Estado estado = FORA; int dias = 0; float passaram = 0, faltam = 0;
  bool ocupado() const { return estado != FORA; }
  bool grave(int estrelasAgora) const { return estrelasAgora >= aj.estrelas; }
  void prender(bool rendeu) { estado = LEVADO; dias = rendeu ? aj.diasRendido : aj.dias; passaram = faltam = 0; }
  void chegou() { estado = ESCOLHA; }
  int diasCom(bool advogado) const { return std::max(1, int(std::ceil(float(dias) * (advogado ? aj.comAdvogado : aj.comDefensor) - 1e-3f))); }
  void cumprir(bool advogado) { dias = diasCom(advogado); faltam = float(dias) * 24.f; passaram = 0; estado = CUMPRINDO; }
  /** Horas de jogo a somar neste quadro. */
  float passar(float dtReal) { const float h = std::min(faltam, aj.horasPorSegundo * dtReal); faltam -= h; passaram += h; return h; }
  bool acabou() const { return estado == CUMPRINDO && faltam <= 0; }
  void soltar() { estado = FORA; faltam = 0; }
};
