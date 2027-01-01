#include "core/Dinheiro.hpp"
#include "game/Culto.hpp"
#include "game/PlacesIndex.hpp"
#include "raymath.h"
#include "render/Multidao.hpp"
#include "rlgl.h"
#include "world/Obra.hpp"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
constexpr const char *ETAPA[6] = {"fora", "chegada", "louvor", "oracao", "palavra", "fim"};
constexpr float AVISO_H = 0.5f; // h depois do fim em que as pessoas vão embora
}

bool Culto::carregar(const std::string &json, const std::string &som_) {
  pasta = som_; std::ifstream f(json); if (!f) return false; const auto j = nlohmann::json::parse(f, nullptr, false); if (j.is_discarded()) { TraceLog(LOG_WARNING, "RJ: igreja.json com erro de escrita"); return false; }
  nm = j.value("nome", nm); local = j.value("local", ""); av = j.value("aviso", ""); busca = j.value("procurar", busca); letras = j.value("letras", letras); ofertas = j.value("ofertas", std::vector<int>{5, 20, 50});
  if (j.contains("etapas")) { hChegada = j["etapas"].value("chegada", hChegada); kLouvor = j["etapas"].value("louvor", kLouvor); kOracao = j["etapas"].value("oracao", kOracao); }
  cultos.clear(); for (const auto &q : j["cultos"]) { Horario h; h.dias = 0; for (int d : q["dias"]) h.dias |= 1u << unsigned(d); h.ini = q["inicio"]; h.fim = q["fim"]; h.nome = q.value("nome", "Culto"); cultos.push_back(h); }
  for (int e = 1; e < 6; ++e) falas[std::size_t(e)] = j["falas"].value(ETAPA[e], std::vector<std::string>{});
  return !cultos.empty();
}

void Culto::criar(const Shader &mundo, Multidao *m) {
  md = m; mat = LoadMaterialDefault(); mat.shader = mundo; tela = LoadRenderTexture(480, 270); SetTextureFilter(tela.texture, TEXTURE_FILTER_BILINEAR);
  // fachada encostada no prédio: colunas claras, painel escuro com a cruz, portas de vidro, marquise e balizas que seguram os carros; frente para +z
  MeshData q; q.mat = Mat::LISO; q.param = -1; std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1}; Obra o{q, cv, ci, f, 0}; const Color claro{236, 230, 218, 255}, escuro{52, 56, 70, 255}, vidro{120, 168, 188, 255}, madeira{158, 112, 70, 255};
  // o vão da porta (2,0 × 2,15 m) é vazado: por ele se vê a igreja de verdade (render/Passagem)
  for (const float s : {-2.7f, 2.7f}) o.caixa(s, 0.10f, 1.7f, 0.12f, -0.4f, 6.4f, claro); o.caixa(0, 0.10f, 1.0f, 0.12f, 2.15f, 6.4f, claro); o.caixa(0, 0.10f, 1.0f, 0.12f, -0.4f, 0.05f, claro);
  o.caixa(0, 0.20f, 2.9f, 0.06f, 2.9f, 6.0f, escuro); for (const float s : {-4.2f, -2.95f, 2.95f, 4.2f}) o.caixa(s, 0.26f, 0.17f, 0.2f, -0.4f, 6.55f, madeira);
  o.caixa(0, 0.27f, 0.09f, 0.04f, 3.7f, 5.8f, Color{255, 240, 206, 255}); o.caixa(0, 0.27f, 0.62f, 0.04f, 4.95f, 5.13f, Color{255, 240, 206, 255});
  o.caixa(0, 0.24f, 2.1f, 0.05f, 2.35f, 2.45f, madeira); o.caixa(0, 0.24f, 1.5f, 0.04f, 2.15f, 2.35f, vidro); for (const float s : {-1.04f, 1.04f}) o.caixa(s, 0.24f, 0.04f, 0.05f, 0, 2.35f, madeira);
  o.caixa(0, 0.75f, 2.9f, 0.6f, 2.72f, 2.86f, escuro); o.caixa(0, 0.55f, 2.6f, 0.5f, -0.3f, 0.05f, Color{180, 172, 160, 255});
  for (const float s : {-3.6f, 3.6f}) { o.caixa(s, 0.75f, 0.42f, 0.3f, -0.3f, 0.5f, madeira); for (int k = 0; k < 5; ++k) o.caixa(s - 0.3f + 0.15f * float(k), 0.75f, 0.12f, 0.16f, 0.5f, 0.85f + 0.1f * float(k % 2), Color{70, (unsigned char)(122 + 8 * k), 66, 255}); }
  q.indexar(); fachada = q.upload();
  MeshData w; w.mat = Mat::LISO; w.param = -1; Obra b{w, cv, ci, f, 0}; b.caixa(0, 0.32f, 0.49f, 0.02f, 0.05f, 2.2f, vidro); for (const float s : {-0.47f, 0.47f}) b.caixa(s, 0.32f, 0.03f, 0.03f, 0.05f, 2.2f, claro); w.indexar(); folha = w.upload();
}
void Culto::descarregar() { if (fachada.vertexCount) UnloadMesh(fachada); fachada = Mesh{}; if (folha.vertexCount) UnloadMesh(folha); folha = Mesh{}; if (tela.id) UnloadRenderTexture(tela); tela = {}; som.fechar(); voz.fechar(); }

