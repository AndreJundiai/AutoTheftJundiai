// atj --teste-pedreira: o volume de rocha da pedreira, sem janela nem mapa. Confere, em três sementes, que a malha fecha e olha para fora, que a
// rampa dá passagem, que o buraco abre só os pedaços tocados, que a rocha sem apoio cai e que a semente muda (e repete) o desenho.
#include "physics/Physics.hpp"
#include "world/Rocha.hpp"
#include "raymath.h"
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/SubShapeID.h>
#include <bit>
#include <chrono>
#include <cstdio>
#include <map>

namespace {
int falhas = 0;
void confere(bool certo, const char *o) { std::printf("%s %s\n", certo ? "  ok  " : "FALHOU", o); falhas += !certo; }
}
int testePedreira() {
  Physics fis; Cava c; c.ok = true; c.x = 1200; c.z = -800; c.piso = 20; const auto rel = [](float x, float z) { return 29.f + 0.05f * (x - 1200.f) + 1.5f * std::sin(z * 0.05f); };
  std::vector<float> a(std::size_t(Rocha::NX) * Rocha::NZ), b = a; std::vector<float> primeira;
  for (const std::uint32_t s : {1u, 7u, 1234u}) {
    Rocha r; auto t0 = std::chrono::steady_clock::now(); r.gerar(c, s, rel); const auto ms = [&] { const float m = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count(); t0 = std::chrono::steady_clock::now(); return double(m); }; const double tg = ms();
    std::size_t v = 0, tri = 0, maxV = 0, maxI = 0; int viradas = 0; std::map<std::pair<std::array<int, 3>, std::array<int, 3>>, int> arestas; Rocha::Malha m;
    for (int k = 0; k < Rocha::PEDACOS; ++k) {
      r.malhar(k, m); v += m.v.size(); tri += m.i.size() / 3; maxV = std::max(maxV, m.v.size()); maxI = std::max(maxI, m.i.size()); if (!m.i.empty() && !m.forma) { confere(false, "forma da colisao"); }
      for (std::size_t i = 0; i + 2 < m.i.size(); i += 3) {
        Vector3 p[3]; std::array<int, 3> q[3]; for (int e = 0; e < 3; ++e) { const auto &w = m.v[m.i[i + std::size_t(e)]]; p[e] = {w.x, w.y, w.z}; q[e] = {int(std::lround(w.x * 200)), int(std::lround(w.y * 200)), int(std::lround(w.z * 200))}; }
        for (int e = 0; e < 3; ++e) { auto x = q[e], y = q[(e + 1) % 3]; if (x == y) continue; const int sinal = x < y ? 1 : -1; if (y < x) std::swap(x, y); arestas[{x, y}] += sinal; }
        const Vector3 n = Vector3CrossProduct(Vector3Subtract(p[1], p[0]), Vector3Subtract(p[2], p[0])); if (Vector3Length(n) < 0.05f) continue;
        const Vector3 g = Vector3Scale(Vector3Add(p[0], Vector3Add(p[1], p[2])), 1.f / 3.f), u = Vector3Scale(Vector3Normalize(n), 0.35f); viradas += r.densidade(Vector3Add(g, u)) > r.densidade(Vector3Subtract(g, u));
      }
    }
    const double tm = ms(); int abertas = 0; for (const auto &[ar, n] : arestas) if (n) { const float x = float(ar.first[0]) / 200.f, z = float(ar.first[2]) / 200.f; abertas += c.dentro(x, z) > 4.f; }
    r.malhar(Rocha::SOLTAS, m); std::printf("semente %u: gerar %.1f ms, malha toda %.1f ms, %zu vertices, %zu triangulos (maior pedaco %zu / %zu indices), pedras %zu vertices\n", s, tg, tm, v, tri, maxV, maxI, m.v.size());
    confere(maxV < Rocha::MAX_V && maxI < Rocha::MAX_I, "cada pedaco cabe no buffer"); confere(viradas * 200 < int(tri), "triangulos olham para fora"); confere(abertas == 0, "malha sem fresta no miolo"); if (viradas || abertas) std::printf("       viradas %d, arestas abertas %d\n", viradas, abertas);
    confere(m.v.size() > 300 && m.v.size() % 42 == 0 && m.i.size() == m.v.size() / 42 * 240, "pedras espalhadas inteiras");
    r.topos(a.data()); if (s == 1u) primeira = a; Rocha r2; r2.gerar(c, s, rel); r2.topos(b.data()); confere(a == b, "a mesma semente repete o desenho"); if (s != 1u) confere(a != primeira, "outra semente muda o desenho");
    // rampa: algum caminho reto da entrada ao piso sem degrau de mais de 0,8 m por quadradinho
    bool desce = false; for (int k = 8; k < Rocha::CZ - 8; ++k) { bool vai = true; for (int i = Rocha::CX - 4; i > Rocha::CX / 2 - 6 && vai; --i) vai = std::fabs(a[std::size_t(k * Rocha::NX + i)] - a[std::size_t(k * Rocha::NX + i - 1)]) < 0.8f; desce |= vai && a[std::size_t(k * Rocha::NX + Rocha::CX / 2 - 6)] < c.piso + 1.5f; } confere(desce, "a rampa liga a entrada ao piso");
    // túnel de 9 m no fundo, com golpes seguidos
    const float zt = c.z; float xt = c.x; while (r.densidade({xt, c.piso + 1.2f, zt}) < 0 && xt > c.x - 40) xt -= 0.25f; ms(); std::uint32_t sujos = 0; for (int k = 0; k < 9; ++k) sujos |= r.cavar({xt - float(k), c.piso + 1.2f, zt}, 1.55f); const double tc = ms();
    bool passa = true; for (float d = 0; d < 8.f; d += 0.5f) passa &= r.densidade({xt - d, c.piso + 0.6f, zt}) < 0 && r.densidade({xt - d, c.piso + 1.9f, zt}) < 0; confere(passa, "o tunel da passagem a uma pessoa em pe"); int teto = 0; for (float d = 3.f; d < 8.f; d += 0.5f) for (float y = 3.f; y < 4.6f; y += 0.4f) if (r.densidade({xt - d, c.piso + y, zt}) > 0) { ++teto; break; } std::printf("       teto em %d de 10\n", teto); confere(teto >= 6, "e continua com teto"); // a bancada de cima é torta: pode abrir uma claraboia
    confere(sujos && std::popcount(sujos) <= 8, "o tunel so refaz os pedacos tocados"); std::printf("       tunel: %d pedacos, %.2f ms\n", std::popcount(sujos), tc);
    // rocha sem apoio: uma bola inteira solta no ar vira queda
    Vector3 q; int n; r.desabar(q, n); const int antes = n; const Vector3 alvo{c.x - 30.f, c.piso + 4.f, c.z}; for (float y = -3; y < 18.f; y += 1.f) for (int g = 0; g < 24; ++g) r.cavar({alvo.x + 4.6f * std::cos(float(g) * 0.2618f), c.piso + 6.f + y, alvo.z + 4.6f * std::sin(float(g) * 0.2618f)}, 1.6f); for (int g = -3; g <= 3; ++g) for (int h = -3; h <= 3; ++h) r.cavar({alvo.x + float(g) * 1.3f, c.piso + 3.f, alvo.z + float(h) * 1.3f}, 1.6f);
    ms(); const std::uint32_t caiu = r.desabar(q, n); std::printf("       desabar: %d pontos (antes %d), %.2f ms\n", n, antes, ms()); confere(caiu && n > 5, "coluna cortada em baixo cai"); confere(r.desabar(q, n) == 0, "e nao sobra nada no ar");
    confere(!r.cavar({c.x + 47.f, c.piso + 9.f, c.z}, 3.f), "a beira do terreno nao quebra"); r.cavar({c.x, c.piso - 4.f, c.z}, 6.f); confere(r.densidade({c.x, c.piso - 3.6f, c.z}) > 0, "o fundo nao fura");
  }
  std::printf("%s\n", falhas ? "FALHOU" : "pedreira: tudo certo"); return falhas ? 1 : 0;
}
