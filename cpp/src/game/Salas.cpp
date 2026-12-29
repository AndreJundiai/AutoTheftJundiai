#include "game/Salas.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <algorithm>
#include <cmath>

namespace { constexpr std::uint8_t SEM = 255; constexpr float ROLANTE = 0.87f; /* m/s na escada rolante */ float girar(float de, float ate, float k) { float d = ate - de; while (d > PI) d -= 2 * PI; while (d < -PI) d += 2 * PI; return de + d * std::min(1.f, k); } }

void Salas::criar(Multidao *m, const Shader &mundo) { md = m; mat = LoadMaterialDefault(); mat.shader = mundo; }

void Salas::abrir(Planta::Tipo t, float px, float py, float pz, Physics &phys, int limite, bool comMorador) {
  montar(t, Moldura{px, pz, 1, 0, 0, 1}, py - FUNDO, Layer::STATIC, phys, limite, comMorador, true);
}

void Salas::abrirNoLugar(Planta::Tipo t, const Moldura &f, float y, Physics &phys, int limite, int porta_, bool comMorador) {
  Planta so; Plantas::montar(t, f, y, so); const float du = so.vao.u; // a planta tem a porta fora do meio: anda de lado até as duas portas baterem
  montar(t, Moldura{f.ox - f.ex * du, f.oz - f.ez * du, f.ex, f.ez, f.ix, f.iz}, y, Layer::SALA, phys, limite, comMorador); noLugar_ = true; porta = porta_; aberta = 0; pedeAbrir = false; onde(FiltroSala::RUA); filtroCam.soFixo = true;
  const Planta::Vao &q = planta.vao; vao = Passagem{f, q.meia, y, y + q.alto};
}

void Salas::passar(const Vector3 &p) {
  if (!noLugar_) return;
  const Planta::Vao &q = planta.vao; const float u = vao.u(p), v = vao.v(p); constexpr float LADO = 2.5f, FRENTE = 5.f, FOLGA = 0.05f;
  if (filtro.onde == FiltroSala::DENTRO) { if (v < -FOLGA || v > q.fundo + 1.f || std::fabs(u) > q.largo + std::fabs(q.u) + 1.f) onde(FiltroSala::RUA); else return; }
  if (aberta < 0.6f) { onde(FiltroSala::RUA); return; }
  const bool altura = std::fabs(p.y - vao.y0) < 2.5f;
  if (filtro.onde == FiltroSala::PORTA && altura && v > 0 && v < 1.5f && std::fabs(u) < q.meia) onde(FiltroSala::DENTRO);
  else onde(altura && std::fabs(u) < LADO && v > -FRENTE && v < 0.3f ? FiltroSala::PORTA : FiltroSala::RUA);
}

