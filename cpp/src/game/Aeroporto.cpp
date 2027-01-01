#include "core/Dinheiro.hpp"
#include "game/Aeroporto.hpp"
#include "game/PlacesIndex.hpp"
#include "raymath.h"
#include "render/Aeronaves.hpp"
#include "rlgl.h"
#include "viagem/CityGenerator.hpp"
#include "viagem/TravelManager.hpp"
#include "world/Obra.hpp"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
enum Fala : int { GUICHE, VIGIA, ATRASADO, FALA_MALA, ANUNCIO };
constexpr Color MALAS[3] = {{168, 58, 50, 255}, {44, 82, 140, 255}, {58, 116, 84, 255}}; constexpr const char *COR_MALA[3] = {"vermelha", "azul", "verde"};
/** Veículos parados na frente do terminal: tipo, cor e distância da porta ao longo da rua. */
struct Parado { CarType t; Color c; float u; };
constexpr std::array<Parado, 6> PARADOS{{{CarType::TAXI, {238, 238, 232, 255}, -8.5f}, {CarType::TAXI, {238, 238, 232, 255}, -14.5f}, {CarType::ONIBUS, {226, 230, 234, 255}, 11.f}, {CarType::SEDAN, {120, 32, 38, 255}, 20.5f}, {CarType::HATCH, {196, 200, 206, 255}, 26.f}, {CarType::SUV, {40, 52, 70, 255}, -20.8f}}};
enum Botao : int { B_CIDADES = 90, B_VOLTAR }; // no painel do balcão, além dos voos daqui (1..)
constexpr float ESTEIRA_U = -8.6f, ESTEIRA_V = 18.f, MEIO_V = 3.3f, RAIO = 0.8f; // a mesma de world/PlantaTerminal
Vector3 daSala(const Salas &s, float u, float y, float v) { return s.ponto(u, v, y); }
}

bool Aeroporto::carregar(const std::string &json) {
  std::ifstream f(json); if (!f) return false; const auto j = nlohmann::json::parse(f, nullptr, false); if (j.is_discarded()) { TraceLog(LOG_WARNING, "RJ: aeroporto.json com erro de escrita"); return false; }
  nm = j.value("nome", nm); missaoAviao = j.value("missao_aviao", std::string()); busca = j.value("procurar", busca); outros = j.value("outros_voos", outros); cargaLugares = j.value("cargas", cargaLugares); cada = std::max(5, j.value("voos_a_cada_min", 30));
  for (const auto &q : j["destinos"]) { Destino d; d.lugar = q.value("lugar", ""); d.nome = q.value("nome", ""); d.preco = q.value("preco", 80.f); d.horas = q.value("horas", 0.5f); destinos.push_back(d); }
  const auto &p = j["precos"]; pAviao = p.value("aviao", pAviao); pHeli = p.value("helicoptero", pHeli); pAula = p.value("aula", pAula); aulasGratis = p.value("aulas_gratis", aulasGratis); pLanche = p.value("lanche", pLanche); pSuco = p.value("suco", pSuco); pCamiseta = p.value("camiseta", pCamiseta);
  const auto &g = j["pagos"]; gMala = g.value("mala", gMala); gBonus = g.value("bonus_malas", gBonus); gCarga = g.value("carga", gCarga);
  constexpr const char *N[5] = {"guiche", "vigia", "atrasado", "mala", "anuncio"}; for (std::size_t k = 0; k < 5; ++k) falas[k] = j["falas"].value(N[k], std::vector<std::string>{});
  nmDaqui = nm; return !destinos.empty();
}

void Aeroporto::criar(const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo; tela = LoadRenderTexture(512, 224); SetTextureFilter(tela.texture, TEXTURE_FILTER_BILINEAR); campo.criar(mundo);
  { Image im = GenImageGradientRadial(64, 64, 0.f, WHITE, Color{255, 255, 255, 0}); fofo = LoadTextureFromImage(im); UnloadImage(im); SetTextureFilter(fofo, TEXTURE_FILTER_BILINEAR); }
  std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1};
  { MeshData q; q.param = -1; Obra o{q, cv, ci, f, 0}; const Color claro{226, 230, 233, 255}, azul{36, 84, 138, 255}, vidro{120, 168, 188, 255}, metal{150, 156, 162, 255};
    for (const float s : {-3.f, 3.f}) o.caixa(s, 0.10f, 1.6f, 0.12f, -0.4f, 5.4f, claro); o.caixa(0, 0.10f, 1.4f, 0.12f, 2.15f, 5.4f, claro); o.caixa(0, 0.10f, 1.4f, 0.12f, -0.4f, 0.05f, claro); /* o vão de 2,8 × 2,15 m é vazado */ o.caixa(0, 0.22f, 4.6f, 0.06f, 3.5f, 5.0f, azul); for (const float s : {-1.f, 1.f}) { o.caixa(s * 3.0f, 0.22f, 1.35f, 0.05f, 0.5f, 2.9f, vidro); o.caixa(s * 1.5f, 0.26f, 0.06f, 0.06f, 0, 3.f, metal); }
    o.caixa(0, 1.2f, 4.8f, 1.1f, 3.05f, 3.25f, metal); for (const float s : {-4.2f, 4.2f}) o.caixa(s, 2.0f, 0.09f, 0.09f, -0.4f, 3.05f, metal); q.param = -2; for (const float s : {-2.6f, 0.f, 2.6f}) o.caixa(s, 1.2f, 0.5f, 0.12f, 3.0f, 3.05f, Color{255, 250, 232, 255}); q.indexar(); fachada = q.upload();
    MeshData w; w.param = -1; Obra b{w, cv, ci, f, 0}; b.caixa(0, 0.38f, 0.69f, 0.02f, 0.05f, 2.2f, vidro); for (const float s : {-0.67f, 0.67f}) b.caixa(s, 0.38f, 0.03f, 0.03f, 0.05f, 2.2f, metal); w.indexar(); folha = w.upload(); }
  for (int k = 0; k < 3; ++k) { MeshData q; q.param = -1; q.mat = Mat::INTERIOR; Obra o{q, cv, ci, f, 0}; o.caixa(0, 0, 0.22f, 0.13f, 0.04f, 0.58f, MALAS[k]); o.caixa(0, 0, 0.225f, 0.02f, 0.05f, 0.57f, escurecer(MALAS[k], 0.6f)); for (const float s : {-0.12f, 0.12f}) o.caixa(s, -0.1f, 0.012f, 0.012f, 0.58f, 0.86f, Color{120, 124, 130, 255}); o.caixa(0, -0.1f, 0.13f, 0.016f, 0.85f, 0.88f, Color{40, 40, 44, 255}); for (const float s : {-0.17f, 0.17f}) o.caixa(s, 0, 0.03f, 0.1f, 0, 0.05f, Color{30, 30, 32, 255}); malinha[k] = q.upload(); }
}
void Aeroporto::descarregar(Physics &phys) { if (fofo.id) UnloadTexture(fofo); fofo = {}; campo.descarregar(phys); if (fachada.vertexCount) UnloadMesh(fachada); fachada = Mesh{}; if (folha.vertexCount) UnloadMesh(folha); folha = Mesh{}; for (Mesh &m : malinha) { if (m.vertexCount) UnloadMesh(m); m = Mesh{}; } if (tela.id) UnloadRenderTexture(tela); tela = {}; }

// ---------------------------------------------------------------- na rua
void Aeroporto::achar(float px, float pz, float ancX, float ancZ, const PlacesIndex &idx, const Streamer &mapa, const RoadGraph &g, Physics &phys, Portas &portas) {
  esperou += 1.f; for (Destino &d : destinos) if (d.guia == -1 && !d.lugar.empty()) d.guia = -2;
  if (procurou) campo.procurar(px, pz, idx.pista(), ax, az, mapa, phys);
  if (!l.ok) {
    if (!procurou) { if (idx.porNome(lugarNoIndice, ax, az)) { procurou = true; TraceLog(LOG_INFO, "RJ: aeroporto: achado no mapa"); } else if (idx.finished()) { ax = ancX + 88.f; az = ancZ - 96.f; procurou = true; TraceLog(LOG_INFO, "RJ: aeroporto: nao esta no mapa; terminal criado perto do comeco, sem pista"); } else return; l.x = ax; l.z = az; }
    if (std::hypot(ax - px, az - pz) > 170.f || !mapa.ready(ax, az)) return; const Parede::Lugar q = Parede::insistir(ax, az, tentativas, 3.8f, mapa, g, phys); if (!q.ok) return; l = q;
    for (std::size_t k = 0; k < PARADOS.size(); ++k) { // carro parado não pode fechar a porta de uma loja vizinha
      const CarSpec &e = carSpec(PARADOS[k].t); const float z = l.calcada + 1.5f + e.halfW, x0 = l.x + std::cos(l.yaw) * PARADOS[k].u + std::sin(l.yaw) * z, z0 = l.z - std::sin(l.yaw) * PARADOS[k].u + std::cos(l.yaw) * z;
      semVaga[k] = false; mapa.forEachInterior([&](const InteriorInfo &in) { semVaga[k] = semVaga[k] || std::hypot(in.portaX - x0, in.portaZ - z0) < e.halfL + 2.5f || std::hypot(in.foraX - x0, in.foraZ - z0) < e.halfL + 1.5f; });
    }
    JPH::StaticCompoundShapeSettings c; int nC = 0; for (std::size_t k = 0; k < PARADOS.size(); ++k) if (!semVaga[k]) { const Parado &p = PARADOS[k]; const CarSpec &s = carSpec(p.t); ++nC; c.AddShape(JPH::Vec3(p.u, 1.0f, l.calcada + 1.5f + s.halfW), JPH::Quat::sIdentity(), new JPH::BoxShape(JPH::Vec3(s.halfL, 0.9f, s.halfW))); }
    if (auto r = c.Create(); nC && r.IsValid()) corpos = phys.bodies().CreateAndAddBody(JPH::BodyCreationSettings(r.Get(), JPH::RVec3(l.x, l.y, l.z), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), l.yaw), JPH::EMotionType::Static, Layer::STATIC), JPH::EActivation::DontActivate);
  }
  portas.p[PORTA] = {Planta::TERMINAL, l.x + std::sin(l.yaw) * 0.9f, l.y, l.z + std::cos(l.yaw) * 0.9f, l.yaw, "", PORTA, true, true};
}

