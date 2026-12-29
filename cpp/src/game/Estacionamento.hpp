#pragma once
#include "game/Ambientes.hpp"
#include "game/Vehicle.hpp"
#include "ui/Baloes.hpp"
#include "world/DadosShopping.hpp"
#include "world/PatioShopping.hpp"
#include <array>
#include <memory>
#include <string>
class Multidao;
/**
 * ESTACIONAMENTO DO SHOPPING: tíquete na entrada, pagamento no totem, cancela que só abre para quem pagou (ou está no tempo grátis), motorista impaciente
 * atrás, guarda que anota a placa de quem fura, vaga guardada na memória do celular, carros parados conforme o movimento e lava-rápido.
 * O lugar vem de world/PatioShopping; preços, prazos e falas, de data/shoppings.json. Nada aloca com o jogo rodando.
 */
class Estacionamento {
public:
  enum Dono : int { P_TOTEM = 33, P_LAVA, P_MANOBRISTA = 40 };
  static constexpr int PARADOS = 14, FILA = PARADOS; // carros de cenário; o último corpo é o de quem espera atrás
  struct Tiquete { bool ativo = false, moto = false; float entrou = 0 /* relógio do jogo, h */, pagoEm = -1, pago = 0 /* R$ */, real = 0 /* s de verdade depois de pagar */; };
  Tiquete tiquete; int carro = -1, vaga = -1; // veículo do jogador que ficou no pátio e a vaga dele
  int estrela = 0; float buzina = 0; bool pedeTaxi = false, pedeElevador = false; // o jogo lê e limpa
  void criar(const Shader &mundo, const Multidao *md); void descarregar(Physics &phys);
  /** O pátio que o mapa montou (nulo = saiu de perto). */
  void lugar(std::shared_ptr<const Patio> p, const DadosShopping::PatioDados *d, Physics &phys);
  bool ok() const { return patio != nullptr; }
  const Patio *mapa() const { return patio.get(); }
  /** `movimento` 0..1; `dirige` = veículo em que o jogador está (-1 a pé); `almoco`: R$ gastos no almoço de hoje. */
  void update(float dt, Vivo &v, Vehicle *const *cars, int n, int dirige, const Vector3 &olho, float movimento, float almoco, const DadosShopping &dados, bool fraco);
  /** E ao volante: pega o tíquete ou lava o carro. true = tratou aqui (o motorista não desce). */
  bool acaoNoCarro(Vivo &v); bool acao(Vivo &v); void escolha(int op, Vivo &v, const DadosShopping &dados);
  const char *dica(const Vector3 &jogador, bool dirigindo) const;
  void desenhar(const Camera3D &cam, const Font &fonte);
  /** Quanto custa sair agora (0 = nada a pagar) e por quê. */
  float devido(float relogio) const; bool liberado(float relogio) const;
  const char *nomeDaVaga() const { return patio && vaga >= 0 && vaga < int(patio->vagas.size()) ? patio->vagas[std::size_t(vaga)].nome : ""; }
  bool aberta(int k) const { return braco[std::size_t(k)].ang > 0.6f; } bool quebrada(int k) const { return braco[std::size_t(k)].quebradaAte > 0; } int esperando() const { return fila.fase; }
  /** O carro passou a ficar no outro shopping. */
  void esquecer(int c) { if (carro == c) carro = vaga = -1; }
  std::string salvo() const; void abrir(const std::string &t); Baloes baloes; int saidas = 0, furadas = 0, lavagens = 0;
private:
  struct Braco { float ang = 0, quebradaAte = 0 /* relógio do jogo */; bool abre = false, corpoFora = false; JPH::BodyID corpo; }; std::array<Braco, 2> braco; // 0 entrada, 1 saída
  struct Parado { int vaga = -1; CarType tipo = CarType::HATCH; Color cor = WHITE; JPH::BodyID corpo; }; std::array<Parado, PARADOS> parado{};
  struct Fila { int fase = 0 /* 0 ninguém, 1 chegando, 2 esperando, 3 saindo */; float s = 0, a = 0, w = 0, yaw = 0, t = 0, disse = 0; CarType tipo = CarType::SEDAN; Color cor = WHITE; JPH::BodyID corpo; } fila;
  std::shared_ptr<const Patio> patio; const DadosShopping::PatioDados *d = nullptr; const Multidao *md = nullptr; Mesh barra{}, portao{}; Material mat{}; int guarda = -1;
  CarType tipoAtual = CarType::SEDAN; int noPortao = -1 /* 0 parado na entrada, 1 na saída */, naLava = 0, dirigia = -1, buscar = -1 /* o manobrista foi buscar */, manob = -1; bool noTotem(const Vector3 &p) const; float ja = 0, jaw = 0, tTroca = 0, tEspera = 0, tLava = -1, tAviso = 0, fase = 0, relogio = 0, almocou = 0; unsigned rng = 5171, dita = 0; bool repor = false;
  unsigned sorte() { rng = rng * 1664525u + 1013904223u; return rng >> 8; }
  void corpoDaBarra(int k, Physics &phys); void ocupar(int i, int vagaNova, Physics &phys); void esvaziar(Physics &phys); bool vagaCheia(int i, Vehicle *const *cars, int n, Physics &phys) const;
  void cancelas(float dt, Vivo &v, Vehicle *const *cars, int n, int dirige, const DadosShopping &dados); void atras(float dt, Vivo &v, bool preso, const DadosShopping &dados); float tarifa(float relogio) const;
};
