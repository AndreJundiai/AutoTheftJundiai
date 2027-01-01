#pragma once
#include <algorithm>
/**
 * FOME: o jogador precisa comer de vez em quando. `nivel` vai de 100 (acabou de comer) a 0; abaixo do aviso o jogo lembra, e em zero a vida cai
 * devagar até um mínimo — a fome sozinha nunca derruba ninguém. Dormir, viajar ou ficar preso pula horas: isso dá fome, mas não deixa passando mal.
 * Números em data/economia.json ("fome"). Só regra e estado.
 */
class Fome {
public:
  struct Ajuste { float horas = 24, aviso = 30, perdaPorHora = 6, vidaMinima = 30, restoDoSono = 20; } aj; // horas de jogo de cheio a vazio; vida por hora de jogo em zero
  enum Aviso : int { NADA, COM_FOME, VAZIO };
  static constexpr float PULO = 1.5f; // h: mais que isto num quadro é sono, viagem ou internação
  float nivel = 100;
  float sobra = 0; // comida além de cheio (Evolucao lê e zera)
  void comer(float quanto) { if (nivel + quanto > 100.f) sobra += nivel + quanto - 100.f; nivel = std::clamp(nivel + quanto, 0.f, 100.f); if (nivel > aj.aviso) dito = NADA; else if (nivel > 0) dito = COM_FOME; }
  /** `relogio`: horas de jogo desde o começo. Devolve o aviso a dar neste quadro. */
  Aviso passar(float relogio, float &vida) {
    const float h = relogio - antes; antes = relogio; if (h <= 0 || h > 1e4f) return NADA; // relógio mexido para trás (fuso) ou primeira vez
    const float cai = h * 100.f / aj.horas;
    if (h > PULO) nivel = std::max(std::min(nivel, aj.restoDoSono), nivel - cai * 0.5f); else nivel = std::max(0.f, nivel - cai);
    if (nivel <= 0 && vida > aj.vidaMinima) vida = std::max(aj.vidaMinima, vida - aj.perdaPorHora * h);
    const int q = nivel <= 0 ? VAZIO : nivel <= aj.aviso ? COM_FOME : NADA; if (q <= dito) return NADA; dito = q; return Aviso(q);
  }
  void comecar(float relogio, float n) { antes = relogio; nivel = std::clamp(n, 0.f, 100.f); dito = NADA; }
private:
  float antes = 1e9f; int dito = NADA;
};
