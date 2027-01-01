#pragma once
#include "core/EventBus.hpp"
#include "game/Dialogo.hpp"
#include <array>
#include <string>
#include <vector>

struct lua_State;
class PlacesIndex;
class Guia;

/** O que cada carro da missão faz (game/Frota). */
enum class PapelCarro : unsigned char { NENHUM, ALVO, RIVAL, COMBOIO, AGRESSOR };

/** O que a missão precisa saber do jogo neste quadro (preenchido pelo laço, sem alocar). */
struct MissionCtx {
  float px = 0, pz = 0;        // jogador (ou carro, se dirigindo)
  bool dirigindo = false;
  int tipoCarro = -1;          // CarType do carro atual (ou -1 a pé)
  float vel = 0;               // m/s
  int procurado = 0;
  int corridasTaxi = 0;
  float fx = 0, fz = 1;        // para onde a câmera olha (os carros da missão nascem à frente ou atrás)
  bool voando = false; float altura = 0; // pilotando avião ou helicóptero · m acima do chão
  const void *carro = nullptr;           // qual veículo ele dirige (fuga com troca de carro)
  bool visto = false;                    // a polícia está vendo o jogador agora
  static constexpr int FROTA = 12; // carros da missão ao mesmo tempo (carreata de até 10 e dois que atacam)
  std::array<bool, FROTA> carroOk{}, carroChegou{}; // está na rua · chegou ao destino
  std::array<float, FROTA> carroX{}, carroZ{};
  bool trazido = false; float trazX = 0, trazZ = 0; // o veículo pedido por `traz` já está estacionado ali
  float dinheiro = 1e9f;       // quanto o jogador tem (comprar)
  int tecla = 0;               // 1/2 apertado neste quadro (escolha)
  bool e = false;              // E apertado neste quadro (pagar no caixa, passar a fala)
};

/** O que a missão pede ao jogo (lido pelo laço depois do update). */
struct MissionCmd {
  int setProcurado = -1;       // pôr N estrelas
  float dinheiro = 0;          // somar
  static constexpr int FIXO = -1, JOGADOR = -2; // `segue`: vai a um ponto · atrás do jogador · (≥ 0) atrás do carro dessa vaga
  /** Carro novo na vaga k: nasce na rua perto de (x,z) e vai para (paraX,paraZ) ou atrás de alguém. */
  struct Novo { PapelCarro papel = PapelCarro::NENHUM; int tipo = 0, cor = 0, segue = FIXO; float v = 14, x = 0, z = 0, paraX = 0, paraZ = 0; };
  std::array<Novo, MissionCtx::FROTA> novo{};
  std::array<bool, MissionCtx::FROTA> tirar{}, freio{}, muda{}; // muda: destino novo em paraX/paraZ
  std::array<float, MissionCtx::FROTA> paraX{}, paraZ{}, vel{}; // vel: m/s (0 = como está)
  bool removerTodos = false;
  int traz = -1;               // CarType de um veículo do jogador para estacionar perto dele
  bool usouE = false;          // a missão usou o E deste quadro (não entra em carro nem fala com NPC)
  float gestoX = 0, gestoZ = 0; // onde fica o balcão desse gesto
  int gesto = 0;               // 1 pegar no balcão, 2 pagar: começa neste quadro (o jogador estende a mão)
  bool travar = false;         // conversa com cena: o jogador fica parado
  const char *aviso = nullptr; // texto curto para o HUD (ex.: compra paga)
};

/**
 * Motor de missões orientado a EVENTOS, com os roteiros em LUA (data/missoes.lua).
 *  - cada etapa é um DADO (tipo + parâmetros) lido do Lua quando a etapa começa;
 *  - o C++ confere a condição a cada quadro (sem chamar o Lua: sem alocação no laço);
 *  - o Lua roda só nas transições e nos eventos do barramento (ao_iniciar, ao_evento, ao_concluir) e pode
 *    chamar jogo.hud / jogo.falhar / jogo.dinheiro / jogo.procurado / jogo.dano;
 *  - falhar volta ao último PONTO DE RETORNO (o começo da etapa, com o que o jogador tinha na mão e quem ia com ele);
 *  - DECISÕES (etapa `escolha`) ficam na tabela Lua `decisoes` e no jogo salvo: etapas, ligações e finais mudam por elas;
 *  - posições: lugares do Guia pelo PlacesIndex (dados do mapa em tempo de execução).
 */
