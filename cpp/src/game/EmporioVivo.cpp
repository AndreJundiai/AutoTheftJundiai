#include "game/EmporioVivo.hpp"
#include "physics/Physics.hpp"
#include "render/Formas.hpp"
#include "render/Frustum.hpp"
#include "render/Acessorios.hpp"
#include "render/Multidao.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>

namespace {
enum Gesto : int { PASSA, OLHA, PEGA, ESPERA, PAGA, GUARDA }; // o que se faz em cada parada
constexpr int ID0 = Multidao::ID_EMPORIO;
constexpr float CAIXA_Z = -6.7f, CAIXA_X0 = 8.f, CAIXA_VAO = 4.2f, CORREDOR0 = -15.9f; // as medidas de world/Emporio
unsigned sorteia(unsigned &s) { s = s * 1664525u + 1013904223u; return s >> 8; }
float entre(unsigned &s, float a, float b) { return a + (b - a) * float(sorteia(s) % 1000u) / 999.f; }
void caixa(MeshData &m, Vector3 c, Vector3 h, Color col) {
  const Vector3 p[8] = {{c.x - h.x, c.y - h.y, c.z - h.z}, {c.x + h.x, c.y - h.y, c.z - h.z}, {c.x + h.x, c.y + h.y, c.z - h.z}, {c.x - h.x, c.y + h.y, c.z - h.z},
                        {c.x - h.x, c.y - h.y, c.z + h.z}, {c.x + h.x, c.y - h.y, c.z + h.z}, {c.x + h.x, c.y + h.y, c.z + h.z}, {c.x - h.x, c.y + h.y, c.z + h.z}};
  constexpr int F[6][4] = {{4, 5, 6, 7}, {1, 0, 3, 2}, {5, 1, 2, 6}, {0, 4, 7, 3}, {7, 6, 2, 3}, {0, 1, 5, 4}};
  for (const auto &f : F) m.quadOut(p[f[0]], p[f[1]], p[f[2]], p[f[3]], col, c);
}
}

