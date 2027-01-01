#pragma once
#include "ui/Minimapa.hpp"
#include "raylib.h"
#include "render/Hud.hpp"
#include <array>
#include <memory>

class Physics; class Player; class EnterExit; class Streamer; class Traffic; class Peds; class Missions; class Taxi;
class Guia; class PlacesIndex; class NamedNpcs; class RoadGraph; struct Wanted; struct Toque;
namespace Timecyc { struct Amostra; }

/**
 * HUD DO JOGO (estilo do jogo JS: fonte Inter, cartões escuros, relógio, estrelas, dinheiro, missão, ligação,
 * cartão do Guia, diálogo com NPC, menu do Guia, minimapa redondo, nome da rua, velocímetro e créditos).
 * Só desenha: lê o estado do jogo pelo contexto e não muda nada do jogo (só os relógios do próprio HUD:
 * tempo do diálogo e a troca do nome da rua). No celular segue o layout do JS no celular (hud.css, "pointer: coarse").
 * Sem alocação: textos em buffers fixos / TextFormat.
 */
namespace HudJogo {
/** Tudo que o HUD lê de um quadro (referências: nada é copiado). */
struct Ctx {
  const Hud::Fontes &fontes;
  Physics &phys; const Player &player; const EnterExit &ee; // phys: as consultas do Jolt pedem referência não-const
  const Streamer *mapa; const Traffic &transito; const Peds &pedestres; const RoadGraph &grafo;
  const Missions &missoes; const Taxi &taxi; const Guia &guia; const PlacesIndex &lugaresIdx; const NamedNpcs &npcs;
  const Wanted &procurado; const Timecyc::Amostra &tc; const Toque &toque;
  const std::array<bool, 64> &visitado;
  float hora; int dia; float simT, dt, dinheiro, yaw;
  bool debugHud, comSombra, temMissoes, temMarc; float marcX, marcZ;
  int nVisitados, cardLugar; float cardT;
  const char *toast; float toastT;
  const char *dialogo; float &dialogoT;
  bool guiaAberto; float guiaTopo; int guiaSel, gpsLugar;
  Vector3 foco;
  bool escondeMinimapa; // capturas do teste (vista do alto) sem o minimapa
  char *rua; std::size_t ruaCap; float &ruaT;
  const Minimapa::Ponto *pontos = nullptr; int nPontos = 0; // notícias reais no minimapa
  float vida = 100.f;                 // 0..100 (barra embaixo do dinheiro)
  const char *dicaAcao = nullptr;     // "[E] comprar…" dentro de um prédio explorável
  const char *lugarDentro = nullptr, *tipoDentro = nullptr; // nome e tipo do lugar em que o jogador está (sem tipo: a casa e a garagem dele)
  const char *avisoPolicia = nullptr; bool procurando = false; const Minimapa::Busca *busca = nullptr; float divida = 0; // polícia (game/Policia) e dívida
  float chuva = 0; // 0..1: troca o sol do relógio por nuvem
  float fome = 100; // barriga (game/Fome): a barra aparece abaixo de 50
  const char *comandos = nullptr;    // linha dos comandos, nos primeiros minutos e ao pegar um veículo (só teclado)
  const char *trabalho = ""; // serviço em andamento (game/Trabalhos)
  const char *const *legendas = nullptr; int nLegendas = 0; // falas com voz de quem está fora da tela (sem balão visível)
};
/** Desenha o HUD no espaço lógico da interface (chamar dentro do BeginMode2D com a escala gUi). */
void desenhar(const Ctx &c);
/** O que o último quadro desenhou, em coordenadas do HUD (teste "nada em cima de nada"). */
struct Caixa { const char *nome; Rectangle r; };
const Caixa *caixas(int &n);
/** Opção da missão em que o dedo/mouse tocou, em coordenadas do HUD (1, 2… ou 0): usa os cartões do último desenho. */
int opcaoEm(float x, float y);
}
