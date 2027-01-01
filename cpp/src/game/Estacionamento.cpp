#include "core/Dinheiro.hpp"
#include "world/GaragemShopping.hpp"
#include "game/Estacionamento.hpp"
#include "audio/Som.hpp"
#include "render/Multidao.hpp"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
constexpr float ESCONDE = 60.f /* m para baixo: corpo recolhido */, VE = 130.f /* m em que há carros e guarda */, FURA = 3.f /* m/s: abaixo disso a cancela segura o carro */;
constexpr CarType TIPOS[6] = {CarType::HATCH, CarType::SEDAN, CarType::SUV, CarType::PICAPE, CarType::HATCH, CarType::FURGAO};
constexpr Color CORES[8] = {{236, 236, 232, 255}, {146, 150, 156, 255}, {30, 32, 36, 255}, {158, 32, 34, 255}, {44, 74, 120, 255}, {196, 190, 172, 255}, {84, 92, 88, 255}, {210, 120, 36, 255}};
JPH::BodyID caixa(Physics &p, float hx, float hy, float hz) { return p.bodies().CreateAndAddBody(JPH::BodyCreationSettings(new JPH::BoxShape(JPH::Vec3(hx, hy, hz), 0.02f), JPH::RVec3(0, -200, 0), JPH::Quat::sIdentity(), JPH::EMotionType::Static, Layer::STATIC), JPH::EActivation::DontActivate); }
void por(Physics &p, JPH::BodyID id, float x, float y, float z, float yaw) { p.bodies().SetPositionAndRotation(id, JPH::RVec3(x, y, z), JPH::Quat::sRotation(JPH::Vec3::sAxisY(), yaw), JPH::EActivation::DontActivate); }
void tirar(Physics &p, JPH::BodyID &id) { if (id.IsInvalid()) return; p.bodies().RemoveBody(id); p.bodies().DestroyBody(id); id = JPH::BodyID(); }
/** Malha com uma caixa por cor. */
void cubo(MeshData &m, Vector3 a, Vector3 b, Color c, float mt = Mat::LISO) {
  const Vector3 q[8] = {{a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, a.y, b.z}, {a.x, a.y, b.z}, {a.x, b.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}}, meio = Vector3Scale(Vector3Add(a, b), 0.5f);
  constexpr int F[6][4] = {{4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}, {0, 1, 2, 3}}; m.mat = mt; for (const auto &k : F) m.quadOut(q[k[0]], q[k[1]], q[k[2]], q[k[3]], c, meio); m.mat = Mat::LISO;
}
}

void Estacionamento::criar(const Shader &mundo, const Multidao *m) {
  md = m; mat = LoadMaterialDefault(); mat.shader = mundo;
  MeshData b; constexpr float comp = 2 * Patio::VAO - 0.25f; for (int k = 0; k < 6; ++k) cubo(b, {comp * float(k) / 6.f, -0.05f, -0.03f}, {comp * float(k + 1) / 6.f, 0.05f, 0.03f}, k % 2 ? Color{206, 40, 36, 255} : Color{238, 238, 234, 255}); barra = b.upload(); { MeshData q; cubo(q, {-2.6f, -1.68f, -0.04f}, {2.6f, 1.68f, 0.04f}, Color{44, 46, 50, 255}); portao = q.upload(); }
  guarda = md ? md->indice("tipo_policial_m") : -1; manob = md ? md->indice("tiao") : -1;
}
void Estacionamento::descarregar(Physics &phys) { for (Braco &b : braco) tirar(phys, b.corpo); for (Parado &p : parado) tirar(phys, p.corpo); tirar(phys, fila.corpo); if (barra.vertexCount) UnloadMesh(barra); barra = {}; if (portao.vertexCount) UnloadMesh(portao); portao = {}; if (mat.maps) MemFree(mat.maps); mat = {}; patio.reset(); }

