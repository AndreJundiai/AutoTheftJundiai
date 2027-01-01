#pragma once
#include "raylib.h"
#include "game/CarModels.hpp"
#include "physics/Physics.hpp"
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>

/**
 * AJUSTE DO CÂMBIO (dados). O padrão do Jolt corta o motor 0,5 s a cada troca de marcha e ainda solta a
 * embreagem em 0,3 s: de 0 a 80 km/h são umas três trocas, ~2 s sem força — o carro parecia "preso". Câmbio
 * automático de jogo: troca rápida e embreagem firme. O torque máximo continua o de cada modelo.
 */
struct AjusteCambio {
  float troca = 0.12f;      // s sem torque durante a troca (Jolt: 0,5)
  float embreagem = 0.12f;  // s para a embreagem voltar a pegar tudo (Jolt: 0,3)
  float espera = 0.3f;      // s mínimos entre duas trocas (Jolt: 0,5)
};
inline constexpr AjusteCambio AJUSTE_CAMBIO{};

/** AJUSTE DA DIRIGIBILIDADE (dados). Os torques e massas de cada modelo ficam em CarSpec. */
struct AjusteCarro {
  float arrasto = 0.42f;      // N por (m/s)²: 0,5 · ar · Cd · área frontal de um carro de passeio
  float aderencia = 0.9f;     // N por (m/s)² para baixo: a carroceria não decola em lombada e topo de ladeira
  float parado = 0.7f;        // m/s: abaixo disto, sem acelerar, o freio segura o carro na ladeira
  float freioMotor = 0.3f;    // m/s² a menos quando solta o acelerador (força no carro, não freio de roda: resto de freio deixava a roda travada)
  float pesoNoAr = 5.f;       // m/s² a mais de queda com as 4 rodas no ar: assenta logo depois do topo da ladeira
  float molaHz = 1.7f, molaAmort = 0.75f; // suspensão: frequência e amortecimento (0,5 do Jolt quica)
  float volanteRapidez = 6.f; // 1/s
  float esterco = 34.f, estercoRapido = 9.f; // graus das rodas da frente parado e a 35 m/s
  float derrapaExtra = 2.5f;   // graus de esterço além do que o pneu segura na velocidade (mais que isto o carro virava pião)
  float curvaPesado = 0.5f;    // ônibus, caminhão e trator (altoDemais): parte da curva que eles aguentam sem tombar
  float curvaMax = 9.f;       // m/s² de curva que o pneu segura no seco
  float traseira = 1.2f;     // aderência lateral das rodas de trás em relação às da frente: a traseira não ultrapassa a frente
  float maoTraseira = 0.42f;  // freio de mão: quanto sobra da aderência lateral das rodas de trás (a traseira sai)
  float maoVolta = 0.45f;     // s para a aderência voltar toda depois de soltar
  float maoEsterco = 16.f;    // graus a mais de volante com a traseira solta: dá para contraesterçar
  float rodaMax = 38.f, rodaFreio = 7.f; // graus de derrapagem a partir dos quais o giro é contido, e quanto (1/s): derrapa sem virar pião
  float curvaRe = 0.55f;      // de ré quem esterça é a roda de trás do movimento: metade da curva, senão o carro gira
  float lento = 4.5f, freioLento = 1.6f; // m/s e m/s²: solto no plano, abaixo disto ele vai parando
  float reMax = 8.5f;          // m/s: a ré é uma marcha curta (32 km/h)
  float batidaMin = 3.2f, batidaDano = 0.055f; // m/s de tranco para amassar; dano por m/s acima disso
  float aguaAfoga = 0.55f, aguaAfunda = 1.05f, aguaSegura = 1.9f; // m de água que afoga o motor · m que ele afunda · freada da água (por s)
};
inline constexpr AjusteCarro AJUSTE_CARRO{};

