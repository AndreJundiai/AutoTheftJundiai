#include "game/Lazer.hpp"
#include "audio/Som.hpp"
#include "map/Streamer.hpp"
#include "render/Multidao.hpp"
#include "world/Obra.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>

const Lazer::Especie Lazer::ESPECIE[ESPECIES] = {{"Lambari", 0.05f, 0.2f, {190, 196, 170, 255}}, {"Tilápia", 0.4f, 2.4f, {128, 132, 138, 255}}, {"Traíra", 0.6f, 2.8f, {112, 98, 70, 255}}, {"Pacu", 1.0f, 6.0f, {96, 104, 96, 255}}, {"Carpa", 1.5f, 9.0f, {204, 128, 56, 255}}};
namespace { constexpr Color B{246, 246, 244, 255}, R{214, 218, 222, 255}; constexpr float LARGO = 3.7f, ATRAS = 1.7f, FRENTE = 11.f, VOO = 0.55f, PISO = 0.06f; constexpr int VOLTAS = 14, RUMOS = 4; }

bool Lazer::carregar(const std::string &arq) {
  std::ifstream a(arq); if (!a) return false; const auto j = nlohmann::json::parse(a, nullptr, false); if (!j.is_object() || !j.contains("lazer") || !j["lazer"].is_object()) return false; const auto &q = j["lazer"];
  const auto num = [&](const char *k, float v) { return q.contains(k) && q[k].is_number() ? std::max(0.f, q[k].get<float>()) : v; }; reaisKg = num("pescaPorKg", reaisKg); peixesDia = int(num("peixesPorDia", float(peixesDia))); premio = num("premioPenaltis", premio); return true;
}
void Lazer::criar(const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo; std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1};
  const auto faz = [&](auto &&g) { MeshData q; q.param = -1; q.mat = Mat::LISO; Obra o{q, cv, ci, f, 0}; g(o); q.indexar(); return q.upload(); };
  trave = faz([](Obra &o) { // boca do gol virada para +v, meio da linha na origem
    constexpr float M = MEIO_GOL, A = ALTO_GOL, F = -1.1f; for (const float s : {-1.f, 1.f}) { o.caixa(s * (M + 0.05f), 0, 0.05f, 0.05f, 0, A + 0.1f, B); o.caixa(s * (M + 0.05f), F, 0.025f, 0.025f, 0, 1.0f, R); o.caixa(s * (M + 0.05f), F * 0.5f, 0.02f, -F * 0.5f, 0.02f, 0.06f, R); }
    o.caixa(0, 0, M + 0.1f, 0.05f, A, A + 0.1f, B); o.caixa(0, F, M + 0.05f, 0.02f, 0.02f, 0.06f, R);
    for (int k = 0; k <= 10; ++k) { const float u = -M + 2.f * M * float(k) / 10.f; for (int i = 0; i < 8; ++i) { const float a = float(i) / 8.f, b = float(i + 1) / 8.f; o.caixa(u, F * (1.f - a * 0.5f - 0.0625f), 0.013f, 0.04f, A * a, A * b, R); } }
    for (int i = 1; i <= 5; ++i) { const float a = float(i) / 5.f; o.caixa(0, F * (1.f - a * 0.5f), M, 0.013f, A * a - 0.013f, A * a + 0.013f, R); }
    for (const float s : {-1.f, 1.f}) for (int i = 1; i <= 4; ++i) { const float a = float(i) / 5.f, v = F * (1.f - a * 0.5f); o.caixa(s * M, v * 0.5f, 0.013f, -v * 0.5f, A * a - 0.013f, A * a + 0.013f, R); } });
  bola = faz([](Obra &o) { o.esfera(0, 0, 0, R_BOLA, B, 14); for (int k = 0; k < 6; ++k) { const float a = 1.0472f * float(k), y = k % 2 ? 0.045f : -0.045f, r = std::sqrt(R_BOLA * R_BOLA - y * y) - 0.012f; o.esfera(r * std::cos(a), r * std::sin(a), y, 0.028f, Color{30, 32, 38, 255}, 6); } for (const float y : {-0.092f, 0.092f}) o.esfera(0, 0, y, 0.03f, Color{30, 32, 38, 255}, 6); });
  boia = faz([](Obra &o) { const Obra::Anel a[5] = {{0.004f, -0.07f, B}, {0.05f, -0.01f, B}, {0.05f, 0.f, Color{220, 40, 36, 255}}, {0.03f, 0.05f, Color{220, 40, 36, 255}}, {0.004f, 0.14f, Color{220, 40, 36, 255}}}; o.torno(0, 0, a, 5, 9); });
  for (int e = 0; e < ESPECIES; ++e) peixe[e] = faz([e](Obra &o) { const Color c = ESPECIE[e].cor; const float g = e == 2 ? 0.11f : e == 3 ? 0.21f : 0.16f; // comprimento 1, pendurado pela boca (cabeça em cima, na origem)
      const Obra::Anel a[7] = {{0.03f, -0.86f, c}, {g * 0.45f, -0.7f, c}, {g * 0.9f, -0.5f, c}, {g, -0.34f, c}, {g * 0.85f, -0.17f, c}, {g * 0.45f, -0.05f, c}, {0.02f, 0, c}}; o.torno(0, 0, a, 7, 9); const Color n = escurecer(c, 0.72f);
      for (int k = 0; k < 4; ++k) { const float w = 0.05f + 0.035f * float(k); o.caixa(0, 0, 0.012f, w, -0.86f - 0.045f * float(k + 1), -0.86f - 0.045f * float(k), n); } o.caixa(0, g + 0.02f, 0.012f, 0.05f, -0.58f, -0.3f, n); for (const float s : {-1.f, 1.f}) o.esfera(s * g * 0.55f, g * 0.3f, -0.1f, 0.022f, Color{20, 20, 22, 255}, 6); });
}
void Lazer::descarregar() { for (Mesh *m : {&trave, &bola, &boia, &peixe[0], &peixe[1], &peixe[2], &peixe[3], &peixe[4]}) { if (m->vertexCount) UnloadMesh(*m); *m = Mesh{}; } }