void Estacionamento::lugar(std::shared_ptr<const Patio> p, const DadosShopping::PatioDados *dd, Physics &phys) {
  if (p == patio) return; esvaziar(phys); patio = std::move(p); d = dd; noPortao = -1; fila.fase = 0; tTroca = 0; repor = patio && carro >= 0 && vaga >= 0; if (!patio) { for (Braco &b : braco) if (!b.corpo.IsInvalid()) por(phys, b.corpo, 0, -200, 0, 0); return; }
  for (int k = 0; k < 2; ++k) { Braco &b = braco[std::size_t(k)]; if (b.corpo.IsInvalid()) b.corpo = caixa(phys, Patio::VAO - 0.1f, 0.45f, 0.06f); b.ang = 0; b.abre = false; b.corpoFora = true; corpoDaBarra(k, phys); }
}
void Estacionamento::corpoDaBarra(int k, Physics &phys) {
  Braco &b = braco[std::size_t(k)]; const bool fora = b.ang > 0.45f || b.quebradaAte > 0; if (fora == b.corpoFora || !patio) return; b.corpoFora = fora;
  const float a = patio->centroCancela(k), w = patio->cancela; const Vector3 q = patio->p(a, w, patio->alto(a, w) + (fora ? -ESCONDE : 0.65f)); por(phys, b.corpo, q.x, q.y, q.z, patio->rumo(0, 1));
}
bool Estacionamento::vagaCheia(int i, Vehicle *const *cars, int n, Physics &phys) const {
  const Patio::Vaga &g = patio->vagas[std::size_t(i)]; for (const Parado &p : parado) if (p.vaga == i) return true;
  for (int k = 0; k < n; ++k) { const Vector3 c = cars[k]->position(phys); if (std::hypot(c.x - g.x, c.z - g.z) < 3.2f) return true; } return false;
}
void Estacionamento::ocupar(int i, int nova, Physics &phys) {
  Parado &p = parado[std::size_t(i)]; p.vaga = nova; if (nova < 0) { if (!p.corpo.IsInvalid()) por(phys, p.corpo, 0, -200, 0, 0); return; }
  p.tipo = TIPOS[sorte() % 6u]; p.cor = CORES[sorte() % 8u]; const Patio::Vaga &g = patio->vagas[std::size_t(nova)]; if (p.corpo.IsInvalid()) p.corpo = caixa(phys, 0.92f, 0.7f, 2.15f); por(phys, p.corpo, g.x, g.y + 0.75f, g.z, g.yaw);
}
void Estacionamento::esvaziar(Physics &phys) { for (int i = 0; i < PARADOS; ++i) if (parado[std::size_t(i)].vaga >= 0) ocupar(i, -1, phys); if (!fila.corpo.IsInvalid()) por(phys, fila.corpo, 0, -200, 0, 0); fila.fase = 0; }

// ---------------------------------------------------------------- preço
/** Preço cheio do tíquete até agora, sem descontar o que já foi pago. */
float Estacionamento::tarifa(float r) const {
  if (!d || !tiquete.ativo) return 0; const DadosShopping::Tarifa &t = tiquete.moto ? d->moto : d->carro; const float h = r - tiquete.entrou; if (h * 60.f <= t.gratis || (d->almoco > 0 && almocou >= d->almoco)) return 0;
  return t.valor + (t.hora > 0 && h > t.ate ? t.hora * std::ceil(h - t.ate) : 0.f);
}
float Estacionamento::devido(float r) const { return !d ? 0.f : !tiquete.ativo ? d->perdido : std::max(0.f, tarifa(r) - tiquete.pago); }
/** Pode sair: grátis, ou pagou e ainda está no prazo (minutos do jogo, com um mínimo de segundos de verdade). */
bool Estacionamento::liberado(float r) const { return tiquete.ativo && (tarifa(r) <= 0 || (tiquete.pagoEm >= 0 && ((r - tiquete.pagoEm) * 60.f <= d->saida || tiquete.real < d->saidaReal))); }

