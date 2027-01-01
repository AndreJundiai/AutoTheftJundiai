#include "map/Streamer.hpp"
#include "net/Http.hpp"
#include "core/Vigia.hpp"
#include "viagem/CityGenerator.hpp"
#include "platform/Memoria.hpp"
#include "rlgl.h"
#include "core/AllocCounter.hpp"
#include "core/Perfil.hpp"
#include "physics/FiltroSala.hpp"
#include "render/Frustum.hpp"
#include "raymath.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <algorithm>
#include <chrono>
#include <cmath>

// Navegador: 1 GB no total, e o pico vem de blocos sendo montados juntos e de prontos esperando a vez de entrar.
#if defined(__EMSCRIPTEN__)
static constexpr int MAX_THREADS = 2; static constexpr std::size_t MAX_PRONTOS = 1;
#else
static constexpr int MAX_THREADS = 64; static constexpr std::size_t MAX_PRONTOS = 1000;
#endif

Streamer::Streamer(Physics &p, const Projection &proj, Terrain &t, int n) : phys(p), ter(t), builder(proj, t) {
  visiveis.reserve(1024);
  live.reserve(32); requested.reserve(32);
  mat = LoadMaterialDefault();
  if (n <= 0) n = std::min(4, std::max(2, int(std::thread::hardware_concurrency()) - 2)); // deixa núcleos para o jogo
  n = std::min(n, Memoria::economia() ? 1 : MAX_THREADS); // memória curta: um bloco de cada vez
  TraceLog(LOG_INFO, "RJ: mapa com %d threads de carregamento", n);
  for (int i = 0; i < n; ++i) threads.emplace_back([this] { worker(); });
}

Streamer::~Streamer() {
  { std::lock_guard<std::mutex> lk(m); stop = true; }
  cv.notify_all();
  for (std::thread &t : threads) t.join();
  live.push_back(std::move(novo)); // bloco que estava chegando (talvez sem malhas/corpos): sai junto com os outros
  while (!live.empty()) unload(live.size() - 1);
  soltarMalhas(int(saindo.size()));
  MemFree(mat.maps); // não UnloadMaterial: ele descarregaria o shader da névoa, que é do jogo
}

void Streamer::worker() {
  Alloc::threadDeFundo();
  for (;;) {
    std::pair<int, int> k{};
    Prebaixa pb{};
    bool monta = false;
    {
      std::unique_lock<std::mutex> lk(m);
      cv.wait(lk, [&] { return stop || (!todo.empty() && prontos.size() < MAX_PRONTOS) || !baixar.empty(); });
      if (stop) return;
      if (!todo.empty() && prontos.size() < MAX_PRONTOS) { // o bloco mais perto do jogador primeiro (ele pode ter andado desde o pedido)
        auto best = todo.begin();
        int bd = 1 << 30;
        for (auto it = todo.begin(); it != todo.end(); ++it) {
          const int dx = it->first - alvoCx, dz = it->second - alvoCz, d = dx * dx + dz * dz;
          if (d < bd) { bd = d; best = it; }
        }
        k = *best; todo.erase(best); monta = true;
      } else { pb = baixar.front(); baixar.pop_front(); }
    }
    if (!monta) { builder.prebaixar(pb.x0, pb.z0, pb.x1, pb.z1, pb.camada); continue; }
    auto c = std::make_unique<ChunkData>();
    c->cx = k.first; c->cz = k.second;
    const auto t0 = std::chrono::steady_clock::now();
    Http::falhouAqui() = false;
    builder.build(*c); if (exigirInteiro && Http::falhouAqui()) c->ok = false; // pedaço faltando por falha da rede: a tela de título espera o bloco inteiro
    // baixa (ou lê do cache), decodifica, monta e divide em células — longe da thread principal
    for (PecaMalha &p : c->pecas) p.malha.indexar(); // as que não vieram de `particionar` (nas outras não faz nada)
    c->msMontagem = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::lock_guard<std::mutex> lk(m);
    prontos.push_back(std::move(c));
  }
}