void Salas::montar(Planta::Tipo t, const Moldura &f, float y0, JPH::ObjectLayer camada, Physics &phys, int limite, bool comMorador, bool fechada) {
  fechar(phys); Plantas::montar(t, f, y0, planta, fechada); vao = Passagem{f, planta.vao.meia, y0, y0 + planta.vao.alto};
  planta.m.indexar(); malha = planta.m.upload(); planta.m = MeshData{};
  JPH::VertexList V; JPH::IndexedTriangleList I; V.reserve(planta.cv.size() / 3); I.reserve(planta.ci.size() / 3);
  for (std::size_t i = 0; i + 2 < planta.cv.size(); i += 3) V.push_back(JPH::Float3(planta.cv[i], planta.cv[i + 1], planta.cv[i + 2]));
  for (std::size_t i = 0; i + 2 < planta.ci.size(); i += 3) I.push_back(JPH::IndexedTriangle(planta.ci[i], planta.ci[i + 1], planta.ci[i + 2], 0));
  if (auto r = JPH::MeshShapeSettings(V, I).Create(); r.IsValid()) corpo = phys.bodies().CreateAndAddBody(JPH::BodyCreationSettings(r.Get(), JPH::RVec3::sZero(), JPH::Quat::sIdentity(), JPH::EMotionType::Static, camada), JPH::EActivation::DontActivate);
  planta.cv = {}; planta.ci = {}; id0 = 0;
  // gente: primeiro quem trabalha, depois o público até o limite do aparelho
  cabem = std::min(limite, int(N)); ocupado.fill(false); act.fill(false); gesto.fill(0); const int medico = md ? md->indice("tipo_medico") : -1, enfermeira = md ? md->indice("tipo_enfermeira") : -1, policial = md ? md->indice("tipo_policial_m") : -1; int q = 0;
  for (int volta = 0; volta < 2; ++volta) for (int i = 0; i < int(planta.postos.size()); ++i) {
    const std::uint8_t p = planta.postos[std::size_t(i)].papel; const bool equipe = p == Papel::ATENDENTE || p == Papel::MEDICO || p == Papel::ENFERMEIRA || p == Papel::CARCEREIRO;
    if (p == Papel::NINGUEM || p == Papel::VISITA || p == Papel::PORTA_EMERGENCIA || p == Papel::LEITO_LIVRE || p == Papel::JOGADOR || p == Papel::ASSENTO || p == Papel::TELEFONE || (p >= Papel::PORTA_IGREJA && p < Papel::N) || (p == Papel::MORADOR && !comMorador) || equipe != (volta == 0) || q >= limite) continue;
    const int k = nascer(i, p, p == Papel::MEDICO ? medico : equipe ? (t == Planta::PRISAO ? policial : enfermeira) : p == Papel::PRESO && md ? md->tipo(int(sorte() % 997u), 0) : -1, p == Papel::ANDARILHO && t == Planta::HOSPITAL && i % 2 == 0); if (k >= 0) ++q;
  }
  susto = 0; tSusto = 0; tAmb = 14; amb = 0; ambP = ambE = -1; tempo = 0; baloes.limpar(); if (md) md->esquecer();
}

void Salas::fechar(Physics &phys) {
  if (!montada()) return;
  if (malha.vertexCount) UnloadMesh(malha); malha = Mesh{};
  if (!corpo.IsInvalid()) { phys.bodies().RemoveBody(corpo); phys.bodies().DestroyBody(corpo); corpo = JPH::BodyID(); }
  noLugar_ = false; porta = -1; aberta = 0; onde(FiltroSala::RUA); planta = Planta{}; act.fill(false); baloes.limpar(); if (md) md->esquecer();
}

void Salas::habitar(const Planta *p, int limite) {
  pl = p; id0 = Multidao::ID_LIVRE; cabem = std::min(limite, int(N)); ocupado.fill(false); act.fill(false); gesto.fill(0); rola.fill(false); tempo = 0; baloes.limpar();
}
void Salas::esvaziar() { pl = &planta; act.fill(false); baloes.limpar(); }

int Salas::nascer(int postoI, std::uint8_t pap, int mod, bool mancando) {
  const Planta::Posto &g = pl->postos[std::size_t(postoI)];
  for (int i = 0; i < N; ++i) if (const auto k = std::size_t(i); !act[k]) {
    act[k] = true; x[k] = g.x; z[k] = g.z; y[k] = g.y; yaw[k] = g.yaw; papel[k] = pap; gesto[k] = 0; estado[k] = FICA; posto[k] = std::int16_t(postoI); no[k] = fim[k] = std::int16_t(g.no); manca[k] = mancando; rola[k] = false; mala[k] = pressa[k] = false;
    espera[k] = 1.f + float(sorte() % 60u) * 0.1f; fase[k] = float(sorte() % 100u) * 0.01f; modelo[k] = std::int16_t(mod >= 0 ? mod : md ? md->tipo(int(sorte() % 997u)) : 0); if (postoI < int(ocupado.size())) ocupado[std::size_t(postoI)] = true;
    return i;
  }
  return -1;
}