// ---------------------------------------------------------------- lugar do gol: o primeiro retângulo livre do gramado, da praça para fora
bool Lazer::cabe(const Streamer &m, const ParqueInfo &p, float x, float z, float dx, float dz, float largo, float atras, float frente) {
  const float ex = dz, ez = -dx, meio = (frente - atras) * 0.5f; if (std::hypot(x + dx * meio - p.pracaX, z + dz * meio - p.pracaZ) < 16.f) return false; const float h0 = m.height(x, z);
  for (int i = 0; i <= 6; ++i) for (int k = -2; k <= 2; ++k) { const float v = -atras + (frente + atras) * float(i) / 6.f, u = largo * float(k) * 0.5f, a = x + dx * v + ex * u, b = z + dz * v + ez * u; if (!p.dentro(a, b) || m.naAgua(a, b) || std::fabs(m.height(a, b) - h0) > 0.75f) return false; }
  const auto corta = [&](float ax, float az, float bx2, float bz2, float folga) { // segmento contra o retângulo do jogo (recorte de Liang e Barsky)
    const float au = (ax - x) * ex + (az - z) * ez, av = (ax - x) * dx + (az - z) * dz, du = (bx2 - ax) * ex + (bz2 - az) * ez, dv = (bx2 - ax) * dx + (bz2 - az) * dz; float a = 0, b = 1; const float q[4][2] = {{-du, au + largo + folga}, {du, largo + folga - au}, {-dv, av + atras + folga}, {dv, frente + folga - av}};
    for (const auto &w : q) { if (std::fabs(w[0]) < 1e-6f) { if (w[1] < 0) return false; } else if (w[0] < 0) a = std::max(a, w[1] / w[0]); else b = std::min(b, w[1] / w[0]); } return a <= b; };
  bool livre = true; for (int i = 0; livre && i < p.nPista; ++i) { const Vector2 a = p.pista[i], b = p.pista[(i + 1) % p.nPista]; livre = !corta(a.x, a.y, b.x, b.y, 1.6f); } if (!livre) return false;
  m.forEachBarreira([&](const Vector4 &b) { if (livre && corta(b.x, b.y, b.z, b.w, 0.4f)) livre = false; }); if (!livre) return false; m.forEachTronco([&](const Vector3 &q) { if (livre && corta(q.x, q.z, q.x, q.z, q.y + 0.6f)) livre = false; });
  if (livre) m.forEachRua([&](const RoadPiece &r) { if (livre && corta(r.ax, r.az, r.bx, r.bz, r.w * 0.5f + 1.f)) livre = false; }); return livre;
}
void Lazer::procurar(const Streamer &m, Vector3 p) {
  const ParqueInfo *q = nullptr; float bd = 160.f; m.forEachParque([&](const ParqueInfo &i) { const float d = std::hypot(i.cx - p.x, i.cz - p.z) - i.raio; if (d < bd) { bd = d; q = &i; } });
  if (!q) { if (temGol && std::hypot(golX - p.x, golZ - p.z) > 500.f) { temGol = false; parqueX = 1e9f; } return; } if (std::fabs(q->cx - parqueX) + std::fabs(q->cz - parqueZ) > 0.5f) { parqueX = q->cx; parqueZ = q->cz; busca = 0; temGol = false; } if (temGol || busca < 0 || m.pending() > 0) return;
  for (int n = 0; n < 3; ++n) { // anéis de 7 em 7 m em volta da praça, 16 posições por anel, 4 rumos por posição
    const int anel = busca / (16 * RUMOS) + 2, k = busca / RUMOS % 16, r = busca % RUMOS; ++busca; if (anel >= VOLTAS + 2) { busca = -1; return; } const float a = 0.3926991f * float(k), x = q->pracaX + std::cos(a) * 7.f * float(anel), z = q->pracaZ + std::sin(a) * 7.f * float(anel), b = 1.5707963f * float(r) + 0.4f;
    if (cabe(m, *q, x, z, std::sin(b), std::cos(b), LARGO, ATRAS, FRENTE)) { golX = x; golZ = z; gdx = std::sin(b); gdz = std::cos(b); temGol = true; return; } }
}