void Streamer::prebaixar(float px, float pz) {
  const int pcx = int(std::floor(px / ChunkData::SIZE)), pcz = int(std::floor(pz / ChunkData::SIZE));
  if (Memoria::economia()) { // só o que vai ser montado
    const float a = alcanceEconomia() + 20;
    std::lock_guard<std::mutex> lk(m); for (int k = 0; k < ChunkBuilder::CAMADAS; ++k) baixar.push_back({px - a, pz - a, px + a, pz + a, k});
    cv.notify_all(); return;
  }
  const float x0 = (pcx - RADIUS) * ChunkData::SIZE - 20, z0 = (pcz - RADIUS) * ChunkData::SIZE - 20;
  const float x1 = (pcx + RADIUS + 1) * ChunkData::SIZE + 20, z1 = (pcz + RADIUS + 1) * ChunkData::SIZE + 20;
  { std::lock_guard<std::mutex> lk(m); for (int k = 0; k < ChunkBuilder::CAMADAS; ++k) baixar.push_back({x0, z0, x1, z1, k}); }
  cv.notify_all();
}

float Streamer::alcanceEconomia() const { return Memoria::economia() > 1 ? 230.f : distLonge > 1e6f ? 330.f : std::clamp(distLonge * 0.83f, 330.f, 800.f); }
bool Streamer::precisa(int cx, int cz, float px, float pz, float folga) const {
  const float x0 = float(cx) * ChunkData::SIZE, z0 = float(cz) * ChunkData::SIZE, a = alcanceEconomia() + folga;
  const float dx = std::max({x0 - px, 0.f, px - x0 - ChunkData::SIZE}), dz = std::max({z0 - pz, 0.f, pz - z0 - ChunkData::SIZE});
  return dx * dx + dz * dz <= a * a;
}
bool Streamer::isLive(int cx, int cz) const { for (const Live &l : live) if (l.cx == cx && l.cz == cz && l.mundo == builder.numeroMundo()) return true; return false; } // o de outro mundo está de saída
bool Streamer::falta(int cx, int cz) const { for (const Live &l : live) if (l.cx == cx && l.cz == cz && l.mundo == builder.numeroMundo() && !l.velho) return false; return true; }
bool Streamer::isRequested(int cx, int cz) const { for (const auto &r : requested) if (r.first == cx && r.second == cz) return true; return false; }

