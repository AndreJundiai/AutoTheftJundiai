#pragma once
#include <array>
#include <cstdint>
/**
 * SINUCA DO BAR: mesa de 2 × 1 m vista de cima, você (lisas) contra alguém do bar (listradas). Quem matar as quatro suas e depois a preta ganha.
 * Só regra e física (passo fixo, tudo em arrays, nada aloca); a tela é de ui/Passatempos.
 */
class Sinuca {
public:
  static constexpr int N = 10, BRANCA = 0, PRETA = 9, POR_LADO = 4; // 1–4 lisas (você), 5–8 listradas (adversário)
  static constexpr float C = 2.f, L = 1.f, R = 0.029f, BOCA = 0.062f; // m: comprimento, largura, raio da bola e da caçapa
  static constexpr float V_MAX = 4.2f; // m/s da tacada mais forte
  enum Fase : int { MIRA, ROLANDO, PENSANDO, ACABOU };
  void comecar(unsigned semente, int nivel /* 0 fácil .. 2 difícil */);
  /** Tacada do jogador: ângulo (rad) e força 0..1. */
  bool tacar(float ang, float forca);
  void update(float dt);
  /** Até onde a branca vai nesta direção: ponto do centro dela na batida, a bola atingida (−1 = tabela) e para onde essa bola sai. */
  struct Mira { float x = 0, y = 0, dx = 0, dy = 0; int bola = -1; };
  Mira mirar(float ang) const;
  static int lado(int bola) { return bola == PRETA || bola == BRANCA ? -1 : bola <= POR_LADO ? 0 : 1; }
  int faltam(int quem) const; bool parado() const;
  static float bocaX(int k) { return float(k % 3) * C * 0.5f; } static float bocaY(int k) { return k < 3 ? 0.f : L; }
  std::array<float, N> x{}, y{}, vx{}, vy{}; std::array<bool, N> fora{};
  int fase = MIRA, vez = 0 /* 0 você, 1 adversário */, venceu = -1, tacadas = 0; const char *recado = ""; float tRecado = 0; bool bateu = false, caiu = false; // sons: quem lê, limpa
private:
  void passo(); void decidir(); void pensar(); bool livre(float ax, float ay, float bx, float by, int menos1, int menos2) const; void porBranca(); void diz(const char *s) { recado = s; tRecado = 3.f; }
  void sair(float ang, float forca);
  static constexpr float DT = 1.f / 480.f; float sobra = 0, t = 0; int nivel = 1, primeira = -1; std::uint32_t mortas = 0; unsigned rng = 1;
  float acaso() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) * (1.f / 16777216.f); }
};
