#include "game/NamedNpcs.hpp"
#include "ai/Peds.hpp"
#include "game/Guia.hpp"
#include "map/Terrain.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
unsigned hashS(const std::string &s) { unsigned h = 2166136261u; for (unsigned char c : s) { h ^= c; h *= 16777619u; } return h; }
/** Gerador da semente (o mesmo "mulberry" do NpcGenerator.js): a mesma pessoa no mesmo lugar. */
struct Rng {
  int s;
  float operator()() {
    s = int(unsigned(s) + 0x6d2b79f5u);
    unsigned t = unsigned(s);
    t = (t ^ (t >> 15)) * (1u | unsigned(s));
    t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t;
    return float((t ^ (t >> 14)) / 4294967296.0);
  }
};
/** `k` contém alguma das alternativas "a|b|c"? Com `palavra`, só a palavra inteira (bar ≠ barbearia/Barbosa). */
bool tem(const char *k, const char *alts, bool palavra = false) {
  char alt[48];
  for (const char *a = alts; *a;) {
    const char *b = std::strchr(a, '|'); const std::size_t L = b ? std::size_t(b - a) : std::strlen(a);
    if (L && L < sizeof alt) {
      std::memcpy(alt, a, L); alt[L] = 0;
      for (const char *p = std::strstr(k, alt); p; p = std::strstr(p + 1, alt)) {
        if (!palavra) return true;
        const bool ini = p == k || !std::isalnum((unsigned char)p[-1]), fim = !std::isalnum((unsigned char)p[L]);
        if (ini && fim) return true;
      }
    }
    a = b ? b + 1 : a + L;
  }
  return false;
}
/** Copia `src` para dst[pos..] (até cap-1); devolve a nova posição. */
std::size_t poe(char *dst, std::size_t pos, std::size_t cap, const char *src) {
  while (*src && pos + 1 < cap) dst[pos++] = *src++;
  return pos;
}
}

bool NamedNpcs::carregar(const std::string &caminho) {
  std::ifstream f(caminho);
  if (!f) { TraceLog(LOG_ERROR, "ATJ: NPCs: nao achei %s (NPCs com nome desligados)", caminho.c_str()); return false; }
  const nlohmann::json j = nlohmann::json::parse(f, nullptr, false);
  if (j.is_discarded() || !j.contains("profissoes") || !j.contains("nomes")) { TraceLog(LOG_ERROR, "ATJ: NPCs: %s invalido", caminho.c_str()); return false; }
  for (const auto &[id, p] : j["profissoes"].items()) {
    Prof P; P.id = id; P.m = p.value("m", id); P.f = p.value("f", id);
    if (p.contains("falas")) for (const auto &fa : p["falas"]) P.falas.push_back(fa.get<std::string>());
    if (P.falas.empty()) P.falas.push_back("...");
    profs.push_back(std::move(P));
  }
  for (const auto &n : j["nomes"].value("m", nlohmann::json::array())) nomesM.push_back(n.get<std::string>());
  for (const auto &n : j["nomes"].value("f", nlohmann::json::array())) nomesF.push_back(n.get<std::string>());
  for (const auto &n : j["nomes"].value("sobrenomes", nlohmann::json::array())) sobrenomes.push_back(n.get<std::string>());
  const bool ok = !profs.empty() && !nomesM.empty() && !nomesF.empty() && !sobrenomes.empty();
  TraceLog(ok ? LOG_INFO : LOG_ERROR, "ATJ: NPCs: %d profissoes, %d+%d nomes", int(profs.size()), int(nomesM.size()), int(nomesF.size()));
  if (!ok) profs.clear();
  return ok;
}

int NamedNpcs::idDe(const char *id) const {
  for (std::size_t i = 0; i < profs.size(); ++i) if (profs[i].id == id) return int(i);
  return -1;
}

