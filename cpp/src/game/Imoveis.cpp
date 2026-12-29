#include "game/Imoveis.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <nlohmann/json.hpp>

bool Imoveis::carregar(const std::string &arquivo) {
  char *txt = LoadFileText(arquivo.c_str()); if (!txt) return false;
  const auto j = nlohmann::json::parse(txt, nullptr, false); UnloadFileText(txt); if (!j.is_object()) return false;
  try {
    std::vector<Imovel> n; data = j.at("data"); if (data.size() == 10) data = data.substr(8) + "/" + data.substr(5, 2) + "/" + data.substr(0, 4); diasAluguel = std::max(1, j.at("diasAluguel").get<int>());
    for (const auto &q : j.at("itens")) {
      Imovel i; i.rua = q.at("rua"); i.bairro = q.at("bairro"); i.m2 = q.at("m2"); i.quartos = q.at("quartos"); i.venda = q.at("venda"); i.aluguel = q.at("aluguel");
      char ch[96]; Guia::chaveRua(i.rua.c_str(), ch, sizeof ch); i.norma = ch;
      if (i.norma.empty() || (i.venda <= 0 && i.aluguel <= 0)) { TraceLog(LOG_WARNING, "RJ: imoveis.json: %s sem preço", i.rua.c_str()); return false; }
      n.push_back(std::move(i));
    }
    lista = std::move(n);
  } catch (const nlohmann::json::exception &e) { TraceLog(LOG_WARNING, "RJ: imoveis.json: %s", e.what()); return false; }
  return true;
}

void Imoveis::procurarRuas(PlacesIndex &idx) const { std::vector<std::string> r; for (const Imovel &i : lista) r.push_back(i.norma); idx.ruas(r); }

bool Imoveis::naRua(const Streamer &mapa, float x, float z, const std::string &norma) const {
  const char *n = mapa.nomeRua(x, z); if (!n) return false;
  char b[96]; Guia::chaveRua(n, b, sizeof b); return norma == b;
}

void Imoveis::procurar(float px, float pz, const PlacesIndex &idx, const Streamer &mapa, const RoadGraph &g, const Physics &phys, const Portas &portas) {
  int falta = -1, pronto = -1; float bf = ALCANCE, bp = ALCANCE;
  for (int i = 0; i < int(lista.size()); ++i) {
    Imovel &q = lista[std::size_t(i)]; if (!q.ponto) q.ponto = idx.rua(i, q.x, q.z); if (!q.ponto) continue;
    if (q.l.ok) { if (const float d = std::hypot(q.l.x - px, q.l.z - pz); d < bp) { bp = d; pronto = i; } }
    else if (const float d = std::hypot(q.x - px, q.z - pz); d < bf && q.tentativas < 90 && mapa.ready(q.x, q.z)) { bf = d; falta = i; }
  }
  if (falta >= 0) for (int k = 0; k < 3; ++k) { // raios na parede pela calçada, cada vez mais longe do ponto
    Imovel &q = lista[std::size_t(falta)]; Parede::Lugar l = Parede::tentar(q.x, q.z, q.tentativas++, 0.75f, mapa, g, phys); if (l.ok) l.ok = naRua(mapa, l.x + std::sin(l.yaw) * 2.f, l.z + std::cos(l.yaw) * 2.f, q.norma);
    for (int i = 0; i < Portas::N && l.ok; ++i) if (const auto &o = portas.p[std::size_t(i)]; i != VAGA && o.ok && std::hypot(o.x - l.x, o.z - l.z) < 14.f) l.ok = false;
    if (float cx, cz, r; !l.ok && q.tentativas >= 90 && g.naCalcada(q.x, q.z, 40.f, cx, cz, r) && naRua(mapa, cx, cz, q.norma)) l = {cx, mapa.height(cx, cz), cz, r, 1.f, true}; // rua sem parede de frente: a porta fica na calçada
    if (l.ok) { q.l = l; TraceLog(LOG_INFO, "RJ: imóvel: %s, porta a %.0f m do ponto do mapa", q.rua.c_str(), double(std::hypot(l.x - q.x, l.z - q.z))); break; }
  }
  if (perto >= 0) if (const Parede::Lugar &l = lista[std::size_t(perto)].l; l.ok && std::hypot(l.x - px, l.z - pz) < TROCA) return; // está usando este
  perto = pronto;
}

const Imoveis::Imovel *Imoveis::venceu() { for (Imovel &q : lista) if (q.ate > 0 && q.ate <= hoje) { q.ate = 0; if (!q.comprado) return &q; } return nullptr; }

int Imoveis::maisPerto(float x, float z, int *out, int n) const {
  int k = 0;
  for (const bool meus : {true, false}) for (; k < n;) {
    int b = -1; float bd = 1e18f;
    for (int i = 0; i < int(lista.size()); ++i) { const Imovel &q = lista[std::size_t(i)]; if (!q.ponto || meu(i) != meus || std::find(out, out + k, i) != out + k) continue; if (const float d = (q.x - x) * (q.x - x) + (q.z - z) * (q.z - z); d < bd) { bd = d; b = i; } }
    if (b < 0) break; out[k++] = b;
  }
  return k;
}

const char *Imoveis::reais(float v, char *b, std::size_t n) {
  char c[24]; const int t = std::snprintf(c, sizeof c, "%.0f", double(v)); std::size_t o = std::size_t(std::snprintf(b, n, "R$ "));
  for (int i = 0; i < t && o + 2 < n; ++i) { if (i && (t - i) % 3 == 0) b[o++] = '.'; b[o++] = c[i]; } b[o] = 0; return b;
}

std::string Imoveis::salvo() const {
  std::string s; char b[32];
  for (const Imovel &q : lista) if (q.comprado || q.ate > 0) { std::snprintf(b, sizeof b, "%06x:%d:%d;", codigo(q.norma), int(q.comprado), q.ate); s += b; }
  return s;
}
void Imoveis::abrir(const std::string &s) {
  for (std::size_t p = 0; p < s.size();) {
    unsigned k = 0; int c = 0, a = 0; if (std::sscanf(s.c_str() + p, "%x:%d:%d", &k, &c, &a) == 3) for (Imovel &q : lista) if (codigo(q.norma) == k) { q.comprado = c != 0; q.ate = a; }
    const std::size_t f = s.find(';', p); if (f == std::string::npos) break; p = f + 1;
  }
}
