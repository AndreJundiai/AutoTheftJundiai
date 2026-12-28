#pragma once
#include "ai/RoadGraph.hpp"
#include "audio/Tocador.hpp"
#include "core/Entrada.hpp"
#include "game/Noticiario.hpp"
#include "game/Player.hpp"
#include "game/Portas.hpp"
#include "game/Salas.hpp"
#include "game/Transicao.hpp"
#include "physics/Physics.hpp"
#include "ui/Painel.hpp"
#include "ui/Tv.hpp"
#include <array>
class Streamer; class Voz;
/**
 * VIDA NOS AMBIENTES FECHADOS: o que o jogador faz lá dentro (sentar, dormir, comer, ver TV) e onde ficam as casas na cidade.
 * As casas não vêm de coordenadas prontas: saem do mapa carregado, cinco pontos em volta de onde o jogo começou, na parede do prédio mais perto.
 * O jogo (main) só repassa: `acao` quando apertam E, `escolha` quando respondem ao painel, `update` todo quadro.
 */
struct AjusteCasas { float preco = 1800.f, vidaGeladeira = 35.f, horasGeladeira = 2.f, raio = 70.f, passoRaio = 24.f; };
/** O que os ambientes podem mexer no jogo. */
struct Vivo {
  float &vida, &dinheiro, &hora; int &dia; Player &player; Painel &painel; Salas &salas; Portas &portas; Transicao &trans; Physics &phys; Noticiario &noticias;
  char *aviso; std::size_t nAviso; float &avisoT; bool &salvar; float &camYaw; bool &guardaRoupa;
  void avisar(const char *t, float s = 5.f) const { std::snprintf(aviso, nAviso, "%s", t); avisoT = s; }
  float relogio() const { return float(dia) * 24.f + hora; }
};
class Ambientes {
public:
  static constexpr int CASAS = 5, A_VENDA = 3; // a quarta casa é a que se pode comprar
  enum Dono : int { P_CASA = 2, P_CAMA };      // painéis daqui (o 1 é do hospital)
  AjusteCasas ajuste; Tv tv;
  bool comprada = false, semVenda = false; // semVenda: em outra cidade não há casa à venda
  void criar(const Shader &mundo);
  void descarregar();
  /** Centro das casas: onde o jogo começou, ou o que está no jogo salvo. */
  void ancorar(float x, float z) { ax = x; az = z; for (Casa &c : casas) c = Casa{}; }
  float ancoraX() const { return ax; } float ancoraZ() const { return az; }
  /** Uma vez por segundo, na rua: acha (uma por vez) as paredes e atualiza as portas 1 a 5. */
  void procurar(float px, float pz, const Streamer &mapa, const RoadGraph &g, const Physics &phys, Portas &portas);
  /** E numa porta: true = tratou aqui (abriu um painel); false = entra direto. */
  bool porta(const Portas::Porta &p, Vivo &v);
  bool comMorador(Planta::Tipo t) const { return t != Planta::CASA1 + A_VENDA; }
  void entrou(Vivo &v); void saiu(Vivo &v);
  void acao(int a, Vivo &v);
  void escolha(int op, Vivo &v, int &entrarEm);
  void update(float dt, FrameInput &in, Vivo &v);
  /** Tela preta do sono: é outro dia. */
  void acordar(Vivo &v);
  void telas(float dt, const Hud::Fontes &f, const Vivo &v);
  std::string pastaSom; // data/radio: a TV usa as mesmas gravações
  const Texture2D *imagem() const { return tv.ligada ? &tv.textura() : nullptr; }
  /** Dica do botão E lá dentro (muda com a TV e o sofá). */
  const char *dica(const Salas &s, float px, float pz) const;
  void desenharPortas(const Camera3D &cam) const;
  /** Sentado com a TV ligada, a câmera chega perto da tela. */
  bool camera(Camera3D &cam, const Salas &s) const;
  bool sentado() const { return sentou; }
  /** O morador ligou e o jogador saiu depois: a polícia já sabe onde. */
  bool tirarDenuncia() { const bool d = denuncia; denuncia = false; return d; }
  int achadas() const { int n = 0; for (const Casa &c : casas) n += c.ok; return n; }
  float (*chuva)(const void *, float) = nullptr;
private:
  struct Casa { float x = 0, y = 0, z = 0, yaw = 0; bool ok = false; int tentativas = 0; };
  std::array<Casa, CASAS> casas{}; std::array<Mesh, CASAS> folha{}; Material mat{}; float ax = 0, az = 0;
  Tocador som; int noAr = -1;
  bool sentou = false, denuncia = false; float comeu = -99.f, horasSono = 0; mutable char texto[96] = "";
  void levantar(Vivo &v);
};
