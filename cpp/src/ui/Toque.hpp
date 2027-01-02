#pragma once
#include "raylib.h"
#include "core/Entrada.hpp"
/**
 * Controles de TOQUE no estilo do jogo JS no celular (src/ui/TouchControls.js + hud.css, "pointer: coarse"):
 *  - joystick FLUTUANTE: nasce onde o dedo encosta na área da esquerda (42% × 62% de baixo); raio 55 (AjusteJoystick);
 *  - arrastar o dedo no resto da tela gira a câmera;
 *  - botões redondos à direita (grade como a do JS): E grande; FREIO, BUZINA e CÂMERA só dirigindo (a pé, no mesmo lugar: PULAR, SOCO e AGACHAR); TÁXI; GUIA abaixo do minimapa.
 * As posições ficam num lugar só (BotoesToque) para o desenho e o toque baterem. Medidas no espaço lógico (uiW × uiH).
 */
/**
 * AJUSTE DO JOYSTICK DE TOQUE (dados). O de antes era linear desde o centro, sem zona morta, e só corria com o
 * dedo a 95% do raio: meio empurrão dava 1,6 m/s (metade do andar) e correr exigia acertar a borda exata.
 * Agora: zona morta pequena no centro, a deflexão útil vai da zona morta até `cheio` (andar no máximo / volante
 * todo / acelerador todo) e dali até a borda é correr. Dirigindo, cada eixo tem a sua zona morta para virar
 * sem frear e acelerar sem virar sem querer.
 */
struct AjusteJoystick {
  float raio = 55.f;        // px lógicos: deslocamento do pino até a borda (o desenho usa o mesmo)
  float zonaMorta = 0.12f;  // fração do raio parada no centro (tremida do dedo)
  float cheio = 0.80f;      // fração do raio que já dá 100% (andar máximo, volante e acelerador todos)
  float correrA = 0.85f;    // fração do raio a partir da qual corre (a pé)
  float zonaEixo = 0.15f;   // dirigindo: zona morta de cada eixo (acelerador × volante)
  float arrasta = 1.0f;     // dedo além da borda puxa a base junto (1 = sim): voltar o dedo inverte na hora
};

struct Toque {
  int voo = 0; bool sobe = false, descendo = false; // na aeronave: 1 avião, 2 helicóptero (botões ACELERA/FREIA ou SOBE/DESCE)
  bool rota = false, tRota = false; // no ar, com a própria aeronave: botão ROTA (outra cidade), no lugar da CÂMERA
  bool nada = false; // na água funda: PULAR vira RÁPIDO, e sem BATER nem ABAIXA
  bool dentro = false; // dentro de um interior (game/Salas): sem BATER, ABAIXA nem TÁXI
  bool on = false; float jx = 0, jy = 0; bool e = false, t = false, freio = false, g = false, buzina = false, v = false, soco = false, agacha = false, pausa = false, notas = false, tNotas = false, cel = false, tCel = false; int novas = 0; /* mensagens não lidas */ double tSoco = 0; bool empurrou = false; // BATER: tocar soca (três seguidos = combo com chute), segurar empurra
  int stickId = -1; Vector2 stickO{};        // dedo do joystick e onde encostou
  int camId = -1; Vector2 camAntes{};        // dedo que gira a câmera
  int radio = 0, tRadio = 0;                 // botão do rádio apertado agora (1..5) e o que o dedo segura
  bool dirigindo = false;                    // muda os botões (freio e buzina só no carro)
  AjusteJoystick ajuste;
};
/** Onde fica cada botão (o desenho e o toque usam o mesmo lugar). */
struct BotoesToque { Vector2 e, freio, buzina, taxi, guia, camera, pausa, notas, cel; float rE, rM, rT; };

namespace ToqueUi {
inline bool comNotas = false; // botão NOTAS (caderno da fofoca): oculto; só aparece com ATJ_FOFOCA=1
BotoesToque botoes();
/** O mesmo para uma tela de W × H (medidas lógicas). Em tela baixa, MENU, CELULAR e GUIA mudam de lugar para nenhum botão cobrir outro. */
BotoesToque botoesEm(float W, float H);
/** Faixa livre entre o joystick e os botões na altura y0..y1: os cartões e avisos do centro cabem aqui sem ficar embaixo de um botão. */
struct FaixaLivre { float x0, x1; };
FaixaLivre faixaLivre(float y0, float y1);
/** Lê os dedos na tela e preenche a entrada do quadro (joystick, câmera, botões). */
void ler(Toque &tq, FrameInput &in);
/** Desenha joystick e botões (`soGuia`: só o botão que fecha o Guia). */
void desenhar(const Toque &tq, const Font &fb, bool soGuia);
}