void Aeroporto::desenharRua(const Camera3D &cam, const Font &fonte, const Material &carro, float noite, float t) const {
  campo.desenhar(cam, fonte, noite, t);
  if (campo.pronto()) for (int k = 0; k < 2; ++k) { if (voo.ativo && !voo.auto_ && voo.tipo == (k ? Aeronaves::HELICOPTERO : Aeronaves::MONOMOTOR)) continue; float yw; const Vector3 p = lugarDa(k, yw); if (Vector3Distance(cam.position, p) < 900.f) Aeronaves::desenhar(k ? Aeronaves::HELICOPTERO : Aeronaves::MONOMOTOR, k ? 0 : 1, MatrixMultiply(MatrixRotateY(yw), MatrixTranslate(p.x, p.y, p.z)), 0.6f, 0, t); }
  voo.desenhar(std::max(noite, 0.15f), t);
  if (!l.ok) return; const float dist = Vector3Distance(cam.position, {l.x, l.y, l.z}); if (dist > 220.f) return;
  const Matrix M = MatrixMultiply(MatrixRotateY(l.yaw), MatrixTranslate(l.x, l.y, l.z)); DrawMesh(fachada, mat, M); for (const float q : {-1.f, 1.f}) DrawMesh(folha, mat, MatrixMultiply(MatrixTranslate(q * (0.7f + 1.36f * aberta), 0, 0), M)); const float s = std::sin(l.yaw), c = std::cos(l.yaw);
  if ((cam.position.x - l.x) * s + (cam.position.z - l.z) * c > 0) { const char *tx = "AEROPORTO"; const Vector2 m = MeasureTextEx(fonte, tx, 40, 0); const float e = 1.05f / 40.f; rlDisableBackfaceCulling(); rlPushMatrix(); rlTranslatef(l.x + s * 0.38f, l.y + 4.25f, l.z + c * 0.38f); rlRotatef(l.yaw * RAD2DEG, 0, 1, 0); rlScalef(e, -e, e); DrawTextEx(fonte, tx, {-m.x * 0.5f, -m.y * 0.5f}, 40, 0, WHITE); rlPopMatrix(); rlDrawRenderBatchActive(); rlEnableBackfaceCulling(); }
  for (std::size_t k = 0; k < PARADOS.size(); ++k) if (!semVaga[k]) { const Parado &p = PARADOS[k]; const float z = l.calcada + 1.5f + carSpec(p.t).halfW; ModelosCarro::desenharParado(p.t, p.c, carro, l.x + c * p.u + s * z, l.y - 0.1f, l.z - s * p.u + c * z, l.yaw + PI * 0.5f, dist > 30.f); }
}

// ---------------------------------------------------------------- pilotar
Vector3 Aeroporto::lugarDa(int k, float &yaw) const { const Nave &n = naves[std::size_t(k)]; if (n.fora) { yaw = n.yaw; return n.p; } const Campo::Vaga &g = campo.vagas[std::size_t(k ? Campo::V_HELI : Campo::V_HANGAR)]; yaw = g.yaw; return {g.x, g.y + 0.16f, g.z}; }
int Aeroporto::navePerto(const Vivo &v) const { if (!campo.pronto() || v.salas.ativa()) return -1; const Vector3 p = v.player.position(); for (int k = 0; k < 2; ++k) { float yw; const Vector3 q = lugarDa(k, yw); if (std::hypot(p.x - q.x, p.z - q.z) < 3.6f && std::fabs(p.y - q.y) < 3.f) return k; } return -1; }

void Aeroporto::decolar(int k, Vivo &v, Mundo &m) {
  float yw; const Vector3 p = lugarDa(k, yw); voo.comecar(k ? Aeronaves::HELICOPTERO : Aeronaves::MONOMOTOR, k ? 0 : 1, {p.x, m.mapa ? m.mapa->height(p.x, p.z) : p.y, p.z}, yw); voo.pousos = voo.decolagens = 0; m.ee.estado = Estado::VOANDO; v.player.visible = false; v.player.clipeForcado = -1;
  v.avisar(aula ? "Aula de voo: suba acima de 60 metros e pouse de novo com calma." : k ? "Helicóptero ligado: SOBE para decolar." : "Vá pela faixa até a pista, ACELERE tudo e puxe para cima.", 7.f);
}
void Aeroporto::largar(Vivo &v, Mundo &m) {
  const int k = voo.tipo == Aeronaves::HELICOPTERO; naves[std::size_t(k)] = {{voo.p.x, voo.p.y + 0.12f, voo.p.z}, voo.yaw, true}; const float s = std::sin(voo.yaw), c = std::cos(voo.yaw), lado = 2.2f; v.player.teleport(JPH::RVec3(voo.p.x + c * lado, voo.p.y + 0.4f, voo.p.z - s * lado)); v.player.heading = voo.yaw; v.player.visible = true; m.ee.estado = Estado::APE; voo.encerrar(); v.salvar = true;
}

const char *Aeroporto::dica(const Vivo &v, const Mundo &m) const {
  if (v.salas.tipo() == Planta::TERMINAL) { if (carregando && alvo >= 0 && std::hypot(v.salas.x[std::size_t(alvo)] - v.player.position().x, v.salas.z[std::size_t(alvo)] - v.player.position().z) < 1.8f) return "[E] entregar a mala"; const char *t = nullptr; const Vector3 p = v.player.position(); const int a = v.salas.acao(p.x, p.z, &t); if (a == AcaoSala::PEGAR && trabalho != BAGAGEM) return nullptr; if (a == AcaoSala::PORTAO && !temPassagem()) return "embarque só com passagem"; return nullptr; }
  if (m.ee.estado != Estado::APE) return nullptr; const int k = navePerto(v); return k < 0 ? nullptr : livre(k) ? (k ? "[E] pilotar o helicóptero" : "[E] pilotar o avião") : (k ? "[E] ver o helicóptero" : "[E] ver o avião");
}

bool Aeroporto::marcador(float &x, float &z) const { if (trabalho == CARGA_IDA && voo.ativo) { x = cargaX; z = cargaZ; return true; } if (trabalho == CARGA_VOLTA && campo.pronto()) { const Vector2 q = campo.ponto(campo.comprimento() * 0.5f, 0); x = q.x; z = q.y; return true; } return false; }

// ---------------------------------------------------------------- terminal
int Aeroporto::postoLivre(const Salas &s, std::uint8_t p) const { const auto &g = s.de().postos; for (int t = 0, i = int(GetTime() * 7.0) % std::max(1, int(g.size())); t < int(g.size()); ++t, i = (i + 1) % int(g.size())) if (g[std::size_t(i)].papel == p && s.livre(i)) return i; return -1; }
/** Alguém nasce na porta `onde` com o papel dado (a porta serve mesmo que outra pessoa esteja a caminho dela). */
int Aeroporto::chamar(Salas &s, std::uint8_t onde, std::uint8_t p, int mod, bool mala) { if (s.vivos() >= s.limite() - (p == Papel::PORTAO ? 0 : 1)) return -1; /* o atrasado sempre tem vaga */ const auto &g = s.de().postos; for (int i = 0; i < int(g.size()); ++i) if (g[std::size_t(i)].papel == onde) { const int k = s.nascer(i, p, mod); if (k >= 0) s.mala[std::size_t(k)] = mala; return k; } return -1; }
void Aeroporto::falar(Salas &s, int i, int tipo, float seg) { const auto &F = falas[std::size_t(tipo)]; if (i < 0 || F.empty()) return; const auto k = std::size_t(i); s.baloes.falar(i, F[std::size_t(vez++) % F.size()].c_str(), s.x[k], s.y[k], s.z[k], seg); }

