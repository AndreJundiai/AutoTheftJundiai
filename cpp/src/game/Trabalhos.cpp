#include "core/Dinheiro.hpp"
#include "game/Trabalhos.hpp"
#include "ai/Peds.hpp"
#include "audio/Som.hpp"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include "map/Streamer.hpp"
#include "map/Terrain.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
constexpr const char *MEDALHA[4] = {"", "bronze", "prata", "ouro"};
constexpr CarType QUEBRADOS[] = {CarType::SEDAN, CarType::HATCH, CarType::SUV}; constexpr Color CORES[] = {{120, 40, 44, 255}, {70, 92, 120, 255}, {196, 192, 180, 255}};
constexpr float LARGURA_MIN = 3.f, LARGURA_ONIBUS = 5.5f, ENGATE = 0.35f; // m: rua mais estreita da corrida e da linha; folga entre a picape e o carro puxado
}

bool Trabalhos::carregar(const std::string &arquivo) {
  std::ifstream f(arquivo); if (!f) return false;
  const auto j = nlohmann::json::parse(f, nullptr, false); if (!j.is_object()) return false;
  try {
    std::vector<Dados> n;
    for (const auto &q : j.at("trabalhos")) {
      Dados d; d.id = q.at("id"); d.nome = q.at("nome"); d.texto = q.at("texto"); d.missao = q.value("missao", ""); d.lugar = q.value("lugar", ""); const std::string t = q.at("tipo");
      d.tipo = t == "guincho" ? GUINCHO : t == "corrida" ? CORRIDA : t == "trilha" ? TRILHA : t == "onibus" ? ONIBUS : t == "ambulancia" ? AMBULANCIA : ENTREGA; d.porPessoa = q.value("porPessoa", 0.f); d.pontos = std::clamp(q.value("pontos", 0), 0, MAX_PONTOS);
      d.base = q.value("base", 0.f); d.porKm = q.value("porKm", 0.f); d.bonus = q.value("bonus", 0.f); d.vel = std::max(0.5f, q.value("vel", 8.f)); d.folga = q.value("folga", 30.f); d.passo = std::max(20.f, q.value("passo", 90.f)); d.raio = q.value("raio", 12.f); d.ate = q.value("ateLargada", 700.f); d.repete = q.value("repete", 1.f);
      if (d.tipo == CORRIDA) { d.kmh = q.at("kmh").get<std::array<float, 3>>(); d.premio = q.at("premio").get<std::array<float, 3>>(); }
      n.push_back(std::move(d));
    }
    lista = std::move(n);
  } catch (const nlohmann::json::exception &e) { TraceLog(LOG_WARNING, "RJ: trabalhos.json: %s", e.what()); return false; }
  return true;
}

void Trabalhos::comecar(int i) {
  if (i < 0 || i >= int(lista.size())) return;
  atual = i; const Dados &d = lista[std::size_t(i)]; etapa = d.tipo == CORRIDA || d.tipo == TRILHA ? IR : PROCURA; ponto = nPontos = 0; engatado = false; aBordo = levados = esperando = 0; espera = 0.6f; ax = az = 0; partida = -1; buf[0] = 0;
  avisar("%s: %s", d.nome.c_str(), d.texto.c_str());
}
void Trabalhos::parar(const char *porque) { if (atual < 0) return; if (*porque) avisar("%s", porque); atual = -1; etapa = PARADO; engatado = false; buf[0] = 0; nPontos = 0; }

bool Trabalhos::marcador(float &x, float &z) const {
  switch (etapa) {
  case BUSCAR: x = ax; z = az; return true;
  case LEVAR: x = bx; z = bz; return true;
  case IR: if (ax == 0 && az == 0) return false; x = ax; z = az; return true;
  case LARGADA: case PROVA: if (ponto >= nPontos) return false; x = pts[std::size_t(ponto)].x; z = pts[std::size_t(ponto)].y; return true;
  default: return false;
  }
}

float Trabalhos::pagar(Dados &d, float base, EventBus<> &bus) {
  const float sobra = std::clamp(1.f - tempo / std::max(1.f, prazo), 0.f, 1.f), extra = batidas == 0 && tempo <= prazo ? base * d.bonus * (0.4f + 0.6f * sobra) : 0.f;
  const float total = std::round(base * (tempo > prazo ? 0.6f : 1.f) * std::max(0.4f, 1.f - 0.15f * float(batidas)) + extra); ++d.feitos; bus.push({Ev::Chegou});
  avisar(tempo > prazo ? "%s: chegou atrasado. Recebeu %s" : batidas ? "%s: teve batida no caminho. Recebeu %s" : "%s: serviço perfeito! Recebeu %s", d.nome.c_str(), Hud::reais(float(total))); return total;
}

