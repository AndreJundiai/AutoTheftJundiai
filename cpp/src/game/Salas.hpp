#pragma once
#include "physics/FiltroSala.hpp"
#include "render/Acessorios.hpp"
#include "render/Multidao.hpp"
#include "render/Passagem.hpp"
#include "ui/Baloes.hpp"
#include "world/Moldura.hpp"
#include "world/Salas.hpp"
#include "raylib.h"
#include <array>
#include <cmath>
#include <cstdint>
/**
 * AMBIENTES FECHADOS: um de cada vez, montado ao entrar (tela preta) e liberado ao sair: malha, colisão e gente. Fica embaixo do lugar da porta,
 * longe do mapa; enquanto o jogador está dentro, a cidade não é simulada nem desenhada.
 * As pessoas são dados em arrays: cada uma tem um papel (world/Salas), anda por um grafo pequeno de pontos e nada aloca por quadro.
 */
class Salas {
public:
  static constexpr int N = 56, MAX_NOS = Planta::MAX_NOS; static constexpr float FUNDO = 45.f; // m abaixo do chão da rua
  void criar(Multidao *m, const Shader &mundo);
  void descarregar(Physics &phys) { fechar(phys); }
  /** O jogador está dentro de um ambiente? (uma sala no lugar real existe antes de ele entrar: ver `montada`) */
  bool ativa() const { return montada() && (!noLugar_ || filtro.onde == FiltroSala::DENTRO); }
  bool montada() const { return de().tipo != Planta::NENHUMA; }
  /** A sala fica atrás da própria porta, no nível da rua: entra-se andando e a cidade continua. */
  bool noLugar() const { return noLugar_; } bool cidadeVive() const { return noLugar_ || !montada(); }
  FiltroSala filtro, filtroCam; Passagem vao;
  /** `f`: no meio da porta, v para dentro. `porta_`: a vaga em Portas. */
  void abrirNoLugar(Planta::Tipo t, const Moldura &f, float y, Physics &phys, int limite, int porta_, bool comMorador = true);
  int porta = -1; float aberta = 0; bool pedeAbrir = false; // folha da porta: 0 fechada, 1 aberta; fechada, ninguém passa
  /** Moldura de uma porta em (x, z) virada para `yaw` (para fora). */
  static Moldura moldura(float x, float z, float yaw) { const float s = std::sin(yaw), c = std::cos(yaw); return {x, z, -c, s, -s, -c}; }
  /** Todo quadro: em que parte da passagem o jogador está. */
  void passar(const Vector3 &p);
  /** Já do lado de dentro, sem passar pela porta (acordar na cama do hospital). */ void porDentro() { onde(FiltroSala::DENTRO); aberta = 1; }
  /** Ponto da sala (moldura) no mundo. */ Vector3 ponto(float u, float v, float y = 0) const { return vao.f.p(u, v, vao.y0 + y); }
  Planta::Tipo tipo() const { return de().tipo; }
  const Planta &de() const { return *pl; }
  /** Monta o ambiente embaixo de (x, y, z). Só com a tela preta. `limite`: quantas pessoas no máximo (aparelho fraco). */
  void abrir(Planta::Tipo t, float x, float y, float z, Physics &phys, int limite = N, bool comMorador = true);
  void fechar(Physics &phys);
  /** Visto de fora por um vão (porta da rua): só desenha quem aparece por ele. `v`: plano da parede na moldura. */
  struct Fresta { bool usa = false; Moldura f{}; float v = 0, meia = 0, y0 = 0, y1 = 0;
    bool ve(const Vector3 &o, const Vector3 &p, float folga) const { const float a = (o.x - f.ox) * f.ix + (o.z - f.oz) * f.iz - v, b = (p.x - f.ox) * f.ix + (p.z - f.oz) * f.iz - v; if (a >= 0 || b <= 0) return true; const float t = a / (a - b), x = o.x + (p.x - o.x) * t, z = o.z + (p.z - o.z) * t, y = o.y + (p.y - o.y) * t; return std::fabs((x - f.ox) * f.ex + (z - f.oz) * f.ez) < meia + folga && y < y1 + folga && y > y0 - 2.f; } } fresta;
  /** Só a gente, numa planta que já existe no mapa (shopping): malha e colisão são do bloco. Não aloca. `p` precisa viver até `esvaziar`. */
  void habitar(const Planta *p, int limite); void esvaziar();
  void update(float dt, float px, float pz);
  void desenhar(const Camera3D &cam, const Font &fonte, const Texture2D *tela = nullptr) const;
  /** Uma placa no mundo (dentro de BeginMode3D, sem recorte de costas). */ static void escrever(const Font &fonte, const Planta::Placa &p);
  /** Ação ao alcance do jogador (AcaoSala) ou 0; `texto`: a dica. */
  void renomear(const char *n) { planta.nome = n; }
  int acao(float px, float pz, const char **texto = nullptr, float py = SEM_Y) const; static constexpr float SEM_Y = -1e9f; // py: só o andar desta altura
  /** Lugar com este papel (o primeiro), ou nulo. */
  const Planta::Posto *lugar(std::uint8_t papel) const;
  const Planta::Posto *lugarPerto(std::uint8_t papel, float px, float pz, float py = SEM_Y) const;
  /** Morador assustado: 0 sem ninguém, 1 viu o jogador, 2 ligando, 3 a polícia já sabe. */
  int susto = 0; float tSusto = 0;
  Acessorios *acessorios = nullptr; // violões e malas
  Baloes baloes; int tosses = 0; float tosseEm = 0; // tosses: total (o jogo toca o som quando muda)
  // pessoas
  enum Fase : std::uint8_t { FICA, ANDA, CHEGA };
  std::array<bool, N> act{}, manca{}, mala{}, pressa{}, rola{} /* parado no degrau da escada rolante */; std::array<float, N> x{}, z{}, y{}, yaw{}, espera{}, fase{}; std::array<std::uint8_t, N> papel{}, estado{}, gesto{}; std::array<std::int16_t, N> modelo{}, posto{}, no{}, fim{};
  int vivos() const { int n = 0; for (bool a : act) n += a; return n; }
  /** Para quem conduz a cena (game/Culto, game/Aeroporto): põe alguém num lugar, manda andar até outro, tira de cena. */
  int nascer(int postoI, std::uint8_t pap, int mod, bool mancando = false);
  void mandar(int i, int postoI); void tirar(int i) { const auto k = std::size_t(i); act[k] = false; if (posto[k] >= 0) ocupado[std::size_t(posto[k])] = false; }
  bool livre(int postoI) const { return !ocupado[std::size_t(postoI)]; } int limite() const { return cabem; }
  /** Uma pessoa com o gesto pedido (o jogador usa a mesma tabela). `y`: sobe ou desce o corpo (joelhos). */
  static Multidao::Clipe pose(int gesto, Multidao &md, int i, float t, float &fase, float &y);
private:
  bool noLugar_ = false; void montar(Planta::Tipo t, const Moldura &f, float y, JPH::ObjectLayer camada, Physics &phys, int limite, bool comMorador, bool fechada = false); void onde(FiltroSala::Onde o) { filtro.onde = filtroCam.onde = o; }
  int cabem = N; bool andar(int i, float dt, float vel, float px, float pz); int sortearVisita(int i); void ambulancia(float dt); bool morador(int i, float dt, float px, float pz);
  unsigned sorte() { rng = rng * 1664525u + 1013904223u; return rng >> 8; }
  Planta planta; Mesh malha{}; JPH::BodyID corpo; Material mat{}; Multidao *md = nullptr; const Planta *pl = &planta; int id0 = 0;
  std::array<bool, 1400> ocupado{}; // posto reservado
  float tAmb = 0; int amb = 0, ambP = -1, ambE = -1; unsigned rng = 77231; float tempo = 0;
};
