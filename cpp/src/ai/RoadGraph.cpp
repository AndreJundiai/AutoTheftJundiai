#include "ai/RoadGraph.hpp"
#include "map/Terrain.hpp"
#include <algorithm>
#include <cmath>

void RoadGraph::build(const std::vector<const std::vector<RoadPiece> *> &pieces) {
  nodes.clear(); edges.clear(); adj.clear();
  std::size_t trechos = 0;
  for (const auto *list : pieces) trechos += list->size();
  std::size_t casas = 64; while (casas < trechos * 4) casas <<= 1; // no máximo 2 pontas por trecho: ocupação <= 50%
  constexpr std::uint32_t VAZIA = ~0u;
  tabela.assign(casas, Casa{0, VAZIA});
  edges.reserve(trechos); nodes.reserve(trechos + trechos / 4);
  // ponta quantizada (0,3 m) → nó
  auto key = [](float x, float z) { return (std::uint64_t(std::uint32_t(std::lround(x / 0.3f) + 0x40000000)) << 32) | std::uint32_t(std::lround(z / 0.3f) + 0x40000000); };
  auto node = [&](float x, float z) {
    const std::uint64_t k = key(x, z);
    std::size_t h = std::size_t((k * 0x9E3779B97F4A7C15ull) >> 32) & (casas - 1);
    for (; tabela[h].no != VAZIA; h = (h + 1) & (casas - 1)) if (tabela[h].chave == k) return tabela[h].no;
    const std::uint32_t i = std::uint32_t(nodes.size());
    nodes.push_back({x, z, 0, 0}); tabela[h] = {k, i};
    return i;
  };
  for (const auto *list : pieces) for (const RoadPiece &p : *list) {
    const std::uint32_t a = node(p.ax, p.az), b = node(p.bx, p.bz);
    if (a == b) continue;
    edges.push_back({a, b, std::hypot(p.bx - p.ax, p.bz - p.az), p.w, p.piso, p.unica});
  }
  // adjacência (CSR): conta, prefixo, preenche
  for (const Edge &e : edges) { ++nodes[e.a].count; ++nodes[e.b].count; }
  std::uint32_t acc = 0;
  for (Node &n : nodes) { n.first = acc; acc += n.count; n.count = 0; }
  adj.resize(acc);
  for (std::uint32_t i = 0; i < edges.size(); ++i) { Node &A = nodes[edges[i].a], &B = nodes[edges[i].b]; adj[A.first + A.count++] = i; adj[B.first + B.count++] = i; }
  // ruas sem saída: tira as pontas soltas, uma a uma, até o cruzamento de onde a rua sai
  beco.assign(edges.size(), 0); cameFrom.assign(nodes.size(), 0); gScore.assign(nodes.size(), 0);
  for (std::size_t n = 0; n < nodes.size(); ++n) cameFrom[n] = int(nodes[n].count); // ligações que restam (buffers do A*, refeitos logo abaixo)
  for (std::uint32_t n0 = 0; n0 < nodes.size(); ++n0)
    for (std::uint32_t n = n0; cameFrom[n] == 1;) {
      std::uint32_t e = ~0u; for (std::uint32_t k = nodes[n].first; k < nodes[n].first + nodes[n].count; ++k) if (!beco[adj[k]]) e = adj[k];
      if (e == ~0u || gScore[n] + edges[e].len > BECO) break;
      const std::uint32_t m = edges[e].a == n ? edges[e].b : edges[e].a; beco[e] = 1; cameFrom[n] = 0; --cameFrom[m]; gScore[m] = std::max(gScore[m], gScore[n] + edges[e].len); n = m;
    }
  // grade espacial
  float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
  for (const Node &n : nodes) { x0 = std::min(x0, n.x); z0 = std::min(z0, n.z); x1 = std::max(x1, n.x); z1 = std::max(z1, n.z); }
  if (nodes.empty()) { gw = gh = 0; cellStart.clear(); cellNodes.clear(); }
  else {
    gx0 = int(std::floor(x0 / CELL)); gz0 = int(std::floor(z0 / CELL));
    gw = int(std::floor(x1 / CELL)) - gx0 + 1; gh = int(std::floor(z1 / CELL)) - gz0 + 1;
    cellStart.assign(std::size_t(gw) * gh + 1, 0);
    auto cellOf = [&](const Node &n) { return std::size_t(int(std::floor(n.z / CELL)) - gz0) * gw + std::size_t(int(std::floor(n.x / CELL)) - gx0); };
    for (const Node &n : nodes) ++cellStart[cellOf(n) + 1];
    for (std::size_t i = 1; i < cellStart.size(); ++i) cellStart[i] += cellStart[i - 1];
    cellNodes.assign(nodes.size(), 0);
    std::vector<std::uint32_t> fill(cellStart.begin(), cellStart.end() - 1);
    for (std::uint32_t i = 0; i < nodes.size(); ++i) cellNodes[fill[cellOf(nodes[i])]++] = i;
  }
  gScore.assign(nodes.size(), 0); cameFrom.assign(nodes.size(), -1); stamp.assign(nodes.size(), 0); heap.clear(); heap.reserve(edges.size() * 2 + 1);
  curStamp = 1;
  ++version;
}