void Salas::mandar(int i, int p) { const auto k = std::size_t(i); if (posto[k] >= 0) ocupado[std::size_t(posto[k])] = false; posto[k] = std::int16_t(p); ocupado[std::size_t(p)] = true; fim[k] = std::int16_t(pl->postos[std::size_t(p)].no); estado[k] = ANDA; if (pl == &planta) y[k] = pl->entrada.y - 0.1f; }

/** Um passo do caminho: nó a nó e, no fim, até o lugar. true = chegou. */
bool Salas::andar(int i, float dt, float vel, float px, float pz) {
  const auto k = std::size_t(i); const Planta::Posto &g = pl->postos[std::size_t(posto[k])]; float ax = g.x, az = g.z; const bool ultimo = estado[k] == CHEGA;
  const Moldura &m = vao.f; const auto aoLado = [&m](float a, float b) { return a * m.ex + b * m.ez; }; const auto aoFundo = [&m](float a, float b) { return a * m.ix + b * m.iz; }; // a sala pode estar virada para qualquer lado
  if (!ultimo) { const auto &q = pl->nos[std::size_t(no[k])]; ax = q.x; az = q.z; if (papel[k] == Papel::FIEL && std::fabs(aoLado(q.x - x[k], q.z - z[k])) > 0.25f) if (const float a = aoFundo(q.x - x[k], q.z - z[k]); std::fabs(a) > 0.15f) { ax = x[k] + m.ix * a; az = z[k] + m.iz * a; } } // entre as cadeiras: primeiro sai da fila, depois anda ao longo dela
  else if (papel[k] == Papel::FIEL && g.no >= 0 && std::fabs(aoLado(g.x - x[k], g.z - z[k])) > 0.15f) { const auto &q = pl->nos[std::size_t(g.no)]; const float a = aoFundo(q.x - g.x, q.z - g.z); ax = g.x + m.ix * a; az = g.z + m.iz * a; }
  const float dx = ax - x[k], dz = az - z[k], d = std::hypot(dx, dz);
  if (pl != &planta) { const float ay = ultimo ? pl->nos[std::size_t(std::max<int>(g.no, 0))].y : pl->nos[std::size_t(no[k])].y, sobe = ay - y[k]; rola[k] = !ultimo && std::fabs(sobe) > 0.03f && d > 0.02f; // na rampa a altura acompanha o caminho
    if (rola[k]) { vel = ROLANTE; y[k] += sobe * std::min(1.f, vel * dt / d); } else if (d < 0.6f) y[k] = ay; }
  if (d < 0.12f || d < vel * dt) {
    if (ultimo && std::fabs(ax - g.x) + std::fabs(az - g.z) > 0.05f) { x[k] = ax; z[k] = az; return false; }
    if (!ultimo && (ax != pl->nos[std::size_t(no[k])].x || az != pl->nos[std::size_t(no[k])].z)) { x[k] = ax; z[k] = az; return false; }
    if (ultimo) { x[k] = g.x; z[k] = g.z; yaw[k] = girar(yaw[k], g.yaw, 10.f * dt); return true; }
    if (no[k] == fim[k]) { estado[k] = CHEGA; return false; }
    const std::uint8_t s = pl->prox[std::size_t(no[k] * MAX_NOS + fim[k])]; if (s == SEM) { estado[k] = CHEGA; return false; } no[k] = s; return false;
  }
  yaw[k] = girar(yaw[k], std::atan2(dx, dz), 9.f * dt);
  const float jx = px - x[k], jz = pz - z[k], jd = std::hypot(jx, jz); // o jogador no caminho: espera, ou passa de lado
  float lado = 0; if (!rola[k] && jd < 0.95f && jx * dx + jz * dz > 0) lado = (jx * dz - jz * dx) > 0 ? -1.f : 1.f;
  const float ux = dx / d, uz = dz / d, v = lado != 0 ? vel * 0.5f : vel; x[k] += (ux + uz * lado * 0.9f) * v * dt; z[k] += (uz - ux * lado * 0.9f) * v * dt; fase[k] += v * dt / (md ? md->passada(modelo[k], Multidao::ANDAR) : 1.4f);
  return false;
}

