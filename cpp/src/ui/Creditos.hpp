#pragma once
#include "render/Hud.hpp"
#include <array>
#include <string>
#include <vector>
/**
 * CRÉDITOS, LICENÇAS DE TERCEIROS e PRIVACIDADE: três textos de cpp/data/textos numa tela que rola (dedo, roda ou setas).
 * Formato: "# título", "## seção", "> endereço | texto do link" e o resto é parágrafo. As páginas do site saem dos mesmos
 * arquivos (tools/publicar/paginas.py). As linhas são quebradas uma vez, ao abrir ou quando a largura muda.
 */
class Creditos {
public:
  /** `pasta`: onde estão os textos, com a barra no fim. */
  void abrir(const std::string &pasta);
  /** Um quadro da tela. Falso = o jogador voltou. */
  bool quadro(const Hud::Fontes &f, float W, float H, float esc);
  int linhas() const { return int(linhas_.size()); }
  void irPara(int pagina) { pagina_ = pagina; largura_ = 0; rola_ = 0; }
private:
  enum Tipo { TEXTO, TITULO, SECAO, LINK };
  struct Linha { Tipo tipo; std::string texto, url; float y; };
  void quebrar(const Hud::Fontes &f, float larg);
  std::array<std::string, 3> textos_;
  std::vector<Linha> linhas_;
  int pagina_ = 0; float rola_ = 0, altura_ = 0, largura_ = 0, andou_ = 0;
};