/** Reboque de um eixo: a frente fica presa no engate, a traseira vem atrás. */
void Trabalhos::puxar(const Quadro &q, const RoadGraph &g, const Terrain &ter) {
  const float L = carSpec(QUEBRADOS[modelo]).halfL, hl = carSpec(q.carro).halfL + ENGATE, n = std::hypot(q.frente.x, q.frente.z) + 1e-5f, hx = q.carroPos.x - q.frente.x / n * hl, hz = q.carroPos.z - q.frente.z / n * hl;
  float dx = hx - reboqueX, dz = hz - reboqueZ, d = std::hypot(dx, dz); if (d < 0.05f) { dx = q.frente.x; dz = q.frente.z; d = n; }
  reboqueYaw = std::atan2(dx, dz); reboqueX = hx - dx / d * L; reboqueZ = hz - dz / d * L; reboqueY = ter.height(reboqueX, reboqueZ) + g.elevacaoRodas(ter, reboqueX, reboqueZ);
}

float Trabalhos::caminho(RoadGraph &g, int no, bool grava, float passo) {
  int via[900]; const int n = g.astar(partida, no, via, 900, 8000, true); if (n < 3) return 0; float m = 0, falta = passo; nPontos = grava ? 0 : nPontos;
  for (int i = n - 1; i > 0; --i) {
    const auto &A = g.nodes[std::size_t(via[i])], &B = g.nodes[std::size_t(via[i - 1])]; const float L = std::hypot(B.x - A.x, B.z - A.z); float w = 0;
    for (std::uint32_t k = A.first; k < A.first + A.count; ++k) { const auto &e = g.edges[g.adj[k]]; if (int(e.a == std::uint32_t(via[i]) ? e.b : e.a) == via[i - 1]) w = std::max(w, e.w); }
    if (w < (lista[std::size_t(atual)].tipo == ONIBUS ? LARGURA_ONIBUS : LARGURA_MIN)) return 0;
    if (grava) for (float s = falta; s <= L || i == 1; s += passo) { // o último ponto é o fim do caminho
      const bool fim = s > L; const float u = fim || L < 1e-3f ? 1.f : s / L; if (nPontos < MAX_PONTOS) pts[std::size_t(nPontos++)] = {A.x + (B.x - A.x) * u, A.z + (B.z - A.z) * u}; if (fim) break;
    }
    falta -= L; while (falta <= 0) falta += passo; m += L;
  }
  return m;
}

