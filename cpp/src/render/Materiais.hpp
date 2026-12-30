#pragma once
#include "raylib.h"
/**
 * TEXTURAS DOS MATERIAIS DO MUNDO: duas "pilhas" de imagens (GL_TEXTURE_2D_ARRAY) com uma camada por superfície, presas às unidades
 * 11 e 12. O shader do mundo escolhe a camada pelo material do vértice: a cidade inteira continua sendo desenhada sem trocar textura.
 *  - cor: RGB dividido pela média (0,5 = "a cor que o shader pediu"), então a mesma camada serve para qualquer cor de parede;
 *  - rel: inclinação da superfície (R,G) e fresta escura (B), só no Alto e no Ultra.
 * Nos níveis leves as camadas têm 256 px e só existe a cor (7 MB em vez de 56 MB). Arquivos: cpp/data/materiais (tools/texturas/materiais.py).
 */
namespace Materiais {
constexpr int CAMADAS = 22, UNID_COR = 11, UNID_REL = 12;
/** Lê a pasta e envia à placa. Chamar de novo com o mesmo `leve` não faz nada; falta de arquivo vira camada lisa (o jogo segue).
 *  `emulada` = vídeo por software: sem filtro anisotrópico, que lá é código gerado na hora e parava o jogo por dezenas de segundos. */
void carregar(const char *pasta, bool leve, bool emulada);
/** Aponta uMatCor/uMatRel do shader para as unidades (depois de ligar ou religar o programa). */
void ligar(const Shader &sh);
void soltar();

/** Trecho comum aos dois shaders do mundo: que camada e que coordenadas (em repetições) cada material usa. z < 0 = sem textura. */
inline constexpr const char *GLSL = R"(
uniform sampler2DArray uMatCor;
vec3 camadaDe(float m, float est, float par, vec2 uv, vec3 P, vec3 N) {
  if (m < 0.5) return vec3(0.0, 0.0, -1.0);
  if (m > 31.5) return vec3((abs(N.y) > 0.62 ? P.xz : abs(N.x) > abs(N.z) ? P.zy : P.xy) * (N.y > 0.72 ? 0.34 : 0.17), N.y > 0.72 ? 18.0 : 17.0); // pedreira: chão de terra solta, paredão de rocha
  if (m < 7.5) {
    if (m > 3.5 && m < 4.5) return vec3(uv * 0.714, 1.0);                                                           // tijolo aparente
    if (m > 4.5 && m < 5.5) return vec3(uv, -1.0);                                                                   // pele de vidro
    if (m > 6.5) return est < 0.30 ? vec3(uv * 0.50, 3.0) : est > 0.72 ? vec3(uv * 0.40, 2.0) : vec3(uv * 0.50, 0.0); // muro: pedra, bloco ou reboco
    return vec3(uv * 0.50, est > 0.44 && est < 0.60 ? 20.0 : 0.0);                                                    // reboco (em parte das casas, descascado)
  }
  if (m < 8.5) return vec3(uv, 11.0);                          // casca de árvore
  if (m < 10.5) return vec3(uv * 0.42, 4.0);                   // telha de capa e canal
  if (m < 11.5) return vec3(P.xz * 0.37, 2.0);                 // laje
  if (m < 12.5) return fract(sin(floor(uv.y / 23.0) * 12.9898 + 4.1) * 437.5853) > 0.70 ? vec3(P.xz * 0.31, 19.0) : vec3(P.xz * 0.55, 5.0); // asfalto: trechos sem recapear
  if (m < 13.5) return vec3(P.xz * 0.42, 6.0);                 // calçada
  if (m < 14.5) return vec3(P.xz * 0.62, par > 0.42 ? 2.0 : 7.0); // grama ou, perto dos prédios (leve), quintal de cimento
  if (m < 15.5) return vec3(uv, -1.0);
  if (m < 16.5) return vec3(P.xz * 0.75, 13.0);                // brita do trilho
  if (m > 17.5 && m < 18.5) return vec3(P.xz * 0.55 + P.y * 0.55, 2.0); // meio-fio
  if (m > 20.5 && m < 21.5) return vec3((abs(N.y) > 0.62 ? P.xz : abs(N.x) > abs(N.z) ? P.zy : P.xy) * 0.62, 12.0); // copa
  if (m > 26.5 && m < 27.5) return vec3(uv * 0.37, 2.0);       // painel de concreto
  if (m > 27.5 && m < 28.5) return vec3(uv * 0.85, 12.0);      // jardim vertical
  if (m > 28.5 && m < 29.5) return vec3(uv * 0.50, 3.0);       // pedra
  return vec3(uv, -1.0);
}
)";
}