class Missions {
public:
  /** Estado de cada missão, guardado aqui no gerenciador (nunca no código de um NPC). */
  enum class Estado : unsigned char { NAO_INICIADA, EM_ANDAMENTO, CONCLUIDA };
  static const char *nomeEstado(Estado e) { return e == Estado::CONCLUIDA ? "CONCLUIDA" : e == Estado::EM_ANDAMENTO ? "EM_ANDAMENTO" : "NAO_INICIADA"; }
  Missions(const Guia &g, const PlacesIndex &pi) : guia(g), places(pi) {}
  ~Missions();
  bool load(const std::string &path);
  void update(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus);
  void onEvent(const Event &e, MissionCmd &cmd);
  void pularEtapa(); // testes
  /** O jogador ficou dias internado: missão com prazo volta ao último ponto; as outras esperam. */
  void diasPassaram(EventBus<> &bus) { if (iniciada && !fim && pausa <= 0 && cur.prazo > 0) falhar("o prazo passou enquanto você estava internado", bus); }
  /** Ponto de jogo com nome (ex.: "caixa", "dom", "casa") que o roteiro usa como `lugar`. */
  void definirPonto(const char *id, float x, float z, bool irmao = false);
  struct Ponto { std::string id; float x, z; bool irmao = false; }; // irmao: outro caixa da mesma loja, onde também se paga
  /** Personagem da história (tabela `personagens` do roteiro): nome no diálogo e modelo 3D. */
  struct Personagem { std::string id, nome, modelo; };
  const std::vector<Personagem> &personagens() const { return elenco; }
  /** Conversa em cena (nullptr se não está conversando) e legenda durante a direção. */
  const Dialogo *cena() const { return conversa.ativo() ? &conversa : nullptr; }
  const Dialogo *legenda() const { return legendas.ativo() ? &legendas : nullptr; }
  const char *nomeDe(int quem) const { return quem < 0 || quem >= int(elenco.size()) ? "André" : elenco[std::size_t(quem)].nome.c_str(); }
  /** Encontro da etapa `falar`: quem espera, onde e olhando para onde; false se não há ou o lugar ainda não carregou. */
  bool encontro(float &x, float &z, float &rumo) const { if (!iniciada || pausa > 0 || cur.tipo != FALAR || !cur.fixo) return false; x = cur.ptX; z = cur.ptZ; rumo = cur.rumo; return true; }
  /** Personagens do encontro atual (o primeiro é o anfitrião). */
  const std::vector<int> &presentes() const { return cur.presentes; }
  /** Quem acompanha o jogador (a pé, atrás dele; de carro, dentro), ou -1. */
  int acompanhante() const { return passageiro >= 0 ? passageiro : fim ? parceiro : -1; }
  /** Objetos 3D da história. */
  enum Objeto : int { NENHUM, MALETA, SACOLA, CAIXA_UVA, ENVELOPE, MARMITA, NOTA, AGUA, AMOSTRA, VITRAL, MAPA, LONA, CONTRATO, GRAVADOR, CHAVE, N_OBJETOS };
  Objeto naMao() const { return item; }
  static constexpr int MAX_ITENS = 8;
  /** Objetos no chão da etapa `coletar`. */
  int itens(Objeto &tipo) const { tipo = cur.objeto; return iniciada && pausa <= 0 && cur.tipo == COLETAR && cur.fixo ? cur.n : 0; }
  bool itemNoChao(int k, float &x, float &z) const { x = itX[std::size_t(k)]; z = itZ[std::size_t(k)]; return !pego[std::size_t(k)]; }
  /** Etapa `voo`: pontos no céu, em volta do lugar (x, z e quanto acima do chão). `atual` = o próximo. */
  int pontosCeu(int &atual) const { atual = ponto; return iniciada && pausa <= 0 && cur.tipo == VOO && cur.fixo && ponto < cur.n ? cur.n : 0; }
  void pontoCeu(int k, float &x, float &z, float &alto) const { x = itX[std::size_t(k)]; z = itZ[std::size_t(k)]; alto = cur.alto; }
  /** Avião em fuga (etapa `voo` com `presa`): voa em volta do lugar e, passados os anéis, pousa e fica lá até a missão acabar. `alto`: m acima do chão. */
  struct Aviao { bool ha = false, noChao = false; float x = 0, z = 0, alto = 0, yaw = 0, tombo = 0; };
  const Aviao &aviao() const { return av; }
  /** Chuva que a missão pede (0..1), ou -1 (o tempo de sempre). */
  float chuva() const { return iniciada ? chuvaMissao : -1.f; }
  /** Mesa posta no encontro atual: quem está presente senta em volta (o anfitrião fica de pé). */
  bool mesa() const { return iniciada && pausa <= 0 && cur.tipo == FALAR && cur.mesa && cur.fixo; }
  /** A missão empresta o avião da escola de voo? */
  bool emprestaAviao() const { return iniciada && pausa <= 0 && cur.tipo == VOO; }
  /** A fuga atual pede outro carro (e ele ainda não trocou). */
  bool pedeTroca() const { return iniciada && pausa <= 0 && cur.tipo == FUGIR && cur.troca && !trocou; }
  /** O marcador atual é uma pessoa ou um objeto (seta em cima, em vez da coluna de luz de perto)? */
  bool marcadorPequeno() const { return iniciada && pausa <= 0 && (cur.tipo == FALAR || cur.tipo == COLETAR); }
  /** Quem acha um ponto de rua a ~`dist` m de (x,z) (etapas com `distancia`): o jogo liga na malha viária. */
  bool (*pontoNaRua)(void *ud, float x, float z, float dist, float &ox, float &oz) = nullptr;
  void *pontoUd = nullptr;
  /** Calçada mais perto de (x,z), a até `maxDist` m, e o rumo de quem olha para a rua (onde os personagens esperam). */
  bool (*pontoNaCalcada)(void *ud, float x, float z, float maxDist, float &ox, float &oz, float &rumo) = nullptr;
  /** Ponto a pé mais perto de (x,z) onde não há calçada (trilha da serra): na beira do caminho ou, sem caminho, o próprio chão. false = o mapa dali ainda não chegou. */
  bool (*pontoNaTrilha)(void *ud, float x, float z, float maxDist, float &ox, float &oz, float &rumo) = nullptr;
  /** Terreno plano e vazio perto de (x, z): onde o avião em fuga desce. */
  bool (*terrenoLivre)(void *, float x, float z, float &ox, float &oz, float &rumo) = nullptr; void *terrenoUd = nullptr;
  /** Decisão guardada da missão `idm` (1, 2...) ou 0. */
  int decisao(const char *idm) const;
  /** Id da missão m no roteiro ("" se não existe) e o índice de um id (-1 se não existe): é o que vai no jogo salvo. */
  const char *id(int m) const { return m >= 0 && m < int(ids.size()) ? ids[std::size_t(m)].c_str() : ""; }
  int indice(const char *idm) const { for (std::size_t i = 0; i < ids.size(); ++i) if (ids[i] == idm) return int(i); return -1; }
  /** Jogo salvo antigo (só o número): a missão equivalente no roteiro atual (tabela `ordem_antiga`). */
  int deSaveAntigo(int m) const { return m < 0 ? 0 : m < int(antigos.size()) ? std::max(0, indice(antigos[std::size_t(m)].c_str())) : nMissoes; }
  /** Decisões já tomadas, para o jogo salvo ("na_cola:2,segunda_lista:1"; vazio = nenhuma), e a volta delas (antes de comecarEm). */
  const std::string &decisoes() const { return decid; }
  void definirDecisoes(const std::string &s);
  /** Página do diário: título e o que aconteceu (conforme as decisões). Lê o roteiro e aloca: só com o jogo parado. */
  void diario(int m, std::string &tituloM, std::string &resumo);
  /** Começa na missão m (jogo salvo). */
  void comecarEm(int m);
  /** Estado da missão m (0..total-1). */
  Estado estado(int m) const { return m >= 0 && m < int(estados.size()) ? estados[std::size_t(m)] : Estado::NAO_INICIADA; }
  // ---- para o HUD ----
  const char *titulo() const;
  const char *objetivo() const { return objBuf; }
  /** "[E] Pagar…" quando o E de agora é da missão (nullptr = não é): vai para o aviso no meio da tela e passa na frente das outras ações. */
  const char *dica() const { return acao_ ? objBuf : nullptr; }
  const char *ligacaoDe() const { return ligDe.c_str(); }
  const char *ligacaoTexto() const { return ligTx.c_str(); }
  float ligacaoT = 0;              // segundos restantes da caixa de ligação
  bool marcador(float &x, float &z) const;
  /** Já pegou a mercadoria no balcão e ainda não terminou de pagar? */
  bool comMercadoria() const { return iniciada && cur.tipo == COMPRAR && pegou; }
  bool terminou() const { return fim; }
  static constexpr float TELA_FINAL_S = 40.f;
  bool telaFinal() const { return fim && telaFinalT > 0; } // os números da partida, por um tempo; depois a tela fica livre
  /** Opções da etapa de escolha (vazio se a etapa atual não for escolha). */
  const std::vector<std::string> &opcoes() const { static const std::vector<std::string> vazio; return iniciada && pausa <= 0 && cur.tipo == ESCOLHA ? cur.opcoes : vazio; }
  bool emPausa() const { return pausa > 0; }
  bool mudou = false; // trocou de etapa/missão neste quadro (leu o roteiro: o teste de memória ignora este quadro)
  int missao() const { return mi; }
  /** Tipo da etapa atual: 0 entrar 1 ir 2 esperar 3 corrida 4 perseguir 5 fugir 6 taxi 7 escolha 8 fim 9 nada 10 comprar
   *  11 falar 12 coletar 13 seguir 14 escoltar 15 despistar 16 voo. */
  int tipoEtapa() const { return iniciada && pausa <= 0 ? int(cur.tipo) : 9; }
  /** CarType que a etapa `entrar_carro` exige, ou -1 (qualquer um). */
  int pedeCarro() const { return cur.veiculo; }
  bool pedeAPe() const { return cur.aPe; }
  float raioChegada() const { return cur.raio; } // m
  int total() const { return nMissoes; }
  int etapa() const { return si; }
  // estatísticas (tela final)
  int batidas = 0, atropelamentos = 0, prisoes = 0, falhas = 0;
  float tempoTotal = 0, ganho = 0;
private:
  enum Tipo { ENTRAR, IR, ESPERAR, CORRIDA, PERSEGUIR, FUGIR, TAXI, ESCOLHA, FIM, NADA, COMPRAR, FALAR, COLETAR, SEGUIR, ESCOLTAR, DESPISTAR, VOO };
  struct Etapa {
    Tipo tipo = NADA; std::string texto, carro; std::vector<int> lugares; float prazo = 0, raio = 18, segundos = 0, carga = 0;
    int estrelas = 0, corridas = 0; std::vector<std::string> opcoes;
    std::string pega; // comprar: ponto do balcão onde se pega a mercadoria antes de ir ao caixa
    float distancia = 0, custo = 0; bool aPe = false;   // ponto a N m pela rua · preço da compra · só a pé
    bool temPonto = false; float ptX = 0, ptZ = 0;      // ponto sorteado na rua (distancia)
    bool fixo = false; float rumo = 0;                  // falar/coletar: posição final já achada na calçada
    int com = -1; std::vector<Fala> falas, conversa; std::vector<int> presentes; // falar · legenda durante a etapa
    bool embarca = false, desce = false, tira = false, aqui = false;  // quem conversou passa a acompanhar · desembarca · entrega o objeto
    Objeto objeto = NENHUM, da = NENHUM; int n = 0;     // coletar · objeto recebido na conversa
    float min = 0, max = 0;                             // seguir: distância permitida (m) · despistar: longe o bastante
    int veiculo = -1; std::string nome; float v = 0;    // CarType, como chamá-lo nos avisos e velocidade (m/s) do carro da etapa
    bool traz = false;                                  // entrar_carro: o veículo vem estacionado para perto
    int rivais = 0, agressores = 0;                     // corrida · escoltar e despistar
    bool freia = false, troca = false, trilha = false;  // corrida: o rival para antes da chegada · fugir: só trocando de carro · falar e coletar: sem calçada
    float alto = 0;                                     // voo: m acima do chão
    bool presa = false, mesa = false;                   // voo: atrás de um avião em fuga · falar: mesa do café no lugar
    std::vector<int> fila;                              // escoltar: CarType de cada veículo (senão, todos `carro`)
  };
  void startMissao(MissionCmd &cmd, EventBus<> &bus);
  void startEtapa(MissionCmd &cmd, EventBus<> &bus);
  void concluirEtapa(MissionCmd &cmd, EventBus<> &bus);
  void falhar(const char *motivo, EventBus<> &bus);
  bool vale(int etapa);  // a condição `se` da etapa (sem condição: vale)
  void lerDecisoes();    // tabela Lua → `decid` e o parceiro do modo livre
  void lerEtapa();
  void callLua(const char *fn, const char *ev = nullptr, float a = 0, float b = 0);
  bool pos(int lugar, float &x, float &z) const;
  bool destino(float &x, float &z) const; // 1º lugar da etapa ou o ponto sorteado
  void lerFalas(const char *campo, std::vector<Fala> &v);
  int personagem(const std::string &idp) const { for (std::size_t i = 0; i < elenco.size(); ++i) if (elenco[i].id == idp) return int(i); return -1; }
  static constexpr float PERTO_M = 120.f; // encontro mais perto que isto: calçada em volta do jogador, não uma esquina longe
  /** A `distancia` desta etapa é um ponto sorteado na malha viária? */
  bool naRua() const { return !cur.trilha && cur.tipo != COLETAR && cur.tipo != VOO && !(cur.tipo == FALAR && cur.distancia <= PERTO_M); }
  void localizarEncontro(const MissionCtx &c);
  void localizarNaTrilha(const MissionCtx &c);
  void atualizarVoo(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus, const char *tempo);
  void moverAviao(const MissionCtx &c, float dt);
  void campo(const char *nome); // deixa na pilha o campo da etapa; função no roteiro = o valor que ela devolve
  Aviao av; float avA = 0, avCx = 0, avCz = 0, chuvaMissao = -1;     // ângulo e centro da volta
  float pousoT = -1, pousoS = 0, pX0 = 0, pZ0 = 0, pA0 = 0, pX = 0, pZ = 0, pYaw = 0; // pouso: relógio e duração (s) · de onde vem · onde toca e o rumo da pista
  void atualizarTroca(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus, const char *tempo); // fugir trocando de carro
  // ---- carros da missão (MissoesCarros.cpp) ----
  enum class Carro { VIVO, PEDIR, ESPERA, SUMIU };
  Carro situacao(int k, const MissionCtx &c, float dt); // PEDIR: hora de (tentar) pôr na rua
  void atualizarCorrida(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus, const char *tempo);
  void atualizarFuga(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus, const char *tempo);    // perseguir e seguir
  void atualizarEscolta(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus, const char *tempo);
  void atualizarDespiste(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus, const char *tempo);
  float restoCorrida(int p, float x, float z) const;    // metros em linha reta até o fim, passando pelos pontos que faltam
  static constexpr std::size_t FROTA = std::size_t(MissionCtx::FROTA);
  std::array<bool, FROTA> visto{}, feito{};             // já apareceu na rua · este já chegou ou desistiu
  std::array<float, FROTA> pedT{}, cX{}, cZ{}, fecha{}; // próxima tentativa · última posição · s que o jogador já fechou o agressor
  std::array<int, FROTA> rPonto{};                      // corrida: próximo ponto de cada rival
  float vida = 100, longe = 0, ondaT = 0; int restam = 0; bool largou = false, limpar = false, trocou = false; const void *marcado = nullptr; // marcado: o carro que a polícia procura
  std::vector<Personagem> elenco;
  std::vector<std::string> ids, antigos;
  Dialogo conversa, legendas;
  std::vector<Fala> textoLegenda; // cópia: a legenda continua mesmo se a etapa acabar antes
  bool pegou = false; float pagando = 0; // comprar: já pegou no balcão · s que faltam da cena do caixa
  bool falou = false;
  float encX = 0, encZ = 0, encRumo = 0; // último encontro (etapa seguinte com `aqui = true`)
  int passageiro = -1;
  int parceiro = -1;     // quem anda com o André no modo livre (decisão da história)
  Objeto item = NENHUM;
  struct Retorno { int si = 0, passageiro = -1; Objeto item = NENHUM; bool entrar = false; } retorno; bool voltar = false; // onde recomeça quem falha
  std::string decid;
  std::array<float, MAX_ITENS> itX{}, itZ{};
  std::array<bool, MAX_ITENS> pego{};
  int nPegos = 0;
  std::vector<Ponto> pontos;
  std::vector<Estado> estados; // um por missão
  void marcar(int m, Estado e); // muda o estado e registra no log
  float ultX = 0, ultZ = 0; // última posição do jogador (para sortear pontos a N m)
  static int l_hud(lua_State *L); static int l_ligacao(lua_State *L); static int l_falhar(lua_State *L);
  static int l_dinheiro(lua_State *L); static int l_procurado(lua_State *L); static int l_dano(lua_State *L); static int l_item(lua_State *L);
  const Guia &guia;
  const PlacesIndex &places;
  lua_State *L = nullptr;
  int nMissoes = 0, mi = 0, si = 0;
  Etapa cur;
  std::string tit, ligDe, ligTx, falha;
  char objBuf[192] = ""; bool acao_ = false;
  float t = 0, hold = 0, dano = 0, pausa = 0;
  int ponto = 0, corridas0 = 0;
  float telaFinalT = 0; bool fim = false, iniciada = false, falhou = false, concluir = false;
  float dinheiroPendente = 0; int procuradoPendente = -1; // pedidos feitos de dentro do Lua
  static Missions *self; // as funções do Lua chegam aqui (uma instância por jogo)
};