float Trabalhos::update(float dt, const Quadro &q, RoadGraph &g, const Terrain &ter, const Streamer &mapa, const PlacesIndex &pi, const Guia &guia, EventBus<> &bus) {
  if (atual < 0) return 0;
  Dados &d = lista[std::size_t(atual)]; const bool guincho = d.tipo == GUINCHO, socorro = d.tipo == AMBULANCIA, picape = q.dirigindo && q.carro == CarType::PICAPE; const CarType certo = pede(d.tipo); const bool falta = certo != CarType::COUNT && !(q.dirigindo && q.carro == certo); const char *qual = d.tipo == ONIBUS ? "o ônibus" : socorro ? "a ambulância" : "a picape"; const char *nome = d.nome.c_str();
  if (engatado && q.dirigindo && picape) puxar(q, g, ter);
  switch (etapa) {
  case PROCURA: {
    if (falta) { std::snprintf(buf, sizeof buf, guincho ? "%s: entre numa picape para começar" : "%s: entre n%s para começar", nome, qual); return 0; }
    if (d.tipo == ONIBUS) { std::snprintf(buf, sizeof buf, "%s: esperando a próxima linha...", nome); if ((espera -= dt) > 0 || g.empty()) return 0; ax = q.x; az = q.z; partida = g.nearestNode(ax, az); versao = g.version; tentativa = 0; comprimento = 0; melhorNo = -1; etapa = MONTAR; return 0; }
    std::snprintf(buf, sizeof buf, "%s: esperando um chamado...", nome); if ((espera -= dt) > 0 || g.empty()) return 0; espera = 0.5f;
    const float a = frand() * 2 * PI, r = 130.f + frand() * 260.f; float tt, cx, cz, cr; const float px = q.x + std::cos(a) * r, pz = q.z + std::sin(a) * r; if (!mapa.ready(px, pz)) return 0;
    if (guincho) { // o carro quebrado fica encostado no meio-fio
      const int e = g.nearestEdge(px, pz, tt, 60.f); if (e < 0) return 0; const auto &E = g.edges[std::size_t(e)]; if (E.w < 5.f || E.len < 12.f) return 0;
      const auto &A = g.nodes[E.a], &B = g.nodes[E.b]; const float ux = (B.x - A.x) / E.len, uz = (B.z - A.z) / E.len, s = std::clamp(tt, 5.f, E.len - 5.f), lado = E.w * 0.5f - 1.05f;
      ax = A.x + ux * s - uz * lado; az = A.z + uz * s + ux * lado; ayaw = std::atan2(ux, uz); modelo = int(frand() * 2.99f);
    } else { if (!g.naCalcada(px, pz, 60.f, cx, cz, cr)) return 0; ax = cx; az = cz; ayaw = cr; }
    ay = ter.height(ax, az) + (guincho ? g.elevacaoRodas(ter, ax, az) : g.elevacao(ax, az)); if (std::hypot(ax - q.x, az - q.z) < 60.f) return 0;
    int esc = -1, n = 0; for (int i = 0; i < int(guia.lugares.size()); ++i) { float x, z; if (!pi.get(i, x, z)) continue; if (const float m = std::hypot(x - ax, z - az); m > 450.f && m < 2400.f && frand() < 1.f / float(++n)) { esc = i; bx = x; bz = z; } }
    if (esc < 0) { std::snprintf(buf, sizeof buf, "%s: nenhum chamado por aqui. Vá para perto do Centro", nome); return 0; }
    if (socorro) { float perto = 1e9f; esc = -1; for (int i = 0; i < int(guia.lugares.size()); ++i) { float x, z; if (guia.lugares[std::size_t(i)].placa1 != "HOSPITAL" || !pi.get(i, x, z)) continue; if (const float m = std::hypot(x - ax, z - az); m > 250.f && m < perto) { perto = m; esc = i; bx = x; bz = z; } } if (esc < 0) return 0; }
    destino = guia.lugares[std::size_t(esc)].nome.c_str(); etapa = BUSCAR; tempo = 0; batidas = 0; return 0; }
  case BUSCAR: {
    const float m = std::hypot(ax - q.x, az - q.z); if (falta) { std::snprintf(buf, sizeof buf, "%s: volte para %s", nome, qual); return 0; }
    std::snprintf(buf, sizeof buf, guincho ? "%s: pare perto do carro quebrado (%.0f m)" : socorro ? "%s: busque o paciente que acena (%.0f m)" : "%s: busque o pacote com quem acena (%.0f m)", nome, double(m));
    if (m < (guincho ? 8.5f : q.dirigindo ? 7.f : 3.f) && std::fabs(q.vel) < 1.6f) {
      if ((tempo += dt) < (guincho ? 2.f : socorro ? 3.f : 0.6f)) { if (socorro) std::snprintf(buf, sizeof buf, "%s: ajudando o paciente a subir...", nome); if (guincho) std::snprintf(buf, sizeof buf, "%s: engatando o carro...", nome); return 0; }
      metros = std::hypot(bx - ax, bz - az); prazo = d.folga + metros * 1.35f / d.vel; tempo = 0; batidas = 0; etapa = LEVAR; Som::batida(0.08f);
      if (guincho) { engatado = true; reboqueX = ax; reboqueZ = az; puxar(q, g, ter); }
    } else tempo = 0;
    return 0; }
  case LEVAR: {
    tempo += dt; const float m = std::hypot(bx - q.x, bz - q.z); const int s = int(std::fmax(0.f, prazo - tempo));
    if (falta) { std::snprintf(buf, sizeof buf, guincho ? "%s: volte para %s, o carro está engatado · %d s" : "%s: volte para %s, o paciente está lá · %d s", nome, qual, s); return 0; }
    std::snprintf(buf, sizeof buf, "%s: leve até %s (%.0f m) · %d s%s", nome, destino, double(m), s, batidas ? " · bateu" : "");
    if (tempo > prazo * 2.5f) { engatado = false; etapa = PROCURA; espera = 3; avisar(socorro ? "%s: demorou demais. Outra ambulância levou o paciente" : "%s: demorou demais e o cliente desistiu", nome); return 0; }
    if (m < (socorro ? 32.f : 20.f) && std::fabs(q.vel) < 2.5f) {
      if (q.procurado > 0) { std::snprintf(buf, sizeof buf, "%s: despiste a polícia antes de entregar", nome); return 0; }
      engatado = false; etapa = PROCURA; espera = 4; return pagar(d, d.base + metros * 0.001f * d.porKm, bus);
    }
    return 0; }
  case IR: {
    float x = 0, z = 0; bool achou = false; for (int i = 0; i < int(guia.lugares.size()) && !achou; ++i) achou = guia.lugares[std::size_t(i)].id == d.lugar && pi.get(i, x, z);
    if (!achou) { std::snprintf(buf, sizeof buf, "%s: procurando o lugar no mapa...", nome); return 0; }
    if (partida < 0) { ax = x; az = z; }
    if (std::hypot(x - q.x, z - q.z) < 500.f && mapa.ready(x, z) && partida < 0) {
      if (d.tipo == TRILHA) { float r; if (!g.naBeira(x, z, 160.f, ax, az, r)) { ax = x; az = z; } partida = 0; }
      else { float melhor = 1e9f; for (std::size_t e = 0; e < g.edges.size(); ++e) if (g.edges[e].w >= 5.f) { const auto &n = g.nodes[g.edges[e].a]; if (const float m = std::hypot(n.x - x, n.z - z); m < melhor && m < d.ate) { melhor = m; partida = int(g.edges[e].a); ax = n.x; az = n.z; } } if (partida < 0) { parar("Não há estrada para correr aqui perto"); return 0; } }
    }
    const float m = std::hypot(ax - q.x, az - q.z); std::snprintf(buf, sizeof buf, d.tipo == TRILHA ? "%s: vá até a entrada da trilha (%.0f m)" : "%s: vá até a largada (%.0f m)", nome, double(m)); if (partida < 0 || m > 14.f) return 0;
    if (d.tipo == TRILHA ? !q.aPe : !q.dirigindo) { std::snprintf(buf, sizeof buf, d.tipo == TRILHA ? "%s: a ronda é a pé, desça" : "%s: venha de carro ou de moto", nome); return 0; }
    if (d.tipo == CORRIDA && std::fabs(q.vel) > 1.5f) { std::snprintf(buf, sizeof buf, "%s: pare na largada", nome); return 0; }
    etapa = MONTAR; tentativa = 0; comprimento = 0; melhorNo = -1; if (d.tipo == CORRIDA) { partida = g.nearestNode(ax, az); versao = g.version; } return 0; }
  case MONTAR:
    std::snprintf(buf, sizeof buf, "%s: preparando o percurso...", nome);
    if (d.tipo == TRILHA) { // volta em torno da entrada, sempre na beira de um caminho
      float x = ax, z = az, r; nPontos = 0; comprimento = 0;
      for (int k = 0; k < d.pontos; ++k) { const float a = 2 * PI * float(k) / float(d.pontos); float ox, oz; const float tx = ax + std::sin(a) * d.passo, tz = az + std::cos(a) * d.passo; if (!mapa.ready(tx, tz)) return 0; if (!g.naBeira(tx, tz, 40.f, ox, oz, r)) { ox = tx; oz = tz; } pts[std::size_t(nPontos++)] = {ox, oz}; comprimento += std::hypot(ox - x, oz - z); x = ox; z = oz; }
      prazo = d.folga + comprimento * 1.3f / d.vel; tempo = 0; ponto = 0; batidas = 0; etapa = PROVA; return 0;
    }
    if (g.version != versao) { versao = g.version; partida = g.nearestNode(ax, az); tentativa = 0; comprimento = 0; melhorNo = -1; return 0; } // chegou rua nova: os números dos cruzamentos mudaram
    if (d.tipo == ONIBUS && falta) { etapa = PROCURA; espera = 1; return 0; }
    if (tentativa < 24) { // uma direção por quadro: fica a que rende o caminho de carro mais comprido
      const float a = 2 * PI * float(tentativa % 8) / 8.f, r = 750.f - 200.f * float(tentativa / 8); ++tentativa; const float x = ax + std::sin(a) * r, z = az + std::cos(a) * r; if (!mapa.ready(x, z)) return 0;
      float tt; const int e = g.nearestEdge(x, z, tt, 220.f); if (e < 0 || g.edges[std::size_t(e)].w < (d.tipo == ONIBUS ? LARGURA_ONIBUS : LARGURA_MIN)) return 0; const int no = int(g.edges[std::size_t(e)].a);
      if (const float m = caminho(g, no, false, d.passo); m > comprimento && m < d.passo * float(MAX_PONTOS - 1)) { comprimento = m; melhorNo = no; } return 0;
    }
    if (d.tipo == ONIBUS && (melhorNo < 0 || comprimento < 300.f)) { etapa = PROCURA; espera = 3; avisar("%s: esta rua é estreita para a linha. Vá para uma avenida", nome); return 0; }
    if (melhorNo < 0 || comprimento < 300.f) { parar("Não há estrada livre para a corrida agora. Tente de novo"); return 0; }
    comprimento = caminho(g, melhorNo, true, d.passo); ponto = 0; if (d.tipo == ONIBUS) { tempo = espera = 0; batidas = aBordo = levados = 0; prazo = d.folga + comprimento / d.vel + 7.f * float(nPontos); etapa = PROVA; chamarPonto(g, ter); avisar("%s: %d pontos pela frente. Pare perto de quem espera", nome, nPontos); return 0; }
    tempo = -3.5f; etapa = LARGADA; return 0;
  case LARGADA:
    tempo += dt; if (std::hypot(ax - q.x, az - q.z) > 20.f || !q.dirigindo) { tempo = -3.5f; std::snprintf(buf, sizeof buf, "%s: queimou a largada, volte para o começo", nome); if (std::hypot(ax - q.x, az - q.z) > 90.f) etapa = IR; else if (q.dirigindo && std::fabs(q.vel) < 1.f && std::hypot(ax - q.x, az - q.z) < 20.f) tempo = -3.5f; return 0; }
    if (tempo < 0) { std::snprintf(buf, sizeof buf, "%s: %.1f km · larga em %d", nome, double(comprimento) * 0.001, int(std::ceil(-tempo))); return 0; }
    tempo = 0; etapa = PROVA; bus.push({Ev::Chegou}); avisar("%s", "Valendo!"); return 0;
  case PROVA: {
    if (d.tipo == ONIBUS) return linhaDeOnibus(dt, q, d, g, ter, bus);
    tempo += dt; const auto &p = pts[std::size_t(ponto)]; const float m = std::hypot(p.x - q.x, p.y - q.z); const bool corre = d.tipo == CORRIDA;
    if (corre) std::snprintf(buf, sizeof buf, "%s: ponto %d de %d (%.0f m) · %.1f s", nome, ponto + 1, nPontos, double(m), double(tempo)); else std::snprintf(buf, sizeof buf, "%s: lixo %d de %d (%.0f m) · %d s", nome, ponto + 1, nPontos, double(m), int(std::fmax(0.f, prazo - tempo)));
    if (tempo > (corre ? comprimento / d.kmh[0] * 3.6f * 2.5f : prazo * 2.f)) { parar(corre ? "Tempo esgotado. A largada continua no mesmo lugar" : "Escureceu e a Inês fechou a trilha. Tente outro dia"); return 0; }
    if (corre ? !q.dirigindo : !q.aPe) return 0;
    if (m > d.raio) return 0;
    Som::batida(0.08f); if (++ponto < nPontos) return 0;
    ++d.feitos; // a prova acabou: medalha ou pagamento da ronda
    if (!corre) { const float sobra = std::clamp(1.f - tempo / prazo, 0.f, 1.f), total = std::round(d.base * (tempo > prazo ? 0.6f : 1.f + d.bonus * sobra)); const bool rec = d.recorde <= 0 || tempo < d.recorde; if (rec) d.recorde = tempo; const float s = tempo; parar(); avisar(rec ? "Trilha limpa em %.0f s, novo recorde! A Inês pagou %s" : "Trilha limpa em %.0f s. A Inês pagou %s", double(s), Hud::reais(float(total))); bus.push({Ev::Chegou}); return total; }
    const float kmh = comprimento / std::max(1.f, tempo) * 3.6f; int med = 0; for (int k = 0; k < 3; ++k) if (kmh >= d.kmh[std::size_t(k)]) med = k + 1;
    const bool rec = kmh > d.recorde; if (rec) d.recorde = kmh; const float total = med ? std::round(d.premio[std::size_t(med - 1)] * (med > d.medalha ? 1.f : d.repete)) : 0.f; d.medalha = std::max(d.medalha, med); parar(); bus.push({Ev::Chegou});
    if (med) avisar("Medalha de %s! Média de %.0f km/h%s · %s", MEDALHA[med], double(kmh), rec ? ", seu recorde" : "", Hud::reais(total)); else avisar("Média de %.0f km/h. Para o bronze, faça %.0f km/h", double(kmh), double(d.kmh[0]));
    return total; }
  default: return 0;
  }
}