void Aeroporto::entrou(Vivo &v) { if (v.salas.tipo() != Planta::TERMINAL) return; revistado = carregando = false; alvo = -1; v.avisar("Armas não entram no terminal: a segurança guarda tudo no balcão.", 5.f); }
void Aeroporto::montou(Vivo &v) {
  if (v.salas.tipo() != Planta::TERMINAL) return; Salas &s = v.salas; s.renomear(nm.c_str()); tTela = tFila = 0; tAtrasado = 9; tFala = 2; carregando = false; alvo = -1; revistado = false; ultimoVoo = -1; const Multidao *md = v.player.modelos();
  const auto mod = [&](const char *n) { return md ? md->indice(n) : -1; }; const int com = mod("tipo_comissaria"), pil = mod("tipo_piloto"), pm = mod("tipo_policial_m"), pf = mod("tipo_policial_f"); const auto &g = s.de().postos; int eq = 0;
  for (int i = 0; i < int(g.size()); ++i) { const auto p = g[std::size_t(i)].papel; const bool pouca = s.limite() < 30; if (p == Papel::GUICHE || p == Papel::VIGIA || p == Papel::LOJISTA || p == Papel::TRIPULANTE) { if (pouca && p == Papel::TRIPULANTE && eq % 2) { ++eq; continue; } if (const int k = s.nascer(i, p, p == Papel::VIGIA ? (eq % 2 ? pf : pm) : p == Papel::TRIPULANTE ? (eq % 2 ? com : pil) : p == Papel::GUICHE ? com : -1); k >= 0) { s.gesto[std::size_t(k)] = p == Papel::TRIPULANTE ? Gesto::CONVERSA : Gesto::NADA; s.mala[std::size_t(k)] = p == Papel::TRIPULANTE; } ++eq; } }
  constexpr std::uint8_t ORDEM[6] = {Papel::FILA, Papel::EMBARQUE, Papel::EMBARQUE, Papel::FREGUES, Papel::MALA, Papel::FILA}; for (int n = 0, falha = 0; s.vivos() < s.limite() - 3 && falha < 6; ++n) { const auto p = ORDEM[n % 6]; int alvoP = -1; if (p == Papel::FILA) { for (int i = 0; i < int(g.size()) && alvoP < 0; ++i) if (g[std::size_t(i)].papel == p && s.livre(i)) { if (n % 2 || i % 4 != 3) alvoP = i; } } else alvoP = postoLivre(s, p); if (alvoP < 0) { ++falha; continue; } falha = 0; if (const int k = s.nascer(alvoP, p, -1); k >= 0) s.mala[std::size_t(k)] = p != Papel::MALA && p != Papel::FREGUES; }
}
void Aeroporto::saiu(Vivo &) { if (carregando) { carregando = false; alvo = -1; } }

/** Movimento do saguão: fila que anda, atrasados correndo, embarque na hora do voo e gente que desembarca. */
void Aeroporto::gente(float dt, Vivo &v) {
  Salas &s = v.salas; const auto &g = s.de().postos; const Planta::Posto *lado = s.lugar(Papel::NINGUEM); const auto fica = [&](int i) { return s.estado[std::size_t(i)] == Salas::FICA; };
  for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); s.act[k] && fica(i) && g[std::size_t(s.posto[k])].papel >= Papel::PORTA_TERMINAL) { const auto on = g[std::size_t(s.posto[k])].papel; if ((on == Papel::PORTA_TERMINAL || on == Papel::DESEMBARQUE || on == Papel::PORTAO) && s.espera[k] < 2.9f) s.tirar(i); } // chegou à porta: foi embora
  if ((tFila -= dt) < 0) { tFila = 5.f; const int q = vez++ % 3; int n = 0, frente = -1; std::array<int, 4> fila{-1, -1, -1, -1}; // fila do guichê q
    for (int i = 0, c = 0; i < int(g.size()); ++i) if (g[std::size_t(i)].papel == Papel::FILA) { if (c / 4 == q) { fila[std::size_t(n++)] = i; } ++c; }
    const auto quem = [&](int p) { for (int i = 0; i < Salas::N; ++i) if (s.act[std::size_t(i)] && s.posto[std::size_t(i)] == p) return i; return -1; };
    if (n == 4) { frente = quem(fila[0]); if (frente >= 0 && fica(frente)) { int p = postoLivre(s, Papel::EMBARQUE); if (p < 0) p = postoLivre(s, Papel::PORTA_TERMINAL); if (p >= 0) { s.mandar(frente, p); s.papel[std::size_t(frente)] = Papel::EMBARQUE; if (lado) s.no[std::size_t(frente)] = std::int16_t(lado->no); } }
      for (int k = 1; k < 4; ++k) if (const int a = quem(fila[std::size_t(k)]); a >= 0 && s.livre(fila[std::size_t(k - 1)])) { s.mandar(a, fila[std::size_t(k - 1)]); s.estado[std::size_t(a)] = Salas::CHEGA; } // anda um lugar
      if (s.livre(fila[3])) if (const int k = chamar(s, Papel::PORTA_TERMINAL, Papel::FILA, -1, true); k >= 0) { int p = 3; while (p > 0 && s.livre(fila[std::size_t(p - 1)])) --p; s.mandar(k, fila[std::size_t(p)]); } } }
  if ((tAtrasado -= dt) < 0) { tAtrasado = 22.f; if (const int k = chamar(s, Papel::PORTA_TERMINAL, Papel::PORTAO, -1, true); k >= 0) { int p = -1; for (int i = 0; i < int(g.size()); ++i) if (g[std::size_t(i)].papel == Papel::PORTAO && s.livre(i)) p = i; if (p < 0) s.tirar(k); else { s.mandar(k, p); s.pressa[std::size_t(k)] = true; falar(s, k, ATRASADO, 3.5f); } } }
  for (int i = 0; i < Salas::N; ++i) if (s.act[std::size_t(i)] && s.pressa[std::size_t(i)]) s.baloes.mover(i, s.x[std::size_t(i)], s.y[std::size_t(i)], s.z[std::size_t(i)]);
  const int voo_ = int((float(v.dia) * 24.f + v.hora) * 60.f) / cada; if (ultimoVoo < 0) ultimoVoo = voo_; if (voo_ != ultimoVoo) { ultimoVoo = voo_; int n = 0; if (v.salas.ativa() && !falas[ANUNCIO].empty()) v.avisar(falas[ANUNCIO][std::size_t(vez++) % falas[ANUNCIO].size()].c_str(), 5.f); // hora do voo: quem espera embarca e chega gente
    for (int i = 0; i < Salas::N && n < 4; ++i) if (const auto k = std::size_t(i); s.act[k] && s.papel[k] == Papel::EMBARQUE && fica(i)) if (const int p = postoLivre(s, Papel::PORTAO); p >= 0) { s.mandar(i, p); s.papel[k] = Papel::PORTAO; ++n; } }
  if ((tFala -= dt) < 0) { tFala = 6.5f; const auto pap = vez % 2 ? Papel::GUICHE : Papel::VIGIA; int e = -1; float bd = 9.f; const Vector3 p = v.player.position(); for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); s.act[k] && s.papel[k] == pap) if (const float d = std::hypot(s.x[k] - p.x, s.z[k] - p.z); d < bd) { bd = d; e = i; } falar(s, e, pap == Papel::GUICHE ? GUICHE : VIGIA, 3.6f);
    int naEsteira = 0, sai = -1; for (int i = 0; i < Salas::N; ++i) if (const auto k = std::size_t(i); s.act[k] && s.papel[k] == Papel::MALA) { ++naEsteira; if (fica(i) && i != alvo && !s.mala[k]) sai = i; } // achou a mala e vai embora; outra pessoa desembarca
    if (naEsteira > 4 && sai >= 0) { if (const int po = postoLivre(s, Papel::PORTA_TERMINAL); po >= 0) { s.mala[std::size_t(sai)] = true; s.mandar(sai, po); } } else if (naEsteira < 6) if (const int po = postoLivre(s, Papel::MALA); po >= 0) if (const int k = chamar(s, Papel::DESEMBARQUE, Papel::MALA, -1, false); k >= 0) s.mandar(k, po); }
}

bool Aeroporto::acao(int a, Vivo &v, Mundo &m) {
  if (v.salas.tipo() != Planta::TERMINAL) return false; char b[96]; const Vector3 p = v.player.position(); Salas &s = v.salas;
  if (carregando && alvo >= 0) { const auto k = std::size_t(alvo); if (!s.act[k]) { alvo = -1; } else if (std::hypot(s.x[k] - p.x, s.z[k] - p.z) < 1.8f) { carregando = false; falar(s, alvo, FALA_MALA, 3.f); s.mala[k] = true; if (const int po = postoLivre(s, Papel::PORTA_TERMINAL); po >= 0) s.mandar(alvo, po); alvo = -1; ++entregues; v.dinheiro += gMala; Som::dinheiro(true); const bool bonus = entregues % 5 == 0; if (bonus) v.dinheiro += gBonus; std::snprintf(b, sizeof b, bonus ? "Mala entregue: %s, mais %s de bônus!" : "Mala entregue: %s. Pegue outra na esteira.", Hud::reais(gMala), Hud::reais(gBonus)); v.avisar(b, 4.f); return true; } }
  switch (a) {
  case AcaoSala::CHECKIN: balcao(v, m); return true;
  case AcaoSala::RAIOX: if (!temPassagem()) v.avisar("Segurança: \"Só passageiros com passagem.\" O balcão fica no saguão.", 4.f); else { revistado = true; Som::apito(); { const Vector3 q = daSala(s, 0.6f, 0.1f, 13.2f); v.player.teleport(JPH::RVec3(q.x, q.y, q.z)); } v.avisar("Tudo certo na revista. Boa viagem!", 3.5f); } return true;
  case AcaoSala::PORTAO: if (!temPassagem()) v.avisar("Você precisa de uma passagem para embarcar.", 3.5f); else embarcar(v, m); return true;
  case AcaoSala::LANCHE: if (tira(v, pLanche)) { v.comer(45.f, 25.f); v.avisar("Pão de queijo e café: energia renovada!", 3.5f); } else v.avisar("Dinheiro insuficiente para o lanche.", 3.f); return true;
  case AcaoSala::LOJA: v.painel.abrir(P_LOJA, foraDeCasa ? "Loja de lembranças" : "Loja da Terra da Uva", "Lembranças da cidade. Camiseta nova também ajuda quem não quer ser reconhecido."); std::snprintf(b, sizeof b, "Suco de uva · %s", Hud::reais(pSuco)); v.painel.botao(1, b, v.dinheiro >= pSuco); std::snprintf(b, sizeof b, "Camiseta nova · %s", Hud::reais(pCamiseta)); v.painel.botao(2, b, v.dinheiro >= pCamiseta); return true;
  case AcaoSala::EMPREGO: v.painel.abrir(P_TRABALHO, "Trabalhos do aeroporto", "Escolha um trabalho. Dá para parar quando quiser."); std::snprintf(b, sizeof b, trabalho == BAGAGEM ? "Parar de entregar bagagem" : "Entregar bagagem · %s cada", Hud::reais(gMala)); v.painel.botao(1, b); v.painel.botao(2, "Taxista do aeroporto · táxi na porta"); std::snprintf(b, sizeof b, "Piloto de carga · %s por voo", Hud::reais(gCarga)); v.painel.botao(3, b, liberado != 0 && campo.pronto() && !foraDeCasa); if (!liberado) v.painel.botao(4, "Como viro piloto?"); return true;
  case AcaoSala::PEGAR: if (trabalho != BAGAGEM) { v.avisar("Para trabalhar com bagagem, fale no balcão TRABALHE AQUI.", 3.5f); return true; } if (carregando) return true;
    { int n = 0; for (int i = 0; i < Salas::N; ++i) { const auto k = std::size_t(i); n += s.act[k] && (s.papel[k] == Papel::MALA || s.papel[k] == Papel::FREGUES) && s.estado[k] == Salas::FICA && !s.mala[k]; } if (!n) { v.avisar("Espere: os donos das malas ainda estão desembarcando.", 3.f); return true; } int q = (entregues * 7 + vez) % n; for (int i = 0; i < Salas::N; ++i) { const auto k = std::size_t(i); if (s.act[k] && (s.papel[k] == Papel::MALA || s.papel[k] == Papel::FREGUES) && s.estado[k] == Salas::FICA && !s.mala[k] && q-- == 0) alvo = i; } }
    carregando = true; malaCor = (entregues + vez) % 3; tAlvo = 0; std::snprintf(b, sizeof b, "Mala %s: leve para quem está acenando.", COR_MALA[malaCor]); v.avisar(b, 4.f); return true;
  default: return false;
  }
}