int Salas::sortearVisita(int i) {
  const int n = int(pl->postos.size()); const bool andarilho = papel[std::size_t(i)] == Papel::ANDARILHO;
  for (int t = 0; t < 24; ++t) { const int p = int(sorte() % unsigned(n)); const Planta::Posto &g = pl->postos[std::size_t(p)]; if (g.no >= 0 && !ocupado[std::size_t(p)] && g.papel == (andarilho ? Papel::ANDARILHO : Papel::VISITA)) return p; }
  if (andarilho) for (int t = 0; t < 12; ++t) { const int p = int(sorte() % unsigned(n)); if (pl->postos[std::size_t(p)].papel == Papel::ANDARILHO && p != posto[std::size_t(i)]) return p; }
  return -1;
}

/** De tempos em tempos a ambulância chega: enfermeira e paciente mancando entram pela porta da emergência até o leito livre. */
void Salas::ambulancia(float dt) {
  if (pl->tipo != Planta::HOSPITAL) return;
  tAmb -= dt; int porta = -1, leito = -1; for (int i = 0; i < int(pl->postos.size()); ++i) { const auto p = pl->postos[std::size_t(i)].papel; if (p == Papel::PORTA_EMERGENCIA) porta = i; if (p == Papel::LEITO_LIVRE) leito = i; }
  if (porta < 0 || leito < 0) return;
  const auto P = std::size_t(std::max(ambP, 0));
  switch (amb) {
  case 0: if (tAmb <= 0) { ambE = nascer(porta, Papel::ENFERMEIRA, md ? md->indice("tipo_enfermeira") : -1); ambP = nascer(porta, Papel::NINGUEM, -1, true); if (ambP >= 0) { mandar(ambP, leito); baloes.falar(900, "Chegou a ambulância! Emergência!", pl->postos[std::size_t(porta)].x, pl->entrada.y - 0.1f, pl->postos[std::size_t(porta)].z, 3.5f); amb = 1; } else tAmb = 20; } break;
  case 1: if (estado[P] == FICA) { y[P] = pl->postos[std::size_t(leito)].y; amb = 2; tAmb = 45; } break; // deitou
  case 2: if (tAmb <= 0) { mandar(ambP, porta); amb = 3; } break;                                        // alta: sai andando
  default: if (estado[P] == FICA) { act[P] = false; ocupado[std::size_t(porta)] = false; if (ambE >= 0) act[std::size_t(ambE)] = false; ambP = ambE = -1; amb = 0; tAmb = 25; } break;
  }
}

void Salas::update(float dt, float px, float pz) {
  if (!montada()) return;
  tempo += dt; baloes.update(dt); ambulancia(dt); if (tosseEm > 0) tosseEm -= dt;
  const bool hosp = pl->tipo == Planta::HOSPITAL;
  for (int i = 0; i < N; ++i) {
    const auto k = std::size_t(i); if (!act[k]) continue;
    if (papel[k] == Papel::MORADOR && ativa() && morador(i, dt, px, pz)) continue;
    if (estado[k] == FICA) {
      if ((espera[k] -= dt) > 0) continue;
      if (papel[k] == Papel::MEDICO || papel[k] == Papel::ENFERMEIRA || papel[k] == Papel::CARCEREIRO || papel[k] == Papel::ANDARILHO) { const int p = sortearVisita(i); if (p >= 0) mandar(i, p); espera[k] = 3.f + float(sorte() % 50u) * 0.1f; }
      else { espera[k] = 7.f + float(sorte() % 160u) * 0.1f;
        if (hosp && (papel[k] == Papel::ESPERA || papel[k] == Papel::ACAMADO) && tosseEm <= 0 && std::hypot(px - x[k], pz - z[k]) < 11.f) { ++tosses; tosseEm = 2.5f; baloes.falar(i, sorte() % 3u ? "cof, cof…" : "Atchim!", x[k], y[k] - (papel[k] == Papel::ACAMADO ? 0.9f : 0.45f), z[k], 1.6f); } }
    } else if (andar(i, dt, pressa[k] ? 3.6f : manca[k] ? 0.62f : papel[k] == Papel::ANDARILHO ? 1.0f : 1.35f, px, pz)) { estado[k] = FICA; espera[k] = 3.f + float(sorte() % 50u) * 0.1f; }
  }
}