// ---------------------------------------------------------------- por quadro
void Estacionamento::update(float dt, Vivo &v, Vehicle *const *cars, int n, int dirige, const Vector3 &olho, float movimento, float almoco, const DadosShopping &dados, bool fraco) {
  relogio = v.relogio(); almocou = almoco; if (tiquete.pagoEm >= 0) tiquete.real += dt; buzina = std::max(0.f, buzina - dt); tAviso = std::max(0.f, tAviso - dt); fase += dt; baloes.update(dt); if (!patio || !d) return;
  if (repor && dirige != carro) { repor = false; if (carro < n && vaga < int(patio->vagas.size())) { const Patio::Vaga &g = patio->vagas[std::size_t(vaga)]; cars[carro]->teleport(v.phys, g.x, g.y + 0.8f, g.z, g.yaw); } } // jogo salvo: o carro continua na vaga
  const Vector3 pj = dirige >= 0 ? cars[dirige]->position(v.phys) : v.player.position(); float a, w; patio->local(olho.x, olho.z, a, w); const float longe = std::max({-a, a - patio->L, -w, w - patio->fundo, 0.f});
  if (longe > VE) { if (parado[0].vaga >= 0 || fila.fase) esvaziar(v.phys); tTroca = 0; } else if ((tTroca -= dt) <= 0) { // chega e sai carro longe dos olhos
    const bool cheio = tTroca > -1.f && parado[0].vaga >= 0; tTroca = 12.f; const int N = int(patio->vagas.size()), quer = std::clamp(int(movimento * float(fraco ? 8 : PARADOS)), 2, fraco ? 8 : PARADOS);
    for (int i = 0; i < PARADOS; ++i) { Parado &p = parado[std::size_t(i)]; const auto perto = [&](int g) { const Patio::Vaga &q = patio->vagas[std::size_t(g)]; return std::hypot(q.x - pj.x, q.z - pj.z) < 34.f; };
      if (p.vaga >= 0 && (i >= quer || (cheio && sorte() % 6u == 0)) && !perto(p.vaga)) ocupar(i, -1, v.phys);
      if (p.vaga < 0 && i < quer) for (int t = 0; t < 8; ++t) { const int g = int(sorte() % unsigned(N)); if (patio->vagas[std::size_t(g)].tipo != Patio::COMUM || g == vaga || vagaCheia(g, cars, n, v.phys) || (cheio && perto(g))) continue; ocupar(i, g, v.phys); break; } }
  }
  cancelas(dt, v, cars, n, dirige, dados);
  // desceu do carro dentro do pátio: guarda a vaga
  if (dirigia >= 0 && dirige < 0 && !cars[dirigia]->tombada) { const Vector3 c = cars[dirigia]->position(v.phys); if (patio->dentro(c.x, c.z)) { carro = dirigia; vaga = -1; float bd = 1.9f; for (int i = 0; i < int(patio->vagas.size()); ++i) { const Patio::Vaga &g = patio->vagas[std::size_t(i)]; if (const float q = std::hypot(c.x - g.x, c.z - g.z); q < bd) { bd = q; vaga = i; } }
      char b[150]; if (vaga >= 0) { const auto t = patio->vagas[std::size_t(vaga)].tipo; const bool errada = t == Patio::PCD || t == Patio::IDOSO; std::snprintf(b, sizeof b, errada ? "Guarda: \"Essa vaga é reservada, hein? Estou de olho.\" (Meu carro: %s)" : "Meu carro: %s. Está anotado no celular.", nomeDaVaga()); v.avisar(b, 5.f); } else v.avisar("Guarda: \"Aí não é vaga, não!\"", 4.f); v.salvar = true; } }
  dirigia = dirige;
  if (buscar >= 0 && buscar < n) { const Patio::Ponto &g = patio->entrega; cars[buscar]->teleport(v.phys, g.x, g.y + 0.8f, g.z, patio->rumo(0, -1)); vaga = -1; buscar = -1; }
  // lava-rápido
  if (tLava >= 0 && (tLava += dt) > 4.f) { tLava = -1; ++lavagens; const auto &F = dados.falas[DadosShopping::F_LAVA]; v.avisar(F[std::size_t(dita++) % F.size()].c_str(), 5.f); }
}