/** AJUSTE DA MOTO (dados): o que muda em relação ao carro. Massa (com o piloto) e torque ficam em CarSpec. */
struct AjusteMoto {
  float meiaLargura = 0.14f;  // m: colisão estreita, para o pedal não raspar no chão com a moto deitada
  float deita = 40.f;         // graus de inclinação máxima na curva
  float curva = 37.f, curvaRapido = 31.f; // graus que o guidão pede: devagar e a 30 m/s (o pneu segura; mais que isto ela derrapava e caía)
  float guidao = 4.2f;        // 1/s: a moto precisa deitar antes de virar
  float motorInercia = 0.12f, motorAtrito = 0.05f; // kg·m² e 1/s: com os do carro (0,5 e 0,2) o atrito comia o motor e ela parava em 57 km/h
  float mola = 4200.f, amort = 850.f; // N·m/rad e N·m·s/rad da força que deita e levanta a moto
  float esterco = 30.f;       // graus do guidão parado (andando, o Jolt limita pela inclinação)
  float reMax = 1.4f;         // m/s: empurra com o pé, moto não tem ré
  float freioFrente = 340.f, freioTras = 130.f, freioMao = 500.f; // N·m
  float arrasto = 0.36f;      // N por (m/s)²
  float pecaMotor = 0.5f;     // parte do ganho da peça de motor: leve, com tudo a roda patina e continua empurrando no começo da freada
  float aprumo = 26.f, aprumoAmort = 7.f; // 1/s² e 1/s: no ar ou caída, volta a ficar em pé
};
inline constexpr AjusteMoto AJUSTE_MOTO{};

/** Comandos do motorista (vêm do teclado, do joystick de toque ou da IA). Separado da física. */
struct DriveInput { float throttle = 0, steer = 0, brake = 0, handbrake = 0; bool estacionado = false; }; // estacionado: ninguém ao volante, freios travados

/**
 * Moto: a mesma classe com 2 rodas e o controlador de motocicleta do Jolt (deita na curva e se equilibra sozinha).
 * Carro com física real do Jolt: corpo rígido (carroceria + cabine) + VehicleConstraint (4 rodas com
 * suspensão, motor, câmbio e diferencial traseiro). Modelo do tipo escolhido (CarModels): 1 malha da
 * carroceria + 4 rodas desenhadas na pose real da suspensão. Criado fora do laço; no laço só recebe
 * comandos e é desenhado.
 */
