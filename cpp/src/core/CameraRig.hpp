#pragma once
#include "raylib.h"
class Physics;
/**
 * CÂMERA EM TERCEIRA PESSOA (porte do CameraRig.js do jogo web).
 *  - a pé: 4,2 m, mira no ombro (1,55 m);
 *  - no carro: 8 m + 0,08 × velocidade; 1 s sem mexer na câmera, ela volta sozinha para trás do carro (pitch 0,28);
 *  - o campo de visão abre com a velocidade (70° + 0,35 × m/s);
 *  - não atravessa parede (raio do alvo até a câmera contra o que é estático) nem entra no morro.
 * Estado em campos simples, sem alocação. `ATJ_CAMERA=dist,pitch,giro` fixa a câmera para capturas.
 */
struct CameraRig {
  Camera3D cam{};
  float yaw = 0, pitch = 0.35f, dist = 4.2f;
  float distFixa = 0;   // ATJ_CAMERA (capturas): distância fixa
  float ocioso = 0;     // segundos sem mexer na câmera

  /** Começa olhando na direção `yaw0` (lê ATJ_CAMERA). */
  void iniciar(float yaw0);
  /** Quanto dá para ir de `de` até `ate` (0..1) sem bater no que é estático (prédio, muro, chão). */
  static float livre(const Physics &phys, Vector3 de, Vector3 ate);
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
