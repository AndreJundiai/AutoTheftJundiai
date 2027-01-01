#include "core/Dinheiro.hpp"
#include "game/Cemiterio.hpp"
#include "audio/Som.hpp"
#include "game/PlacesIndex.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include "render/Formas.hpp"
#include "render/Multidao.hpp"
#include "world/Obra.hpp"
#include <cmath>
#include <cstdio>

void Cemiterio::criar(const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo; const Moldura f{0, 0, 1, 0, 0, 1};
  const auto faz = [&](Peca k, float m, const auto &monta) { MeshData q; q.mat = m; q.param = -1; std::vector<float> cv; std::vector<std::uint32_t> ci; Obra o{q, cv, ci, f, 0}; monta(o, q); q.indexar(); peca[k] = q.upload(); };
  const Color terra{104, 74, 50, 255}, escura{82, 58, 40, 255}, folha{66, 118, 52, 255};
  // cada cova: a lápide no pé da moldura (v = 0) e o corpo da cova para a frente (v de 0,3 a 2,3)
  const auto monte = [&](MeshData &q, float h, Color c) { Formas::bola(q, {0, 0, 1.3f}, 0.62f, h, 1.12f, c, 0.8f); for (int i = 0; i < 14; ++i) { const float a = 2.4f * float(i), r = 0.25f + 0.05f * float(i % 7); Formas::bola(q, {r * std::cos(a), h * 0.75f * (1.f - r), 1.3f + 1.7f * r * std::sin(a)}, 0.07f, 0.05f, 0.08f, i % 2 ? c : escura); } };
  faz(MONTE, Mat::LISO, [&](Obra &, MeshData &q) { monte(q, 0.42f, terra); });
  faz(MONTE_BAIXO, Mat::LISO, [&](Obra &, MeshData &q) { monte(q, 0.2f, Color{112, 88, 60, 255}); });
  faz(RELVA, Mat::LISO, [&](Obra &o, MeshData &q) { Formas::bola(q, {0, 0, 1.3f}, 0.6f, 0.09f, 1.1f, Color{88, 124, 62, 255}, 0.8f); for (int i = 0; i < 26; ++i) { const float a = 2.4f * float(i), r = 0.5f * std::sqrt(float(i) / 26.f); o.caixa(r * std::cos(a), 1.3f + 1.9f * r * std::sin(a), 0.012f, 0.03f, 0.04f, 0.17f + 0.05f * float(i % 3), i % 3 ? folha : Color{104, 142, 70, 255}); } });
  faz(ESTACA, Mat::LISO, [&](Obra &o, MeshData &) { o.caixa(0, 0, 0.035f, 0.03f, -0.2f, 0.95f, Color{124, 88, 54, 255}); o.caixa(0, 0.03f, 0.24f, 0.02f, 0.62f, 0.84f, Color{150, 110, 70, 255}); });
  const auto pedra = [&](Obra &o, Color c) { o.caixa(0, 0, 0.42f, 0.16f, -0.3f, 0.14f, escurecer(c, 0.8f)); o.caixa(0, 0, 0.34f, 0.08f, 0.14f, 0.86f, c); o.caixa(0, 0, 0.24f, 0.08f, 0.86f, 0.98f, c); o.caixa(0, 0.085f, 0.25f, 0.008f, 0.44f, 0.74f, escurecer(c, 0.62f)); };
  faz(LAPIDE, Mat::PEDRA, [&](Obra &o, MeshData &) { pedra(o, Color{206, 204, 198, 255}); });
  faz(LAPIDE_VELHA, Mat::PEDRA, [&](Obra &o, MeshData &q) { pedra(o, Color{142, 142, 128, 255}); q.mat = Mat::LISO; for (int i = 0; i < 9; ++i) Formas::bola(q, {-0.3f + 0.075f * float(i), 0.16f + 0.05f * float(i * 5 % 4), 0.09f}, 0.07f, 0.05f, 0.03f, Color{82, 104, 58, 255}); });
  const auto flores = [&](Obra &o, MeshData &q, const Color *c, Color caule, float alto) { for (int i = 0; i < 11; ++i) { const float a = 2.4f * float(i), r = 0.05f + 0.016f * float(i), x = r * std::cos(a), z = 0.52f + r * std::sin(a), h = alto + 0.03f * float(i % 3); o.caixa(x * 0.6f, 0.52f + (z - 0.52f) * 0.6f, 0.008f, 0.008f, 0.1f, 0.1f + h, caule); Formas::bola(q, {x, 0.12f + h, z}, 0.05f, 0.036f, 0.05f, c[i % 4]); } };
  static const Color VIVAS[4] = {{244, 240, 232, 255}, {236, 196, 72, 255}, {214, 120, 150, 255}, {250, 246, 240, 255}}, MORTAS[4] = {{134, 104, 66, 255}, {112, 84, 54, 255}, {150, 120, 78, 255}, {104, 80, 56, 255}};
  faz(FLORES, Mat::LISO, [&](Obra &o, MeshData &q) { flores(o, q, VIVAS, folha, 0.26f); }); faz(SECAS, Mat::LISO, [&](Obra &o, MeshData &q) { flores(o, q, MORTAS, Color{120, 100, 60, 255}, 0.1f); });
  faz(CAIXAO, Mat::LISO, [&](Obra &o, MeshData &q) { const Color m{112, 66, 38, 255}; for (const float v : {0.6f, 2.f}) o.caixa(0, v, 0.4f, 0.05f, 0, 0.5f, Color{70, 70, 74, 255}); o.caixa(0, 1.3f, 0.32f, 1.f, 0.5f, 0.82f, m); o.caixa(0, 1.3f, 0.35f, 1.03f, 0.82f, 0.9f, escurecer(m, 0.82f)); for (const float s : {-1.f, 1.f}) o.caixa(s * 0.34f, 1.3f, 0.015f, 0.75f, 0.62f, 0.66f, Color{206, 176, 96, 255});
    for (int i = 0; i < 13; ++i) Formas::bola(q, {-0.18f + 0.09f * float(i % 5), 0.95f, 0.95f + 0.06f * float(i)}, 0.07f, 0.05f, 0.07f, VIVAS[i % 4]); });
  faz(MEMORIAL, Mat::PEDRA, [&](Obra &o, MeshData &q) { o.caixa(0, 0, 1.5f, 0.5f, -0.4f, 0.22f, Color{150, 148, 144, 255}); o.caixa(0, 0, 1.15f, 0.16f, 0.22f, 1.75f, Color{196, 194, 188, 255}); q.mat = Mat::LISO; o.caixa(0, 0.17f, 0.95f, 0.01f, 0.6f, 1.55f, Color{70, 72, 78, 255}); });
}
void Cemiterio::descarregar() { for (Mesh &m : peca) if (m.vertexCount) { UnloadMesh(m); m = Mesh{}; } }

