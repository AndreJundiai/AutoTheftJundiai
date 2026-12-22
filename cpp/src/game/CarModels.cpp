#include "game/CarModels.hpp"
#include "render/MeshData.hpp"
#include <cmath>

namespace {
//                       nome         halfW halfL  bottom belt  roof   cabRB  cabRT  cabFT  cabFB  roofK  wR    wX    wZ    massa
const CarSpec SPECS[] = {{"sedã",      0.90f, 2.25f, -0.30f, 0.30f, 0.86f, -1.15f, -0.75f, 0.45f, 1.00f, 0.80f, 0.33f, 0.80f, 1.40f, 1300},
                         {"hatch",     0.85f, 1.95f, -0.30f, 0.30f, 0.90f, -1.80f, -1.55f, 0.35f, 0.95f, 0.82f, 0.31f, 0.76f, 1.25f, 1100},
                         {"picape",    0.95f, 2.55f, -0.25f, 0.40f, 1.00f, -0.25f, -0.20f, 0.70f, 1.20f, 0.84f, 0.38f, 0.85f, 1.65f, 1800},
                         {"táxi",      0.90f, 2.25f, -0.30f, 0.30f, 0.86f, -1.15f, -0.75f, 0.45f, 1.00f, 0.80f, 0.33f, 0.80f, 1.40f, 1300},
                         {"esportivo", 0.95f, 2.20f, -0.30f, 0.18f, 0.62f, -1.10f, -0.45f, 0.25f, 0.95f, 0.72f, 0.34f, 0.84f, 1.35f, 1250},
                         // SUV: alto, cabine longa até a traseira reta; furgão (entregas): teto alto, quase só cabine, capô curto
                         {"SUV",       0.98f, 2.35f, -0.23f, 0.45f, 1.10f, -2.10f, -2.00f, 0.55f, 1.15f, 0.90f, 0.40f, 0.88f, 1.50f, 1900},
                         {"furgão",    0.98f, 2.55f, -0.27f, 0.40f, 1.35f, -2.50f, -2.45f, 1.25f, 1.75f, 0.95f, 0.36f, 0.88f, 1.70f, 2100}};
static_assert(sizeof(SPECS) / sizeof(SPECS[0]) == N_TIPOS_CARRO, "um CarSpec por CarType");
constexpr Color VIDRO{36, 46, 58, 255}, PRETO{28, 28, 30, 255}, CROMADO{170, 174, 180, 255}, FAROL{255, 246, 214, 255}, LANTERNA{200, 20, 24, 255}, AMARELO_TAXI{245, 200, 20, 255};

Color mul(Color c, float k) { auto f = [&](unsigned char v) { const float x = v * k; return (unsigned char)(x > 255 ? 255 : x); }; return {f(c.r), f(c.g), f(c.b), 255}; }
Vector3 lerp3(Vector3 a, Vector3 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }

// caixa orientada aos eixos (retrovisor, placa do táxi, para-choque)
void box(MeshData &m, Vector3 c, Vector3 h, Color col) {
  const float x0 = c.x - h.x, x1 = c.x + h.x, y0 = c.y - h.y, y1 = c.y + h.y, z0 = c.z - h.z, z1 = c.z + h.z;
  m.quad({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, col); // frente
  m.quad({x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, col); // trás
  m.quad({x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, col); // direita
  m.quad({x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, col); // esquerda
  m.quad({x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, col); // cima
}

// contorno octogonal (cantos chanfrados) na altura y, recuado `in` metros
void outline(const CarSpec &s, float y, float in, Vector3 out[8]) {
  const float w = s.halfW - in, l = s.halfL - in, c = 0.22f;
  const Vector3 p[8] = {{-w + c, y, -l}, {w - c, y, -l}, {w, y, -l + c}, {w, y, l - c}, {w - c, y, l}, {-w + c, y, l}, {-w, y, l - c}, {-w, y, -l + c}};
  for (int i = 0; i < 8; ++i) out[i] = p[i];
}

// faixa entre dois contornos (lados da carroceria); o contorno é anti-horário visto de cima → normais para fora
void band(MeshData &m, const Vector3 lo[8], const Vector3 hi[8], Color col) {
  for (int i = 0; i < 8; ++i) { const int j = (i + 1) % 8; m.quad(lo[j], lo[i], hi[i], hi[j], col); }
}
}

const CarSpec &carSpec(CarType t) { return SPECS[int(t)]; }

Mesh makeCarBodyMesh(CarType t, Color body) {
  const CarSpec &s = carSpec(t);
  MeshData m;
  // cada peça com o seu material no shader do mundo: verniz, vidro, faróis que acendem
  auto mat = [&](const Color &c, bool pintura) { m.mat = c.r == VIDRO.r && c.g == VIDRO.g && c.b == VIDRO.b ? Mat::VIDRO_CARRO : pintura ? Mat::LATARIA : Mat::LISO; };
  m.mat = Mat::LATARIA;
  const float mid = s.bottom + 0.16f;
  Vector3 b0[8], b1[8], b2[8];
  outline(s, s.bottom, 0.06f, b0); outline(s, mid, 0.f, b1); outline(s, s.belt, 0.07f, b2);
  band(m, b0, b1, mul(body, 0.78f)); // saia (mais escura)
  band(m, b1, b2, body);              // lateral
  // fundo (preto) e tampa (capô/porta-malas) na cor do carro
  for (int i = 1; i < 7; ++i) { m.mat = Mat::LISO; m.tri(b0[0], b0[i], b0[i + 1], PRETO); }
  m.mat = Mat::LATARIA;
  const Vector3 C{0, (s.bottom + s.belt) * 0.5f, 0};
  auto Q = [&](Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col, bool light = true) {
    if (!light) m.mat = col.b > 100 ? Mat::FAROL : Mat::LANTERNA; else mat(col, !(col.r == PRETO.r && col.g == PRETO.g && col.b == PRETO.b));
    m.quadOut(a, b, c, d, col, C, light); m.mat = Mat::LATARIA;
  };
  const bool picape = t == CarType::PICAPE;
  if (!picape) for (int i = 1; i < 7; ++i) m.tri(b2[0], b2[i + 1], b2[i], body);
  else {
    // picape: tampa só da cabine para a frente; atrás, caçamba aberta (piso + paredes internas)
    const float zc = s.cabRearBot - 0.04f, w = s.halfW - 0.07f, l = s.halfL - 0.07f, fl = s.belt - 0.42f, wi = w - 0.09f, li = l - 0.09f;
    Q({-w, s.belt, zc}, {w, s.belt, zc}, {w, s.belt, l - 0.22f}, {-w, s.belt, l - 0.22f}, body);
    Q({-w + 0.22f, s.belt, l - 0.22f}, {w - 0.22f, s.belt, l - 0.22f}, {w - 0.15f, s.belt, l}, {-w + 0.15f, s.belt, l}, body);
    m.quadOut({-wi, fl, -li}, {wi, fl, -li}, {wi, fl, zc - 0.09f}, {-wi, fl, zc - 0.09f}, mul(body, 0.45f), {0, fl - 1, 0}); // piso (para cima)
    const Color in = mul(body, 0.62f);
    m.quad2({-wi, fl, -li}, {-wi, s.belt, -li}, {wi, s.belt, -li}, {wi, fl, -li}, in);                 // tampa traseira (por dentro)
    m.quad2({wi, fl, zc - 0.09f}, {wi, s.belt, zc - 0.09f}, {-wi, s.belt, zc - 0.09f}, {-wi, fl, zc - 0.09f}, in); // frente da caçamba
    m.quad2({-wi, fl, zc - 0.09f}, {-wi, s.belt, zc - 0.09f}, {-wi, s.belt, -li}, {-wi, fl, -li}, in);  // lado esquerdo
    m.quad2({wi, fl, -li}, {wi, s.belt, -li}, {wi, s.belt, zc - 0.09f}, {wi, fl, zc - 0.09f}, in);      // lado direito
    m.quadOut({-w, s.belt, -l}, {w, s.belt, -l}, {wi, s.belt, -li}, {-wi, s.belt, -li}, body, {0, s.belt - 1, 0});            // bordas
    m.quadOut({w, s.belt, -l}, {w, s.belt, zc}, {wi, s.belt, zc - 0.09f}, {wi, s.belt, -li}, body, {0, s.belt - 1, 0});
    m.quadOut({-w, s.belt, zc}, {-w, s.belt, -l}, {-wi, s.belt, -li}, {-wi, s.belt, zc - 0.09f}, body, {0, s.belt - 1, 0});
  }
  // cabine (tronco): base na cintura, teto mais estreito; para-brisa e vidro traseiro inclinados
  const float bw = s.halfW * 0.93f, rw = s.halfW * s.roofK;
  const Vector3 RB0{-bw, s.belt, s.cabRearBot}, RB1{bw, s.belt, s.cabRearBot}, FB1{bw, s.belt, s.cabFrontBot}, FB0{-bw, s.belt, s.cabFrontBot};
  const Vector3 RT0{-rw, s.roof, s.cabRearTop}, RT1{rw, s.roof, s.cabRearTop}, FT1{rw, s.roof, s.cabFrontTop}, FT0{-rw, s.roof, s.cabFrontTop};
  Q(FB0, FB1, FT1, FT0, VIDRO); // para-brisa
  Q(RB1, RB0, RT0, RT1, VIDRO); // vidro traseiro
  Q(RT0, FT0, FT1, RT1, body);  // teto
  // laterais: vidro + colunas (A, B, C) e moldura inferior na cor do carro, um pouco para fora do vidro
  auto side = [&](Vector3 r0, Vector3 f0, Vector3 ft, Vector3 rt, float out) { // Q orienta para fora
    Q(r0, f0, ft, rt, VIDRO);
    auto P = [&](float u, float v) { Vector3 a = lerp3(r0, f0, u), b = lerp3(rt, ft, u), p = lerp3(a, b, v); p.x += out; return p; };
    auto strip = [&](float u0, float u1, float v0, float v1) { Q(P(u0, v0), P(u1, v0), P(u1, v1), P(u0, v1), body); };
    strip(0.f, 0.07f, 0, 1); strip(0.47f, 0.53f, 0, 1); strip(0.93f, 1.f, 0, 1); strip(0.f, 1.f, 0.f, 0.1f);
  };
  side(RB1, FB1, FT1, RT1, 0.006f);                 // direita (x+)
  side(FB0, RB0, RT0, FT0, -0.006f);                // esquerda (x−), ordem invertida = normal para fora
  // frente: grade, faróis e para-choque · trás: lanternas e para-choque
  const float zf = s.halfL + 0.008f, zr = -s.halfL - 0.008f, yb = s.bottom + 0.04f, yt = s.belt - 0.06f;
  Q({-0.42f, yb + 0.16f, zf}, {0.42f, yb + 0.16f, zf}, {0.42f, yt - 0.04f, zf}, {-0.42f, yt - 0.04f, zf}, PRETO); // grade
  for (float sx : {-1.f, 1.f}) {
    const float x0 = sx * (s.halfW - 0.30f), x1 = sx * (s.halfW - 0.08f);
    const float a = std::fmin(x0, x1), b = std::fmax(x0, x1);
    Q({a, yt - 0.14f, zf}, {b, yt - 0.14f, zf}, {b, yt, zf}, {a, yt, zf}, FAROL, false);   // farol (aceso, sem sombra)
    Q({b, yt - 0.14f, zr}, {a, yt - 0.14f, zr}, {a, yt, zr}, {b, yt, zr}, LANTERNA, false);   // lanterna
    box(m, {sx * (s.halfW + 0.07f), s.belt + 0.13f, s.cabFrontBot - 0.12f}, {0.07f, 0.05f, 0.04f}, body); // retrovisor
  }
  m.mat = Mat::LISO;
  box(m, {0, s.bottom + 0.10f, s.halfL - 0.02f}, {s.halfW - 0.12f, 0.07f, 0.06f}, PRETO);  // para-choque dianteiro
  box(m, {0, s.bottom + 0.10f, -s.halfL + 0.02f}, {s.halfW - 0.12f, 0.07f, 0.06f}, PRETO); // traseiro
  if (t == CarType::TAXI) { m.mat = Mat::POSTE_LUZ; box(m, {0, s.roof + 0.09f, (s.cabRearTop + s.cabFrontTop) * 0.5f}, {0.34f, 0.09f, 0.13f}, AMARELO_TAXI); m.mat = Mat::LISO; } // placa TÁXI
  if (t == CarType::ESPORTIVO) box(m, {0, s.belt + 0.12f, -s.halfL + 0.16f}, {s.halfW - 0.10f, 0.025f, 0.12f}, PRETO); // aerofólio
  return m.upload();
}

Mesh makeWheelMesh(float r, float w) {
  MeshData m;
  constexpr int N = 20;
  const float h = w * 0.5f, rim = r * 0.62f, hub = r * 0.18f;
  auto P = [&](float rad, float a, float y) { return Vector3{rad * std::cos(a), y, rad * std::sin(a)}; };
  const Color tire{34, 34, 36, 255}, rimC{196, 198, 204, 255}, hole{70, 72, 78, 255};
  for (int i = 0; i < N; ++i) {
    const float a0 = 2 * PI * i / N, a1 = 2 * PI * (i + 1) / N;
    // banda de rodagem (cor fixa: a roda gira, a luz não pode girar junto)
    m.quad(P(r, a1, -h), P(r, a0, -h), P(r, a0, h), P(r, a1, h), tire, false);
    for (float y : {-h, h}) {
      const bool top = y > 0;
      // parede do pneu (anel externo) e aro com 5 raios (furos escuros entre os raios mostram o giro)
      const Color face = (i / 2) % 2 ? hole : rimC;
      auto T = [&](Vector3 a, Vector3 b, Vector3 c, Color col) { if (top) m.tri(a, c, b, col, false); else m.tri(a, b, c, col, false); };
      T(P(rim, a0, y), P(r, a0, y), P(r, a1, y), tire); T(P(rim, a0, y), P(r, a1, y), P(rim, a1, y), tire);
      T(P(hub, a0, y), P(rim, a0, y), P(rim, a1, y), face); T(P(hub, a0, y), P(rim, a1, y), P(hub, a1, y), face);
      T({0, y, 0}, P(hub, a0, y), P(hub, a1, y), CROMADO);
    }
  }
  return m.upload();
}