/** Dono da casa: leva um susto, corre para o telefone e, se o jogador ainda estiver lá, chama a polícia. */
bool Salas::morador(int i, float dt, float px, float pz) {
  const auto k = std::size_t(i); tSusto += dt; const float alto = pl->entrada.y - 0.1f;
  if (susto == 0) {
    yaw[k] = girar(yaw[k], std::atan2(px - x[k], pz - z[k]), 6.f * dt); if (tSusto < 0.9f) return true;
    susto = 1; tSusto = 0; baloes.falar(i, "Ei! Quem é você?! Sai da minha casa!", x[k], alto, z[k], 3.2f);
    for (int p = 0; p < int(pl->postos.size()); ++p) if (pl->postos[std::size_t(p)].papel == Papel::TELEFONE) mandar(i, p);
  } else if (estado[k] != FICA) { if (tSusto > 0.7f && andar(i, dt, 2.7f, px, pz)) { estado[k] = FICA; susto = 2; tSusto = 0; baloes.falar(i, "Alô, polícia? Tem uma pessoa estranha aqui dentro!", x[k], alto, z[k], 4.5f); } }
  else if (susto == 2 && tSusto > 6.f) { susto = 3; tSusto = 0; baloes.falar(i, "Eles já estão vindo!", x[k], alto, z[k], 3.f); }
  return true;
}

int Salas::acao(float px, float pz, const char **texto, float py) const {
  if (!ativa()) return 0;
  int b = 0; float bd = 1e9f; for (const Planta::Acao &a : pl->acoes) if (const float d = std::hypot(a.x - px, a.z - pz); d < a.raio && d < bd && (py == SEM_Y || std::fabs(a.y - py) < 1.6f)) { bd = d; b = a.id; if (texto) *texto = a.texto; }
  return b;
}

const Planta::Posto *Salas::lugar(std::uint8_t p) const { for (const Planta::Posto &g : pl->postos) if (g.papel == p) return &g; return nullptr; }

const Planta::Posto *Salas::lugarPerto(std::uint8_t p, float px, float pz, float py) const { const Planta::Posto *b = nullptr; float bd = 1e9f; for (const Planta::Posto &g : pl->postos) if (const float d = std::hypot(g.x - px, g.z - pz); g.papel == p && d < bd && (py == SEM_Y || std::fabs(g.y - py) < 1.6f)) { bd = d; b = &g; } return b; }

