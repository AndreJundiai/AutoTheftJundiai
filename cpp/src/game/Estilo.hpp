#pragma once
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>
/**
 * ESTILO DO ANDRÉ (etapa 3): o que ele tem e o que está usando — camisa, calça, tênis, boné, óculos, cabelo, barba e tatuagem. Só regra e
 * estado, com os dados de data/visual.json; quem pinta é render/Pintura e quem vende é game/Comercio. O que foi comprado fica no guarda-roupa.
 */
class Estilo {
public:
  enum Grupo : int { CAMISA, CALCA, TENIS, BONE, OCULOS, CABELO, BARBA, TATUAGEM, GRUPOS };
  enum Padrao : int { LISO, LISTRAS, FAIXA, OMBROS, RASPADO, FEITA, CHEIA, CAVANHAQUE, UVA, TRIBAL, FAIXAS, N_PADROES };
  static constexpr int MAX_ITENS = 7; // sobra um botão do painel para voltar
  struct Item { std::string nome, missao; float preco = 0; Color cor = WHITE, cor2 = WHITE; int padrao = LISO; };
  struct Dados { std::string id, nome; bool roupa = true; std::vector<Item> itens; };
  bool carregar(const std::string &arquivo);
  const Item *usando(int g) const { return g >= 0 && g < GRUPOS && std::size_t(g) < grupos.size() ? &grupos[std::size_t(g)].itens[std::size_t(usa_[std::size_t(g)])] : nullptr; }
  int qual(int g) const { return usa_[std::size_t(g)]; }
  bool original() const { for (const int u : usa_) if (u) return false; return true; }
  bool tem(int g, int i) const { return i == 0 || (tem_[std::size_t(g)] >> i & 1u) != 0; }
  /** Veste o item; se ainda não é dele, compra. Falso = nada mudou (sem dinheiro, bloqueado ou já está usando). */
  bool escolher(int g, int i, float &dinheiro, bool liberado);
  std::string salvo() const;
  void abrir(const std::string &texto);
  std::vector<Dados> grupos;
  int versao = 0; // muda a cada troca: quem pinta compara
private:
  std::array<int, GRUPOS> usa_{}; std::array<std::uint32_t, GRUPOS> tem_{};
};