void Estacionamento::cancelas(float dt, Vivo &v, Vehicle *const *cars, int n, int dirige, const DadosShopping &dados) {
  (void)n; noPortao = -1; naLava = 0; bool preso = false; const float A = patio->cancela; float vel = 0, meio = 0, rumoW = 0;
  if (dirige >= 0) { Vehicle &c = *cars[dirige]; tipoAtual = c.type; const Vector3 p = c.position(v.phys), f = c.forward(v.phys); patio->local(p.x, p.z, ja, jaw); vel = c.speed(v.phys); meio = carSpec(c.type).halfL; rumoW = -(f.x * patio->f.ix + f.z * patio->f.iz) * (vel < 0 ? -1.f : 1.f); // rumoW > 0: vai para dentro do pátio
    { float la, lw; patio->local(patio->lava.x, patio->lava.z, la, lw); naLava = std::fabs(ja - la) < 1.6f && std::fabs(jaw - lw) < 1.9f && std::fabs(vel) < 1.f && !duasRodas(c.type); } }
  for (int k = 0; k < 2; ++k) {
    Braco &b = braco[std::size_t(k)]; if (b.quebradaAte > 0 && relogio > b.quebradaAte) b.quebradaAte = 0;
    const bool naFaixa = dirige >= 0 && std::fabs(ja - patio->centroCancela(k)) < Patio::VAO + 0.4f; const float ate = k ? jaw - A : A - jaw; // m do carro até o braço, do lado de quem chega
    if (naFaixa && ate > 0 && ate < meio + 3.6f && std::fabs(vel) < 2.f) noPortao = k;
    const bool batendo = naFaixa && ate > 0 && ate - meio < std::fabs(vel) * 0.05f + 0.25f && (k ? rumoW < -0.5f : rumoW > 0.5f) && std::fabs(vel) > FURA;
    if (batendo && !b.quebradaAte && b.ang < 0.45f) { // furou: quebra, perde um pouco de velocidade e o guarda anota a placa
      b.quebradaAte = relogio + 24.f; ++furadas; estrela = 1; auto &bi = v.phys.bodies(); bi.SetLinearVelocity(cars[dirige]->body, bi.GetLinearVelocity(cars[dirige]->body) * 0.85f); Som::batida(0.6f);
      const auto &F = dados.falas[DadosShopping::F_FURA]; const char *t = F[std::size_t(dita++) % F.size()].c_str(); baloes.falar(1, t, patio->guarda.x, patio->guarda.y, patio->guarda.z, 5.f); v.avisar(t, 5.f); if (k) { tiquete = {}; carro = vaga = -1; }
    }
    if (k == 1 && noPortao == 1) { if (liberado(relogio) || b.quebradaAte > 0) b.abre = true; else { preso = !b.abre; if (tAviso <= 0 && !b.abre) { tAviso = 9.f; char t[150]; std::snprintf(t, sizeof t, tiquete.ativo ? "Tíquete não pago: %s. Pague no totem PAGUE AQUI." : "Sem tíquete: %s. Pague no totem PAGUE AQUI.", Hud::reais(devido(relogio))); v.avisar(t, 5.f); } } }
    const bool passou = naFaixa && ate < -(meio + 0.5f), sumiu = !naFaixa || ate > meio + 9.f; const bool vaiFila = k == 1 && fila.fase == 3;
    if (b.abre && (passou || sumiu) && !vaiFila) { b.abre = false; if (k == 1 && passou) { ++saidas; tiquete = {}; carro = vaga = -1; { char t[96]; std::snprintf(t, sizeof t, "Boa viagem! Volte sempre ao %s.", dados.centro[&dados.centro[0].patio == d ? 0 : 1].nome.c_str()); v.avisar(t, 3.5f); } v.salvar = true; } }
    b.ang += std::clamp((b.abre || vaiFila ? 1.f : 0.f) - b.ang, -dt * 1.1f, dt * 1.6f); corpoDaBarra(k, v.phys);
  }
  atras(dt, v, preso, dados);
}