bool Aeroporto::temPassagem() const { return passagem >= 0 || (tm && tm->bilhete() != TravelManager::NENHUMA); }
const char *Aeroporto::nomePassagem() const { return tm && tm->bilhete() != TravelManager::NENHUMA ? tm->nomeDe(tm->bilhete()) : passagem >= 0 && passagem < int(destinos.size()) ? destinos[std::size_t(passagem)].nome.c_str() : ""; }
void Aeroporto::balcao(Vivo &v, Mundo &m) {
  char b[260], t[72]; if (m.w.level > 0) { v.avisar("Balcão: \"A polícia está procurando você. Hoje ninguém embarca assim.\"", 4.5f); return; }
  if (foraDeCasa) { // a volta para casa
    const float p = tm->preco(TravelManager::JUNDIAI); if (p > 0) std::snprintf(b, sizeof b, "A volta para Jundiaí custa %s e é cobrada no portão. Você tem %s.%s", Hud::reais(p), Hud::reais(v.dinheiro), v.dinheiro < p ? "\nFalta dinheiro? No balcão TRABALHE AQUI dá para ganhar carregando malas." : ""); else std::snprintf(b, sizeof b, "A volta da sua primeira viagem é grátis. Embarque quando quiser.");
    v.painel.abrir(P_PASSAGEM, "Balcão de passagens", b); if (p > 0) std::snprintf(t, sizeof t, "Voltar para Jundiaí · %s", Hud::reais(p)); else std::snprintf(t, sizeof t, "Voltar para Jundiaí · GRÁTIS"); v.painel.botao(B_VOLTAR, t, v.dinheiro >= p); return;
  }
  int h, mi; horaDoVoo(v, 0, h, mi); std::snprintf(b, sizeof b, "Próximo voo às %02d:%02d. Escolha o destino.", h, mi); v.painel.abrir(P_PASSAGEM, "Balcão de passagens", temPassagem() ? "Você já tem passagem. Passe pelo raio-X e embarque; se comprar outra, ela troca a atual." : b);
  if (tm->temCidades()) { std::snprintf(t, sizeof t, tm->gratis(0) ? "OUTRAS CIDADES · 1ª viagem GRÁTIS" : "OUTRAS CIDADES · %d destinos", tm->quantas()); v.painel.botao(B_CIDADES, t); }
  for (int i = 0; i < int(destinos.size()) && i < Painel::MAX - 1; ++i) { std::snprintf(t, sizeof t, "%s · %s", destinos[std::size_t(i)].nome.c_str(), Hud::reais(float(destinos[std::size_t(i)].preco))); v.painel.botao(i + 1, t, v.dinheiro >= destinos[std::size_t(i)].preco); }
}
float Aeroporto::combustivel(int c) const { return tm->gratis(c) ? 0.f : std::round(tm->preco(c) * 0.4f / 5.f) * 5.f; }
bool Aeroporto::podeRota(const Vivo &v, const Mundo &m) const { return voo.ativo && !voo.auto_ && !voo.noChao && voo.altura > 60.f && !emprestado && trabalho == SEM && viagem == V_NADA && etapaRota == R_NADA && m.w.level == 0 && tm && tm->temCidades() && !v.trans.ativa(); }
void Aeroporto::pedirRota(Vivo &v, Mundo &m) {
  if (!voo.ativo || voo.auto_ || v.trans.ativa()) return; if (!podeRota(v, m)) { v.avisar(etapaRota != R_NADA ? "Torre: \"Você já está em rota. Siga em frente.\"" : voo.altura <= 60.f || voo.noChao ? "Suba acima de 60 metros para pedir outra rota." : "Torre: \"Agora não. Termine o que está fazendo.\"", 4.f); return; }
  if (!foraDeCasa) { pedeLista = listaBrasil = true; return; }
  char b[160]; const float p = combustivel(TravelManager::JUNDIAI); std::snprintf(b, sizeof b, "%.0f km de volta. Combustível: %s", double(tm->km(TravelManager::JUNDIAI)), p > 0 ? TextFormat("%s. Você tem %s.", Hud::reais(p), Hud::reais(v.dinheiro)) : "GRÁTIS."); querIr = TravelManager::JUNDIAI; v.painel.abrir(P_ROTA, "Voltar para Jundiaí", b); v.painel.botao(1, "Voar para Jundiaí", v.dinheiro >= p);
}
void Aeroporto::partir(int cidade, Vivo &v, Mundo &m) {
  if (!voo.ativo || voo.auto_ || v.trans.ativa()) return; if (cidade >= 0 && tm->naMemoria()) { v.avisar("Torre: \"Espaço aéreo ocupado. Peça de novo em um instante.\"", 4.f); return; }
  const float p = combustivel(cidade); if (p > 0 && !tira(v, p)) { v.avisar("Falta dinheiro para o combustível.", 3.5f); return; }
  tm->comprar(cidade); tm->embarcou(m.idx.projecao(), p); etapaRota = R_CAMINHO; tRota = 0; char b[150];
  std::snprintf(b, sizeof b, "Torre: \"Rota aprovada para %s, %.0f km. Siga em frente, o comando é seu.\"", tm->nomeDe(cidade), double(tm->km(cidade))); v.avisar(b, 6.f);
}
void Aeroporto::relogio(float horas, Vivo &v) const { v.hora += horas; while (v.hora >= 24.f) { v.hora -= 24.f; ++v.dia; } while (v.hora < 0.f) { v.hora += 24.f; --v.dia; } }
void Aeroporto::largarRota(Vivo &v, const char *porque) {
  if (tm->voando() != TravelManager::NENHUMA) { v.dinheiro += tm->cancelou(); if (porque) v.avisar(porque, 6.f); }
  etapaRota = R_NADA; nuvem = 0; noLugar = voo.protegido = false; // `trocaNoAr` fica: se já chegou, o mundo precisa trocar
}
void Aeroporto::seguirRota(float dt, Vivo &v, Mundo &m) {
  constexpr float ENTRA = 3.5f, SAI = 4.5f, ESPERA = 90.f; // s: as nuvens fecham · abrem · o máximo lá dentro
  tRota += dt; voo.protegido = nasNuvens();
  switch (etapaRota) {
  case R_CAMINHO:
    if (!tm->destinoPronto() && tRota > 2.f * tm->config.vooMaximoS) { largarRota(v, "Torre: \"O tempo fechou no caminho. Rota cancelada, combustível devolvido.\""); return; }
    if (tm->destinoPronto() && tRota > tm->config.vooMinimoS && !voo.noChao && voo.altura > 60.f && m.w.level == 0 && !emprestado && !v.painel.aberto() && !v.trans.ativa()) { etapaRota = R_ENTRANDO; tRota = 0; v.avisar("Torre: \"Nuvens à frente. Mantenha o rumo.\"", 4.f); }
    break;
  case R_ENTRANDO:
    if ((nuvem = std::min(1.f, nuvem + dt / ENTRA)) < 1.f || trocaNoAr || v.trans.ativa()) break;
    { const int c = tm->voando(); relogio(tm->horas(c) + tm->fusoAte(c), v); tm->chegou(); trocaNoAr = true; ++viagens; v.salvar = true; } break; // o laço troca o mundo e chama `chegouNoAr`
  case R_DENTRO: { // parado no lugar até o chão de lá existir: em volta só há nuvem passando
    voo.levar({ancoraX, voo.p.y, ancoraZ}); const bool pronto = !m.mapa || m.mapa->ready(ancoraX, ancoraZ);
    if (pronto && !noLugar) { noLugar = true; tRota = 0; voo.levar({ancoraX, (m.mapa ? m.mapa->height(ancoraX, ancoraZ) : 0.f) + 190.f, ancoraZ}); }
    if (tRota > ESPERA || (noLugar && tRota > 2.f && (tRota > 25.f || !m.mapa || m.mapa->pending() == 0))) { char b[150]; std::snprintf(b, sizeof b, "%s à vista! São %02d:%02d, hora local. O aeroporto está à frente.", tm->nomeDe(tm->aqui()), int(v.hora), int(v.hora * 60.f) % 60); v.avisar(b, 7.f); etapaRota = R_SAINDO; tRota = 0; }
    break; }
  case R_SAINDO: if ((nuvem = std::max(0.f, nuvem - dt / SAI)) <= 0) { etapaRota = R_NADA; noLugar = false; } break;
  default: break;
  }
}
void Aeroporto::chegouNoAr(float x, float z, Vivo &v) {
  constexpr float ANTES = 1500.f, FOLGA = 250.f; float rumo = voo.yaw; // mantém o rumo dele; se sair do mapa de lá, o primeiro rumo que cabe
  for (int k = 0; k < 8; ++k) { const float r = voo.yaw + PI * 0.25f * float(k); if (std::hypot(x - std::sin(r) * ANTES - voo.centro.x, z - std::cos(r) * ANTES - voo.centro.y) < voo.limite - FOLGA) { rumo = r; break; } }
  ancoraX = x - std::sin(rumo) * ANTES; ancoraZ = z - std::cos(rumo) * ANTES; voo.levar({ancoraX, voo.p.y, ancoraZ}); voo.girar(rumo); voo.pousos = voo.decolagens = 0;
  v.player.teleport(JPH::RVec3(voo.p.x, voo.p.y + 0.6f, voo.p.z)); etapaRota = R_DENTRO; noLugar = false; tRota = 0; nuvem = 1.f;
}
void Aeroporto::desenharNuvens(const Camera3D &cam, Vector3 h, float noite, float t) const {
  if (nuvem <= 0 || !voo.ativo || !fofo.id) return;
  const float luz = 0.10f + 0.80f * (1.f - noite); const auto canal = [&](float q, float mais) { return (unsigned char)(255.f * std::clamp(q * 0.45f + luz * 0.55f + mais, 0.f, 1.f)); };
  const auto cor = [&](float mais, float a) { return Color{canal(h.x, mais), canal(h.y, mais), canal(h.z, mais), (unsigned char)(255.f * std::clamp(a, 0.f, 1.f))}; };
  const Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position)), d = Vector3Normalize(Vector3CrossProduct(f, cam.up)), c = Vector3CrossProduct(d, f);
  const auto em = [&](float lado, float alto, float fundo) { return Vector3Add(cam.position, Vector3Add(Vector3Scale(f, fundo), Vector3Add(Vector3Scale(d, lado), Vector3Scale(c, alto)))); };
  constexpr int N = 30; constexpr float FUNDO = 95.f, MEIO = 17.f; const float corre = t * std::max(14.f, std::fabs(voo.vel)) * 0.9f; // elas passam na velocidade dele
  const auto flocos = [&](bool perto) { for (int i = 0; i < N; ++i) { const float s1 = std::fmod(float(i) * 0.6180340f, 1.f), s2 = std::fmod(float(i) * 0.7548777f, 1.f), z = FUNDO - std::fmod(corre + s1 * FUNDO, FUNDO); if ((z < MEIO) != perto) continue;
      const float r = 6.f + 26.f * s2, g = float(i) * 2.3999632f, a = std::min(1.f, (FUNDO - z) / 30.f) * std::min(1.f, z / 10.f) * (perto ? 0.35f : 0.6f); DrawBillboard(cam, fofo, em(std::cos(g) * r, std::sin(g) * r * 0.7f, z + 0.5f), 16.f + 14.f * s1, cor(0.10f * s2 - 0.02f, a * nuvem)); } };
  rlDrawRenderBatchActive(); rlDisableDepthTest(); rlDisableDepthMask(); rlDisableBackfaceCulling();
  { const Color q = cor(0, nuvem * nuvem * (3.f - 2.f * nuvem)); const float L = 90.f; const Vector3 a = em(-L, -L, 20.f), b = em(L, -L, 20.f), e = em(L, L, 20.f), g = em(-L, L, 20.f); DrawTriangle3D(a, b, e, q); DrawTriangle3D(a, e, g, q); }
  flocos(false); rlDrawRenderBatchActive(); rlEnableDepthMask(); rlEnableDepthTest(); rlEnableBackfaceCulling();
  voo.desenhar(std::max(noite, 0.15f), t);
  rlDrawRenderBatchActive(); rlDisableDepthTest(); rlDisableDepthMask(); rlDisableBackfaceCulling(); flocos(true); rlDrawRenderBatchActive(); rlEnableDepthMask(); rlEnableDepthTest(); rlEnableBackfaceCulling();
}
void Aeroporto::confirmar(int cidade, Vivo &v) {
  querIr = cidade;
  if (listaBrasil) { listaBrasil = false; const CityRecipe &r = tm->receita(cidade); const float p = combustivel(cidade); char b[260], q[80]; if (p > 0) std::snprintf(q, sizeof q, "Combustível: %s. Você tem %s.", Hud::reais(p), Hud::reais(v.dinheiro)); else std::snprintf(q, sizeof q, "GRÁTIS, ida e volta: é a sua primeira viagem.");
    std::snprintf(b, sizeof b, "%s. %.0f km na sua aeronave.\n%s\nVocê pilota o caminho todo, sem parar.", r.estado.c_str(), double(tm->km(cidade)), q); v.painel.abrir(P_ROTA, r.nome.c_str(), b); v.painel.botao(1, "Mudar a rota", v.dinheiro >= p); v.painel.botao(2, "Escolher outra cidade"); return; }
  const CityRecipe &r = tm->receita(cidade); const float p = tm->preco(cidade); char b[420], q[64]; const CityRecipe::Aeroporto *a = r.aeroportos.empty() ? nullptr : &r.aeroportos[0];
  if (p > 0) std::snprintf(q, sizeof q, "Ida: %s, cobrada no portão. Você tem %s.", Hud::reais(p), Hud::reais(v.dinheiro)); else std::snprintf(q, sizeof q, "GRÁTIS, ida e volta: é a sua primeira viagem.");
  std::snprintf(b, sizeof b, "%s%s%s. Você desce em: %s%s%s%s.\n%.0f km, %d h %02d min de voo.\n%s\nSeus carros ficam guardados em Jundiaí.", r.estado.c_str(), r.estado.empty() ? "" : ", ", r.pais.c_str(), a ? a->nome.c_str() : r.nome.c_str(), a ? " (" : "", a ? a->codigo.c_str() : "", a ? (a->confirmado ? ")" : "), local não confirmado") : "", double(tm->km(cidade)), int(tm->horas(cidade)), int(tm->horas(cidade) * 60.f) % 60, q);
  v.painel.abrir(P_VIAGEM, r.nome.c_str(), b); v.painel.botao(1, "Confirmar passagem", v.dinheiro >= p); v.painel.botao(2, "Escolher outra cidade");
}
void Aeroporto::mudar(const std::string &nome, Physics &phys, Portas &portas) {
  campo.esquecer(phys); if (!corpos.IsInvalid()) { phys.bodies().RemoveBody(corpos); phys.bodies().DestroyBody(corpos); corpos = JPH::BodyID(); }
  foraDeCasa = !nome.empty(); nm = foraDeCasa ? nome : nmDaqui; l = Parede::Lugar{}; tentativas = 0; procurou = false; esperou = 0; naves = {}; pistaT = 0; voo.centro = foraDeCasa ? Vector2{CityGenerator::CX, CityGenerator::CZ} : Vector2{}; voo.limite = foraDeCasa ? CityGenerator::MEIO - 900.f : 14000.f; trabalho = SEM; aula = aula && voo.ativo /* a aula continua em outra cidade */; carregando = taxista = trazTaxi = false; alvo = -1; portas.p[PORTA].ok = false;
}

