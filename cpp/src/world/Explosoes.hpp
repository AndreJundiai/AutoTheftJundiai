#pragma once
#include "raylib.h"
#include <array>
#include <memory>
/**
 * EFEITOS DE EXPLOSÃO, FOGO E PÓ DE ROCHA (Effekseer, MIT). Os desenhos são do jogo: feitos em código em tools/efeitos e gravados em
 * data/efeitos. No navegador e no Android usa o caminho OpenGL ES 2 da biblioteca, que roda em WebGL 2 (o caminho ES 3 dela mapeia
 * buffers, e isso o WebGL não faz). A memória sai do mesmo pool do Jolt: nada vem do sistema no laço. Se não abrir, o jogo segue
 * só com as faíscas próprias (world/Faiscas).
 */
class Explosoes {
public:
  static constexpr int FOGOS = 6; // tambores queimando ao mesmo tempo
  Explosoes(); ~Explosoes();
  /** Com a janela aberta e depois de Alloc::install. `leve`: metade das partículas ao mesmo tempo. */
  bool abrir(const char *pasta, bool leve);
  void fechar();
  bool pronto() const { return dentro != nullptr; }
  void explodir(Vector3 p);
  void rocha(Vector3 p);
  /** Fogo preso a uma coisa (`chave`): chamar todo quadro; quando parar de chamar, apaga sozinho. */
  void fogo(int chave, Vector3 p);
  void update(float dt);
  /** Dentro do BeginMode3D, depois dos opacos. Sem efeito vivo, não custa nada. */
  void desenhar();
  int particulas() const;
private:
  struct Dentro; std::unique_ptr<Dentro> dentro;
  struct Chama { int chave = -1, h = -1; bool viva = false; }; std::array<Chama, FOGOS> chama{};
};
