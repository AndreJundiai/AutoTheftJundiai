#include "core/Dinheiro.hpp"
#include "game/Carona.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
constexpr int PRATA = 3; // índice da pintura em Traffic: todo Versonão é prata
constexpr float FOLGA_RUAS = 1.3f, PARA_EM = 9.f, MIRA = 520.f; // m: o caminho é traçado por partes, dentro do mapa que está carregado
float dist(float ax, float az, float bx, float bz) { return std::hypot(ax - bx, az - bz); }
}

bool Carona::carregar(const std::string &arquivo) {
  std::ifstream f(arquivo); if (!f) return false;
  const auto j = nlohmann::json::parse(f, nullptr, false); if (j.is_discarded() || !j.contains("corrida")) return false;
  const auto &c = j["corrida"];
  aj.nome = c.value("nome", aj.nome); aj.carro = c.value("carro", aj.carro); aj.base = c.value("base", aj.base); aj.porKm = c.value("porKm", aj.porKm); aj.minimo = c.value("minimo", aj.minimo);
  aj.nasce = c.value("nasce", aj.nasce); aj.espera = c.value("espera", aj.espera); aj.desiste = c.value("desiste", aj.desiste); aj.falaCada = c.value("falaCada", aj.falaCada);
  motoristas.clear();
  if (c.contains("motoristas")) for (const auto &m : c["motoristas"]) {
    Motorista q; q.nome = m.value("nome", "Motorista");
    const auto le = [&](const char *k, std::vector<std::string> &v) { if (m.contains(k)) for (const auto &s : m[k]) v.push_back(s.get<std::string>()); };
    le("chega", q.chega); le("papo", q.papo); le("noite", q.noite); le("chuva", q.chuva); le("tchau", q.tchau); motoristas.push_back(std::move(q));
  }
  return !motoristas.empty();
}

float Carona::preco(float deX, float deZ, float x, float z) const { return std::max(aj.minimo, std::round(aj.base + aj.porKm * dist(deX, deZ, x, z) * FOLGA_RUAS * 0.001f)); }

void Carona::diz(const char *txt) { std::snprintf(fala, sizeof fala, "%s: \"%s\"", quem >= 0 ? motoristas[std::size_t(quem)].nome.c_str() : aj.nome.c_str(), txt); temFala = true; tFala = 0; }
void Carona::diz(const std::vector<std::string> &de, int k) { if (!de.empty()) diz(de[std::size_t(k) % de.size()].c_str()); }

void Carona::pedir(const char *nome, float x, float z, float jogX, float jogZ) {
  if (etapa != NADA || motoristas.empty()) return;
  std::snprintf(destino, sizeof destino, "%s", nome); destX = x; destZ = z; valor = preco(jogX, jogZ, x, z); total = std::max(1.f, dist(jogX, jogZ, x, z));
  etapa = VINDO; car = -1; t = tAlvo = tFala = tViagem = metros = 0; tentativas = 0; perto = querDescer = disseClima = false; buscaX = jogX; buscaZ = jogZ;
  rng = rng * 1664525u + 1013904223u; quem = int((rng >> 10) % motoristas.size()); papo = int((rng >> 5) % 7u);
  std::snprintf(buf, sizeof buf, "%s: procurando um motorista", aj.nome.c_str());
}

void Carona::cancelar(Traffic &tr) { if (etapa == NADA) return; if (car >= 0 && tr.act[std::size_t(car)]) tr.soltar(car); etapa = NADA; car = -1; perto = false; buf[0] = 0; }

float Carona::encerrar(Traffic &tr, bool inteira) {
  const float v = inteira ? valor : std::clamp(std::round(aj.base + aj.porKm * metros * 0.001f), aj.minimo, std::max(aj.minimo, valor));
  if (quem >= 0) diz(motoristas[std::size_t(quem)].tchau, papo);
  cancelar(tr); return v;
}