void Aeroporto::escolha(int op, Vivo &v, Mundo &m) {
  const int de = v.painel.dono; v.painel.fechar(); char b[128];
  if (de == P_PASSAGEM && op == B_CIDADES) { pedeLista = true; return; }
  if (de == P_ROTA) { if (op == 2) pedeLista = listaBrasil = true; else partir(querIr, v, m); return; }
  if (de == P_VIAGEM && op == 2) { pedeLista = true; return; }
  if (de == P_VIAGEM || op == B_VOLTAR) { if (op == B_VOLTAR) querIr = TravelManager::JUNDIAI; tm->comprar(querIr); passagem = -1; std::snprintf(b, sizeof b, "Passagem para %s no bolso. Agora, raio-X e portão 1.", tm->nomeDe(querIr)); v.avisar(b, 6.f); v.salvar = true; return; }
  if (de == P_PASSAGEM) { const Destino &d = destinos[std::size_t(op - 1)]; if (!tira(v, d.preco)) { v.avisar("Dinheiro insuficiente.", 3.f); return; } passagem = op - 1; tm->devolverBilhete(); int h, mi; horaDoVoo(v, 0, h, mi); std::snprintf(b, sizeof b, "Passagem comprada: %s, voo das %02d:%02d. Agora, raio-X e portão 1.", d.nome.c_str(), h, mi); v.avisar(b, 6.f); v.salvar = true; }
  else if (de == P_LOJA) { if (op == 1 && tira(v, pSuco)) { v.comer(15.f, 12.f); v.avisar("Suco de uva geladinho!", 3.f); } else if (op == 2 && tira(v, pCamiseta)) { trocouRoupa = true; v.avisar("Camiseta nova: visual renovado!", 3.5f); } }
  else if (de == P_TRABALHO) {
    if (op == 1) { trabalho = trabalho == BAGAGEM ? SEM : BAGAGEM; carregando = false; alvo = -1; v.avisar(trabalho == BAGAGEM ? "Pegue uma mala na ponta da esteira e leve para o dono." : "Turno encerrado. Obrigado!", 5.f); }
    else if (op == 2) { chamarTaxi(); trabalho = SEM; v.avisar("Seu táxi está na porta do terminal. Entre nele: o taxímetro liga sozinho.", 6.f); }
    else if (op == 3) { trabalho = CARGA_IDA; cargaNome = ""; v.avisar("A carga já está a bordo. Vá ao hangar ou ao heliponto e decole.", 6.f); }
    else v.avisar("No hangar da pista: faça a aula de voo ou compre a aeronave.", 6.f);
  } else if (de == P_HANGAR) { const int k = noHangar, bit = 1 << k; if (op == 1) { if (tira(v, k ? pHeli : pAviao)) { liberado |= bit; aula = false; v.salvar = true; v.noticias.anotar(Noticiario::VOO); decolar(k, v, m); } else v.avisar("Dinheiro insuficiente.", 3.f); } else if (op == 2) { if (const float p = precoAula(); p <= 0 || tira(v, p)) { aulas = std::min(aulas + 1, aulasGratis); v.salvar = true; aula = true; decolar(k, v, m); } else v.avisar("Dinheiro insuficiente para a aula.", 3.f); } }
}