bool Cemiterio::onde(const PlacesIndex &idx, float &x, float &z) const { if (ok) { x = campo.x; z = campo.z; return true; } return lugarNoIndice >= 0 && idx.porNome(lugarNoIndice, x, z); }

Cemiterio::Fase Cemiterio::fase(const Quedas::Vitima &v, float relogio) {
  const float d = relogio / 24.f - float(v.dia + 1); return d < INICIO / 24.f ? ESPERA : d < COBRE / 24.f ? DESPEDIDA : d < 3.f ? TERRA : d < 7.f ? MURCHA : d < 15.f ? PEDRA : d < 30.f ? GRAMA : ANTIGA;
}
const char *Cemiterio::tempo(Fase f) {
  switch (f) {
  case DESPEDIDA: return "Hoje é o dia da despedida.";
  case TERRA: return "A terra ainda está fofa, e as flores são de ontem.";
  case MURCHA: return "As flores murcharam. A terra começa a assentar.";
  case PEDRA: return "A lápide chegou. Debaixo da terra, o corpo se desfaz no tempo dele, e o lugar fica quieto.";
  case GRAMA: return "A grama cobriu tudo. O que era corpo vai virando terra, sem pressa.";
  case ANTIGA: return "O corpo já voltou à terra. A pedra escureceu, e o nome continua aqui.";
  default: return "";
  }
}