Culto::Etapa Culto::etapa(int dia, float hora, float *resta) const {
  const auto da = [&](float r, Etapa e) { if (resta) *resta = r; return e; };
  for (const Horario &h : cultos) if (noDia(h, dia)) {
    const float d = h.fim - h.ini, a = h.ini + d * kLouvor, b = a + d * kOracao;
    if (hora >= h.ini - hChegada && hora < h.ini) return da(h.ini - hora, CHEGADA); if (hora >= h.ini && hora < a) return da(a - hora, LOUVOR); if (hora >= a && hora < b) return da(b - hora, ORACAO);
    if (hora >= b && hora < h.fim) return da(h.fim - hora, PALAVRA); if (hora >= h.fim && hora < h.fim + AVISO_H) return da(h.fim + AVISO_H - hora, SAIDA);
  }
  return da(0, FECHADO);
}
void Culto::linhaHorario(int i, char *b, std::size_t n) const { const Horario &h = cultos[std::size_t(i)]; std::snprintf(b, n, "%02dh%02d · %s", int(h.ini), int(std::fmod(h.ini, 1.f) * 60.f + 0.5f), h.nome.c_str()); }
const char *Culto::proximo(int dia, float hora) const {
  int b = 0; float bd = 1e9f; for (int i = 0; i < int(cultos.size()); ++i) for (int d = 0; d < 7; ++d) if (const Horario &h = cultos[std::size_t(i)]; noDia(h, dia + d)) if (const float q = float(d) * 24.f + h.fim - hora; q > 0 && q < bd) { bd = q; b = i; }
  linhaHorario(b, txt, sizeof txt); return txt;
}

