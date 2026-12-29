#pragma once
#include "world/DadosShopping.hpp"
#include "world/Moldura.hpp"
#include "world/Salas.hpp"
/**
 * SHOPPING POR DENTRO, no lugar dele no mapa: todos os andares empilhados dentro do prédio de verdade, com vão aberto, escada rolante e portas
 * para a rua. Montado na thread de carregamento junto com o bloco (map/ChunkBuilder); quem dá vida é game/CentroCompras.
 * Medidas na planta: u ao longo da fachada, v para dentro, com v = 0 na parede da frente do saguão e a fachada em v = −RECUO.
 */
namespace PlantaShopping {
constexpr float L = 30.f, FUNDO = 30.f, RECUO = 3.6f; // meia largura, profundidade e o vestíbulo entre a fachada e o saguão
constexpr float SOBE = 4.9f;                          // de um piso ao outro
constexpr float PORTA = 4.2f, PORTA_ALTO = 3.9f;      // meia largura e altura do vão da entrada
constexpr float FOLHA = 2.1f;                         // largura de cada folha de vidro (duas correm, duas são fixas)
constexpr float ESPESSURA = 0.45f;                    // do forro ao piso de cima
/** Escada rolante: u ao longo dela, uma faixa que sobe e uma que desce. */
constexpr float U0 = -10.2f, U1 = -2.4f, V[2] = {13.5f, 15.5f}, MEIA = 0.55f, DEGRAU = 0.6f;
constexpr float ELEV_U = 5.6f, ELEV_V = 3.4f;         // onde se espera o elevador
/** Sala de cinema do Piso 2, atrás da loja do cinema e dentro do mesmo prédio: a tela fica do lado da entrada e as fileiras sobem para o fundo. */
namespace Sala {
constexpr float U0 = 10.1f, U1 = 23.1f, V0 = 30.25f, V1 = 45.7f, ALTO = 7.f, PORTA_U = 10.95f, PORTA_L = 1.3f, CORREDOR = 11.9f;
constexpr float TELA_U = 17.4f, TELA_W = 9.6f, TELA_H = 5.4f, TELA_Y = 1.2f; constexpr int FILEIRAS = 6, POLTRONAS = 14; constexpr float FILA0 = 37.f, PASSO = 1.5f, SOBE_FILA = 0.32f, ASSENTO0 = 12.55f, ASSENTO = 0.72f;
}
/** Número de uma loja no shopping inteiro (AcaoSala::BALCAO + ele). */
constexpr int numero(int andar, int vaga) { return andar * DadosShopping::VAGAS + vaga; }
extern char senha[24];                                // o painel dos pedidos (a planta só guarda o endereço)
/** Monta os andares do shopping `centro` (ordem de Shopping::Qual). `y`: altura do piso de baixo. false = sem dados. */
bool montar(const DadosShopping &d, int centro, const Moldura &f, float y, Planta &p, bool comSala = true, float garagem = 0); // comSala: o prédio tem fundo para a sala de cinema; garagem: m do piso até a garagem embaixo (0 = não há)
}
