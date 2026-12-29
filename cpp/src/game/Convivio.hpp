#pragma once
#include "ui/Baloes.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>
class Interiores; class Salas; struct InteriorInfo;
/**
 * CONVÍVIO: as pessoas sabem onde estão. Nas lojas, bancos, restaurantes e no hospital elas falam do que se faz ali, cumprimentam conforme a hora,
 * viram para quem para ao lado e reparam no jogador: correndo, ferido, com fome, procurado ou batendo em alguém (abaixam e chamam a polícia).
 * Falas em src/map/interiores.json ("convivio"). Shoppings, igreja e aeroporto têm as próprias regras (CentroCompras, Culto, Aeroporto).
 */
class Convivio {
public:
  struct Olha { float x = 0, y = 0, z = 0, vel = 0, vida = 100, fome = 100, hora = 12; int estrelas = 0; bool aPe = true; };
  static constexpr float SUSTO = 14.f, LIGA = 6.f; // s que as pessoas ficam abaixadas; s até a ligação chegar à polícia
  static constexpr int DONO = 5000;                // números de quem fala nos balões
  /** Lê as falas; false se o arquivo não as tem. `ids`: tipos de interiores, na ordem do catálogo. */
  bool carregar(const std::string &arquivo, const Interiores &in);
  void update(float dt, Interiores &in, const Salas &s, Baloes &sala, const Olha &j);
  Baloes baloes; // das lojas: separados dos da rua, que são poucos e lá fora estão sempre cheios
  /** O jogador bateu aqui dentro. true = o lugar não permite (templo): o golpe não sai. */
  bool golpe(Interiores &in);
  /** Alguém ligou e o jogador continua lá. Quem lê, limpa. */
  bool tirarDenuncia() { const bool d = denuncia; denuncia = false; return d; }
  int falas = 0, broncas = 0; // total dito e reclamações de correria (testes)
private:
  using Lista = std::vector<std::string>;
  struct Lugar { Lista atende, clientes; bool templo = false; Lista presos; };
  enum Caso : int { CORRER, BRIGA, LIGANDO, VINDO, FERIDO, PROCURADO, FOME, TEMPLO, N_CASOS };
  std::vector<Lugar> lugares; Lugar hospital, prisao; std::array<Lista, N_CASOS> casos; Lista hospitalCorrer, prisaoCorrer;
  bool denuncia = false, ligou = false; std::uint32_t onde = 0; unsigned disse = 0; float tFala = 0, tCorre = 0, correndo = 0, tLiga = 0; unsigned rng = 77, vez = 0;
  unsigned sorte() { rng = rng * 1664525u + 1013904223u; return rng >> 8; }
  const char *uma(const Lista &l) { return l.empty() ? nullptr : l[std::size_t(vez++) % l.size()].c_str(); }
  void entrou(std::uint32_t lugar) { onde = lugar; disse = 0; tFala = 1.2f; tCorre = correndo = tLiga = 0; ligou = false; }
  void atendente(const InteriorInfo &in, const char *t, float seg = 3.6f); void cliente(const Interiores &i, const InteriorInfo &in, const Lista &l, const Olha &j);
  void naSala(float dt, const Salas &s, Baloes &b, const Olha &j); // hospital e penitenciária
  bool correu(float dt, const Olha &j);
};
