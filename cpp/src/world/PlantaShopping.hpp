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
/** Ponte do vão (onde a primeira escada chega) e a segunda escada, dela para o terceiro andar: [lance][começo, fim]. */
constexpr float PONTE = 2.0f, LANCE[2][2] = {{U0, U1}, {PONTE, 9.8f}};
constexpr float ELEV_U = 5.6f, ELEV_V = 3.4f;         // onde se espera o elevador
/** Sala de cinema do Piso 2, atrás da loja do cinema e dentro do mesmo prédio: a tela fica do lado da entrada e as fileiras sobem para o fundo. */
namespace Sala {
constexpr float U0 = 10.1f, U1 = 23.1f, V0 = 30.25f, V1 = 45.7f, ALTO = 7.f, PORTA_U = 10.95f, PORTA_L = 1.3f, CORREDOR = 11.9f;
constexpr float TELA_U = 17.4f, TELA_W = 9.6f, TELA_H = 5.4f, TELA_Y = 1.2f; constexpr int FILEIRAS = 6, POLTRONAS = 14; constexpr float FILA0 = 37.f, PASSO = 1.5f, SOBE_FILA = 0.32f, ASSENTO0 = 12.55f, ASSENTO = 0.72f;
}
/** Brincadeiras na loja do canto do Piso 2 (vaga 5, u de 20 a 30): a planta e game/Brincadeiras usam as mesmas medidas. */
namespace Jogos {
constexpr float LINHA = 21.9f, PISTA = 7.4f, PISTA_V[3] = {25.75f, 27.25f, 28.75f}, MEIA_PISTA = 0.5f, CALHA = 0.16f, PINO1 = 6.0f /* da linha ao primeiro pino */, FILA_PINO = 0.23f, ENTRE_PINOS = 0.27f; // boliche: as pistas correm para +u
constexpr float PINO_R[7] = {0.03f, 0.057f, 0.05f, 0.024f, 0.026f, 0.034f, 0.f}, PINO_Y[7] = {0, 0.11f, 0.17f, 0.25f, 0.28f, 0.34f, 0.38f}; // perfil do pino
constexpr float CESTA_U = 21.7f, CESTA_V = 28.7f, CESTA_Y = 2.15f, LANCE_V = 25.7f, ARO = 0.23f, CAGE = 0.85f; // basquete: joga-se para +v
constexpr float GARRA_U = 25.2f, GARRA_V = 28.7f, GARRA_L = 0.72f, GARRA_PISO = 0.85f, GARRA_ALTO = 1.95f, CALHA_G = 0.24f; // máquina de pelúcia: meia largura, chão das pelúcias e altura do trilho; a saída é o canto da frente à direita de quem joga
}
/** Paçoca Park, no Piso 1 do Míni: o carrossel gira em game/Festas. */
namespace Parque { constexpr float U = 22.4f, V = 14.5f, RAIO = 1.65f, BASE = 0.22f; }
/** Lugar da decoração da época, no vão central: enfeite no meio e quem atende na frente dele. */
namespace Festa { constexpr float U = 10.6f, V = 14.6f, CADEIRA_V = 12.3f; }
/** Número de uma loja no shopping inteiro (AcaoSala::BALCAO + ele). */
constexpr int numero(int andar, int vaga) { return andar * DadosShopping::VAGAS + vaga; }
/** Ala nova: outra planta igual, deslocada dentro do mesmo prédio. No JundiAQUI fica atrás, no fim da galeria; no Míni, à direita, encostada na primeira. */
struct Ala { float u, v; }; constexpr Ala ALA[2] = {{5.f, 56.f}, {60.f, 8.f}}; constexpr float LIGA_V0 = 15.f, LIGA_V1 = 22.f /* abertura entre as alas do Míni */;
constexpr float GAL_U0 = 0.f, GAL_U1 = 10.f, GAL_V1 = 56.f; // galeria do JundiAQUI: sai da vaga 3 e vai até a ala nova
inline Moldura naAla(const Moldura &f, int centro) { const Ala a = ALA[centro]; const Vector3 q = f.p(a.u, a.v, 0); Moldura m = f; m.ox = q.x; m.oz = q.z; return m; }
/** Terraço do último andar, por cima da entrada: vão de verdade na fachada. Só com três andares. */
constexpr bool temTerraco(int andares) { return andares >= 3; }
extern char senha[24];                                // o painel dos pedidos (a planta só guarda o endereço)
/** Monta os andares do shopping `centro` (ordem de Shopping::Qual). `y`: altura do piso de baixo. false = sem dados. */
bool montar(const DadosShopping &d, int centro, const Moldura &f, float y, Planta &p, bool comSala = true, float garagem = 0, bool comAla = true); // comSala: o prédio tem fundo para a sala de cinema; garagem: m do piso até a garagem embaixo (0 = não há)
}