class Vehicle {
public:
  float aderenciaPista = 1.f; // atrito dos pneus: 1 seco, menos na chuva (world/Clima)
  void create(Physics &phys, JPH::RVec3 pos, float headingRad, CarType type, Color color);
  /** `dt`: duração do quadro (arrasto do ar e batidas). */
  void drive(Physics &phys, const DriveInput &in, float dt);
  /** Matriz do banco do motorista no mundo (Multidao::desenharNoBanco). */
  Matrix banco(Physics &phys) const;
  /** Vidros transparentes: no passo dos vidros (ModelosCarro::comecarVidros). */
  void drawVidros(Physics &phys, const Material &mat) const;
  /** O que se vê do carro: portas, volante, freio, setas e amassados. */
  ModelosCarro::Pose pose() const;
  float massa() const { return carSpec(type).massKg; }
  bool amassado() const { return dano[0] + dano[1] + dano[2] + dano[3] > 0.01f; }
  /** Peças da oficina (game/Economia): multiplicam motor, freios e aderência; `lataria` é quanto do amassado passa. 1 = original. */
  struct Pecas { float motor = 1, freios = 1, pneus = 1, lataria = 1; };
  void equipar(Physics &phys, const Pecas &p);
  void consertar() { for (float &d : dano) d = 0; }
  /** `longe`: versão simples do modelo (mapa de sombra, carro distante). */
  void draw(Physics &phys, const Material &mat, bool longe = false) const;
  /** Tira do mundo (não colide nem gasta física) ou devolve: os de serviço só existem durante o trabalho. */
  void noMundo(Physics &phys, bool sim);
  /** Guarda na garagem: sai do mundo e vai para longe, onde nenhuma distância o alcança; `teleport` o traz de volta. */
  void guardar(Physics &phys);
  /** Põe o carro parado em (x,y,z) virado para `heading` (testes, reaparecer). */
  void teleport(Physics &phys, float x, float y, float z, float heading);
  /** Se caiu abaixo do relevo (o bloco do mapa ainda não chegou), volta para cima dele com a mesma velocidade. */
  void resgatar(Physics &phys, float chao);
  /** Desenho suave em telas rápidas: a física anda de 1/60 em 1/60 s e a tela pode andar a 90, 120 ou 144 Hz.
   *  `antesDoPasso` guarda a pose antes de cada passo; `suavizar(k)` põe a pose visível a k (0..1) do caminho até a atual.
   *  position/forward/right, o desenho e o banco usam a pose visível: câmera, carro e motorista andam juntos. */
  void antesDoPasso(Physics &phys);
  void suavizar(Physics &phys, float k);
  Vector3 position(Physics &phys) const;
  Vector3 forward(Physics &phys) const;
  Vector3 right(Physics &phys) const;
  /** Moto ou bicicleta deitada no chão depois do tombo. */
  bool caida() const { return tombada; }
  /** Altura do centro do quadro como é desenhado, já assentado no piso da rua (m). */
  float alturaDesenhada() const { return noPiso().m13; }
  static constexpr float DEITADA = 0.24f; // m do piso ao centro do quadro com a moto deitada
  float speed(Physics &phys) const; // m/s (positivo para frente)
  float halfW() const { return carSpec(type).halfW; }
  JPH::BodyID body;
  CarType type = CarType::SEDAN;
  /** Altura do piso DESENHADO (asfalto, calçada ou terreno) em (x,z) do mundo. */
  using Altura = float (*)(void *, float, float);
  /** Mede, em cada roda, quanto o piso desenhado fica acima do ponto em que ela toca o chão da física. Um veículo por quadro basta. */
  void medirPiso(Altura altura, void *u);
  /** Leva o desenho até a medida (suave): as rodas ficam no asfalto e a carroceria acompanha a inclinação dele. */
  void assentar(float dt);
  float porta[2] = {0, 0}; // abertura das portas da frente (0 fechada .. 1 aberta): esquerda, direita
  float volante = 0;       // -1 esquerda .. 1 direita (suavizado: o volante e as rodas não pulam)
  /** Água de lago ou rio, `fundo` m: segura o carro, ele afunda até as janelas e o motor afoga. */
  void molhar(Physics &phys, float fundo, float dt);
  bool afogado() const { return afogou; }
  float afunda = 0; bool afogou = false; float tAgua = 0, secoX = 1e9f, secoZ = 0, secoY = 0, secoH = 0; // quanto afundou na tela · s com o motor afogado · último lugar seco
  float dano[4] = {0, 0, 0, 0}; // amassado: frente, trás, esquerda, direita (0..1)
  /** Pancada que acabou de acontecer (m/s de velocidade perdida de uma vez), entregue uma vez; 0 = nada. */
  /** Moto sem piloto depois da batida: deita e fica no chão até alguém subir (`erguer`). */
  void tombar(Physics &phys);
  void erguer(Physics &phys);
  bool tombada = false;
  float bateu() { const float b = pancada; pancada = 0; return b; }
  bool freando = false, fora = false; // fora: tirado do mundo
  /** Quantas rodas o veículo tem (moto: 0 = frente, 1 = trás). */
  /** Roda `i` no chão: ponto no piso desenhado, velocidade do carro ali e quanto a borracha desliza (m/s). Falso = no ar. */
  bool deslize(Physics &phys, unsigned i, Vector3 &ponto, Vector3 &vel, float &desliza) const;
  float giroRoda(unsigned i) const; // m/s na borda do pneu (testes)
  unsigned nRodas() const { return duasRodas(type) ? 2u : 4u; }
  float pedal = 0;         // bicicleta: giro da pedivela (rad)
  int seta = 0;            // -1 esquerda, 1 direita (pisca)
  Color cor = WHITE; // pintura (o carro roubado do trânsito passa a cor dele para cá)
private:
  Matrix noPiso() const; // pose visível já assentada no piso desenhado
  float pisoAlvo[4]{}, pisoRoda[4]{}; // m acima do chão da física, por roda
  JPH::Vec3 vAntes = JPH::Vec3::sZero(); // velocidade no quadro anterior (batida = mudança brusca)
  void firmar(Physics &phys);  // teleporte: não há caminho entre a pose velha e a nova
  JPH::RMat44 visivel() const { return JPH::RMat44::sRotationTranslation(rotV, posV); }
  JPH::RVec3 posA = JPH::RVec3::sZero(), posV = JPH::RVec3::sZero(); // antes do último passo · visível agora
  JPH::Quat rotA = JPH::Quat::sIdentity(), rotV = JPH::Quat::sIdentity();
  Pecas pecas; float freioDeFabrica[4]{};
  float pancada = 0, somaTranco = 0, tTranco = 0; // a mesma batida dura alguns quadros: soma e entrega de uma vez
  float solta = 0;         // 0..1: quanto a traseira está solta pelo freio de mão
  float tSeta = 0;         // s até a seta desligar sozinha
  JPH::Ref<JPH::VehicleConstraint> vc;
};
