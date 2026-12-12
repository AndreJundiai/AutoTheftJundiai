#pragma once
#include "render/MeshData.hpp"
#include "raylib.h"
#include <cstdint>
#include <string>
#include <vector>

/**
 * INTERIORES EXPLORÁVEIS dos lugares reais (Overture places) perto do Empório Dom Olívio.
 *
 * O prédio do próprio mapa é aberto: ganha uma PORTA na fachada virada para a rua mais perto e o térreo é
 * mobiliado conforme o tipo do lugar (farmácia, banco, padaria, restaurante, lanchonete, bar, mercado, loja).
 * Os tipos (palavras, cores, layout, ação e preço) vêm de DADOS: `src/map/interiores.json`.
 *
 * Esta parte roda na THREAD DE CARREGAMENTO do mapa (ChunkBuilder): piso, paredes internas, teto com lâmpadas,
 * móveis e colisão saem prontos com o bloco. Cada interior vira uma malha própria (um desenho, só de perto) e um
 * `InteriorInfo` com os pontos de jogo (atendente, onde comprar, lugares dos clientes), usado por game/Interiores.
 */

/** Um tipo de interior (uma entrada de interiores.json). */
struct TipoInterior {
  enum Layout : std::uint8_t { PRATELEIRAS, MESAS, ATENDIMENTO, VITRINE };
  enum Efeito : std::uint8_t { VIDA, DINHEIRO };
  std::string id, nome;
  std::vector<std::string> palavras;
  Layout layout = PRATELEIRAS;
  Color piso{}, parede{}, destaque{}, balcao{}, detalhe{};
  std::vector<Color> produtos;
  std::string acaoTexto, acaoMsg;
  float preco = 0, valor = 0, espera = 0; // espera: segundos até poder repetir a ação (saque)
  Efeito efeito = VIDA;
  int clientes = 3;
};

/** Catálogo lido de interiores.json (uma vez, fora do laço; depois só leitura, inclusive pelas threads). */
class CatalogoInteriores {
public:
  bool carregar(const std::string &caminho);
  /** Tipo cujo alguma palavra aparece em `texto` (sem acento, minúsculo) no começo de uma palavra; -1 se nenhum
   *  ou se o texto tem uma palavra de `excluir`. */
  int tipoDe(const std::string &texto) const;
  std::vector<TipoInterior> tipos;
  std::vector<std::string> excluir; // lugares com estas palavras nunca abrem (clínica, escritório, academia…)
  float raio = 900.f, areaMin = 35.f, areaMax = 3500.f;
};

/** Pontos de jogo de um interior montado (coordenadas do mundo). */
struct InteriorInfo {
  /** Lugar para um cliente: parado, sentado ou andando de (x,z) a (x2,z2) e voltando. */
  struct Vaga { float x = 0, z = 0, yaw = 0, x2 = 0, z2 = 0; std::uint8_t pose = 0; };
  enum Pose : std::uint8_t { PARADO, SENTADO, ANDANDO };
  static constexpr int MAX_VAGAS = 16;
  int tipo = -1;
  std::string nome;                 // nome do lugar (placa e HUD)
  float portaX = 0, portaZ = 0;     // vão da porta (no plano da fachada)
  float foraX = 0, foraZ = 0;       // um passo para fora da porta, na calçada
  float chaoY = 0;                  // altura do piso
  float atX = 0, atZ = 0, atYaw = 0; // atendente atrás do balcão
  float acX = 0, acZ = 0;           // onde o jogador faz a ação (frente do balcão ou caixa eletrônico)
  Vaga vagas[MAX_VAGAS];
  int nVagas = 0;
  std::vector<Vector2> contorno;    // contorno do prédio (dentro/fora)
  float cx = 0, cz = 0, raio = 0;   // círculo que cobre o prédio (teste rápido)
  std::uint32_t semente = 0;
  /** (x,z) dentro do contorno? */
  bool dentro(float x, float z) const;
};

/** Malha de UM interior (vira um pedaço próprio do bloco, desenhado só de perto). */
struct MalhaInterior { MeshData malha; BoundingBox caixa{}; };

namespace InteriorGeo {
/**
 * Monta o interior do prédio de contorno `pts` (sentido HORÁRIO visto de cima, y = chão em cada ponto), com a
 * porta no meio da aresta `aresta` (de pts[aresta] a pts[aresta+1]). Piso em `chaoY`, teto em `tetoY`.
 * Escreve a malha em `out`, a colisão (piso e móveis) em cv/ci e os pontos de jogo em `info`.
 * Devolve false SEM escrever nada se não cabe um salão (o prédio fica fechado).
 */
bool montar(const CatalogoInteriores &cat, int tipo, const std::vector<Vector3> &pts, int aresta, float portaU, float chaoY, float tetoY,
            std::uint32_t semente, MalhaInterior &out, std::vector<float> &cv, std::vector<std::uint32_t> &ci, InteriorInfo &info);
/** Largura e altura do vão da porta (a parede de fora do prédio é recortada com estas medidas). */
constexpr float PORTA_L = 1.8f, PORTA_H = 2.5f;
}
