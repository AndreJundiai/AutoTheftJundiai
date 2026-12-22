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
  enum Clipe : int { PARADO, ANDAR, CORRER, ACENAR, SENTAR, APONTAR, COMEMORAR, EMPURRAR, PULAR, TORCER,
                     CONVERSAR, TELEFONE, LIGACAO, OLHAR, ESPERA, VIRAR, CAIR, POUSAR, ENTRAR, REAGIR, FUGIR, DEITAR, DIRIGIR, PILOTAR, N_CLIPES };
  /** Duração (s) de cada clipe no pacote: `fase = t / duracao(c)` toca na velocidade certa. */
  static float duracao(Clipe c) { constexpr float D[N_CLIPES] = {3.2f, 1.f, 0.67f, 1.6f, 3.2f, 2.4f, 0.8f, 1.33f, 1.2f, 1.2f, 4.f, 4.f, 4.5f, 5.f, 5.f, 0.8f, 0.9f, 0.45f, 1.f, 1.f, 0.67f, 1.1f, 1.f, 3.f}; return D[c]; }
  /** Clipe que toca uma vez e para no fim (os outros repetem). */
  static bool umaVez(Clipe c) { return c == POUSAR || c == ENTRAR || c == REAGIR || c == DEITAR || c == DIRIGIR; }
  /** Metros por ciclo de ANDAR/CORRER/FUGIR, medidos no próprio clipe: fase += metros / passada() e o pé não desliza. */
  float passada(int tipo, Clipe c) const { return tipo < 0 || tipo >= n ? 1.4f : passo[mulher[tipo]][c] * escala[tipo]; }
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
  float chuva = 0;          // 0..1: com chuva, parte dos pedestres abre o guarda-chuva
  /** Liga a animação na GPU (uma vez antes de um grupo de desenhos) e desliga no fim. */
  void comecar() const;
  void fim() const;
  /**
   * Desenha uma pessoa com os pés em (x,y,z), virada para `yaw` (0 = olhando para +Z).
   * `fase` é a posição no clipe de 0 a 1 (repete). `id` (0..MAX_ID-1, fixo por pessoa) liga a memória de animação:
   * mistura suave na troca de clipe e cabeça que acompanha o jogador. -1 = sem memória (figurante).
   */
  void desenhar(int tipo, Clipe clipe, float fase, float x, float y, float z, float yaw, int id = -1, float inclina = 0);

  /** Pessoa dentro de um veículo: o quadril fica em `base` (matriz do assento no mundo). Clipes DIRIGIR (fase = volante), PILOTAR e SENTAR. */
  void desenharNoBanco(int tipo, Clipe clipe, float fase, const Matrix &base, int id = -1);

  // ---- controlador de animação ----
  static constexpr int MAX_ID = 128;
  enum Faixa : int { ID_PEDESTRE = 0, ID_ELENCO = 40, ID_JOGADOR = 60, ID_LIVRE = 61 }; // quem usa quais ids
  static constexpr float MISTURA = 0.22f; // s: transição entre dois clipes
  /** Altura do relevo desenhado em (x,z): os pés se adaptam à ladeira (IK). Nulo = chão plano. */
  float (*chao)(void *, float, float) = nullptr; void *chaoUd = nullptr;
  Vector3 atencao{0, -1e6f, 0}; // cabeça do jogador: quem está perto olha para ela
  /** Uma vez por quadro, antes dos desenhos. */
  void quadro(float dt) { dtQuadro = dt; relogio += dt; }

private:
  static constexpr int OSSOS = 19;
  struct Mem { Clipe c = PARADO, ant = PARADO; float fase = 0, faseAnt = 0, mist = 1, cabeca = 0, x = 1e9f, z = 0; };
  Mem mem[MAX_ID]{};
  float dtQuadro = 0, relogio = 0;
  float passo[2][N_CLIPES]{};
  Quaternion rot[OSSOS]{}; Vector3 pos[OSSOS]{}; // pose em montagem (espaço do modelo)
  const Matrix *assento = nullptr; // desenho em andamento vem de desenharNoBanco
  Mesh capacete{}, guardaChuva{};
  bool comGuardaChuva(int id, Clipe c) const { return chuva > 0.15f && id >= ID_PEDESTRE && id < ID_ELENCO && (id * 7) % 10 < 6 && (c == ANDAR || c == PARADO || c == ESPERA || c == OLHAR || c == VIRAR); }
  Mesh fone{}; Material matFone{};
  void amostra(const ModelAnimation &a, float fase, Quaternion *r, Vector3 &quadril) const;
  void medirPassada(int g, Clipe c);
  void encadear(const Transform *repouso);
  void pesNoChao(const Transform *repouso, float x, float z, float yaw, float esc);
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
