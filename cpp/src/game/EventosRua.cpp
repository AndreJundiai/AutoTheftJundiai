#include "core/Dinheiro.hpp"
#include "game/EventosRua.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "audio/Som.hpp"
#include "game/Lazer.hpp"
#include "map/Streamer.hpp"
#include "map/Terrain.hpp"
#include "render/Multidao.hpp"
#include "world/Obra.hpp"
#include "raymath.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
constexpr float FEIRA_L = 5.6f, FEIRA_A = 1.2f, FEIRA_F = 11.f, SHOW_L = 4.8f, SHOW_A = 2.2f, SHOW_F = 10.5f, PALCO = 0.8f, FUGA_ACABA = 80.f, PASSO_CONE = 3.f; // m, m, s
constexpr const char *CHAVE[EventosRua::N_TIPOS] = {"", "batida", "assalto", "blitz", "feira", "show"};
constexpr const char *CHEGA[EventosRua::N_TIPOS] = {"", "Batida na %s: ninguém se feriu, mas a discussão está boa", "Assalto na %s! O carro da fuga está na rua", "Blitz na %s: passe devagar", "Tem feira aqui perto, em %s", "Tem show aqui perto, em %s"};
}

bool EventosRua::carregar(const std::string &arq, const std::string &som_) {
  pasta = som_; std::ifstream a(arq); if (!a) return false; const auto j = nlohmann::json::parse(a, nullptr, false); if (!j.is_object() || !j.contains("eventos") || !j["eventos"].is_object()) return false; const auto &q = j["eventos"];
  const auto num = [&](const char *k, float &v) { if (q.contains(k) && q[k].is_number()) v = std::max(0.f, q[k].get<float>()); }; num("premioFuga", premioFuga); num("multa", multa); num("pastel", pastel); num("gorjeta", gorjeta); num("limiteBlitz", limite); num("cada", cada); espera = cada * 0.6f;
  if (q.contains("falas") && q["falas"].is_object()) for (int k = 1; k < N_TIPOS; ++k) if (q["falas"].contains(CHAVE[k])) falas[k] = q["falas"][CHAVE[k]].get<std::vector<std::string>>();
  return true;
}
void EventosRua::criar(const Shader &mundo, Physics &phys) {
  mat = LoadMaterialDefault(); mat.shader = mundo; const Moldura f{0, 0, 1, 0, 0, 1}; std::vector<float> cv; std::vector<std::uint32_t> ci; int qual = -1;
  const auto faz = [&](auto &&g) { cv.clear(); ci.clear(); MeshData q; q.param = -1; q.mat = Mat::LISO; Obra o{q, cv, ci, f, 0}; g(o); q.indexar(); const Mesh m = q.upload(); if (qual < 0) return m;
    JPH::VertexList V; JPH::IndexedTriangleList I; for (std::size_t i = 0; i + 2 < cv.size(); i += 3) V.push_back(JPH::Float3(cv[i], cv[i + 1], cv[i + 2])); for (std::size_t i = 0; i + 2 < ci.size(); i += 3) I.push_back(JPH::IndexedTriangle(ci[i], ci[i + 1], ci[i + 2], 0));
    if (auto r = JPH::MeshShapeSettings(V, I).Create(); r.IsValid()) if (const JPH::Body *b = phys.bodies().CreateBody(JPH::BodyCreationSettings(r.Get(), JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC))) corpo[qual] = b->GetID(); return m; };
  cones = faz([](Obra &o) { for (int k = 0; k < 4; ++k) { const float v = -PASSO_CONE * float(k); o.caixa(0, v, 0.19f, 0.19f, 0, 0.04f, Color{40, 40, 44, 255}); const Obra::Anel a[6] = {{0.13f, 0.04f, {232, 92, 28, 255}}, {0.1f, 0.22f, {232, 92, 28, 255}}, {0.098f, 0.23f, {240, 240, 236, 255}}, {0.072f, 0.38f, {240, 240, 236, 255}}, {0.07f, 0.39f, {232, 92, 28, 255}}, {0.02f, 0.66f, {232, 92, 28, 255}}}; o.torno(0, v, a, 6, 10); } });
  qual = 0; barracas = faz([](Obra &o) { // duas fileiras de três barracas, de frente uma para a outra
    constexpr Color LONA[6] = {{206, 58, 48, 255}, {42, 120, 84, 255}, {44, 96, 168, 255}, {226, 168, 40, 255}, {150, 62, 128, 255}, {222, 108, 40, 255}}, M{150, 112, 74, 255}, F{206, 210, 214, 255}, B{244, 242, 236, 255}; constexpr Color FRUTA[6] = {{120, 44, 120, 255}, {236, 140, 30, 255}, {206, 40, 40, 255}, {90, 160, 50, 255}, {240, 206, 60, 255}, {150, 200, 80, 255}};
    for (int k = 0; k < 6; ++k) { const float s = k < 3 ? -1.f : 1.f, u = s * 4.2f, v = 1.6f + 3.4f * float(k % 3);
      for (const float a : {-0.75f, 0.75f}) for (const float b : {-1.25f, 1.25f}) o.caixa(u + a, v + b, 0.03f, 0.03f, -0.7f, a * s < 0 ? 2.05f : 2.4f, F);
      o.caixa(u, v, 0.55f, 1.2f, 0.78f, 0.84f, M, true); o.caixa(u, v, 0.5f, 1.15f, -0.6f, 0.78f, B, true); // a banca, com a toalha
      for (int l = 0; l < 7; ++l) { const Color c = l % 2 ? B : LONA[k]; const float b = -1.35f + 0.386f * float(l); const Vector3 p[4] = {o.f.p(u - s * 1.05f, v + b, o.y0 + 2.02f), o.f.p(u - s * 1.05f, v + b + 0.386f, o.y0 + 2.02f), o.f.p(u + s * 0.9f, v + b + 0.386f, o.y0 + 2.46f), o.f.p(u + s * 0.9f, v + b, o.y0 + 2.46f)}; o.m.quadOut(p[0], p[1], p[2], p[3], c, o.f.p(u, v, o.y0 + 1.f), false); o.m.quadOut(p[0], p[1], p[2], p[3], Color{(unsigned char)(c.r * 3 / 4), (unsigned char)(c.g * 3 / 4), (unsigned char)(c.b * 3 / 4), 255}, o.f.p(u, v, o.y0 + 4.f), false); o.caixa(u - s * 1.05f, v + b + 0.193f, 0.012f, 0.193f, 1.84f, 2.03f, c); }
      if (k == 0) { o.caixa(u + 0.05f, v - 0.6f, 0.3f, 0.35f, 0.84f, 1.02f, F); for (int i = 0; i < 6; ++i) o.caixa(u + 0.12f - 0.24f * float(i % 2), v + 0.1f + 0.3f * float(i / 2), 0.1f, 0.13f, 0.84f, 0.9f, Color{226, 178, 98, 255}); } // pastel e o tacho
      else for (int c = 0; c < 3; ++c) { const float cv2 = v - 0.8f + 0.8f * float(c); o.caixa(u, cv2, 0.42f, 0.34f, 0.84f, 0.96f, M); for (int i = 0; i < 9; ++i) o.esfera(u - 0.28f + 0.28f * float(i % 3), cv2 - 0.22f + 0.22f * float(i / 3), 1.0f, 0.1f, FRUTA[(k + c) % 6], 6); } } });
  qual = 1; palco = faz([](Obra &o) { constexpr Color P{58, 52, 50, 255}, F{190, 194, 200, 255}, N{24, 24, 28, 255}; o.caixa(0, 0, 4.f, 1.7f, -0.7f, PALCO, P, true); o.caixa(0, -1.62f, 4.f, 0.05f, PALCO, 3.9f, Color{36, 40, 74, 255}, true);
    for (const float s : {-1.f, 1.f}) { o.caixa(s * 3.9f, 1.6f, 0.06f, 0.06f, PALCO, 4.0f, F, true); o.caixa(s * 3.9f, -1.6f, 0.06f, 0.06f, PALCO, 4.0f, F); o.caixa(s * 4.5f, 1.0f, 0.4f, 0.4f, -0.6f, 2.4f, N, true); for (const float y : {0.7f, 1.6f}) o.caixa(s * 4.5f, 1.41f, 0.3f, 0.012f, y - 0.3f, y + 0.3f, Color{64, 64, 70, 255}); o.caixa(s * 2.6f, 1.2f, 0.3f, 0.22f, PALCO, PALCO + 0.28f, N); }
    o.caixa(0, 1.6f, 4.f, 0.07f, 3.9f, 4.05f, F); o.caixa(0, 0, 4.1f, 1.8f, 4.05f, 4.12f, Color{40, 42, 48, 255}); o.m.param = -2; constexpr Color L[4] = {{255, 90, 70, 255}, {255, 210, 90, 255}, {90, 200, 255, 255}, {200, 120, 255, 255}}; for (int k = 0; k < 8; ++k) o.caixa(-3.5f + float(k), 1.55f, 0.16f, 0.12f, 3.62f, 3.88f, L[k % 4]);
    for (int k = 0; k < 16; ++k) o.caixa(-3.75f + 0.5f * float(k), 1.705f, 0.12f, 0.01f, PALCO - 0.16f, PALCO - 0.08f, L[k % 4]); for (const float s : {-1.f, 1.f}) for (int k = 0; k < 5; ++k) o.caixa(s * (0.7f + 0.62f * float(k)), -1.56f, 0.05f, 0.012f, 1.6f, 3.5f - 0.3f * float(k), L[(k + (s > 0)) % 4]); o.m.param = -1;
    o.caixa(2.0f, 0.45f, 0.55f, 0.16f, PALCO + 0.86f, PALCO + 0.94f, N, true); for (const float s : {-1.f, 1.f}) o.caixa(2.0f + s * 0.4f, 0.45f, 0.025f, 0.12f, PALCO, PALCO + 0.86f, F); o.caixa(2.0f, 0.38f, 0.5f, 0.07f, PALCO + 0.94f, PALCO + 0.955f, WHITE); });
}
void EventosRua::descarregar(Physics &phys) { som.fechar(); for (Mesh *m : {&barracas, &palco, &cones}) { if (m->vertexCount) UnloadMesh(*m); *m = Mesh{}; } for (int k = 0; k < 2; ++k) if (!corpo[k].IsInvalid()) { if (noMundo[k]) phys.bodies().RemoveBody(corpo[k]); phys.bodies().DestroyBody(corpo[k]); noMundo[k] = false; corpo[k] = JPH::BodyID(); } }
void EventosRua::corpoEm(int k, Physics &phys) { if (corpo[k].IsInvalid()) return; phys.bodies().SetPositionAndRotation(corpo[k], JPH::RVec3(x, y, z), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), rumo), JPH::EActivation::DontActivate); if (!noMundo[k]) phys.bodies().AddBody(corpo[k], JPH::EActivation::DontActivate); noMundo[k] = true; }
void EventosRua::parar(Physics &phys, Traffic &tr) { for (int &c : carros) { if (c >= 0 && tr.cena[std::size_t(c)]) tr.liberar(phys, c); c = -1; } tr.semZona(Traffic::ZONA_EVENTO); for (int k = 0; k < 2; ++k) if (noMundo[k]) { phys.bodies().RemoveBody(corpo[k]); noMundo[k] = false; } som.fechar(); baloes.limpar(); tipo = NENHUM; n = 0; etapa = 0; t = 0; }

