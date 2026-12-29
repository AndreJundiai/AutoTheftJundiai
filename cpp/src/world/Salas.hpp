#pragma once
#include "raylib.h"
#include "world/Moldura.hpp"
#include "render/MeshData.hpp"
#include <cstdint>
#include <vector>
/**
 * PLANTAS dos ambientes que só existem enquanto o jogador está dentro (hospital por dentro, casas, igreja, terminal).
 * `montar` desenha a planta em metros a partir da porta (u = lado, v = para dentro) já na posição do mundo: malha, colisão, lugares das
 * pessoas, caminhos entre eles, ações, placas e telas. Chamada com a tela preta (não é código de quadro). Quem dá vida é game/Salas.
 */
namespace Papel { // quem fica em cada lugar (o que a pessoa faz está em game/Salas)
enum : std::uint8_t { NINGUEM, ATENDENTE, ESPERA, ACAMADO, MEDICO, ENFERMEIRA, ANDARILHO, VISITA /* parada de médicos: ninguém nasce aqui */, PORTA_EMERGENCIA, LEITO_LIVRE, JOGADOR, ASSENTO /* do jogador */, MORADOR, TELEFONE, PRESO, CARCEREIRO /* ronda */,
  PORTA_IGREJA /* daqui até ALTAR ninguém nasce sozinho: game/Culto chama */, FIEL, CANTOR, VIOLAO, TECLADO, BATERIA, PREGADOR, RECEPCAO, ALTAR,
  PORTA_TERMINAL /* daqui em diante quem chama é game/Aeroporto */, GUICHE, FILA, VIGIA, LOJISTA, EMBARQUE, PORTAO, MALA, FREGUES, TRIPULANTE, DESEMBARQUE,
  PORTA_LOJAS /* daqui em diante, os shoppings: quem chama é game/CentroCompras */, VENDEDOR, GUARDA, FAXINA, VITRINE, BANCO, MESA, PEDIDO /* fila da comida */, GARCOM, PLATEIA /* no cinema */, POLTRONA /* do jogador no cinema */, FILA_FESTA /* fila do Papai Noel e das festas */, CARROSSEL, ARTISTA /* show ao vivo */, ATIVIDADE /* do jogador: cadeira do barbeiro, palco do karaokê, esteira */, N };
}
struct Planta {
  enum Tipo : int { NENHUMA = -1, HOSPITAL, CASA1, CASA2, CASA3, CASA4, CASA5, IGREJA, TERMINAL, CASA6 /* apartamento do Centro */, SHOPPING /* no mapa, não em sala: world/PlantaShopping */, PRISAO, CASA7 /* casa anunciada: game/Imoveis */, N_TIPOS };
  static constexpr bool ehCasa(int t) { return (t >= CASA1 && t <= CASA5) || t == CASA6 || t == CASA7; }
  enum Pose : std::uint8_t { EM_PE, SENTADO, DEITADO };
  struct Posto { float x, z, y, yaw; Pose pose; std::uint8_t papel; int no; };
  struct Acao { float x, z, raio; int id; const char *texto; float y = 0; };
  struct Placa { float x, y, z, yaw, tam; Color cor; const char *texto; };
  struct No { float x, z, y = 0; };
  struct Tela { float x, y, z, yaw, w, h; }; // televisão e telão: o desenho vem de fora (ui/Tv)
  Tipo tipo = NENHUMA; const char *nome = "", *classe = "";
  MeshData m; std::vector<float> cv; std::vector<std::uint32_t> ci;
  std::vector<Posto> postos; std::vector<Acao> acoes; std::vector<Placa> placas; std::vector<Tela> telas; std::vector<No> nos; std::vector<std::uint16_t> arestas /* pares de nós */, idas /* pares de mão única: escada rolante */;
  static constexpr int MAX_NOS = 250; std::vector<std::uint8_t> prox; // próximo nó entre cada par (Plantas::caminhos), MAX_NOS por linha; 255 = sem caminho
  float garagem = 0; Vector3 portaBaixo{}; /* m até o piso da garagem e a porta da escada lá embaixo */ bool cinema = false; /* tem sala de projeção (PlantaShopping::Sala) */ bool ala = false; // tem a ala nova (PlantaShopping::ALA)
  struct Vao { float meia = 1, alto = 2.15f, largo = 0 /* meia largura da sala */, fundo = 0, teto = 3, u = 0 /* porta fora do meio */; } vao; // porta da rua de uma sala no lugar real
  Vector3 entrada{}; float entradaYaw = 0, luz = 1; // onde o jogador aparece ao entrar; luz das pessoas (1 = claro)
};
/** O que uma pessoa está fazendo com o corpo, mandado de fora (culto, aeroporto). NADA = o jeito normal do papel dela. */
namespace Gesto { enum : std::uint8_t { NADA, SENTA, DUAS_MAOS, UMA_MAO, ORA, ORA_SENTADO, AJOELHA, CANTA, CANTA_PALMA, VIOLAO, TECLA, BATE, FALA, ACENA, CONVERSA, N }; }
/** Ações que uma planta pode oferecer (o jogo resolve pelo número). */
namespace AcaoSala { enum : int { SAIR = 1, CONSULTA, CAMA, TV, GELADEIRA, SENTAR, OFERTAR, ORAR, LOUVAR, CHECKIN, RAIOX, PORTAO, LANCHE, LOJA, EMPREGO, PEGAR, ESCADA, ELEVADOR, MAPA, BEBEDOURO, CAIXA, POLTRONA, PIPOCA, BOLICHE, BASQUETE, GARRA, FESTA, QUADRO /* galeria de arte */, BALCAO /* + a vaga da loja; sempre o último */ = 100 }; }
namespace Plantas {
/** `f`: onde fica a porta (u = 0, v = 0) e para que lado é o fundo (v cresce para dentro). */
void montar(Planta::Tipo tipo, const Moldura &f, float y, Planta &p, bool fechada = false);
/** Preenche `prox`: o caminho de qualquer pessoa vira uma leitura de tabela. */
void caminhos(Planta &p);
}