int NamedNpcs::profissaoDe(const std::string &nomeLugar, const std::string &cat) const {
  // porte do professionFor (NpcGenerator.js): k = categoria do mapa, n = nome do lugar (sem acento, minúsculo)
  char k[128], kn[256];
  const std::size_t nk = Guia::semAcento(cat.data(), cat.size(), k, sizeof k);
  std::memcpy(kn, k, nk); std::size_t n = nk;
  kn[n++] = ' '; n += Guia::semAcento(nomeLugar.data(), nomeLugar.size(), kn + n, sizeof kn - n); kn[n] = 0;
  const char *id = nullptr;
  if (std::strncmp(kn + nk + 1, "serra do japi", 13) == 0) id = "guarda"; // vigia da área protegida (só o lugar com esse nome: há condomínio e recanto "Serra do Japi")
  else if (tem(kn, "bakery|padaria|panifica")) id = "padeiro";
  else if (tem(kn, "supermarket|grocery|wholesale|convenience|mercado|atacad")) id = "caixa";
  else if (tem(kn, "fuel|posto|gas_station")) id = "frentista";
  else if (tem(k, "pharmacy|chemist|farmacia|drogaria")) id = "farmaceutico";
  else if (tem(k, "clinic|dentist|doctor|hospital")) id = "enfermeiro";
  else if (tem(k, "police|delegacia")) id = "policial";
  else if (tem(k, "bank|atm|banco")) id = "seguranca";
  else if (tem(kn, "hairdresser|barber|beauty|salao|barbearia")) id = "barbeiro"; // antes do "bar"
  else if (tem(kn, "bar|pub|nightclub|choperia|boteco", true)) id = "garcom";
  else if (tem(kn, "restaurant|pizz|cantina")) id = "cozinheiro";
  else if (tem(kn, "cafe|fast_food|food|lanch")) id = "garcom";
  else if (tem(kn, "school|college|university|escola|emeb|colegio|faculdade")) id = "professor";
  else if (tem(kn, "car_repair|automotive|mecanica|auto center|autocenter|borracharia")) id = "mecanico";
  else if (tem(k, "park|parque|praca|monument")) id = "aposentado";
  else if (tem(k, "industr|warehouse|armazem")) id = "zelador";
  else if (tem(k, "shop|store|clothes|shoes|electronics|hardware|furniture|comercio")) id = "vendedor";
  return id ? idDe(id) : -1;
}

