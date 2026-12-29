#pragma once
#include "ai/Peds.hpp"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include "map/Streamer.hpp"
#include "physics/Physics.hpp"
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
/**
 * TESTE DAS LOJAS (ATJ_TESTE_LOJAS=1 com --teste-mapa <segundos>): a pessoa entra, é atendida e sai, por muito tempo.
 * A cada passo de cada pedestre, um raio da física liga a posição anterior à nova: se bater em parede ou móvel, atravessou.
 * Parado sem motivo (andando sem sair do lugar por 25 s, ou visita de mais de 100 s) conta como travado.
 * ATJ_TESTE_LOJAS=catedral (id do Guia): lá, com hospital, teatro e catedral abertos, em vez de perto do Empório.
 */
struct RoteiroLojas {
  bool ligado = false; float px = 0, pz = 0, partidaX = 0, partidaZ = 0;
  bool fim = false; // 10 minutos de jogo conferidos
  /** Escolhe o ponto com mais lojas em volta (com o mapa carregado) e devolve verdadeiro quando o jogador deve ir para (px, pz). */
  bool ir(float simT, const Streamer &mapa, bool calcadaRefazendo, const Guia &guia, const PlacesIndex &onde) {
    if (simT < 2.f || foi) return false;
    const bool espera = mapa.pending() > 0 || calcadaRefazendo;
    const char *id = std::getenv("ATJ_TESTE_LOJAS"); longe = id && std::strcmp(id, "1") != 0;
    if (longe) { // leva até o lugar do Guia e espera os blocos dele
      for (std::size_t i = 0; i < guia.lugares.size(); ++i) if (guia.lugares[i].id == id && onde.get(int(i), px, pz) && (!mapa.ready(px, pz) || espera || (esperou += 1) < 60)) return true;
      if (esperou < 60) return false; // o Guia ainda não achou o lugar
    } else if (espera) return false;
    else { px = partidaX; pz = partidaZ; }
    foi = true; int melhor = 0; const float cx = px, cz = pz;
    mapa.forEachInterior([&](const InteriorInfo &a) {
      int n = 0; mapa.forEachInterior([&](const InteriorInfo &b) { n += b.nRota > 0 && std::hypot(a.foraX - b.foraX, a.foraZ - b.foraZ) < 70.f; });
      ++nInt; nRota += a.nRota > 0; if (std::hypot(a.foraX - cx, a.foraZ - cz) > (longe ? 250.f : 420.f)) return;
      if (n > melhor) { melhor = n; px = a.foraX; pz = a.foraZ; }
    });
    if (const char *d = std::getenv("ATJ_VER_BARREIRA")) { // diagnóstico: o que fecha a calçada em volta de x,z
      float bx = 0, bz = 0; std::sscanf(d, "%f,%f", &bx, &bz);
      mapa.forEachBarreira([&](const Vector4 &b) { const float ex = b.z - b.x, ez = b.w - b.y, u = std::clamp(((bx - b.x) * ex + (bz - b.y) * ez) / (ex * ex + ez * ez + 1e-6f), 0.f, 1.f); if (std::hypot(b.x + ex * u - bx, b.y + ez * u - bz) < 5.f) std::printf("barreira (%.2f %.2f)-(%.2f %.2f)\n", double(b.x), double(b.y), double(b.z), double(b.w)); });
      mapa.forEachRua([&](const RoadPiece &r) { const float vx = r.bx - r.ax, vz = r.bz - r.az, u = std::clamp(((bx - r.ax) * vx + (bz - r.az) * vz) / (vx * vx + vz * vz + 1e-6f), 0.f, 1.f), d2 = std::hypot(r.ax + vx * u - bx, r.az + vz * u - bz); if (d2 < 14.f) std::printf("rua a %.2f m do eixo, largura %.1f (%.1f %.1f)-(%.1f %.1f)\n", double(d2), double(r.w), double(r.ax), double(r.az), double(r.bx), double(r.bz)); });
    }
    int nl = 0; mapa.forEachLetreiro([&](const LetreiroInfo &l) { if (std::getenv("ATJ_VER_LETREIROS") && std::hypot(l.x - px, l.z - pz) < 120.f) std::printf("letreiro %d: %s (%.1f %.1f) normal %.2f %.2f placa %d\n", nl, l.nome, double(l.x), double(l.z), double(l.nx), double(l.nz), int(l.placa)); ++nl; });
    std::printf("lojas abertas no mapa carregado: %d (%d com caminho até o balcão); %d a até 70 m de (%.0f, %.0f)\n", nInt, nRota, melhor, double(px), double(pz));
    return melhor > 0;
  }
  void quadro(float dt, const Peds &p, Physics &phys, const Streamer &mapa) {
    if (!foi) return;
    t += dt; fim = t >= 600.f;
    const JPH::NarrowPhaseQuery &q = phys.sys.GetNarrowPhaseQuery();
    const JPH::SpecifiedObjectLayerFilter estatico(Layer::STATIC);
    for (std::size_t i = 0; i < std::size_t(Peds::N); ++i) {
      const bool ok = p.act[i] && p.state[i] != Peds::CAIDO;
      const float dx = p.x[i] - ax[i], dz = p.z[i] - az[i];
      if (ok && tinha[i] && dx * dx + dz * dz < 1.f && dx * dx + dz * dz > 1e-8f) {
        const JPH::RRayCast r{JPH::RVec3(ax[i], p.y[i] + 1.f, az[i]), JPH::Vec3(dx, 0, dz)}; JPH::RayCastResult h;
        if (q.CastRay(r, h, {}, estatico)) {
          JPH::BodyLockRead lock(phys.sys.GetBodyLockInterface(), h.mBodyID);
          const JPH::Vec3 nor = lock.Succeeded() ? lock.GetBody().GetWorldSpaceSurfaceNormal(h.mSubShapeID2, r.GetPointOnRay(h.mFraction)) : JPH::Vec3::sZero();
          // comprimento da peça batida na direção da parede: poste e lixeira são estreitos; parede não
          ++atravessou; porEstado[std::min<int>(7, p.state[i])]++;
          if (atravessou <= 40 && p.state[i] == Peds::NALOJA) mapa.forEachInterior([&](const InteriorInfo &in) { if (in.semente == p.lojaDe(int(i))) std::printf("  em %s: porta (%.1f, %.1f), calçada (%.1f, %.1f), piso %.1f m acima da calçada; de (%.2f, %.2f)\n", in.nome.c_str(), double(in.portaX), double(in.portaZ), double(in.foraX), double(in.foraZ), double(in.chaoY - mapa.height(in.foraX, in.foraZ)), double(ax[i]), double(az[i])); });
          if (atravessou <= 40) std::printf("ATRAVESSOU: pedestre %d estado %d em (%.1f, %.1f) altura %.1f tipo %d normal %.1f %.1f %.1f dentro %d\n", int(i), int(p.state[i]), double(p.x[i]), double(p.z[i]), double(p.y[i] - mapa.height(p.x[i], p.z[i])),
                                               lock.Succeeded() ? int(lock.GetBody().GetShape()->GetSubType()) : -1, double(nor.GetX()), double(nor.GetY()), double(nor.GetZ()), int(p.fora[i]));
        }
        ++passos;
      }
      // visitas
      const bool dentro = ok && p.state[i] == Peds::NALOJA;
      if (dentro && !p.oculto(int(i))) { tv[i] += dt; if (p.noBalcao(int(i)) && !noB[i]) { noB[i] = true; ++atendidos; mapa.forEachInterior([&](const InteriorInfo &in) { if (in.semente == p.lojaDe(int(i))) ++porTipo[std::size_t(in.tipo) % porTipo.size()]; }); } }
      else { if (tv[i] > 0 && noB[i] && ok) { ++sairam; maior = std::max(maior, tv[i]); } else if (tv[i] > 0 && noB[i]) { if (++sumiram <= 8) std::printf("SUMIU: pedestre %d ativo %d estado %d em (%.1f, %.1f), a %.0f m do jogador, visita de %.0f s\n", int(i), int(p.act[i]), int(p.state[i]), double(p.x[i]), double(p.z[i]), double(std::hypot(p.x[i] - px, p.z[i] - pz)), double(tv[i])); } tv[i] = 0; noB[i] = false; }
      if (tv[i] > 100.f) { ++travou; tv[i] = -1e6f; std::printf("TRAVOU na loja: pedestre %d em (%.1f, %.1f)\n", int(i), double(p.x[i]), double(p.z[i])); }
      if (ok && p.state[i] == Peds::ANDANDO && std::hypot(p.x[i] - lx[i], p.z[i] - lz[i]) < 0.6f && tinha[i]) { if ((tp[i] += dt) > 25.f) { ++parou; tp[i] = 0; std::printf("PAROU na calçada: pedestre %d em (%.1f, %.1f)\n", int(i), double(p.x[i]), double(p.z[i])); } }
      else { tp[i] = 0; lx[i] = p.x[i]; lz[i] = p.z[i]; }
      ax[i] = p.x[i]; az[i] = p.z[i]; tinha[i] = ok;
    }
    // uma foto por tipo de loja, com alguém da rua sendo atendido (de dentro) e outra da fachada
    pronta = false; tFoto -= dt;
    if (tFoto <= 0 && nFoto < 12 && std::getenv("ATJ_FOTO_LOJAS")) mapa.forEachInterior([&](const InteriorInfo &in) {
      if (pronta || in.nRota == 0 || (vistos >> in.tipo & 1u) || std::hypot(in.portaX - px, in.portaZ - pz) > 80.f) return;
      for (int i = 0; i < Peds::N; ++i) if (p.noBalcao(i) && p.lojaDe(i) == in.semente) {
        const float dx = in.portaX - in.foraX, dz = in.portaZ - in.foraZ, L = std::hypot(dx, dz);
        if (fachada) { olho = {in.portaX - dx / L * 9.f + dz / L * 3.f, in.chaoY + 2.6f, in.portaZ - dz / L * 9.f - dx / L * 3.f}; alvo = {in.portaX, in.chaoY + 1.8f, in.portaZ}; vistos |= 1u << in.tipo; }
        else { olho = {in.portaX + dx / L * 0.5f, in.chaoY + 2.0f, in.portaZ + dz / L * 0.5f}; alvo = {in.atX, in.chaoY + 1.0f, in.atZ}; }
        std::snprintf(foto, sizeof foto, "loja-%d-%s.png", in.tipo, fachada ? "fora" : "dentro"); fachada = !fachada; pronta = true; ++nFoto; tFoto = fachada ? 0.f : 1.f;
        return;
      }
    });
  }
  int resumo() const {
    std::printf("lojas: %.0f s de jogo · %d atendidos no balcão · %d saíram · %d sumiram · %d ainda dentro · visita mais longa %.0f s · %ld passos conferidos · atravessaram: %d · travaram na loja: %d · pararam na calçada: %d\n",
                double(t), atendidos, sairam, sumiram, atendidos - sairam - sumiram, double(maior), passos, atravessou, travou, parou);
    std::printf("por estado:"); for (int k : porEstado) std::printf(" %d", k); std::printf("\natendidos por tipo de lugar:"); for (int k : porTipo) std::printf(" %d", k); std::printf("\n");
    const bool bom = atendidos >= 5 && sumiram == 0 && sairam >= atendidos / 2 && atravessou == 0 && travou == 0 && parou == 0;
    std::printf("%s\n", bom ? "APROVADO" : "REPROVADO"); return bom ? 0 : 1;
  }
  char foto[40] = ""; Vector3 olho{}, alvo{}; bool pronta = false;
private:
  bool fachada = false; int nFoto = 0; unsigned vistos = 0; float tFoto = 3;
  bool foi = false, longe = false; int esperou = 0; std::array<int, 24> porTipo{}; int nInt = 0, nRota = 0, atendidos = 0, sairam = 0, sumiram = 0, atravessou = 0, porEstado[8]{}, travou = 0, parou = 0; long passos = 0; float t = 0, maior = 0;
  std::array<float, Peds::N> ax{}, az{}, lx{}, lz{}, tv{}, tp{}; std::array<bool, Peds::N> tinha{}, noB{};
};