int RoadGraph::nearestNode(float x, float z) const {
  if (!gw) return -1;
  const int cx = int(std::floor(x / CELL)) - gx0, cz = int(std::floor(z / CELL)) - gz0;
  int best = -1; float bd = 1e18f;
  for (int r = 0; r < 40 && (best < 0 || float(r - 1) * CELL < std::sqrt(bd)); ++r)
    for (int i = cx - r; i <= cx + r; ++i) for (int k = cz - r; k <= cz + r; ++k) {
      if (std::max(std::abs(i - cx), std::abs(k - cz)) != r || i < 0 || k < 0 || i >= gw || k >= gh) continue;
      const std::size_t c = std::size_t(k) * gw + std::size_t(i);
      for (std::uint32_t q = cellStart[c]; q < cellStart[c + 1]; ++q) {
        const Node &n = nodes[cellNodes[q]];
        const float d = (n.x - x) * (n.x - x) + (n.z - z) * (n.z - z);
        if (d < bd) { bd = d; best = int(cellNodes[q]); }
      }
    }
  return best;
}

int RoadGraph::nearestEdge(float x, float z, float &t, float maxDist) const {
  const int n = nearestNode(x, z);
  if (n < 0) return -1;
  // arestas dos nós em volta do mais perto (2 anéis de vizinhança bastam para trechos curtos)
  int best = -1; float bd = maxDist * maxDist;
  auto test = [&](std::uint32_t ei) {
    const Edge &e = edges[ei]; const Node &A = nodes[e.a], &B = nodes[e.b];
    const float dx = B.x - A.x, dz = B.z - A.z, L2 = dx * dx + dz * dz;
    if (L2 < 1e-4f) return;
    const float u = std::clamp(((x - A.x) * dx + (z - A.z) * dz) / L2, 0.f, 1.f);
    const float qx = A.x + dx * u, qz = A.z + dz * u, d = (qx - x) * (qx - x) + (qz - z) * (qz - z);
    if (d < bd) { bd = d; best = int(ei); t = u * e.len; }
  };
  const Node &N = nodes[std::size_t(n)];
  for (std::uint32_t k = N.first; k < N.first + N.count; ++k) {
    test(adj[k]);
    const Edge &e = edges[adj[k]]; const Node &O = nodes[e.a == std::uint32_t(n) ? e.b : e.a];
    for (std::uint32_t j = O.first; j < O.first + O.count; ++j) test(adj[j]);
  }
  if (best < 0) for (std::uint32_t e = 0; e < std::uint32_t(edges.size()); ++e) test(e); // meio de um trecho comprido: o nó mais perto é de outra rua
  return best;
}

