#pragma once
#include "render/MeshData.hpp"
#include "raylib.h"
#include <cstdint>
#include <string>
#include <vector>

/**
 * INTERIORES EXPLORÁVEIS dos lugares reais (Overture places) perto do Empório da Resenha.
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
  enum Layout : std::uint8_t { PRATELEIRAS, MESAS, ATENDIMENTO, VITRINE, OFICINA, ARARAS, HOSPITAL, DELEGACIA, PLATEIA, CASA };
  enum Efeito : std::uint8_t { VIDA, DINHEIRO, CONSERTO, DESCANSO, GARAGEM, ESTILO, NADA }; // CONSERTO, DESCANSO e GARAGEM quem cumpre é o jogo (Interiores::pedido)
  std::string id, nome;
  std::vector<std::string> palavras, comeca, permite; // permite: palavras de `excluir` que não barram este tipo
  float raio = 0, areaMax = 0;                // 0 = os do catálogo
  bool propria = false;                       // casa e garagem do jogador
  Layout layout = PRATELEIRAS;
  Color piso{}, parede{}, destaque{}, balcao{}, detalhe{};
  std::vector<Color> produtos;
  std::string acaoTexto, acaoMsg, acaoEspera; float alimenta = 0; // alimenta: quanto a comida daqui enche (game/Fome)
  float preco = 0, valor = 0, espera = 0; // espera: segundos até poder repetir a ação (saque)
  Efeito efeito = VIDA;
  int clientes = 3;
};

/** Catálogo lido de interiores.json (uma vez, fora do laço; depois só leitura, inclusive pelas threads). */
class CatalogoInteriores {
public:
  bool carregar(const std::string &caminho, bool fraco = false); // fraco: aparelho modesto usa 'raio_fraco_m' (menos memória)
  /** Tipo cujo `nome` começa como em `comeca`, ou cuja alguma palavra aparece na categoria ou no nome (sem acento, minúsculo) no começo de uma palavra; -1 se nenhum
   *  ou se o texto tem uma palavra de `excluir`. */
  int tipoDe(const std::string &categoria, const std::string &nome) const;
  float raioDe(int t) const { const float r = tipos[std::size_t(t)].raio; return r > 0 ? r : raio; }
  float areaDe(int t) const { const float a = tipos[std::size_t(t)].areaMax; return a > 0 ? a : areaMax; }
  /** Tipo pelo id; -1 se não há. */
  int id(const char *q) const { for (std::size_t i = 0; i < tipos.size(); ++i) if (tipos[i].id == q) return int(i); return -1; }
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
  int tipo = -1; bool comida = false; // comida: enche na hora do almoço
  std::string nome;                 // nome do lugar (placa e HUD)
  float portaX = 0, portaZ = 0;     // vão da porta (no plano da fachada)
  float nx = 0, nz = 0;             // normal da porta, para dentro
  float foraX = 0, foraZ = 0;       // um passo para fora da porta, na calçada (ou o pé da rampa)
  float patamar = 0;                // rampa encostada na fachada: meia largura do patamar em frente à porta (0 = degrau ou rampa reta)
  float chaoY = 0;                  // altura do piso
  float atX = 0, atZ = 0, atYaw = 0; // atendente atrás do balcão
  float acX = 0, acZ = 0;           // onde o jogador faz a ação (frente do balcão ou caixa eletrônico)
  Vaga vagas[MAX_VAGAS];
  int nVagas = 0;
  static constexpr int MAX_PRESOS = 3; Vaga presos[MAX_PRESOS]; int nPresos = 0; // atrás da grade da delegacia (não são clientes: estão lá a qualquer hora)
  /** Caminho livre de móveis da porta até o balcão, e os lugares na frente dele: quem entra da rua anda por aqui (ai/Peds::visitar). */
  static constexpr int MAX_BALCAO = 2;
  Vector2 rota[3]{}; int nRota = 0; // 0 = não há caminho reto (a pessoa entra e some da vista)
  Vector2 balcao[MAX_BALCAO]{}; int nBalcao = 0; float balcaoYaw = 0;
  std::vector<Vector2> contorno;    // contorno do prédio (dentro/fora)
  float cx = 0, cz = 0, raio = 0;   // círculo que cobre o prédio (teste rápido)
  std::uint32_t semente = 0;
  /** (x,z) dentro do contorno? */
  bool dentro(float x, float z) const;
};

/** Movimento das lojas pela hora: 0 fechado (madrugada), 1 cheio (almoço). `comida`: lanchonete, padaria, restaurante, bar. */
inline float movimentoLoja(float h, bool comida) {
  const auto pico = [h](float c, float larg) { const float d = (h - c) / larg; return d > -1 && d < 1 ? (1 - d * d) * (1 - d * d) : 0.f; };
  if (h < 6.f || h > 23.f) return 0;
  const float base = h < 7.5f ? (h - 6.f) * 0.2f : h < 21.f ? 0.3f : 0.3f * (23.f - h) * 0.5f;
  const float v = base + (comida ? 0.75f : 0.35f) * pico(12.4f, 1.8f) + 0.4f * pico(18.3f, 2.2f) + (comida ? 0.25f : 0.05f) * pico(8.f, 1.6f);
  return v > 1.f ? 1.f : v;
}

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
/** Quanto a porta no meio da aresta serve para um salão grande (m² aproveitáveis; 0 = não dá no salão). */
float nota(const std::vector<Vector3> &pts, int aresta, float portaU);
/** Largura e altura do vão da porta (a parede de fora do prédio é recortada com estas medidas). */
constexpr float PORTA_L = 1.8f, PORTA_H = 2.5f;
}