// ---------------------------------------------------------------- na rua
void Culto::achar(float px, float pz, float ancX, float ancZ, const PlacesIndex &idx, const Streamer &mapa, const RoadGraph &g, Physics &phys, Portas &portas) {
  if (fora) return;
  esperou += 1.f; Portas::Porta &p = portas.p[PORTA];
  if (!l.ok) {
    static float ax, az; float x, z;
    if (!procurou) { if (idx.porNome(lugarNoIndice, x, z)) { ax = x; az = z; procurou = true; TraceLog(LOG_INFO, "RJ: igreja: %s achado no mapa", local.c_str()); } else if (idx.finished() || esperou > 40.f) { ax = ancX - 62.f; az = ancZ + 74.f; procurou = true; TraceLog(LOG_INFO, "RJ: igreja: %s nao esta no mapa; criado perto do comeco", local.c_str()); } else return; l.x = ax; l.z = az; }
    if (std::hypot(ax - px, az - pz) > 170.f || !mapa.ready(ax, az)) return;
    Parede::Lugar q = Parede::insistir(ax, az, tentativas, 3.6f, mapa, g, phys); if (q.ok) for (int i = 1; i <= Ambientes::CASAS; ++i) if (portas.p[std::size_t(i)].ok && std::hypot(portas.p[std::size_t(i)].x - q.x, portas.p[std::size_t(i)].z - q.z) < 9.f) q.ok = false;
    if (!q.ok) return; l = q;
    JPH::StaticCompoundShapeSettings c; for (const float s : {-4.5f, -3.0f, 3.0f, 4.5f}) c.AddShape(JPH::Vec3(s, 0.4f, std::max(1.6f, l.calcada - 0.3f)), JPH::Quat::sIdentity(), new JPH::BoxShape(JPH::Vec3(0.1f, 0.5f, 0.1f))); // balizas na beira da calçada
    for (const float s : {-3.6f, 3.6f}) c.AddShape(JPH::Vec3(s, 0.3f, 0.75f), JPH::Quat::sIdentity(), new JPH::BoxShape(JPH::Vec3(0.42f, 0.5f, 0.3f)));
    if (auto r = c.Create(); r.IsValid()) corpos = phys.bodies().CreateAndAddBody(JPH::BodyCreationSettings(r.Get(), JPH::RVec3(l.x, l.y, l.z), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), l.yaw), JPH::EMotionType::Static, Layer::STATIC), JPH::EActivation::DontActivate);
  }
  p = {Planta::IGREJA, l.x + std::sin(l.yaw) * 0.9f, l.y, l.z + std::cos(l.yaw) * 0.9f, l.yaw, "", PORTA, true, true};
}

/** Gente que chega a pé pelos dois lados e do carro que parou na porta; entra e some lá dentro. */
void Culto::rua(float dt, float px, float pz, int dia, float hora) {
  if (!l.ok) return;
  perto = std::hypot(px - l.x, pz - l.z) < 70.f; if (!perto) { fa.fill(false); return; }
  const Etapa e = etapa(dia, hora); const float s = std::sin(l.yaw), c = std::cos(l.yaw), beira = std::max(1.4f, l.calcada - 0.6f);
  if ((e == CHEGADA || e == LOUVOR || e == SAIDA) && (tFora -= dt) <= 0) {
    tFora = e == CHEGADA ? 1.8f : 4.f; for (int i = 0; i < DE_FORA; ++i) if (const auto k = std::size_t(i); !fa[k]) {
      const bool sai = e == SAIDA; const int jeito = nFora++ % 3; const float u = sai ? 0.f : jeito == 0 ? 2.2f : jeito == 1 ? -16.f : 16.f, v = sai ? 0.7f : jeito == 0 ? beira + 0.9f : beira; // 0: desce do carro
      fx[k] = u; fz[k] = v; ff[k] = 0; fyaw[k] = 0; fm[k] = md ? md->tipo(nFora * 37 + 5) : 0; fa[k] = true; break;
    }
  }
  for (int i = 0; i < DE_FORA; ++i) if (const auto k = std::size_t(i); fa[k]) { // coordenadas da porta: x ao longo da rua, z para fora
    const bool sai = e == SAIDA; const float ax = sai ? (i % 2 ? 17.f : -17.f) : std::fabs(fx[k]) > 1.1f ? 0.f : fx[k] * 0.3f, az = sai ? (fz[k] < beira - 0.1f && std::fabs(fx[k]) < 1.f ? beira : fz[k]) : std::fabs(fx[k]) > 1.1f ? fz[k] : 0.5f;
    float dx = ax - fx[k], dz = az - fz[k]; if (sai && std::fabs(fx[k]) < 1.f && fz[k] < beira - 0.1f) dx = 0; const float d = std::hypot(dx, dz); if (d < 0.2f) { fa[k] = false; continue; }
    const float wx = l.x + c * fx[k] + s * fz[k], wz = l.z - s * fx[k] + c * fz[k], v = std::hypot(wx - px, wz - pz) < 0.9f ? 0.f : 1.35f; fx[k] += dx / d * v * dt; fz[k] += dz / d * v * dt; fyaw[k] = l.yaw + std::atan2(dx, dz); ff[k] += v * dt / (md ? md->passada(fm[k], Multidao::ANDAR) : 1.4f);
  }
}