/** Carro que chega atrás de quem travou a saída: espera, buzina, reclama e sai depois. */
void Estacionamento::atras(float dt, Vivo &v, bool preso, const DadosShopping &dados) {
  Fila &f = fila; tEspera = preso ? tEspera + dt : 0; const float L = patio->L, a1 = L - 3.f, curva = 2.6f, w1 = 19.f;
  if (!f.fase) { if (tEspera < 4.f) return; f = {1, 0, 0, 0, 0, 0, 0, TIPOS[sorte() % 5u], CORES[sorte() % 8u], f.corpo}; if (f.corpo.IsInvalid()) f.corpo = caixa(v.phys, 0.92f, 0.7f, 2.15f); }
  // caminho: pela faixa de trás até a ponta, curva e fila da saída
  const bool cob = patio->coberto; const float reta = 13.f - curva, arco = curva * PI * 0.5f, vai = reta + arco + (w1 - curva); const auto onde = [&](float s, float &a, float &w, float &da, float &dw) { if (cob) { a = patio->meio[1]; w = patio->cancela + 26.f - s; da = 0; dw = -1; } /* garagem: a pista da saída é reta */ else if (s < reta) { a = a1 - 13.f + s; w = w1; da = 1; dw = 0; } else if (s < reta + arco) { const float g = (s - reta) / curva; a = a1 - curva + curva * std::sin(g); w = w1 - curva + curva * std::cos(g); da = std::cos(g); dw = -std::sin(g); } else { a = a1; w = w1 - curva - (s - reta - arco); da = 0; dw = -1; } };
  const Vector3 pj = v.player.position(); float pa, pw; patio->local(pj.x, pj.z, pa, pw); const bool noCarro = dirigia >= 0 && noPortao >= 0;
  const float zero = cob ? patio->cancela + 26.f : vai /* s em que w = 0 */, para = zero - (noCarro || preso ? jaw + 5.6f : patio->cancela + 2.9f); float alvo = para;
  if (f.fase == 3) alvo = 1e9f; else if (f.fase == 2 && !preso) { if ((f.t += dt) > 3.f) { f.fase = 3; f.t = 0; } } else if (f.fase == 2) f.t = 0;
  float a, w, da, dw; onde(f.s, a, w, da, dw); { const float x = pa - a, y = pw - w, fr = x * da + y * dw, la = std::fabs(x * dw - y * da); if (dirigia < 0 && fr > 0 && fr < 5.5f && la < 1.6f) alvo = f.s; } // alguém a pé na frente: espera
  { const float x = ja - a, y = jaw - w, fr = x * da + y * dw, la = std::fabs(x * dw - y * da); if (dirigia >= 0 && fr > 0 && fr < 6.f && la < 2.f) alvo = std::min(alvo, f.s); }
  f.s = std::min(std::max(f.s, alvo), f.s + dt * 3.6f); if (f.fase == 1 && f.s > para - 0.4f) f.fase = 2; onde(f.s, a, w, da, dw); f.a = a; f.w = w; f.yaw = patio->rumo(da, dw);
  const Vector3 q = patio->p(a, w, patio->alto(a, std::max(0.f, w)) + 0.75f); por(v.phys, f.corpo, q.x, q.y, q.z, f.yaw);
  if (f.fase == 2 && preso && (f.disse -= dt) <= 0) { f.disse = 6.f; buzina = 0.55f; const auto &F = dados.falas[DadosShopping::F_CANCELA]; baloes.falar(2, F[std::size_t(dita++) % F.size()].c_str(), q.x, q.y + 0.3f, q.z, 4.f); }
  if (w < -5.5f || (f.fase != 2 && !patio->dentro(pj.x, pj.z, 60.f))) { f.fase = 0; por(v.phys, f.corpo, 0, -200, 0, 0); }
}