void Aeroporto::embarcar(Vivo &v, Mundo &m) {
  if (v.trans.ativa()) return; char b[200];
  if (const int d = tm->bilhete(); d != TravelManager::NENHUMA) { // para outra cidade: cobra só aqui, com o embarque confirmado
    if (m.w.level > 0) { v.avisar("Portão: \"Embarque suspenso: a polícia está procurando você.\"", 4.5f); return; }
    if (d >= 0 && tm->naMemoria()) { v.avisar("Portão: \"O avião ainda está sendo limpo. Só um instante.\"", 3.5f); return; }
    const float p = tm->preco(d); if (v.dinheiro < p) { std::snprintf(b, sizeof b, "Portão: \"Faltam %s.\" No balcão TRABALHE AQUI dá para ganhar carregando malas.", Hud::reais(p - v.dinheiro)); v.avisar(b, 5.f); return; }
    if (p > 0) tira(v, p); std::snprintf(b, sizeof b, "%s\nCintos afivelados, celular em modo avião.", tm->nomeDe(d)); tm->embarcou(m.idx.projecao(), p); destino = -1; falou = 0;
  } else { std::snprintf(b, sizeof b, "%s\nCintos afivelados, celular em modo avião.", nomePassagem()); destino = passagem; }
  viagem = V_CENA; v.trans.iniciar(Transicao::VIAGEM, "EMBARQUE", 0.9f, 1.8f); std::snprintf(v.trans.texto, sizeof v.trans.texto, "%s", b);
}

bool Aeroporto::telaPreta(Vivo &v, Mundo &m) {
  if (viagem == V_CENA) { // sai do terminal e entra no avião
    const float x0 = l.x, z0 = l.z; v.salas.fechar(v.phys); float yw = l.yaw + PI; Vector3 p{x0, m.mapa ? m.mapa->height(x0, z0) + 160.f : 160.f, z0}; const bool pista = campo.pronto(); if (pista) { const Vector2 q = campo.cabeceira(yw); p = {q.x, m.mapa->height(q.x, q.y), q.y}; }
    voo.cena(campo.comprimento() > 650.f || !pista ? Aeronaves::BIMOTOR : Aeronaves::MONOMOTOR, 0, p, yw, pista ? 8.f : 48.f, pista, 0.42f); tCena = 0; viagem = V_VOANDO; m.ee.estado = Estado::VOANDO; v.player.visible = false; v.player.clipeForcado = -1; v.player.teleport(JPH::RVec3(p.x, p.y + 1.f, p.z)); v.trans.x = p.x; v.trans.z = p.z; v.trans.tipo = -1; v.trans.posto = true; return true;
  }
  if (viagem == V_CHEGADA) {
    voo.encerrar(); m.ee.estado = Estado::APE; v.player.visible = true; v.trans.x = l.x + std::sin(l.yaw) * 2.2f; v.trans.z = l.z + std::cos(l.yaw) * 2.2f; v.trans.tipo = -1; v.salvar = true;
    if (const int c = tm->voando(); c != TravelManager::NENHUMA) { // outra cidade
      if (!tm->destinoPronto()) { v.dinheiro += tm->cancelou(); std::snprintf(v.trans.texto, sizeof v.trans.texto, "O voo voltou para o aeroporto.\nSeu dinheiro e a sua viagem foram devolvidos: tente de novo quando quiser."); return true; }
      relogio(tm->horas(c) + tm->fusoAte(c), v); tm->chegou(); trocouDeCidade = true; ++viagens;
      std::snprintf(v.trans.texto, sizeof v.trans.texto, "Bem-vindo a %s\n%02d:%02d, hora local · Obrigado por voar com a gente.", tm->nomeDe(c), int(v.hora), int(v.hora * 60.f) % 60); return true;
    }
    const Destino &d = destinos[std::size_t(destino)]; relogio(d.horas, v);
    if (!d.lugar.empty()) for (int i = 0; i < int(m.guia.lugares.size()); ++i) if (float x, z; m.guia.lugares[std::size_t(i)].id == d.lugar && m.idx.get(i, x, z)) { v.trans.x = x; v.trans.z = z; v.trans.tipo = -2; } // −2: na calçada mais perto
    std::snprintf(v.trans.texto, sizeof v.trans.texto, "%s\n%02d:%02d · Obrigado por voar com a gente.", v.trans.tipo == -2 ? d.nome.c_str() : "De volta ao aeroporto", int(v.hora), int(v.hora * 60.f) % 60); passagem = -1; ++viagens; v.noticias.anotar(Noticiario::VOO); return true;
  }
  return false;
}
void Aeroporto::clareou() {
  if (viagem == V_CHEGADA) viagem = V_NADA;
}

