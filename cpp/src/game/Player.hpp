#pragma once
#include "raylib.h"
#include "physics/Physics.hpp"
#include <Jolt/Physics/Character/CharacterVirtual.h>

/**
 * Comando de movimento a pé, já no mundo (a câmera converte o joystick/teclado).
 * |(mx,mz)| = quanto o jogador empurra (0..1): teclado = 1; joystick de toque = deflexão já sem a zona morta.
 */
struct FootInput { float mx = 0, mz = 0; bool run = false, pular = false, deCostas = false, agachar = false; int golpe = 0; }; // golpe: Player::Golpe pedido neste passo

/**
 * AJUSTE DO MOVIMENTO A PÉ (dados, não números soltos no código). Velocidades máximas iguais às do jogo JS
 * (andar 3,2 m/s, correr 6 m/s); a resposta é mais firme que a do JS (que usava 1 - e^(-10 t) e demorava
 * ~0,3 s para chegar e ~0,5 s para parar):
 *  - acelera em rampa linear (0 → 6 m/s em ~0,17 s) e freia mais forte ainda (6 → 0 em ~0,13 s);
 *  - mudar de direção usa a taxa de frear (a curva não passa "pelo zero" devagar);
 *  - o corpo gira para onde o jogador manda (não para onde a velocidade ainda aponta), rápido.
 */
struct AjustePe {
  float gente = 0.46f;       // m entre o centro dele e o de outra pessoa
  float andar = 3.2f;        // m/s (teclado sem Shift / joystick no meio)
  float correr = 6.0f;       // m/s (Shift / joystick perto da borda)
  float andarMin = 1.2f;     // m/s com o joystick logo depois da zona morta (como no JS: 1,2 + 2,4 × empurrão)
  float acelerar = 36.f;     // m/s² ganhando velocidade na mesma direção
  float frear = 48.f;        // m/s² parando ou mudando de direção
  float disparada = 7.4f;    // m/s: depois de `folego` segundos correndo sem parar
  float folego = 2.2f;       // s
  // clipe pela velocidade: acima disto as pernas girariam depressa demais (mais de ~2,3 passadas completas por segundo)
  float trote = 2.4f;        // m/s: de andar para correr
  float galope = 5.0f;       // m/s: de correr para a disparada, de passada mais longa
  float costas = 1.4f;       // m/s andando de costas (Ctrl + S)
  float agachado = 1.1f;     // m/s abaixado (C liga e desliga; correr ou pular levanta)
  float pulo = 4.4f;         // m/s para cima (sobe ~1 m)
  float tolerancia = 0.10f;  // s: ainda pula depois de passar da beirada
  float memoria = 0.12f;     // s: o botão apertado pouco antes de pousar vale
  float noAr = 0.35f;        // quanto do comando vale no ar (o corpo segue o embalo)
  float giro = 14.f;         // 1/s: rapidez com que o corpo vira para a direção comandada
  float nadar = 1.9f, nadarForte = 3.3f; // m/s na água funda; forte = Shift, direcional até a borda ou o botão RÁPIDO
  float folegoNado = 11.f;   // s de nado forte até cansar (descansa nadando devagar)
  float gravidade = 9.81f;   // m/s²
  float paradoAbaixo = 0.25f; // m/s: abaixo disso conta como parado (animação e rumo)
};

/**
 * Jogador a pé: CharacterVirtual do Jolt (desliza em paredes, sobe degrau, sem corpo rígido "pulando")
 * + máquina de estados de animação (parado com variações, andar, correr, disparada, de costas, virar, cair, pousar,
 * entrar no carro) desenhada pela Multidao com mistura e IK. Sem a Multidao, usa o Nathan antigo, que só anda.
 * Nada aloca no loop.
 */
