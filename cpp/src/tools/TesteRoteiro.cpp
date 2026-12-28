// TESTE DO ROTEIRO (parte do --teste-dados): o motor de missões sem mapa nem janela, com um jogador de mentira.
//  - falhar volta ao último ponto de retorno, com o objeto na mão, e nunca recomeça a missão;
//  - as decisões vão para o jogo salvo e voltam; comprar sem dinheiro não passa;
//  - no roteiro de verdade, toda missão tem página no diário, com qualquer decisão.
#include "game/CarModels.hpp"
#include "game/Missions.hpp"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include "map/MapConfig.hpp"
#include "map/Projection.hpp"
#include "raylib.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

namespace {
constexpr float DT = 1.f / 30.f;
const char *ROTEIRO = R"(
personagens = { ana = { nome = "Ana", modelo = "lu" } }
missoes = {
  { id = "a", titulo = "A", etapas = {
    { tipo = "falar", com = "ana", lugar = "casa", da = "maleta", falas = { { "ana", "Oi." } } },
    { tipo = "entrar_carro", texto = "Pegue um carro" },
    { tipo = "ir_ate", lugar = "longe", prazo = 2, texto = "Corra" },
    { tipo = "escolha", texto = "?", opcoes = { { texto = "1" }, { texto = "2", etapas = { { tipo = "esperar", segundos = 1, texto = "2" } } } } },
    { tipo = "esperar", segundos = 1, texto = "nunca", se = function() return decisoes.a == 1 end },
    { tipo = "comprar", lugar = "casa", custo = 30, texto = "Pague" },
  } },
  { id = "b", titulo = "B", diario = function() return "d" .. tostring(decisoes.a) end, etapas = { { tipo = "esperar", segundos = 1, texto = "b" } } },
  { id = "c", titulo = "C", etapas = { { tipo = "corrida", pontos = { "longe", "casa" }, rivais = 2, texto = "c" } } },
  { id = "d", titulo = "D", etapas = { { tipo = "entrar_carro", carro = "furgao", traz = true, texto = "d" }, { tipo = "despistar", agressores = 1, max = 100, texto = "d" }, { tipo = "escoltar", lugar = "longe", n = 1, agressores = 0, texto = "d" } } },
}
function __escolher(m, si, k) end
)";
}