void Culto::desenharRua(const Camera3D &cam, const Font &fonte, const Material &carro) {
  if (!l.ok || Vector3Distance(cam.position, {l.x, l.y, l.z}) > 160.f) return;
  const Matrix M = MatrixMultiply(MatrixRotateY(l.yaw), MatrixTranslate(l.x, l.y, l.z)); DrawMesh(fachada, mat, M); for (const float q : {-1.f, 1.f}) DrawMesh(folha, mat, MatrixMultiply(MatrixTranslate(q * (0.5f + 0.96f * aberta), 0, 0), M)); const float s = std::sin(l.yaw), c = std::cos(l.yaw);
  const auto placa = [&](const char *t, float y, float z, float tam, Color cor, float larg) { const Vector2 m = MeasureTextEx(fonte, t, 40, 0); const float e = std::min(tam / 40.f, larg / m.x); rlPushMatrix(); rlTranslatef(l.x + s * z, l.y + y, l.z + c * z); rlRotatef(l.yaw * RAD2DEG, 0, 1, 0); rlScalef(e, -e, e); DrawTextEx(fonte, t, {-m.x * 0.5f, -m.y * 0.5f}, 40, 0, cor); rlPopMatrix(); };
  if ((cam.position.x - l.x) * s + (cam.position.z - l.z) * c > 0) { rlDisableBackfaceCulling(); placa(nm.c_str(), 3.28f, 0.28f, 0.62f, Color{255, 246, 226, 255}, 5.2f); placa(local.c_str(), 2.79f, 1.37f, 0.24f, Color{255, 226, 170, 255}, 4.f); rlDrawRenderBatchActive(); rlEnableBackfaceCulling(); }
  if (!perto) return;
  { const CarSpec &q = carSpec(CarType::SUV); const float z = l.calcada + 1.5f + q.halfW; ModelosCarro::desenharParado(CarType::SUV, Color{186, 192, 202, 255}, carro, l.x + c * 2.4f + s * z, l.y - 0.1f, l.z - s * 2.4f + c * z, l.yaw + PI * 0.5f, Vector3Distance(cam.position, {l.x, l.y, l.z}) > 30.f); }
  if (!md || !md->pronto()) return; md->comecar();
  for (int i = 0; i < DE_FORA; ++i) if (const auto k = std::size_t(i); fa[k]) md->desenhar(fm[k], Multidao::ANDAR, ff[k], l.x + c * fx[k] + s * fz[k], l.y, l.z - s * fx[k] + c * fz[k], fyaw[k], -1);
  md->fim();
}

// ---------------------------------------------------------------- dentro
bool Culto::chamarFiel(Vivo &v, bool naPorta) {
  Salas &s = v.salas; for (int i = 0; i < int(s.de().postos.size()); ++i) if (s.de().postos[std::size_t(i)].papel == Papel::FIEL && s.livre(i)) { if (!naPorta) return s.nascer(i, Papel::FIEL, -1) >= 0; const Planta::Posto *p = s.lugar(Papel::PORTA_IGREJA); if (!p) return false; const int k = s.nascer(int(p - s.de().postos.data()), Papel::FIEL, -1); if (k < 0) return false; s.mandar(k, i); return true; }
  return false;
}
void Culto::lotar(Vivo &v, int q) { while (q-- > 0 && chamarFiel(v, false)) {} }

void Culto::entrou(Vivo &v) { if (v.salas.tipo() == Planta::IGREJA) v.avisar(av.c_str(), 6.f); }
void Culto::montou(Vivo &v) {
  if (v.salas.tipo() != Planta::IGREJA) return;
  v.salas.renomear(nm.c_str()); etapaAntes = -1; faixa = -1; gesto = 0; tFala = 3; tChega = 1; fala = 0; tTela = 0; const Etapa e = etapa(v.dia, v.hora);
  int banda = 0; for (int i = 0; i < int(v.salas.de().postos.size()); ++i) if (const auto p = v.salas.de().postos[std::size_t(i)].papel; p == Papel::RECEPCAO || (e != FECHADO && p >= Papel::CANTOR && p <= Papel::PREGADOR)) banda += v.salas.nascer(i, p, -1) >= 0;
  const int cabem = std::max(0, v.salas.limite() - banda); if (e == FECHADO) lotar(v, 3); else if (e == CHEGADA) lotar(v, cabem / 3); else if (e != SAIDA) lotar(v, cabem); else lotar(v, cabem / 2);
  gestos(v);
}
void Culto::saiu(Vivo &v) { if (gesto) { gesto = 0; v.player.clipeForcado = -1; v.player.gesto(0); } }
void Culto::desmontou(Vivo &v) { saiu(v); som.fechar(); voz.fechar(); tVolume = 0; }