void Aeroporto::update(float dt, FrameInput &in, Vivo &v, Mundo &m) {
  tempo += dt; Som::aviao(0, 0); const Vector3 pj = m.ee.estado == Estado::DIRIGINDO && m.ee.carro ? m.ee.carro->position(v.phys) : v.player.position(); ondeEsta = pj; const bool dentro = v.salas.ativa();
  if (v.salas.tipo() == Planta::TERMINAL) {
    gente(dt, v); if (dentro && !v.trans.ativa() && m.ee.estado == Estado::APE) { const float pu = v.salas.vao.u(pj), pv = v.salas.vao.v(pj); if (pu > -3.f && pv > 11.9f && !revistado) { if (temPassagem()) { revistado = true; Som::apito(); v.avisar("Tudo certo na revista. Boa viagem!", 3.5f); } else { const Vector3 q = daSala(v.salas, 0.6f, 0.1f, 10.9f); v.player.teleport(JPH::RVec3(q.x, q.y, q.z)); v.avisar("Segurança: \"Só passageiros com passagem.\"", 3.5f); } } }
    if (carregando && (tAlvo -= dt) < 0) { tAlvo = 3.f; if (alvo < 0 || !v.salas.act[std::size_t(alvo)]) { carregando = false; alvo = -1; v.avisar("O dono foi embora. Pegue outra mala.", 3.f); } else { const auto k = std::size_t(alvo); char t[64]; std::snprintf(t, sizeof t, "Aqui! A mala %s é minha!", COR_MALA[malaCor]); v.salas.baloes.falar(alvo, t, v.salas.x[k], v.salas.y[k], v.salas.z[k], 2.8f); } }
  }
  rota = podeRota(v, m); if (!v.salas.cidadeVive() || !m.mapa) return;
  const bool voando = m.ee.estado == Estado::VOANDO; campo.update(dt, pj.x, pj.y, pj.z, voando, *m.mapa); if (!voando) Som::aviao(campo.som * (dentro ? 0.4f : 1.f), campo.somGiro); if (dentro) return; // no terminal os aviões seguem lá fora
  if (!voando) for (int k = 0; k < 2; ++k) if (Nave &n = naves[std::size_t(k)]; n.fora && std::hypot(n.p.x - pj.x, n.p.z - pj.z) > 250.f) n.fora = false; // longe dela: o pessoal do hangar traz de volta
  if (!voando && campo.pronto()) {
    if (campo.batida > 0 && !v.trans.ativa()) { v.vida -= std::clamp((campo.batida - 2.f) * 5.f, 10.f, 95.f); m.hosp.machucou(Hospital::ATROPELADO, campo.batida); Som::batida(0.8f); }
    if (campo.emCima(pj.x, pj.z)) { // invadiu a pista: aviso e depois estrelas
      if (pistaT == 0) { ++avisos; v.avisar("TORRE: saia da pista agora! Você está invadindo a área de pouso.", 5.f); Som::apito(); } const float antes = pistaT; pistaT += dt; if (antes < 8.f && pistaT >= 8.f) { m.w.impor(std::max(m.w.level, 1)); m.w.ux = pj.x; m.w.uz = pj.z; v.noticias.anotar(Noticiario::PISTA); v.avisar("Invasão de pista: a polícia foi chamada!", 5.f); } if (antes < 25.f && pistaT >= 25.f) { m.w.impor(std::max(m.w.level, 2)); m.w.ux = pj.x; m.w.uz = pj.z; }
    } else if (pistaT > 0 && (pistaT -= dt * 2.f) < 0) pistaT = 0;
    if (m.ee.estado == Estado::APE) { // corpo dos aviões: empurra quem encosta
      const auto casco = [&](float x, float z, float yw, float comp, float raio) { const float s = std::sin(yw), c = std::cos(yw), dx = pj.x - x, dz = pj.z - z, a = std::clamp(dx * s + dz * c, -comp * 0.48f, comp * 0.42f), ex = dx - s * a, ez = dz - c * a, q = std::hypot(ex, ez); if (q > raio || q < 1e-3f) return; v.player.teleport(JPH::RVec3(x + s * a + ex / q * (raio + 0.02f), pj.y, z + c * a + ez / q * (raio + 0.02f))); };
      for (int i = 0; i < Campo::MAX; ++i) if (const auto k = std::size_t(i); campo.est[k] != Campo::FORA && std::fabs(campo.y[k] - pj.y) < 2.5f) casco(campo.x[k], campo.z[k], campo.yaw[k], Aeronaves::medida(campo.tipo[k]).comprimento, campo.tipo[k] == Aeronaves::BIMOTOR ? 1.45f : 1.0f); for (int k = 0; k < 2; ++k) { float yw; const Vector3 q = lugarDa(k, yw); if (std::fabs(q.y - pj.y) < 2.5f) casco(q.x, q.z, yw, k ? 4.4f : 7.f, 1.05f); }
      if (in.pressE && !v.trans.ativa()) if (const int k = navePerto(v); k >= 0) { in.pressE = false; if (livre(k)) { aula = false; decolar(k, v, m); } else { noHangar = k; char b[72]; v.painel.abrir(P_HANGAR, k ? "Helicóptero da escola de voo" : "Avião da escola de voo", "Faça a aula: você pilota, sobe acima de 60 metros e, pousando inteiro, a aeronave é sua. Do alto, dá até para mudar a rota para outra cidade do Brasil."); std::snprintf(b, sizeof b, "Comprar · %s", Hud::reais(k ? pHeli : pAviao)); v.painel.botao(1, b, v.dinheiro >= (k ? pHeli : pAviao)); if (const float p = precoAula(); p > 0) std::snprintf(b, sizeof b, "Fazer a aula de voo · %s", Hud::reais(p)); else std::snprintf(b, sizeof b, "Fazer a aula de voo · GRÁTIS (%d de %d)", aulas + 1, aulasGratis); v.painel.botao(2, b, v.dinheiro >= precoAula()); } }
    }
  }
  if (!voo.ativo) { if (etapaRota != R_NADA) largarRota(v, nullptr); return; }
  const bool cena = voo.auto_; const FrameInput parado{}; const bool preto = v.trans.ativa() && v.trans.fase != Transicao::CLAREIA; const Voo::Fim f = voo.update(preto ? 0.f : dt, cena || preto ? parado : in, !cena && (voo.tipo == Aeronaves::HELICOPTERO ? in.handbrake : in.run), !cena && (voo.tipo == Aeronaves::HELICOPTERO ? in.run : in.handbrake), m.mapa, v.phys);
  v.player.teleport(JPH::RVec3(voo.p.x, voo.p.y + 0.6f, voo.p.z)); v.player.heading = voo.yaw; if (voo.tipo == Aeronaves::HELICOPTERO) Som::helice(0.35f + 0.4f * voo.motor); else Som::aviao(0.45f, voo.motor);
  if (cena) { tCena += dt; const int fora = tm->voando(); const float dura = fora != TravelManager::NENHUMA ? tm->config.vooMinimoS : destino >= 0 && destinos[std::size_t(destino)].lugar.empty() ? 34.f : 17.f;
    if (fora != TravelManager::NENHUMA && !v.trans.ativa()) { char b[120]; if (falou == 0 && tCena > 1.5f) { falou = 1; std::snprintf(b, sizeof b, "Piloto: \"Decolagem autorizada. Destino: %s, %.0f km.\"", tm->nomeDe(fora), double(tm->km(fora))); v.avisar(b, 5.f); } else if (falou == 1 && tCena > dura - 5.f && tm->destinoPronto()) { falou = 2; std::snprintf(b, sizeof b, "Piloto: \"Iniciando a descida para %s.\"", tm->nomeDe(fora)); v.avisar(b, 5.f); } }
    const bool pronto = fora == TravelManager::NENHUMA ? tCena > dura || (in.pressE && tCena > 2.f) : tCena > dura && (tm->destinoPronto() || tCena > 2.f * tm->config.vooMaximoS); // só pousa com a cidade pronta; se não ficar, volta e devolve
    if (viagem == V_VOANDO && !v.trans.ativa() && pronto) { viagem = V_CHEGADA; v.trans.iniciar(Transicao::VIAGEM, "CHEGADA", 0.9f, 1.6f); } in = FrameInput{}; return; }
  if (etapaRota != R_NADA) { if (f == Voo::NADA) { seguirRota(dt, v, m); v.player.teleport(JPH::RVec3(voo.p.x, voo.p.y + 0.6f, voo.p.z)); } else largarRota(v, f == Voo::SAIU ? "Rota cancelada. O combustível foi devolvido." : nullptr); }
  if (f == Voo::CAIU) { const bool heli = voo.tipo == Aeronaves::HELICOPTERO, alto = voo.parede || voo.vel > 14.f || voo.descida > 9.f; const int bit = heli ? 2 : 1; queda = {voo.choque, voo.yaw, voo.vel, voo.descida, heli, voo.parede, alto, !emprestado && !aula && (liberado & bit)}; if (alto && queda.dele) liberado &= ~bit; naves[std::size_t(voo.tipo == Aeronaves::HELICOPTERO)].fora = false; largar(v, m); naves[std::size_t(voo.tipo == Aeronaves::HELICOPTERO)].fora = false; Som::batida(1.f); caiu = true; if (!alto) v.vida = std::max(std::min(v.vida, 10.f), v.vida - 45.f); m.hosp.machucou(Hospital::QUEDA, alto ? 14.f : 7.f); if (aula) { aula = false; v.avisar("A aula terminou antes da hora. Tente de novo com mais calma!", 6.f); } if (trabalho >= CARGA_IDA) { trabalho = SEM; } return; }
  if (aula && voo.teto > 60.f && voo.pousos > 0) { aula = false; liberado |= voo.tipo == Aeronaves::HELICOPTERO ? 2 : 1; v.salvar = true; v.avisar("Aprovado! A aeronave é sua: voe quando quiser. Só não vale derrubar.", 7.f); v.noticias.anotar(Noticiario::VOO); Som::dinheiro(true); }
  if (trabalho == CARGA_IDA) { if (!*cargaNome && !cargaLugares.empty()) for (int t = 0; t < int(cargaLugares.size()) && !*cargaNome; ++t) for (int i = 0; i < int(m.guia.lugares.size()); ++i) if (float x, z; m.guia.lugares[std::size_t(i)].id == cargaLugares[std::size_t(cargas + t) % cargaLugares.size()] && m.idx.get(i, x, z)) { cargaX = x; cargaZ = z; cargaNome = m.guia.lugares[std::size_t(i)].nome.c_str(); }
    if (*cargaNome && !voo.noChao && std::hypot(voo.p.x - cargaX, voo.p.z - cargaZ) < 110.f && voo.altura < 220.f) { trabalho = CARGA_VOLTA; v.avisar("Carga solta de paraquedas! Volte e pouse no aeroporto.", 6.f); }
  } else if (trabalho == CARGA_VOLTA && voo.noChao && voo.vel < 3.f) { float u, t; campo.naPista(voo.p.x, voo.p.z, u, t); if (campo.pronto() && std::fabs(t) < 270.f && u > -60.f && u < campo.comprimento() + 60.f) { trabalho = SEM; ++cargas; v.dinheiro += gCarga; Som::dinheiro(true); char b[80]; std::snprintf(b, sizeof b, "Entrega aérea concluída: %s!", Hud::reais(gCarga)); v.avisar(b, 6.f); v.salvar = true; } }
  if (f == Voo::SAIU) { largar(v, m); in.pressE = false; }
  const float ly = in.lookYaw, lp = in.lookPitch; in = FrameInput{}; in.lookYaw = ly; in.lookPitch = lp;
}

