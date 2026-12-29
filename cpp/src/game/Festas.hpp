#pragma once
#include "game/Ambientes.hpp"
#include "render/Multidao.hpp"
#include "world/DadosShopping.hpp"
#include "world/PlantaShopping.hpp"
#include "raylib.h"
#include <array>
#include <string>
/**
 * ÉPOCA DO ANO NOS SHOPPINGS: decoração pela data de verdade (Natal em dezembro, Festa da Uva em janeiro e fevereiro, junina em junho e
 * julho), com quem atende no vão central, e o carrossel do Paçoca Park. Datas, falas e brindes: data/shoppings.json ("festas").
 * A decoração é uma malha só, montada uma vez na moldura da planta; quem chama é game/CentroCompras.
 */
class Festas {
public:
  struct Lugar { bool ok = false; Moldura f{}; float y = 0; };
  /** Escolhe a festa do dia ("MM-DD"; vazio = nenhuma) e monta a malha dela. */
  void criar(const Shader &mundo, Multidao *md, const DadosShopping &d, const std::string &dia); void descarregar(Physics &phys);
  static int daData(const DadosShopping &d, const std::string &dia); static std::string hoje(); // índice em d.festas, ou −1
  bool ativa() const { return festa != nullptr; } const DadosShopping::Festa *qual() const { return festa; }
  const char *dica() const { return festa->dica.c_str(); }
  /** Falar com quem atende: uma vez por dia do jogo, o brinde. */
  void acao(Vivo &v, int &presentes);
  /** O jogador chegou a este shopping: o enfeite passa a barrar o corpo aqui. */
  void ocupar(const Lugar &l, Physics &phys);
  void update(float dt) { tempo += dt; } float giro() const { return tempo * 0.55f; } // rad do carrossel
  /** Onde está o passageiro `i` do carrossel. */
  void passageiro(const Lugar &l, int i, float &x, float &y, float &z, float &yaw) const;
  void desenhar(const Lugar &l, const Camera3D &cam, const Font &fonte, bool comParque) const;
  int diaGanhou = -1; // jogo salvo
private:
  const DadosShopping::Festa *festa = nullptr; Multidao *md = nullptr; Material mat{}; Mesh enfeite{}, prato{}; std::array<Mesh, 2> roupa{}; int modelo = -1, vez = 0; float tempo = 0; JPH::BodyID corpo;
};
