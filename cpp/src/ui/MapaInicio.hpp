#pragma once
#include "map/Endereco.hpp"
#include "map/MapaTiles.hpp"
#include "raylib.h"
#include "render/Hud.hpp"
#include <memory>
class Guia; class PlacesIndex; struct Projection;
/**
 * MAPA DE PARTIDA (antes de jogar): um mapa de Jundiaí "com cara de app de mapa", feito com os dados do próprio
 * jogo (Overture Maps: ruas, prédios, água, parques e endereços). O jogador procura um endereço ("Rua do Retiro,
 * 663"), um lugar do Guia, ou toca no mapa; aparece o alfinete vermelho, o endereço e o botão JOGAR AQUI — o
 * jogo começa nesse ponto. Sem escolher nada, começa no Empório da Resenha, como sempre.
 *
 * Controles: arrastar = mover; roda do mouse / pinça / botões + e − = zoom; toque = escolher o ponto; no celular
 * um teclado na tela (o raylib não abre o teclado do sistema). Ladrilhos desenhados numa thread (map/MapaTiles)
 * e busca numa outra (map/Endereco); aqui só entrada, cópia das imagens prontas e desenho.
 */
namespace MapaInicio {
enum class Acao { NADA, JOGAR, VOLTAR };

class Tela {
public:
  Tela(const Hud::Fontes &f, const Guia &g, const PlacesIndex &idx, const Projection &p, const char *arquivoEstilo);
  ~Tela();
  /** Fecha sem esperar os downloads: solta as texturas e manda as threads pararem. Só destruir quando `parou()` (ver MapaTiles::mandarParar). */
  void encerrar();
  bool parou() const { return (!tiles || tiles->parou()) && (!busca || busca->parou()); }
  /** Um quadro (entrada + desenho) no espaço lógico da interface: chamar entre BeginMode2D(escala) e EndMode2D. */
  Acao quadro(float W, float H, float escala, float dt);
  /** Ponto escolhido (lon, lat) e se é o ponto padrão (Empório da Resenha). */
  double lon() const { return selLon; }
  double lat() const { return selLat; }
  bool padrao() const { return selPadrao; }
  const char *nome() const { return selTitulo; }
  /** ATJ_DEMO: nome do PNG a capturar depois deste quadro (ou nullptr). */
  const char *fotoPedida() { const char *f = foto; foto = nullptr; return f; }

private:
  struct Slot { MapaTiles::Chave k{-1, 0, 0}; Texture2D tex{}; bool ok = false; unsigned usado = 0; MapaTiles::Rotulo rot[MapaTiles::MAX_ROTULOS]; int nRot = 0; };
  static constexpr int N_SLOTS = 40;
  // vista
  double cx = 0, cy = 0; float zoom = 15.5f; // centro (Web Mercator 0..1) e zoom (256·2^zoom pontos no mundo)
  int nivel(float escala) const;
  Vector2 telaDe(double mx, double my, float W, float H) const;
  void mercDe(Vector2 p, float W, float H, double &mx, double &my) const;
  void zoomEm(float novo, Vector2 p, float W, float H);
  void limitar();
  // ladrilhos
  int acharSlot(int L, int x, int y) const;
  void receber();
  void desenharMapa(float W, float H, float escala);
  void desenharRotulos(float W, float H, float escala);
  void desenharLugares(float W, float H);
  void atualizarLugares();
  // interface
  void desenharBusca(float W, float H, bool toque);
  void desenharCartao(float W, float H, bool toque);
  bool teclado(float W, float H, bool desenha); // teclado na tela; true se o toque foi nele
  void tecla(const char *t);
  void voarPara(double lon, double lat, float z);
  void escolher(double lon, double lat, const char *titulo, const char *sub, bool padrao);
  void demo(float dt);

  const Hud::Fontes &fontes;
  const Guia &guia; const PlacesIndex &lugaresIdx; const Projection &proj;
  EstiloMapa est;
  std::unique_ptr<MapaTiles> tiles;
  std::unique_ptr<BuscaEndereco> busca;
  Slot slots[N_SLOTS]; int nSlots = N_SLOTS; // menos com memória curta
  unsigned relogio = 0;
  MapaTiles::Pronto chegou; // reaproveitado (sem alocar por quadro depois do 1º)
  MapaTiles::Chave quero[96]; int nQuero = 0;
  // lugares do Guia (Web Mercator), atualizados enquanto o índice da cidade termina
  static constexpr int MAX_LUG = 64;
  double lugX[MAX_LUG]{}, lugY[MAX_LUG]{}; bool lugOk[MAX_LUG]{}; int nLug = 0; float lugT = 0;
  // escolha
  double selLon = 0, selLat = 0; bool selPadrao = true, temPino = true, esperaRev = false;
  char selTitulo[96] = "", selSub[112] = "";
  // busca
  char texto[96] = ""; bool digitando = false, mostraRes = false; int verRes = 0;
  BuscaEndereco::Resultado res[BuscaEndereco::MAX_RES]; int nRes = 0;
  bool shift = false, numeros = false;
  // arrasto / pinça
  bool arrastando = false, moveu = false, naUi = false; Vector2 ini{}, ult{}; float pinca0 = 0, zoomPinca0 = 0;
  double tocouT = -1; Vector2 tocouP{};
  // animação do voo até o resultado
  double vooX = 0, vooY = 0; float vooZ = 0, vooT = -1;
  // demo
  float demoT = 0; int demoPasso = 0; const char *foto = nullptr; bool demoOn = false;
  Rectangle rBusca{}, rCartao{}, rJogar{}, rDom{}, rMais{}, rMenos{}, rVoltar{}, rLimpar{}, rLista{}, rAero{};
  double aeroX = 0, aeroY = 0; bool temAero = false; void escolherAeroporto(); // o aeroporto (Web Mercator), assim que o índice o acha
  float ultW = 0, ultH = 0;
  float esc = 1.f; // escala da interface (pontos → pixels)
};
}