void EmporioVivo::iniciar(const Emporio &dom, Physics &phys, bool (*vagaBoa)(void *, float, float), void *ud) {
  if (!dom.pronto()) return;
  pose = dom.onde(); unsigned s = 9173;
  // ---- carros dos clientes: das 96 vagas, as primeiras ficam para os do jogador ----
  constexpr CarType T[6] = {CarType::HATCH, CarType::SEDAN, CarType::SUV, CarType::PICAPE, CarType::HATCH, CarType::FURGAO};
  constexpr Color C[7] = {{214, 214, 210, 255}, {40, 42, 46, 255}, {150, 154, 160, 255}, {126, 26, 28, 255}, {34, 58, 98, 255}, {236, 236, 232, 255}, {92, 84, 70, 255}};
  for (int k = 14; k < Emporio::VAGAS && nCarros < MAX_CARROS; ++k) {
    const bool enche = sorteia(s) % 100u < (k < 48 ? 48u : 22u); float x, z, r; dom.vaga(k, x, z, r);
    if (!enche || !vagaBoa(ud, x, z)) continue;
    Carro &c = carro[std::size_t(nCarros++)]; c.tipo = T[sorteia(s) % 6u]; c.cor = C[sorteia(s) % 7u];
    c.x = x + entre(s, -0.1f, 0.1f); c.z = z + entre(s, -0.1f, 0.1f); c.y = pose.y + 0.08f; c.yaw = r + (sorteia(s) & 1u ? PI : 0.f) + entre(s, -0.03f, 0.03f);
    const CarSpec &e = carSpec(c.tipo); c.corpo = phys.addStaticBox(JPH::Vec3(e.halfW, 0.75f, e.halfL), JPH::RVec3(c.x, c.y + 0.85f, c.z), c.yaw);
    cheia[std::size_t(k)] = true;
  }
  // ---- clientes: do carro à porta, cesta, prateleiras, caixa e de volta com a sacola ----
  for (int i = 0; i < MAX_CLI; ++i) {
    Cliente &c = cli[std::size_t(i)]; c = Cliente{}; c.tipo = 40 + i; c.v = entre(s, 1.0f, 1.35f);
    const auto vai = [&](float x, float z, float t = 0, float rumo = 0, int g = PASSA) { if (c.n < PONTOS) c.p[std::size_t(c.n++)] = {x, z, t, rumo, g}; };
    const float lado = i & 1 ? -1.f : 1.f, sx = lado * (i % 4 < 2 ? 41.8f : 38.4f) - (lado < 0 ? 1.2f : 0.f), fora = 4.7f + 0.5f * float(i % 3), porta = lado * entre(s, 0.6f, 2.6f);
    vai(sx, fora, entre(s, 10.f, 26.f), lado > 0 ? PI * 0.5f : -PI * 0.5f, GUARDA); // começa e termina junto dos carros
    vai(porta, fora); vai(porta, -2.6f, 1.5f, PI * 0.5f, PEGA); c.pegaCesta = c.n - 1; // pega a cesta na entrada
    if (i % 3 == 0) { const float bx = -31.8f + 4.f * float(i / 3 % 3); vai(-20.2f, -7.4f); vai(bx, -8.35f, entre(s, 5.f, 11.f), PI, PEGA); vai(-20.2f, -7.4f); } // hortifruti
    if (i % 4 == 1) { vai(-19.9f, -13.4f); vai(-19.9f, -41.6f); vai(-28.f + 1.5f * float(i % 5), -42.85f, entre(s, 6.f, 10.f), PI, PEGA); vai(-19.9f, -41.6f); vai(-19.9f, -13.4f); } // padaria
    else { // um corredor: entra, escolhe dos dois lados e volta
      const float x = CORREDOR0 + 4.2f * float(sorteia(s) % 11u), z1 = entre(s, -19.f, -25.f), z2 = entre(s, -28.f, -38.f);
      vai(x + 0.35f, -13.2f); vai(x + 0.75f, z1, entre(s, 4.f, 8.f), PI * 0.5f, PEGA); vai(x - 0.75f, z2, entre(s, 4.f, 9.f), -PI * 0.5f, i & 2 ? PEGA : OLHA); vai(x - 0.35f, -13.2f);
    }
    const float cx = CAIXA_X0 + CAIXA_VAO * float(1 + i % (CAIXAS - 1)) - 0.95f; // o caixa 1 fica livre para o jogador
    vai(cx, -11.4f, entre(s, 1.f, 5.f), 0, ESPERA); vai(cx, CAIXA_Z, 9.f, PI * 0.5f, PAGA); c.paga = c.n - 1;
    vai(cx, -3.4f); vai(porta * 0.6f, 0.8f);
    float t = 0; for (int k = 0; k < c.n; ++k) { const Parada &a = c.p[std::size_t(k)], &b = c.p[std::size_t((k + 1) % c.n)]; c.quando[std::size_t(k)] = t; t += a.t + std::hypot(b.x - a.x, b.z - a.z) / c.v; }
    c.quando[std::size_t(c.n)] = t; c.folga = t * (float(i) * 0.618f - std::floor(float(i) * 0.618f));
  }
  // ---- quem não sai do lugar ----
  nFixo = 0; const auto poe = [&](float x, float z, float r, int clipe, bool noite) { if (nFixo < FIXOS) fixo[std::size_t(nFixo++)] = {x, z, r, clipe, 11 + nFixo, entre(s, 0.f, 1.f), noite}; };
  for (int i = 0; i < CAIXAS; ++i) poe(CAIXA_X0 + CAIXA_VAO * float(i) + 1.25f, CAIXA_Z - 0.2f, -PI * 0.5f, -1, true); // operadores: do outro lado da esteira
  poe(-23.5f, -45.4f, 0, -2, true); poe(14.f, -47.1f, 0, -2, true); // padeiro e açougueiro atrás dos balcões
  constexpr float px = Emporio::PRACA_X, pz = Emporio::PRACA_Z;
  for (int k = 0; k < 4; ++k) { const float bx = px + (k & 1 ? 3.1f : -3.1f), bz = pz + (k & 2 ? 1.05f : -1.05f); poe(bx, bz, k & 1 ? -PI * 0.5f : PI * 0.5f, Multidao::SENTAR, k == 0); }
  poe(px - 0.6f, pz + 2.35f, 1.5f, Multidao::CONVERSAR, false); poe(px + 0.55f, pz + 2.45f, -1.6f, Multidao::CONVERSAR, false);
  for (int k = 0; k < Emporio::MESAS; ++k) { const float mx = Emporio::MESA_X + Emporio::MESA_VAO * float(k); poe(mx - 0.72f, Emporio::MESA_Z, PI * 0.5f, Multidao::SENTAR, k == 1); if (k != 2) poe(mx + 0.72f, Emporio::MESA_Z, -PI * 0.5f, Multidao::SENTAR, false); }
  // ---- cesta, sacola e pão: pendurados pela alça (y = 0 na mão) ----
  { MeshData m; const Color verm{178, 30, 34, 255}, prod{226, 178, 70, 255}, verde{70, 128, 58, 255};
    caixa(m, {0, -0.42f, 0}, {0.13f, 0.01f, 0.2f}, verm); for (float a : {-1.f, 1.f}) { caixa(m, {a * 0.13f, -0.33f, 0}, {0.008f, 0.09f, 0.2f}, verm); caixa(m, {0, -0.33f, a * 0.2f}, {0.13f, 0.09f, 0.008f}, verm); caixa(m, {0, -0.12f, a * 0.17f}, {0.008f, 0.12f, 0.008f}, Color{40, 40, 44, 255}); }
    caixa(m, {0, 0, 0}, {0.012f, 0.012f, 0.17f}, Color{40, 40, 44, 255}); caixa(m, {0.03f, -0.29f, -0.07f}, {0.05f, 0.1f, 0.05f}, prod); caixa(m, {-0.04f, -0.31f, 0.07f}, {0.05f, 0.09f, 0.06f}, verde); malha[CESTA] = m.upload(); }
  { MeshData m; const Color papel{206, 176, 132, 255}; caixa(m, {0, -0.28f, 0}, {0.08f, 0.17f, 0.13f}, papel); for (float a : {-0.03f, 0.03f}) caixa(m, {a, -0.05f, 0}, {0.004f, 0.06f, 0.05f}, Color{150, 120, 84, 255});
    caixa(m, {0.02f, -0.07f, -0.07f}, {0.025f, 0.08f, 0.025f}, Color{206, 150, 80, 255}); malha[SACOLA] = m.upload(); }
  { MeshData m; caixa(m, {0, -0.01f, 0}, {0.075f, 0.1f, 0.05f}, Color{222, 204, 168, 255}); for (float a : {-0.03f, 0.f, 0.03f}) Formas::bola(m, {a, 0.1f, 0.02f * (a == 0.f ? 1.f : -1.f)}, 0.028f, 0.075f, 0.028f, Color{208, 146, 74, 255}); malha[PAO] = m.upload(); }
  { MeshData m; const Color v{168, 26, 30, 255}; caixa(m, {0, 0.02f, 0.15f}, {0.15f, 0.17f, 0.012f}, v); caixa(m, {0, -0.28f, 0.15f}, {0.19f, 0.16f, 0.014f}, v); caixa(m, {0, 0.1f, 0.164f}, {0.06f, 0.02f, 0.004f}, Color{240, 236, 226, 255}); malha[AVENTAL] = m.upload(); }
}