void Streamer::integrar() {
  ChunkData &c = *entrando;
  busy = true; ++quadrosEntrando;
  switch (etapa) {
  case Etapa::MALHAS: { // envia pedaços à GPU até gastar o orçamento do quadro (pelo menos 1)
    const Perfil::Medida med(Perfil::OP_MALHAS);
    const auto t0 = std::chrono::steady_clock::now();
    while (proxPeca < c.pecas.size()) {
      PecaMalha &p = c.pecas[proxPeca++];
      if (p.tipo == Peca::PROPS && Memoria::economia() > 1) p.malha = MeshData{}; // modo leve: só as árvores simples
      bytesTipo[p.tipo] += p.malha.verts() * 32 + p.malha.idx.size() * 2;
      if (p.malha.verts()) novo.pecas.push_back({p.malha.upload(), p.caixa, p.tipo, p.celula});
      else for (Solto &s : c.soltos) for (Solto::Faixa &f : s.faixa) if (f.peca > int(novo.pecas.size())) --f.peca; // pedaço vazio não vai para a GPU
      p.malha = MeshData{}; // solta a cópia da CPU já
      if (std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count() > orcamentoMs && !sincrono) break;
    }
    if (proxPeca >= c.pecas.size()) etapa = Etapa::CORPOS;
    break;
  }
  case Etapa::CORPOS: { // corpos estáticos do Jolt (chão e prédios) num quadro só deles
    const Perfil::Medida med(Perfil::OP_CORPOS);
    auto &bi = phys.bodies();
    JPH::BodyCreationSettings chao(c.groundShape, JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC);
    chao.mFriction = ATRITO_CHAO; // sem isto vale o 0,2 do Jolt: as rodas patinavam e o carro levava 3,5 s para chegar a 20 km/h
    if (c.groundShape) novo.ground = bi.CreateAndAddBody(chao, JPH::EActivation::DontActivate);
    if (c.buildShape) { JPH::BodyCreationSettings pr(c.buildShape, JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC); pr.mUserData = FiltroSala::PREDIO; novo.build = bi.CreateAndAddBody(pr, JPH::EActivation::DontActivate); }
    etapa = Etapa::ENTRA;
    break;
  }
  case Etapa::ENTRA: { // o bloco entra: ruas e lugares (a malha viária é refeita por quem vê `version` mudar)
    novo.places = std::move(c.places);
    novo.interiores = std::move(c.interiores);
    novo.parques = std::move(c.parques);
    novo.letreiros = std::move(c.letreiros); novo.lagos = std::move(c.lagos); novo.shoppings = std::move(c.shoppings); novo.luzes = std::move(c.luzes); novo.troncos = std::move(c.troncos); novo.arvoresMata = std::move(c.arvoresMata); novo.soltos = std::move(c.soltos); novo.barreiras = std::move(c.barreiras); novo.macicos = std::move(c.macicos); novo.paredes = std::move(c.paredes); novo.pontosOnibus = std::move(c.pontosOnibus);
    novo.mata = std::move(c.mata);
    novo.pieces = std::move(c.roadPieces); novo.terras = std::move(c.terras); novo.sitios = std::move(c.sitios);
    novo.nomesRuas = std::move(c.nomesRuas);
    TraceLog(LOG_INFO, "RJ: bloco (%d,%d) montado em %.0f ms (%d pedacos, entrou em %d quadros)", c.cx, c.cz, double(c.msMontagem), int(novo.pecas.size()), quadrosEntrando);
    TraceLog(LOG_INFO, "RJ: etapa: enviado à placa: chão %d, prédios %d, árvores %d, interiores %d, longe %d, ramos %d MB", int(bytesTipo[0] >> 20), int(bytesTipo[1] >> 20), int(bytesTipo[2] >> 20), int(bytesTipo[3] >> 20), int(bytesTipo[4] >> 20), int(bytesTipo[5] >> 20));
    if (!primeiroPronto) {
      primeiroPronto = true;
      TraceLog(LOG_INFO, "RJ: primeiro bloco pronto em %.1f s", double(std::chrono::duration<float>(std::chrono::steady_clock::now() - criado).count()));
    }
    novo.alvos = std::move(c.alvos); novo.contornos = std::move(c.contornos); novo.campos = std::move(c.campos); novo.velho = c.versaoRuinas != builder.ruinas.versao() && builder.ruinas.no(c.x0 - 60, c.z0 - 60, c.x0 + ChunkData::SIZE + 60, c.z0 + ChunkData::SIZE + 60).size() != c.ruinas.size();
    for (std::size_t i = 0; i < live.size(); ++i) if (live[i].cx == c.cx && live[i].cz == c.cz) { unload(i); break; } // o velho sai no mesmo quadro em que o novo entra
    live.push_back(std::move(novo));
    { std::size_t n = 0; for (const Live &l : live) n += l.pecas.size(); saindo.reserve(n + saindo.size()); } // o laço não aloca
    novo = Live{};
    entrando.reset();
    ++version;
    break;
  }
  }
}

bool Streamer::naAgua(float x, float z) const {
  const int cx = int(std::floor(x / ChunkData::SIZE)), cz = int(std::floor(z / ChunkData::SIZE));
  for (const Live &l : live) if (l.cx == cx && l.cz == cz) for (const auto &p : l.lagos) {
    bool d = false; for (std::size_t i = 0, n = p.size(), j = n - 1; i < n; j = i++) if ((p[i].y > z) != (p[j].y > z) && x < (p[j].x - p[i].x) * (z - p[i].y) / (p[j].y - p[i].y) + p[i].x) d = !d;
    if (d) return true;
  }
  return false;
}

