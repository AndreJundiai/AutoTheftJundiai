#pragma once
#include "map/ChunkBuilder.hpp"
#include "physics/Physics.hpp"
#include "raylib.h"
#include <array>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

/**
 * Mundo em blocos (streaming), como nos jogos de mundo aberto:
 *  - blocos de 800 m numa grade; os 3×3 em volta do jogador ficam carregados (a névoa esconde o resto);
 *  - 2 a 4 THREADS de carregamento (conforme os núcleos) baixam/decodificam os dados e montam malhas + formas de
 *    colisão, os blocos mais perto do jogador primeiro; cada bloco sai dividido em células de 200 m (ChunkData::pecas);
 *  - a chegada de um bloco é espalhada por vários quadros (sem soluço): malhas à GPU com orçamento de tempo por
 *    quadro, os corpos do Jolt num quadro, e só no quadro seguinte o bloco entra (a malha viária é refeita aí);
 *  - desenho só das células dentro da pirâmide da câmera e aquém da névoa opaca; sombra só das células na área dela.
 * Os quadros em que um bloco entra/sai alocam (é carregamento, não o laço do jogo): `busy` avisa o teste.
 */
class Streamer {
public:
  /** `threads` = 0: min(4, max(2, núcleos − 2)) threads de carregamento. */
  Streamer(Physics &phys, const Projection &proj, Terrain &ter, int threads = 0);
  ~Streamer();
  /** Pede/solta blocos em volta de (px, pz) e envia até 1 bloco pronto. Chamar todo quadro. */
  void update(float px, float pz);
  /** Tempo máximo (ms) de envio de malhas por quadro: folgado nas telas de carregamento, curto durante o jogo. */
  void setOrcamento(float ms) { orcamentoMs = ms; }
  /** Testes: `update` espera os blocos pedidos e os integra sempre na mesma ordem (rodada repetível). O jogo nunca liga. */
  void setSincrono(bool s) { sincrono = s; }
  /** Na tela de título: bloco com pedaço que a rede não entregou não vale (jogando, vale: melhor o chão do que um buraco). */
  std::atomic<bool> exigirInteiro{false};
  /** Algum bloco falhou e está esperando os 10 s para tentar de novo? */
  bool falhou() const { for (const Falha &f : falhas) if (GetTime() < f.ate) return true; return false; }
  void tentarDeNovo() { falhas.clear(); }
  /** Segundos parados à espera dos blocos desde a última chamada. */
  double tirarEspera() { const double e = esperaS; esperaS = 0; return e; }
  /** Há bloco pedido ou entrando? */
  bool chegando() const { return inFlight.load() > 0 || entrando != nullptr; }
  static constexpr float ORCAMENTO_CARGA = 10.f, ORCAMENTO_JOGO = 2.f;
  void draw(const Camera3D &cam, const Shader &fog) const;
  bool soInterior = false; // quem está numa sala sem janela (cinema): só o interior do prédio, sem rua nem vizinhos
  bool cortaTapados = !std::getenv("ATJ_SEM_CORTE"); // (ATJ_SEM_CORTE=1: para comparar) não desenha o que está inteiro atrás dos prédios (render/Horizonte)
  /** Folhas recortadas das árvores de perto, com o shader de render/Ramos (depois do draw). */
  void drawRamos(const Camera3D &cam, const Shader &sh) const;
  /** Passada da sombra (dentro do BeginMode3D da câmera do sol): só as células de prédios e árvores dentro da área
   *  da sombra (pirâmide da câmera do sol e raio r em volta de `foco`), com o shader de profundidade. */
  void drawCasters(Vector3 foco, float r, const Shader &depth) const;
  /** Placas de turismo (lugares do Guia) perto da câmera: poste + nome virado para a câmera. */
  void drawSigns(const Camera3D &cam, const Texture2D *signTex, int nTex) const;
  void setGuia(const Guia *g) { builder.setGuia(g); }
  /** Cidade da viagem ligada (nulo: só o mapa real). Trocar só com o jogador longe da região dela. */
  void setCidade(const CityGenerator *c) { cidade = c; ter.setCidade(c); builder.setCidade(c); }
  /** Bairro ou parque da cidade de viagem em (x, z); nulo em Jundiaí. */
  const char *nomeBairro(float x, float z) const; const char *nomeCidade() const;
  void setNomes(const Nomes *n) { builder.setNomes(n); }
  /** Lugar do Empório da Resenha (ver ChunkBuilder::acharDom): antes do 1º update. */
  DomPose acharDom(float sx, float sz) { return builder.acharDom(sx, sz); }
  /** Começa a baixar (só para o cache em disco) os dados dos 3×3 blocos em volta de (px, pz) — chamar logo antes do
   *  acharDom: a rede trabalha enquanto ele roda e a montagem dos blocos depois só lê do disco. */
  void prebaixar(float px, float pz);
  /** Névoa opaca (f >= NEVOA_OPACA) para a densidade do shader: 1 − exp(−(d·dens)²) = F → d = √(−ln(1−F)) / dens. */
  static float distanciaOpaca(float densidade) { return std::sqrt(-std::log(1.f - NEVOA_OPACA)) / densidade; }
  /** Distância (m) a partir da qual o mapa da rua some na névoa (world/Serra continua dali). */
  float opaca() const { return distLonge; }
  /** Distâncias de desenho derivadas da névoa (do ponto mais perto da célula à câmera): nada além da névoa opaca;
   *  árvores e postes até FRACAO_PROPS dela (lá a névoa já cobre ~85%: somem sem "estalo"). */
  /** Está dentro de um lago ou represa? (falso fora dos blocos carregados) */
  bool naAgua(float x, float z) const;
  /** Está debaixo da mata da serra? (falso fora dos blocos carregados) */
  bool naMata(float x, float z) const;
  /** Procura o terreno da pedreira (thread de fundo; baixa ruas, prédios e áreas dos blocos candidatos). */
  bool acharPedreira(Cava &c) { return builder.acharPedreira(c); }
  /** Troca o número do mundo (map/Semente): os blocos montados com o anterior saem e voltam do cache. Só na tela de título. */
  void setMundo(std::uint32_t n) { builder.setMundo(n); }
  /** Afunda o relevo da pedreira. Falso: o bloco dela já está montado ou a caminho (tentar de novo depois que ele sair). */
  bool abrirCava(const Cava &c) {
    const int cx = int(std::floor(c.x / ChunkData::SIZE)), cz = int(std::floor(c.z / ChunkData::SIZE)); if (isLive(cx, cz) || isRequested(cx, cz) || (entrando && entrando->cx == cx && entrando->cz == cz)) return false;
    ter.cavar(c); return true;
  }
  // ---- prédios derrubados (map/Ruinas)
  /** Lista inteira (jogo salvo, troca de cidade): os blocos que mudam são montados de novo. */
  void definirRuinas(std::vector<Vector2> v);
  /** Derruba o prédio que tem `p` dentro: o bloco é montado de novo numa thread e troca de uma vez só. */
  void derrubar(Vector2 p);
  /** O prédio de pé mais perto de (x, z), até `raio` metros do contorno; nulo se não há. O ponteiro vale até o próximo `update`. */
  const PredioAlvo *predioPerto(float x, float z, float raio) const;
  /** A quadra de sepultamentos carregada mais perto de (x, z), até `raio` metros. */
  bool campoSanto(float x, float z, float raio, CampoSanto &c) const { bool ok = false; for (const Live &l : live) for (const CampoSanto &q : l.campos) if (const float d = std::hypot(q.x - x, q.z - z); d < raio) { raio = d; c = q; ok = true; } return ok; }
  /** Algum bloco à espera de ser montado de novo? */
  bool refazendo() const { for (const Live &l : live) if (l.velho) return true; return false; }
  float alturaNatural(float x, float z) const { return ter.heightNatural(x, z); }
  float altitudeOrigem() const { return ter.origem(); }
  void setNevoa(float densidade) { distLonge = distanciaOpaca(densidade); distProps = distLonge * FRACAO_PROPS; }
  /** Até onde árvores e postes usam a versão completa (m), conforme a qualidade. */
  void setLodProps(float m) { distLodProps = m; }
  static constexpr float NEVOA_OPACA = 0.995f;  // fração da névoa a partir da qual nada aparece
  static constexpr float FRACAO_PROPS = 0.6f;   // árvores/postes: fração da distância opaca
  /** Todos os trechos de rua carregados (para a malha viária) — muda quando `version` muda. */
  void roadLists(std::vector<const std::vector<RoadPiece> *> &out) const { out.clear(); for (const Live &l : live) out.push_back(&l.pieces); }
  template <class F> void forEachPlace(F &&f) const { for (const Live &l : live) for (const PlaceInfo &p : l.places) f(p); }
  /** Prédios exploráveis carregados (world/Interiores). */
  template <class F> void forEachInterior(F &&f) const { for (const Live &l : live) for (const InteriorInfo &p : l.interiores) f(p); }
  template <class F> void forEachLetreiro(F &&f) const { for (const Live &l : live) for (const LetreiroInfo &p : l.letreiros) f(p); }
  /** Há tronco ou poste entre `a` e `b` (visto de cima)? Para trechos curtos: a câmera das conversas. */
  bool tapado(Vector3 a, Vector3 b) const {
    const float vx = b.x - a.x, vz = b.z - a.z, l2 = vx * vx + vz * vz + 1e-6f;
    for (const Live &l : live) for (const Vector3 &p : l.troncos) {
      const float t = std::clamp(((p.x - a.x) * vx + (p.z - a.z) * vz) / l2, 0.f, 1.f), dx = a.x + vx * t - p.x, dz = a.z + vz * t - p.z;
      if (dx * dx + dz * dz < (p.y + 0.12f) * (p.y + 0.12f)) return true;
    }
    return false;
  }
  /** Árvore da serra mais perto do ponto, até `raio` metros; falso se não há. */
  bool troncoPerto(float x, float z, float raio, Vector3 &sai) const {
    float m = raio * raio; bool achou = false;
    for (const Live &l : live) for (const Vector3 &p : l.arvoresMata) { const float dx = p.x - x, dz = p.z - z, d = dx * dx + dz * dz; if (d < m) { m = d; sai = p; achou = true; } }
    return achou;
  }
  /** O que atrapalha a passagem nas calçadas, como segmentos (x,z)-(x,z): paredes, bancos, muros, troncos. */
  template <class F> void forEachBarreira(F &&f) const {
    for (const Live &l : live) {
      for (const Vector4 &b : l.barreiras) f(b);
      for (const Vector3 &p : l.troncos) f(Vector4{p.x - p.y, p.z, p.x + p.y, p.z});
    }
  }
  template <class F> void forEachArvoreMata(F &&f) const { for (const Live &l : live) for (const Vector3 &p : l.arvoresMata) f(p); }
  /** Placas, lixeiras, bancos...: o que pode ser arrancado (world/Objetos). */
  template <class F> void forEachSolto(F &&f) const { for (const Live &l : live) for (const Solto &s : l.soltos) f(s); }
  /** Tira do desenho do bloco a peça solta em (x,z): daí em diante quem a desenha é world/Objetos. */
  void arrancar(float x, float z);
  /** Alguma peça arrancada a menos de `r` m daqui? (quem estava sentado no banco sai) */
  bool faltaPeca(float x, float z, float r) const {
    bool sim = false; if (arrancadas) forEachSolto([&](const Solto &s) { sim = sim || (s.arrancado && (s.x - x) * (s.x - x) + (s.z - z) * (s.z - z) < r * r); });
    return sim;
  }
  int arrancadas = 0;
  /** Árvores e postes: x, raio, z. */
  template <class F> void forEachTronco(F &&f) const { for (const Live &l : live) for (const Vector3 &p : l.troncos) f(p); }
  template <class F> void forEachMacico(F &&f) const { for (const Live &l : live) for (const auto &m : l.macicos) f(m); }
  template <class F> void forEachSitio(F &&f) const { for (const Live &l : live) for (const SitioInfo &s : l.sitios) f(s); }
  /** Estradas de terra dos blocos carregados (game/VidaRoca monta a malha dela). */
  void listasDeTerra(std::vector<const std::vector<RoadPiece> *> &out) const { out.clear(); for (const Live &l : live) out.push_back(&l.terras); }
  template <class F> void forEachRua(F &&f) const { for (const Live &l : live) for (const RoadPiece &r : l.pieces) f(r); }
  template <class F> void forEachLuz(F &&f) const { for (const Live &l : live) for (const Vector3 &p : l.luzes) f(p); }
  template <class F> void forEachShopping(F &&f) const { for (const Live &l : live) for (const ShoppingInfo &p : l.shoppings) f(p); }
  template <class F> void forEachPontoOnibus(F &&f) const { for (const Live &l : live) for (const PontoOnibus &p : l.pontosOnibus) f(p); }
  /** Parques vivos carregados (world/Parques). */
  template <class F> void forEachParque(F &&f) const { for (const Live &l : live) for (const ParqueInfo &p : l.parques) f(p); }
  void setParques(const CatalogoParques *c) { builder.setParques(c); }
  /** Tipos de interior para os blocos montados daqui em diante. */
  void setShoppings(const DadosShopping *d) { builder.setShoppings(d); }
  void setInteriores(const CatalogoInteriores *c) { builder.setInteriores(c); }
  std::uint32_t version = 0; // muda quando um bloco entra (o que saiu, longe, some da malha viária junto com a próxima entrada)
  /** Espera o bloco de (px, pz) ficar pronto (tela de carregamento). */
  bool loadBlocking(float px, float pz, float timeoutS);
  /** Ponto de rua mais perto (para pôr o carro na rua). */
  bool nearestRoad(float x, float z, Vector3 &pos, float &heading, float *largura = nullptr) const;
  /** Nome da rua mais perto (até 25 m) ou nullptr. O texto vive enquanto o bloco estiver carregado. */
  const char *nomeRua(float x, float z) const;
  float height(float x, float z) const { return ter.height(x, z); }
  int chunks() const { return int(live.size()); }
  int buildings() const { int n = 0; for (const Live &l : live) n += l.nBuildings; return n; }
  int roads() const { int n = 0; for (const Live &l : live) n += l.nRoads; return n; }
  int pending() const { return inFlight.load() + int(entrando != nullptr); } // o que está entrando ainda não pode ser pisado
  bool ready(float px, float pz) const { return isLive(int(std::floor(px / ChunkData::SIZE)), int(std::floor(pz / ChunkData::SIZE))); }
  bool busy = false; // este quadro pediu, enviou (parte de) ou descartou um bloco
private:
  /** Pedaço já na GPU: malha, caixa e tipo (Peca::SOLO/PREDIOS/PROPS). Dado simples, percorrido em laço. */
  struct PecaGPU { Mesh malha{}; BoundingBox caixa{}; std::uint8_t tipo = 0; BoundingBox celula{}; };
  struct Live {
    int cx, cz; std::uint32_t mundo = 1; bool velho = false; // velho: um prédio dele caiu; fica no lugar até o novo entrar
    std::vector<PredioAlvo> alvos; std::vector<Vector2> contornos; std::vector<CampoSanto> campos;
    std::vector<PecaGPU> pecas;
    std::vector<PlaceInfo> places;
    std::vector<InteriorInfo> interiores;
    std::vector<ParqueInfo> parques;
    std::vector<LetreiroInfo> letreiros; std::vector<std::vector<Vector2>> lagos;
    std::vector<Vector3> luzes, troncos, arvoresMata; std::vector<Vector4> barreiras; std::vector<Solto> soltos; std::vector<std::array<float, 6>> macicos; std::vector<Horizonte::Parede> paredes;
    std::vector<PontoOnibus> pontosOnibus;
    std::vector<ShoppingInfo> shoppings;
    std::vector<std::uint8_t> mata; // ChunkData::mata
    JPH::BodyID ground, build;
    std::vector<RoadPiece> pieces, terras; std::vector<SitioInfo> sitios;
    std::vector<std::string> nomesRuas;
    int nBuildings = 0, nRoads = 0;
  };
  void worker();
  bool isLive(int cx, int cz) const; bool falta(int cx, int cz) const; // falta: não está, ou está velho
  bool isRequested(int cx, int cz) const;
  /** Avança a chegada do bloco em `entrando` (uma etapa por quadro; malhas com orçamento de tempo). */
  void integrar();
  void unload(std::size_t i);
  /** Solta da GPU até `n` malhas dos blocos que já saíram (o descarte de um bloco inteiro num quadro só trava). */
  void soltarMalhas(int n);
  void pedir(int cx, int cz); // põe na fila das threads (sob o mutex)
  Physics &phys;
  Terrain &ter; const CityGenerator *cidade = nullptr;
  ChunkBuilder builder;
  std::vector<Live> live;
  std::vector<Mesh> saindo; // malhas de blocos que saíram, à espera de serem soltas aos poucos
  std::vector<std::pair<int, int>> requested; // pedidos ainda não enviados à GPU
  struct Falha { int cx, cz; double ate; };
  std::vector<Falha> falhas; // blocos que falharam (sem internet): só tenta de novo depois de 10 s
  std::deque<std::pair<int, int>> todo;        // fila para as threads (cada thread pega o mais perto de alvo)
  struct Prebaixa { float x0, z0, x1, z1; int camada; };
  std::deque<Prebaixa> baixar;                 // tarefas de prebaixar (só depois da fila de montagem)
  int alvoCx = 0, alvoCz = 0;                  // bloco do jogador (sob o mutex): ordena a fila
  std::deque<std::unique_ptr<ChunkData>> prontos; // prontos para enviar
  std::mutex m;
  std::condition_variable cv;
  std::vector<std::thread> threads;
  std::atomic<int> inFlight{0};
  bool stop = false;
  float distLonge = 1e9f, distProps = 900.f;
  float distLodProps = 80.f; // célula a mais que isto da câmera: árvores e postes na versão simples (conforme a qualidade)
  struct Visivel { float d2; const PecaGPU *peca; };
  mutable std::vector<Visivel> visiveis; // prédios deste quadro, do mais perto ao mais longe (capacidade reservada)
  static constexpr float DIST_LOD_SOMBRA = 25.f; // o mesmo na sombra (a silhueta basta)
  static constexpr float DIST_INTERIOR = 60.f; // interior de prédio: só desenha com a câmera perto (o resto é escondido pelas paredes)
  // chegada em etapas (ver integrar): bloco pronto da thread, o Live sendo montado e onde parou
  enum class Etapa : std::uint8_t { MALHAS, CORPOS, ENTRA };
  std::unique_ptr<ChunkData> entrando;
  Live novo{};
  std::size_t proxPeca = 0;
  Etapa etapa = Etapa::MALHAS;
  int quadrosEntrando = 0;
  mutable Horizonte horizonte;
  mutable Material mat{}; // material único dos pedaços (o shader troca: névoa no desenho, profundidade na sombra)
  std::chrono::steady_clock::time_point criado = std::chrono::steady_clock::now();
  bool primeiroPronto = false;
  float orcamentoMs = ORCAMENTO_CARGA; bool sincrono = false; double esperaS = 0; void esperarTodos();
  static constexpr int SOLTAR_POR_QUADRO = 6; // malhas soltas da GPU por quadro
  static constexpr int RADIUS = 1; // 3×3 blocos
  /** O bloco (cx, cz) deve estar carregado com a câmera em (px, pz)? Memória curta (platform/Memoria): só os blocos que a névoa deixa ver. */
  bool precisa(int cx, int cz, float px, float pz, float folga) const;
  float alcanceEconomia() const; // m
  std::size_t bytesTipo[Peca::TIPOS] = {}; // enviados à GPU, por tipo de pedaço (registro)
};
