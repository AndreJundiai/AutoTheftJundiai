#pragma once
#include "game/EnterExit.hpp"
#include "game/Player.hpp"
#include "ai/Traffic.hpp"
#include "map/Streamer.hpp"
#include "world/Objetos.hpp"
#include "world/Pets.hpp"
#include "ai/Peds.hpp"
#include "ai/Percepcao.hpp"
#include "render/Multidao.hpp"
#include "game/Detonacao.hpp"
#include "core/AllocCounter.hpp"
#include <cstdio>
/**
 * TESTE DOS OBJETOS SOLTOS (ATJ_OBJETOS=1 com --teste-mapa): caixote que cai de 4 m quebra e de 0,5 m não; cone chutado anda; dois chutes
 * quebram o caixote; o tambor vermelho pega fogo e estoura (joga gente e carro, poupa bicho, dá polícia se foi o jogador); tirar a base derruba a pilha; o carro espalha o montinho sem parar; a reserva de corpos nunca passa do limite; e pedestre e motorista passam ao lado do caixote caído no caminho.
 */
struct RoteiroObjetos {
  enum Caso { ALTA, BAIXA, CONE, CHUTES, PILHA, CARRO, TAMBOR, GENTE, BICHO, DESVIA, TRANSITO, RESERVA, N_CASOS };
  static constexpr const char *NOME[N_CASOS] = {"caixote de 4 m", "caixote de 0,5 m", "cone chutado", "caixote, 2 chutes", "pilha sem a base", "carro no montinho", "tambor: 2 chutes", "tambor: gente e carro", "tambor: bicho", "pedestre desvia", "motorista desvia", "reserva de corpos"};
  bool ligado = false, fim = false, pronta = false; char foto[32] = ""; Vector3 camAlvo{}, camOlho{};
  void quadro(float dt, float simT, Player &pl, EnterExit &ee, Vehicle &carro, Vehicle &carro2, Traffic &tr, Objetos &ob, Detonacao &det, Peds &pe, const Pets &bi, Wanted &proc, float &vida, EventBus<> &bus, Physics &p, Streamer &m) {
    pronta = false; if (simT < 3.f || fim) return;
    const Vector3 c = pl.position();
    if (caso != TRANSITO) for (int i = 0; i < Traffic::N; ++i) if (const auto k = std::size_t(i); tr.act[k] && std::hypot(tr.x[k] - c.x, tr.z[k] - c.z) < 60.f) tr.liberar(p, i); // a rua é só do teste
    if (t < 0) { if (caso == 0 && procura <= 0) Alloc::vigiarDriver();
      if (caso > CARRO && ee.estado == Estado::DIRIGINDO) { ee.ejetar(p, pl, bus); return; } // a pé daqui em diante: as peças são guardadas pela distância até quem joga
      if (m.pending() > 0) return;
      if ((procura += dt) > (caso == TRANSITO ? 60.f : 20.f)) { diz(false, "SEM LUGAR"); return; }
      if (caso == PILHA || caso == CARRO) {
        float bd = 1e9f; bool tem = false; // a pilha do mapa mais perto (nos blocos já carregados)
        m.forEachSolto([&](const Solto &s) { if (s.arrancado || s.alto < 0.2f) return; const float d = std::hypot(s.x - c.x, s.z - c.z); if (d < bd) { bd = d; alvo = {s.x, s.y - s.alto, s.z}; tem = true; } });
        if (!tem) return;
        Vector3 r{}; float h; if (!m.nearestRoad(alvo.x, alvo.z, r, h)) return;
        rumo = std::atan2(alvo.x - r.x, alvo.z - r.z); // vem da rua
        const float d = caso == PILHA ? 1.15f : 9.f, x = alvo.x - std::sin(rumo) * d, z = alvo.z - std::cos(rumo) * d;
        if (caso == PILHA) { if (ee.estado != Estado::APE) return; pl.teleport(JPH::RVec3(x, m.height(x, z) + 0.1f, z)); }
        else { carro.consertar(); carro.teleport(p, x, m.height(x, z) + 0.6f, z, rumo); if (ee.estado != Estado::DIRIGINDO) ee.forcar(pl, &carro, bus); }
      } else if (caso == GENTE) {
        int g = -1; float bd = 1e9f; for (int i = 0; i < Peds::N; ++i) if (const auto q = std::size_t(i); pe.act[q] && pe.state[q] == Peds::ANDANDO && !pe.guiado[q] && m.ready(pe.x[q], pe.z[q]) && Percepcao::livre(p, {pe.x[q], pe.y[q] + 1.f, pe.z[q]}, {pe.x[q] + std::sin(pe.yaw[q]) * 4.f, pe.y[q] + 0.8f, pe.z[q] + std::cos(pe.yaw[q]) * 4.f}) /* sem muro na frente: ele protege */) if (const float d = std::hypot(pe.x[q] - c.x, pe.z[q] - c.z); d < bd) { bd = d; g = i; }
        if (g < 0) return;
        const auto q = std::size_t(g); const float a = pe.yaw[q]; alvo = {pe.x[q] + std::sin(a) * 3.f, pe.y[q], pe.z[q] + std::cos(a) * 3.f}; rumo = a; pl.teleport(JPH::RVec3(alvo.x - std::sin(a) * 14.f, alvo.y + 0.3f, alvo.z - std::cos(a) * 14.f));
        carro2.consertar(); const float lr = g_ && !RoadGraph::leito(g_->elevacao(alvo.x + std::cos(a) * 3.4f, alvo.z - std::sin(a) * 3.4f)) ? -3.4f : 3.4f, cx = alvo.x + std::cos(a) * lr, cz = alvo.z - std::sin(a) * lr; /* do lado da rua, não do muro */ carro2.teleport(p, cx, m.height(cx, cz) + 0.6f, cz, a); der0 = det.derrubados;
      } else if (caso == DESVIA) { // caixote 3,5 m à frente de quem vem andando pela calçada
        quem = -1; float bd = 55.f; for (int i = 0; i < Peds::N; ++i) if (const auto q = std::size_t(i); pe.act[q] && pe.state[q] == Peds::ANDANDO && !pe.guiado[q] && pe.naCalcada(i) && !(pe.tipoDe(i) && pe.tipoDe(i)->paraMax > 0) /* gari e pipoqueiro param de propósito */ && m.ready(pe.x[q], pe.z[q])) if (const float d = std::hypot(pe.x[q] - c.x, pe.z[q] - c.z); d < bd) { bd = d; quem = i; }
        if (quem < 0) return;
        const auto q = std::size_t(quem); rumo = pe.yaw[q]; alvo = {pe.x[q] + std::sin(rumo) * 3.5f, pe.y[q], pe.z[q] + std::cos(rumo) * 3.5f}; antes = {pe.x[q], 0, pe.z[q]};
      } else if (caso == TRANSITO) { // caixote 20 m à frente de um carro que vem na faixa
        quem = -1; for (int i = 0; i < Traffic::N; ++i) if (const auto q = std::size_t(i); tr.act[q] && !tr.cop[q] && tr.type[q] != CarType::MOTO && tr.fis[q] == Traffic::NA_FAIXA && tr.speed[q] > 5.f && std::hypot(tr.x[q] - c.x, tr.z[q] - c.z) < 90.f && tr.t[q] > 4.f && tr.t[q] + 34.f < g_->edges[std::size_t(tr.edge[q])].len && pistaLivre(tr, i, carro.position(p), carro2.position(p))) { const float qx = tr.x[q] + std::sin(tr.yaw[q]) * 20.f, qz = tr.z[q] + std::cos(tr.yaw[q]) * 20.f, qy = m.height(qx, qz); if (!tr.parado[q] && !tr.cena[q] && !Percepcao::livre(p, {qx, qy + 3.f, qz}, {qx, qy - 3.f, qz})) { quem = i; break; } /* sem o chão pronto a caixa cairia para baixo do mapa */ }
        if (quem < 0) return;
        const auto q = std::size_t(quem); rumo = tr.yaw[q]; alvo = {tr.x[q] + std::sin(rumo) * 20.f, 0, tr.z[q] + std::cos(rumo) * 20.f}; alvo.y = m.height(alvo.x, alvo.z); antes = {tr.x[q], 0, tr.z[q]};
        const float jx = alvo.x + std::cos(rumo) * 9.f, jz = alvo.z - std::sin(rumo) * 9.f; pl.teleport(JPH::RVec3(jx, m.height(jx, jz) + 0.3f, jz)); // longe do jogador, a peça caída é guardada
      } else if (caso == BICHO) {
        bicho = -1; for (int i = 0; i < Pets::N && bicho < 0; ++i) if (bi.act[std::size_t(i)] && m.ready(bi.x[std::size_t(i)], bi.z[std::size_t(i)])) bicho = i;
        if (bicho < 0) return;
        const auto q = std::size_t(bicho); alvo = {bi.x[q] + 1.2f, m.height(bi.x[q] + 1.2f, bi.z[q]), bi.z[q]}; rumo = 0; pl.teleport(JPH::RVec3(alvo.x, alvo.y + 0.3f, alvo.z - 14.f));
      } else {
        float h = 0; bool vaga = false; // trecho sem veículo parado na frente: o caixote chutado contra um carro quebra no primeiro chute
        for (int q = 0; q < 12 && !vaga; ++q) vaga = m.nearestRoad(c.x + 6.f + 14.f * float(q % 2 ? -(q + 1) / 2 : q / 2), c.z, alvo, h) && m.ready(alvo.x, alvo.z) && semVeiculo(p, m, alvo, h);
        if (!vaga) return;
        rumo = h; alvo.y = m.height(alvo.x, alvo.z); pl.teleport(JPH::RVec3(alvo.x - std::sin(rumo) * 1.15f, alvo.y + 0.1f, alvo.z - std::cos(rumo) * 1.15f));
      }
      emp0 = tr.empurroes; t = 0; feito = 0; e0 = det.total; vida = 100; proc = Wanted{}; q0 = ob.quebrados; d0 = ob.despedacados; k = -1; return;
    }
    if (const auto al = Alloc::count(); t < 1.f || pronta0) al0 = al; else if (al != al0) { std::printf("  alocou %llu em \"%s\" aos %.2f s\n", (unsigned long long)(al - al0), NOME[caso], double(t)); aloc += al - al0; al0 = al; } // o que veio do sistema no laço (fora o quadro da foto e o de preparar o caso)
    pronta0 = false; const float a = t; t += dt; const auto em = [&](float s) { return a < s && t >= s; };
    const Vector3 cima{alvo.x, alvo.y + 0.05f, alvo.z};
    if (em(0.5f)) switch (caso) {
      case ALTA: k = ob.por(p, m, Mobiliario::CAIXA, {alvo.x, alvo.y + 4.f, alvo.z}, rumo, bus); break;
      case BAIXA: k = ob.por(p, m, Mobiliario::CAIXA, {alvo.x, alvo.y + 0.5f, alvo.z}, rumo, bus); break;
      case CONE: k = ob.por(p, m, Mobiliario::CONE, cima, rumo, bus); break;
      case CHUTES: k = ob.por(p, m, Mobiliario::CAIXA, cima, rumo, bus); break;
      case DESVIA: case TRANSITO: k = ob.por(p, m, Mobiliario::CAIXA, cima, rumo, bus); break;
      case CARRO: p.bodies().SetLinearVelocity(carro.body, JPH::Vec3(std::sin(rumo) * 12, 0, std::cos(rumo) * 12)); break;
      case TAMBOR: case GENTE: case BICHO: k = ob.por(p, m, Mobiliario::BARRIL_FOGO, cima, rumo, bus); if (caso != TAMBOR && k >= 0) ob.acender(k, false, caso == GENTE ? 0.9f : 0.f); /* gente: antes que ela desvie e se afaste */ if (caso == GENTE) pos2 = carro2.position(p); break;
      default: break;
    }
    if ((caso == CONE && em(1.4f)) || (caso == PILHA && em(1.4f))) feito += ob.golpear(p, m, pl.position(), rumo, 3, bus);
    if (caso == TAMBOR && em(4.f)) pl.teleport(JPH::RVec3(alvo.x - std::sin(rumo) * 14.f, m.height(alvo.x - std::sin(rumo) * 14.f, alvo.z - std::cos(rumo) * 14.f) + 0.3f, alvo.z - std::cos(rumo) * 14.f)); // saiu correndo
    if ((caso == CHUTES || caso == TAMBOR) && (em(1.4f) || em(3.f))) { if (em(3.f) && ob.solto(k)) { const Vector3 o = ob.posicao(p, k); if (caso == CHUTES) std::printf("  depois do 1º chute: caixote em %.1f %.1f, a %.1f m de onde nasceu\n", double(o.x), double(o.z), double(Vector3Distance(o, alvo))); pl.teleport(JPH::RVec3(o.x - std::sin(rumo) * 1.1f, o.y + 0.1f, o.z - std::cos(rumo) * 1.1f)); } feito += ob.golpear(p, m, pl.position(), rumo, 3, bus); }
    if (caso == RESERVA && t > 0.5f && t < 5.f) for (int i = 0; i < 2; ++i) { const float g = float(n++) * 2.4f; ob.por(p, m, n % 3 ? Mobiliario::CAIXA : Mobiliario::BARRIL, {alvo.x + std::sin(g) * 2.5f, alvo.y + 6.f, alvo.z + std::cos(g) * 2.5f}, g, bus); }
    if ((caso == DESVIA || caso == TRANSITO) && t > 0.6f && quem >= 0) { // de quanto em quanto ele anda, e se encosta no caixote
      if (caso == DESVIA && caminho <= 5.f && pe.state[std::size_t(quem)] == Peds::PARADO && outras < 3) { // parou para conversar: não mede desvio; recomeça com outra pessoa
        ++outras; std::printf("  \"%s\": a pessoa parou para conversar aos %.1f s; tenta com outra\n", NOME[caso], double(t));
        caminho = parado = preso = dentro = 0; passou = false; t = -1; return; }
      if (caso == TRANSITO && tr.act[std::size_t(quem)] && tr.parado[std::size_t(quem)] && outras < 6) { // a cidade encenou um acidente com este carro: ele para de propósito
        ++outras; std::printf("  \"%s\": o carro virou parte de um acontecimento aos %.1f s; tenta com outro\n", NOME[caso], double(t));
        caminho = parado = preso = dentro = 0; passou = false; t = -1; return; }
      const auto q = std::size_t(quem); const bool vivo = caso == DESVIA ? pe.act[q] : tr.act[q]; const Vector3 e{caso == DESVIA ? pe.x[q] : tr.x[q], 0, caso == DESVIA ? pe.z[q] : tr.z[q]};
      if (vivo) { const float d = std::hypot(e.x - antes.x, e.z - antes.z); if (d < 2.f) caminho += d; parado = d < 1e-3f && (caso == TRANSITO || pe.state[q] == Peds::ANDANDO || pe.gesto[q] == Multidao::ESPERA) ? parado + dt : 0.f; if (caso == DESVIA && parado >= 3.f && parado - dt < 3.f) std::printf("  \"%s\": parado há 3 s em %.1f %.1f · a %.1f m do caixote · estado %d gesto %d · na calçada %d · carro do teste a %.1f m\n", NOME[caso], double(e.x), double(e.z), double(std::hypot(e.x - alvo.x, e.z - alvo.z)), int(pe.state[q]), pe.gesto[q], int(pe.naCalcada(quem)), double(std::hypot(e.x - float(carro2.position(p).x), e.z - float(carro2.position(p).z)))); /* para achar a causa no registro */ if (caso == TRANSITO && parado >= 3.f && parado - dt < 3.f) { float cd = 99; int cq = -1; for (int i = 0; i < Traffic::N; ++i) if (const auto j = std::size_t(i); i != quem && tr.act[j]) if (const float o = std::hypot(tr.x[j] - e.x, tr.z[j] - e.z); o < cd) { cd = o; cq = i; } float pd = 99; for (int i = 0; i < Peds::N; ++i) if (const auto j = std::size_t(i); pe.act[j]) pd = std::min(pd, std::hypot(pe.x[j] - e.x, pe.z[j] - e.z)); std::printf("  \"%s\": parado há 3 s a %.1f m do caixote (no trecho %.1f de %.1f m) · carro mais perto a %.1f m, %.1f km/h · pessoa a %.1f m · quem segura %d · travado há %.1f s · física %d · freio %d · parado %d · guiado %d\n", NOME[caso], double(std::hypot(e.x - alvo.x, e.z - alvo.z)), double(tr.t[q]), double(g_->edges[std::size_t(tr.edge[q])].len), double(cd), cq < 0 ? 0. : double(tr.speed[std::size_t(cq)] * 3.6f), double(pd), tr.porque[q], double(tr.travado[q]), int(tr.fis[q]), int(tr.freio[q]), int(tr.parado[q]), int(tr.guiado[q])); { const auto q = std::size_t(quem); std::printf("    carro (%.1f, %.1f) tipo %d rumo %.2f barrado %d por %d\n", double(tr.x[q]), double(tr.z[q]), int(tr.type[q]), double(tr.yaw[q]), int(tr.barrado[q]), tr.noQue[q]); for (int c = 0; c < tr.nObst; ++c) if (const Caixa2D &o = tr.obst[c]; std::hypot(o.x - tr.x[q], o.z - tr.z[q]) < 14.f) std::printf("    obstáculo %d em (%.1f, %.1f), %.2f x %.2f m, rumo %.2f\n", c, double(o.x), double(o.z), double(o.hw), double(o.hl), double(std::atan2(o.fx, o.fz))); } } preso = std::max(preso, parado); antes = e; const float v = (e.x - alvo.x) * std::sin(rumo) + (e.z - alvo.z) * std::cos(rumo); passou |= v > (caso == DESVIA ? 1.f : 4.f); if (caso == DESVIA && std::hypot(e.x - alvo.x, e.z - alvo.z) < 0.4f) dentro += dt; }
    }
    mais = std::max(mais, ob.corpos()); cacos = std::max(cacos, ob.cacosVivos());
    if (det.total > e0 && tEx < 0) tEx = t; const bool boom = caso == TAMBOR || caso == GENTE || caso == BICHO; if (boom && k >= 0 && ob.solto(k) && tEx < 0) { const Vector3 o = ob.posicao(p, k); alvo.x = o.x; alvo.z = o.z; }
    const float g = rumo + 1.35f, r = boom ? 11.f : caso == CARRO || caso == RESERVA ? 8.f : 4.5f; camAlvo = {alvo.x, alvo.y + 0.5f, alvo.z}; camOlho = {alvo.x + std::sin(g) * r, std::max(alvo.y, m.height(alvo.x + std::sin(g) * r, alvo.z + std::cos(g) * r)) + 1.9f, alvo.z + std::cos(g) * r};
    if (!boom && em(caso == CARRO ? 1.35f : caso == RESERVA ? 4.8f : 1.75f)) { std::snprintf(foto, sizeof foto, "objeto-%d.png", caso); pronta = true; }
    if (boom) for (int f = 0; f < 4; ++f) { constexpr float TF[4] = {-0.8f, 0.12f, 0.45f, 1.5f}; if (f == 0 ? em(2.4f) && caso != TAMBOR : tEx > 0 && t - tEx >= TF[f] && a - tEx < TF[f]) { std::snprintf(foto, sizeof foto, "objeto-%d-%d.png", caso, f); pronta = true; } }
    pronta0 = pronta;
    if (t < (caso == TRANSITO ? 20.f : caso == DESVIA ? 14.f : boom ? 10.f : 6.f) && !(caso == TRANSITO && passou && t > 3.f)) return;
    const int que = ob.quebrados - q0, des = ob.despedacados - d0; const float anda = ob.solto(k) ? Vector3Distance(ob.posicao(p, k), alvo) : 0.f;
    char txt[160]; std::snprintf(txt, sizeof txt, "golpes %d · soltos %d · despedaçados %d · andou %.1f m · corpos %d de %d · pedaços até %d de %d", feito, que, des, double(anda), mais, Objetos::N, cacos, Objetos::CACOS);
    const float vc = std::hypot(carro.position(p).x - alvo.x, carro.position(p).z - alvo.z);
    const bool ok = caso == ALTA ? des == 1 : caso == BAIXA ? des == 0 && ob.solto(k) : caso == CONE ? feito == 1 && anda > 1.f && anda < 15.f : caso == CHUTES ? feito == 2 && des == 1
      : caso == PILHA ? feito == 1 && que >= 2 : caso == TAMBOR ? feito == 2 && det.total > e0 && proc.pendente + proc.level > 0 : caso == GENTE ? det.derrubados > der0 && Vector3Distance(carro2.position(p), pos2) > 0.4f && proc.pendente + proc.level == 0 : caso == BICHO ? det.total > e0 && bi.act[std::size_t(bicho)] : caso == CARRO ? que >= 2 && des >= 1 && vc < 60.f : caso == DESVIA ? dentro < 0.2f && caminho > 5.f && preso < 5.f : caso == TRANSITO ? passou && preso < 6.f && (anda < 0.5f || tr.empurroes > emp0) /* passou ao lado ou, sem espaço, empurrou devagar */ : mais <= Objetos::N && cacos <= Objetos::CACOS && des > 20;
    if (boom) std::snprintf(txt, sizeof txt, "explosões %d · pessoas no chão %d · carro andou %.1f m · crime do jogador %d · vida %.0f", det.total - e0, det.derrubados - der0, caso == GENTE ? double(Vector3Distance(carro2.position(p), pos2)) : 0., proc.pendente + proc.level, double(vida));
    if (caso == DESVIA || caso == TRANSITO) { std::snprintf(txt, sizeof txt, "andou %.1f m · passou do caixote %d · maior parada %.1f s · dentro dele %.1f s · caixote saiu %.2f m do lugar · %.0f s", double(caminho), passou, double(preso), double(dentro), double(anda), double(t)); caminho = parado = preso = dentro = 0; passou = false; }
    diz(ok, txt);
  }
  const RoadGraph *g_ = nullptr; // ruas (para achar um trecho reto)
  int resumo() const { const bool b = bons == N_CASOS && aloc == 0; std::printf("alocacoes no sistema dentro do laco: %llu\n%s\n", (unsigned long long)aloc, b ? "APROVADO" : "REPROVADO"); return b ? 0 : 1; }
private:
  /** Nada na pista até 9 m à frente (nem 2 m atrás) de `a`, no rumo `h`: veículo parado ou objeto que outro caso deixou. */
  static bool semVeiculo(Physics &p, const Streamer &m, Vector3 a, float h) {
    const float s = std::sin(h), c = std::cos(h), x0 = a.x - s * 2.f, z0 = a.z - c * 2.f, x1 = a.x + s * 9.f, z1 = a.z + c * 9.f, y0 = m.height(x0, z0), y1 = m.height(x1, z1);
    for (float alto : {0.35f, 0.8f}) for (float l : {-0.5f, 0.f, 0.5f}) {
      const JPH::RRayCast raio(JPH::RVec3(x0 + c * l, y0 + alto, z0 - s * l), JPH::Vec3(x1 - x0, y1 - y0, z1 - z0)); JPH::RayCastResult r; if (p.sys.GetNarrowPhaseQuery().CastRay(raio, r)) return false;
    }
    return true;
  }
  /** Rua livre à frente dele: 26 m sem trânsito (numa fila, quem encontra o caixote é o primeiro) e 34 m sem os carros que os casos anteriores largaram. */
  static bool pistaLivre(const Traffic &tr, int i, Vector3 a, Vector3 b) {
    const auto q = std::size_t(i); const float fx = std::sin(tr.yaw[q]), fz = std::cos(tr.yaw[q]);
    const auto atrapalha = [&](float x, float z, float ate) { const float dx = x - tr.x[q], dz = z - tr.z[q], ao = dx * fx + dz * fz; return ao > 0 && ao < ate && std::fabs(dx * fz - dz * fx) < 6.f; };
    if (atrapalha(a.x, a.z, 34.f) || atrapalha(b.x, b.z, 34.f)) return false;
    for (int j = 0; j < Traffic::N; ++j) if (const auto w = std::size_t(j); j != i && tr.act[w] && atrapalha(tr.x[w], tr.z[w], 26.f)) return false;
    return true;
  }
  void diz(bool ok, const char *txt) { std::printf("objeto %-20s %s · %s\n", NOME[caso], txt, ok ? "ok" : "FALHA"); bons += ok; t = tEx = -1; procura = 0; if (++caso >= N_CASOS) fim = true; }
  std::uint64_t al0 = 0, aloc = 0; bool pronta0 = false;
  int emp0 = 0, outras = 0; float caminho = 0, parado = 0, preso = 0, dentro = 0; bool passou = false; int quem = -1; Vector3 antes{};
  Vector3 alvo{}, pos2{}; int e0 = 0, der0 = 0, bicho = -1; float tEx = -1; int caso = 0, k = -1, bons = 0, feito = 0, q0 = 0, d0 = 0, mais = 0, cacos = 0, n = 0; float t = -1, procura = 0, rumo = 0;
};