// ---------------------------------------------------------------- jogo
void Lazer::porNaMarca(Vivo &v, const Streamer &m) const { const float x = golX + gdx * (MARCA + 1.0f) - gdz * 0.45f, z = golZ + gdz * (MARCA + 1.0f) + gdx * 0.45f; v.player.teleport(JPH::RVec3(x, m.height(x, z) + 0.1f, z)); v.player.speed = 0; v.player.heading = rumo(); v.camYaw = rumo() + PI; }
bool Lazer::aperta(Vivo &v, const Streamer &m) {
  if (jogo == NENHUM) { if (!dica()) return false; saindo = tRecado = 0; recado[0] = 0; rng ^= unsigned(v.relogio() * 3600.f) * 2654435761u;
    if (temGol && pertoGol) { jogo = FUTEBOL; placar.fill(0); cobranca = gols = 0; goleiro = vai = 0; recorde = false; ir(LADO); porNaMarca(v, m); diz("Cinco pênaltis. Faça três para ganhar", 3.f); }
    else { jogo = PESCA; ir(LANCA); v.player.heading = rumoAgua; v.player.speed = 0; v.camYaw = rumoAgua + PI; } return true; }
  if (jogo == PESCA) {
    if (fase == LANCA && t > 0.3f) { if (diaPesca != v.dia) { diaPesca = v.dia; pagos = 0; } dist = agua; dura = 2.5f + 6.f * acaso(); ir(ESPERA); Som::golpe(0.1f); }
    else if (fase == ESPERA && t > 1.f) { diz("Cedo demais! Espere a boia afundar"); ir(LANCA); }
    else if (fase == FISGA) { tensao = 0.4f; frouxa = 0; onda = 6.f * acaso(); ir(BRIGA); }
    else if (fase == PEIXE && t > 0.8f) ir(LANCA); }
  else if (fase == LADO && t > 0.35f) { mira = std::sin(t * 2.1f) * 1.14f; ir(ALTURA); }
  else if (fase == ALTURA && t > 0.2f) { alto = 0.08f + 1.05f * std::fabs(std::sin(t * 1.9f)); bx = mira * MEIO_GOL; by = alto * ALTO_GOL; const bool le = acaso() < 0.34f + 0.08f * float(cobranca); vai = std::clamp(le ? bx : (acaso() - 0.5f) * 4.4f, -1.65f, 1.65f); chuta = true; ir(VOA); }
  else if (fase == FIM && t > 0.8f) parar(v);
  return true;
}
void Lazer::parar(Vivo &v) { if (jogo == NENHUM) return; jogo = NENHUM; fase = LANCA; t = 0; tAgua = 0; v.player.clipeForcado = -1; }
bool Lazer::defende(float x, float y, float g) { const float d = std::fabs(x - g); return d < 0.62f && y < (d < 0.35f ? 2.05f : 1.75f); }

