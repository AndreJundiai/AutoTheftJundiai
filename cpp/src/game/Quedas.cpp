#include "game/Quedas.hpp"
#include "ai/RoadGraph.hpp"
#include "audio/Som.hpp"
#include "core/Log.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include "world/Explosoes.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>

bool Quedas::carregar(const std::string &arq) {
  std::ifstream f(arq); if (!f) return false; const auto j = nlohmann::json::parse(f, nullptr, false); if (!j.is_object() || !j.contains("vitimas") || !j["vitimas"].is_array()) return false;
  if (const auto p = j.find("prejuizo"); p != j.end() && p->is_object()) { porM2 = p->value("porM2", porM2); minimo = p->value("minimo", minimo); maximo = std::max(minimo, p->value("maximo", maximo)); precoAviao = p->value("aviao", precoAviao); precoHeli = p->value("helicoptero", precoHeli); custoConserto = p->value("conserto", custoConserto); }
  vidaDepois = std::clamp(j.value("vida", vidaDepois), 1.f, 100.f); precoFlores = j.value("flores", precoFlores); gente.clear(); cemit.clear();
  for (const auto &q : j["vitimas"]) if (const int i = q.value("idade", 0); i >= 18) gente.push_back({q.value("nome", ""), q.value("frase", ""), i}); // só adultos
  if (const auto c = j.find("cemiterio"); c != j.end()) for (const auto &q : *c) cemit.push_back(q.get<std::string>());
  return int(gente.size()) >= VITIMAS;
}
int Quedas::codigo(const std::string &c) { if (c.empty()) return 0; std::uint32_t h = 2166136261u; for (const char k : c) h = (h ^ std::uint8_t(k)) * 16777619u; return 1 + int(h % 65000u); }

float Quedas::conserto(Vivo &v, float &divida) const { const float p = std::min(custoConserto, std::max(0.f, v.dinheiro)); v.dinheiro -= p; divida += custoConserto - p; return custoConserto; }