void Trabalhos::chamarPonto(const RoadGraph &g, const Terrain &ter) {
  const Vector2 p = pts[std::size_t(ponto)]; const bool ultimo = ponto + 1 >= nPontos; esperando = ultimo ? 0 : 1 + int(frand() * 4.99f);
  if (!g.naCalcada(p.x, p.y, 25.f, ax, az, ayaw)) { ax = p.x; az = p.y; ayaw = 0; esperando = 0; } ay = ter.height(ax, az) + g.elevacao(ax, az);
}
/** Um ponto por vez: parar perto, esperar a porta, seguir. No último, todos descem e a viagem é paga. */
float Trabalhos::linhaDeOnibus(float dt, const Quadro &q, Dados &d, const RoadGraph &g, const Terrain &ter, EventBus<> &bus) {
  tempo += dt; const char *nome = d.nome.c_str(); const Vector2 p = pts[std::size_t(ponto)]; const float m = std::min(std::hypot(p.x - q.x, p.y - q.z), std::hypot(ax - q.x, az - q.z)); const int s = int(std::fmax(0.f, prazo - tempo));
  if (tempo > prazo * 2.5f) { parar("A linha atrasou demais e outro motorista assumiu"); return 0; }
  if (!q.dirigindo || q.carro != CarType::ONIBUS) { espera = 0; std::snprintf(buf, sizeof buf, "%s: volte para o ônibus, %d a bordo · %d s", nome, aBordo, s); return 0; }
  std::snprintf(buf, sizeof buf, "%s: ponto %d de %d (%.0f m) · %d a bordo · %d s", nome, ponto + 1, nPontos, double(m), aBordo, s);
  if (m > d.raio || std::fabs(q.vel) > 0.9f) { espera = 0; return 0; }
  std::snprintf(buf, sizeof buf, "%s: porta aberta, espere...", nome); if ((espera += dt) < 2.2f) return 0; espera = 0; Som::batida(0.08f);
  const bool ultimo = ponto + 1 >= nPontos; const int descem = ultimo ? aBordo : int(frand() * 0.6f * float(aBordo)); aBordo += esperando - descem; levados += esperando; ++ponto;
  if (!ultimo) { avisar("Subiram %d, desceram %d", esperando, descem); chamarPonto(g, ter); return 0; }
  etapa = PROCURA; espera = 5; return pagar(d, d.base + d.porPessoa * float(levados), bus);
}