/** Quem faz o quê em cada parte do culto. Cada pessoa tem um jeito próprio, que muda devagar. */
void Culto::gestos(Vivo &v) {
  Salas &s = v.salas; const Etapa e = Etapa(etapaAgora); const int giro = int(tempo / 9.f);
  for (int i = 0; i < Salas::N; ++i) { const auto k = std::size_t(i); if (!s.act[k]) continue; const int d = (i * 7 + giro * (1 + i % 3)) % 10; std::uint8_t g = Gesto::NADA;
    switch (s.papel[k]) {
    case Papel::RECEPCAO: g = e == CHEGADA || e == SAIDA ? (i % 2 ? Gesto::ACENA : Gesto::CONVERSA) : e == LOUVOR ? Gesto::UMA_MAO : e == ORACAO ? Gesto::ORA : Gesto::NADA; break;
    case Papel::CANTOR: g = e == LOUVOR ? Gesto::CANTA : e == ORACAO ? Gesto::ORA : Gesto::NADA; break;
    case Papel::VIOLAO: g = e == LOUVOR || e == CHEGADA ? Gesto::VIOLAO : Gesto::ORA; break;
    case Papel::TECLADO: g = e == PALAVRA || e == SAIDA ? Gesto::NADA : Gesto::TECLA; break; // o teclado acompanha a oração
    case Papel::BATERIA: g = e == LOUVOR ? Gesto::BATE : Gesto::SENTA; break;
    case Papel::PREGADOR: g = e == PALAVRA || e == SAIDA ? Gesto::FALA : e == ORACAO ? Gesto::ORA : e == LOUVOR ? Gesto::DUAS_MAOS : Gesto::NADA; break;
    case Papel::FIEL: g = e == LOUVOR ? (d < 4 ? Gesto::DUAS_MAOS : d < 7 ? Gesto::UMA_MAO : d < 9 ? Gesto::CANTA_PALMA : Gesto::ORA) : e == ORACAO ? (d < 3 ? Gesto::AJOELHA : d < 6 ? Gesto::ORA : d < 8 ? Gesto::DUAS_MAOS : Gesto::ORA_SENTADO) : e == FECHADO ? (i % 2 ? Gesto::ORA_SENTADO : Gesto::SENTA) : Gesto::SENTA; break;
    default: break;
    }
    s.gesto[k] = g;
  }
}

void Culto::falar(Vivo &v, int et, float dt) {
  if ((tFala -= dt) > 0) return; const auto &F = falas[std::size_t(et)]; if (F.empty()) { tFala = 5; return; }
  const int i = fala++ % int(F.size()); Salas &s = v.salas; int q = -1; const auto papel = et == CHEGADA ? Papel::RECEPCAO : et == LOUVOR ? Papel::CANTOR : Papel::PREGADOR;
  for (int k = 0, n = 0; k < Salas::N; ++k) if (s.act[std::size_t(k)] && s.papel[std::size_t(k)] == papel) { if (q < 0 || (et == CHEGADA && n == i % 3)) q = k; ++n; }
  tFala = et == LOUVOR ? 26.f : et == CHEGADA ? 5.f : 9.f; if (q < 0) return;
  const auto k = std::size_t(q); s.baloes.falar(q, F[std::size_t(i)].c_str(), s.x[k], s.y[k], s.z[k], 5.5f);
  char b[64]; std::snprintf(b, sizeof b, "culto_%s_%d.ogg", ETAPA[et], i + 1); voz.abrir(pasta.c_str(), b);
}

