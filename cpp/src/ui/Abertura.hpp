#pragma once
#include "render/Hud.hpp"
#include <memory>
/**
 * VÍDEO DE ABERTURA no PC e no Android (no navegador quem toca é a página, web/index.html). Arquivo MPEG-1 com som MP2, decodificado pela
 * pl_mpeg na thread principal: ~3 ms por quadro de 1280×720 num núcleo de 2,1 GHz. A cor (YCbCr → RGB) é feita na placa de vídeo.
 * O relógio é o do SOM que já saiu: se o jogo engasgar carregando o mapa, a imagem alcança o som em vez de atrasar.
 * Sem o arquivo, ou se ele não abrir, `tocando()` já nasce falso e o título aparece direto.
 */
class Abertura {
public:
  explicit Abertura(const char *arquivo);
  ~Abertura();
  Abertura(const Abertura &) = delete; Abertura &operator=(const Abertura &) = delete;
  bool tocando() const { return bool(p) ; }
  /** Um quadro inteiro (BeginDrawing a EndDrawing). Toque, clique, Enter, Espaço, Esc ou A/B/START pulam. */
  void quadro(const Hud::Fontes &f, float W, float H, float escala);
  /** Segundos de vídeo já mostrados e quadros decodificados (testes). */
  float tempo() const; int quadros() const;
private:
  struct Estado;
  std::unique_ptr<Estado> p;
};
