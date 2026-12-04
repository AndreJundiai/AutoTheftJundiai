#include "game/NamedNpcs.hpp"
#include "ai/Peds.hpp"
#include "game/Guia.hpp"
#include "map/Terrain.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
const char *M[] = {"Jose", "Joao", "Antonio", "Carlos", "Paulo", "Pedro", "Lucas", "Marcos", "Rafael", "Marcelo", "Bruno", "Fabio", "Renato", "Benedito", "Edson", "Valdir"};
const char *F[] = {"Maria", "Ana", "Adriana", "Juliana", "Marcia", "Fernanda", "Patricia", "Aline", "Sandra", "Camila", "Cida", "Rita", "Vera", "Simone", "Neide", "Luciana"};
const char *SOB[] = {"Silva", "Santos", "Oliveira", "Souza", "Ferreira", "Lima", "Gomes", "Ribeiro", "Bertoni", "Pellicciari", "Mazzola", "Fontana", "Zambon", "Carletti"};
struct Prof { const char *re, *m, *f; const char *falas[4]; };
// profissão pelo nome/categoria do lugar (mesmos textos do jogo web, sem acento por causa da fonte)
const Prof PROFS[] = {
  {"padaria|bakery|panifica", "padeiro", "padeira", {"O pao frances sai quentinho as seis e as quatro, viu?", "Quer um pingado? Aqui e o melhor da rua.", "Acordo as tres da manha pra sovar a massa.", "Leva um sonho de creme, saiu agora."}},
  {"mercado|supermarket|atacad|grocery", "operador de caixa", "operadora de caixa", {"Vai querer CPF na nota?", "Fila ta grande hoje, dia de pagamento.", "Tem promocao de uva Niagara, aproveita.", "Passa no debito ou no credito?"}},
  {"posto|fuel|gas_station", "frentista", "frentista", {"Completa? Gasolina ou etanol?", "Cuidado na Anhanguera, a policia ta parando todo mundo.", "Calibro o pneu pra voce, e rapidinho.", "Ja viu o preco do combustivel hoje?"}},
  {"farmacia|drogaria|pharmacy", "farmaceutico", "farmaceutica", {"Precisa de receita pra esse ai, viu?", "Tem generico mais barato, quer?", "Afericao de pressao e de graca aqui.", "Ta com cara de quem dormiu pouco."}},
  {"bar|boteco|pub|choperia", "garcom", "garconete", {"Mesa pra um? Ja trago o cardapio.", "O torresmo da casa e famoso.", "Hoje tem jogo do Paulista, vai lotar.", "Uma gelada pra acompanhar?"}},
  {"restaurante|restaurant|pizz|lanch|cantina|food", "cozinheiro", "cozinheira", {"Hoje tem virado a paulista.", "A cozinha fecha as onze.", "Prova esse molho, receita da nonna.", "Sem tempo pra conversa, pedido saindo!"}},
  {"banco|bank|itau|bradesco|santander|caixa", "seguranca", "seguranca", {"Circulando, por favor.", "To de olho em voce, rapaz.", "Agencia abre as dez.", "Sem capacete aqui dentro, ta?"}},
  {"escola|school|emeb|colegio|faculdade", "professor", "professora", {"Os alunos tao impossiveis hoje.", "Estudou? Nunca e tarde.", "Reuniao de pais as sete.", "A biblioteca ta aberta pra comunidade."}},
  {"oficina|mecanica|auto ?center|borracharia|automotive", "mecanico", "mecanica", {"Esse barulho ai e a suspensao.", "Traz que eu dou uma olhada, sem compromisso.", "Peca ta cara, viu.", "Carro roubado eu nao mexo, nem vem."}},
  {"barbearia|salao|cabelo|barber|beauty", "barbeiro", "cabeleireira", {"Degrade ou na tesoura?", "Senta que e sua vez.", "Ouvi falar que tem blitz na avenida.", "Barba feita, vida nova."}},
  {".", "vendedor", "vendedora", {"Posso ajudar? Ta tudo em promocao.", "Parcelo em dez vezes sem juros.", "Chegou coisa nova ontem, da uma olhada.", "Movimento ta fraco hoje, viu."}},
};
constexpr int NPROF = int(sizeof PROFS / sizeof PROFS[0]);
unsigned hashS(const std::string &s) { unsigned h = 2166136261u; for (unsigned char c : s) { h ^= c; h *= 16777619u; } return h; }
int profDe(const std::string &nomeLugar, const std::string &cat) {
  // "nome categoria" sem acento e minúsculo, num buffer fixo (nada aloca)
  char k[256]; std::size_t n = Guia::semAcento(nomeLugar.data(), nomeLugar.size(), k, sizeof k);
  if (n + 2 < sizeof k) { k[n++] = ' '; n += Guia::semAcento(cat.data(), cat.size(), k + n, sizeof k - n); }
  k[n] = 0;
  char alt[64];
  for (int i = 0; i < NPROF - 1; ++i) {
    // busca simples por alternativas separadas por '|' (sem std::regex)
    for (const char *a = PROFS[i].re; *a;) {
      const char *b = std::strchr(a, '|'); const std::size_t L = b ? std::size_t(b - a) : std::strlen(a);
      if (L && L < sizeof alt) { std::memcpy(alt, a, L); alt[L] = 0; if (std::strstr(k, alt)) return i; }
      a = b ? b + 1 : a + L;
    }
  }
  return NPROF - 1;
}
}

bool NamedNpcs::update(float dt, float px, float pz, const Streamer &mapa, RoadGraph &g, const Terrain &ter) {
  if ((t -= dt) > 0 || g.empty()) return false;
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
  const unsigned h = hashS(best->nome);
  const bool mulher = h & 1;
  prof[slot] = profDe(best->nome, best->categoria);
  const Prof &P = PROFS[prof[slot]];
  const int idade = 19 + int((h >> 8) % 50);
  char lugar[96]; Guia::ascii(best->nome.data(), best->nome.size(), lugar, sizeof lugar);
  if (idade >= 50) std::snprintf(nome[slot], sizeof nome[slot], "%s%s - %s - %s", mulher ? "Dona " : "Seu ", mulher ? F[(h >> 3) % 16] : M[(h >> 3) % 16], mulher ? P.f : P.m, lugar);
  else std::snprintf(nome[slot], sizeof nome[slot], "%s %s - %s - %s", mulher ? F[(h >> 3) % 16] : M[(h >> 3) % 16], SOB[(h >> 12) % 14], mulher ? P.f : P.m, lugar);
  std::snprintf(chave[slot], sizeof chave[slot], "%s", best->nome.c_str());
  act[slot] = true; x[slot] = nx; z[slot] = nz; y[slot] = ter.height(nx, nz); variante[slot] = int(h % 24); vez[slot] = 0; this->mulher[slot] = mulher;
  return true;
}

int NamedNpcs::perto(float px, float pz) const {
  int b = -1; float bd = 2.6f;
  for (int i = 0; i < N; ++i) if (act[i]) { const float d = std::hypot(x[i] - px, z[i] - pz); if (d < bd) { bd = d; b = i; } }
  return b;
}

const char *NamedNpcs::falar(int i) { const Prof &P = PROFS[prof[i]]; return P.falas[(vez[i]++) % 4]; }

void NamedNpcs::draw(const Peds &peds, const Material &mat) const {
  for (int i = 0; i < N; ++i) if (act[i]) peds.drawStatic(mat, x[i], y[i], z[i], yaw[i], variante[i], 0.f, !mulher[i]);
}