// ---------------------------------------------------------------- ações
bool Estacionamento::acaoNoCarro(Vivo &v) {
  if (!patio || !d || dirigia < 0) return false; char b[150];
  if (noPortao == 0 && !braco[0].abre && !braco[0].quebradaAte) {
    if (!tiquete.ativo || carro < 0) { tiquete = {true, duasRodas(tipoAtual), relogio, -1, 0, 0}; }
    braco[0].abre = true; Som::apito(); std::snprintf(b, sizeof b, "Tíquete das %02d:%02d. %.0f min grátis, depois %s. Pague no totem antes de sair.", int(v.hora), int(v.hora * 60.f) % 60, double((tiquete.moto ? d->moto : d->carro).gratis), Hud::reais((tiquete.moto ? d->moto : d->carro).valor)); v.avisar(b, 6.f); v.salvar = true; return true;
  }
  if (naLava && tLava < 0) { std::snprintf(b, sizeof b, "Lavagem completa, com cera e cheirinho de uva. O carro sai brilhando (o amassado continua)."); v.painel.abrir(P_LAVA, d->lavaNome.c_str(), b); std::snprintf(b, sizeof b, "Lavar · %s", Hud::reais(d->lavagem)); v.painel.botao(1, b, v.dinheiro >= d->lavagem); return true; }
  return false;
}
bool Estacionamento::acao(Vivo &v) {
  if (!patio || !d) return false; const Vector3 p = v.player.position(); if (std::hypot(p.x - patio->taxi.x, p.z - patio->taxi.z) < 1.8f) { pedeTaxi = true; return true; }
  if (patio->elevador.x < Patio::LONGE && std::fabs(p.y - patio->elevador.y) < 1.5f && std::hypot(p.x - patio->elevador.x, p.z - patio->elevador.z) < 1.5f) { pedeElevador = true; return true; }
  if (const Patio::Ponto &m = patio->manobrista; std::fabs(p.y - m.y) < 1.5f && std::hypot(p.x - m.x, p.z - m.z) < 1.9f) { if (carro < 0 || vaga < 0) { v.avisar("Manobrista: \"Não tem carro do senhor aqui embaixo. Eu lembraria.\"", 4.f); return true; } char t[120]; std::snprintf(t, sizeof t, "Seu carro está na %s. Quer que eu traga até a saída?", nomeDaVaga()); v.painel.abrir(P_MANOBRISTA, "Manobrista", t); std::snprintf(t, sizeof t, "Buscar o carro · %s", Hud::reais(d->manobrista)); v.painel.botao(1, t, v.dinheiro >= d->manobrista); return true; }
  if (!noTotem(p)) return false; char b[400]; const float r = v.relogio(), deve = devido(r);
  if (!tiquete.ativo) { v.painel.abrir(P_TOTEM, "Totem de pagamento", "Você não tem tíquete. Se perdeu, ou entrou sem pegar, dá para resolver aqui."); std::snprintf(b, sizeof b, "Tíquete perdido · %s", Hud::reais(deve)); v.painel.botao(2, b, v.dinheiro >= deve); return true; }
  const int min = int((r - tiquete.entrou) * 60.f + 0.5f); const bool almoco = d->almoco > 0 && almocou >= d->almoco;
  std::snprintf(b, sizeof b, "Entrada: %02d:%02d. Tempo: %d h %02d min. %s", int(std::fmod(tiquete.entrou, 24.f)), int(tiquete.entrou * 60.f) % 60, min / 60, min % 60, almoco ? "Almoço no shopping: estacionamento grátis hoje!" : deve <= 0 && tiquete.pagoEm < 0 ? "Ainda está no tempo grátis." : deve <= 0 ? "Já está pago." : tiquete.moto ? "Tarifa de moto." : "Tarifa de carro.");
  v.painel.abrir(P_TOTEM, "Totem de pagamento", b); if (deve > 0) { std::snprintf(b, sizeof b, "Pagar · %s", Hud::reais(deve)); v.painel.botao(1, b, v.dinheiro >= deve); } else v.painel.botao(3, tiquete.pagoEm >= 0 && !liberado(r) ? "Renovar o tempo de saída" : "Está certo"); return true;
}
void Estacionamento::escolha(int op, Vivo &v, const DadosShopping &dados) {
  const int quem = v.painel.dono; v.painel.fechar(); if (!d) return; char b[150]; const float r = v.relogio(); if (quem == P_MANOBRISTA) { if (op == 1 && carro >= 0 && v.dinheiro >= d->manobrista) { v.dinheiro -= d->manobrista; Som::dinheiro(false); buscar = carro; const auto &F = dados.falas[DadosShopping::F_MANOBRISTA]; std::snprintf(b, sizeof b, "Manobrista: \"%s\"", F[std::size_t(dita++) % F.size()].c_str()); v.avisar(b, 5.f); v.salvar = true; } return; }
  if (quem == P_LAVA) { if (op == 1 && v.dinheiro >= d->lavagem) { v.dinheiro -= d->lavagem; Som::dinheiro(false); tLava = 0; v.salvar = true; } return; }
  const float deve = devido(r); if (op == 3) { if (tiquete.pagoEm >= 0) { tiquete.pagoEm = r; tiquete.real = 0; } return; } if (v.dinheiro < deve) return;
  if (op == 2) tiquete = {true, false, r, -1, 0, 0}; v.dinheiro -= deve; tiquete.pago += deve; tiquete.pagoEm = r; tiquete.real = 0; Som::dinheiro(false); v.salvar = true;
  std::snprintf(b, sizeof b, "Pago! Você tem %.0f minutos para sair.%s%s", double(d->saida), vaga >= 0 ? " Meu carro: " : "", nomeDaVaga()); v.avisar(b, 5.f);
}
bool Estacionamento::noTotem(const Vector3 &p) const { for (const Patio::Ponto *t : {&patio->totem, &patio->totem2}) if (std::fabs(p.y - t->y) < 2.f && std::hypot(p.x - t->x, p.z - t->z) < 1.7f) return true; return false; }
const char *Estacionamento::dica(const Vector3 &p, bool dirigindo) const {
  if (!patio) return nullptr;
  if (dirigindo) return noPortao == 0 && !braco[0].abre && !braco[0].quebradaAte ? "[E] Pegar o tíquete" : noPortao == 1 && !braco[1].abre && !braco[1].quebradaAte ? "Pague no totem para a cancela abrir" : naLava && tLava < 0 ? "[E] Lavar o carro" : nullptr;
  if (patio->coberto && std::fabs(p.y - patio->elevador.y) < 1.5f) { if (std::hypot(p.x - patio->elevador.x, p.z - patio->elevador.z) < 1.5f) return "[E] subir de elevador"; if (std::hypot(p.x - patio->manobrista.x, p.z - patio->manobrista.z) < 1.9f) return "[E] falar com o manobrista"; }
  return noTotem(p) ? "[E] Pagar o estacionamento" : std::hypot(p.x - patio->taxi.x, p.z - patio->taxi.z) < 1.8f ? "[E] Chamar um táxi" : nullptr;
}

