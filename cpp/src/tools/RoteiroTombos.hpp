#pragma once
#include "core/Entrada.hpp"
#include "game/EnterExit.hpp"
#include "game/Tombo.hpp"
#include "game/VidaRua.hpp"
#include "tools/RoteiroBatidas.hpp"
/**
 * TESTE DOS TOMBOS (ATJ_TOMBOS=1 com --teste-mapa): o jogador cai de 2,5 m e de 8 m, entra na frente de um carro do trânsito, esbarra
 * correndo e em disparada num pedestre, passa relando por outro (não pode cair), leva carro e moto do trânsito (o dono fica na rua) e bate a moto de frente a 50 km/h. Confere vida perdida, corpo solto e que ele volta a andar.
 */
struct RoteiroTombos {
  enum Caso { MOTO, BAIXO, ALTO, CARRO, ESBARRA, DERRUBA, RELA, PEGA_CARRO, PEGA_MOTO, N_CASOS };
  static constexpr const char *NOME[N_CASOS] = {"moto na parede", "queda de 2,5 m", "queda de 8 m", "atropelado", "esbarrao correndo", "esbarrao em disparada", "relar correndo", "leva o carro do dono", "leva a moto do dono"};
  bool ligado = false, fim = false, pronta = false; char foto[32] = ""; Vector3 camAlvo{}, camOlho{};
  void quadro(float dt, float simT, FrameInput &in, float &yaw, float &vida, Player &pl, EnterExit &ee, Vehicle &moto, const Tombo &tombo, Traffic &tr, Peds &pe, const VidaRua &vr, EventBus<> &bus, Physics &p, const Streamer &m) {
    pronta = false; if (simT < 3.f || fim) return;
    if (static bool lido = false; !lido) { lido = true; if (const char *d = std::getenv("ATJ_TOMBO_SERIE")) caso = std::clamp(std::atoi(d), 0, N_CASOS - 1); } // começa por um caso
    if (t < 0) {
      if (m.pending() > 0) return; // o mapa ainda chegando: o relógio do teste espera
      if ((procura += dt) > 25.f) { std::printf("tombo %-22s SEM LUGAR\n", NOME[caso]); proximo(); return; }
      const Vector3 c = pl.position(); vida = 100; alvo = -1;
      if (caso == BAIXO || caso == ALTO) { Vector3 r{}; if (!rua(m, c, r)) return; pl.teleport(JPH::RVec3(r.x, r.y + (caso == BAIXO ? 2.5f : 8.f), r.z)); }
      else if (caso == CARRO) {
        for (int i = 0; i < Traffic::N && alvo < 0; ++i) if (const auto k = std::size_t(i); tr.act[k] && !tr.parado[k] && tr.speed[k] > 7.f && m.ready(tr.x[k], tr.z[k])) alvo = i;
        if (alvo < 0) return;
        const auto k = std::size_t(alvo); const float na = carSpec(tr.type[k]).halfL + 1.3f, x = tr.x[k] + std::sin(tr.yaw[k]) * na, z = tr.z[k] + std::cos(tr.yaw[k]) * na; pl.teleport(JPH::RVec3(x, tr.y[k] + 0.15f, z));
      } else if (caso == PEGA_CARRO || caso == PEGA_MOTO) {
        if (ee.estado != Estado::APE) { ee.ejetar(p, pl, bus); return; }
        for (int i = 0; i < Traffic::N && alvo < 0; ++i) if (const auto k = std::size_t(i); tr.act[k] && !tr.cop[k] && !tr.parado[k] && (caso == PEGA_MOTO) == (tr.type[k] == CarType::MOTO) && tr.civilPerto(tr.x[k], tr.z[k], 0.5f) == i && m.ready(tr.x[k], tr.z[k])) alvo = i;
        if (alvo < 0) return;
        const auto k = std::size_t(alvo); const float l = carSpec(tr.type[k]).halfW + 0.9f; pl.teleport(JPH::RVec3(tr.x[k] + std::cos(tr.yaw[k]) * l, tr.y[k] + 0.1f, tr.z[k] - std::sin(tr.yaw[k]) * l)); in.pressE = true; exp0 = pe.expulsos;
      } else if (caso == MOTO) {
        float x, z; if (m.pending() > 0 || !bat.parede(p, m, c, x, z, rumo)) return;
        x -= std::sin(rumo) * 8; z -= std::cos(rumo) * 8; moto.consertar(); moto.teleport(p, x, m.height(x, z) + 0.6f, z, rumo); if (ee.estado != Estado::DIRIGINDO) ee.forcar(pl, &moto, bus);
        p.bodies().SetLinearVelocity(moto.body, JPH::Vec3(std::sin(rumo) * 14, 0, std::cos(rumo) * 14));
      } else {
        for (int i = 0; i < Peds::N && alvo < 0; ++i) if (const auto k = std::size_t(i); pe.act[k] && pe.state[k] == Peds::ANDANDO && !pe.guiado[k] && !pe.corredor[k] && m.ready(pe.x[k], pe.z[k])) { // com a rua cheia, o caminho até a pessoa tem de estar livre: senão ele rela noutra antes
          const float ax = pe.x[k] - std::sin(pe.yaw[k]) * 1.75f, az = pe.z[k] - std::cos(pe.yaw[k]) * 1.75f; bool so = true;
          for (int o = 0; o < Peds::N && so; ++o) if (const auto h = std::size_t(o); o != i && pe.act[h]) so = std::hypot(pe.x[h] - ax, pe.z[h] - az) > 5.f;
          if (so) alvo = i;
        }
        if (alvo < 0) return;
        const auto k = std::size_t(alvo); pl.teleport(JPH::RVec3(pe.x[k] - std::sin(pe.yaw[k]) * 3.5f, pe.y[k] + 0.2f, pe.z[k] - std::cos(pe.yaw[k]) * 3.5f));
      }
      t = 0; tombos0 = tombo.tombos; esb0 = vr.esbarroes; rel0 = vr.relados + vr.esbarroes; que0 = pe.quedas; caiu = bateuEm = false; return;
    }
    t += dt; caiu |= tombo.ativo();
    if (caso == BAIXO || caso == ALTO) // mede só a queda: tira da rua o carro que chegaria até o jogador (o atropelamento tem caso próprio)
      for (int i = 0; i < Traffic::N; ++i) if (const auto k = std::size_t(i); tr.act[k] && std::hypot(tr.x[k] - pl.position().x, tr.z[k] - pl.position().z) < 45.f) tr.liberar(p, i);
    if ((caso == ESBARRA || caso == DERRUBA) && t < 2.5f && vr.esbarroes == esb0) { // corre atrás da pessoa
      const auto k = std::size_t(alvo); const Vector3 q = pl.position(); yaw = std::atan2(pe.x[k] - q.x, pe.z[k] - q.z) + PI; in.fwd = 1; in.run = true; if (caso == DERRUBA) pl.correndo = 3.f;
    }
    if (caso == PEGA_CARRO || caso == PEGA_MOTO) { // o dono cai do lado, levanta e continua no mundo
      const int d = pe.expulsos > exp0 ? pe.ultExpulso : -1; const auto k = std::size_t(std::max(d, 0));
      { const Vector3 q = pl.position(); if (d < 0) { camAlvo = {q.x, q.y + 0.9f, q.z}; const float a = tr.yaw[std::size_t(alvo)] + 1.1f; camOlho = {q.x + std::sin(a) * 4.f, std::max(q.y, m.height(q.x + std::sin(a) * 4.f, q.z + std::cos(a) * 4.f)) + 1.7f, q.z + std::cos(a) * 4.f}; } }
      if (d >= 0) { camAlvo = {pe.x[k], pe.y[k] + 0.8f, pe.z[k]}; camOlho = {pe.x[k] + 4.f, pe.y[k] + 2.2f, pe.z[k] + 3.f}; }
      if (static const bool serie = std::getenv("ATJ_TOMBO_SERIE") != nullptr; serie && t < 3.4f && int(t / 0.2f) != int((t - dt) / 0.2f)) { std::snprintf(foto, sizeof foto, "serie-%d-%02d.png", caso, int(t / 0.2f)); pronta = true; return; } // a cena quadro a quadro
      for (int f = 0; f < 3; ++f) if (constexpr float TF[3] = {0.95f, 3.4f, 6.f}; (d >= 0 || !f) && t >= TF[f] && t - dt < TF[f]) { std::snprintf(foto, sizeof foto, "tombo-%d-%d.png", caso, f); pronta = true; }
      if (t < 9.f) return;
      if (d < 0 && tentativas++ < 5) { t = -1; return; }
      const bool certo = d >= 0 && pe.act[k] && pe.state[k] != Peds::CAIDO && !pe.morto[k]; bons += certo;
      std::printf("tombo %-22s dono saiu %d · na rua depois de 9 s %d · de pé %d · %s\n", NOME[caso], d >= 0, d >= 0 && pe.act[k], d >= 0 && pe.state[k] != Peds::CAIDO, certo ? "ok" : "FALHA"); proximo(); return;
    }
    if (caso == RELA && t < 2.5f && !bateuEm) { // em disparada, mira 45 cm ao lado da pessoa: só o ombro encosta
      const auto k = std::size_t(alvo); const Vector3 q = pl.position(); const float dx = pe.x[k] - q.x, dz = pe.z[k] - q.z, d = std::hypot(dx, dz) + 1e-3f;
      yaw = std::atan2(dx - dz / d * 0.45f, dz + dx / d * 0.45f) + PI; in.fwd = 1; in.run = true; pl.correndo = 3.f;
      if (vr.relados + vr.esbarroes != rel0) { // quem foi tocado, e a que distância do meio do corpo: pessoa que entrou na frente é trombada, não raspão (vai outra)
        int j = alvo; float dj = 9; for (int i = 0; i < Peds::N; ++i) if (const auto h = std::size_t(i); pe.act[h]) if (const float e = std::hypot(pe.x[h] - q.x, pe.z[h] - q.z); e < dj) { dj = e; j = i; }
        const auto h = std::size_t(j); const float lado = std::fabs((pe.x[h] - q.x) * std::cos(pl.heading) - (pe.z[h] - q.z) * std::sin(pl.heading));
        std::printf("  relou aos %.2f s a %.1f m/s, %.2f m ao lado, %s\n", double(t), double(pl.speed), double(lado), j == alvo ? "na pessoa mirada" : "noutra pessoa");
        if (lado < NPC_CONFIG.corpo.deFrente && tentativas++ < 8) { t = -1; return; }
        bateuEm = true;
      }
    }
    if (caso == RELA && t >= 2.5f && !bateuEm && tentativas++ < 8) { t = -1; return; }
    if (caso == DERRUBA && vr.esbarroes != esb0 && !bateuEm) { bateuEm = true; std::printf("  trombou aos %.2f s a %.1f m/s (cai a partir de 6,6)\n", double(t), double(pl.speed)); }
    if (caso == CARRO && t > 1.5f && !caiu && tentativas++ < 5) { t = -1; return; } // o motorista conseguiu desviar ou parar: outro carro
    if ((caso == ESBARRA || caso == DERRUBA) && t >= 2.5f && vr.esbarroes == esb0 && tentativas++ < 5) { t = -1; return; } // a pessoa saiu do caminho: outra
    const Vector3 q = pl.position(); camAlvo = {q.x, q.y + 0.7f, q.z}; const float a = (caso == MOTO ? rumo : pl.heading * 0.f) + 1.9f; camOlho = {q.x + std::sin(a) * 6, q.y + 2.4f, q.z + std::cos(a) * 6};
    for (int f = 0; f < 3; ++f) if (constexpr float TF[3] = {0.55f, 1.3f, 3.f}; t >= TF[f] && t - dt < TF[f]) { std::snprintf(foto, sizeof foto, "tombo-%d-%d.png", caso, f); pronta = true; }
    if (t < 7.f || (tombo.ativo() && t < 14.f)) return;
    const bool dePe = !tombo.ativo() && ee.estado == Estado::APE && std::fabs(q.y - m.height(q.x, q.z)) < 1.2f; const float perdeu = 100 - vida; const int nt = tombo.tombos - tombos0;
    const bool certo = dePe && (caso == BAIXO ? nt == 0 && perdeu <= 0 : caso == ALTO ? nt == 1 && perdeu > 30 && perdeu < 75 : caso == CARRO ? nt >= 1 && perdeu > 3 : caso == ESBARRA ? vr.esbarroes > esb0 && pe.quedas == que0 : caso == RELA ? bateuEm && pe.quedas == que0 : caso == DERRUBA ? pe.quedas > que0 : nt == 1 && perdeu > 5 && moto.tombada);
    std::printf("tombo %-22s vida perdida %3.0f · jogador caiu %d · esbarrões %d · pedestres no chão %d · %s · %s\n", NOME[caso], double(perdeu), nt, vr.esbarroes - esb0, pe.quedas - que0, dePe ? "de pé de novo" : "NÃO LEVANTOU", certo ? "ok" : "FALHA"); std::fflush(stdout);
    bons += certo; proximo();
  }
  int resumo() const { const bool b = bons == N_CASOS; std::printf("%s\n", b ? "APROVADO" : "REPROVADO"); return b ? 0 : 1; }
private:
  static bool rua(const Streamer &m, Vector3 c, Vector3 &r) { float h; return m.nearestRoad(c.x + 20.f, c.z, r, h) && m.ready(r.x, r.z); }
  void proximo() { t = -1; procura = 0; tentativas = 0; if (++caso >= N_CASOS) fim = true; }
  RoteiroBatidas bat; int caso = 0, alvo = -1, tombos0 = 0, esb0 = 0, rel0 = 0, exp0 = 0, que0 = 0, bons = 0, tentativas = 0; bool caiu = false, bateuEm = false; float t = -1, procura = 0, rumo = 0;
};