Quedas::Resultado Quedas::cair(const Choque &c, Vivo &v, float &divida, Streamer &mapa, const RoadGraph &ruas) {
  Resultado r; const float fx = std::sin(c.rumo), fz = std::cos(c.rumo); Queda q; q.dia = v.dia; q.cidade = codigo(cidadeAgora); q.heli = c.heli; q.x = c.onde.x; q.z = c.onde.z; nFoco = 0;
  if (n == MAX) { // sem lugar na lista: sai a marca mais velha que não derrubou nada
    int s = -1; for (int i = 0; i < n && s < 0; ++i) if (q_[std::size_t(i)].nPredios == 0) s = i;
    if (s >= 0) { for (int i = s; i + 1 < n; ++i) q_[std::size_t(i)] = q_[std::size_t(i + 1)]; --n; }
  }
  // o prédio atingido e, no embalo do avião, as casas logo adiante
  const int alcance = n < MAX && c.parede ? c.heli ? 1 : PREDIOS : 0;
  for (int k = 0; k < alcance; ++k) {
    const float d = float(k) * 13.f, x = c.onde.x + fx * d, z = c.onde.z + fz * d; const PredioAlvo *a = mapa.predioPerto(x, z, k ? 3.f : 5.f); if (!a) { if (k == 0) break; continue; }
    bool firme = a->firme || a->area > 6000.f; for (int i = 0; i < nPoupa; ++i) firme |= std::hypot(poupa[std::size_t(i)].x - a->ponto.x, poupa[std::size_t(i)].y - a->ponto.y) < 26.f;
    if (firme) { if (k == 0) { r.aguentou = true; break; } continue; }
    if (k && (a->andares > 2 || a->area > 450.f)) continue;
    const PredioAlvo b = *a; mapa.derrubar(b.ponto); q.predio[std::size_t(q.nPredios++)] = b.ponto; r.prejuizo += std::clamp(b.area * float(b.andares) * porM2, minimo, maximo);
    q.vitimas += b.andares <= 1 ? (n + k) % 2 == 0 : b.andares <= 3 ? 1 : 2; foco[std::size_t(nFoco++)] = {b.ponto.x, mapa.height(b.ponto.x, b.ponto.y) + 1.2f, b.ponto.y};
  }
  if (!nFoco) foco[std::size_t(nFoco++)] = {c.onde.x, mapa.height(c.onde.x, c.onde.z) + 0.4f, c.onde.z};
  r.predios = q.nPredios; if (!c.dele) r.prejuizo += c.heli ? precoHeli : precoAviao; // a que era dele já foi embora: não se cobra de novo
  q.vitimas = q.cidade == 0 ? std::min(q.vitimas, VITIMAS - nV) : 0; for (int k = 0; k < q.vitimas; ++k) { vit[std::size_t(nV)] = {nV, v.dia, -1}; ++nV; } // de outra cidade, a despedida é lá
  r.vitimas = q.vitimas; r.pago = std::min(r.prejuizo, std::max(0.f, v.dinheiro)); v.dinheiro -= r.pago; r.divida = r.prejuizo - r.pago; divida += r.divida;
  q.prejuizo = r.prejuizo + (c.dele ? (c.heli ? precoHeli : precoAviao) : 0.f); soma += q.prejuizo; if (n < MAX) q_[std::size_t(n++)] = q;
  tFogo = 45.f; tPo = 0; estouros = 0;
  // o milagre: ele aparece na calçada mais perto que não esteja dentro nem colada num prédio
  float bx = c.onde.x - fx * 9.f, bz = c.onde.z - fz * 9.f; bool achou = false;
  for (int k = 0; k < 24 && !achou; ++k) { const float a = c.rumo + PI + (k % 2 ? 1.f : -1.f) * 0.5f * float((k + 1) / 2), d = 12.f + 3.f * float(k / 6), qx = c.onde.x + std::sin(a) * d, qz = c.onde.z + std::cos(a) * d; float x, z, rumo; if (ruas.naCalcada(qx, qz, 16.f, x, z, rumo) && !mapa.predioPerto(x, z, 0.6f) && !mapa.naAgua(x, z) && std::hypot(x - c.onde.x, z - c.onde.z) > 7.f) { bx = x; bz = z; achou = true; } }
  if (!achou) for (int k = 0; k < 16; ++k) { const float a = c.rumo + PI + 0.39f * float(k), d = 12.f + 2.f * float(k / 4), x = c.onde.x + std::sin(a) * d, z = c.onde.z + std::cos(a) * d; if (!mapa.predioPerto(x, z, 1.f)) { bx = x; bz = z; break; } }
  v.player.teleport(JPH::RVec3(bx, mapa.height(bx, bz) + ruas.elevacao(bx, bz) + 0.4f, bz)); v.player.heading = std::atan2(c.onde.x - bx, c.onde.z - bz); v.camYaw = v.player.heading + PI; v.vida = std::min(v.vida, vidaDepois);
  v.noticias.anotar(Noticiario::QUEDA); v.salvar = true;
  Log::info("RJ: queda de %s: %d predio(s), %d vitima(s), prejuizo %.0f (pago %.0f)%s", c.heli ? "helicoptero" : "aviao", r.predios, r.vitimas, double(q.prejuizo), double(r.pago), r.aguentou ? ", a estrutura aguentou" : "");
  return r;
}