float RoadGraph::elevacao(float x, float z) const {
  float t; const int i = nearestEdge(x, z, t, 14.f);
  if (i < 0) return 0.f;
  const Edge &e = edges[std::size_t(i)]; const Node &A = nodes[e.a], &B = nodes[e.b];
  const float u = t / e.len, d = std::hypot(A.x + (B.x - A.x) * u - x, A.z + (B.z - A.z) * u - z) - e.w * 0.5f;
  if (d < 0) return e.piso;                    // leito
  return e.w >= 5.5f && d < 2.5f ? 0.26f : 0.f;  // calçada de 2,4 m
}

float RoadGraph::elevacaoRodas(const Terrain &ter, float x, float z) const {
  float t; const int i = nearestEdge(x, z, t, 14.f);
  if (i < 0) return 0.f;
  const Edge &e = edges[std::size_t(i)]; const Node &A = nodes[e.a], &B = nodes[e.b];
  const float ux = (B.x - A.x) / e.len, uz = (B.z - A.z) / e.len, lado = (x - A.x) * -uz + (z - A.z) * ux, meia = e.w * 0.5f; // lado: m para a esquerda da linha do meio
  if (std::fabs(lado) >= meia) return elevacao(x, z);
  const float placas = std::max(1.f, std::ceil(e.len / 8.f)), passo = e.len / placas, s = std::min(std::floor(t / passo), placas - 1.f) * passo;
  const auto canto = [&](float ao, float l) { return ter.height(A.x + ux * ao - uz * l, A.z + uz * ao + ux * l); };
  const float n = float(ter.dobras(A.x + ux * s, A.z + uz * s, A.x + ux * (s + passo), A.z + uz * (s + passo), meia)), pp = passo / n, s2 = s + std::min(std::floor((t - s) / pp), n - 1.f) * pp;
  const float k = std::clamp((t - s2) / pp, 0.f, 1.f), v = lado / meia * 0.5f + 0.5f;
  const float ini = canto(s2, -meia) * (1 - v) + canto(s2, meia) * v, fim = canto(s2 + pp, -meia) * (1 - v) + canto(s2 + pp, meia) * v;
  return std::clamp(ini + (fim - ini) * k - ter.height(x, z), -0.5f, 1.1f) + e.piso;
}

bool RoadGraph::naBeira(float x, float z, float maxDist, float &ox, float &oz, float &rumo) const {
  float t; const int i = nearestEdge(x, z, t, maxDist);
  if (i < 0) return false;
  const Edge &e = edges[std::size_t(i)]; const Node &A = nodes[e.a], &B = nodes[e.b];
  const float dx = (B.x - A.x) / e.len, dz = (B.z - A.z) / e.len, lado = (x - A.x) * dz - (z - A.z) * dx >= 0 ? 1.f : -1.f, off = e.w * 0.5f + 0.3f;
  ox = A.x + dx * t + dz * off * lado; oz = A.z + dz * t - dx * off * lado; rumo = std::atan2(-dz * lado, dx * lado);
  return true;
}

