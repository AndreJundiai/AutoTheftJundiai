#pragma once
#include <array>
#include <cstdint>
/**
 * CAMINHOS DE QUEM TRABALHA NA PEDREIRA. A malha das calçadas (ai/NavCalcadas) só conhece ruas; aqui o chão muda a cada buraco. Então o caminho
 * sai de um A* na mesma grade de alturas da rocha (65 × 65, 1,5 m): degrau alto não passa, buraco aberto e objeto caído custam caro e a pessoa dá
 * a volta. Quem fica dentro de um buraco consegue subir a beirada, em vez de ficar preso. Não depende de janela nem de física (ai/Peds usa).
 * Tudo em arrays fixos: no máximo um caminho por quadro e nenhuma alocação.
 */
class Peoes {
public:
  static constexpr int MAX = 5, NX = 65, N2 = NX * NX, PASSOS = 96, COISAS = 192;
  static constexpr float V = 1.5f; // m por quadradinho
  struct Ajuste { float buraco = 0.6f, folga = 0.35f, sobe = 3.2f, refaz = 0.4f, preso = 2.5f; int beira = 7; } ajuste; // m abaixo do chão original que já é buraco · m livres em volta de um objeto · degrau máximo ao escapar · s entre conferências · s sem andar até trocar de rumo · quadradinhos da divisa onde ninguém anda
  /** O chão de agora: `alt` = altura de cada ponto (NX × NX), canto em (x0, z0). A primeira chamada guarda o chão original. */
  void chao(const float *alt, std::uint32_t versao, float x0, float z0);
  void esquecer() { alt = nullptr; for (auto &c : cam) c.n = 0; }
  bool pronto() const { return alt != nullptr; }
  /** Objetos caídos deste quadro: limpar, um `coisa` para cada, e depois `update`. */
  void limparCoisas() { nCoisas = 0; }
  void coisa(float x, float z, float raio) { if (nCoisas < COISAS) coisas[std::size_t(nCoisas++)] = {x, z, raio}; }
  /** Refaz o custo do chão quando algo mudou e libera um caminho novo por quadro. */
  void update(float dt);
  float altura(float x, float z) const;
  bool cobre(float x, float z) const;
  /** Está num buraco cavado? */
  bool noBuraco(float x, float z) const;
  /** Escolhe um destino (longe de (fx,fz) se `foge`) e acha o caminho. false = ainda não (tenta de novo no próximo quadro). */
  bool destino(int k, float x, float z, bool foge = false, float fx = 0, float fz = 0);
  void largar(int k) { cam[std::size_t(k)].n = 0; }
  bool andando(int k) const { return cam[std::size_t(k)].n > 0; }
  /** Um passo de `v` m/s pelo caminho, sem entrar em objeto. true = chegou. */
  bool andar(int k, float &x, float &z, float dt, float v);
  /** Ponto livre para começar (determinado pelo sorteio), ou false. */
  bool lugar(float &x, float &z);
  int refeitos = 0, desistiu = 0; // estatística (teste)
private:
  struct Coisa { float x, z, r; };
  struct Caminho { std::array<std::int16_t, PASSOS> p{}; int n = 0, i = 0; std::uint32_t rev = 0; float parado = 0; };
  int no(float x, float z) const;
  bool visivel(float x, float z, int b) const;
  void custos();
  bool busca(int a, int b);
  void sobe(int k); void desce(int k);
  float frand() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) * (1.f / 16777216.f); }
  const float *alt = nullptr; float x0 = 0, z0 = 0, espera = 0; std::uint32_t ver = 0, rev = 1, soma = 0, rng = 4242; bool temOriginal = false, livre = true;
  std::array<float, N2> original{}, g{}, f{}; std::array<std::uint8_t, N2> custo{}; // 0 = não passa
  std::array<std::int16_t, N2> de{}, fila{}, lugarNaFila{}; int nFila = 0; // fila de prioridade (heap) do A*
  std::array<Coisa, COISAS> coisas{}; int nCoisas = 0;
  std::array<Caminho, MAX> cam{};
};