// nasce numa rua a uns `nasce` metros, de preferência atrás da câmera, e só onde há caminho até o jogador
bool Carona::nascer(const Quadro &q, Physics &phys, Traffic &tr, RoadGraph &g, const Terrain &ter) {
  float tt; const int ej = g.nearestEdge(q.x, q.z, tt, 90.f); if (ej < 0) return false;
  const int no = int(g.edges[std::size_t(ej)].a), k = tentativas++ % 12; int rota[Traffic::PATH];
  const float a = std::atan2(-q.olhaX, -q.olhaZ) + 0.52f * float((k + 1) / 2) * (k % 2 ? 1.f : -1.f), r = aj.nasce * (tentativas > 12 ? 0.6f : 1.f), x = q.x + std::sin(a) * r, z = q.z + std::cos(a) * r;
  const int e = g.nearestEdge(x, z, tt, 45.f); if (e < 0 || g.beco[std::size_t(e)] || g.edges[std::size_t(e)].len < 12.f) return false;
  if (g.astar(int(g.edges[std::size_t(e)].a), no, rota, Traffic::PATH, 4000) < 1) { // a rua do jogador é solta da malha (viela, estacionamento)? serve uma em volta
    const float b = 0.785f * float(tentativas), w = tentativas % 2 ? 35.f : 70.f; const int ev = g.nearestEdge(q.x + std::sin(b) * w, q.z + std::cos(b) * w, tt, 45.f);
    if (ev < 0 || g.astar(int(g.edges[std::size_t(e)].a), int(g.edges[std::size_t(ev)].a), rota, Traffic::PATH, 4000) < 1) return false;
    g.nearestEdge(x, z, tt, 45.f); // devolve o ponto de partida
  }
  const RoadGraph::Edge &E = g.edges[std::size_t(e)]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b]; const float u = std::clamp(tt / E.len, 0.2f, 0.8f), sx = A.x + (B.x - A.x) * u, sz = A.z + (B.z - A.z) * u;
  if (dist(sx, sz, q.x, q.z) < 45.f) return false;
  tr.limpar(phys, sx, sz, 10.f); car = tr.spawnAlvo(phys, g, ter, sx, sz, no, CarType::VERSONAO, PRATA, 11.f, true); if (car < 0) return false;
  tr.guiar(g, car, q.x, q.z, parada); buscaX = q.x; buscaZ = q.z; t = tAlvo = 0; melhor = 1e9f; tMelhor = 0; return true;
}