float Quedas::update(float dt, Vector3 j, const Streamer &mapa, Explosoes &efeito) {
  if (tFogo <= 0) return 0; const float t = 45.f - tFogo; tFogo -= dt; float treme = 0;
  const float perto = std::clamp(1.f - Vector3Distance(foco[0], j) / 260.f, 0.f, 1.f);
  if (estouros < nFoco && t >= 0.35f * float(estouros)) { efeito.explodir(foco[std::size_t(estouros)]); Som::explosao(perto, 0); treme = 16.f * perto; ++estouros; }
  if ((mapa.refazendo() || t < 3.5f) && (tPo -= dt) <= 0) { tPo = 0.35f; const int k = int(t * 3.f); Vector3 p = foco[std::size_t(k % nFoco)]; p.x += 5.f * std::sin(float(k) * 2.4f); p.z += 5.f * std::cos(float(k) * 2.4f); efeito.rocha(p); treme = std::max(treme, 2.5f * perto); } // poeira até o prédio vir abaixo
  for (int k = 0; k < nFoco && k < 3; ++k) efeito.fogo(900 + k, foco[std::size_t(k)]);
  return treme;
}
std::vector<Vector2> Quedas::ruinas(const std::string &cidade) const {
  const int c = codigo(cidade); std::vector<Vector2> r; for (int i = 0; i < n; ++i) if (const Queda &q = q_[std::size_t(i)]; q.cidade == 0 || q.cidade == c) for (int k = 0; k < q.nPredios; ++k) r.push_back(q.predio[std::size_t(k)]); return r;
}
int Quedas::aoLado(float x, float z) const {
  const int c = codigo(cidadeAgora); for (int i = n - 1; i >= 0; --i) if (const Queda &q = q_[std::size_t(i)]; q.cidade == c) for (int k = 0; k < q.nPredios; ++k) if (std::hypot(q.predio[std::size_t(k)].x - x, q.predio[std::size_t(k)].y - z) < 16.f) return q.dia; return -1;
}

// "soma;dia,cidade,vitimas,heli,prejuizo,x,z[,px,pz]…;…|quem,dia,flores;…"
std::string Quedas::salvo() const {
  if (!n && !nV) return {}; char b[96]; std::snprintf(b, sizeof b, "%.0f", double(soma)); std::string s = b;
  for (int i = 0; i < n; ++i) { const Queda &q = q_[std::size_t(i)]; std::snprintf(b, sizeof b, ";%d,%d,%d,%d,%.0f,%.0f,%.0f", q.dia, q.cidade, q.vitimas, int(q.heli), double(q.prejuizo), double(q.x), double(q.z)); s += b; for (int k = 0; k < q.nPredios; ++k) { std::snprintf(b, sizeof b, ",%.1f,%.1f", double(q.predio[std::size_t(k)].x), double(q.predio[std::size_t(k)].y)); s += b; } }
  s += '|'; for (int i = 0; i < nV; ++i) { const Vitima &q = vit[std::size_t(i)]; std::snprintf(b, sizeof b, "%s%d,%d,%d", i ? ";" : "", q.quem, q.dia, q.flores); s += b; } return s;
}
void Quedas::abrir(const std::string &s) {
  zerar(); if (s.empty()) return; const char *p = s.c_str(), *barra = std::strchr(p, '|'); soma = std::max(0.f, float(std::atof(p)));
  while ((p = std::strchr(p, ';')) != nullptr && (!barra || p < barra) && n < MAX) {
    ++p; float v[7 + 2 * PREDIOS]{}; int k = 0; for (const char *q = p; k < 7 + 2 * PREDIOS;) { char *f; const float a = std::strtof(q, &f); if (f == q) break; v[std::size_t(k++)] = a; if (*f != ',') break; q = f + 1; } if (k < 7) continue;
    Queda q; q.dia = int(v[0]); q.cidade = int(v[1]); q.vitimas = int(v[2]); q.heli = v[3] > 0.5f; q.prejuizo = v[4]; q.x = v[5]; q.z = v[6]; for (int i = 7; i + 1 < k; i += 2) q.predio[std::size_t(q.nPredios++)] = {v[std::size_t(i)], v[std::size_t(i + 1)]}; q_[std::size_t(n++)] = q;
  }
  for (p = barra ? barra + 1 : nullptr; p && *p && nV < VITIMAS;) { Vitima q; if (std::sscanf(p, "%d,%d,%d", &q.quem, &q.dia, &q.flores) != 3 || q.quem < 0) break; vit[std::size_t(nV++)] = q; p = std::strchr(p, ';'); if (p) ++p; }
}