void Lazer::update(float dt, const FrameInput &in, Vivo &v, const Streamer &mapa, bool livre, float chuva) {
  const Vector3 p = v.player.position(); tRecado = std::max(0.f, tRecado - dt); chuta = false; if (!livre) { parar(v); temAgua = pertoGol = false; return; }
  procurar(mapa, p); pertoGol = temGol && std::hypot(golX + gdx * MARCA - p.x, golZ + gdz * MARCA - p.z) < 3.2f;
  if (jogo == NENHUM) { if ((tAgua -= dt) > 0) return; tAgua = 0.25f; temAgua = false; if (mapa.naAgua(p.x, p.z)) return; float melhorD = 1e9f; // beira do lago: água a até 3 m, e fundo o bastante para lançar
    for (int k = 0; k < 12; ++k) { const float a = 0.5235988f * float(k), s = std::sin(a), c = std::cos(a); float r = 1.f; while (r < 3.1f && !mapa.naAgua(p.x + s * r, p.z + c * r)) r += 0.5f; if (r > 3.1f) continue; float f = r; while (f < 9.f && mapa.naAgua(p.x + s * (f + 0.5f), p.z + c * (f + 0.5f))) f += 0.5f; if (f < r + 2.5f) continue;
      const float nota = r - 0.2f * f + 0.6f * std::fabs(std::remainder(a - v.player.heading, 2.f * PI)); if (nota < melhorD) { melhorD = nota; temAgua = true; rumoAgua = a; agua = f; } } return; }
  t += dt; const bool sai = jogo == PESCA ? in.fwd > 0.5f : in.fwd < -0.5f && fase == LADO; saindo = sai && fase != BRIGA ? saindo + dt : 0; if (saindo > 0.7f) { parar(v); return; }
  v.player.heading = rumo();
  if (jogo == PESCA) {
    if (fase == ESPERA && t > dura * (1.f - 0.35f * chuva)) { float s = acaso(); especie = s < 0.28f ? 0 : s < 0.6f ? 1 : s < 0.78f ? 2 : s < 0.91f ? 3 : 4; const auto &e = ESPECIE[especie]; s = acaso(); peso = e.de + (e.ate - e.de) * s * s; Som::pneu(0.05f); ir(FISGA); }
    else if (fase == FISGA && t > 1.1f) { diz("Ele escapou. Puxe assim que a boia afundar"); ir(LANCA); }
    else if (fase == BRIGA) {
      const float f = 0.3f + 0.7f * std::min(1.f, peso / 6.f), arranca = std::max(0.f, std::sin(t * 2.2f + onda)) * f; const bool puxa = in.fwd < -0.35f;
      tensao = std::clamp(tensao + dt * (puxa ? 0.22f + 0.75f * arranca : -0.55f + 0.45f * arranca), 0.f, 1.1f); dist += dt * (puxa ? -(1.7f - 0.8f * f) : 0.55f * arranca); frouxa = tensao < 0.04f ? frouxa + dt : 0;
      if (tensao >= 1.f) { diz("A linha arrebentou! Solte quando ele puxar forte", 3.f); ir(LANCA); } else if (frouxa > 1.6f || dist > agua + 6.f) { diz("Linha frouxa: ele se soltou", 3.f); ir(LANCA); }
      else if (dist < 1.f) { ++peixes; const int g = int(peso * 1000.f); recorde = g > maior; if (recorde) { maior = g; maiorEsp = especie; } const bool paga = pagos < peixesDia; const float ganho = paga ? std::round(peso * reaisKg) : 0; char b[96];
        if (paga) { ++pagos; v.dinheiro += std::max(1.f, ganho); std::snprintf(b, sizeof b, "%s de %.1f kg! O clube pagou R$ %.0f", ESPECIE[especie].nome, double(peso), double(std::max(1.f, ganho))); Som::dinheiro(true); } else std::snprintf(b, sizeof b, "%s de %.1f kg! Por hoje o clube já pagou tudo", ESPECIE[especie].nome, double(peso)); diz(b, 4.f); v.salvar = true; ir(PEIXE); } }
  } else {
    if (fase == VOA) { goleiro += std::clamp(vai - goleiro, -3.6f * dt, 3.6f * dt); if (t >= VOO) { const bool fora = std::fabs(bx) > MEIO_GOL - R_BOLA || by > ALTO_GOL - R_BOLA; dentro = !fora && !defende(bx, by, goleiro); placar[std::size_t(cobranca)] = dentro ? 1 : -1; gols += dentro; ++cobranca; Som::golpe(dentro ? 0.15f : 0.35f); diz(dentro ? "GOOOL!" : fora ? "Pra fora!" : "O goleiro pegou!", 1.8f); ir(LANCE); } }
    else if (fase == LANCE && t > 1.8f) { goleiro = vai = 0; if (cobranca >= COBRANCAS) { recorde = gols > melhor; melhor = std::max(melhor, gols); if (gols >= PRECISA) { ++vitorias; if (diaGol != v.dia) { diaGol = v.dia; v.dinheiro += premio; Som::dinheiro(true); std::snprintf(recado, sizeof recado, "Você ganhou R$ %.0f da turma", double(premio)); tRecado = 4.f; } } v.salvar = true; ir(FIM); } else { ir(LADO); porNaMarca(v, mapa); } }
  }
}

