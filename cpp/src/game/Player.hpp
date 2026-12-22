#pragma once
#include "raylib.h"
#include "physics/Physics.hpp"
#include <Jolt/Physics/Character/CharacterVirtual.h>

/**
 * Comando de movimento a pé, já no mundo (a câmera converte o joystick/teclado).
 * |(mx,mz)| = quanto o jogador empurra (0..1): teclado = 1; joystick de toque = deflexão já sem a zona morta.
 */
struct FootInput { float mx = 0, mz = 0; bool run = false; };

/**
 * AJUSTE DO MOVIMENTO A PÉ (dados, não números soltos no código). Velocidades máximas iguais às do jogo JS
 * (andar 3,2 m/s, correr 6 m/s); a resposta é mais firme que a do JS (que usava 1 - e^(-10 t) e demorava
 * ~0,3 s para chegar e ~0,5 s para parar):
 *  - acelera em rampa linear (0 → 6 m/s em ~0,17 s) e freia mais forte ainda (6 → 0 em ~0,13 s);
 *  - mudar de direção usa a taxa de frear (a curva não passa "pelo zero" devagar);
 *  - o corpo gira para onde o jogador manda (não para onde a velocidade ainda aponta), rápido.
 */
struct AjustePe {
  float andar = 3.2f;        // m/s (teclado sem Shift / joystick no meio)
  float correr = 6.0f;       // m/s (Shift / joystick perto da borda)
  float andarMin = 1.2f;     // m/s com o joystick logo depois da zona morta (como no JS: 1,2 + 2,4 × empurrão)
  float acelerar = 36.f;     // m/s² ganhando velocidade na mesma direção
  float frear = 48.f;        // m/s² parando ou mudando de direção
  float giro = 22.f;         // 1/s: rapidez com que o corpo vira para a direção comandada
  float gravidade = 9.81f;   // m/s²
  float paradoAbaixo = 0.25f; // m/s: abaixo disso conta como parado (animação e rumo)
};

/**
 * Jogador a pé: CharacterVirtual do Jolt (desliza em paredes, sobe degrau, sem corpo rígido "pulando")
 * + modelo realista Nathan (glTF do jogo web) com a animação de andar. Nada aloca no loop: a animação
 * deforma os vértices nos buffers já existentes.
 */
class Player {
public:
  void create(Physics &phys, JPH::RVec3 pos, const char *modelPath);
  void updateFoot(Physics &phys, const FootInput &in, float dt);
  void draw(float dt);
  void teleport(JPH::RVec3 pos);
  void unload();
  void setShader(Shader s) { for (int i = 0; i < model.materialCount; ++i) model.materials[i].shader = s; }
  Vector3 position() const;
  float heading = 0, speed = 0;
  bool visible = true;
  float piso = 0; // altura da calçada/rua desenhada sobre o relevo onde ele pisa (só visual, suavizada pelo laço)
  AjustePe ajuste;
  /** Liga o shader do mundo no Nathan do jogador (luz do sol e névoa como o resto da cena). */
  void usarShader(const Shader &sh) { for (int i = 0; i < model.materialCount; ++i) model.materials[i].shader = sh; }
private:
  JPH::Ref<JPH::CharacterVirtual> ch;
  JPH::CharacterVirtual::ExtendedUpdateSettings upd;
  Model model{};
  ModelAnimation *anims = nullptr;
  int animCount = 0, walkAnim = 0;
  float animFrame = 0, scale = 1, feet = 0;
  bool yUp = true;
  float vx = 0, vz = 0;
};
