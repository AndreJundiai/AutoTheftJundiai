#include "map/Jazigos.hpp"
#include "map/Escombros.hpp"
#include "world/Obra.hpp"
#include <algorithm>
#include <cmath>

void CampoSanto::cova(int i, float &px, float &pz) const {
  const float u = (float(i % COLUNAS) - (COLUNAS - 1) * 0.5f) * LADO, v = ((linhas - 1) * 0.5f - float(i / COLUNAS)) * FUNDO, s = std::sin(yaw), c = std::cos(yaw); px = x + c * u + s * v; pz = z - s * u + c * v;
}

bool Jazigos::montar(const std::vector<Tri::P> &poly, const std::function<bool(float, float)> &livre, const std::function<float(float, float)> &chao, MeshData &M, std::vector<float> &cv, std::vector<std::uint32_t> &ci, CampoSanto &campo) {
  constexpr int MAX_TUMULOS = 520; const std::size_t n = poly.size(); if (n < 3) return false;
  float L = 0, ex = 1, ez = 0; for (std::size_t i = 0; i < n; ++i) { const Tri::P &a = poly[i], &b = poly[(i + 1) % n]; const float d = std::hypot(b.x - a.x, b.z - a.z); if (d > L) { L = d; ex = (b.x - a.x) / d; ez = (b.z - a.z) / d; } } // fileiras ao longo do maior lado
  const float yaw = std::atan2(-ez, ex), s = std::sin(yaw), c = std::cos(yaw); const Vector2 o = Escombros::pontoDentro(poly);
  float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f; for (const Tri::P &p : poly) { const float dx = p.x - o.x, dz = p.z - o.y, u = c * dx - s * dz, v = s * dx + c * dz; u0 = std::min(u0, u); u1 = std::max(u1, u); v0 = std::min(v0, v); v1 = std::max(v1, v); }
  const int i0 = int(std::floor(u0 / CampoSanto::LADO)), i1 = int(std::ceil(u1 / CampoSanto::LADO)), j0 = int(std::floor(v0 / CampoSanto::FUNDO)), j1 = int(std::ceil(v1 / CampoSanto::FUNDO)), W = i1 - i0 + 1, H = j1 - j0 + 1; if (W <= 0 || H <= 0 || W > 400 || H > 400) return false;
  const auto mundo = [&](float u, float v) { return Vector2{o.x + c * u + s * v, o.y - s * u + c * v}; };
  std::vector<std::uint8_t> bom(std::size_t(W) * std::size_t(H)); const auto B = [&](int i, int j) -> std::uint8_t & { return bom[std::size_t(j - j0) * std::size_t(W) + std::size_t(i - i0)]; };
  for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) { bool q = true; for (const float a : {-1.f, 0.f, 1.f}) for (const float b : {-2.f, 0.f, 2.f}) if (q) { const Vector2 p = mundo(float(i) * CampoSanto::LADO + a, float(j) * CampoSanto::FUNDO + b); q = Escombros::dentro(poly, p.x, p.y) && livre(p.x, p.y); } B(i, j) = q; }
  bool achou = false; int ai = 0, aj = 0, linhas = 0; // a quadra: a maior que couber, o mais perto do meio
  for (int k = CampoSanto::LINHAS; k >= 2 && !achou; --k) { float melhor = 1e9f; for (int j = j0; j + k - 1 <= j1; ++j) for (int i = i0; i + CampoSanto::COLUNAS - 1 <= i1; ++i) { const float d = std::hypot((float(i) + 3.5f) * CampoSanto::LADO, (float(j) + float(k - 1) * 0.5f) * CampoSanto::FUNDO); if (d >= melhor) continue; bool q = true; for (int b = 0; b < k && q; ++b) for (int a = 0; a < CampoSanto::COLUNAS && q; ++a) q = B(i + a, j + b); if (q) { melhor = d; achou = true; ai = i; aj = j; linhas = k; } } }
  if (achou) { const Vector2 p = mundo((float(ai) + (CampoSanto::COLUNAS - 1) * 0.5f) * CampoSanto::LADO, (float(aj) + float(linhas - 1) * 0.5f) * CampoSanto::FUNDO); campo.x = p.x; campo.z = p.y; campo.yaw = yaw; campo.linhas = linhas; }
  int cabem = 0; for (const std::uint8_t b : bom) cabem += b; const float chance = std::min(0.82f, float(MAX_TUMULOS) / std::max(1.f, float(cabem) * 0.8f)); int postos = 0;
  static const Color PEDRA[5] = {{176, 174, 168, 255}, {146, 146, 148, 255}, {206, 202, 194, 255}, {112, 110, 114, 255}, {160, 140, 124, 255}}; M.mat = Mat::PEDRA; M.param = 0;
  for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) {
    if (!B(i, j) || postos >= MAX_TUMULOS || ((i % 9) + 9) % 9 == 0) continue; if (achou && i >= ai - 2 && i <= ai + CampoSanto::COLUNAS + 1 && j >= aj - 1 && j <= aj + linhas) continue; // a cada oito, uma rua de passagem; em volta da quadra, livre
    const std::uint32_t h = hashU(std::uint32_t(i) * 73856093u ^ std::uint32_t(j) * 19349663u); if (float(h & 1023) / 1024.f > chance) continue;
    const Vector2 p = mundo(float(i) * CampoSanto::LADO, float(j) * CampoSanto::FUNDO); const Moldura f{p.x, p.y, c, -s, s, c}; Obra q{M, cv, ci, f, chao(p.x, p.y)}; const Color k = PEDRA[(h >> 10) % 5]; const int tipo = int((h >> 14) % 4); ++postos;
    if (tipo == 0) { q.caixa(0, 0, 0.55f, 1.05f, -0.4f, 0.62f, k, true); q.caixa(0, 0, 0.62f, 1.12f, 0.62f, 0.7f, escurecer(k, 0.8f), true); q.caixa(0, -0.95f, 0.45f, 0.08f, 0.7f, 1.15f, k); } // jazigo alto com placa
    else { q.caixa(0, 0.1f, 0.5f, 1.f, -0.4f, 0.16f, escurecer(k, 0.9f), true);
      if (tipo == 1) { q.caixa(0, -0.95f, 0.07f, 0.06f, 0.1f, 1.25f, k, true); q.caixa(0, -0.95f, 0.3f, 0.06f, 0.82f, 0.96f, k); } else q.caixa(0, -0.95f, tipo == 2 ? 0.42f : 0.34f, 0.08f, 0.1f, tipo == 2 ? 0.95f : 1.15f, k, true); }
  }
  M.mat = Mat::LISO; return achou;
}
