#pragma once
#include <algorithm>
#include "ai/RoadGraph.hpp"
#include "audio/Tocador.hpp"
#include "core/Entrada.hpp"
#include "game/Fome.hpp"
#include "game/Imoveis.hpp"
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
struct AjusteCasas { float preco = 1800.f, precoCentro = 4200.f, vidaGeladeira = 35.f, horasGeladeira = 2.f, raio = 70.f, passoRaio = 24.f; };
/** O que os ambientes podem mexer no jogo. */
struct Vivo {
  float &vida, &dinheiro, &hora; int &dia; Player &player; Painel &painel; Salas &salas; Portas &portas; Transicao &trans; Physics &phys; Noticiario &noticias;
  char *aviso; std::size_t nAviso; float &avisoT; bool &salvar; float &camYaw; bool &guardaRoupa; int &pedeCarro; Fome &fome; // pedeCarro: veículo escolhido na garagem (-1 = nenhum)
  void avisar(const char *t, float s = 5.f) const { std::snprintf(aviso, nAviso, "%s", t); avisoT = s; }
  /** Comida: enche a barriga e devolve um pouco da vida. */ void comer(float barriga, float mais) const { fome.comer(barriga); vida = std::min(100.f, vida + mais); }
  float relogio() const { return float(dia) * 24.f + hora; }
};
class Ambientes {
public:
  static constexpr int CASAS = 5, A_VENDA = 3, CENTRO = 5, IMOVEL = 6, TODAS = 7; // CASAS do bairro (a quarta é a que se pode comprar), o apartamento do Centro e a casa anunciada mais perto
  static constexpr int vaga(int casa) { return casa == CENTRO ? 8 : casa == IMOVEL ? int(Imoveis::VAGA) : 1 + casa; } // lugar da casa em Portas
  static constexpr Planta::Tipo tipo(int casa) { return casa == CENTRO ? Planta::CASA6 : casa == IMOVEL ? Planta::CASA7 : Planta::Tipo(Planta::CASA1 + casa); }
  static constexpr int casaDe(int t) { return t == Planta::CASA6 ? int(CENTRO) : t == Planta::CASA7 ? int(IMOVEL) : t - int(Planta::CASA1); }
  enum Dono : int { P_CASA = 2, P_CAMA, P_ENTRADA = 10, P_GARAGEM, P_IMOVEL }; // painéis daqui (o 1 é do hospital; 4 a 9, igreja e aeroporto)
  static constexpr bool dono(int painel) { return painel == P_CASA || painel == P_CAMA || painel == P_ENTRADA || painel == P_GARAGEM || painel == P_IMOVEL; }
  AjusteCasas ajuste; Tv tv; Imoveis *imoveis = nullptr;
  bool comprada = false, semVenda = false; // semVenda: em outra cidade não há casa à venda
  /** Apartamento do Centro: comprado, liberado pela história, o que falta fazer e perto de onde ele fica (o jogo acha no mapa). */
  struct Centro { bool comprado = false, livre = false, tem = false; float x = 0, z = 0; char falta[96] = ""; } centro;
  std::array<const char *, 11> veiculo{}; // nomes na lista da garagem, na ordem dos veículos do jogo
  void criar(const Shader &mundo);
  void descarregar();
  /** Centro das casas: onde o jogo começou, ou o que está no jogo salvo. */
  void ancorar(float x, float z) { ax = x; az = z; for (Casa &c : casas) c = Casa{}; }
  float ancoraX() const { return ax; } float ancoraZ() const { return az; }
  /** Uma vez por segundo, na rua: acha (uma por vez) as paredes e atualiza as portas das casas. */
  void procurar(float px, float pz, const Streamer &mapa, const RoadGraph &g, const Physics &phys, Portas &portas);
  /** E numa porta: true = tratou aqui (abriu um painel); false = entra direto. */
  bool porta(const Portas::Porta &p, Vivo &v);
  bool comMorador(Planta::Tipo t) const { return t != tipo(A_VENDA) && t != tipo(CENTRO) && t != tipo(IMOVEL); }
  /** O jogador é dono da casa deste tipo? */
  bool minha(int t) const { return (t == tipo(A_VENDA) && comprada) || (t == tipo(CENTRO) && centro.comprado) || (t == tipo(IMOVEL) && imoveis && imoveis->meu(imoveis->perto)); }
  /** Porta do apartamento do Centro, ou o ponto perto dela enquanto o bairro não carregou. */
  bool ondeCentro(float &x, float &z) const { const Casa &c = casas[CENTRO]; if (!centro.tem || semVenda) return false; x = c.ok ? c.x : centro.x; z = c.ok ? c.z : centro.z; return true; }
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
  /** `semFolha`: porta aberta agora (quem desenha a folha é a sala: `desenharFolha`). */
  void desenharPortas(const Camera3D &cam, int semFolha) const;
  /** Folha da casa `i`, girada para dentro. */ void desenharFolha(int i, float aberta) const;
  /** Meio da porta da casa `i` na parede e a altura do piso. */ bool ondeAbre(int i, Moldura &f, float &y) const { const Casa &c = casas[std::size_t(i)]; if (!c.ok || (semVenda && (i == A_VENDA || i == CENTRO || i == IMOVEL))) return false; f = Salas::moldura(c.x, c.z, c.yaw); y = c.y + 0.06f; return true; }
  /** Sentado com a TV ligada, a câmera chega perto da tela. */
  bool camera(Camera3D &cam, const Salas &s) const;
  bool sentado() const { return sentou; }
  /** O morador ligou e o jogador saiu depois: a polícia já sabe onde. */
  bool tirarDenuncia() { const bool d = denuncia; denuncia = false; return d; }
  int achadas() const { int n = 0; for (int i = 0; i < CASAS; ++i) n += casas[std::size_t(i)].ok; return n; }
  float (*chuva)(const void *, float) = nullptr;
private:
  struct Casa { float x = 0, y = 0, z = 0, yaw = 0; bool ok = false; int tentativas = 0; };
  std::array<Casa, TODAS> casas{}; std::array<Mesh, TODAS> batente{}, folha{}; int vendo = A_VENDA; Material mat{}; float ax = 0, az = 0;
  Tocador som; int noAr = -1;
  bool sentou = false, denuncia = false; float comeu = -99.f, horasSono = 0; mutable char texto[96] = "";
  void levantar(Vivo &v); void painelImovel(Vivo &v) const;
};