void Cemiterio::update(float dt, Vivo &v, const Streamer &mapa, const PlacesIndex &idx, const Quedas &q, bool fora) {
  t += dt; perto = -1; if (tSilencio > 0) tSilencio -= dt; if (fora) return;
  const Vector3 p = v.player.position(); if (!ok) { if ((tProcura -= dt) > 0) return; tProcura = 1.f; float x, z; if (!onde(idx, x, z) || std::hypot(x - p.x, z - p.z) > 1200.f || !mapa.campoSanto(x, z, 900.f, campo)) return; ok = true; }
  const float d2 = (p.x - campo.x) * (p.x - campo.x) + (p.z - campo.z) * (p.z - campo.z); if (d2 > PAZ * PAZ) { avisou = false; return; }
  if (!avisou && v.avisoT <= 0 && q.mortos() > 0) { avisou = true; v.avisar("Aqui descansam as vítimas das quedas. Lugar de silêncio e respeito.", 5.f); }
  if (v.player.visible && !v.salas.ativa()) { float m = 1.9f; const float relogio = v.relogio(); for (int i = 0; i < q.mortos() && i < CampoSanto::COLUNAS * campo.linhas; ++i) { if (fase(q.vitima(i), relogio) == ESPERA) continue; float x, z; campo.cova(i, x, z); x += std::sin(campo.yaw) * 1.2f; z += std::cos(campo.yaw) * 1.2f; if (const float d = std::hypot(x - p.x, z - p.z); d < m) { m = d; perto = i; } } }
}
bool Cemiterio::aperta(Vivo &v, const Quedas &q) {
  if (perto < 0) return false; lida = perto; const Quedas::Vitima &w = q.vitima(lida); const Quedas::Pessoa &g = q.pessoa(w); const Fase f = fase(w, v.relogio()); char b[420], c[64]; const int dias = std::max(0, v.dia - w.dia - 1);
  if (dias == 0) std::snprintf(c, sizeof c, "sepultamento hoje"); else std::snprintf(c, sizeof c, "sepultado há %d dia%s", dias, dias > 1 ? "s" : "");
  std::snprintf(b, sizeof b, "%d anos · %s\n\"%s\"\n%s", g.idade, dias == 0 ? c : dias > 1 ? TextFormat("aqui há %d dias", dias) : "aqui há 1 dia", g.frase.c_str(), tempo(f));
  v.painel.abrir(PAINEL, g.nome.c_str(), b); const bool tem = w.flores >= 0 && v.dia - w.flores < 2; std::snprintf(b, sizeof b, tem ? "As suas flores estão aqui" : "Deixar flores · %s", Hud::reais(q.precoFlores)); v.painel.botao(1, b, !tem && v.dinheiro >= q.precoFlores); v.painel.botao(2, "Ficar em silêncio"); return true;
}
void Cemiterio::escolha(int op, Vivo &v, Quedas &q) {
  v.painel.fechar(); if (lida < 0 || lida >= q.mortos()) return; char b[140]; const char *nome = q.pessoa(q.vitima(lida)).nome.c_str();
  if (op == 1 && v.dinheiro >= q.precoFlores) { v.dinheiro -= q.precoFlores; q.florir(lida, v.dia); v.salvar = true; std::snprintf(b, sizeof b, "Você deixou flores para %s.", nome); v.avisar(b, 4.f); }
  else if (op == 2) { tSilencio = 6.f; std::snprintf(b, sizeof b, "Um minuto de silêncio por %s.", nome); v.avisar(b, 5.f); }
}

