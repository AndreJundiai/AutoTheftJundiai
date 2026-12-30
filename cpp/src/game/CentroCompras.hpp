#pragma once
#include "audio/Tocador.hpp"
#include "game/Ambientes.hpp"
#include "game/Estacionamento.hpp"
#include "game/Brincadeiras.hpp"
#include "game/Festas.hpp"
#include "game/SalaCinema.hpp"
#include "world/PlantaShopping.hpp"
#include <array>
#include <memory>
#include <string>
class Streamer; class Multidao;
/**
 * VIDA DENTRO DOS SHOPPINGS, no próprio prédio do mapa (map/Shopping ergue, world/PlantaShopping monta por dentro): entra-se andando pela porta,
 * sem tela preta e com a cidade viva lá fora. Aqui ficam as portas, a escada rolante, o público que muda com a hora, a limpeza, os guardas (avisam,
 * acompanham, expulsam), as compras e a comida (pedido, senha, bandeja, mesa). Lojas, preços e falas: data/shoppings.json.
 */
class CentroCompras {
public:
  enum Dono : int { P_BALCAO = 30, P_MONTAR, P_MAPA, P_ELEVADOR = 39 };
  static constexpr bool dono(int painel) { return painel >= P_BALCAO && painel <= Estacionamento::P_MANOBRISTA; }
  enum Pedido : int { SEM, FAZENDO, PRONTO, BANDEJA, COMENDO, MESA /* esperando o bip tocar */ };
  static constexpr float PRAZO = 14.f; // s para sair andando depois de expulso
  SalaCinema cine; Brincadeiras brinca; Festas festa; std::array<Estacionamento, 2> patios; /* um por shopping */ Estacionamento &patio() { return patios[std::size_t(qPatio)]; } const Estacionamento &patio() const { return patios[std::size_t(qPatio)]; } // o mais perto do jogador
  /** Os dois estacionamentos, e o que eles pedem: polícia, táxi, elevador. */
  void estacionar(float dt, Vivo &v, Vehicle *const *cars, int n, int dirige, const Vector3 &olho, bool fraco); bool pedeTaxi = false;
  /** Este ponto está na garagem embaixo de um shopping? `y`: altura do piso dela ali. */
  bool naGaragem(const Vector3 &p, float *y = nullptr) const; /** Onde o carro ficou (nulo = em nenhum shopping). */ const char *vagaDoCarro(int carro) const { for (const Estacionamento &e : patios) if (e.ok() && e.carro >= 0 && e.carro == carro && *e.nomeDaVaga()) return e.nomeDaVaga(); return nullptr; }
  float movimento(int q, const Vivo &v) const /* 0..1 */; float almoco(int dia) const { return dia == diaAlmoco ? gastoAlmoco : 0.f; } // R$ em comida hoje, de segunda a sexta, das 12h às 14h
  DadosShopping dados; Salas gente; // só as pessoas: a planta é do mapa
  bool carregar(const std::string &arquivo, const std::string &pastaCinema, bool cache); void criar(const Shader &mundo, Multidao *md, const std::string &pastaSom, const std::string &pastaCinema); void descarregar(Physics &phys);
  /** Uma vez por segundo: os shoppings que o mapa já montou. */
  void achar(const Streamer &mapa, Physics &phys);
  /** `estrelas`: nível de procurado; `limite`: pessoas ao mesmo tempo (aparelho fraco). Pode zerar o andar de `in` (sentado). */
  void update(float dt, FrameInput &in, Vivo &v, bool aPe, int estrelas, int limite, bool celular = false, int linhasFilme = 360);
  /** E lá dentro. true = tratou aqui. */
  bool acao(Vivo &v); void escolha(int op, Vivo &v);
  /** Câmera e tela próprias: na poltrona do cinema ou numa brincadeira. */
  bool telaPropria() const { return cine.assistindo || brinca.jogando(); } void camera(Camera3D &cam) const { if (cine.assistindo) cine.camera(cam); else brinca.camera(cam); }
  void hud(const Hud::Fontes &f, float W, float H, bool toque) const { if (cine.assistindo) cine.hud(f, W, H, toque); else brinca.hud(f, W, H, toque); } bool escondeJogador() const { return cine.assistindo || brinca.primeiraPessoa(); }
  /** Com o mundo já desenhado: portas, escada rolante, gente e placas. Quem chama acende a luz de dentro. */
  void desenhar(const Camera3D &cam, const Font &fonte, const Player &pl);
  const char *dica(const Vector3 &jogador) const; float luz(const Vector3 &camera, int dia, float hora) const; // da câmera lá dentro: 1 = acesa
  bool atende(int centro, const Vivo &v) const; bool aberto(int centro, int dia, float hora) const; static bool domingo(int dia) { return (dia - 1) % 7 == 6; } static bool sabado(int dia) { return (dia - 1) % 7 == 5; } // o dia 1 do jogo é segunda
  /** Este ponto está dentro de um shopping? (chuva, som, luz) */
  bool abriga(const Vector3 &p) const; bool contem(int q, const Vector3 &p) const;
  const char *nome() const { return dentro ? dados.centro[std::size_t(centro)].nome.c_str() : nullptr; } const char *nomeAndar() const { return dados.centro[std::size_t(centro)].andares[std::size_t(andar)].nome.c_str(); }
  // o jogo lê e limpa. pedeLevar: escurece um instante e chama `chegar` (elevador, ou o guarda levando à porta)
  bool pedeLevar = false, pedeRoupa = false; int estrela = 0; void chegar(Vivo &v);
  /** Atividade paga (karaokê, esteira, barbeiro…): o corpo fica preso ao lugar dela até acabar; andar interrompe. */
  struct Fazendo { float falta = 0, fala = 0, passo = 0; int tipo = 0; DadosShopping::Item item; Vector3 volta{}; } faz; bool fazendo() const { return faz.falta > 0; } int feitas = 0; int treinou = 0; /* acabou o treino: 1 fôlego, 2 força (o laço lê e zera) */ bool erguendo() const { return std::fmod(faz.passo, 2.f) > 0.5f && std::fmod(faz.passo, 2.f) < 1.5f; } /* no ritmo da bolinha (Treino) */ int treinando() const { return faz.falta > 0 ? faz.item.treino : 0; }
  bool dentro = false, ativo = false, sentado = false, coroa = false; int centro = 1, andar = 0, presentes = 0; float rapido = 0 /* s correndo mais */, perfume = 0 /* min do jogo cheirando bem */;
  // para os testes
  int pedido = SEM, nivel = 0 /* 0 tranquilo, 1 avisado, 2 acompanhado, 3 expulso */, vendas = 0, visitas = 0;
  struct Lugar { bool ok = false; float x = 0, y = 0, z = 0, yaw = 0; Moldura f{}; std::shared_ptr<const Planta> planta; }; std::array<Lugar, 2> lugar; // a porta e a moldura da planta
  struct Local { float u, v, y; }; Local local(int q, const Vector3 &p) const; bool portaFechada(int q) const { return barreira[std::size_t(q)].fechada; }
  std::array<float, 2> expulsoAte{}; // relógio do jogo (h) até quando não entra
  std::string salvo() const; void abrir(const std::string &t);
private:
  static constexpr float ROLANTE_POR_S = 0.87f / PlantaShopping::DEGRAU; // degraus por segundo
  enum Rumo : std::uint8_t { PASSEIA, SAINDO }; // só o público
  struct Barreira { JPH::BodyID corpo; bool fechada = false; float x = 0, y = 0, z = 0, abre = 0, desce = 0, disse = 0; }; std::array<Barreira, 2> barreira, descida; /* grade da porta e a da escada, na garagem */ int qPatio = 1, procura = 0 /* estrelas */;
  std::array<std::uint8_t, Salas::N> rumo{}; std::array<float, Salas::N> fica{};
  float correndo = 0, calmo = 0, tPedido = 0, tFala = 4, tSom = 25, tChega = 0, tProvoca = 9, tGuarda = 0, tempo = 0, comeu = 0, vidaComida = 0, fechou = 0; int senha = 41, escolhas[3]{}, passo = 0, diaRaspou = -1, diaVisto = -1; unsigned rng = 9176; int vez = 0;
  Mesh degraus{}, bandeja{}, barra{} /* de pesos */, folha{}, grade{}, cortina{}; Material mat{}; Tocador musica, voz; std::string pasta; Vector3 destinoP{}; float destinoYaw = 0;
  Brincadeiras::Lugar canto(int q) const { const Lugar &l = lugar[std::size_t(q)]; return {l.ok, l.f, l.y}; } Festas::Lugar vao(int q) const { const Lugar &l = lugar[std::size_t(q)]; return {l.ok, l.f, l.y}; } bool temJogo(int q, int tipo) const;
  unsigned sorte() { rng = rng * 1664525u + 1013904223u; return rng >> 8; } float acaso() { return float(sorte() % 1000u) * 0.001f; }
  bool barrado(int q, const Vivo &v, int estrelas, char *b, std::size_t n) const; void portas(float dt, Vivo &v, int estrelas); void povoar(int q, Vivo &v, int limite); void encher(Vivo &v, int limite); void sentarEm(const Planta::Posto &g, Vivo &v); bool naSala(int q, const Local &c) const; bool naAlaNova(int q, const Local &c) const; int parte(const Vector3 &p) const { const Local c = local(centro, p); return !naAlaNova(centro, c) ? 0 : centro == 0 && c.v < PlantaShopping::GAL_V1 ? 2 : 1; } /* 0 primeira ala, 1 ala nova, 2 galeria */ void despovoar(); void entrou(Vivo &v); void saiu(Vivo &v); void sentar(Vivo &v); void levantar(Vivo &v);
  void fazer(const DadosShopping::Item &i, Vivo &v); void seguirFazendo(float dt, FrameInput &in, Vivo &v); void acabarDeFazer(Vivo &v, bool ateOFim);
  /** Só há gente perto do jogador: quem atende e se apresenta aparece quando ele chega e sai de cena quando se afasta. */
  void trabalhadores(float dt, Vivo &v, int limite); Vector3 olho{}; float tTrab = 0; int quantosTrabalham = 0; float ate(const Planta::Posto &g) const { return std::hypot(g.x - olho.x, g.z - olho.z) + 4.f * std::fabs(g.y - olho.y); } static bool trabalha(std::uint8_t p) { return p == Papel::VENDEDOR || p == Papel::GARCOM || p == Papel::ARTISTA; }
  const DadosShopping::Loja *naVaga(int n) const; int postoLivre(std::uint8_t papel, float y); int destino(float y); int alvoDePublico(const Vivo &v) const; void falar(int i, int tipo, float seg); void dizer(int i, const char *t, float seg);
  void publico(float dt, Vivo &v); void vigiar(float dt, const FrameInput &in, Vivo &v); void ofensa(int peso, Vivo &v); int guardaPerto(const Vector3 &p) const; int pessoaPerto(const Vector3 &p) const; void refeicao(float dt, Vivo &v);
  void elevador(int q, Vivo &v); void irDeElevador(int q, int para, Vivo &v); const Planta::Posto *garcomDa(int n) const; void balcao(int n, Vivo &v); void montar(Vivo &v); void comprar(const DadosShopping::Loja &l, int i, Vivo &v); void pronto(Vivo &v, const DadosShopping::Item &i); int donoDaVaga(int n) const;
  std::string diaFesta; float gastoAlmoco = 0, tMesa = 0; int alguemPerto(const Vector3 &p, float raio); int diaAlmoco = -1; int comprada = -1; DadosShopping::Item prato; bool garcom = false; int vagaPedido = -1;
};
