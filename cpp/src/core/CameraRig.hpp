#pragma once
#include "raylib.h"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/BodyID.h>
class Physics;
/**
 * CÂMERA EM TERCEIRA PESSOA (porte do CameraRig.js do jogo web).
 *  - a pé: 4,2 m, mira no ombro (1,55 m);
 *  - no carro: 8 m + 0,08 × velocidade; 1 s sem mexer na câmera, ela volta sozinha para trás do carro (pitch 0,28);
 *  - o campo de visão abre com a velocidade (70° + 0,35 × m/s);
 *  - na ladeira, inclina junto com o carro (vê a subida e a descida); três câmeras no carro e zoom na roda do mouse;
 *  - não atravessa parede (esfera do alvo até a câmera contra o que é estático; volta suave quando abre espaço) nem entra no morro.
 * Estado em campos simples, sem alocação. `ATJ_CAMERA=dist,pitch,giro` fixa a câmera para capturas.
 */
struct CameraRig {
  Camera3D cam{};
  float yaw = 0, pitch = 0.35f, dist = 4.2f;
  float distFixa = 0;   // ATJ_CAMERA (capturas): distância fixa
  /** Câmera no carro: atrás, atrás mais longe e de dentro (tecla V / botão CAM). */
  enum Modo { ATRAS, LONGE, DENTRO, N_MODOS };
  int modo = ATRAS; JPH::BodyID meu; // o veículo do jogador neste quadro: é o único que não segura a câmera
  bool dentro = false;  // neste quadro a câmera está dentro do carro
  float porte = 1.f;    // tamanho do veículo: a moto pede a câmera mais perto
  float zoom = 1.f;     // roda do mouse: 0,6 a 1,8 × a distância
  float olharLado = 0, olharCima = 0; // de dentro: para onde a cabeça está virada (volta sozinha)
  float tremor = 0;     // m: sacode na batida e some sozinho
  float tSac = 0; const struct FiltroSala *sala = nullptr; // jogador perto ou dentro de uma sala no lugar real
  float solta = 99.f;   // m: até onde a câmera pode recuar; encurta na hora e volta devagar
  float recuo = 0, vAntes = 0; // m: arrancada deixa a câmera para trás, freada a traz para perto
  float ocioso = 0;     // segundos sem mexer na câmera

  /** Começa olhando na direção `yaw0` (lê ATJ_CAMERA). */
  void iniciar(float yaw0);
  /** Quanto dá para ir de `de` até `ate` (0..1) sem bater no que é estático (prédio, muro, chão). */
  static float livre(const Physics &phys, Vector3 de, Vector3 ate, const struct FiltroSala *sala = nullptr);
  /** O mesmo com uma esfera de `raio` m: a quina da tela também não atravessa a parede. */
  static float livreEsfera(const Physics &phys, Vector3 de, Vector3 ate, float raio, const struct FiltroSala *sala = nullptr, bool veiculos = false, JPH::BodyID meu = {});
  void trocarModo() { modo = (modo + 1) % N_MODOS; }
  void aproximar(float passos) { zoom = zoom - passos * 0.1f < 0.6f ? 0.6f : zoom - passos * 0.1f > 1.8f ? 1.8f : zoom - passos * 0.1f; }
  /** De dentro do carro: `banco` = matriz do quadril do motorista. */
  void updateDentro(float dt, const Matrix &banco, float vCarro);
  /** Sacudida da pancada (m/s). */
  void bater(float dv) { tremor = tremor > dv * 0.018f ? tremor : dv * 0.018f > 0.35f ? 0.35f : dv * 0.018f; }
  void sacudir(float dt);
  /** Gira pela entrada do quadro (mouse ou dedo). */
  void olhar(float dYaw, float dPitch);
  /**
   * Atualiza a câmera. `alvo`: posição do jogador (a pé) ou do carro; `frenteCarro`: para onde o carro aponta
   * (só dirigindo); `vCarro`: |velocidade| em m/s; `mexeu`: o jogador girou a câmera neste quadro;
   * `altura(x,z)`: chão do relevo (nullptr = sem relevo).
   */
  void update(float dt, bool dirigindo, Vector3 alvo, Vector3 frenteCarro, float vCarro, bool mexeu, const Physics &phys,
              float (*altura)(const void *, float, float), const void *ud);
};