// ---------------------------------------------------------------- desenho
void Lazer::desenhar(Multidao &md, const Player &pl, const Streamer &mapa, Vector3 cam) {
  if (temGol && std::hypot(golX - cam.x, golZ - cam.z) < 130.f) {
    const float y = mapa.height(golX, golZ) + PISO, mx = golX + gdx * MARCA, mz = golZ + gdz * MARCA, yb = mapa.height(mx, mz) + PISO + R_BOLA; const float ex = gdz, ez = -gdx; Matrix m = MatrixMultiply(MatrixRotateY(std::atan2(gdx, gdz)), MatrixTranslate(golX, y, golZ)); DrawMesh(trave, mat, m);
    Vector3 b{mx, yb, mz}; const bool voo = jogo == FUTEBOL && (fase == VOA || fase == LANCE); if (voo) { const float s = fase == VOA ? t / VOO : 1.f; float u = bx * s, w = MARCA * (1.f - s), h = R_BOLA + (by - R_BOLA) * s + 0.9f * s * (1.f - s); if (fase == LANCE) { const bool fora = std::fabs(bx) > MEIO_GOL - R_BOLA || by > ALTO_GOL - R_BOLA; if (fora) w = -9.f * std::min(t, 0.9f); else if (dentro) w = -0.55f * std::min(1.f, t * 6.f); else w = 3.2f * std::min(t, 1.f); h = std::max(R_BOLA, h - 4.9f * t * t); }
      b = {golX + ex * u + gdx * w, y + h + (yb - R_BOLA - y) * std::clamp(w / MARCA, 0.f, 1.f), golZ + ez * u + gdz * w}; }
    DrawMesh(bola, mat, MatrixMultiply(MatrixRotateX(voo ? t * 14.f : 0.f), MatrixTranslate(b.x, b.y, b.z)));
    if (md.pronto()) { const bool pula = jogo == FUTEBOL && (fase == VOA || (fase == LANCE && t < 0.5f)); const float g = jogo == FUTEBOL ? goleiro : 0.f, s = fase == VOA ? t / VOO : 1.f, salto = pula ? 0.32f * std::sin(std::min(1.f, fase == VOA ? s * 0.75f : 0.75f + t * 0.5f) * PI) * std::min(1.f, std::fabs(vai)) : 0.f;
      md.comecar(); if (pula) md.pega = Multidao::MAOS_ALTAS; const auto clipe = pula ? Multidao::PULAR : jogo == FUTEBOL && fase == LANCE && !dentro ? Multidao::COMEMORAR : Multidao::ESPERA; md.desenhar(md.tipo(23, 0), clipe, pula ? 0.45f : t / Multidao::duracao(clipe), golX + ex * g + gdx * 0.25f, y + salto, golZ + ez * g + gdz * 0.25f, std::atan2(gdx, gdz)); md.fim(); }
  }
  if (jogo != PESCA) return; const float s = std::sin(rumoAgua), c = std::cos(rumoAgua); const Vector3 p = pl.position(); const float lx = -c, lz = s; // lado direito de quem olha para a água
  const Vector3 cabo{p.x + s * 0.34f + lx * 0.12f, p.y + 1.02f, p.z + c * 0.34f + lz * 0.12f}; const float verga = fase == BRIGA ? 0.7f * tensao : 0.f, ergue = fase == PEIXE ? 1.5f : 1.15f; const Vector3 meio{cabo.x + s * 1.0f, cabo.y + 0.62f * ergue, cabo.z + c * 1.0f}, ponta{cabo.x + s * (1.95f + 0.1f * verga), cabo.y + 1.1f * ergue - verga, cabo.z + c * (1.95f + 0.1f * verga)};
  DrawCylinderEx(cabo, meio, 0.016f, 0.010f, 6, Color{70, 46, 30, 255}); DrawCylinderEx(meio, ponta, 0.010f, 0.004f, 6, Color{120, 84, 50, 255}); constexpr Color FIO{236, 240, 244, 200};
  if (fase == PEIXE) { const Vector3 q{ponta.x, ponta.y - 0.7f, ponta.z}; DrawLine3D(ponta, q, FIO); const float k = 0.16f + 0.19f * std::cbrt(peso); DrawMesh(peixe[especie], mat, MatrixMultiply(MatrixMultiply(MatrixScale(k, k, k), MatrixRotateY(rumoAgua + 0.5f * std::sin(t * 5.f))), MatrixTranslate(q.x, q.y, q.z))); return; }
  if (fase == LANCA) { DrawLine3D(ponta, {ponta.x, ponta.y - 0.6f, ponta.z}, FIO); DrawMesh(boia, mat, MatrixTranslate(ponta.x, ponta.y - 0.7f, ponta.z)); return; }
  const float a = fase == ESPERA ? std::min(1.f, t / 0.7f) : 1.f, zig = fase == BRIGA ? 0.5f * std::sin(t * 1.7f) : 0.f, d = 2.2f + (dist - 2.2f) * a; const float x = p.x + s * d + lx * zig, z = p.z + c * d + lz * zig, nivel = mapa.height(x, z) + 0.07f; const Vector3 q{x, nivel + (a < 1 ? 3.2f * a * (1 - a) + (1 - a) * 1.6f : 0.02f * std::sin(GetTime() * 2.0)) - (fase == FISGA ? 0.13f : fase == BRIGA ? 0.09f : 0.f), z};
  DrawLine3D(ponta, q, FIO); DrawMesh(boia, mat, MatrixTranslate(q.x, q.y, q.z)); if (fase == FISGA || fase == BRIGA) for (int k = 0; k < 3; ++k) { const float u = std::fmod(t * 1.3f + float(k) / 3.f, 1.f); DrawCircle3D({q.x, nivel + 0.03f, q.z}, 0.1f + 0.8f * u, {1, 0, 0}, 90, Color{255, 255, 255, (unsigned char)(170.f * (1.f - u))}); }
}
void Lazer::camera(Camera3D &cam, const Player &pl, const Streamer &m) const {
  const float r = rumo(), s = std::sin(r), c = std::cos(r), lx = -c, lz = s; const Vector3 p = pl.position(); const bool f = jogo == FUTEBOL, perto = jogo == PESCA && fase == PEIXE; const float pe = GetScreenHeight() > GetScreenWidth() ? 1.7f : 1.f; /* celular em pé: mais longe */ cam.up = {0, 1, 0}; const float tras = f ? 2.9f : perto ? -2.6f : 2.6f, lado = f ? 1.5f : perto ? 2.6f : 2.1f, frente = f ? MARCA : perto ? 1.1f : 5.f;
  cam.position = {p.x - s * tras * pe + lx * lado * (f ? 1.f : pe), p.y + (f ? 2.2f : perto ? 1.5f : 2.4f), p.z - c * tras * pe + lz * lado * (f ? 1.f : pe)}; cam.position.y = std::max(cam.position.y, m.height(cam.position.x, cam.position.z) + 1.f); cam.target = {p.x + s * frente, p.y + (f ? 0.75f : perto ? 1.2f : 0.5f), p.z + c * frente};
}
void Lazer::hud(const Hud::Fontes &f, float W, float H, bool toque) const {
  if (jogo == NENHUM) return; const Color fundo{8, 10, 18, 190}, ouro{255, 204, 84, 255}; const float cx = W * 0.5f; char c[96];
  if (jogo == FUTEBOL) { const float w = 34.f, x0 = cx - w * float(COBRANCAS) * 0.5f; DrawRectangleRounded({x0 - 10, 10, w * float(COBRANCAS) + 20, 40}, 0.3f, 6, fundo); for (int k = 0; k < COBRANCAS; ++k) { const int q = placar[std::size_t(k)]; const Vector2 o{x0 + w * (float(k) + 0.5f), 30}; if (q) DrawCircleV(o, 11, q > 0 ? Color{70, 190, 100, 255} : Color{212, 70, 60, 255}); DrawRing(o, 11, 13, 0, 360, 20, k == cobranca ? ouro : Color{200, 204, 214, 255}); } }
  if (jogo == FUTEBOL && (fase == LADO || fase == ALTURA)) { // o gol em miniatura, com a mira que passeia
    const float w = std::min(230.f, W * 0.34f), h = w * ALTO_GOL / (2.f * MEIO_GOL), x = cx - w * 0.5f, y = 76; DrawRectangleRounded({x - w * 0.12f, y - 18, w * 1.24f, h + 30}, 0.1f, 6, fundo); DrawRectangleRec({x - 4, y - 4, 4, h + 4}, WHITE); DrawRectangleRec({x + w, y - 4, 4, h + 4}, WHITE); DrawRectangleRec({x - 4, y - 4, w + 8, 4}, WHITE);
    const float a = fase == LADO ? std::sin(t * 2.1f) * 1.14f : mira, b = fase == LADO ? 0.f : 0.08f + 1.05f * std::fabs(std::sin(t * 1.9f)); const Vector2 q{cx + a * w * 0.5f, y + h - b * h}; if (fase == ALTURA) DrawLineEx({q.x, y + h}, {q.x, y - 10}, 2, Color{255, 204, 84, 120}); DrawCircleV(q, 9, ouro); DrawCircleV(q, 5, WHITE); }
  if (jogo == PESCA && fase == BRIGA) { const float w = std::min(320.f, W * 0.5f), x = cx - w * 0.5f, y = 40; DrawRectangleRounded({x - 8, y - 26, w + 16, 54}, 0.2f, 6, fundo); std::snprintf(c, sizeof c, "Linha · faltam %.0f m", double(std::max(1.f, dist))); Hud::textoCentro(f.reg, c, cx, y - 22, 15, WHITE); DrawRectangleRec({x, y, w, 18}, Color{70, 78, 96, 255}); DrawRectangleRec({x, y, w * std::min(1.f, tensao), 18}, tensao > 0.75f ? Color{226, 70, 54, 255} : tensao < 0.15f ? Color{230, 190, 70, 255} : Color{70, 190, 100, 255}); }
  if (jogo == PESCA && fase == FISGA) Hud::textoCentro(f.bold, "PUXE!", cx, H * 0.26f, 40, ouro);
  if (tRecado > 0 && recado[0]) { float tm = 24; const float l = Hud::largura(f.bold, recado, tm); if (l > W * 0.86f) tm *= W * 0.86f / l; Hud::textoCentro(f.bold, recado, cx, H * (jogo == FUTEBOL ? 0.62f : H > W ? 0.28f : 0.2f), tm, ouro); }
  if (fase == FIM) { std::snprintf(c, sizeof c, "%d de %d%s", gols, COBRANCAS, recorde ? " · recorde!" : gols >= PRECISA ? " · vitória!" : ""); Hud::textoCentro(f.bold, c, cx, H * 0.5f, 34, WHITE); }
  const char *q = jogo == PESCA ? fase == LANCA ? "E: lançar   para a frente: sair" : fase == ESPERA ? "Espere a boia afundar..." : fase == FISGA ? "E: puxar agora!" : fase == BRIGA ? "Segure para trás para recolher. Solte se a linha ficar vermelha" : "E: devolver à água" : fase == LADO ? "E: escolher o lado   para trás: sair" : fase == ALTURA ? "E: escolher a altura e chutar" : fase == FIM ? "E: fechar" : "";
  if (*q) { float tm = 17, l = Hud::largura(f.reg, q, tm); const float cabe = toque ? std::max(230.f, W * 0.44f) : W - 40.f; if (l > cabe) { tm = std::max(12.f, tm * cabe / l); l = Hud::largura(f.reg, q, tm); } const float y = toque && H > W ? H * 0.56f : H - 52.f; DrawRectangleRounded({cx - l * 0.5f - 12, y, l + 24, tm + 13}, 0.4f, 6, fundo); Hud::textoCentro(f.reg, q, cx, y + 5, tm, WHITE); }
}

std::string Lazer::salvo() const { if (!peixes && !melhor && !vitorias) return {}; char b[96]; std::snprintf(b, sizeof b, "|%d:%d:%d:%d:%d:%d:%d:%d", peixes, maior, maiorEsp, diaPesca, pagos, vitorias, melhor, diaGol); return b; }
void Lazer::abrirSalvo(const std::string &s) { const auto p = s.find('|'); int q[8]; if (p == std::string::npos || std::sscanf(s.c_str() + p, "|%d:%d:%d:%d:%d:%d:%d:%d", q, q + 1, q + 2, q + 3, q + 4, q + 5, q + 6, q + 7) != 8) return; peixes = std::max(0, q[0]); maior = std::clamp(q[1], 0, 99999); maiorEsp = std::clamp(q[2], 0, ESPECIES - 1); diaPesca = q[3]; pagos = std::max(0, q[4]); vitorias = std::max(0, q[5]); melhor = std::clamp(q[6], 0, COBRANCAS); diaGol = q[7]; }
