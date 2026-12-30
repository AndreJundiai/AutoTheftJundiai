#pragma once
#include "game/Ambientes.hpp"
#include "game/Campo.hpp"
#include "game/CarModels.hpp"
#include "game/EnterExit.hpp"
#include "game/Guia.hpp"
#include "game/Hospital.hpp"
#include "game/Parede.hpp"
#include "game/Quedas.hpp"
#include "game/Voo.hpp"
#include "ai/Traffic.hpp"
#include "audio/Som.hpp"
#include "render/Hud.hpp"
#include <array>
#include <string>
#include <vector>
class PlacesIndex; class TravelManager;
/**
 * AEROPORTO: o terminal (gente, painel de voos, check-in, raio-X, embarque, esteira), a viagem de avião com cena do voo, a pilotagem do avião e do
 * helicóptero do hangar (compra ou aula) e os três trabalhos. Onde fica: o aeroporto do mapa. Textos, preços e destinos: data/aeroporto.json.
 * O pátio e os aviões que voam sozinhos são de game/Campo; a física de pilotar, de game/Voo.
 */
class Aeroporto {
public:
  static constexpr int PORTA = 7; enum Dono : int { P_PASSAGEM = 5, P_HANGAR, P_LOJA, P_TRABALHO, P_VIAGEM, P_ROTA = 41 };
  enum Trabalho : int { SEM, BAGAGEM, CARGA_IDA, CARGA_VOLTA }; enum Viagem : int { V_NADA, V_CENA /* escurecendo para a cena */, V_VOANDO, V_CHEGADA /* escurecendo para o destino */ };
  /** O que o aeroporto mexe além do que está em Vivo. */
  struct Mundo { Wanted &w; EnterExit &ee; const Guia &guia; const PlacesIndex &idx; Hospital &hosp; const Streamer *mapa; };
  Campo campo; Voo voo;
  bool carregar(const std::string &json); void criar(const Shader &mundo); void descarregar(Physics &phys);
  const std::vector<std::string> &procurarNomes() const { return busca; } int lugarNoIndice = -1;
  // na rua, uma vez por segundo
  void achar(float px, float pz, float ancX, float ancZ, const PlacesIndex &idx, const Streamer &mapa, const RoadGraph &g, Physics &phys, Portas &portas);
  bool achou() const { return l.ok; } const Parede::Lugar &onde() const { return l; }
  Moldura moldura() const { return Salas::moldura(l.x, l.z, l.yaw); } float piso() const { return l.y + 0.05f; } float aberta = 0; // portas de vidro que correm: 0 fechadas, 1 abertas
  /** Todo quadro, dentro ou fora. */
  void update(float dt, FrameInput &in, Vivo &v, Mundo &m);
  void desenharRua(const Camera3D &cam, const Font &f, const Material &carro, float noite, float tempo) const; void desenharDentro(const Salas &s, Multidao *md) const;
  // dentro
  /** A sala foi montada atrás da porta: chega a gente. */ void montou(Vivo &v); void entrou(Vivo &v); void saiu(Vivo &v); bool acao(int a, Vivo &v, Mundo &m); void painelVoos(float dt, const Hud::Fontes &f, const Vivo &v); const Texture2D *imagem() const { return &tela.texture; }
  void escolha(int op, Vivo &v, Mundo &m);
  const char *dica(const Vivo &v, const Mundo &m) const;
  /** Tela preta da viagem: true = foi com ela. */
  bool telaPreta(Vivo &v, Mundo &m); void clareou();
  bool viajando() const { return viagem != V_NADA; }
  void hud(const Hud::Fontes &f, float W, float H, bool toque) const;
  /** Destino do trabalho de carga. */
  bool marcador(float &x, float &z) const;
  std::array<bool, 16> semVaga{}; // carro parado que ficaria na frente de uma porta
  // ---- viagem para outra cidade (viagem/TravelManager): o balcão vende, o voo é daqui, e o laço do jogo troca o mundo de lugar quando `trocouDeCidade`
  void ligar(TravelManager &t) { tm = &t; }
  /** O jogador está em outra cidade (`nome` do aeroporto de lá) ou de volta a Jundiaí (vazio): terminal e pista são procurados de novo. */
  void mudar(const std::string &nome, Physics &phys, Portas &portas); bool foraDeCasa = false;
  // ---- na própria aeronave: do ar, escolhe outra cidade do Brasil (ou volta para Jundiaí) e chega voando
  bool podeRota(const Vivo &v, const Mundo &m) const; void pedirRota(Vivo &v, Mundo &m); bool listaBrasil = false; // listaBrasil: a lista pedida é a do piloto
  // ---- voo contínuo: ele pilota o tempo todo; a cidade é criada durante o voo, as nuvens fecham, o mundo troca lá dentro e elas abrem com a outra cidade à frente
  enum Rota : int { R_NADA, R_CAMINHO, R_ENTRANDO, R_DENTRO, R_SAINDO }; int etapaRota = R_NADA; float nuvem = 0; // 0 céu limpo .. 1 só se vê a aeronave
  bool nasNuvens() const { return etapaRota == R_ENTRANDO || etapaRota == R_DENTRO; } bool trocaNoAr = false; // o jogo lê e limpa: hora de trocar o mundo, sem tela preta
  /** O mundo já é o da outra cidade: põe a aeronave antes do aeroporto (x, z), apontada para ele. */ void chegouNoAr(float x, float z, Vivo &v);
  /** Depois de tudo na cena 3D: as nuvens em volta e, por cima delas, a aeronave. */ void desenharNuvens(const Camera3D &cam, Vector3 horizonte, float noite, float t) const;
  bool rota = false; // podeRota no último quadro (HUD e botões de toque)
  float combustivel(int cidade) const;
  bool pedeLista = false, trocouDeCidade = false; // o jogo lê e limpa: abrir a lista de cidades · tela preta, desembarcou em outra cidade
  /** Destino tocado na lista: mostra aeroporto, distância e preço e pede a confirmação. */
  void confirmar(int cidade, Vivo &v);
  bool temPassagem() const;
  void chamarTaxi() { trazTaxi = taxista = true; } bool tirarTaxi() { const bool q = trazTaxi; trazTaxi = false; return q; } bool taxista = false; // o jogo traz um táxi de verdade para a porta e liga o taxímetro
  Vector3 vagaDoTaxi(float &yaw) const { yaw = l.yaw + PI * 0.5f; const float z = l.calcada + 2.7f, u = -1.5f; return {l.x + std::cos(l.yaw) * u + std::sin(l.yaw) * z, l.y, l.z - std::sin(l.yaw) * u + std::cos(l.yaw) * z}; }
  // salvo
  int liberado = 0 /* 1 avião, 2 helicóptero */, passagem = -1; const char *nomePassagem() const;
  int aulas = 0, aulasGratis = 2; // aulas de voo já feitas (conta até as grátis, que são de qualquer aeronave)
  float precoAula() const { return aulas < aulasGratis ? 0.f : pAula; }
  /** Licenças e aulas num número só, para o jogo salvo (arquivo de antes: só licenças). */
  int vooSalvo() const { return liberado | aulas << 4; } void abrirVoo(int q) { liberado = q & 3; aulas = std::clamp(q >> 4, 0, 99); }
  void horaDoVoo(const Vivo &v, int k, int &h, int &min) const { const int t = (int((float(v.dia) * 24.f + v.hora) * 60.f) / cada + 1 + k) * cada; h = t / 60 % 24; min = t % 60; }
  int trabalho = SEM, entregues = 0, cargas = 0, viagens = 0, avisos = 0; float pistaT = 0; bool aula = false; // avisos: invasões da pista
  bool emprestado = false; // uma missão empresta as aeronaves do hangar (o jogo diz a cada quadro)
  bool livre(int k) const { return emprestado || (liberado >> k & 1); }
  const std::string &missaoLibera() const { return missaoAviao; } // concluída, o avião fica liberado
  Choque queda; bool trocouRoupa = false, caiu = false; // o jogo lê e limpa
  bool revistado = false, carregando = false; int alvo = -1;
private:
  struct Destino { std::string lugar, nome; float preco = 0, horas = 0.5f; int guia = -1; };
  struct Nave { Vector3 p{}; float yaw = 0; bool fora = false; }; // onde ficou parada, se não está na vaga
  TravelManager *tm = nullptr; int querIr = -1, falou = 0; void balcao(Vivo &v, Mundo &m);
  std::string nm = "Aeroporto", nmDaqui, missaoAviao; std::vector<std::string> busca, outros, cargaLugares; std::vector<Destino> destinos; std::array<std::vector<std::string>, 5> falas; int cada = 30;
  float pAviao = 2500, pHeli = 3800, pAula = 180, pLanche = 14, pSuco = 9, pCamiseta = 45, gMala = 14, gBonus = 40, gCarga = 260;
  Parede::Lugar l; int tentativas = 0; float esperou = 0, ax = 0, az = 0; bool procurou = false, trazTaxi = false; JPH::BodyID corpos; Mesh fachada{}, folha{}, malinha[3]{}; Material mat{}; RenderTexture2D tela{}; float tTela = 0;
  std::array<Nave, 2> naves{}; int noHangar = 0; // em qual aeronave o painel foi aberto
  int viagem = V_NADA, destino = -1; float tCena = 0, tFila = 0, tAtrasado = 12, tFala = 3, tempo = 0, tAlvo = 0, cargaX = 0, cargaZ = 0; int malaCor = 0, ultimoVoo = -1, vez = 0; Vector3 ondeEsta{}; const char *cargaNome = "";
  Vector3 lugarDa(int k, float &yaw) const; int navePerto(const Vivo &v) const; void decolar(int k, Vivo &v, Mundo &m); void largar(Vivo &v, Mundo &m); void gente(float dt, Vivo &v); int postoLivre(const Salas &s, std::uint8_t papel) const; int chamar(Salas &s, std::uint8_t onde, std::uint8_t papel, int modelo, bool mala); void falar(Salas &s, int i, int tipo, float seg); void embarcar(Vivo &v, Mundo &m);
  float tRota = 0, ancoraX = 0, ancoraZ = 0; bool noLugar = false; Texture2D fofo{}; void seguirRota(float dt, Vivo &v, Mundo &m); void largarRota(Vivo &v, const char *porque); void relogio(float horas, Vivo &v) const; void partir(int cidade, Vivo &v, Mundo &m);
  static bool tira(Vivo &v, float valor) { if (v.dinheiro < valor) return false; v.dinheiro -= valor; Som::dinheiro(false); return true; }
};