bool NamedNpcs::update(float dt, float px, float pz, const Streamer &mapa, RoadGraph &g, const Terrain &ter) {
  if ((t -= dt) > 0 || (g.empty() && !mapa.naMata(px, pz)) || profs.empty()) return false;
  t = 0.5f;
  bool mudou = false;
  // sai quem ficou longe
  for (int i = 0; i < N; ++i) if (act[i] && std::hypot(x[i] - px, z[i] - pz) > 90.f) { act[i] = false; mudou = true; }
  // entra o lugar com nome mais perto (até 70 m) que ainda não tem NPC
  const PlaceInfo *best = nullptr; float bd = 70.f;
  mapa.forEachPlace([&](const PlaceInfo &p) {
    const float d = std::hypot(p.x - px, p.z - pz);
    if (d >= bd || p.nome.size() < 3) return;
    for (int i = 0; i < N; ++i) if (act[i] && std::strncmp(chave[i], p.nome.c_str(), sizeof chave[i] - 1) == 0) return;
    if (profissaoDe(p.real, p.categoria) < 0) return; // lugar sem funcionário (como no JS)
    bd = d; best = &p;
  });
  int slot = -1;
  for (int i = 0; i < N && slot < 0; ++i) if (!act[i]) slot = i;
  if (!best || slot < 0) return mudou;
  // na calçada em frente ao lugar (ponto da rua mais perto, deslocado para o lado do lugar)
  float tt; const int e = g.nearestEdge(best->x, best->z, tt, 60.f);
  float nx = best->x, nz = best->z;
  if (e >= 0) {
    const RoadGraph::Edge &E = g.edges[std::size_t(e)]; const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b];
    const float u = tt / E.len, qx = A.x + (B.x - A.x) * u, qz = A.z + (B.z - A.z) * u, vx = best->x - qx, vz = best->z - qz, vl = std::sqrt(vx * vx + vz * vz) + 1e-6f;
    nx = qx + vx / vl * (E.w * 0.5f + 1.6f); nz = qz + vz / vl * (E.w * 0.5f + 1.6f);
    yaw[slot] = std::atan2(-vx, -vz); // de frente para a rua
  }
  else { nx += 1.9f; nz -= 1.2f; } // sem rua perto (serra): ao lado da placa do lugar
  // prédio explorável (world/Interiores): o funcionário fica atrás do balcão, no piso do interior
  float ny = -1e9f;
  if (best->interior) {
    float bi = 60.f;
    mapa.forEachInterior([&](const InteriorInfo &in) {
      const float d = std::hypot(in.cx - best->x, in.cz - best->z);
      if (d < bi && in.nome == best->nome) { bi = d; nx = in.atX; nz = in.atZ; ny = in.chaoY; yaw[slot] = in.atYaw; }
    });
  }
  const int pr = profissaoDe(best->real, best->categoria);
  if (pr < 0) return mudou;
  const unsigned h = hashS(best->nome);
  Rng r{int(h)};
  const bool mulher = r() < 0.5f;
  const std::vector<std::string> &lista = mulher ? nomesF : nomesM;
  const std::string &pn = lista[std::size_t(r() * float(lista.size())) % lista.size()];
  const std::string &sob = sobrenomes[std::size_t(r() * float(sobrenomes.size())) % sobrenomes.size()];
  const Prof &P = profs[std::size_t(pr)];
  const int idade = P.id == "aposentado" ? 62 + int(r() * 20) : 19 + int(r() * 42);
  prof[slot] = pr;
  std::snprintf(primeiro[slot], sizeof primeiro[slot], "%s", pn.c_str());
  std::snprintf(lugar[slot], sizeof lugar[slot], "%s", best->nome.c_str());
  const char *nr = mapa.nomeRua(nx, nz);
  std::snprintf(rua[slot], sizeof rua[slot], "%s", nr ? nr : "rua");
  if (idade >= 50) std::snprintf(nome[slot], sizeof nome[slot], "%s %s - %s - %s", mulher ? "Dona" : "Seu", pn.c_str(), mulher ? P.f.c_str() : P.m.c_str(), best->nome.c_str());
  else std::snprintf(nome[slot], sizeof nome[slot], "%s %s - %s - %s", pn.c_str(), sob.c_str(), mulher ? P.f.c_str() : P.m.c_str(), best->nome.c_str());
  std::snprintf(chave[slot], sizeof chave[slot], "%s", best->nome.c_str());
  TraceLog(LOG_INFO, "ATJ: NPC de lugar: %s em %.0f, %.0f", nome[slot], double(nx), double(nz));
  act[slot] = true; x[slot] = nx; z[slot] = nz; y[slot] = ny > -1e8f ? ny : ter.height(nx, nz); variante[slot] = int(h % 24); vez[slot] = 0; this->mulher[slot] = mulher;
  return true;
}

int NamedNpcs::perto(float px, float pz) const {
  int b = -1; float bd = 2.6f;
  for (int i = 0; i < N; ++i) if (act[i]) { const float d = std::hypot(x[i] - px, z[i] - pz); if (d < bd) { bd = d; b = i; } }
  return b;
}

const char *NamedNpcs::falar(int i) {
  const Prof &P = profs[std::size_t(prof[i])];
  const char *src = P.falas[std::size_t(vez[i]++) % P.falas.size()].c_str();
  // troca {local} {rua} {nome} {jogador} num buffer fixo (nada aloca)
  char *o = fala[i]; const std::size_t cap = sizeof fala[i]; std::size_t n = 0;
  while (*src && n + 1 < cap) {
    if (*src == '{') {
      const char *val = nullptr; std::size_t L = 0;
      if (!std::strncmp(src, "{local}", 7)) { val = lugar[i]; L = 7; }
      else if (!std::strncmp(src, "{rua}", 5)) { val = rua[i]; L = 5; }
      else if (!std::strncmp(src, "{nome}", 6)) { val = primeiro[i]; L = 6; }
      else if (!std::strncmp(src, "{jogador}", 9)) { val = "André"; L = 9; }
      if (val) { n = poe(o, n, cap, val); src += L; continue; }
    }
    o[n++] = *src++;
  }
  o[n] = 0;
  return o;
}

void NamedNpcs::draw(const Peds &peds, const Material &mat) const {
  for (int i = 0; i < N; ++i) if (act[i]) peds.drawStatic(mat, x[i], y[i], z[i], yaw[i], variante[i], 0.f, !mulher[i], mulher[i] ? 1 : 0);
}
