#pragma once
#include "raylib.h"
#include "render/Fog.hpp"
/**
 * GENTE DE VERDADE perto da câmera (porte do RealCrowd/RealHuman do jogo JS): os pedestres mais próximos são
 * desenhados com o modelo realista "Nathan" (Renderpeople, CC-BY 4.0) e os de longe continuam no boneco simples.
 *  - Um modelo para muitas pessoas: o shader do mundo (Fog, material 0) recolore a camiseta branca e o jeans e muda
 *    o tom de pele (uRecolor/uShirt/uPants), então cada pedestre tem roupa e pele diferentes.
 *  - Cada vaga é uma CÓPIA do modelo (malha própria, textura compartilhada): o raylib faz a animação na CPU e
 *    reenvia a malha; com cópias cada pessoa tem seu buffer (sem reenviar o mesmo buffer várias vezes por quadro).
 *  - Sem alocação no laço: vagas fixas, contador zerado a cada quadro (comecar) e uniforms gravados direto.
 */
class Gente {
public:
  static constexpr int MAX = 10;
  /** Carrega `vagas` cópias do modelo (0 = desligado) e liga o shader do mundo nelas. */
  bool load(const char *path, int vagas, const Fog::State &fog);
  void unload();
  bool pronto() const { return n > 0; }
  /** Início do desenho de cada quadro: posição da câmera; libera as vagas. */
  void comecar(Vector3 cam) { camPos = cam; usadas = 0; }
  /** Há vaga e (x,z) está perto o bastante da câmera? */
  bool cabe(float x, float z, float alcance) const;
  float dist2(float x, float z) const { const float dx = x - camPos.x, dz = z - camPos.z; return dx * dx + dz * dz; }
  int vagasLivres() const { return n - usadas; }
  /** Desenha uma pessoa (pés em y) virada para `yaw`, no quadro `frame` da caminhada; variante escolhe roupa e pele. */
  void desenhar(const Fog::State &fog, float x, float y, float z, float yaw, float frame, int variante);
  /** Fim: desliga a recoloração (o material 0 volta a ser só textura × cor para carros e árvores). */
  void fim(const Fog::State &fog) const;
  /** Quadros da caminhada por "fase" do boneco (Peds::phase anda 4,2 × velocidade; o ciclo do Nathan é 30 qps a 1,35 m/s). */
  static constexpr float QUADROS_POR_FASE = 30.f / (4.2f * 1.35f);
  int quadros() const;
private:
  Model mod[MAX]{};
  ModelAnimation *anims = nullptr;
  int animCount = 0, n = 0, usadas = 0;
  float scale = 1, feet = 0;
  bool yUp = true;
  Vector3 camPos{};
};