bool RoadGraph::naCalcada(float x, float z, float maxDist, float &ox, float &oz, float &rumo) const {
  float t; const int i = nearestEdge(x, z, t, maxDist);
  if (i < 0) return false;
  const Edge &e = edges[std::size_t(i)]; const Node &A = nodes[e.a], &B = nodes[e.b];
  const float folga = std::min(11.f, e.len * 0.5f), dx = (B.x - A.x) / e.len, dz = (B.z - A.z) / e.len;
  const float ladoPerto = (x - A.x) * dz - (z - A.z) * dx >= 0 ? 1.f : -1.f, off = e.w * 0.5f + 1.45f;
  // pode cair no canteiro ou na outra pista de uma avenida dupla: tenta os dois lados e outros pontos do quarteirão
  float melhor = -1e9f;
  for (int k = 0; k < 10; ++k) {
    const float lado = k % 2 ? -ladoPerto : ladoPerto, anda = float((k / 2 + 1) / 2) * ((k / 2) % 2 ? 14.f : -14.f);
    const float s = std::clamp(t + anda, folga, e.len - folga), px = A.x + dx * s + dz * off * lado, pz = A.z + dz * s - dx * off * lado;
    float tt; const int o = nearestEdge(px, pz, tt, 40.f);
    float livre = 40.f; // distância até o leito da rua mais perto
    if (o >= 0) { const Edge &q = edges[std::size_t(o)]; const Node &C = nodes[q.a], &D = nodes[q.b]; const float u = tt / q.len; livre = std::hypot(C.x + (D.x - C.x) * u - px, C.z + (D.z - C.z) * u - pz) - q.w * 0.5f; }
    // a outra pista pode ser a segunda mais perto: confere também um passo para fora
    const float fx = px + dz * lado * 3.f, fz = pz - dx * lado * 3.f; const int o2 = nearestEdge(fx, fz, tt, 40.f);
    if (o2 >= 0) { const Edge &q = edges[std::size_t(o2)]; const Node &C = nodes[q.a], &D = nodes[q.b]; const float u = tt / q.len; livre = std::min(livre, std::hypot(C.x + (D.x - C.x) * u - px, C.z + (D.z - C.z) * u - pz) - q.w * 0.5f); }
    if (livre > melhor + 0.05f) { melhor = livre; ox = px; oz = pz; rumo = std::atan2(-dz * lado, dx * lado); }
    if (livre > 1.2f) break;
  }
  return melhor > 0.6f;
}

int RoadGraph::astar(int from, int to, int *out, int outCap, int maxIt, bool carro) {
  if (from < 0 || to < 0 || nodes.empty()) return 0;
  if (++curStamp == 0) { std::fill(stamp.begin(), stamp.end(), 0); curStamp = 1; }
  heap.clear(); // capacidade já reservada no build: não aloca
  const Node &T = nodes[std::size_t(to)];
  auto h = [&](std::uint32_t i) { return std::hypot(nodes[i].x - T.x, nodes[i].z - T.z); };
  auto less = [](const Aberto &a, const Aberto &b) { return a.f > b.f; }; // heap de mínimo
  stamp[std::size_t(from)] = curStamp; gScore[std::size_t(from)] = 0; cameFrom[std::size_t(from)] = -1;
  heap.push_back({h(std::uint32_t(from)), std::uint32_t(from)});
  for (int it = 0; it < maxIt && !heap.empty(); ++it) {
    std::pop_heap(heap.begin(), heap.end(), less);
    const Aberto topo = heap.back(); heap.pop_back();
    const std::uint32_t cur = topo.no;
    if (topo.f > gScore[cur] + h(cur) + 1e-3f) continue; // entrada velha: já saiu daqui por um caminho melhor
    if (int(cur) == to) {
      int n = 0;
      for (int c = to; c >= 0 && n < outCap; c = cameFrom[std::size_t(c)]) out[n++] = c;
      return n; // do destino para a origem
    }
    const Node &N = nodes[cur];
    for (std::uint32_t k = N.first; k < N.first + N.count; ++k) {
      const Edge &e = edges[adj[k]];
      const std::uint32_t o = e.a == cur ? e.b : e.a;
      const float g = gScore[cur] + (carro && e.unica && e.b == cur ? e.len * CONTRAMAO : e.len);
      if (stamp[o] != curStamp || g < gScore[o]) {
        stamp[o] = curStamp; gScore[o] = g; cameFrom[o] = int(cur);
        if (heap.size() < heap.capacity()) { heap.push_back({g + h(o), o}); std::push_heap(heap.begin(), heap.end(), less); }
      }
    }
  }
  return 0;
}
