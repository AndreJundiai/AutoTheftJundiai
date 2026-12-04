#pragma once
#include "raylib.h"
#include "physics/Physics.hpp"
#include <Jolt/Physics/Character/CharacterVirtual.h>

/** Comando de movimento a pé, já no mundo (a câmera converte o joystick/teclado). */
struct FootInput { float mx = 0, mz = 0; bool run = false; };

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
