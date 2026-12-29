#pragma once
#include "world/PatioShopping.hpp"
/**
 * GARAGEM COBERTA DO SHOPPING, embaixo do primeiro piso: sai-se da rua por uma rampa na lateral esquerda do prédio e entra-se dirigindo, sem tela preta.
 * Devolve um Patio igual ao de céu aberto (mesmas cancelas, vagas, totem e tíquete), com `a` ao longo da lateral e `w` da rua para dentro.
 * Nada de lugar gravado: a altura do piso e o comprimento da rampa saem da rua e do relevo que o mapa tiver ali.
 */
namespace GaragemShopping {
constexpr float V0 = 0.5f /* v da planta em que a = 0 */, COMP = 29.f /* a da ponta */, ALTO = 3.6f /* do chão ao teto */, PORTA_L = 2.6f, PORTA_ALTO = 3.35f; // meia largura e altura do vão na parede
struct Plano { bool ok = false; float piso = 0, frente = 0 /* m da rua até a parede */, parede = 0 /* u da parede de fora */; std::array<float, 2> batente{}; /* m da parede de fora até `parede` em cada vão: ela pode ser torta */ std::array<float, 2> porta{V0 + 8.4f, V0 + 24.6f}; /* v dos dois vãos */ };
/** Há rua do lado esquerdo, a uma distância e altura em que um carro sobe? `chao`: altura do primeiro piso; `parede`: u da parede lateral em cada vão. */
Plano planejar(const Moldura &planta, std::array<float, 2> parede, float chao, const PatioShopping::Livre &livre, const PatioShopping::Altura &altura);
/** Monta a garagem: `rampa` fica lá fora (asfalto), `p.obra` é o que está dentro (luz de lâmpada). */
void montar(const Plano &g, const Moldura &planta, const char *andar, const PatioShopping::Rua &rua, const PatioShopping::Altura &altura, Patio &p, MeshData &dentro);
}