bool Streamer::naMata(float x, float z) const {
  const int cx = int(std::floor(x / ChunkData::SIZE)), cz = int(std::floor(z / ChunkData::SIZE)); constexpr float Q = ChunkData::SIZE / float(ChunkData::MATA);
  for (const Live &l : live) if (l.cx == cx && l.cz == cz && !l.mata.empty()) {
    const int i = std::clamp(int((x - float(cx) * ChunkData::SIZE) / Q), 0, ChunkData::MATA - 1), k = std::clamp(int((z - float(cz) * ChunkData::SIZE) / Q), 0, ChunkData::MATA - 1);
    return l.mata[std::size_t(k * ChunkData::MATA + i)] == ChunkData::FLORESTA;
  }
  return false;
}

void Streamer::definirRuinas(std::vector<Vector2> v) {
  std::vector<std::size_t> antes; const auto quantas = [&](const Live &l) { const float x = float(l.cx) * ChunkData::SIZE, z = float(l.cz) * ChunkData::SIZE; return builder.ruinas.no(x - 60, z - 60, x + ChunkData::SIZE + 60, z + ChunkData::SIZE + 60).size(); };
  for (const Live &l : live) antes.push_back(quantas(l)); builder.ruinas.definir(std::move(v)); for (std::size_t i = 0; i < live.size(); ++i) if (quantas(live[i]) != antes[i]) live[i].velho = true;
}
void Streamer::derrubar(Vector2 p) {
  builder.ruinas.juntar(p); busy = true; const int cx = int(std::floor(p.x / ChunkData::SIZE)), cz = int(std::floor(p.y / ChunkData::SIZE));
  for (Live &l : live) if (l.cx == cx && l.cz == cz) { l.velho = true; std::erase_if(l.alvos, [&](const PredioAlvo &a) { return a.ponto.x == p.x && a.ponto.y == p.y; }); }
}
const PredioAlvo *Streamer::predioPerto(float x, float z, float raio) const {
  const PredioAlvo *r = nullptr; float m = raio;
  for (const Live &l : live) for (const PredioAlvo &a : l.alvos) {
    if (x < a.x0 - m || x > a.x1 + m || z < a.z0 - m || z > a.z1 + m) continue;
    bool dentro = false; float d = 1e9f; const Vector2 *p = &l.contornos[a.de];
    for (std::uint32_t i = 0, j = a.n - 1; i < a.n; j = i++) {
      if ((p[i].y > z) != (p[j].y > z) && x < (p[j].x - p[i].x) * (z - p[i].y) / (p[j].y - p[i].y) + p[i].x) dentro = !dentro;
      const float vx = p[j].x - p[i].x, vz = p[j].y - p[i].y, t = std::clamp(((x - p[i].x) * vx + (z - p[i].y) * vz) / (vx * vx + vz * vz + 1e-6f), 0.f, 1.f); d = std::min(d, std::hypot(x - p[i].x - vx * t, z - p[i].y - vz * t));
    }
    if (dentro) return &a; if (d < m) { m = d; r = &a; }
  }
  return r;
}

void Streamer::unload(std::size_t i) {
  Live &L = live[i];
  for (PecaGPU &pc : L.pecas) saindo.push_back(pc.malha);
  auto &bi = phys.bodies();
  for (JPH::BodyID id : {L.ground, L.build}) if (!id.IsInvalid()) { bi.RemoveBody(id); bi.DestroyBody(id); }
  live.erase(live.begin() + std::ptrdiff_t(i));
}

