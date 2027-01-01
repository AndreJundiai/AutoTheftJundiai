#pragma once
/**
 * RELÓGIO DO JOGO: quanto a hora anda por segundo jogado. Uma hora do jogo dura 3 min de verdade (o dia inteiro, 72 min), e o jogo novo começa às 9 h: a primeira
 * missão cabe com folga na luz do dia. Com o celular ou o Guia abertos a hora espera; no menu de pausa o laço do jogo nem chega aqui.
 * O que se conta em horas de jogo (fome: data/economia.json) foi ajustado junto, para durar o mesmo tempo de verdade.
 */
namespace Relogio {
inline constexpr float SEGUNDOS_POR_HORA = 180.f, HORA_INICIAL = 9.f;
/** Horas de jogo que passam em `dt` segundos. `lendo`: o jogador está com o celular ou o Guia abertos. */
inline constexpr float passo(float dt, bool lendo) { return lendo ? 0.f : dt / SEGUNDOS_POR_HORA; }
/** Soma ao relógio e vira o dia. */
inline void andar(float &hora, int &dia, float horas) { hora += horas; if (hora >= 24.f) { hora -= 24.f; ++dia; } }
}