Multidao::Clipe Salas::pose(int q, Multidao &md, int i, float t, float &f, float &y) {
  const auto toca = [&](Multidao::Clipe c) { f = t / Multidao::duracao(c); return c; }; md.trabalhando = true;
  switch (q) {
  case Gesto::SENTA: f = 0.5f; return Multidao::SENTAR;
  case Gesto::ORA_SENTADO: md.pega = Multidao::MAOS_JUNTAS; md.cabisbaixo = 0.5f; f = 0.5f; return Multidao::SENTAR;
  case Gesto::BATE: md.pega = Multidao::BAQUETAS; f = 0.5f; return Multidao::SENTAR;
  case Gesto::DUAS_MAOS: md.pega = Multidao::MAOS_ALTAS; md.cabisbaixo = -0.22f; return toca(Multidao::PARADO);
  case Gesto::UMA_MAO: md.pega = Multidao::MAO_ALTA; md.cabisbaixo = i % 2 ? 0.2f : -0.15f; return toca(Multidao::PARADO);
  case Gesto::ORA: md.pega = Multidao::MAOS_JUNTAS; md.cabisbaixo = 0.45f; return toca(Multidao::PARADO);
  case Gesto::AJOELHA: md.pega = Multidao::MAOS_JUNTAS; md.cabisbaixo = 0.5f; md.joelhos = true; (void)y; return toca(Multidao::PARADO);
  case Gesto::CANTA: md.pega = Multidao::MICROFONE; return toca(Multidao::PARADO);
  case Gesto::CANTA_PALMA: md.pega = Multidao::PALMAS; return toca(Multidao::PARADO);
  case Gesto::VIOLAO: md.pega = Multidao::TOCAR; return toca(Multidao::PARADO);
  case Gesto::TECLA: md.pega = Multidao::TECLAS; md.cabisbaixo = 0.25f; return toca(Multidao::PARADO);
  case Gesto::ACENA: return toca(Multidao::ACENAR);
  case Gesto::FALA: case Gesto::CONVERSA: return toca(Multidao::CONVERSAR);
  default: return toca(Multidao::PARADO);
  }
}

