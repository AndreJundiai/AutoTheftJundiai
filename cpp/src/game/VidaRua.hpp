#pragma once
#include "core/EventBus.hpp"
#include "game/Conversas.hpp"
#include "raylib.h"
#include "ui/Baloes.hpp"
#include <array>
#include <string>
#include <vector>

class Peds;
class RoadGraph;
class Streamer;
class Multidao;
class Percepcao;
struct Percebido;
struct Wanted;

/**
 * VIDA NA RUA: o comportamento social dos pedestres (ai/Peds só anda, foge e cai).
 *  - quem se cruza na calçada às vezes para e conversa, um de frente para o outro, com gestos;
 *  - cumprimentam o jogador que passa a pé, reclamam da buzina, xingam quem tira fina, correm de confusão;
 *  - depois de uma batida, quem está perto para, aponta e comenta;
 *  - de dia, quem passa na porta de uma loja aberta às vezes entra, demora um pouco e sai;
 *  - gente esperando nos pontos de ônibus do mapa (sentada no banco ou em pé), mais cheio de dia;
 *  - E perto de qualquer pedestre puxa assunto.
 * As falas vêm de DADOS (chave "rua" de src/npcs/profissoes.json). Vetores fixos; nada aloca no laço.
 */
class VidaRua {
public:
  bool carregar(const std::string &caminho);
  /** Uma vez por quadro, depois de Peds::update. `buzina`: o jogador está buzinando. */
  int relados = 0;                  // encostões leves: o ombro cede e a pessoa segue
  int esbarroes = 0, derrubou = -1; // trombadas do jogador a pé · pedestre que foi ao chão agora (o laço aplica e limpa)
  void update(float dt, Peds &peds, const Streamer *mapa, const RoadGraph &grafo, const Wanted &procurado, float hora, float px, float pz, float yawJog, bool dirigindo, float vel, bool buzina);
  /** Eventos do jogo: só a fala de quem apanhou ou foi atropelado; quem está em volta reage pelo que percebeu (`percepcao`). */
  void evento(const Event &e, Peds &peds, float x, float z);
  /** Gente nos pontos de ônibus. */
  Percepcao *percepcao = nullptr;
  bool perseguido = false; // a polícia está vendo o jogador: dá para notar de perto
  void draw(const Peds &peds, const Streamer &mapa, Vector3 cam) const;
  /** Pedestre com quem dá para falar em (px,pz), ou -1. */
  int perto(const Peds &peds, float px, float pz) const;
  /** Puxa assunto com o pedestre i. */
  void conversar(int i, Peds &peds, float px, float pz);
  /** Testemunha no telefone com a polícia. */
  /** O dono do veículo levado reclama. */
  void reclamar(int i, Peds &peds) { calma[std::size_t(i)] = 0; dizer(i, peds, ROUBADO, 3.4f); calma[std::size_t(i)] = 12; }
  void denunciar(int i, Peds &peds) { calma[std::size_t(i)] = 0; dizer(i, peds, DENUNCIA, 3.4f); calma[std::size_t(i)] = 12; ++ligando; }
  /** Duas falas do socorro: quem liga para a ambulância e o socorrista. */
  void pedirSocorro(int i, Peds &peds) { calma[std::size_t(i)] = 0; dizer(i, peds, SOCORRO, 3.4f); calma[std::size_t(i)] = 30; }
  void falarSocorrista(int dono, Vector3 p);
  /** Fala de balcão de quem está dentro de uma loja, em (x,y,z). */
  void falarNaLoja(int i, Peds &peds) { dizer(i, peds, LOJA, 2.8f); }
  /** Diz um texto qualquer com balão e voz. */
  void dizerTexto(int dono, const char *texto, Vector3 p, int variante, bool mulher, float seg);
  int filmando = 0, ligando = 0; // quem viu a briga e filmou / ligou (teste)
  class Voz *voz = nullptr; // sem ela, só a legenda
  float chuva = 0;          // 0..1 (assunto do tempo)
  Baloes baloes;
  Conversas conversa; // o que dizem uns aos outros e ao jogador
  int trabalhos = 0, conversas = 0, reacoes = 0, celulares = 0, visitas = 0; // estatísticas (teste)

private:
  enum Tema { BOM_DIA, BOA_TARDE, BOA_NOITE, ONIBUS, BUZINA, SUSTO, BATIDA, ESBARRAO, POLICIA, LOJA, TROPECO, QUEDA, GRITO, SOCORRO, SOCORRISTA, REVIDA, AJUDA, IMPLORA, FILMA, DENUNCIA, ROUBADO, N_TEMAS };
  static constexpr int MAX_P = 64, PONTOS = 8, POR_PONTO = 4;
  const char *fala(Tema t);
  void dizerFrase(int i, Peds &peds, const char *s, float seg);
  Conversas::Agora agora() const { return {hora, chuva > 0.2f, procurado}; }
  bool procurado = false; std::array<int, MAX_P> dono{}; // variante de quem ocupa cada vaga: mudou, é outra pessoa
  std::array<int, 3> ultimas[N_TEMAS]; // as 3 últimas frases de cada tema não voltam
  int nUlt[N_TEMAS]{};
  void dizer(int i, Peds &peds, Tema t, float seg = 3.2f);
  std::vector<std::string> falas[N_TEMAS];
  std::array<float, MAX_P> irrita{}, encostou{}; // esbarrões seguidos (somem com o tempo) · s até contar outro contato
  std::array<float, MAX_P> calma{}; // s até o pedestre poder reagir de novo
  std::array<bool, MAX_P> fugia{}; // correndo de alguma coisa: quando para, olha para trás antes de seguir a vida
  std::array<bool, MAX_P> pediu{}; // já fez o pedido no balcão
  std::array<int, MAX_P> par{};     // com quem conversa (-1 = ninguém)
  std::array<float, MAX_P> parada{}; // s até a pessoa de um tipo (gari, carteiro…) parar para fazer o que faz
  /** PERCEBEU algo: decide o que fazer pelo que foi, pela distância e pelo jeito da pessoa. `temCrime`: ainda não há quem conte à polícia. */
  void reagir(int i, const Percebido &e, Peds &peds, bool temCrime);
  bool podeFalar() { if (vozes < 1.f) return false; vozes -= 1.f; return true; } // no máximo 3 falas de susto ao mesmo tempo
  float vozes = 3.f, tLigou = 0;
  void trabalhar(int i, Peds &peds, float dt, float dist);
  /** Uma fala do tipo da pessoa; false = pessoa comum. */
  bool dizerDoTipo(int i, Peds &peds, float seg);
  std::array<float, MAX_P> papoT{}; // s até a próxima fala da conversa
  // pontos de ônibus perto do jogador (refeito 1×/s)
  struct Ponto { float x, z, yaw; std::uint32_t sem; bool banco; }; // banco: banco de rua, sem gente em pé
  std::array<Ponto, PONTOS> pontos{};
  int pessoasNoPonto(const Ponto &o) const;
  int nPontos = 0;
  float tPontos = 0, tPares = 0, tCelular = 1, tOnibus = 6, tLoja = 3, t = 0, hora = 12, buzinaCD = 0;
  std::uint32_t rng = 20261222u;
  float frand() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) * (1.f / 16777216.f); }
};
