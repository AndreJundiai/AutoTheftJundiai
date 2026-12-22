#pragma once
#include "raylib.h"
#include "render/Fog.hpp"
/**
 * PESSOAS DA RUA: vários modelos diferentes (homens, mulheres, idosos, jovens, roupas e peles variadas), montados no
 * Blender por script (tools/blender/pessoas.py) sobre o corpo humano do MakeHuman (CC0). Lista: public/models/pessoas/pessoas.txt.
 *  - Cada pessoa tem duas malhas: perto (rosto, dedos, cabelo) e longe (~1.200 triângulos); troca pela distância a `olho`.
 *  - Animação NA GPU: um esqueleto de 19 ossos por gênero (anim_h.glb, anim_m.glb). Por pessoa, o quadro calcula só 19 matrizes
 *    (UpdateModelAnimation) e o shader do mundo deforma a malha (Fog::VS, uSkin). Nada de reenviar vértices
 *    por quadro, como o Nathan faz na CPU — muito mais barato, sobretudo no celular e no navegador.
 *  - Uma malha por modelo, compartilhada por todas as pessoas daquele modelo (um draw call por pessoa).
 *  - Mesmo programa de shader do mundo (luz, sombra do sol, névoa): a Multidao só usa outra tabela de "locs", com os
 *    atributos de osso ligados (ver Fog::State::locBone*).
 *  - Sem alocação no laço: modelos, animações e tabelas são carregados uma vez.
 */
class Multidao {
public:
  static constexpr int MAX_TIPOS = 32;
  enum Clipe : int { PARADO, ANDAR, CORRER, ACENAR, SENTAR, APONTAR, COMEMORAR, EMPURRAR, PULAR, TORCER, N_CLIPES };
  /** Duração (s) de cada clipe no pacote: `fase = t / duracao(c)` toca na velocidade certa. */
  static float duracao(Clipe c) { constexpr float D[N_CLIPES] = {3.2f, 1.f, 0.67f, 1.6f, 3.2f, 2.4f, 0.8f, 1.33f, 1.2f, 1.2f}; return D[c]; }
  /** Clipe pelo nome do pacote ("apontar", "torcer"…); PARADO se não existir. */
  static Clipe clipePorNome(const char *nome);
  /** Modelo pelo nome do arquivo sem extensão ("marta"); -1 se não veio no pacote. */
  int indice(const char *nome) const;

  /** Carrega os modelos listados em `pasta`/pessoas.txt (linhas "arquivo.glb h|m"). */
  bool load(const char *pasta, const Fog::State &fog);
  void unload();
  bool pronto() const { return n > 0; }
  int tipos() const { return n; }
  /** Modelo para uma "variante" qualquer (inteiro estável por pessoa); genero: -1 qualquer, 0 homem, 1 mulher. */
  int tipo(int variante, int genero = -1) const; // só figurantes: os personagens da história (nome próprio) não se repetem na rua

  Vector3 olho{};           // câmera do quadro (quem desenha atualiza)
  float detalheAte = 13.f;  // m: até aqui, a malha de perto
  /** Liga a animação na GPU (uma vez antes de um grupo de desenhos) e desliga no fim. */
  void comecar() const;
  void fim() const;
  /**
   * Desenha uma pessoa com os pés em (x,y,z), virada para `yaw` (0 = olhando para +Z).
   * `fase` é a posição no clipe de 0 a 1 (repete). `deitado` = caída no chão (atropelada).
   */
  void desenhar(int tipo, Clipe clipe, float fase, float x, float y, float z, float yaw, bool deitado = false);

private:
  Model mod[MAX_TIPOS]{};
  bool mulher[MAX_TIPOS]{};
  float escala[MAX_TIPOS]{}; // altura da pessoa em relação ao corpo médio
  char nomes[MAX_TIPOS][24]{}; // nome do arquivo sem extensão
  int fig[MAX_TIPOS]{}, nFig = 0; // índices dos figurantes (multidao_*.glb)
  int n = 0;
  ModelAnimation *anims[2]{}; // [0] homem, [1] mulher
  int animCount[2]{};
  int clipe[2][N_CLIPES]{};   // índice em anims de cada clipe
  Shader skin{};            // mesmo programa do mundo, locs com os ossos
  int *locsSkin = nullptr;
  const Fog::State *fog = nullptr;
};