// ---------------------------------------------------------------- começo: acha o lugar e monta a cena
/** Pessoa em (u,w) da cena, olhando para (olhaU, olhaW). */
void EventosRua::pessoa(float u, float w, float ou, float ow, int gesto, const Streamer &mapa, int genero, float alto) {
  if (n >= GENTE) return; const float dx = std::sin(rumo), dz = std::cos(rumo), px = x + dz * u + dx * w, pz = z - dx * u + dz * w, a = ou - u, b = ow - w; gente[std::size_t(n)] = {px, alto > 0 ? y + alto : mapa.height(px, pz) + 0.06f, pz, std::atan2(dz * a + dx * b, -dx * a + dz * b), 11 + vez * 7 + n * 3, gesto, genero}; ++n;
}
bool EventosRua::praca(int qual, const Quadro &q, const Streamer &mapa, float ate) {
  const ParqueInfo *a = nullptr; float bd = ate; mapa.forEachParque([&](const ParqueInfo &i) { if (const float d = std::hypot(i.cx - q.p.x, i.cz - q.p.z) - i.raio; d < bd) { bd = d; a = &i; } }); if (!a) return false; const bool f = qual == FEIRA;
  for (int k = 0; k < 24; ++k) { const int b = busca++ % 512; const float ang = 2.399963f * float(b), r = 12.f + 0.75f * float(b % 128), px = a->pracaX + r * std::cos(ang), pz = a->pracaZ + r * std::sin(ang), g = 0.7853982f * float(b % 8); const float d = std::hypot(px - q.p.x, pz - q.p.z); if (d < 28.f || d > ate + a->raio) continue;
    if (Lazer::cabe(mapa, *a, px, pz, std::sin(g), std::cos(g), f ? FEIRA_L : SHOW_L, f ? FEIRA_A : SHOW_A, f ? FEIRA_F : SHOW_F)) { x = px; z = pz; rumo = g; y = mapa.height(px, pz); return true; } }
  return false;
}
bool EventosRua::comecar(int qual, const Quadro &q, Vivo &v, Traffic &tr, RoadGraph &g, const Terrain &ter, const Streamer &mapa) {
  parar(v.phys, tr); if (g.empty()) return false; const char *onde = nullptr; visto = false; tFala = 1.f; ++vez;
  if (qual == FEIRA || qual == SHOW) {
    if (!praca(qual, q, mapa, 170.f)) return false; mapa.forEachParque([&](const ParqueInfo &i) { if (!onde && i.dentro(x, z) && !i.nome.empty()) onde = i.nome.c_str(); }); if (!onde) onde = "uma praça";
    if (qual == FEIRA) { for (int k = 0; k < 6; ++k) { const float s = k < 3 ? -1.f : 1.f, w = 1.6f + 3.4f * float(k % 3); pessoa(s * 5.05f, w, 0, w, k % 2 ? Gesto::FALA : Gesto::NADA, mapa); if (k != 1 || sorte() % 2u) pessoa(s * 3.05f, w + 0.4f * (acaso() - 0.5f), s * 5.f, w, k % 3 == 1 ? Gesto::CONVERSA : Gesto::UMA_MAO, mapa); } pessoa(0.5f, 5.2f, 0.4f, 8.f, Gesto::CONVERSA, mapa); pessoa(0.4f, 6.4f, 0.5f, 3.f, Gesto::FALA, mapa); }
    else { pessoa(0, 0.9f, 0, 6, Gesto::CANTA, mapa, -1, PALCO); pessoa(-2.f, 0.5f, -1.6f, 6, Gesto::VIOLAO, mapa, -1, PALCO); pessoa(2.f, 0.05f, 2.f, 6, Gesto::TECLA, mapa, -1, PALCO); for (int k = 0; k < 11; ++k) pessoa(-3.2f + 1.7f * float(k % 5) + 0.5f * acaso(), 4.3f + 1.5f * float(k / 5) + 0.6f * acaso(), 0, 0, k % 3 == 1 ? Gesto::UMA_MAO : k % 4 == 3 ? Gesto::DUAS_MAOS : Gesto::CANTA_PALMA, mapa);
      constexpr const char *MUS[4] = {"sertanejo1.ogg", "rock2.ogg", "funk1.ogg", "sertanejo3.ogg"}; volume = 0; som.abrir(pasta.c_str(), MUS[sorte() % 4u], 0, true); }
    corpoEm(qual == FEIRA ? 0 : 1, v.phys);
  } else {
    const float a = std::atan2(q.frente.x, q.frente.z) + (acaso() - 0.5f) * 2.4f, d = 95.f + 40.f * acaso(); float tt; const int e = g.nearestEdge(q.p.x + std::sin(a) * d, q.p.z + std::cos(a) * d, tt, 45.f); if (e < 0) return false; const RoadGraph::Edge &E = g.edges[std::size_t(e)]; if (E.w < 5.5f || E.len < 22.f) return false;
    const RoadGraph::Node &A = g.nodes[E.a], &B = g.nodes[E.b]; const float s = std::clamp(tt, 9.f, E.len - 9.f) / E.len; x = A.x + (B.x - A.x) * s; z = A.z + (B.z - A.z) * s; rumo = std::atan2(B.x - A.x, B.z - A.z); y = ter.height(x, z) + g.elevacao(x, z); if (std::hypot(x - q.p.x, z - q.p.z) < 65.f) return false; const char *rua = mapa.nomeRua(x, z); onde = rua && *rua ? rua : "rua aqui perto"; tr.limpar(v.phys, x, z, 11.f);
    float cx, cz, cr; const bool calcada = g.naCalcada(x, z, 25.f, cx, cz, cr); const float lx = std::cos(cr), lz = -std::sin(cr); const auto naRua = [&](float ao, int gesto, float yaw, int gen = -1) { if (n < GENTE && calcada) { const float px = cx + lx * ao, pz = cz + lz * ao; gente[std::size_t(n++)] = {px, ter.height(px, pz) + g.elevacao(px, pz), pz, yaw, 11 + vez * 7 + n * 3, gesto, gen}; } };
    if (qual == BATIDA) { carros[0] = tr.spawnParado(v.phys, g, ter, x, z, false, 0.5f, 0, 0); carros[1] = tr.spawnParado(v.phys, g, ter, x, z, false, -1.2f, 0.5f, 4.6f); tr.zona(Traffic::ZONA_EVENTO, x, z, 40.f, 4.f); const float ao = std::atan2(lx, lz); naRua(-0.65f, Gesto::CONVERSA, ao); naRua(0.65f, Gesto::FALA, ao + PI); }
    else if (qual == BLITZ) { carros[0] = tr.spawnParado(v.phys, g, ter, x, z, true, 0, E.w * 0.25f - 1.05f, 0); tr.zona(Traffic::ZONA_EVENTO, x, z, 45.f, 5.f); naRua(-1.6f, Gesto::ACENA, cr, -2); naRua(1.8f, Gesto::NADA, cr, -3); }
    else { const float fx = x - q.p.x, fz = z - q.p.z, l = 600.f / std::max(1.f, std::hypot(fx, fz)); carros[0] = tr.spawnFuga(v.phys, g, ter, x, z, g.nearestNode(q.p.x + fx * l * 0.2f - fz * l, q.p.z + fz * l * 0.2f + fx * l)); if (carros[0] >= 0) carros[1] = tr.spawnPerseguidor(v.phys, g, ter, x, z, carros[0]); naRua(0, Gesto::ACENA, cr); }
    if (carros[0] < 0 || (qual == BATIDA && carros[1] < 0) || !calcada) { parar(v.phys, tr); return false; }
  }
  tipo = qual; t = 0; char b[140]; std::snprintf(b, sizeof b, CHEGA[qual], onde); if (!v.aviso[0] || v.avisoT <= 0.5f) v.avisar(b, 5.f); return true;
}