void Culto::update(float dt, FrameInput &in, Vivo &v) {
  if (v.salas.tipo() != Planta::IGREJA) { etapaAgora = etapa(v.dia, v.hora); return; }
  tempo += dt; float resta = 0; const Etapa e = etapa(v.dia, v.hora, &resta); etapaAgora = e; Salas &s = v.salas;
  if (e != etapaAntes) { // mudou a parte do culto
    if (etapaAntes == FECHADO && e != FECHADO) for (int i = 0; i < int(s.de().postos.size()); ++i) if (const auto p = s.de().postos[std::size_t(i)].papel; p >= Papel::CANTOR && p <= Papel::PREGADOR && s.livre(i)) s.nascer(i, p, -1);
    if (e == FECHADO) for (int i = 0; i < Salas::N; ++i) if (s.act[std::size_t(i)] && s.papel[std::size_t(i)] >= Papel::CANTOR && s.papel[std::size_t(i)] <= Papel::PREGADOR) s.tirar(i);
    if (e == CHEGADA || e == LOUVOR || e == SAIDA) faixa = -1; etapaAntes = e; fala = 0; tFala = 1.2f; tGesto = 0;
  }
  if ((tGesto -= dt) <= 0) { tGesto = 0.5f; gestos(v); }
  if ((e == CHEGADA || (e == LOUVOR && resta > 0.2f)) && (tChega -= dt) <= 0) { tChega = 2.4f; if (s.vivos() < s.limite()) chamarFiel(v, true); }
  if (e == SAIDA || e == FECHADO) { // vão embora, uns de cada vez
    const Planta::Posto *p = s.lugar(Papel::PORTA_IGREJA); int ficam = 0;
    if (p) for (int i = 0; i < Salas::N; ++i) { const auto k = std::size_t(i); if (!s.act[k] || s.papel[k] != Papel::FIEL) continue; if (e == FECHADO && ficam < 3 && s.estado[k] == Salas::FICA && std::hypot(s.x[k] - p->x, s.z[k] - p->z) > 1.f) { ++ficam; continue; }
      if (std::hypot(s.x[k] - p->x, s.z[k] - p->z) < 0.5f) s.tirar(i); else if (s.estado[k] == Salas::FICA && (tChega -= dt) <= 0) { tChega = 0.35f; s.mandar(i, int(p - s.de().postos.data())); } }
  }
  falar(v, e, dt);
  // música: três louvores seguidos; baixinho na oração; na palavra, silêncio
  const float alto = e == LOUVOR ? 0.62f : e == ORACAO ? 0.16f : e == CHEGADA ? 0.24f : e == SAIDA ? 0.3f : 0.f;
  if (alto > 0 && (!som.aberto() || som.acabou())) { char b[32]; std::snprintf(b, sizeof b, "gospel%d.ogg", ++faixa % 3 + 1); som.abrir(pasta.c_str(), b); }
  { // de fora, o louvor chega abafado pela porta e cresce para quem se aproxima
    const Vector3 j = v.player.position(); const float ate = v.salas.ativa() ? 1.f : 0.4f * std::max(0.f, 1.f - std::hypot(j.x - l.x, j.z - l.z) / 28.f); tVolume += (ate - tVolume) * std::min(1.f, dt * 4.f); }
  som.update(dt, tVolume * (voz.aberto() && !voz.acabou() ? alto * 0.45f : alto), 0); voz.update(dt, 0.95f * tVolume, 0); if (voz.acabou()) voz.fechar();
  if (gesto) { if (std::fabs(in.fwd) + std::fabs(in.side) > 0.3f) { gesto = 0; v.player.clipeForcado = -1; v.player.gesto(0); } in.fwd = in.side = 0; in.pular = false; }
}

