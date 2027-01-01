#pragma once
#include "raylib.h"
#include <cstdio>
#include <string>
#include <vector>
class Physics; class Traffic; class RoadGraph; class Terrain;
/**
 * CORRIDA POR APLICATIVO (celular → Ubora): o jogador escolhe o destino e o motorista vem buscar com um Versonão, um carro do próprio trânsito que respeita
 * sinal, vez e pedestre (Traffic::guiar). Ele entra como passageiro, paga na chegada e pode adiantar a viagem ou descer antes. Preço, tempos, motoristas e
 * falas: data/celular.json, chave "corrida". Aqui só estado e números: quem move o jogador, cobra e mostra os recados é o jogo (main), com o Pedido que volta.
 */
class Carona {
public:
  enum Etapa : int { NADA, VINDO, ESPERANDO, VIAGEM };
  enum Pedido : int { SEM, ENTROU, CHEGOU /* no destino: descer e pagar */, DESCEU /* antes do destino: paga o que andou */, ADIANTAR /* tela preta até o destino */, FOI_EMBORA };
  struct Ajuste { std::string nome = "Ubora", carro = "Versonão"; float base = 6, porKm = 2.4f, minimo = 9, nasce = 110, espera = 75, desiste = 50, falaCada = 13, raioPorta = 4.2f; } aj;
  struct Quadro { float x = 0, z = 0, olhaX = 0, olhaZ = 1 /* para onde a câmera olha: ele nasce fora da vista */, hora = 12, chuva = 0; bool aPe = true, e = false, procurado = false; };
  bool carregar(const std::string &arquivo);
  /** Preço da corrida até (x,z), pela distância em linha reta com a folga das ruas. */
  float preco(float deX, float deZ, float x, float z) const;
  void pedir(const char *nome, float x, float z, float jogX, float jogZ);
  /** Desiste (celular, viagem de avião, prisão, hospital): o carro volta a ser do trânsito. */
  void cancelar(Traffic &tr);
  /** Pede para descer aqui mesmo: ele para e o pedido DESCEU volta. */
  void descer() { if (etapa == VIAGEM) querDescer = true; }
  Pedido update(float dt, const Quadro &q, Physics &phys, Traffic &tr, RoadGraph &g, const Terrain &ter);
  /** Terminou (chegou, desceu ou adiantou): devolve o valor e solta o carro. */
  float encerrar(Traffic &tr, bool inteira);
  bool dentro() const { return etapa == VIAGEM; }
  /** Carro da corrida no trânsito, ou -1. */ int carro() const { return etapa != NADA ? car : -1; }
  /** Linha do HUD ("" sem corrida) e dica do botão E (nullptr sem dica). */
  const char *linha() const { return etapa != NADA ? buf : ""; }
  const char *dica() const { return etapa == VIAGEM && tViagem > 4.f ? "[E] Adiantar a viagem" : perto ? "[E] Entrar no Versonão" : nullptr; }
  /** Fala nova do motorista, já com o nome dele, ou nullptr. */ const char *tirarFala() { if (!temFala) return nullptr; temFala = false; return fala; }
  int etapa = NADA; float destX = 0, destZ = 0, valor = 0, metros = 0, tViagem = 0; char destino[64] = ""; // lidos pelo jogo e pelo teste
private:
  struct Motorista { std::string nome; std::vector<std::string> chega, papo, noite, chuva, tchau; };
  std::vector<Motorista> motoristas; int quem = -1, car = -1, papo = 0, tentativas = 0; bool perto = false, querDescer = false, temFala = false, disseClima = false;
  float t = 0, tAlvo = 0, tFala = 0, melhor = 0, tMelhor = 0, metrosMelhor = 0, buscaX = 0, buscaZ = 0, antesX = 0, antesZ = 0, total = 0; Vector2 parada{}; char buf[150] = "", fala[200] = ""; unsigned rng = 977;
  void diz(const std::vector<std::string> &de, int k); void diz(const char *txt);
  bool nascer(const Quadro &q, Physics &phys, Traffic &tr, RoadGraph &g, const Terrain &ter);
};