Carona::Pedido Carona::update(float dt, const Quadro &q, Physics &phys, Traffic &tr, RoadGraph &g, const Terrain &ter) {
  perto = false; if (etapa == NADA || g.empty()) return SEM;
  t += dt; tFala += dt;
  if (car >= 0 && (!tr.act[std::size_t(car)] || tr.type[std::size_t(car)] != CarType::VERSONAO)) { // o mapa daquele pedaço saiu, ou ele bateu e foi embora
    car = -1; if (etapa == VIAGEM) { etapa = VIAGEM; return ADIANTAR; } etapa = VINDO; t = 0;
  }
  if (q.procurado) { if (etapa == VIAGEM) querDescer = true; else { diz("Opa, polícia atrás de você? Nessa eu não entro. Corrida cancelada."); cancelar(tr); return FOI_EMBORA; } }
  if (car < 0) {
    if (t > aj.desiste) { quem = -1; diz("Nenhum motorista conseguiu chegar aí. Tente numa rua maior."); cancelar(tr); return FOI_EMBORA; }
    if (int(t * 4.f) != int((t - dt) * 4.f)) nascer(q, phys, tr, g, ter); // uma tentativa a cada 0,25 s
    return SEM;
  }
  const auto i = std::size_t(car); const float cx = tr.x[i], cz = tr.z[i];
  const std::string &nome = motoristas[std::size_t(quem)].nome;
  if (etapa != VIAGEM) {
    const float d = dist(cx, cz, q.x, q.z);
    if (etapa == VINDO) {
      if ((tAlvo -= dt) <= 0) { tAlvo = 1.f; if (dist(buscaX, buscaZ, q.x, q.z) > 14.f) { buscaX = q.x; buscaZ = q.z; melhor = 1e9f; } tr.guiar(g, car, buscaX, buscaZ, parada); } // o jogador andou: vai até onde ele está
      std::snprintf(buf, sizeof buf, "%s: %s chega em um %s prata · %.0f m", aj.nome.c_str(), nome.c_str(), aj.carro.c_str(), double(d));
      const float dp = dist(cx, cz, parada.x, parada.y); if (dp < melhor - 2.f) { melhor = dp; tMelhor = 0; } else tMelhor += dt;
      if (dp < PARA_EM || d < 7.f) { etapa = ESPERANDO; t = 0; tr.freio[i] = true; diz(motoristas[std::size_t(quem)].chega, papo); }
      else if (tMelhor > 10.f && d < 45.f && tr.speed[i] < 1.f) { etapa = ESPERANDO; t = 0; tr.freio[i] = true; diz("O trânsito travou aqui na sua rua. Já parei, vem andando até o carro!"); }
      else if (tMelhor > 28.f && d > 40.f) { tr.removeAlvo(phys, car); car = -1; t = 0; } // preso no trânsito: outro carro do mesmo motorista vem por outra rua
      return SEM;
    }
    std::snprintf(buf, sizeof buf, "%s: %s está esperando você · %.0f m", aj.nome.c_str(), nome.c_str(), double(d)); tr.freio[i] = true;
    if (d > 70.f) { etapa = VINDO; tr.freio[i] = false; tMelhor = 0; melhor = 1e9f; return SEM; }
    if (t > aj.espera) { diz("Não achei você. Vou pegar outra corrida, tá?"); cancelar(tr); return FOI_EMBORA; }
    perto = q.aPe && d < aj.raioPorta && tr.speed[i] < 0.6f;
    if (!perto || !q.e) return SEM;
    etapa = VIAGEM; perto = false; t = tAlvo = tViagem = metros = metrosMelhor = tMelhor = 0; melhor = 1e9f; antesX = cx; antesZ = cz; tr.freio[i] = false; tr.comJogador = car; ++papo; diz(motoristas[std::size_t(quem)].papo, papo); return ENTROU;
  }
  // ---- viagem ----
  tViagem += dt; metros += dist(cx, cz, antesX, antesZ); antesX = cx; antesZ = cz;
  const float falta = dist(cx, cz, destX, destZ);
  if ((tAlvo -= dt) <= 0) { // aponta para o destino, ou para um ponto do caminho que já esteja no mapa carregado
    tAlvo = 1.f; const float k = falta > MIRA ? MIRA / falta : 1.f; tr.guiar(g, car, cx + (destX - cx) * k, cz + (destZ - cz) * k, parada);
  }
  if (falta < melhor - 6.f) { melhor = falta; tMelhor = 0; metrosMelhor = metros; } else if (metros > metrosMelhor + 40.f && tViagem < 420.f) { metrosMelhor = metros; tMelhor = 0; } /* andando: a mão única obriga a dar a volta, às vezes para longe */ else if (!tr.vermelho[i] || tViagem > 420.f) tMelhor += dt; // parado no sinal não é estar preso
  std::snprintf(buf, sizeof buf, "%s: indo para %s · %.1f km · %s", aj.nome.c_str(), destino, double(falta) * 0.001, Hud::reais(valor));
  if (querDescer) { tr.freio[i] = true; return tr.speed[i] < 0.5f ? DESCEU : SEM; }
  const bool aqui = falta < MIRA && dist(cx, cz, parada.x, parada.y) < PARA_EM; if (aqui) { tr.freio[i] = true; if (tr.speed[i] < 0.5f) return CHEGOU; } else tr.freio[i] = false;
  if (tFala > aj.falaCada && !aqui) {
    const Motorista &m = motoristas[std::size_t(quem)];
    if (!disseClima && (q.chuva > 0.3f ? !m.chuva.empty() : (q.hora < 5.f || q.hora > 20.f) && !m.noite.empty())) { disseClima = true; diz(q.chuva > 0.3f ? m.chuva : m.noite, papo); } else diz(m.papo, ++papo);
  }
  if ((q.e && tViagem > 4.f) || tMelhor > 70.f) return ADIANTAR;
  return SEM;
}