void Salas::escrever(const Font &fonte, const Planta::Placa &p) {
  const float t = 40.f, e = p.tam / t; const Vector2 m = MeasureTextEx(fonte, p.texto, t, 0);
  rlPushMatrix(); rlTranslatef(p.x, p.y, p.z); rlRotatef(p.yaw * RAD2DEG, 0, 1, 0); rlScalef(e, -e, e); DrawTextEx(fonte, p.texto, {-m.x * 0.5f, -m.y * 0.5f}, t, 0, p.cor); rlPopMatrix();
}
void Salas::desenhar(const Camera3D &cam, const Font &fonte, const Texture2D *tela) const {
  if (!montada()) return;
  if (malha.vertexCount) DrawMesh(malha, mat, MatrixIdentity());
  if (!md || !md->pronto()) return;
  const Vector3 fr = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
  if (acessorios) acessorios->quadro(0, cam.position, nullptr);
  md->comecar();
  for (int i = 0; i < N; ++i) {
    const auto k = std::size_t(i); if (!act[k]) continue;
    const float dx = x[k] - cam.position.x, dz = z[k] - cam.position.z; if (dx * fr.x + dz * fr.z < -1.6f || dx * dx + dz * dz > 34.f * 34.f) continue;
    if (fresta.usa && !fresta.ve(cam.position, {x[k], y[k] + 0.9f, z[k]}, 0.6f)) continue;
    const Planta::Posto &g = pl->postos[std::size_t(posto[k])]; Multidao::Clipe c = Multidao::PARADO; float f = tempo / 3.2f + fase[k], ax = x[k], az = z[k], ay = y[k], inc = 0;
    if (papel[k] == Papel::MORADOR && susto > 0) { c = estado[k] != FICA ? Multidao::CORRER : susto >= 2 ? Multidao::LIGACAO : Multidao::REAGIR; f = estado[k] != FICA ? fase[k] * 0.6f : tempo / Multidao::duracao(c); }
    else if (rola[k]) { c = Multidao::PARADO; f = tempo / Multidao::duracao(c) + fase[k]; }
    else if (estado[k] != FICA) { c = pressa[k] ? Multidao::CORRER : Multidao::ANDAR; f = pressa[k] ? fase[k] * 0.6f : fase[k]; if (manca[k]) inc = 0.10f * std::sin(f * 2.f * PI); }
    else if (gesto[k]) { c = pose(gesto[k], *md, i, tempo + fase[k] * 9.f, f, ay); if (g.pose == Planta::SENTADO && c != Multidao::SENTAR) { ax += std::sin(yaw[k]) * 0.46f; az += std::cos(yaw[k]) * 0.46f; } } // de pé na frente da cadeira
    else if (g.pose == Planta::DEITADO) { c = Multidao::DEITAR; f = 0.999f; ax = g.x + std::sin(g.yaw) * 1.95f; az = g.z + std::cos(g.yaw) * 1.95f; }
    else if (g.pose == Planta::SENTADO) { c = Multidao::SENTAR; f = 0.5f; }
    else if (papel[k] == Papel::MEDICO || papel[k] == Papel::ENFERMEIRA || papel[k] == Papel::CARCEREIRO || papel[k] == Papel::PRESO) { c = i % 2 ? Multidao::CONVERSAR : Multidao::OLHAR; f = tempo / Multidao::duracao(c) + fase[k]; }
    else if (papel[k] == Papel::ATENDENTE) { c = i % 2 ? Multidao::TELEFONE : Multidao::PARADO; f = tempo / Multidao::duracao(c) + fase[k]; }
    const int id = id0 ? id0 + i : i < Multidao::ID_JOGADOR ? i : i + 1;
    const bool varre = acessorios && papel[k] == Papel::FAXINA; if (varre) { md->pega = Acessorios::pega(Acessorios::VASSOURA); md->trabalhando = estado[k] == FICA; }
    md->desenhar(modelo[k], c, f, ax, ay, az, yaw[k], id, inc); // deitado: os pés ficam na ponta de fora e a cabeça no travesseiro
    if (acessorios && mala[k]) acessorios->vestir(*md, Acessorios::MALETA, i % Acessorios::MAX, ax, ay, az, yaw[k], g.pose != Planta::SENTADO || estado[k] != FICA, false);
    if (varre) acessorios->vestir(*md, Acessorios::VASSOURA, i % Acessorios::MAX, ax, ay, az, yaw[k], true, false);
    if (acessorios && gesto[k] == Gesto::VIOLAO) acessorios->vestir(*md, Acessorios::VIOLAO, i % Acessorios::MAX, ax, ay, az, yaw[k], true, false);
  }
  md->fim(); if (acessorios) acessorios->desenhar();
  if (tela && tela->id) for (const Planta::Tela &q : pl->telas) { // imagem da TV: brilha sozinha
    const Vector3 r{std::cos(q.yaw) * q.w * 0.5f, 0, -std::sin(q.yaw) * q.w * 0.5f}; const float h = q.h * 0.5f;
    rlDisableBackfaceCulling(); rlSetTexture(tela->id); rlBegin(RL_QUADS); rlColor4ub(255, 255, 255, 255);
    rlTexCoord2f(0, 0); rlVertex3f(q.x - r.x, q.y - h, q.z - r.z); rlTexCoord2f(1, 0); rlVertex3f(q.x + r.x, q.y - h, q.z + r.z); rlTexCoord2f(1, 1); rlVertex3f(q.x + r.x, q.y + h, q.z + r.z); rlTexCoord2f(0, 1); rlVertex3f(q.x - r.x, q.y + h, q.z - r.z);
    rlEnd(); rlSetTexture(0); rlDrawRenderBatchActive(); rlEnableBackfaceCulling();
  }
  // placas: texto do atlas da fonte, só as de frente e perto
  rlDisableBackfaceCulling();
  for (const Planta::Placa &p : pl->placas) {
    const float dx = p.x - cam.position.x, dz = p.z - cam.position.z; if (dx * dx + dz * dz > 20.f * 20.f || dx * std::sin(p.yaw) + dz * std::cos(p.yaw) > -0.05f || dx * fr.x + dz * fr.z < 0) continue;
    escrever(fonte, p);
  }
  rlDrawRenderBatchActive(); rlEnableBackfaceCulling();
}
