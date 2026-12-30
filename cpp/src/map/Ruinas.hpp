#pragma once
#include "raylib.h"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>
/**
 * RUÍNAS: prédios que uma queda de aeronave derrubou. Cada uma é um ponto dentro do contorno do prédio, no mapa. Quem monta o bloco
 * (ChunkBuilder) põe escombros no lugar do prédio, então a destruição vale para sempre, mesmo saindo e voltando ao bairro. A lista
 * vem do jogo salvo (game/Quedas). Escrita pela thread do jogo, lida pelas de carregamento.
 */
class Ruinas {
public:
  void definir(std::vector<Vector2> nova) { std::lock_guard<std::mutex> k(m); v = std::move(nova); ++n; }
  void juntar(Vector2 p) { std::lock_guard<std::mutex> k(m); v.push_back(p); ++n; }
  /** Muda a cada escrita: bloco montado com um número antigo pode estar sem a última ruína. */
  std::uint32_t versao() const { return n.load(std::memory_order_acquire); }
  std::vector<Vector2> no(float x0, float z0, float x1, float z1) const {
    std::lock_guard<std::mutex> k(m); std::vector<Vector2> r; for (const Vector2 &p : v) if (p.x > x0 && p.x < x1 && p.y > z0 && p.y < z1) r.push_back(p); return r;
  }
private:
  mutable std::mutex m; std::vector<Vector2> v; std::atomic<std::uint32_t> n{0};
};
/** Prédio do bloco, para saber em qual a aeronave bateu. `ponto`: dentro do contorno. `firme`: não cai (missão, igreja, escola, interior aberto…). */
struct PredioAlvo { float x0 = 0, z0 = 0, x1 = 0, z1 = 0; Vector2 ponto{}; float topo = 0, area = 0; int andares = 1; bool firme = false, casa = false; std::uint32_t de = 0, n = 0; };