void EmporioVivo::descarregar(Physics &phys) {
  for (int i = 0; i < nCarros; ++i) { phys.bodies().RemoveBody(carro[std::size_t(i)].corpo); phys.bodies().DestroyBody(carro[std::size_t(i)].corpo); }
  for (Mesh &m : malha) if (m.vertexCount) { UnloadMesh(m); m = Mesh{}; }
  nCarros = nFixo = 0; cheia.fill(false); pose.ok = false;
}

void EmporioVivo::update(float dt, float h, Vector3 j) {
  if (!pose.ok) return;
  hora = h; perto = std::hypot(j.x - pose.x, j.z - pose.z) < 150.f; if (perto) relogio += dt;
  const float dia = std::clamp(std::min(h - 6.f, 22.5f - h), 0.f, 1.f); nCli = 3 + int(float(MAX_CLI - 3) * dia + 0.5f);
}

void EmporioVivo::naMao(const Multidao &md, const Material &mat, int o, float yaw) const {
  if (o <= NADA || o >= N_OBJ || !malha[o].vertexCount) return;
  const Vector3 q = md.mao(true); DrawMesh(malha[o], mat, MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(q.x, q.y, q.z)));
}

void EmporioVivo::draw(Multidao &md, Acessorios *ac, const Material &mat, Vector3 cam, bool jogadorPagando) const {
  if (!pose.ok || std::hypot(cam.x - pose.x, cam.z - pose.z) > 260.f) return;
  Frustum olhar; olhar.daCameraAtual(); const float ate = md.detalheAte > 10.f ? 60.f : 38.f; // m: gente (menos no celular fraco)
  const auto naTela = [&](float x, float z, float r) { return olhar.contem(BoundingBox{{x - r, pose.y - 0.3f, z - r}, {x + r, pose.y + 2.3f, z + r}}); };
  for (int i = 0; i < nCarros; ++i) {
    const Carro &c = carro[std::size_t(i)]; const float dx = c.x - cam.x, dz = c.z - cam.z, d2 = dx * dx + dz * dz;
    if (d2 < 140.f * 140.f && naTela(c.x, c.z, 2.6f)) ModelosCarro::desenharParado(c.tipo, c.cor, mat, c.x, c.y, c.z, c.yaw, d2 > 13.f * 13.f);
  }
  if (!perto || !md.pronto()) return;
  struct Item { Vector3 p; float yaw; int o; }; std::array<Item, MAX_CLI> maos; int nMaos = 0; // os objetos saem depois: a pessoa liga o esqueleto na placa
  const auto longe = [&](float x, float z) { return (x - cam.x) * (x - cam.x) + (z - cam.z) * (z - cam.z) > ate * ate || !naTela(x, z, 0.7f); };
  bool pagando[CAIXAS] = {jogadorPagando};
  md.comecar();
  for (int i = 0; i < nCli; ++i) {
    const Cliente &c = cli[std::size_t(i)]; const float t = std::fmod(relogio + c.folga, c.quando[std::size_t(c.n)]);
    int k = c.n - 1; while (k > 0 && t < c.quando[std::size_t(k)]) --k;
    const Parada &a = c.p[std::size_t(k)], &b = c.p[std::size_t((k + 1) % c.n)]; const float aqui = t - c.quando[std::size_t(k)];
    float lx = a.x, lz = a.z, r = a.rumo, x, z, fase, estica = -1; Multidao::Clipe clipe = Multidao::PARADO; const int tipo = md.tipo(c.tipo);
    if (aqui < a.t) {
      if (a.gesto == PAGA) pagando[std::clamp(int(std::lround((a.x + 0.95f - CAIXA_X0) / CAIXA_VAO)), 0, CAIXAS - 1)] = true;
      if (a.gesto == PEGA) { const float u = std::fmod(aqui, 3.2f) / 1.3f; if (u < 1) estica = u; } // estende o braço até a prateleira e recolhe
      else if (a.gesto == PAGA) { const float u = (aqui - 5.5f) / 1.8f; if (u > 0 && u < 1) estica = u; } // entrega o cartão
      else if (a.gesto == OLHA || a.gesto == GUARDA) clipe = Multidao::OLHAR; else if (a.gesto == ESPERA) clipe = Multidao::ESPERA;
      fase = aqui / Multidao::duracao(clipe);
    } else {
      const float d = std::hypot(b.x - a.x, b.z - a.z), m = (aqui - a.t) * c.v, u = d > 1e-3f ? std::min(1.f, m / d) : 1.f; lx += (b.x - a.x) * u; lz += (b.z - a.z) * u; r = std::atan2(b.x - a.x, b.z - a.z);
      clipe = Multidao::ANDAR; fase = m / md.passada(tipo, Multidao::ANDAR);
    }
    pose.mundo(lx, lz, x, z); if (longe(x, z)) continue;
    // vira o corpo aos poucos entre um trecho e outro
    const float alvo = r + pose.h; float &g = giro[std::size_t(i)]; g += std::remainder(alvo - g, 2 * PI) * std::min(1.f, GetFrameTime() * 6.f);
    const bool cesta = k > c.pegaCesta || (k == c.pegaCesta && aqui > a.t * 0.6f), sacola = k > c.paga || (k == c.paga && aqui > a.t * 0.85f);
    md.estica = estica; if (clipe == Multidao::ANDAR && cesta) md.pega = Multidao::PESO;
    md.jeito = 701u + unsigned(i) * 37u; md.desenhar(tipo, clipe, fase, x, pose.y + 0.12f, z, g, ID0 + i);
    if (cesta && estica < 0) maos[std::size_t(nMaos++)] = {md.mao(true), g, sacola ? SACOLA : CESTA};
  }
  const bool noite = hora < 7.f || hora > 21.5f;
  for (int i = 0; i < nFixo; ++i) {
    const Fixo &f = fixo[std::size_t(i)]; if (noite && !f.noite) continue;
    float x, z; pose.mundo(f.x, f.z, x, z); if (longe(x, z)) continue;
    Multidao::Clipe c = f.clipe < 0 ? Multidao::PARADO : Multidao::Clipe(f.clipe); float fase = relogio / Multidao::duracao(c) + f.folga;
    if (f.clipe == -1 && pagando[i]) { const float u = std::fmod(relogio + f.folga, 1.5f) / 1.1f; if (u < 1) md.estica = u; } // passa os produtos
    if (f.clipe == -2) { const float u = std::fmod(relogio * 0.8f + f.folga * 4.f, 4.f); if (u < 1) md.estica = u; } // arruma o balcão
    if (c == Multidao::SENTAR) fase = 0.5f;
    if (f.clipe < 0) { md.fim(); md.comecar(); }
    md.desenhar(md.tipo(f.tipo), c, fase, x, pose.y + (f.z > 0 ? 0.1f : 0.12f), z, pose.h + f.rumo, ID0 + MAX_CLI + i);
    if (f.clipe < 0) { md.fim(); DrawMesh(malha[AVENTAL], mat, md.naJunta(1)); if (ac) ac->naCabeca(md, Acessorios::BONE, Color{168, 26, 30, 255}); md.comecar(); } // uniforme: avental e boné vermelhos
  }
  md.fim();
  for (int i = 0; i < nMaos; ++i) { const Item &m = maos[std::size_t(i)]; DrawMesh(malha[m.o], mat, MatrixMultiply(MatrixRotateY(m.yaw), MatrixTranslate(m.p.x, m.p.y, m.p.z))); }
}
