// Teste dos dados do mapa SEM janela: baixa/decodifica o tile do Centro de Jundiaí (Overture) e o relevo e
// confere quantidades mínimas. Uso: atj --teste-dados
#include "game/Conversas.hpp"
#include "game/Estilo.hpp"
#include "render/Pintura.hpp"
#include "game/Moradores.hpp"
#include "audio/Voz.hpp"
#include "map/Nomes.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#include "ai/RoadGraph.hpp"
#include "core/Ritmo.hpp"
#include "map/MVT.hpp"
#include "map/PMTiles.hpp"
#include "map/Projection.hpp"
#include "map/Terrain.hpp"
#include "map/MapConfig.hpp"
#include "game/Salvo.hpp"
#include "game/Economia.hpp"
#include "core/Controle.hpp"
#include "platform/Aparelho.hpp"
#include "ui/Escala.hpp"
#include <cmath>
#include "raylib.h"
#include <cstdio>
#include <filesystem>
#include <string>

int testeRoteiro(const char *roteiroReal); // tools/TesteRoteiro.cpp
int testeDados() {
  const int z = 14;
  const int x = int(TileMath::lon2x(MapConfig::CENTRO_LON, z)), y = int(TileMath::lat2y(MapConfig::CENTRO_LAT, z));
  int falhas = 0;
  auto conf = [&](const char *nome, bool ok, long valor) { std::printf("%s  %-46s %ld\n", ok ? "PASSOU" : "FALHOU", nome, valor); falhas += !ok; };
  const char *temas[] = {"buildings", "transportation", "places", "base"};
  const char *camadas[] = {"building", "segment", "place", "land_use"};
  const long minimo[] = {5000, 500, 500, 10};
  for (int i = 0; i < 4; ++i) {
    PMTiles pm(MapConfig::overtureUrl(temas[i]), std::string("overture/") + temas[i]);
    std::vector<std::uint8_t> bytes; MVT::Tile t;
    const int zz = i == 3 ? 13 : z, xx = i == 3 ? x / 2 : x, yy = i == 3 ? y / 2 : y;
    const bool ok = pm.tile(zz, xx, yy, bytes) && MVT::decode(bytes, t);
    const MVT::Layer *L = ok ? t.layer(camadas[i]) : nullptr;
    char nome[96]; std::snprintf(nome, sizeof nome, "Overture %s/%s (tile %d/%d/%d)", temas[i], camadas[i], zz, xx, yy);
    conf(nome, L && long(L->features.size()) >= minimo[i], L ? long(L->features.size()) : -1);
    if (L && i == 0) { // prédios: confere a geometria e uma altura real
      std::vector<MVT::Ring> rings; long comAltura = 0, aneis = 0;
      for (const auto &f : L->features) { MVT::geometry(f, rings); aneis += long(rings.size()); if (L->prop(f, "height") || L->prop(f, "num_floors")) ++comAltura; }
      conf("anéis de polígono dos prédios", aneis >= long(L->features.size()), aneis);
      conf("prédios com altura/andares reais", comAltura > 20, comAltura);
    }
  }
  Projection proj(MapConfig::CENTRO_LON, MapConfig::CENTRO_LAT);
  Terrain ter(proj);
  const bool tok = ter.ensure(-500, -500, 500, 500);
  conf("relevo (AWS Terrarium) carregado", tok, tok);
  const float h = ter.height(0, 0) + 0; // sem setOrigin: altura absoluta
  conf("altura do Centro de Jundiaí em metros (≈ 700)", h > 600 && h < 800, long(h));
  { // malha viária: quadra 3×3 com pontas iguais → 9 nós, 12 arestas; A* de canto a canto = 400 m pelo caminho curto
    std::vector<RoadPiece> r;
    auto rua = [&](float ax, float az, float bx, float bz) { RoadPiece p{}; p.ax = ax; p.az = az; p.bx = bx; p.bz = bz; p.w = 8; r.push_back(p); };
    for (int i = 0; i < 3; ++i) for (int k = 0; k < 2; ++k) { rua(k * 100.f, i * 100.f, k * 100.f + 100, i * 100.f); rua(i * 100.f, k * 100.f, i * 100.f, k * 100.f + 100); }
    RoadGraph g; g.build({&r});
    conf("malha viária: nós", g.nodes.size() == 9, long(g.nodes.size()));
    conf("malha viária: arestas", g.edges.size() == 12, long(g.edges.size()));
    int cam[16]; const int n = g.astar(g.nearestNode(0, 0), g.nearestNode(200, 200), cam, 16);
    conf("A*: nós no caminho curto", n == 5, n);
    for (RoadPiece &p : r) if (p.az == 0 && p.bz == 0) p.unica = true; // a rua de cima só vai para o leste
    g.build({&r}); const int ida = g.astar(g.nearestNode(0, 0), g.nearestNode(200, 0), cam, 16, 6000, true), volta = g.astar(g.nearestNode(200, 0), g.nearestNode(0, 0), cam, 16, 6000, true), aPe = g.astar(g.nearestNode(200, 0), g.nearestNode(0, 0), cam, 16);
    conf("mão única: carro vai reto e volta pela rua de baixo; a pé, reto", ida == 3 && volta == 5 && aPe == 3, volta);
  }
  { // qualidade automática: desce no aparelho lento, sobe com folga, desiste se não ajuda
    auto rodar = [](Ritmo &q, float dt, float seg) { for (float t = 0; t < seg; t += dt) q.quadro(dt); };
    Ritmo a; rodar(a, 1 / 60.f, 30); conf("ritmo: 60 fps não mexe", a.nivel() == 0, a.nivel());
    Ritmo b; for (float t = 0; t < 30;) { const float dt = b.nivel() >= 2 ? 1 / 45.f : 1 / 30.f; b.quadro(dt); t += dt; }
    conf("ritmo: desce até caber", b.nivel() == 2, b.nivel());
    rodar(b, 1 / 60.f, 60); conf("ritmo: sobe com folga", b.nivel() == 0, b.nivel());
    Ritmo d; rodar(d, 1 / 12.f, 2.2f); conf("ritmo: muito lento chega ao fundo em 2 s", d.nivel() == Ritmo::NIVEIS - 1, d.nivel());
    Ritmo c; rodar(c, 1 / 30.f, 60); conf("ritmo: tela de 30 Hz volta ao cheio", c.nivel() == 0, c.nivel());
  }
  { // qualidade inicial pelo aparelho, descida automática e escala da interface
    using Aparelho::Tipo;
    struct Caso { const char *nome; Aparelho::Ficha f; int q; };
    const Caso casos[] = {{"PC com placa", {Tipo::PC, 16, 12, "NVIDIA GeForce GTX 1060/PCIe/SSE2"}, 2}, {"PC sem informacao", {Tipo::PC, 0, 0, ""}, 2},
                          {"notebook com video integrado", {Tipo::PC, 8, 4, "Mesa Intel(R) UHD Graphics 620 (KBL GT2)"}, 1}, {"PC sem placa", {Tipo::PC, 16, 8, "llvmpipe (LLVM 17)"}, 0},
                          {"celular de 3 GB", {Tipo::CELULAR, 2.8f, 8, "PowerVR Rogue GE8320"}, 0}, {"celular de 4 GB, Adreno 506", {Tipo::CELULAR, 3.7f, 8, "Adreno (TM) 506"}, 0},
                          {"celular de 6 GB, Adreno 619", {Tipo::CELULAR, 5.6f, 8, "Adreno (TM) 619"}, 0}, {"celular de 8 GB, Adreno 730", {Tipo::CELULAR, 7.4f, 8, "Adreno (TM) 730"}, 1}, {"celular de 4 GB, Mali-G57", {Tipo::CELULAR, 3.7f, 8, "Mali-G57"}, 0},
                          {"navegador que nao conta nada", {Tipo::NAVEGADOR, 0, 0, "WebKit WebGL"}, 1}, {"navegador de celular", {Tipo::NAVEGADOR, 4, 8, "WebKit WebGL", true}, 0}, {"navegador com 2 GB", {Tipo::NAVEGADOR, 2, 8, "WebKit WebGL"}, 0},
                          {"navegador sem placa", {Tipo::NAVEGADOR, 8, 4, "ANGLE (Google, Vulkan 1.3.0 (SwiftShader Device (Subzero) (0x0000C0DE)), SwiftShader driver)"}, 0},
                          {"navegador sem placa, Windows", {Tipo::NAVEGADOR, 8, 4, "ANGLE (Microsoft, Microsoft Basic Render Driver (0x0000008C) Direct3D11 vs_5_0 ps_5_0, D3D11)"}, 0},
                          {"navegador com placa", {Tipo::NAVEGADOR, 8, 12, "ANGLE (NVIDIA, NVIDIA GeForce GTX 1060 6GB (0x00001C03) Direct3D11 vs_5_0 ps_5_0, D3D11)"}, 1},
                          {"navegador de celular forte", {Tipo::NAVEGADOR, 8, 8, "ANGLE (Qualcomm, Adreno (TM) 730, OpenGL ES 3.2)", true}, 0}};
    for (const Caso &c : casos) { const int q = Aparelho::qualidadeInicial(c.f); conf((std::string("qualidade: ") + c.nome).c_str(), q == c.q, q); }
    Ritmo r; int k = 0; while (!r.esgotado() && k < 100000) { r.quadro(r.nivel() == Ritmo::NIVEIS - 1 ? 0.030f : 0.040f); ++k; } // melhora ao descer, mas não chega
    conf("ritmo: pede qualidade menor quando nada basta", r.esgotado() && r.nivel() == Ritmo::NIVEIS - 1, k);
    Ritmo b; bool pediu = false; for (int i = 0; i < 6000; ++i) { b.quadro(1.f / 60.f); pediu = pediu || b.esgotado(); }
    conf("ritmo: fluido nunca pede", !pediu && b.nivel() == 0, b.nivel());
    conf("escala: 720p, 1080p e 4K", Ui::escala(1280, 720, false) == 1.f && Ui::escala(1920, 1080, false) == 1.f && Ui::escala(3840, 2160, false) == 2.f, 0);
    conf("escala: celular 2400x1080 e tablet 4:3", std::fabs(Ui::escala(2400, 1080, true) - 2.7f) < 1e-3f && 2048 / Ui::escala(2048, 1536, true) >= 679.f, 0);
  }
  { // controle (gamepad): eventos de mentira do raylib, sem aparelho
    const auto manda = [](unsigned tipo, int a, int b, int v) { AutomationEvent e{}; e.type = tipo; e.params[0] = a; e.params[1] = b; e.params[2] = v; PlayAutomationEvent(e); };
    constexpr unsigned LIGA = 9, DESLIGA = 10, SOLTA = 11, APERTA = 12, EIXO = 13; // AutomationEventType do rcore.c
    const auto eixo = [&](int e, float v) { manda(EIXO, 0, e, int(v * 32768.f)); };
    constexpr float DT = 1.f / 60.f;
    FrameInput in; Controle::ler(in, false, DT); conf("controle: desligado nao mexe em nada", in.fwd == 0 && in.side == 0 && in.lookYaw == 0, 0);
    manda(LIGA, 0, 0, 0); for (int e = 0; e < 4; ++e) eixo(e, 0.08f); // folga de controle gasto
    in = {}; Controle::ler(in, false, DT); conf("controle: gatilho nunca solto e folga nao andam", in.fwd == 0 && in.side == 0 && !in.run && in.lookYaw == 0, 0);
    eixo(GAMEPAD_AXIS_LEFT_TRIGGER, -1); eixo(GAMEPAD_AXIS_RIGHT_TRIGGER, -1);
    in = {}; Controle::ler(in, true, DT); conf("controle: gatilhos soltos", in.fwd == 0, long(in.fwd * 100));
    eixo(GAMEPAD_AXIS_RIGHT_TRIGGER, 1); in = {}; Controle::ler(in, true, DT); conf("controle: acelera no fundo", in.fwd > 0.99f, long(in.fwd * 100));
    in = {}; Controle::ler(in, false, DT); conf("controle: a pe o mesmo gatilho corre", in.run && in.fwd == 0, 0);
    eixo(GAMEPAD_AXIS_RIGHT_TRIGGER, -1); eixo(GAMEPAD_AXIS_LEFT_TRIGGER, 1); in = {}; Controle::ler(in, true, DT); conf("controle: freia", in.fwd < -0.99f, long(in.fwd * 100));
    eixo(GAMEPAD_AXIS_LEFT_TRIGGER, -1); eixo(GAMEPAD_AXIS_LEFT_X, 0); eixo(GAMEPAD_AXIS_LEFT_Y, -1); eixo(GAMEPAD_AXIS_RIGHT_X, 1);
    in = {}; Controle::ler(in, false, DT); conf("controle: anda para a frente e gira a camera", in.fwd > 0.99f && in.side == 0 && in.lookYaw < -0.03f, long(in.lookYaw * 1000));
    manda(APERTA, 0, GAMEPAD_BUTTON_RIGHT_FACE_UP, 0); manda(APERTA, 0, GAMEPAD_BUTTON_MIDDLE_RIGHT, 0);
    in = {}; const Controle::Extra x = Controle::ler(in, false, DT); conf("controle: Y entra, START pausa", in.pressE && x.pausa && !in.pular, 0);
    manda(SOLTA, 0, GAMEPAD_BUTTON_RIGHT_FACE_UP, 0); manda(SOLTA, 0, GAMEPAD_BUTTON_MIDDLE_RIGHT, 0); manda(APERTA, 0, GAMEPAD_BUTTON_LEFT_FACE_DOWN, 0);
    const ComandoMenu c = Controle::menu(); conf("controle: menu desce", c.passo == 1 && !c.ok && !c.voltar, c.passo);
    manda(SOLTA, 0, GAMEPAD_BUTTON_LEFT_FACE_DOWN, 0); manda(DESLIGA, 0, 0, 0);
  }
  { // jogo salvo: ida e volta, arquivo antigo, arquivo principal estragado
    const std::string arq = (std::filesystem::temp_directory_path() / "atj-teste-salvo.txt").string(); // a pasta do jogo pode ser só leitura (CI)
    Salvo::apagar(arq);
    Salvo::Dados a, b; conf("salvo: sem arquivo", !Salvo::ler(arq, b), 0);
    a.decisoes = "na_cola:2,segunda_lista:1"; a.missao = 5; a.dinheiro = 1234.56f; a.visitados = 0x8000000000000001ull; a.id = "corrida"; a.visual = "1;21000010;0402000000020000"; a.economia = "1;00000000300000000000000000000000;5,0,0,0,0"; a.divida = 320.5f; a.fome = 42; a.dia = 7; a.hora = 21.25f; a.casa = true; a.estacao = 3; a.volume = 4; a.radio = false; a.casaX = -120.5f; a.casaZ = 88.f;
    a.casaCentro = true; conf("salvo: grava", Salvo::gravar(arq, a), 0);
    conf("salvo: volta igual", Salvo::ler(arq, b) && a == b, b.missao);
    conf("salvo: sem sobra", !FileExists((arq + ".novo").c_str()), 0);
    a.dinheiro = 99.f; conf("salvo: por cima", Salvo::gravar(arq, a) && Salvo::ler(arq, b) && a == b, long(b.dinheiro));
    char velho[] = "missao=3 dinheiro=80.00\n"; SaveFileText(arq.c_str(), velho);
    conf("salvo: arquivo antigo", Salvo::ler(arq, b) && b.missao == 3 && b.id.empty() && b.decisoes.empty(), b.missao);
    char lixo[] = "mis"; SaveFileText(arq.c_str(), lixo); char bom[] = "missao=4 dinheiro=10.00 visitados=0 id=entrega\n"; SaveFileText((arq + ".novo").c_str(), bom);
    conf("salvo: principal estragado usa o outro", Salvo::ler(arq, b) && b.id == "entrega", b.missao);
    Salvo::apagar(arq);
  }
  { // estilo (etapa 3): roupa, cabelo, barba, tatuagem e a pintura da textura
    Estilo e; conf("estilo: arquivo lido", e.carregar(ATJ_MISSOES "/visual.json"), long(e.grupos.size())); float din = 100; const float p = e.grupos[Estilo::CAMISA].itens[2].preco;
    conf("estilo: sem dinheiro não veste", [&] { float pouco = p - 1; return !e.escolher(Estilo::CAMISA, 2, pouco, true) && pouco == p - 1 && e.original(); }(), 0);
    conf("estilo: compra e veste", e.escolher(Estilo::CAMISA, 2, din, true) && din == 100.f - p && e.qual(Estilo::CAMISA) == 2, long(din));
    conf("estilo: volta e veste de novo sem pagar", e.escolher(Estilo::CAMISA, 0, din, true) && e.escolher(Estilo::CAMISA, 2, din, true) && din == 100.f - p, long(din));
    conf("estilo: bloqueado antes da missão", !e.escolher(Estilo::CAMISA, 6, din, false) && e.qual(Estilo::CAMISA) == 2, 0);
    Estilo v; v.carregar(ATJ_MISSOES "/visual.json"); v.abrir(e.salvo()); conf("estilo: salva e volta igual", v.salvo() == e.salvo() && v.qual(Estilo::CAMISA) == 2 && v.tem(Estilo::CAMISA, 2) && !v.tem(Estilo::CAMISA, 1), 0);
    int zerou = 0; for (const char *q : {"", "1;", "2;20000000;0400000000000000", "1;99999999;zzzzzzzzzzzzzzzz"}) { v.abrir(q); zerou += v.original(); } v.abrir("1;20000000;0000000000000000"); zerou += v.original(); // usa o que não comprou
    conf("estilo: salvo vazio ou estragado começa do original", zerou == 5, zerou);
    Image im = GenImageColor(8, 8, Color{180, 190, 205, 255}), mp = GenImageColor(8, 8, Color{32, 160, 0, 255}); ImageFormat(&im, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8); ImageFormat(&mp, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8); for (int y = 0; y < 8; ++y) static_cast<Color *>(mp.data)[y * 8] = {0, 0, 0, 255};
    Pintura::pintar(im, mp, e); const Color fora = static_cast<Color *>(im.data)[0], dentro = static_cast<Color *>(im.data)[3]; conf("estilo: pinta só a parte da roupa", fora.r == 180 && fora.b == 205 && dentro.r < 60 && dentro.b < 70, dentro.r); UnloadImage(im); UnloadImage(mp);
  }
  { // economia (etapa 3): peças, negócios e jogo salvo
    using C = Economia::Compra; Economia e; conf("economia: arquivo lido", e.carregar(ATJ_MISSOES "/economia.json"), long(e.negocios.size()));
    { Fome f; f.aj = e.fome; f.comecar(24.f, 100.f); float vida = 100.f, r = 24.f; int avisos = 0; const float fim = 24.f + e.fome.horas; // fome: avisa uma vez por etapa, enfraquece até o mínimo e passa comendo
      while (r < fim - 0.5f) avisos += f.passar(r += 0.05f, vida) != Fome::NADA; conf("fome: avisa antes de fazer mal", avisos == 1 && vida == 100.f && f.nivel > 0, avisos);
      while (r < fim + 48.f) avisos += f.passar(r += 0.05f, vida) != Fome::NADA; conf("fome: enfraquece, mas não derruba", avisos == 2 && f.nivel == 0 && std::fabs(vida - e.fome.vidaMinima) < 0.01f, long(vida));
      f.comer(70.f); f.passar(r += 0.05f, vida); conf("fome: comer resolve", f.nivel > 69.f && std::fabs(vida - e.fome.vidaMinima) < 0.01f, long(f.nivel)); f.passar(r += 200.f, vida); conf("fome: dormir dá fome, mas não faz mal", std::fabs(f.nivel - e.fome.restoDoSono) < 0.01f && vida >= e.fome.vidaMinima, long(f.nivel)); }
    const float p0 = e.precoPeca(2, Economia::MOTOR), justo = p0; float din = p0 - 1.f;
    conf("economia: sem dinheiro não compra", e.melhorar(2, Economia::MOTOR, din, true) == C::SEM_DINHEIRO && din == p0 - 1.f && e.nivel(2, Economia::MOTOR) == 0, 0);
    din = justo; conf("economia: antes da missão, bloqueado", e.melhorar(2, Economia::MOTOR, din, false) == C::BLOQUEADO && din == justo, 0);
    conf("economia: compra com o valor exato", e.melhorar(2, Economia::MOTOR, din, true) == C::FEITA && din == 0.f && e.fator(2, Economia::MOTOR) > 1.f, e.nivel(2, Economia::MOTOR));
    conf("economia: só o carro melhorado muda", e.fator(1, Economia::MOTOR) == 1.f && e.fator(2, Economia::FREIOS) == 1.f, 0);
    din = 1e5f; for (int i = 0; i < Economia::NIVEIS; ++i) e.melhorar(2, Economia::MOTOR, din, true);
    const float resto = din; conf("economia: nível máximo não cobra", e.melhorar(2, Economia::MOTOR, din, true) == C::JA_TEM && din == resto && e.nivel(2, Economia::MOTOR) == Economia::NIVEIS, e.nivel(2, Economia::MOTOR));
    const float renda = e.negocios[0].renda;
    conf("negócio: compra uma vez só", e.comprar(0, din, 5, true) == C::FEITA && e.comprar(0, din, 5, true) == C::JA_TEM && din == resto - e.negocios[0].preco, 0);
    conf("negócio: não rende no dia da compra", e.noCaixa(0, 5) == 0.f && e.noCaixa(0, 6) == renda, long(e.noCaixa(0, 6)));
    conf("negócio: caixa para no limite de dias", e.noCaixa(0, 500) == renda * float(e.diasGuardados), long(e.noCaixa(0, 500)));
    conf("negócio: recolhe uma vez por dia", e.recolher(0, 7) == renda * 2.f && e.recolher(0, 7) == 0.f && e.recolher(0, 3) == 0.f, 0);
    conf("negócio: de outro dono não rende", e.noCaixa(1, 99) == 0.f, 0);
    Economia v; v.carregar(ATJ_MISSOES "/economia.json"); v.abrir(e.salvo());
    conf("economia: salva e volta igual", v.salvo() == e.salvo() && v.nivel(2, Economia::MOTOR) == Economia::NIVEIS && v.dono(0) && !v.dono(1), 0);
    const int adega = v.indice("vinicola"), sitio = v.indice("sitio"), gar = v.indice("garagem"); const float base = v.negocios[std::size_t(std::max(0, adega))].base; int qual = 1;
    const auto escolheu = [&](int d) { qual = d; v.aplicarEscolhas([](void *u, const char *id) { return std::string(id) == "vindima" ? *static_cast<int *>(u) : 0; }, &qual); return v.negocios[std::size_t(adega)].preco; };
    conf("negócio: vindima, com o cheque fica mais caro", adega >= 0 && sitio >= 0 && gar >= 0 && escolheu(1) > base && v.negocios[std::size_t(gar)].preco == v.negocios[std::size_t(gar)].base, long(escolheu(1)));
    conf("negócio: vindima, rasgado fica mais barato", escolheu(2) < base && v.negocios[std::size_t(sitio)].preco < v.negocios[std::size_t(sitio)].base, long(escolheu(2)));
    struct D { int v, f; } ds{1, 1}; const auto finais = [&](int vi, int fi) { ds = {vi, fi}; v.aplicarEscolhas([](void *u, const char *id) { const D &q = *static_cast<D *>(u); return std::string(id) == "vindima" ? q.v : std::string(id) == "dono_da_cidade" ? q.f : 0; }, &ds); return v.negocios[std::size_t(adega)].preco; };
    conf("negócio: cooperativa barateia, empresa encarece", finais(0, 1) < base && finais(0, 2) > base, long(finais(0, 1)));
    conf("negócio: as duas decisões se somam no preço", finais(2, 1) < finais(0, 1) && finais(1, 2) > finais(0, 2), long(finais(2, 1)));
    conf("negócio: sem escolha volta ao preço normal", escolheu(0) == base, long(base));
    int zerou = 0; for (const char *t : {"", "1;", "lixo", "1;99999999999999999999999999999999;1"}) { v.abrir(t); zerou += v.nivel(2, Economia::MOTOR) == 0 && !v.dono(0); }
    conf("economia: salvo vazio ou estragado começa do zero", zerou == 4, zerou);
  }
  { // nomes: marca real nunca aparece; praça, parque e museu mantêm o nome público
    Nomes nm; const bool leu = nm.carregar(ATJ_MISSOES "/fofoca/nomes.json"); int vazou = 0;
    for (const char *cat : {"parking", "gas_station", "supermarket", "pharmacy", "bank", "coffee_shop", "shopping_center", "professional_services", ""}) if (nm.ficticio("Marca Tal", "Marca Tal", cat).find("Marca") != std::string::npos) ++vazou;
    conf("nomes de comércio fictícios", leu && vazou == 0, vazou);
    conf("lugar público mantém o nome", nm.ficticio("Parque Tal", "Parque Tal", "park") == "Parque Tal", 1);
    const std::string f = nm.doTipo("Boteco Alvorada", "farmacia");
    conf("o nome combina com o salão", (f == "Farmácia Alvorada" || f == "Drogaria Alvorada") && nm.doTipo("Pizzaria Tico-tico", "restaurante") == "Pizzaria Tico-tico" && nm.doTipo("Casa de Tintas Coruja", "roupas").find("Tintas") == std::string::npos &&
         nm.doTipo("Bazar Paineira", "loja") == "Bazar Paineira" && nm.doTipo("Parque Tal", "bar") == "Parque Tal", 1);
  }
  { // vozes: toda fala da rua e dos atendentes tem gravação nas duas vozes, e a mistura devolve som na duração certa
    Voz voz; const bool leu = voz.carregar(ATJ_MISSOES "/fofoca/vozes.bin");
    std::ifstream fj(ATJ_NPCS "/profissoes.json"); const nlohmann::json j = nlohmann::json::parse(fj, nullptr, false);
    long textos = 0, sem = 0; std::string um;
    const auto ver = [&](const nlohmann::json &l) { for (const auto &s : l) { const std::string t = s.get<std::string>(); ++textos; um = t; for (char v : {'f', 'm'}) if (voz.duracao(t.c_str(), {v, 1.f}) < 0.2f) { ++sem; std::printf("sem voz (%c): %s\n", v, t.c_str()); } } };
    if (j.is_object()) { for (const auto &t : j["rua"]) if (t.is_array()) ver(t); for (const auto &p : j["profissoes"]) if (p.contains("falas")) ver(p["falas"]);
      for (const char *g : {"duplas", "comigo"}) for (const auto &q : j["conversas"][g]) ver(q["falas"]); for (const auto &l : j["conversas"]["lembra"]) ver(l); }
    { // conversas: a qualquer hora há assunto; as falas da dupla se alternam e vêm do mesmo roteiro, em ordem
      Conversas c; const int n = c.carregar(ATJ_NPCS "/profissoes.json"); int ruins = 0, seguidas = 0;
      const auto lista = [&](const char *g, const std::string &a, const std::string &b) { for (const auto &q : j["conversas"][g]) for (std::size_t k = 0; k + 1 < q["falas"].size(); ++k) if (q["falas"][k] == a && q["falas"][k + 1] == b) return true; return false; };
      for (int h = 0; h < 24; ++h) for (int ch = 0; ch < 2; ++ch) {
        c.esquecer(1); c.esquecer(2); if (!c.juntar(1, 2, {float(h) + 0.5f, ch == 1, false})) { ++ruins; continue; }
        std::string ant; int quem = 0, esp = 1; while (const char *s = c.seguir(1, quem)) { ruins += quem != esp; esp = 3 - esp; if (!ant.empty()) { ++seguidas; ruins += !lista("duplas", ant, s); } ant = s; }
      }
      conf("conversas de dois com sentido", n > 20 && ruins == 0 && seguidas > 100, seguidas);
      const auto e = [&](const char *ch, const char *s) { for (const auto &t : j["conversas"]["lembra"][ch]) if (t == s) return true; return false; };
      const Conversas::Agora dia{15.f, false, false}; const std::string a = c.comJogador(5, dia), b = c.comJogador(5, dia), d = c.comJogador(5, dia); const bool fim = e("tchau", c.comJogador(5, dia));
      c.trombou(6); const bool cobra = e("esbarrao", c.comJogador(6, dia)) && !e("esbarrao", c.comJogador(6, dia)); c.viu(7, Conversas::CRIME, true); const bool crime = e("crime", c.comJogador(7, dia)); c.esquecer(7); const bool outra = !e("crime", c.comJogador(7, dia));
      conf("conversa com o jogador: continua o assunto, lembra e se despede", lista("comigo", a, b) && lista("comigo", b, d) && fim && cobra && crime && outra, 1);
    }
    conf("falas com voz gravada", leu && textos > 100 && sem == 0, textos);
    Moradores mo; int pedacos = 0; const bool caso = mo.carregar(ATJ_MISSOES "/fofoca/caso.json");
    const int mudos = caso ? mo.semGravacao(voz, pedacos) : -1; conf("falas do caso com voz gravada", caso && mudos == 0 && pedacos > 500, pedacos);
    voz.update({0, 0, 0}, {0, 0, 1});
    const float dur = voz.duracao(um.c_str(), {'f', 1.f}); const bool tocou = voz.dizer(1, um.c_str(), {'f', 1.f}, {0, 0, 2.f});
    static float buf[2048]; double e = 0; long n = 0; float pico = 0;
    while (voz.falando(1) && n < 44100 * 20) { for (float &x : buf) x = 0; voz.misturar(buf, 1024); for (float x : buf) { e += double(x) * double(x); pico = std::max(pico, std::fabs(x)); } n += 1024; }
    conf("voz decodificada (ms)", tocou && std::fabs(float(n) / 44100.f - dur) < 0.05f && e / double(n) > 1e-3 && pico < 1.6f, long(dur * 1000));
    conf("voz longe não toca", !voz.dizer(2, um.c_str(), {'f', 1.f}, {0, 0, 60.f}), 60);
    int juntas = 0; for (int k = 0; k < 6; ++k) juntas += voz.dizer(10 + k, um.c_str(), {'f', 1.f}, {1, 0, 1});
    conf("no máximo 3 vozes juntas", juntas == Voz::SIMULTANEAS, juntas);
  }
  falhas += testeRoteiro(ATJ_MISSOES "/missoes.lua");
  std::printf("%s\n", falhas ? "REPROVADO" : "APROVADO");
  return falhas ? 1 : 0;
}