// ---------------------------------------------------------------- jogo
void EventosRua::update(float dt, const Quadro &q, Vivo &v, Traffic &tr, RoadGraph &g, const Terrain &ter, const Streamer &mapa) {
  baloes.update(dt);
  if (tipo == NENHUM) { if (!q.calmo || mapa.pending() > 0 || (espera -= dt) > 0) return; int qual = 1 + int(sorte() % 3u); if (sorte() % 2u) qual = v.hora >= 7.f && v.hora < 13.f ? FEIRA : v.hora >= 18.f && v.hora < 23.f ? SHOW : qual; espera = comecar(qual, q, v, tr, g, ter, mapa) ? cada : 3.f; return; }
  t += dt; const auto c0 = std::size_t(std::max(0, carros[0])); if (tipo == ASSALTO && carros[0] >= 0 && tr.act[c0] && etapa == 0) { x = tr.x[c0]; z = tr.z[c0]; } const Vector3 eu = q.dirigindo ? q.carro : q.p; const float d = distancia(eu, x, z);
  if (tipo == ASSALTO && etapa == 0) {
    if (carros[0] < 0 || !tr.act[c0] || !tr.cena[c0]) { parar(v.phys, tr); return; }
    if (tr.fis[c0] != Traffic::NA_FAIXA && q.dirigindo && d < 9.f) { etapa = 1; ++feitos; ++respeito; v.dinheiro += premioFuga; Som::dinheiro(false); char b[120]; std::snprintf(b, sizeof b, "Você parou o carro da fuga! Recompensa de %s", Hud::reais(premioFuga)); v.avisar(b, 5.f); v.salvar = true; tr.freio[c0] = true; t = 0; }
    else if (t > FUGA_ACABA || tr.fis[c0] != Traffic::NA_FAIXA) { etapa = 2; tr.freio[c0] = true; t = 0; if (d < 120.f) v.avisar("A polícia alcançou o carro da fuga", 4.f); }
  }
  if (tipo == BLITZ && etapa == 0 && q.dirigindo && d < 16.f && std::fabs(q.vel) > 2.f) {
    if (std::fabs(q.vel) * 3.6f > limite + 4.f) { etapa = 2; const float m = std::min(multa, std::max(0.f, v.dinheiro)); v.dinheiro -= m; char b[120]; std::snprintf(b, sizeof b, "Passou correndo na blitz: multa de %s", Hud::reais(m)); v.avisar(b, 5.f); Som::apito(); v.salvar = true; }
    else if (d < 9.f) { etapa = 1; ++feitos; ++respeito; v.avisar("Policial: \"Documento em dia. Boa viagem!\"", 4.f); } }
  if (tipo == SHOW) { const float k = std::clamp(1.f - d / 85.f, 0.f, 1.f); volume += (k * k * 0.55f - volume) * std::min(1.f, dt * 2.f); som.update(dt, volume, std::clamp(d / 110.f, 0.f, 0.8f)); }
  if (v.avisoT <= 0 && (tFala -= dt) <= 0) { tFala = 4.2f + 2.f * acaso(); const auto &F = falas[tipo]; if (n > 0 && !F.empty()) { int b = -1; const int de = int(sorte() % unsigned(n)); for (int k = 0; k < n && b < 0; ++k) { const int i = (de + k) % n; if (distancia(q.p, gente[std::size_t(i)].x, gente[std::size_t(i)].z) < 22.f && gente[std::size_t(i)].gesto != Gesto::CANTA) b = i; } if (b >= 0) { const Pessoa &p = gente[std::size_t(b)]; baloes.falar(3600 + b, F[std::size_t(sorte()) % F.size()].c_str(), p.x, p.y, p.z, 3.4f); } } }
  const bool acabou = tipo == FEIRA ? v.hora >= 14.f || v.hora < 6.f : tipo == SHOW ? v.hora < 17.f && v.hora >= 1.f : (etapa > 0 || t > 150.f); if (d > SOME + (tipo == ASSALTO ? 60.f : 0.f) || (acabou && t > 8.f && d > 90.f)) { parar(v.phys, tr); espera = std::max(espera, cada * (0.7f + 0.6f * acaso())); }
}
const char *EventosRua::dica(float px, float pz) const {
  if (tipo == NENHUM || etapa > 0) return nullptr; const float d = std::hypot(px - x, pz - z);
  if (tipo == BATIDA && n > 0 && std::hypot(px - gente[0].x, pz - gente[0].z) < 3.5f) return "acalmar os motoristas"; if (tipo == SHOW && d < 6.f) return "dar uma gorjeta à banda";
  if (tipo == FEIRA && n > 0 && std::hypot(px - gente[1].x, pz - gente[1].z) < 2.8f) return "comer um pastel"; return nullptr;
}
bool EventosRua::aperta(Vivo &v) {
  const Vector3 p = v.player.position(); if (!dica(p.x, p.z)) return false; char b[120];
  if (tipo == BATIDA) { etapa = 1; ++feitos; ++respeito; for (int k = 0; k < std::min(n, 2); ++k) gente[std::size_t(k)].gesto = Gesto::NADA; baloes.falar(3600, "Tem razão. O seguro resolve. Obrigado!", gente[0].x, gente[0].y, gente[0].z, 8.f); v.avisar("Você acalmou os dois. O guincho já vem", 4.f); tFala = 60.f; return true; }
  const float custo = tipo == FEIRA ? pastel : gorjeta; if (v.dinheiro < custo) { v.avisar("Dinheiro insuficiente.", 3.f); return true; } v.dinheiro -= custo; Som::dinheiro(false); v.salvar = true; ++feitos;
  if (tipo == FEIRA) { v.comer(35.f, 10.f); std::snprintf(b, sizeof b, "Pastel de feira quentinho: %s", Hud::reais(custo)); } else { ++respeito; etapa = 1; baloes.falar(3600, "Valeu, Jundiaí! Essa é para você!", gente[0].x, gente[0].y, gente[0].z, 8.f); std::snprintf(b, sizeof b, "A banda agradeceu a gorjeta de %s", Hud::reais(custo)); } v.avisar(b, 4.f); return true;
}
void EventosRua::desenhar(Multidao &md, Vector3 olho) const {
  if (tipo == NENHUM) return; const Matrix m = MatrixMultiply(MatrixRotateY(rumo), MatrixTranslate(x, y, z));
  if (tipo == FEIRA) DrawMesh(barracas, mat, m); else if (tipo == SHOW) DrawMesh(palco, mat, m); else if (tipo == BLITZ) DrawMesh(cones, mat, MatrixMultiply(MatrixTranslate(-1.15f, 0, -3.4f), m));
  if (!md.pronto()) return; const float r = float(GetTime()); md.comecar();
  for (int i = 0; i < n; ++i) { const Pessoa &p = gente[std::size_t(i)]; if (std::hypot(p.x - olho.x, p.z - olho.z) > 90.f) continue; const int q = p.genero < -1 ? md.indice(p.genero == -2 ? "tipo_policial_m" : "tipo_policial_f") : md.tipo(p.var, p.genero); float f = 0, sobe = 0; const auto c = Salas::pose(p.gesto, md, i, r + 0.37f * float(i), f, sobe); md.desenhar(q, c, f, p.x, p.y + sobe, p.z, p.yaw); }
  md.fim();
}
