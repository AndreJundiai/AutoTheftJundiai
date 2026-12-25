#pragma once
#include "audio/Voz.hpp"
#include "core/EventBus.hpp"
#include "game/Fofoca.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

class Peds; class RoadGraph; class Streamer; class Baloes; class Multidao;

/**
 * MORADORES DO CASO: 6 pessoas fictícias com casa, rotina e lugares preferidos, simuladas na cidade inteira o tempo todo.
 *  - Longe do jogador são só um ponto andando pelas ruas (caminho A*, a pé ou de ônibus); perto, ganham corpo (um pedestre
 *    guiado de ai/Peds: anda na calçada, desvia, pode ser atropelado e ir para o hospital — e volta).
 *  - O boato SÓ passa quando dois deles estão parados no mesmo lugar (Fofoca::Partida::encontro). Quem está perto ouve a conversa.
 *  - Os lugares são lojas de verdade do mapa carregado (world/Interiores), escolhidas em tempo de execução.
 * Nomes, falas e valores: cpp/data/fofoca/caso.json. Nada aloca no laço.
 */
class Moradores {
public:
  static constexpr int N = Fofoca::N, LUGARES = Fofoca::LUGARES, CAMINHO = 160, DONO = 5000, BALCAO = N; // BALCAO: quem atende num lugar também tem fila de voz e balão
  enum Estado : std::uint8_t { NO_LUGAR, ANDANDO, ONIBUS, EM_CASA, HOSPITAL };
  struct Pessoa { std::string id, nome, com, oficio, oi; bool mulher = false; Voz::Jeito voz{'f', 1.f}; std::string modelo; std::vector<std::string> prefere[3]; int variante = 0; };
  struct Lugar { float x = 0, z = 0, rumo = 0; int tipo = -1; char nome[64]{}; std::string onde; };

  Fofoca::Partida jogo;
  std::array<Pessoa, N> gente; std::array<Lugar, LUGARES> lugares;
  std::array<Estado, N> estado{}; std::array<int, N> lugar{}, destino{}, corpo{}; // corpo: pedestre de ai/Peds (-1 = longe)
  std::array<float, N> x{}, y{}, z{}, casaX{}, casaZ{}, falta{};                       // falta: s para sair do lugar
  std::array<bool, N> conhecido{};
  int partidas = 0, boato = 0, conversando = -1;
  bool pronto = false; // lugares escolhidos: o caso começou
  /** Recado para a tela (o HUD mostra e zera). */
  char recado[192]{}; bool temRecado = false;
  float hospX = 1e9f, hospZ = 0;

  bool carregar(const std::string &caminho);
  /** Se o morador soube de um atropelamento do jogador, conta a versão dele (uma vez) e devolve verdadeiro. */
  bool falarBatida(int i);
  /** Teste: monta todas as falas possíveis e conta os pedaços sem gravação. */
  int semGravacao(const Voz &v, int &total);
  /** Um atropelamento em (px, pz): os moradores por perto são testemunhas. */
  void viramAtropelo(float px, float pz);
  bool alguemSabeBatida(int i) const { return sabeBatida[std::size_t(i)]; }
  /** Ids dos tipos de loja (interiores.json), na ordem de InteriorInfo::tipo. */
  void tiposDeLoja(std::vector<std::string> t) { tipos = std::move(t); }
  /** Modelos 3D de cada um (depois que as pessoas carregaram). */
  void vestir(const Multidao &m);
  void novoCaso(std::uint32_t semente, int partidasAntes);
  /** Uma vez por quadro, depois de Peds::update. (ax,az): centro do bairro do caso. */
  void update(float dt, float hora, RoadGraph &g, const Streamer &mapa, Peds &p, Voz *voz, Baloes &bal, float px, float pz, float ax, float az);
  void evento(const Event &e);
  /** Morador com corpo a até 3 m, ou -1. */
  int perto(const Peds &p, float px, float pz) const;
  int doPedestre(int ped) const { for (int i = 0; i < N; ++i) if (corpo[std::size_t(i)] == ped) return i; return -1; }