void Streamer::arrancar(float x, float z) {
  ++arrancadas;
  static constexpr std::uint16_t ZEROS[1536]{}; // triângulos sem área: a peça some do desenho do bloco sem refazer nada
  for (Live &l : live) for (Solto &s : l.soltos) if (s.x == x && s.z == z && !s.arrancado) {
    s.arrancado = true;
    rlDisableVertexArray(); // o buffer de índices faz parte do VAO ligado: não mexer no de ninguém
    for (const Solto::Faixa &f : s.faixa) if (f.peca >= 0 && f.peca < int(l.pecas.size()) && l.pecas[std::size_t(f.peca)].malha.indices)
      for (std::uint32_t k = 0; k < f.n; k += std::uint32_t(std::size(ZEROS)))
        rlUpdateVertexBufferElements(l.pecas[std::size_t(f.peca)].malha.vboId[1], ZEROS, int(std::min(f.n - k, std::uint32_t(std::size(ZEROS))) * 2), int((f.ini + k) * 2));
    rlDisableVertexBufferElement();
    return;
  }
}

void Streamer::soltarMalhas(int n) {
  const Perfil::Medida med(Perfil::OP_DESCARGA);
  for (; n > 0 && !saindo.empty(); --n) { UnloadMesh(saindo.back()); saindo.pop_back(); }
}

void Streamer::pedir(int cx, int cz) {
  requested.push_back({cx, cz});
  { std::lock_guard<std::mutex> lk(m); todo.push_back({cx, cz}); }
  ++inFlight; cv.notify_one(); busy = true;
}