void Aeroporto::desenharDentro(const Salas &s, Multidao *) const {
  if (s.tipo() != Planta::TERMINAL) return; const float reta = 2.f * MEIO_V, volta = PI * RAIO, P = 2.f * (reta + volta);
  const float giro = s.vao.f.yaw(0, 1);
  for (int k = 0; k < 9; ++k) { float a = std::fmod(tempo * 0.45f + P * float(k) / 9.f, P), u, w, yw; if (a < reta) { u = RAIO; w = -MEIO_V + a; yw = 0; } else if ((a -= reta) < volta) { const float g = a / RAIO; u = RAIO * std::cos(g); w = MEIO_V + RAIO * std::sin(g); yw = -g; } else if ((a -= volta) < reta) { u = -RAIO; w = MEIO_V - a; yw = PI; } else { const float g = (a - reta) / RAIO; u = -RAIO * std::cos(g); w = -MEIO_V - RAIO * std::sin(g); yw = PI - g; }
    if (k == malaCor && carregando) continue; const Vector3 p = daSala(s, ESTEIRA_U + u, 0.44f, ESTEIRA_V + w); DrawMesh(malinha[k % 3], mat, MatrixMultiply(MatrixMultiply(MatrixRotateX(-PI * 0.5f), MatrixRotateY(yw + giro)), MatrixTranslate(p.x, p.y + 0.13f, p.z))); }
}

void Aeroporto::painelVoos(float dt, const Hud::Fontes &f, const Vivo &v) {
  if (v.salas.tipo() != Planta::TERMINAL || (tTela -= dt) > 0) return; tTela = 0.5f; constexpr float W = 512; const Color am{255, 214, 70, 255}, br{236, 240, 246, 255}; char b[24]; const float agora = (float(v.dia) * 24.f + v.hora) * 60.f; const int base = int(agora) / cada + 1;
  BeginTextureMode(tela); ClearBackground(Color{10, 14, 22, 255}); DrawRectangle(0, 0, 512, 34, Color{30, 74, 124, 255}); Hud::texto(f.bold, "PARTIDAS", 12, 6, 20, WHITE, false); std::snprintf(b, sizeof b, "%02d:%02d", int(v.hora), int(v.hora * 60.f) % 60); Hud::texto(f.bold, b, W - 12 - Hud::largura(f.bold, b, 20), 6, 20, am, false);
  for (int r = 0; r < 5; ++r) { const int n = base + r, t = n * cada; const float y = 42.f + 36.f * float(r), falta = float(t) - agora; if (r % 2) DrawRectangle(0, int(y) - 4, 512, 36, Color{20, 26, 38, 255}); std::snprintf(b, sizeof b, "%02d:%02d", t / 60 % 24, t % 60); Hud::texto(f.bold, b, 12, y, 20, am, false);
    const int nd = foraDeCasa ? 0 : std::max(0, int(destinos.size()) - 1), no = int(outros.size()), q = (n * 5 + 3) % std::max(1, nd + no); const char *nome = r == 0 && temPassagem() ? nomePassagem() : q < nd ? destinos[std::size_t(q + 1)].nome.c_str() : no ? outros[std::size_t(q - nd)].c_str() : ""; float s = 20; if (const float l0 = Hud::largura(f.bold, nome, s); l0 > 218) s *= 218 / l0; Hud::texto(f.bold, nome, 88, y, s, br, false);
    std::snprintf(b, sizeof b, "P%d", r == 0 && temPassagem() ? 1 : 1 + n % 2); Hud::texto(f.bold, b, 318, y, 20, br, false); const bool atraso = n * 2654435761u >> 28 == 3 && r > 0; const char *st = falta < 5.f ? "ÚLTIMA CHAMADA" : falta < 15.f ? "EMBARQUE" : atraso ? "ATRASADO" : "NO HORÁRIO"; Hud::texto(f.bold, st, 362, y + 2, 15, falta < 5.f && int(tempo * 2.f) % 2 ? Color{120, 40, 40, 255} : falta < 5.f || atraso ? Color{255, 110, 90, 255} : falta < 15.f ? Color{110, 230, 130, 255} : Color{170, 182, 200, 255}, false); }
  EndTextureMode();
}

void Aeroporto::hud(const Hud::Fontes &f, float W, float H, bool toque) const {
  if (!voo.ativo) { if (carregando) { DrawRectangleRounded({W * 0.5f - 176.f, H - 92.f, 32.f, 38.f}, 0.2f, 4, MALAS[malaCor]); DrawRectangleLinesEx({W * 0.5f - 166.f, H - 102.f, 12.f, 11.f}, 2, Color{200, 204, 210, 255}); } return; }
  if (voo.auto_) { DrawRectangleRec({-2, -2, W + 4, H * 0.1f}, BLACK); DrawRectangleRec({-2, H * 0.9f, W + 4, H * 0.1f + 4}, BLACK);
    if (const int c = tm->voando(); c != TravelManager::NENHUMA) { // progresso de verdade: as etapas da cidade que já terminaram
      char b[120]; const float p = tm->progresso(), w = std::min(420.f, W * 0.6f), x = (W - w) * 0.5f; if (tm->destinoPronto()) std::snprintf(b, sizeof b, "Voando para %s", tm->nomeDe(c)); else std::snprintf(b, sizeof b, "Voando para %s · construindo a cidade: %s", tm->nomeDe(c), tm->etapa());
      Hud::texto(f.reg, b, W * 0.5f - Hud::largura(f.reg, b, 13) * 0.5f, H * 0.915f, 13, Color{230, 234, 240, 255}, false); DrawRectangleRec({x, H * 0.965f, w, 5}, Color{255, 255, 255, 50}); DrawRectangleRec({x, H * 0.965f, w * p, 5}, Color{255, 212, 0, 255}); return; }
    const char *t = toque ? "toque em E para pular" : "[E] pular a cena"; Hud::texto(f.reg, t, W * 0.5f - Hud::largura(f.reg, t, 13) * 0.5f, H * 0.93f, 13, Color{220, 224, 230, 200}, false); return; }
  const float x = W * 0.5f - 132.f, y = H - (toque ? 108.f : 66.f) /* no celular o relógio fica embaixo */; Hud::cartao(x, y, 264, 52, 200); char b[48]; const auto dado = [&](float px, const char *rot, const char *val, Color c) { Hud::texto(f.reg, rot, px, y + 7, 11, Color{180, 190, 204, 255}, false); Hud::texto(f.bold, val, px, y + 21, 21, c, false); };
  const bool heli = voo.tipo == Aeronaves::HELICOPTERO, lento = !heli && !voo.noChao && voo.vel < voo.aj.estol + 3.f; std::snprintf(b, sizeof b, "%.0f km/h", double(std::fabs(voo.kmh()))); dado(x + 12, "VELOCIDADE", b, lento ? Color{255, 90, 70, 255} : WHITE); std::snprintf(b, sizeof b, "%.0f m", double(voo.altura)); dado(x + 116, "ALTURA", b, WHITE); std::snprintf(b, sizeof b, "%.0f%%", double(voo.motor * 100.f)); dado(x + 196, "MOTOR", b, Color{255, 212, 0, 255});
  char q[130]; if (etapaRota == R_CAMINHO || nasNuvens()) { // quanto falta: o tempo mínimo e as etapas da cidade que já terminaram
    const int c = tm->voando(), para = c == TravelManager::NENHUMA ? tm->aqui() : c; const float p = nasNuvens() ? 1.f : std::min({tm->progresso(), tRota / tm->config.vooMinimoS, 0.97f}); if (nasNuvens()) std::snprintf(q, sizeof q, "Atravessando as nuvens · %s", tm->nomeDe(para)); else if (tm->destinoPronto() && tRota > tm->config.vooMinimoS && (voo.noChao || voo.altura <= 60.f)) std::snprintf(q, sizeof q, "Suba acima de 60 m para seguir até %s", tm->nomeDe(para)); else std::snprintf(q, sizeof q, "Rota: %s · faltam %.0f km", tm->nomeDe(para), double(tm->km(para) * (1.f - p)));
    DrawRectangleRec({x + 12, y + 47, 240, 3}, Color{255, 255, 255, 50}); DrawRectangleRec({x + 12, y + 47, 240.f * p, 3}, Color{255, 212, 0, 255}); } else q[0] = 0;
  const char *t = q[0] && !lento ? q : lento ? "VELOCIDADE BAIXA: abaixe o bico e acelere" : aula ? (voo.teto < 60.f ? (voo.noChao ? (heli ? "Aula: segure SOBE para decolar" : voo.vel > voo.aj.decola ? "Aula: puxe para cima agora!" : "Aula: vá até a pista e acelere tudo") : "Aula: suba acima de 60 m") : rota && voo.tempoNoAr < 45.f ? (toque ? "Aula: pouse com calma, ou ROTA para outra cidade" : "Aula: pouse com calma, ou [V] para outra cidade") : "Aula: agora desça devagar e pouse") : trabalho == CARGA_IDA ? (*cargaNome ? cargaNome : "Carga: decole para receber o destino") : trabalho == CARGA_VOLTA ? "Volte e pouse no aeroporto" : rota && voo.tempoNoAr < 45.f ? (toque ? "ROTA: voar para outra cidade do Brasil" : "[V] voar para outra cidade do Brasil") : voo.podeSair() ? (toque ? "E para sair da aeronave" : heli ? "[Espaço] sobe · [Shift] desce · [E] sair" : "[Shift] acelera · [Espaço] freia · [W] sobe · [E] sair") : nullptr;
  if (t) { char l1[120]; std::snprintf(l1, sizeof l1, trabalho == CARGA_IDA && *cargaNome && !lento ? "Carga: passe por cima de %s" : "%s", t); const float lw = Hud::largura(f.bold, l1, 14); Hud::cartao(W * 0.5f - lw * 0.5f - 10, y - 30, lw + 20, 25, 190); Hud::texto(f.bold, l1, W * 0.5f - lw * 0.5f, y - 25, 14, lento ? Color{255, 120, 90, 255} : Color{255, 226, 120, 255}, false); }
}
