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
personagens = { ana = { nome = "Ana", modelo = "lu" }, rui = { nome = "Rui", modelo = "rafa" } }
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
  { id = "e", titulo = "E", etapas = { { tipo = "voo", lugar = "longe", n = 2, distancia = 400, raio = 60, alto = 90, texto = "e" } } },
  { id = "f", titulo = "F", etapas = { { tipo = "fugir", troca = true, estrelas = 2, carro = "hatch", texto = "f" } } },
  { id = "g", titulo = "G", etapas = { { tipo = "corrida", pontos = { "longe", "casa" }, rivais = 1, freia = true, texto = "g" } } },
  { id = "h", titulo = "H", etapas = { { tipo = "escoltar", lugar = "longe", carro = "trator", n = 6, agressores = 1, texto = "h" } } },
  { id = "i", titulo = "I", etapas = { { tipo = "seguir", lugar = "longe", veiculo = "moto", texto = "i" } } },
  { id = "j", titulo = "J", etapas = { { tipo = "coletar", objeto = "amostra", n = 3, distancia = 80, trilha = true, texto = "j" } } },
  { id = "k", titulo = "K", chuva = 0.7, etapas = { { tipo = "falar", com = function() return "ana" end, lugar = "casa", mesa = true, juntos = function() if decisoes.a == 1 then return { "rui" } end return {} end,
      falas = function() return { { "ana", "a" .. tostring(decisoes.a) } } end, texto = "k" } } },
  { id = "l", titulo = "L", etapas = { { tipo = "escoltar", lugar = "longe", frota = function() return decisoes.a == 1 and { "trator", "moto", "taxi", "caminhao", "hatch", "picape", "sedan", "trator", "trator", "trator" } or { "caminhao" } end, agressores = 1, texto = "l" } } },
  { id = "m", titulo = "M", etapas = { { tipo = "voo", presa = true, lugar = "longe", n = 1, distancia = 400, raio = 60, alto = 90, texto = "m" } } },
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
    // ---- voo, troca de carro, rival que freia, tratores e trilha (missões 26 a 38) ----
    c = {}; c.px = 100; m.comecarEm(4); int at = 0; float ax = 0, az = 0, alto = 0;
    conf("roteiro: a missao empresta o aviao", !passo(5, [](const MissionCmd &) { return false; }) && m.emprestaAviao() && m.pontosCeu(at) == 2 && at == 0, at);
    c.voando = true; c.altura = 10; m.pontoCeu(0, ax, az, alto); c.px = ax; c.pz = az; passo(1, [](const MissionCmd &) { return false; }); m.pontosCeu(at);
    conf("roteiro: baixo demais nao vale foto", at == 0 && alto == 90, at);
    c.altura = 90; passo(0.2f, [](const MissionCmd &) { return false; }); m.pontosCeu(at); conf("roteiro: na altura certa, foto", at == 1, at);
    c.voando = false; c.px = 0; c.pz = 0; passo(1, [](const MissionCmd &) { return false; }); m.pontosCeu(at); conf("roteiro: caiu, continua do segundo ponto", at == 1 && m.missao() == 4, at);
    c.voando = true; m.pontoCeu(1, ax, az, alto); c.px = ax; c.pz = az; conf("roteiro: segundo ponto, voo completo", passo(3, [&](const MissionCmd &) { return m.missao() == 5; }), m.missao());
    int carroA = 0, carroB = 0, carroC = 0; c = {}; c.dirigindo = true; c.carro = &carroA; c.visto = true; c.procurado = 2; m.comecarEm(5);
    conf("roteiro: visto, a fuga nao traz outro carro", !passo(10, [](const MissionCmd &q) { return q.traz >= 0; }) && m.pedeTroca(), m.etapa());
    c.procurado = 0; conf("roteiro: sem trocar de carro, nao acaba", !passo(5, [&](const MissionCmd &) { return m.missao() == 6; }), m.missao()); c.procurado = 2;
    c.visto = false; conf("roteiro: escondido, deixam um hatch perto", passo(10, [](const MissionCmd &q) { return q.traz == int(CarType::HATCH); }), 1);
    c.visto = true; c.carro = &carroB; passo(1, [](const MissionCmd &) { return false; }); conf("roteiro: trocou na frente da policia, nao vale", m.pedeTroca(), 1);
    c.visto = false; c.carro = &carroC; passo(1, [](const MissionCmd &) { return false; }); conf("roteiro: trocou escondido", !m.pedeTroca(), 1);
    c.visto = true; passo(3, [](const MissionCmd &) { return false; }); conf("roteiro: reconheceram o carro novo", m.pedeTroca(), 1);
    c.visto = false; c.carro = &carroA; passo(1, [](const MissionCmd &) { return false; }); c.procurado = 0; conf("roteiro: trocou de novo e sumiu", passo(3, [&](const MissionCmd &) { return m.missao() == 6; }), m.missao());
    c = {}; c.dirigindo = true; c.px = 400; c.pz = 300; m.comecarEm(6); const int f3 = m.falhas;
    conf("roteiro: o rival que freia nunca chega", !passo(300, [&](const MissionCmd &) { return m.falhas > f3; }) && m.missao() == 6, m.falhas - f3);
    c.px = 900; c.pz = 0; passo(0.2f, [](const MissionCmd &) { return false; }); c.px = 0; conf("roteiro: passou por ele e ganhou", passo(5, [&](const MissionCmd &) { return m.missao() == 7; }), m.missao());
    c = {}; c.dirigindo = true; c.px = 100; int tratores = 0; bool ataca = false; m.comecarEm(7);
    passo(12, [&](const MissionCmd &q) { for (int k = 0; k < MissionCtx::FROTA; ++k) { const auto &w = q.novo[std::size_t(k)]; if (w.papel == PapelCarro::COMBOIO && w.tipo == int(CarType::TRATOR)) { ++tratores; c.carroOk[std::size_t(k)] = true; c.carroX[std::size_t(k)] = 120.f + 13.f * float(k); } ataca |= k >= MissionCtx::FROTA - 2 && w.papel == PapelCarro::AGRESSOR; } return false; });
    conf("roteiro: fila de seis tratores e quem fura", tratores == 6 && ataca, tratores);
    c = {}; c.dirigindo = true; m.comecarEm(8); int moto = -1; passo(4, [&](const MissionCmd &q) { if (q.novo[0].papel != PapelCarro::NENHUM) moto = q.novo[0].tipo; return moto >= 0; });
    conf("roteiro: seguir usa o veiculo pedido", moto == int(CarType::MOTO), moto);
    m.pontoNaTrilha = [](void *, float x, float z, float, float &ox, float &oz, float &r) { ox = x + 1; oz = z; r = 0; return true; }; c = {}; m.pontoNaCalcada = [](void *, float, float, float, float &, float &, float &) { return false; };
    m.comecarEm(9); passo(3, [](const MissionCmd &) { return false; }); Missions::Objeto tipo; conf("roteiro: coleta na trilha, sem calcada", m.itens(tipo) == 3 && tipo == Missions::AMOSTRA, m.itens(tipo));
    m.definirDecisoes("x:1,a:1,b:-3"); conf("roteiro: decisoes do salvo (id estranho cai)", m.decisoes() == "a:1", long(m.decisoes().size()));
    // ---- campos por decisão, chuva, mesa, carreata e avião em fuga (missões 39 a 50) ----
    m.pontoNaCalcada = [](void *, float x, float z, float, float &ox, float &oz, float &r) { ox = x; oz = z; r = 0; return true; };
    const auto nada = [](const MissionCmd &) { return false; };
    c = {}; c.px = 30; m.comecarEm(10); passo(2, nada); conf("roteiro: juntos por funcao, com a mesa posta", m.presentes().size() == 2 && m.mesa(), long(m.presentes().size()));
    conf("roteiro: a missao pede chuva", m.chuva() > 0.69f && m.chuva() < 0.71f, long(m.chuva() * 100));
    c.px = 0; passo(1, nada); conf("roteiro: a fala muda com a decisao", m.cena() && m.cena()->atual().texto == "a1", m.cena() ? 1 : 0);
    m.definirDecisoes("a:2"); m.comecarEm(10); c.px = 30; passo(2, nada); conf("roteiro: outra decisao, outros presentes", m.presentes().size() == 1, long(m.presentes().size()));
    m.definirDecisoes("a:1"); c = {}; c.dirigindo = true; c.px = 100; m.comecarEm(11); int fila = 0, motos = 0, taxis = 0; conf("roteiro: sem chuva na missao seguinte", m.chuva() < 0, 1);
    passo(20, [&](const MissionCmd &q) { for (std::size_t k = 0; k < std::size_t(MissionCtx::FROTA); ++k) if (const auto &w = q.novo[k]; w.papel == PapelCarro::COMBOIO) { ++fila; motos += w.tipo == int(CarType::MOTO); taxis += w.tipo == int(CarType::TAXI); c.carroOk[k] = true; c.carroX[k] = 120.f + 13.f * float(k); } return false; });
    conf("roteiro: carreata de dez veiculos diferentes", fila == 10 && motos == 1 && taxis == 1, fila);
    m.pontoNaTrilha = [](void *, float x, float z, float, float &ox, float &oz, float &r) { ox = x + 20; oz = z; r = 0; return true; };
    c = {}; c.voando = true; c.altura = 90; c.px = 100; m.comecarEm(12); passo(5, nada); const float x0 = m.aviao().x, z0 = m.aviao().z; passo(2, nada);
    const float andou = std::hypot(m.aviao().x - x0, m.aviao().z - z0); conf("roteiro: o aviao em fuga voa sem parar", m.aviao().ha && !m.aviao().noChao && andou > 50 && andou < 140, long(andou));
    m.pontoCeu(0, ax, az, alto); c.px = ax; c.pz = az; passo(0.2f, nada); conf("roteiro: passou o ultimo anel, ele desce", m.missao() == 12 && m.pontosCeu(at) == 0, m.missao());
    conf("roteiro: pousou, no chao e parado", passo(16, [&](const MissionCmd &) { return m.aviao().noChao; }) && m.aviao().alto < 0.1f, long(m.aviao().alto));
    conf("roteiro: fim da perseguicao aerea", passo(8, [&](const MissionCmd &) { return m.terminou(); }), m.missao());
    conf("roteiro: tela final aparece e depois libera a tela", m.telaFinal() && !passo(Missions::TELA_FINAL_S + 1, nada) && !m.telaFinal(), 1);
  }
  Missions m(guia, lugares); conf("historia: carrega", m.load(roteiroReal), m.total());
  for (const char *dec : {"", "na_cola:1,segunda_lista:1,vindima:1", "na_cola:2,segunda_lista:2,vindima:2",
                          "na_cola:1,segunda_lista:1,vindima:1,perdoar:1,dono_da_cidade:1", "na_cola:1,segunda_lista:2,vindima:2,perdoar:2,dono_da_cidade:2"}) {
    m.definirDecisoes(dec); int faltam = 0;
    for (int k = 0; k < m.total(); ++k) { std::string t, d; m.diario(k, t, d); if (t.empty() || d.size() < 20) { ++faltam; std::printf("  sem diario: %s\n", m.id(k)); } }
    conf("historia: diario de todas as missoes", faltam == 0 && m.decisoes() == dec, faltam);
  }
  m.definirDecisoes("segunda_lista:1,perdoar:2,dono_da_cidade:1"); m.comecarEm(m.total()); conf("historia: Ze mandado embora nao acompanha", m.acompanhante() < 0, m.acompanhante());
  m.definirDecisoes("segunda_lista:1,perdoar:1,dono_da_cidade:1"); m.comecarEm(m.total()); conf("historia: Ze perdoado acompanha", m.acompanhante() >= 0, m.acompanhante());
  m.definirDecisoes("segunda_lista:2,perdoar:1,dono_da_cidade:2"); m.comecarEm(m.total()); conf("historia: com a empresa, anda sozinho", m.acompanhante() < 0, m.acompanhante());
  m.definirDecisoes("na_cola:2,segunda_lista:2,vindima:2"); m.comecarEm(m.total()); conf("historia: Ze acompanha no modo livre", m.terminou() && m.acompanhante() >= 0 && m.missao() == m.total(), m.acompanhante());
  return falhas;
}