void Streamer::esperarTodos() {
  const double t0 = GetTime(); struct Conta { double t, &s; ~Conta() { s += GetTime() - t; } } const conta{t0, esperaS};
  for (int i = 0; i < 60000; ++i) { // até 60 s: na primeira vez pode haver download
    { std::lock_guard<std::mutex> lk(m); if (int(prontos.size()) >= inFlight) { std::sort(prontos.begin(), prontos.end(), [](const auto &a, const auto &b) { return std::make_pair(a->cx, a->cz) < std::make_pair(b->cx, b->cz); }); return; } }
    ++Vigia::pulso; std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
}

void Streamer::update(float px, float pz) {
  busy = false;
  const int pcx = int(std::floor(px / ChunkData::SIZE)), pcz = int(std::floor(pz / ChunkData::SIZE));
  if (pcx != alvoCx || pcz != alvoCz) { std::lock_guard<std::mutex> lk(m); alvoCx = pcx; alvoCz = pcz; } // só quando muda de bloco
  // pede os blocos que faltam (os mais perto primeiro; as threads também escolhem o mais perto da fila)
  const bool curta = Memoria::economia() > 0;
  for (int r = 0; r <= RADIUS; ++r)
    for (int dx = -r; dx <= r; ++dx) for (int dz = -r; dz <= r; ++dz) {
      if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
      const int cx = pcx + dx, cz = pcz + dz;
      if (!falta(cx, cz) || isRequested(cx, cz) || (entrando && entrando->cx == cx && entrando->cz == cz && entrando->mundo == builder.numeroMundo())) continue;
      if (curta && !precisa(cx, cz, px, pz, 0.f)) continue;
      bool esperando = false;
      for (const Falha &f : falhas) if (f.cx == cx && f.cz == cz && GetTime() < f.ate) esperando = true;
      if (esperando) continue;
      pedir(cx, cz);
    }
  if (sincrono && !entrando && inFlight > 0) esperarTodos();
  // chegada: continua o bloco que está entrando, ou pega o próximo pronto
  if (entrando) integrar();
  else {
    std::unique_ptr<ChunkData> c;
    { std::lock_guard<std::mutex> lk(m); if (!prontos.empty()) { c = std::move(prontos.front()); prontos.pop_front(); } }
    if (c) cv.notify_all(); // abriu vaga (ver MAX_PRONTOS)
    if (c) {
      requested.erase(std::remove(requested.begin(), requested.end(), std::make_pair(c->cx, c->cz)), requested.end());
      --inFlight;
      const bool near = std::max(std::abs(c->cx - pcx), std::abs(c->cz - pcz)) <= RADIUS + 1;
      if (c->ok && near && c->mundo == builder.numeroMundo() && falta(c->cx, c->cz)) {
        novo = Live{};
        novo.cx = c->cx; novo.cz = c->cz; novo.mundo = c->mundo; novo.nBuildings = c->nBuildings; novo.nRoads = c->nRoads;
        novo.pecas.reserve(c->pecas.size());
        entrando = std::move(c); proxPeca = 0; etapa = Etapa::MALHAS; quadrosEntrando = 0;
        integrar();
      }
      if (c && !c->ok) { // sem internet e sem cache: espera antes de pedir de novo (não fica martelando a rede)
        falhas.erase(std::remove_if(falhas.begin(), falhas.end(), [&](const Falha &f) { return f.cx == c->cx && f.cz == c->cz; }), falhas.end());
        falhas.push_back({c->cx, c->cz, GetTime() + 10.0});
      }
      busy = true;
    }
  }
  if (!saindo.empty()) { soltarMalhas(SOLTAR_POR_QUADRO); busy = true; }
  // descarta 1 bloco longe por quadro
  for (std::size_t i = 0; i < live.size(); ++i)
    if (live[i].mundo != builder.numeroMundo() || std::max(std::abs(live[i].cx - pcx), std::abs(live[i].cz - pcz)) > RADIUS + 1 || (curta && !precisa(live[i].cx, live[i].cz, px, pz, 120.f))) { unload(i); busy = true; break; }
}

bool Streamer::loadBlocking(float px, float pz, float timeoutS) {
  const int cx = int(std::floor(px / ChunkData::SIZE)), cz = int(std::floor(pz / ChunkData::SIZE));
  const auto t0 = std::chrono::steady_clock::now();
  while (!isLive(cx, cz)) {
    update(px, pz);
    if (std::chrono::duration<float>(std::chrono::steady_clock::now() - t0).count() > timeoutS) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  return true;
}

bool Streamer::nearestRoad(float x, float z, Vector3 &pos, float &heading, float *largura) const {
  constexpr float RUA = 6.5f, RURAL = 5.5f, LONGE = 200.f; // m: rua de verdade (não acesso de serviço) · estrada rural, que só vale quando não há rua a menos de LONGE
  float best = 1e18f; bool found = false;
  for (const float minima : {RUA, RURAL}) { if (minima == RURAL && best < LONGE * LONGE) break;
  for (const Live &l : live) for (const RoadPiece &r : l.pieces) {
    if (r.w < minima) continue;
    const float dx = r.bx - r.ax, dz = r.bz - r.az, L2 = dx * dx + dz * dz;
    if (L2 < 1) continue;
    const float t = std::clamp(((x - r.ax) * dx + (z - r.az) * dz) / L2, 0.f, 1.f);
    const float qx = r.ax + dx * t, qz = r.az + dz * t, d = (qx - x) * (qx - x) + (qz - z) * (qz - z);
    if (d < best) {
      best = d; found = true;
      const float L = std::sqrt(L2);
      // ponto na faixa ESQUERDA do trecho a -> b: na mão certa (Brasil), quem recebe aponta o carro para `heading` + PI
      const float rx = -dz / L, rz = dx / L, off = r.w * 0.25f;
      const float s = r.unica ? -1.f : 1.f; // mão única: como se o trecho fosse b -> a, para o carro sair no sentido permitido
      pos = {qx - rx * off * s, 0, qz - rz * off * s};
      heading = std::atan2(dx * s, dz * s); if (largura) *largura = r.w;
    }
  }
  }
  if (found) pos.y = ter.height(pos.x, pos.z);
  return found;
}

void Streamer::draw(const Camera3D &cam, const Shader &fog) const {
  Frustum fr; fr.daCameraAtual(); // dentro do BeginMode3D(cam): pirâmide da câmera do jogo
  mat.shader = fog;
  const Matrix id = MatrixIdentity();
  horizonte.comecar(cam.position);
  if (cortaTapados) for (const Live &l : live) {
    const float x0 = float(l.cx) * ChunkData::SIZE, z0 = float(l.cz) * ChunkData::SIZE, r = Horizonte::ALCANCE + 40.f; // + 40: o prédio é do bloco do centro dele
    if (cam.position.x < x0 - r || cam.position.x > x0 + ChunkData::SIZE + r || cam.position.z < z0 - r || cam.position.z > z0 + ChunkData::SIZE + r) continue;
    for (const Horizonte::Parede &p : l.paredes) horizonte.tapar(p);
  }
  // tudo aqui é opaco: sem mistura de cores, a placa do celular descarta o que está escondido antes de pintar
  rlDrawRenderBatchActive(); rlDisableColorBlend();
  const auto pintar = [&](const PecaGPU &pc) { DrawMesh(pc.malha, mat, id); ++Perfil::desenhos; Perfil::triangulos += pc.malha.triangleCount; };
  // prédios primeiro, do mais perto ao mais longe: o que eles tapam (outros prédios, rua, árvores) nem chega a ser pintado.
  // Os outros tipos mantêm sempre a mesma ordem entre os blocos (chão com chão na mesma altura não pisca).
  static constexpr std::uint8_t ORDEM[] = {Peca::PREDIOS, Peca::INTERIOR, Peca::SOLO, Peca::PROPS, Peca::PROPS_LONGE};
  static_assert(sizeof ORDEM == Peca::TIPOS - 1); // os RAMOS têm shader próprio (drawRamos)
  for (const std::uint8_t tipo : ORDEM) {
    if (soInterior && tipo != Peca::INTERIOR) continue;
    const float lim = tipo == Peca::PROPS ? std::min(distLodProps, distProps) : tipo == Peca::PROPS_LONGE ? distProps : tipo == Peca::INTERIOR ? std::min(DIST_INTERIOR, distLonge) : distLonge, lim2 = lim * lim;
    visiveis.clear();
    for (const Live &l : live)
      for (const PecaGPU &pc : l.pecas) {
        if (pc.tipo != tipo) continue;
        const float d2 = distancia2Caixa(cam.position, tipo == Peca::PROPS || tipo == Peca::PROPS_LONGE ? pc.celula : pc.caixa);
        if (d2 > lim2) continue; // além da névoa (ponto mais perto da célula)
        if (tipo == Peca::PROPS_LONGE && d2 <= distLodProps * distLodProps && Memoria::economia() < 2) continue; // perto: a versão completa já foi
        if (!fr.contem(pc.caixa)) continue;                           // fora da câmera
        if (horizonte.tapada(pc.caixa)) { ++Perfil::tapados; continue; } // atrás dos prédios
        if (tipo == Peca::PREDIOS && visiveis.size() < visiveis.capacity()) visiveis.push_back({d2, &pc}); else pintar(pc);
      }
    if (tipo != Peca::PREDIOS) continue;
    std::sort(visiveis.begin(), visiveis.end(), [](const Visivel &a, const Visivel &b) { return a.d2 < b.d2; });
    for (const Visivel &v : visiveis) pintar(*v.peca);
  }
  rlEnableColorBlend();
}

void Streamer::drawRamos(const Camera3D &cam, const Shader &sh) const {
  Frustum fr; fr.daCameraAtual();
  mat.shader = sh; const Matrix id = MatrixIdentity(); const float lim = std::min(distLodProps, distProps), lim2 = lim * lim; // os mesmos quadrados das árvores completas
  rlDrawRenderBatchActive(); rlDisableColorBlend(); rlDisableBackfaceCulling(); // cartões vistos dos dois lados
  for (const Live &l : live) for (const PecaGPU &pc : l.pecas) {
    if (pc.tipo != Peca::RAMOS || distancia2Caixa(cam.position, pc.celula) > lim2 || !fr.contem(pc.caixa) || horizonte.tapada(pc.caixa)) continue; // o horizonte é o do draw deste quadro
    DrawMesh(pc.malha, mat, id); ++Perfil::desenhos; Perfil::triangulos += pc.malha.triangleCount;
  }
  rlEnableBackfaceCulling(); rlEnableColorBlend();
}

const char *Streamer::nomeRua(float x, float z) const {
  const char *best = nullptr; float bd = 25.f;
  for (const Live &l : live) {
    const float x0 = l.cx * ChunkData::SIZE, z0 = l.cz * ChunkData::SIZE;
    if (x < x0 - 30 || x > x0 + ChunkData::SIZE + 30 || z < z0 - 30 || z > z0 + ChunkData::SIZE + 30) continue;
    for (const RoadPiece &r : l.pieces) {
      if (r.nome < 0) continue;
      const float vx = r.bx - r.ax, vz = r.bz - r.az, l2 = vx * vx + vz * vz;
      const float t = l2 > 0 ? std::clamp(((x - r.ax) * vx + (z - r.az) * vz) / l2, 0.f, 1.f) : 0.f;
      const float d = std::hypot(x - (r.ax + vx * t), z - (r.az + vz * t));
      if (d < bd) { bd = d; best = l.nomesRuas[std::size_t(r.nome)].c_str(); }
    }
  }
  return best;
}

void Streamer::drawCasters(Vector3 foco, float r, const Shader &depth) const {
  Frustum fr; fr.daCameraAtual(); // dentro do BeginMode3D da câmera do sol: o que cabe no mapa de sombra
  mat.shader = depth;
  const Matrix id = MatrixIdentity();
  const float r2 = r * r;
  for (const Live &l : live)
    for (const PecaGPU &pc : l.pecas) {
      if (pc.tipo == Peca::SOLO || pc.tipo == Peca::INTERIOR || pc.tipo == Peca::RAMOS) continue; // o chão só recebe sombra; o interior tem luz própria
      const BoundingBox &b = pc.tipo == Peca::PROPS || pc.tipo == Peca::PROPS_LONGE ? pc.celula : pc.caixa;
      const float dx = foco.x < b.min.x ? b.min.x - foco.x : foco.x > b.max.x ? foco.x - b.max.x : 0.f;
      const float dz = foco.z < b.min.z ? b.min.z - foco.z : foco.z > b.max.z ? foco.z - b.max.z : 0.f;
      const float d2 = dx * dx + dz * dz;
      if (d2 > r2) continue; // longe da área da sombra
      if (pc.tipo == Peca::PROPS && d2 > DIST_LOD_SOMBRA * DIST_LOD_SOMBRA) continue;
      if (pc.tipo == Peca::PROPS_LONGE && d2 <= DIST_LOD_SOMBRA * DIST_LOD_SOMBRA) continue;
      if (!fr.contem(pc.caixa)) continue;
      DrawMesh(pc.malha, mat, id); ++Perfil::desenhos; Perfil::triangulos += pc.malha.triangleCount;
    }
}

void Streamer::drawSigns(const Camera3D &cam, const Texture2D *tex, int nTex) const {
  for (const Live &l : live) for (const PlaceInfo &p : l.places) {
    if (p.lugar < 0 || p.lugar >= nTex) continue;
    const float d = std::hypot(p.x - cam.position.x, p.z - cam.position.z);
    if (d > 320.f) continue;
    const float g = ter.height(p.x, p.z);
    const float tam = p.naPorta ? 1.1f + 2.5f * std::clamp((d - 30.f) / 60.f, 0.f, 1.f) : 3.6f; // altura da placa (a largura é 2,7×): ao lado de uma porta, cresce só com a distância
    DrawCylinder({p.x, g, p.z}, 0.12f, 0.12f, 1.4f + tam * 0.5f, 8, Color{90, 92, 96, 255});           // poste
    DrawBillboard(cam, tex[p.lugar], {p.x, g + 2.2f + tam * 0.5f, p.z}, tam, WHITE);                    // placa marrom com o nome
  }
}

const char *Streamer::nomeBairro(float x, float z) const { return cidade ? cidade->bairro(x, z) : nullptr; }
const char *Streamer::nomeCidade() const { return cidade ? cidade->receita().nome.c_str() : "Jundiaí"; }
