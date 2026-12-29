#pragma once
#include "game/Ambientes.hpp"
#include "ui/Cinema.hpp"
#include "world/DadosShopping.hpp"
#include "world/Moldura.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>
/** CARTAZ DOS CINEMAS (data/cinema/cartaz.json): filmes, sessões, preços, trailers e falas. Mudar o arquivo muda o cartaz sem recompilar. */
struct DadosCinema {
  enum Fala : int { BILHETERIA, SEM_INGRESSO, LANTERNINHA, CELULAR, RISO, PLATEIA, FIM, N_FALAS };
  struct Sala { std::string nome; float comum = 24, matine = 18, vip = 0; }; struct Filme { std::string titulo, genero, roteiro, de, ate; std::array<bool, 2> em{}; };
  int versao = 0; float matineAte = 17; std::vector<float> sessoes; std::array<Sala, 2> sala; std::vector<DadosShopping::Item> pipoca; std::vector<Filme> cartaz; std::vector<Cinema::Trailer> trailers; std::array<std::vector<std::string>, N_FALAS> falas;
  bool carregar(const std::string &arquivo, std::string *erro = nullptr); bool ler(const std::string &texto, std::string *erro = nullptr);
  /** Em cartaz no dia `hoje` ("2026-12-29")? Sem datas, sempre. */
  static bool emCartaz(const Filme &f, const char *hoje) { return (f.de.empty() || f.de.compare(hoje) <= 0) && (f.ate.empty() || f.ate.compare(hoje) >= 0); }
};
/**
 * SALA DE CINEMA do shopping, dentro do próprio prédio (a sala é montada em world/PlantaShopping, atrás da loja do cinema): bilheteria, pipoca, cordão
 * na porta, lanterninha, poltrona, plateia que ri e reclama do celular, pausa, volta e o prêmio de ver até o fim. O filme é de ui/Cinema.
 * Enquanto o filme passa, o relógio do jogo anda a um quarto da velocidade. Quem chama é game/CentroCompras.
 */
class SalaCinema {
public:
  enum Dono : int { P_FILME = 35, P_LUGAR, P_PIPOCA, P_OPCOES };
  static constexpr int PLATEIA = 14; static constexpr float RELOGIO = 0.25f;
  struct Lugar { bool ok = false; Moldura f{}; float y = 0; }; // onde está a sala no mundo (y: piso de baixo do shopping)
  DadosCinema dados; Cinema projetor; struct Bilhete { bool ativo = false; std::string roteiro; float inicio = 0 /* relógio do jogo, h */, pos = 0 /* s de filme já vistos */; int lugar = 1; bool vip = false; } bilhete;
  bool assistindo = false, telaCheia = false, legendas = true; int reclamacoes = 0; std::vector<std::string> vistos; /* roteiros vistos até o fim */ bool levantou = false, ganhou = false; // o shopping lê e limpa: saiu da poltrona; ganhou o brinde
  void criar(const Shader &mundo, Multidao *md, const std::string &pasta); void descarregar(Physics &phys);
  void bilheteria(int centro, Vivo &v); void pipoca(Vivo &v); void escolha(int op, int centro, Vivo &v); void opcoes(Vivo &v);
  /** E numa poltrona: senta e a sessão começa. false = não é a sua, ou não há ingresso. */
  bool sentar(Vivo &v, Salas &gente);
  void update(float dt, const FrameInput &in, Vivo &v, Salas &gente, const Lugar &l, bool dentro, int limite, bool celular, int linhas); void saiu(Vivo &v);
  void camera(Camera3D &cam) const; const Texture2D *imagem() const { return projetor.imagem(); }
  /** Luz da sala agora: 1 = acesa. Só vale para quem está nela. */
  float luz() const { return claro; } bool naSala() const { return la; } float relogio() const { return assistindo && projetor.fase == Cinema::FILME ? RELOGIO : 1.f; }
  void desenhar() const; void hud(const Hud::Fontes &f, float W, float H, bool toque) const;
  bool vale(float relogio) const { return assistindo || relogio < passe; }
  const char *poltrona() const; bool cordaoFechado() const { return fechado; }
  /** Lê o cartaz que veio com o jogo ou, com `cache`, o último baixado, se for mais novo. Chamar antes de criar(). */
  void lerCartaz(const std::string &pasta, bool cache); /** Nomes curtos dos três primeiros filmes, para os cartazes da parede. */ std::array<DadosShopping::Centro::Cartaz, 3> naParede(int centro) const;
  /** Procura um cartaz mais novo na internet, em thread própria; sem internet ou inválido, fica o último bom. */
  void buscarCartaz(); /** Põe em uso o cartaz que chegou. true = trocou. */ bool trocarCartaz();
  std::string salvo() const; void abrir(const std::string &t);
private:
  struct Novo { std::atomic<int> estado{0}; DadosCinema d; }; std::shared_ptr<Novo> novo;
  Material mat{}; Mesh cordao{}, balde{}; JPH::BodyID corpo; bool fechado = false, la = false, temPipoca = false, avisou = false, perdeu = false; float passe = 0 /* relógio até quando a porta do shopping abre para quem tem ingresso */, pago = 0, claro = 1, oy = 0, op = 0, disse = 0, tPapo = 20, tCel = 0, tPalmas = 0; int risos = 0, filme = 0, vez = 0; std::vector<float> horas; std::vector<int> quais; Lugar onde; Vector3 assento{}; float assentoYaw = 0;
  unsigned rng = 5531; unsigned sorte() { rng = rng * 1664525u + 1013904223u; return rng >> 8; }
  Vector3 telaMeio() const; void plateiaDiz(Salas &gente, int tipo, int quantos); void guardar(Vivo &v, bool aviso); float preco(int centro, float hora) const;
};