void Cemiterio::desenhar(Vector3 cam, const Quedas &q, float relogio, Multidao &md) const {
  if (!ok || !q.mortos() || std::hypot(cam.x - campo.x, cam.z - campo.z) > 170.f) return;
  const float s = std::sin(campo.yaw), c = std::cos(campo.yaw); const auto poe = [&](Peca k, float x, float y, float z) { DrawMesh(peca[k], mat, MatrixMultiply(MatrixRotateY(campo.yaw), MatrixTranslate(x, y, z))); };
  const auto chao = [&](float x, float z) { return md.chao ? md.chao(md.chaoUd, x, z) : 0.f; }; const int cabem = CampoSanto::COLUNAS * campo.linhas, dia = int(relogio / 24.f); const float hora = relogio - 24.f * float(dia); int velando = -1;
  for (int i = 0; i < q.mortos() && i < cabem; ++i) {
    const Quedas::Vitima &w = q.vitima(i); const Fase f = fase(w, relogio); if (f == ESPERA) continue; float x, z; campo.cova(i, x, z); const float y = chao(x + s * 1.2f, z + c * 1.2f);
    if (relogio < float(w.dia + 1) * 24.f + FIM && velando < 0) velando = i;
    if (f == DESPEDIDA) { poe(CAIXAO, x, y, z); continue; }
    poe(f <= MURCHA ? (f == TERRA ? MONTE : MONTE_BAIXO) : f == PEDRA ? MONTE_BAIXO : RELVA, x, y, z); poe(f <= MURCHA ? ESTACA : f == ANTIGA ? LAPIDE_VELHA : LAPIDE, x, y, z);
    const int idade = w.flores >= 0 ? dia - w.flores : 99; if (idade < 2 || f == TERRA) poe(FLORES, x, y, z); else if (idade < 6 || f == MURCHA) poe(SECAS, x, y, z);
  }
  { const float v = float(campo.linhas) * 0.5f * CampoSanto::FUNDO + 1.4f, x = campo.x - s * v, z = campo.z - c * v; poe(MEMORIAL, x, chao(x, z), z); } // na cabeceira da quadra
  if (velando >= 0 && hora >= INICIO && hora < FIM) { // a despedida: adultos parados, de cabeça baixa
    float x, z; campo.cova(velando, x, z); x += s * 1.3f; z += c * 1.3f;
    static constexpr float U[8] = {-1.5f, -1.7f, -1.5f, 1.5f, 1.7f, 1.5f, -0.6f, 0.6f}, V[8] = {-1.f, 0.f, 1.f, -1.f, 0.05f, 1.f, 2.1f, 2.2f};
    for (int i = 0; i < 8; ++i) { const float px = x + c * U[i] + s * V[i], pz = z - s * U[i] + c * V[i]; md.cabisbaixo = 0.38f; md.pega = Multidao::MAOS_JUNTAS; md.desenhar(md.tipo(311 + 7 * i + velando, i % 2), Multidao::PARADO, std::fmod(t / 3.2f + 0.13f * float(i), 1.f), px, chao(px, pz), pz, std::atan2(x - px, z - pz)); }
  }
}

void Cemiterio::hud(const Hud::Fontes &f, float W, float H, const Quedas &q) const {
  if (tSilencio > 0 && lida >= 0 && lida < q.mortos()) { const float a = std::fmin(1.f, std::fmin(tSilencio, 6.f - tSilencio)); DrawRectangle(0, 0, int(W) + 1, int(H) + 1, Color{0, 0, 0, (unsigned char)(120.f * std::fmax(0.f, a))}); Hud::textoCentro(f.reg, q.pessoa(q.vitima(lida)).nome.c_str(), W * 0.5f, H * 0.42f, 24, Color{236, 236, 240, (unsigned char)(255.f * std::fmax(0.f, a))}); }
}