class Multidao;
class Player {
public:
  void create(Physics &phys, JPH::RVec3 pos);
  /** Modelo antigo (só quando a Multidao não carregou). */
  void carregarNathan(const char *modelPath, const Shader &sh);
  /** Liga o André da Multidao. */
  void ligar(Multidao *m); const Multidao *modelos() const { return md; }
  /** Modelo do André na Multidao (-1 = sem). */
  int tipoModelo() const { return tipo; }
  void updateFoot(Physics &phys, const FootInput &in, float dt);
  void draw(float dt);
  /** Boné e óculos comprados: na cabeça do André que acabou de ser desenhado (a pé, no carro ou caído). */
  void desenharCabeca() const;
  class Acessorios *acessorios = nullptr; bool bone = false, oculos = false, coroa = false /* de papel, por cima do boné não: no lugar dele */; Color corBone = WHITE;
  void teleport(JPH::RVec3 pos);
  void unload();
  /** Onde ele aparece neste quadro: entre os dois últimos passos da física (ver Vehicle::suavizar). */
  Vector3 position() const { return visivel; }
  void suavizar(float k);
  float heading = 0, speed = 0;
  bool visible = true;
  float estica = -1;  // 0..1: estendendo a mão para pegar ou pagar no balcão
  float largo = 1.f; // corpo mais magro ou mais cheio (game/Evolucao)
  float agua = 0; // m de água onde ele está (Lagos::fundura; quem preenche é o laço, a cada quadro)
  bool nadando() const { return agua > 1.05f; }
  float cansaco() const { return cansa; } // 0 descansado .. 1 sem fôlego para o nado forte
  bool ofegante() const { return semFolego; }
  float piso = 0; // altura da calçada/rua desenhada sobre o relevo onde ele pisa (só visual, suavizada pelo laço)
  AjustePe ajuste;
  /** Pose ditada de fora (entrar/sair do carro, conversa): clipe da Multidao e fase; clipe < 0 = a máquina de estados decide. */
  int gestoForcado = 0; float relogioGesto = 0; void gesto(int g) { gestoForcado = g; } // Gesto (world/Salas): o que faz parado durante o clipe forçado
  void contatos(const Physics &phys) const; // diagnóstico dos testes: escreve em que o jogador encosta
  Vector3 esteira{}; float turbo = 1.f; // esteira: o chão que se move embaixo dele (escada rolante), m/s; turbo: passo mais rápido por um tempo
  const struct FiltroSala *sala = nullptr; // perto ou dentro de uma sala no lugar real: em que ele esbarra
  bool emSala = false; // dentro de igreja, hospital, casa ou terminal: só colide com o que é fixo
  int clipeForcado = -1; float faseForcada = 0, recuo = 0; // recuo: sentado, o corpo é desenhado `recuo` m atrás de onde os pés estão
  int clipeAtual() const { return clipe; }
  /** O soco acertou agora? (Golpe, uma vez cada; quem decide em quem é Peds::golpear) */
  int golpeou() { const int g = impacto; impacto = 0; return g; }
  /** SOCO pedido em sequência vira combo: direita, esquerda e um chute para fechar. */
  enum Golpe : int { NENHUM, SOCO, SOCO2, CHUTE, EMPURRAO };
  /** Golpe em andamento se já passou de `de` e não de `ate` (0..1), ou 0. */
  int golpeAtual(float de, float ate) const;
  bool batendo() const { return lutando > 0; }
  /** Metros da queda que acabou agora, do ponto mais alto ao chão (uma vez por queda; 0 = nenhuma). */
  float caiuDe() { const float q = queda; queda = 0; return q; }
  /** Trombou em alguém: perde embalo. */
  void frearNoTranco(float resta) { vx *= resta; vz *= resta; correndo = 0; }
  void pararGolpes() { lutando = 0; impacto = golpe = proximo = 0; abaixado = false; }
  // corpo solto (game/Tombo): enquanto `solto`, a pose vem da física
  bool solto = false; Quaternion osso[19]{}; Vector3 quadril{};
  bool estaAgachado() const { return abaixado; }
  float correndo = 0; // s correndo sem parar (disparada)
private:
  JPH::Ref<JPH::CharacterVirtual> ch;
  JPH::CharacterVirtual::ExtendedUpdateSettings upd;
  Model model{};
  ModelAnimation *anims = nullptr;
  int animCount = 0, walkAnim = 0;
  float animFrame = 0, scale = 1, feet = 0;
  bool yUp = true;
  float vx = 0, vz = 0, cansa = 0; bool semFolego = false;
  Multidao *md = nullptr; float espreme = 0; // s empurrando alguém que fecha a passagem
public:
  int encostado = 0; // passos encostado em alguém (teste)
private:
  int tipo = -1, clipe = 0;
  float fase = 0, ocioso = 0, noAr = 0, vyMin = 0, pousando = 0, topo = 0, queda = 0, pediuPulo = 0, girou = 0, inclina = 0;
  Vector3 antes{}, visivel{}; // antes do último passo da física · neste quadro
  bool costas = false, pulou = false, abaixado = false;
  float lutando = 0, folgaCombo = 0; // s que faltam do golpe · s para o próximo soco ainda contar como combo
  int impacto = 0, golpe = 0, proximo = 0, combo = 0; // proximo: pedido durante o golpe atual
  float chute = -1, empurra = -1; // andamento do golpe em desenho (-1 = não é este)
  void animar(float dt);
};
