#pragma once
#include "physics/Physics.hpp"
#include "world/Rocha.hpp"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
class Streamer;
/**
 * PEDREIRA (lugar fictício, num campo vazio fora da área urbana): a rocha abre com soco, chute e carga de demolição, em buracos e túneis.
 * Uma thread própria acha o terreno, monta o volume (world/Rocha) e refaz só os pedaços tocados, com a colisão deles; a thread do jogo só
 * entrega pedidos e, quando o lote fica pronto, troca malha e colisão no mesmo quadro (sem fresta). Os buffers têm tamanho fixo.
 * Longe dali não há malha, corpo nem desenho: só os 115 KB do volume, com os buracos já feitos (valem até fechar o jogo).
 */
class Pedreira {
public:
  struct Ajuste { float golpe = 1.55f, carga = 4.4f, alcance = 2.3f, perto = 420.f, longe = 560.f, pavio = 4.f; int cargas = 4; } ajuste; // m do buraco do golpe e da carga · m do braço · m em que aparece e some · s do pavio · cargas acesas ao mesmo tempo
  Pedreira() = default; ~Pedreira(); Pedreira(const Pedreira &) = delete; Pedreira &operator=(const Pedreira &) = delete;
  /** Antes do primeiro bloco do mapa: lê do cache onde é a pedreira, ou manda a thread procurar. */
  void iniciar(Streamer &m, std::uint32_t semente);
  /** Troca a semente enquanto a rocha ainda não foi montada (tela de título). */
  void setMundo(std::uint32_t n) { semente = n; }
  void parar();
  /** Pedidos, chegada de lotes, aparecer e sumir. Todo quadro. */
  void update(Physics &p, Streamer &m, float x, float z);
  bool achou() const { return cava.ok; }
  const Cava &onde() const { return cava; }
  /** Pronta para pisar (malha e colisão no lugar). */
  bool viva() const { return montada; }
  bool dentro(float x, float z) const { return cava.ok && cava.dentro(x, z) > 0; }
  /** Abre um buraco de raio r em p (na próxima folga da thread). */
  void cavar(Vector3 p, float r);
  /** Golpe do jogador (Player::Golpe) na rocha à frente: chute cava para baixo, soco cava reto. Devolve onde pegou. */
  bool golpear(Physics &p, Vector3 pe, float rumo, int golpe, Vector3 &ponto);
  /** Altura da superfície mais alta. */
  float topo(float x, float z) const;
  /** Muda quando o chão muda (ai/Peoes refaz os caminhos). */
  std::uint32_t versao() const { return nVersao; }
  template <class F> void forEachPedra(F &&f) const { if (montada) rocha.forEachSolta(f); }
  const float *topos() const { return alturas.data(); }
  /** Rocha que perdeu o apoio e caiu desde a última pergunta: onde e quantos metros cúbicos. */
  bool tirarQueda(Vector3 &onde, float &volume);
  void desenhar(const Material &mat) const;
  void descarregar(Physics &p);
  bool ocupada() const { return pedidos > 0; }
  int buracos = 0, refeitos = 0, quedas = 0; float msLote = 0; // estatística (teste)
private:
  static constexpr int LOTE = 10, FILA = 16; // pedaços por lote; pedidos de escavação à espera
  struct Gpu { unsigned vao = 0, vbo = 0, ibo = 0; int nI = 0; BoundingBox caixa{}; JPH::BodyID corpo; bool noMundo = false; };
  struct Pedido { Vector3 p; float r; };
  void laco();
  void receber(Physics &p);
  void sumir(Physics &p);
  void sumirLote(); // devolve o lote à thread
  Streamer *mapa = nullptr; std::atomic<std::uint32_t> semente{1}; std::string arquivo;
  Cava cava; bool montada = false, comGpu = false, afundada = false;
  std::array<Gpu, Rocha::PEDACOS + 1> gpu{};
  std::vector<float> alturas; std::uint32_t nVersao = 0;
  Vector3 quedaOnde{}; float quedaVol = 0;
  // ---- da thread (o jogo só mexe com o mutex) ----
  Rocha rocha; std::thread th; std::mutex m; std::condition_variable cv; bool fim = false, procurar = false, tudo = false;
  std::array<Pedido, FILA> fila{}; int nFila = 0; std::atomic<int> pedidos{0}; int pedidosDoLote = 0;
  std::array<Rocha::Malha, LOTE> lote; int nLote = 0; std::atomic<bool> cheio{false}; bool ultimo = false; // `cheio`: o lote é do jogo até ele devolver
  std::vector<float> alturasNovas; Vector3 caiuOnde{}; int caiu = 0; float msNovo = 0; int buracosNovos = 0;
  Cava achada; std::atomic<bool> temAchada{false};
};
