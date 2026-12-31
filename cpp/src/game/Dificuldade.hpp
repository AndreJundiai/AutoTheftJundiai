#pragma once
#include <algorithm>
#include <array>
/**
 * DIFICULDADE (escolhida no menu de pausa, gravada com as opções). Só multiplicadores: o NORMAL é 1 em tudo, isto é, o jogo como sempre foi.
 * O prazo vale a partir da próxima etapa da missão; o resto, na hora.
 */
namespace Dificuldade {
struct Modo { const char *nome; float dano, prazo, busca; }; // dano que o jogador leva · tempo das missões · tempo que a polícia procura
constexpr std::array<Modo, 3> MODOS{{{"TRANQUILO", 0.6f, 1.35f, 0.7f}, {"NORMAL", 1.f, 1.f, 1.f}, {"DIFÍCIL", 1.4f, 0.85f, 1.15f}}};
constexpr int NORMAL = 1;
inline int escolhido = NORMAL;
inline const Modo &atual() { return MODOS[std::size_t(escolhido)]; }
inline void escolher(int k) { escolhido = std::clamp(k, 0, int(MODOS.size()) - 1); }
inline void proximo() { escolhido = (escolhido + 1) % int(MODOS.size()); }
}