// ---------------------------------------------------------------- desenho
void Estacionamento::desenhar(const Camera3D &cam, const Font &fonte) {
  (void)fonte; if (!patio) return; float ca = 0, cw = 0; patio->local(cam.position.x, cam.position.z, ca, cw); if (std::max({-ca, ca - patio->L, -cw, cw - patio->fundo}) > VE) return;
  if (patio->coberto && patio->dentro(cam.position.x, cam.position.z) && cam.position.y > patio->alto(ca, cw) + GaragemShopping::ALTO + 0.4f) return; // a câmera está nos andares de cima: a laje tapa tudo
  const Vector3 olha = Vector3Normalize(Vector3Subtract(cam.target, cam.position)); const auto ve = [&](float x, float y, float z, float r) { const Vector3 q = Vector3Subtract({x, y, z}, cam.position); return Vector3DotProduct(q, olha) > -r; }; // atrás da câmera não se desenha
  for (int k = 0; k < 2; ++k) { const Braco &b = braco[std::size_t(k)]; const float a = patio->centroCancela(k) - Patio::VAO, w = patio->cancela; const Vector3 q = patio->p(a, w, patio->alto(a, w) + (b.quebradaAte > 0 ? 0.08f : 0.95f)); if (!ve(q.x, q.y, q.z, 4.f)) continue;
    const float y = patio->rumo(1, 0) - PI * 0.5f, c = b.ang * b.ang * (3.f - 2.f * b.ang); // o eixo x da barra vai para +a
    DrawMesh(barra, mat, MatrixMultiply(MatrixMultiply(MatrixRotateZ(b.quebradaAte > 0 ? 0.02f : c * 1.45f), MatrixRotateY(y + (b.quebradaAte > 0 ? 0.6f : 0.f))), MatrixTranslate(q.x, q.y, q.z))); }
  rlDrawRenderBatchActive(); // as luzes vão todas num desenho só, com o shader simples do raylib
  for (std::size_t i = 0; i < patio->vagas.size(); ++i) { const Patio::Vaga &g = patio->vagas[i]; const float dx = g.x - cam.position.x, dz = g.z - cam.position.z; if (dx * dx + dz * dz > 45.f * 45.f || !ve(g.x, g.y, g.z, 3.f)) continue; bool cheia = int(i) == vaga && carro >= 0; for (const Parado &p : parado) cheia = cheia || p.vaga == int(i); // luz da vaga: verde livre, vermelha ocupada
    const float s = patio->coberto ? -2.3f : 2.35f; DrawCube({g.x + std::sin(g.yaw) * s, g.y + (patio->coberto ? 2.95f : 0.06f), g.z + std::cos(g.yaw) * s}, 0.2f, 0.09f, 0.2f, cheia ? Color{255, 62, 48, 255} : Color{64, 230, 104, 255}); }
  rlDrawRenderBatchActive();
  const auto carroEm = [&](CarType t, Color c, float x, float y, float z, float yaw) { if (!ve(x, y, z, 5.f)) return; const float d2 = (x - cam.position.x) * (x - cam.position.x) + (z - cam.position.z) * (z - cam.position.z); ModelosCarro::desenharParado(t, c, mat, x, y, z, yaw, d2 > 22.f * 22.f); };
  for (const Parado &p : parado) if (p.vaga >= 0) { const Patio::Vaga &g = patio->vagas[std::size_t(p.vaga)]; carroEm(p.tipo, p.cor, g.x, g.y, g.z, g.yaw); }
  if (fila.fase) { const Vector3 q = patio->p(fila.a, fila.w, patio->alto(fila.a, std::max(0.f, fila.w))); carroEm(fila.tipo, fila.cor, q.x, q.y, q.z, fila.yaw); }
  if (md && guarda >= 0) { const Patio::Ponto &g = patio->guarda; const float dx = cam.position.x - g.x, dz = cam.position.z - g.z; if (dx * dx + dz * dz < 70.f * 70.f && ve(g.x, g.y, g.z, 1.f)) { auto *m = const_cast<Multidao *>(md); m->comecar(); m->desenhar(guarda, Multidao::PARADO, std::fmod(fase * 0.25f, 1.f), g.x, g.y, g.z, patio->rumo(-0.7f, -0.7f), 7301); m->fim(); } }
  if (patio->coberto) { // de longe a garagem não é desenhada: as portas ficam escuras; e o manobrista no balcão dele
    if (cw < patio->porta - 40.f || cw > patio->fundo + 5.f) for (const float a : patio->meio) { const Vector3 q = patio->p(a, patio->porta + 0.2f, patio->alto(a, patio->porta + 1.f) + 1.65f); DrawMesh(portao, mat, MatrixMultiply(MatrixRotateY(patio->rumo(0, 1)), MatrixTranslate(q.x, q.y, q.z))); }
    if (const Patio::Ponto &g = patio->manobrista; md && manob >= 0 && std::hypot(cam.position.x - g.x, cam.position.z - g.z) < 40.f && ve(g.x, g.y, g.z, 1.f)) { auto *m = const_cast<Multidao *>(md); const float y = patio->rumo(0, -1); m->comecar(); m->desenhar(manob, Multidao::PARADO, std::fmod(fase * 0.21f + 0.4f, 1.f), g.x + std::sin(y) * 2.3f, g.y, g.z + std::cos(y) * 2.3f, y + PI, 7302); m->fim(); } }
  if (tLava >= 0) { // espuma
    const Patio::Ponto &l = patio->lava; rlDrawRenderBatchActive(); for (int k = 0; k < 26; ++k) { const float r = float(k * 37 % 100) * 0.01f, s = float(k * 61 % 100) * 0.01f, t = std::fmod(tLava * 0.7f + r, 1.f); DrawSphereEx({l.x + (r - 0.5f) * 3.8f, l.y + 2.3f - t * 2.2f, l.z + (s - 0.5f) * 3.8f}, 0.10f + 0.12f * s, 5, 6, Color{236, 246, 252, (unsigned char)(210.f * (1.f - t))}); } rlDrawRenderBatchActive(); }
}

// ---------------------------------------------------------------- salvo
std::string Estacionamento::salvo() const { if (!tiquete.ativo && carro < 0 && !quebrada(0) && !quebrada(1)) return ""; char b[128]; std::snprintf(b, sizeof b, "%d,%d,%.3f,%.3f,%.0f,%d,%d,%.1f,%.1f", int(tiquete.ativo), int(tiquete.moto), double(tiquete.entrou), double(tiquete.pagoEm), double(tiquete.pago), carro, vaga, double(braco[0].quebradaAte), double(braco[1].quebradaAte)); return b; }
void Estacionamento::abrir(const std::string &t) { int a, m, c, g; float e, p, r, q0, q1; if (std::sscanf(t.c_str(), "%d,%d,%f,%f,%f,%d,%d,%f,%f", &a, &m, &e, &p, &r, &c, &g, &q0, &q1) == 9) { tiquete = {a != 0, m != 0, e, p, r, 0}; carro = std::clamp(c, -1, 15); vaga = std::max(-1, g); braco[0].quebradaAte = q0; braco[1].quebradaAte = q1; repor = carro >= 0 && vaga >= 0; } }