/** Devolve quantas conferências falharam. */
int testeRoteiro(const char *roteiroReal) {
  int falhas = 0;
  auto conf = [&](const char *nome, bool ok, long v) { std::printf("%s  %-46s %ld\n", ok ? "PASSOU" : "FALHOU", nome, v); falhas += !ok; };
  Projection proj(MapConfig::CENTRO_LON, MapConfig::CENTRO_LAT); Guia guia; PlacesIndex lugares(proj, guia);
  { // o ajudante __escolher é do roteiro real: o de mentira usa o mesmo texto
    char *txt = LoadFileText(roteiroReal); conf("roteiro: arquivo", txt != nullptr, 0); if (!txt) return falhas;
    const char *aj = std::strstr(txt, "function __escolher"); conf("roteiro: tem __escolher", aj != nullptr, 0);
    std::string s = ROTEIRO; s.resize(s.find("function __escolher")); if (aj) s += aj;
    UnloadFileText(txt);
    const std::string arq = (std::filesystem::temp_directory_path() / "atj-teste-roteiro.lua").string();
    SaveFileText(arq.c_str(), s.data());
    Missions m(guia, lugares); conf("roteiro: carrega", m.load(arq), m.total());
    std::remove(arq.c_str());
    m.pontoNaCalcada = [](void *, float x, float z, float, float &ox, float &oz, float &r) { ox = x; oz = z; r = 0; return true; };
    m.definirPonto("casa", 0, 0); m.definirPonto("longe", 900, 0);
    EventBus<> bus; MissionCtx c; int etapaMin = 99; bool falhou = false;
    // joga até `pronto` (ou desiste): fala e paga com E, um quadro sim, outro não
    const auto joga = [&](auto pronto, float seg) {
      for (int k = 0; k < int(seg / DT); ++k) { MissionCmd cmd; c.e = k & 1; m.update(c, cmd, DT, bus); c.tecla = 0; if (falhou) etapaMin = std::min(etapaMin, m.etapa()); if (pronto()) return true; }
      return false;
    };
    conf("roteiro: conversa passa e entrega a maleta", joga([&] { return m.etapa() == 1 && m.naMao() == Missions::MALETA; }, 60), m.etapa());
    c.dirigindo = true; c.tipoCarro = 0;
    conf("roteiro: entra no carro", joga([&] { return m.etapa() == 2 && m.tipoEtapa() == 1; }, 5), m.etapa());
    falhou = true;
    conf("roteiro: tempo esgota e fica em pausa", joga([&] { return m.emPausa(); }, 6), m.etapa());
    conf("roteiro: volta ao carro, com a maleta", joga([&] { return m.etapa() == 2 && !m.emPausa() && m.tipoEtapa() == 1; }, 10) && etapaMin >= 1 && m.naMao() == Missions::MALETA, etapaMin);
    conf("roteiro: falha de novo e volta de novo", joga([&] { return m.emPausa(); }, 6) && joga([&] { return m.etapa() == 2 && !m.emPausa() && m.tipoEtapa() == 1; }, 10) && etapaMin >= 1, etapaMin);
    c.px = 900; conf("roteiro: chega depois das falhas", joga([&] { return m.tipoEtapa() == 7; }, 5), m.etapa());
    c.tecla = 2; conf("roteiro: escolhe 2 e pula a etapa do caminho 1", joga([&] { return m.tipoEtapa() == 10; }, 5) && m.decisoes() == "a:2", m.etapa());
    c.px = 0; c.dirigindo = false; c.dinheiro = 5;
    conf("roteiro: sem dinheiro nao paga", !joga([&] { return m.missao() == 1; }, 5) && std::strstr(m.objetivo(), "Faltam"), m.missao());
    c.dinheiro = 50; conf("roteiro: com dinheiro paga", joga([&] { return m.missao() == 1; }, 5), m.missao());
    std::string t, d; m.diario(1, t, d); conf("roteiro: diario pela decisao", t == "B" && d == "d2", long(d.size()));
    // ---- corrida e fuga com carros de mentira (sem trânsito: os rivais andam só no mapa) ----
    c = {}; c.dirigindo = true; c.tipoCarro = int(CarType::SEDAN); bus.drain([](const Event &) {}); m.comecarEm(2); const int antes = m.falhas;
    conf("roteiro: parado, os rivais ganham a corrida", joga([&] { return m.falhas > antes; }, 400), m.falhas - antes);
    joga([&] { return !m.emPausa() && m.tipoEtapa() == 3; }, 10); c.px = 900; joga([&] { return false; }, 0.2f); c.px = 0;
    conf("roteiro: chegando primeiro, ganha", joga([&] { return m.missao() == 3; }, 5), m.missao());
    MissionCmd pedido; const auto passo = [&](float seg, auto vigia) { for (int k = 0; k < int(seg / DT); ++k) { MissionCmd cmd; m.update(c, cmd, DT, bus); if (vigia(cmd)) { pedido = cmd; return true; } } return false; };
    conf("roteiro: pede o furgao perto e nao aceita outro carro", passo(9, [](const MissionCmd &q) { return q.traz == int(CarType::FURGAO); }) && m.etapa() == 0, pedido.traz);
    c.tipoCarro = int(CarType::FURGAO);
    conf("roteiro: a fuga pede um carro atras do jogador", passo(5, [](const MissionCmd &q) { return q.novo[0].papel == PapelCarro::AGRESSOR && q.novo[0].segue == MissionCmd::JOGADOR; }), long(pedido.novo[0].z));
    c.carroOk[0] = true; c.carroX[0] = c.px + 4; const int f2 = m.falhas;
    conf("roteiro: colado no jogador, a fuga falha", passo(30, [&](const MissionCmd &) { return m.falhas > f2; }), m.falhas - f2);
    c.carroOk[0] = false; passo(10, [&](const MissionCmd &) { return !m.emPausa() && m.tipoEtapa() == 15; }); c.carroOk[0] = true; c.carroX[0] = c.px + 300;
    conf("roteiro: longe por 4 s, despistou", passo(30, [&](const MissionCmd &) { return m.tipoEtapa() == 14; }), m.tipoEtapa());
    c.carroOk[0] = false; passo(3, [](const MissionCmd &q) { return q.novo[0].papel == PapelCarro::COMBOIO; }); c.carroOk[0] = true; c.carroX[0] = 890; c.carroZ[0] = 0;
    conf("roteiro: caminhao chegou, comboio completo", passo(5, [&](const MissionCmd &) { return m.missao() == 4; }), m.missao());
    m.definirDecisoes("x:1,a:1,b:-3"); conf("roteiro: decisoes do salvo (id estranho cai)", m.decisoes() == "a:1", long(m.decisoes().size()));
  }
  Missions m(guia, lugares); conf("historia: carrega", m.load(roteiroReal), m.total());
  for (const char *dec : {"", "na_cola:1,segunda_lista:1", "na_cola:2,segunda_lista:2"}) {
    m.definirDecisoes(dec); int faltam = 0;
    for (int k = 0; k < m.total(); ++k) { std::string t, d; m.diario(k, t, d); if (t.empty() || d.size() < 20) { ++faltam; std::printf("  sem diario: %s\n", m.id(k)); } }
    conf("historia: diario de todas as missoes", faltam == 0 && m.decisoes() == dec, faltam);
  }
  m.comecarEm(m.total()); conf("historia: Ze acompanha no modo livre", m.terminou() && m.acompanhante() >= 0 && m.missao() == m.total(), m.acompanhante());
  return falhas;
}
