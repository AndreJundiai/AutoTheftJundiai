#pragma once
#include <array>
#include <cstdint>
// Barramento de eventos SEM alocação: fila circular de capacidade fixa com eventos POD.
// Sistemas publicam (push) e outros leem (drain) — física, HUD, áudio e missões não se conhecem.
enum class Ev : std::uint8_t { EntrouNoCarro, SaiuDoCarro, EntradaRecusada, SaidaBloqueada, Batida, Atropelou, Preso, PoliciaPerdeu, Advertido,
                                Chegou, MissaoInicio, MissaoEtapa, MissaoOk, MissaoFalhou, CorridaOk, LugarVisitado, Coletou,
                                Tropecou, SocorroChegou, Internado, Quebrou,
                                Golpe, Derrubou, AtropeloRua,
                                Despedacou, Explosao }; // Despedacou: a = m/s, b = peça · Explosao: a = x, b = z (m)
                                // // Golpe: a = Multidao/Player::Golpe, b = pedestre atingido · Derrubou: a = 1 morreu, 0 desmaiou, b = pedestre
                                // AtropeloRua: carro do trânsito (não o jogador) derrubou alguém: a = m/s, b = pedestre
                                // Atropelou/Tropecou/Internado: b = número do pedestre · Quebrou: a = m/s, b = peça (Mobiliario)
struct Event { Ev type; float a = 0, b = 0; };

template <std::size_t N = 64>
class EventBus {
  std::array<Event, N> q{};
  std::size_t head = 0, size = 0;
public:
  void push(Event e) { q[(head + size) % N] = e; if (size < N) ++size; else head = (head + 1) % N; }
  template <class F> void drain(F &&f) { while (size) { f(q[head]); head = (head + 1) % N; --size; } }
};