  // ---- falas ----
  /** Escreve a versão em `o`. `radio`: a notícia verdadeira ("ganhou") em vez do boato. */
  const char *frase(char *o, std::size_t cap, const Fofoca::Versao &v, bool radio = false) const;
  /** Fala a versão com voz emendada e balão. */
  void falarVersao(int i, const Fofoca::Versao &v, bool radio);
  /** Fala fixa do caso ("nada", "desconfia"…). */
  void falar(int i, const char *chave);
  void falarFonte(int i, int fonte);
  void falarSegredo(int i, int segredo);
  void falarOi(int i) { dizer(i, gente[std::size_t(i)].oi.c_str()); }
  /** PONTO DE FOFOCA: quem atende em qualquer lugar da cidade conta onde viu um morador do caso — de preferência um que o jogador ainda
   *  não conhece, e ele passa a aparecer no mapa. Uma por visita (`ponto` = identidade do lugar). Devolve se falou. */
  bool fofocaDoBalcao(std::uint32_t ponto, Vector3 quem, Voz::Jeito v);
  int contadas = 0; // fofocas de balcão ouvidas (teste)
  const char *texto(const char *chave) const;
  const char *ultimaFala(int i) const { return leg[std::size_t(i)]; }
  /** Onde a pessoa está ou para onde vai ("na padaria", "indo para o mercado", "no hospital"). */
  const char *paradeiro(int i, char *o, std::size_t cap) const;
  const char *manchete() const { return boatos.empty() ? "" : boatos[std::size_t(boato) % boatos.size()].manchete.c_str(); }
  std::vector<std::string> manias, dias, segredos; std::string alguem;

  /** Contra-boato a caminho: x conta ao confidente, que leva à banca (lugar 0). */
  bool levar(int xis, const Fofoca::Versao &v);
  int mensageiro() const { return contraFase == 1 ? contraX : contraFase == 2 ? contraC : -1; }
  bool acabou() const { return jogo.fase == Fofoca::Fase::FINAL_BOM || jogo.fase == Fofoca::Fase::FINAL_RUIM; }
  int bancaDe() const { return 0; }
  /** Testes: põe todos já no destino (a caminhada vira um passo). */
  bool rapido = false;

  std::array<float, N> chegouHa{}; // há quanto tempo está no lugar
private:
  struct Boato { std::string fez, manchete; };
  struct Fila { const char *p[6]{}; char buf[5][96]{}; int n = 0, k = 0; float seg = 0; };
  void dizer(int i, const char *s);
  void legenda(int i, float seg);
  bool escolherLugares(const Streamer &mapa, const RoadGraph &g, float ax, float az);
  void irPara(int i, int l, RoadGraph &g, float dJog);
  void tracar(int i, float dx, float dz, RoadGraph &g);
  int escolherDestino(int i, float hora);
  void encontros(Baloes &bal, Peds &p, float px, float pz);
  void avisar(const char *fmt, ...);
  float vaga(int i, bool eixoX) const; // onde a pessoa i fica na frente do lugar
  float frand() { rng = rng * 1664525u + 1013904223u; return float(rng >> 8) * (1.f / 16777216.f); }

  std::vector<Boato> boatos; std::vector<std::string> numeros, tipos; std::vector<std::pair<std::string, std::string>> falas, ondeTipo;
  std::string diz, radio, ganhou, coisa, fonte, retorno;
  std::array<std::array<Vector2, CAMINHO>, N> pts{}; std::array<int, N> nPts{}, kPt{};
  // o atropelamento também vira boato: quem estava perto viu, conta nos encontros, e cada um troca do seu jeito
  std::string bVoce, bFez, bDia; std::array<std::string, 3> bQuantos;
  std::array<bool, N> sabeBatida{}; int lugarBatida = -1;
  Peds *rua = nullptr;
  std::array<int, N> ultimo{}; // corpo que acabou de sumir (a ambulância avisa logo depois)
  std::array<float, N> semCorpo{}, paradoHa{}, refX{}, refZ{}; std::array<unsigned, N> jaFalou{};
  std::array<Fila, N + 1> fila; std::array<std::array<char, 256>, N + 1> legBuf{}; std::array<const char *, N + 1> leg{};
  std::array<bool, N + 1> balaoNovo{}; std::array<float, N + 1> balaoSeg{};
  std::string bcDiz, bcFoi; Vector3 posBalcao{}; Voz::Jeito vozBalcao{'f', 1.f}; std::uint32_t pontoBalcao = 0; float calmaBalcao = 0; int vezBalcao = 0, novoNoMapa = -1; // novoNoMapa: o aviso sai quando o balão some
  int contraFase = 0, contraX = -1, contraC = -1; Fofoca::Versao contraV{};
  float velocidade = 1.6f, onibusDe = 260, velOnibus = 7.5f, ficaMin = 22, ficaMax = 48, tEncontro = 4, tHospital = 45, raio = 380, tProcura = 0;
  std::uint32_t rng = 7;
};
