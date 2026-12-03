#pragma once
#include "core/EventBus.hpp"
#include <string>
#include <vector>

struct lua_State;
class PlacesIndex;
class Guia;

/** O que a missão precisa saber do jogo neste quadro (preenchido pelo laço, sem alocar). */
struct MissionCtx {
  float px = 0, pz = 0;        // jogador (ou carro, se dirigindo)
  bool dirigindo = false;
  int tipoCarro = -1;          // CarType do carro atual (ou -1 a pé)
  float vel = 0;               // m/s
  int procurado = 0;
  int corridasTaxi = 0;
  int alvoIdx = -1;            // carro alvo da perseguição (no trânsito), ou -1
  float alvoX = 0, alvoZ = 0;
  bool alvoChegou = false;     // o alvo chegou ao destino
  int tecla = 0;               // 1/2 apertado neste quadro (escolha)
};

/** O que a missão pede ao jogo (lido pelo laço depois do update). */
struct MissionCmd {
  int setProcurado = -1;       // pôr N estrelas
  float dinheiro = 0;          // somar
  bool spawnAlvo = false; float alvoDeX = 0, alvoDeZ = 0, alvoAteX = 0, alvoAteZ = 0;
  bool removerAlvo = false, freioAlvo = false;
};

/**
 * Motor de missões orientado a EVENTOS, com os roteiros em LUA (data/missoes.lua).
 *  - cada etapa é um DADO (tipo + parâmetros) lido do Lua quando a etapa começa;
 *  - o C++ confere a condição a cada quadro (sem chamar o Lua: sem alocação no laço);
 *  - o Lua roda só nas transições e nos eventos do barramento (ao_iniciar, ao_evento, ao_concluir) e pode
 *    chamar jogo.hud / jogo.falhar / jogo.dinheiro / jogo.procurado / jogo.dano;
 *  - posições: lugares do Guia pelo PlacesIndex (dados do mapa em tempo de execução).
 */
class Missions {
public:
  Missions(const Guia &g, const PlacesIndex &pi) : guia(g), places(pi) {}
  ~Missions();
  bool load(const std::string &path);
  void update(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus);
  void onEvent(const Event &e, MissionCmd &cmd);
  void pularEtapa(); // testes
  /** Começa na missão m (jogo salvo). */
  void comecarEm(int m) { if (m >= 0 && m < nMissoes) { mi = m; iniciada = false; pausa = 1; } if (m >= nMissoes) fim = true; }
  // ---- para o HUD ----
  const char *titulo() const;
  const char *objetivo() const { return objBuf; }
  const char *ligacaoDe() const { return ligDe.c_str(); }
  const char *ligacaoTexto() const { return ligTx.c_str(); }
  float ligacaoT = 0;              // segundos restantes da caixa de ligação
  bool marcador(float &x, float &z) const; // destino atual (GPS)
  bool terminou() const { return fim; }
  /** Opções da etapa de escolha (vazio se a etapa atual não for escolha). */
  const std::vector<std::string> &opcoes() const { static const std::vector<std::string> vazio; return iniciada && pausa <= 0 && cur.tipo == ESCOLHA ? cur.opcoes : vazio; }
  bool emPausa() const { return pausa > 0; }
  bool mudou = false; // trocou de etapa/missão neste quadro (leu o roteiro: o teste de memória ignora este quadro)
  int missao() const { return mi; }
  /** Tipo da etapa atual: 0 entrar 1 ir 2 esperar 3 corrida 4 perseguir 5 fugir 6 taxi 7 escolha 8 fim 9 nada. */
  int tipoEtapa() const { return iniciada && pausa <= 0 ? int(cur.tipo) : 9; }
  bool pedeTaxi() const { return cur.carro == "taxi"; }
  int total() const { return nMissoes; }
  int etapa() const { return si; }
  // estatísticas (tela final)
  int batidas = 0, atropelamentos = 0, prisoes = 0;
  float tempoTotal = 0, ganho = 0;
private:
  enum Tipo { ENTRAR, IR, ESPERAR, CORRIDA, PERSEGUIR, FUGIR, TAXI, ESCOLHA, FIM, NADA };
  struct Etapa {
    Tipo tipo = NADA; std::string texto, carro; std::vector<int> lugares; float prazo = 0, raio = 18, segundos = 0, carga = 0;
    int estrelas = 0, corridas = 0; std::vector<std::string> opcoes;
  };
  void startMissao(MissionCmd &cmd, EventBus<> &bus);
  void startEtapa(MissionCmd &cmd, EventBus<> &bus);
  void concluirEtapa(MissionCmd &cmd, EventBus<> &bus);
  void falhar(const char *motivo, EventBus<> &bus);
  void lerEtapa();
  void callLua(const char *fn, const char *ev = nullptr, float a = 0, float b = 0);
  bool pos(int lugar, float &x, float &z) const;
  static int l_hud(lua_State *L); static int l_ligacao(lua_State *L); static int l_falhar(lua_State *L);
  static int l_dinheiro(lua_State *L); static int l_procurado(lua_State *L); static int l_dano(lua_State *L);
  const Guia &guia;
  const PlacesIndex &places;
  lua_State *L = nullptr;
  int nMissoes = 0, mi = 0, si = 0;
  Etapa cur;
  std::string tit, ligDe, ligTx, falha;
  char objBuf[192] = "";
  float t = 0, hold = 0, dano = 0, pausa = 0;
  int ponto = 0, corridas0 = 0;
  bool fim = false, iniciada = false, falhou = false, concluir = false, alvoPedido = false;
  float dinheiroPendente = 0; int procuradoPendente = -1; // pedidos feitos de dentro do Lua
  static Missions *self; // as funções do Lua chegam aqui (uma instância por jogo)
};