bool Culto::acao(int a, Vivo &v) {
  if (v.salas.tipo() != Planta::IGREJA || !v.salas.ativa()) return false;
  if (gesto) { gesto = 0; v.player.clipeForcado = -1; v.player.gesto(0); return true; }
  if (a == AcaoSala::ORAR || a == AcaoSala::LOUVAR) { gesto = a == AcaoSala::ORAR ? Gesto::AJOELHA : Gesto::DUAS_MAOS; v.player.speed = 0; v.player.heading = v.salas.de().entradaYaw; v.camYaw = v.player.heading + PI + 0.5f; v.player.clipeForcado = Multidao::PARADO; v.player.gesto(gesto); v.avisar(a == AcaoSala::ORAR ? "Você está orando. Ande para levantar." : "Você está louvando. Ande para parar.", 4.f); return true; }
  if (a == AcaoSala::OFERTAR) {
    v.painel.abrir(P_OFERTA, "Ofertas", "A oferta é livre: dá quem quer, quanto quiser. Ela ajuda as famílias do bairro."); for (int i = 0; i < int(ofertas.size()) && i < 3; ++i) { char b[32]; std::snprintf(b, sizeof b, "Ofertar %s", Hud::reais(float(ofertas[std::size_t(i)]))); v.painel.botao(i + 1, b, v.dinheiro >= float(ofertas[std::size_t(i)])); } v.painel.botao(9, "Agora não"); return true;
  }
  return false;
}
void Culto::escolha(int op, Vivo &v) { v.painel.fechar(); if (op >= 1 && op <= int(ofertas.size())) { const int q = ofertas[std::size_t(op - 1)]; if (v.dinheiro >= float(q)) { v.dinheiro -= float(q); ofertado += q; v.salvar = true; v.avisar("Obrigado pela sua oferta. Deus abençoe!", 5.f); } } }

void Culto::telao(float dt, const Hud::Fontes &f, const Vivo &v) {
  if (v.salas.tipo() != Planta::IGREJA || (tTela -= dt) > 0) return;
  tTela = 0.2f; constexpr float W = 480, H = 270; const Etapa e = Etapa(etapaAgora); const auto meio = [&](const Font &fo, const char *t, float y, float s, Color c) { const float l0 = Hud::largura(fo, t, s); if (l0 > W - 30) s *= (W - 30) / l0; Hud::texto(fo, t, (W - Hud::largura(fo, t, s)) * 0.5f, y, s, c, false); };
  BeginTextureMode(tela); static constexpr Color A[6] = {{30, 38, 66, 255}, {66, 48, 92, 255}, {28, 52, 104, 255}, {52, 34, 70, 255}, {24, 58, 66, 255}, {74, 54, 40, 255}}, B[6] = {{70, 84, 130, 255}, {190, 120, 110, 255}, {134, 96, 176, 255}, {120, 84, 130, 255}, {60, 120, 120, 255}, {190, 140, 90, 255}};
  DrawRectangleGradientV(0, 0, int(W), int(H), A[e], B[e]); for (int i = 0; i < 7; ++i) DrawCircleGradient(Vector2{W * (0.08f + 0.14f * float(i)) + 14.f * std::sin(tempo * 0.4f + float(i)), H * (0.3f + 0.1f * float(i % 4))}, 46.f, Color{255, 255, 255, 26}, Color{255, 255, 255, 0});
  const Color branco{255, 250, 240, 255}; char b[96];
  switch (e) {
  case LOUVOR: if (!letras.empty()) { const int n = int(letras.size()), i = int(tempo / 5.5f) % n & ~1; meio(f.bold, letras[std::size_t(i)].c_str(), 98, 30, branco); meio(f.bold, letras[std::size_t((i + 1) % n)].c_str(), 140, 30, branco); } break;
  case ORACAO: meio(f.bold, "Oração", 96, 44, branco); meio(f.reg, "Feche os olhos, se quiser", 150, 22, branco); break;
  case PALAVRA: meio(f.reg, "Palavra", 70, 22, branco); meio(f.bold, "RECOMEÇO", 100, 48, branco); meio(f.reg, "cuidar do próximo é um jeito de adorar", 164, 20, branco); break;
  case SAIDA: meio(f.bold, "Vá em paz", 104, 44, branco); break;
  default: meio(f.bold, nm.c_str(), 84, 40, branco); std::snprintf(b, sizeof b, "%s %s", e == CHEGADA ? "começa em instantes:" : "próximo culto:", proximo(v.dia, v.hora)); meio(f.reg, b, 146, 21, branco); break;
  }
  EndTextureMode();
}