void Trabalhos::desenhar(const Peds &peds, const Material &mat, float simT, bool sombra) const {
  if (atual < 0) return; const Dados &d = lista[std::size_t(atual)];
  if (d.tipo == GUINCHO && (etapa == BUSCAR || engatado)) { if (engatado) ModelosCarro::desenharParado(QUEBRADOS[modelo], CORES[modelo], mat, reboqueX, reboqueY, reboqueZ, reboqueYaw, sombra); else ModelosCarro::desenharParado(QUEBRADOS[modelo], CORES[modelo], mat, ax, ay, az, ayaw, sombra); }
  if (sombra) return;
  if (d.tipo == ONIBUS && etapa == PROVA) for (int k = 0; k < std::min(esperando, 3); ++k) { const float s = 0.9f * float(k - 1); peds.drawStatic(mat, ax + std::cos(ayaw) * s, ay, az - std::sin(ayaw) * s, ayaw, 3 + ponto * 3 + k); }
  if ((d.tipo == ENTREGA || d.tipo == AMBULANCIA) && etapa == BUSCAR) peds.drawStatic(mat, ax, ay, az, ayaw, 7, simT); // o cliente acena
}

std::string Trabalhos::salvo() const {
  std::string s; char b[80]; for (const Dados &d : lista) if (d.feitos) { std::snprintf(b, sizeof b, "%s:%d:%d:%.1f;", d.id.c_str(), d.feitos, d.medalha, double(d.recorde)); s += b; } return s;
}
void Trabalhos::abrir(const std::string &s) {
  for (std::size_t p = 0; p < s.size();) {
    char id[32]; int f = 0, m = 0; float r = 0; if (std::sscanf(s.c_str() + p, "%31[^:]:%d:%d:%f", id, &f, &m, &r) == 4) for (Dados &d : lista) if (d.id == id) { d.feitos = std::max(0, f); d.medalha = std::clamp(m, 0, 3); d.recorde = std::max(0.f, r); }
    const std::size_t e = s.find(';', p); if (e == std::string::npos) break; p = e + 1;
  }
}
