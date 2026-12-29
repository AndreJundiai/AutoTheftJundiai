#pragma once
#include "game/Comercio.hpp"
#include "ui/Painel.hpp"
#include "core/EventBus.hpp"
#include "game/EnterExit.hpp"
#include "game/Guia.hpp"
#include "game/Interiores.hpp"
#include "game/NamedNpcs.hpp"
#include "game/PlacesIndex.hpp"
#include "map/Streamer.hpp"
#include "physics/Physics.hpp"
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
/**
 * TESTE DOS LUGARES (ATJ_TESTE_LUGARES=1 com --teste-mapa): um de cada tipo de interior. O jogador vai ANDANDO, pela física de
 * verdade, da calçada até a porta e até o ponto da ação; aperta E; o teste confere o que mudou (vida, dinheiro, hora, carro);
 * e ele sai andando pela mesma porta. Se a porta, a rampa ou um móvel barrar, ele fica preso e o teste reprova.
 * Antes, confere com raios a porta de TODOS os lugares do mapa carregado: nada pode estar entre a calçada e o salão.
 * Quem atende também precisa contar uma fofoca do caso (Moradores::fofocaDoBalcao), menos na casa e na garagem do jogador;
 * e o funcionário com nome, na segunda conversa.
 * Tira uma foto por lugar (lugar-<id>.png). ATJ_TESTE_LUGARES=catedral,casa testa só esses.
 */
class RoteiroLugares {
public:
  /** O que o teste mexe e confere no jogo. */
  struct Jogo { float &dinheiro, &vida, &hora; int &dia; const char *dialogo; Vehicle *const *carros; const PlacesIndex &onde; const Guia &guia; bool caso; int fofocas; const NamedNpcs &npcs; Painel &painel; Economia &economia; Comercio &comercio; Estilo &estilo; };
  int escolha = 0; // botão que o teste aperta no painel aberto
  bool ligado = false, fim = false, pronta = false; char foto[48] = "";

  void iniciar() { const char *e = std::getenv("ATJ_TESTE_LUGARES"); ligado = e != nullptr; if (ligado && std::strcmp(e, "1")) so = std::string(",") + e + ","; }

  /** Antes de o jogo ler os comandos do quadro: decide para onde andar e quando apertar E. */
  void quadro(float dt, FrameInput &in, float &yaw, Player &pl, EnterExit &ee, EventBus<> &bus, Physics &phys, const Streamer &mapa, const Interiores &ints, Jogo j) {
    if (fim || pronta) return;
    const auto &tipos = ints.catalogo().tipos;
    if (ordem.empty()) for (const bool longe : {false, true}) for (std::size_t i = 0; i < tipos.size(); ++i) // primeiro os do bairro, depois os do Centro
      if ((tipos[i].raio > 0) == longe && (so.empty() || so.find("," + tipos[i].id + ",") != std::string::npos)) ordem.push_back(int(i));
    if (n >= ordem.size()) { fim = true; return; }
    const TipoInterior &tp = tipos[std::size_t(ordem[n])];
    t += dt;
    switch (fase) {
      case PROCURAR: procurar(tp, pl, phys, mapa, ints, j); break;
      case DIRIGIR: // a garagem traz o ÚLTIMO carro usado: dirige um que não é o primeiro da fila, longe dali, amassa e desce
        if (ee.estado == Estado::APE && t > 0.1f && desceu) { comecarAndar(pl, mapa); break; }
        if (ee.estado == Estado::APE && !desceu && t < 1.f) {
          Vector3 r; float h; if (!mapa.nearestRoad(aqui.portaX + 260.f, aqui.portaZ, r, h)) { falhar("sem rua para o carro"); proximo(); break; }
          j.carros[CARRO]->teleport(phys, r.x, mapa.height(r.x, r.z) + 0.9f, r.z, h); j.carros[CARRO]->dano[0] = 0.6f; ee.forcar(pl, j.carros[CARRO], bus);
        } else if (ee.estado == Estado::DIRIGINDO && t > 1.5f) { in.pressE = true; desceu = true; }
        if (t > 15.f) { falhar("não desceu do carro"); proximo(); }
        break;
      case ENTRAR: if (andar(in, yaw, pl, phys)) { ida = t; t = 0; fase = AGIR; etapa = 0; if (!ints.dentroDe()) falhar("o jogo não percebeu que ele entrou"); } break;
      case AGIR: agir(tp, in, phys, mapa, j); break;
      case CONVERSAR: conversar(in, pl, j); break;
      case SAIR: if (andar(in, yaw, pl, phys)) { std::printf("%-12s %-34s ida %4.1f s · volta %4.1f s · %s\n", tp.id.c_str(), aqui.nome.substr(0, 32).c_str(), double(ida), double(t), erros == antes ? "ok" : "COM ERRO"); std::fflush(stdout); ++certos; proximo(); } break;
    }
    if ((fase == ENTRAR || fase == SAIR) && t > 45.f) {
      const Vector3 p = pl.position(); char m[200]; const float v = (aqui.portaX - p.x) * aqui.nx + (aqui.portaZ - p.z) * aqui.nz;
      std::snprintf(m, sizeof m, "preso em (%.1f, %.1f) %s, ponto %d de %d: a %.2f m da porta, pés %.2f m acima do terreno; o piso fica %.2f m acima", double(p.x), double(p.z), fase == ENTRAR ? "entrando" : "saindo",
                    int(k), int(caminho.size()), double(v), double(p.y - mapa.height(p.x, p.z)), double(aqui.chaoY - mapa.height(p.x, p.z)));
      falhar(m); std::printf("  na frente:"); const float L = std::hypot(caminho[k].x - p.x, caminho[k].y - p.z) + 1e-4f;
      for (const float y : {0.1f, 0.35f, 0.7f, 1.2f, 1.7f}) { // o que barra, por altura
        const JPH::RRayCast r{JPH::RVec3(p.x, p.y + y, p.z), JPH::Vec3((caminho[k].x - p.x) / L * 3.f, 0, (caminho[k].y - p.z) / L * 3.f)}; JPH::RayCastResult h;
        if (phys.sys.GetNarrowPhaseQuery().CastRay(r, h)) std::printf(" a %.2f m de altura, algo a %.2f m (%s, corpo %u);", double(y), double(h.mFraction * 3.f), phys.bodies().GetMotionType(h.mBodyID) == JPH::EMotionType::Static ? "fixo" : phys.bodies().GetMotionType(h.mBodyID) == JPH::EMotionType::Dynamic ? "solto" : "guiado", unsigned(h.mBodyID.GetIndex())); else std::printf(" a %.2f m, livre;", double(y));
      }
      std::printf("\n"); std::snprintf(foto, sizeof foto, "lugar-%s-preso.png", tp.id.c_str()); pronta = true; proximo();
    }
  }
  int resumo() const {
    const bool bom = erros == 0 && (conversou || !so.empty()) && fechadas == 0 && certos == int(ordem.size()) && fim;
    std::printf("lugares: %d de %d tipos visitados a pé, com ação conferida · erros: %d · portas conferidas: %d, fechadas por parede ou objeto: %d, sem caminho reto para clientes: %d\n%s\n", certos, int(ordem.size()), erros, int(vistas.size()), fechadas, semCaminho, bom ? "APROVADO" : "REPROVADO");
    return bom ? 0 : 1;
  }

private:
  enum Fase { PROCURAR, DIRIGIR, ENTRAR, AGIR, CONVERSAR, SAIR };
  static constexpr int CARRO = 3; // qual da fila é "o último usado"
  static constexpr int FOTO = 20; // última etapa da ação (fora dos números das outras)
  static constexpr double CARREGA = 150; // s de relógio para os blocos de um lugar distante chegarem

  void falhar(const char *q) { ++erros; std::printf("ERRO em %s: %s\n", aqui.nome.c_str(), q); std::fflush(stdout); }
  void proximo() { ++n; fase = PROCURAR; t = 0; desde = -1; antes = erros; desceu = false; }

  /** Acha o lugar deste tipo mais perto; os do Centro, primeiro leva o jogador até lá pelo Guia e espera o mapa. */
  void procurar(const TipoInterior &tp, Player &pl, Physics &phys, const Streamer &mapa, const Interiores &ints, const Jogo &j) {
    if (desde < 0) desde = GetTime();
    Vector3 c = pl.position(); bool espera = false;
    if (tp.raio > 0) {
      const char *id = tp.id == "teatro" ? "polytheama" : tp.id == "catedral" ? "catedral" : "sao-vicente";
      int g = -1; for (std::size_t i = 0; i < j.guia.lugares.size(); ++i) if (j.guia.lugares[i].id == id) g = int(i);
      if (g < 0 || !j.caso || !j.onde.get(g, c.x, c.z)) espera = true; // o caso da fofoca começa no bairro
      else { pl.teleport(JPH::RVec3(c.x, mapa.height(c.x, c.z) + 0.3f, c.z)); espera = !mapa.ready(c.x, c.z) || mapa.pending() > 0; }
    } else espera = t < 2.f || !j.caso || mapa.pending() > 0;
    if (!espera) {
      conferirPortas(mapa, phys, ints);
      const InteriorInfo *m = nullptr; float bd = 1e9f;
      mapa.forEachInterior([&](const InteriorInfo &in) { if (const float d = std::hypot(in.portaX - c.x, in.portaZ - c.z); in.tipo == ordem[n] && d < bd) { bd = d; m = &in; } });
      if (m && tp.raio > 0 && tp.id != "delegacia" && bd > 250.f) { aqui = *m; char q[96]; std::snprintf(q, sizeof q, "o do Guia está fechado: o mais perto fica a %.0f m dele", double(bd)); falhar(q); proximo(); return; } // a delegacia não está no Guia
      if (m) { aqui = *m; t = 0; if (tp.efeito == TipoInterior::GARAGEM) fase = DIRIGIR; else comecarAndar(pl, mapa); return; }
    }
    if (GetTime() - desde > (espera ? CARREGA : 5.0)) { aqui.nome = tp.id; falhar(espera ? "o mapa não chegou" : "nenhum lugar deste tipo no mapa carregado"); proximo(); }
  }
  /** Raios da largura do corpo: do pé da rampa ao patamar e do patamar para dentro. */
  void conferirPortas(const Streamer &mapa, Physics &phys, const Interiores &ints) {
    const JPH::SpecifiedObjectLayerFilter estatico(Layer::STATIC); const JPH::NarrowPhaseQuery &q = phys.sys.GetNarrowPhaseQuery();
    mapa.forEachInterior([&](const InteriorInfo &in) {
      if (std::find(vistas.begin(), vistas.end(), in.semente) != vistas.end()) return;
      vistas.push_back(in.semente);
      char q1[260] = ""; std::size_t nq = 0;
      const auto raio = [&](const char *onde, Vector3 a, Vector3 b) { // o que está no caminho, e a que distância do começo
        JPH::RayCastResult h; const JPH::RRayCast r{JPH::RVec3(a.x, a.y, a.z), JPH::Vec3(b.x - a.x, b.y - a.y, b.z - a.z)};
        if (q.CastRay(r, h, {}, estatico) && nq < sizeof q1) nq += std::size_t(std::snprintf(q1 + nq, sizeof q1 - nq, " %s a %.1f m (%.1f, %.1f; %.1f m acima do terreno)", onde, double(h.mFraction * r.mDirection.Length()), double(a.x + (b.x - a.x) * h.mFraction), double(a.z + (b.z - a.z) * h.mFraction),
                                                                                                      double(a.y + (b.y - a.y) * h.mFraction - mapa.height(a.x + (b.x - a.x) * h.mFraction, a.z + (b.z - a.z) * h.mFraction))));
      };
      const Vector3 pat{in.portaX - in.nx * 1.1f, in.chaoY + 1.2f, in.portaZ - in.nz * 1.1f};
      raio("[rampa]", {in.foraX, mapa.height(in.foraX, in.foraZ) + 1.2f, in.foraZ}, pat);
      for (const float u : {-0.3f, 0.3f}) for (const float y : {0.5f, 1.6f}) raio(u < 0 ? "[porta, lado A]" : "[porta, lado B]", {pat.x - in.nz * u, in.chaoY + y, pat.z + in.nx * u}, {in.portaX + in.nx * 0.6f - in.nz * u, in.chaoY + y, in.portaZ + in.nz * 0.6f + in.nx * u});
      Vector3 de{in.portaX + in.nx * 0.6f, in.chaoY + 1.6f, in.portaZ + in.nz * 0.6f};
      for (int i = 0; i <= in.nRota; ++i) { const Vector2 v = i < in.nRota ? in.rota[i] : in.balcao[0]; if (in.nRota == 0) break; const Vector3 ate{v.x, de.y, v.y}; raio("[salão]", de, ate); de = ate; }
      semCaminho += in.nRota == 0;
      if (nq) { ++fechadas; std::printf("PORTA FECHADA: %s (%s) em (%.1f, %.1f), calçada (%.1f, %.1f):%s\n", in.nome.c_str(), ints.catalogo().tipos[std::size_t(in.tipo)].id.c_str(), double(in.portaX), double(in.portaZ), double(in.foraX), double(in.foraZ), q1); }
    });
    std::fflush(stdout);
  }
  /** Da calçada (ou do pé da rampa) até o ponto da ação: o mesmo caminho livre de móveis que os clientes usam. */
  void comecarAndar(Player &pl, const Streamer &mapa) {
    caminho.clear();
    caminho.push_back({aqui.portaX - aqui.nx * 0.9f, aqui.portaZ - aqui.nz * 0.9f}); caminho.push_back({aqui.portaX + aqui.nx * 0.9f, aqui.portaZ + aqui.nz * 0.9f});
    for (int i = 0; i < aqui.nRota; ++i) caminho.push_back(aqui.rota[i]);
    caminho.push_back({aqui.acX, aqui.acZ});
    pl.teleport(JPH::RVec3(aqui.foraX, mapa.height(aqui.foraX, aqui.foraZ) + 0.4f, aqui.foraZ));
    fase = ENTRAR; k = 0; t = 0;
  }
  /** Um passo na direção do próximo ponto; verdadeiro ao chegar no último. */
  float refX = 0, refZ = 0, tParado = 0, contorna = -9, ladoC = 1;
  bool andar(FrameInput &in, float &yaw, const Player &pl, Physics &phys) {
    if (k >= caminho.size()) return true;
    const Vector3 p = pl.position(); const float dx = caminho[k].x - p.x, dz = caminho[k].y - p.z;
    if (dx * dx + dz * dz < (k + 1 == caminho.size() ? 1.f : 0.3f)) { ++k; return k >= caminho.size(); } // o ponto da ação aceita 1,6 m
    yaw = std::atan2(-dx, -dz); in.fwd = 1;
    if (std::hypot(p.x - refX, p.z - refZ) > 0.4f) { refX = p.x; refZ = p.z; tParado = t; } // parou num carro ou objeto: contorna, como uma pessoa (uma vez para cada lado); parede continua reprovando
    else if (t < tParado) { tParado = t; contorna = -9; } else if (t - tParado > 4.f) { contorna = t + 1.6f; ladoC = -ladoC; refX = p.x; refZ = p.z; tParado = t; std::printf("  contornando algo na frente de %s:", aqui.nome.c_str()); const JPH::RRayCast r{JPH::RVec3(p.x, p.y + 0.6f, p.z), JPH::Vec3(dx, 0, dz).NormalizedOr(JPH::Vec3::sAxisX()) * 2.f}; JPH::RayCastResult h;
      if (phys.sys.GetNarrowPhaseQuery().CastRay(r, h)) { const JPH::RVec3 c = phys.bodies().GetCenterOfMassPosition(h.mBodyID); const JPH::AABox b = phys.bodies().GetTransformedShape(h.mBodyID).GetWorldSpaceBounds(); std::printf(" camada %d, tipo %d, centro a %.1f m, tamanho %.1f x %.1f x %.1f, dado %llu\n", int(phys.bodies().GetObjectLayer(h.mBodyID)), int(phys.bodies().GetMotionType(h.mBodyID)), std::hypot(double(c.GetX()) - double(p.x), double(c.GetZ()) - double(p.z)), double(b.GetSize().GetX()), double(b.GetSize().GetY()), double(b.GetSize().GetZ()), static_cast<unsigned long long>(phys.bodies().GetUserData(h.mBodyID))); } else std::printf(" nada no raio\n"); std::fflush(stdout); }
    if (t < contorna && contorna - t < 2.f) yaw += ladoC * 1.35f;
    return false;
  }
  void agir(const TipoInterior &tp, FrameInput &in, Physics &phys, const Streamer &mapa, Jogo j) {
    const auto confere = [&](bool ok, const char *q) { if (!ok) { char m[200]; std::snprintf(m, sizeof m, "%s (dinheiro %.0f, vida %.0f, hora %.1f, dia %d, recado \"%s\")", q, double(j.dinheiro), double(j.vida), double(j.hora), j.dia, j.dialogo); falhar(m); } };
    const auto preparar = [&] { j.dinheiro = 500; j.vida = 30; dia0 = j.dia; in.pressE = true; ++etapa; };
    const auto perto = [&](Vehicle &v) { const Vector3 q = v.position(phys); return std::hypot(q.x - aqui.foraX, q.z - aqui.foraZ); };
    if (fechar) { fechar = false; j.painel.fechar(); concluir(tp, j); return; }
    if (etapa >= 13 && etapa <= 16) { experimentar(tp, j); return; }
    if (etapa == FOTO) { if (t > 0.8f) fotografar(tp, j); return; }
    if (etapa == 0) {
      hora0 = j.hora; fofocas0 = j.fofocas;
      if (tp.efeito == TipoInterior::DESCANSO) j.hora = 22;
      if (tp.efeito == TipoInterior::GARAGEM) confere(perto(*j.carros[CARRO]) > 90.f, "o carro já estava perto da garagem: o teste não prova nada");
      preparar(); return;
    }
    if (etapa == 1) { // logo depois do E
      confere(tp.propria || j.fofocas == fofocas0 + 1, "quem atende não contou a fofoca");
      switch (tp.efeito) {
        case TipoInterior::VIDA: confere(std::fabs(j.vida - std::min(100.f, 30.f + tp.valor)) < 0.5f && std::fabs(j.dinheiro - 500.f + tp.preco) < 0.5f, "vida ou preço errado"); break;
        case TipoInterior::DINHEIRO: confere(std::fabs(j.dinheiro - 500.f - tp.valor + tp.preco) < 0.5f, "dinheiro errado"); break;
        case TipoInterior::DESCANSO: confere(j.hora == 7.f && j.dia == dia0 + 1 && j.vida == 100.f, "dormir às 22h"); j.hora = 3; dia0 = j.dia; in.pressE = true; etapa = 4; return;
        case TipoInterior::CONSERTO: { // sem carro amassado por perto: não cobra; com um na porta: cobra e arruma
          confere(j.dinheiro == 500.f && std::strcmp(j.dialogo, tp.acaoMsg.c_str()) != 0, "cobrou sem ter o que arrumar");
          j.painel.fechar(); // com um carro inteiro perto, o balcão abre
          Vector3 r; float h; if (mapa.nearestRoad(aqui.foraX, aqui.foraZ, r, h)) j.carros[0]->teleport(phys, r.x, mapa.height(r.x, r.z) + 0.9f, r.z, h);
          j.carros[0]->dano[1] = 0.7f; etapa = 5; t = 0; return;
        }
        case TipoInterior::GARAGEM: confere(perto(*j.carros[CARRO]) < 40.f && !j.carros[CARRO]->amassado(), "o último carro usado não veio para a porta"); break;
        case TipoInterior::ESTILO: confere(j.painel.dono == Comercio::P_ESTILO && j.dinheiro == 500.f, "a lista do que trocar não abriu"); escolha = 1 + (tp.id == "barbearia" ? int(Estilo::BARBA) : int(Estilo::CAMISA)); etapa = 13; t = 0; return;
        case TipoInterior::NADA: confere(j.dinheiro == 500.f && j.vida == 30.f, "não devia mexer em nada"); break;
      }
      confere(!tp.acaoMsg.empty() && std::strcmp(j.dialogo, tp.acaoMsg.c_str()) == 0, "recado errado");
      if (tp.espera > 0) { preparar(); return; } // de novo, antes da hora
      concluir(tp, j); return;
    }
    if (etapa == 2) { confere(j.dinheiro == 500.f && j.vida == 30.f && std::strcmp(j.dialogo, tp.acaoMsg.c_str()) != 0, "repetiu antes da hora"); concluir(tp, j); return; }
    if (etapa == 4) { confere(j.hora == 7.f && j.dia == dia0, "dormir às 3h não pode pular um dia"); concluir(tp, j); return; }
    if (etapa == 5 && t > 0.5f) { confere(perto(*j.carros[0]) < 45.f, "a rua fica longe demais da porta"); etapa = 6; j.dinheiro = 500; in.pressE = true; return; }
    if (etapa == 6) { confere(!j.carros[0]->amassado() && std::fabs(j.dinheiro - 500.f + tp.preco) < 0.5f, "não arrumou o carro da porta"); j.dinheiro = 5000; in.pressE = true; etapa = 7; t = 0; return; }
    if (etapa == 7 && t > 0.2f) { // carro inteiro na porta: abre o balcão, e a primeira peça é cobrada e montada
      confere(j.painel.dono == Comercio::P_OFICINA && j.dinheiro == 5000.f, "o balcão da oficina não abriu"); escolha = Economia::MOTOR + 1; etapa = 11; t = 0; return;
    }
    if (etapa == 11 && t > 0.2f) { // antes da missão da oficina a peça não sai; depois dela, sai
      confere(j.economia.nivel(0, Economia::MOTOR) == 0 && j.dinheiro == 5000.f, "vendeu a peça antes da missão da oficina"); j.comercio.tudoLiberado = true; in.pressE = true; etapa = 12; t = 0; return;
    }
    if (etapa == 12 && t > 0.2f && !balcao) { balcao = true; std::snprintf(foto, sizeof foto, "lugar-oficina-balcao.png"); pronta = true; return; }
    if (etapa == 12 && t > 0.2f) {
      nivel0 = j.economia.nivel(0, Economia::MOTOR); preco0 = j.economia.precoPeca(0, Economia::MOTOR); escolha = Economia::MOTOR + 1; etapa = 8; t = 0; return;
    }
    if (etapa == 8 && t > 0.2f) { confere(j.economia.nivel(0, Economia::MOTOR) == nivel0 + 1 && std::fabs(j.dinheiro - 5000.f + preco0) < 0.5f, "a peça não foi instalada ou o preço saiu errado"); j.dinheiro = 5000; escolha = Economia::PECAS + 1; etapa = 9; t = 0; return; }
    if (etapa == 9 && t > 0.2f) { confere(j.painel.dono == Comercio::P_PINTURA, "a cartela de cores não abriu"); escolha = 2; etapa = 10; t = 0; return; }
    if (etapa == 10 && t > 0.2f) { confere(j.carros[0]->cor.b > 150 && std::fabs(j.dinheiro - 5000.f + j.economia.pintura) < 0.5f && !j.painel.aberto(), "a pintura não mudou ou o preço saiu errado"); concluir(tp, j); }
  }
  int nivel0 = 0; float preco0 = 0; bool balcao = false;
  /** Loja de roupas e barbearia: compra o terceiro item, volta ao original e veste de novo sem pagar. */
  void experimentar(const TipoInterior &tp, Jogo j) {
    const auto confere = [&](bool ok, const char *q) { if (!ok) falhar(q); };
    const int g = tp.id == "barbearia" ? int(Estilo::BARBA) : int(Estilo::CAMISA); const float preco = j.estilo.grupos[std::size_t(g)].itens[2].preco;
    if (t < 0.25f) return;
    t = 0; confere(j.painel.dono == Comercio::P_ITENS, "a lista de itens não ficou aberta");
    if (etapa == 13) { escolha = 3; }
    else if (etapa == 14) { confere(j.estilo.qual(g) == 2 && std::fabs(j.dinheiro - 500.f + preco) < 0.5f, "não vestiu ou cobrou errado"); escolha = 1; }
    else if (etapa == 15) { confere(j.estilo.qual(g) == 0 && std::fabs(j.dinheiro - 500.f + preco) < 0.5f, "não voltou ao original"); escolha = 3; }
    else { confere(j.estilo.qual(g) == 2 && std::fabs(j.dinheiro - 500.f + preco) < 0.5f, "cobrou de novo o que já era dele"); std::snprintf(foto, sizeof foto, "lugar-%s-lista.png", tp.id.c_str()); pronta = true; fechar = true; }
    ++etapa;
  }
  bool fechar = false;
  void concluir(const TipoInterior &, Jogo j) { j.hora = hora0; etapa = FOTO; t = 0; }
  /** Foto com o balão de quem atende já na tela; depois, a volta pela mesma porta. */
  void fotografar(const TipoInterior &tp, const Jogo &j) {
    std::snprintf(foto, sizeof foto, "lugar-%s.png", tp.id.c_str()); pronta = true;
    std::reverse(caminho.begin(), caminho.end()); caminho.push_back({aqui.foraX, aqui.foraZ}); caminho.erase(caminho.begin());
    const bool longe = std::hypot(aqui.atX + std::cos(aqui.atYaw) * 1.5f - aqui.acX, aqui.atZ - std::sin(aqui.atYaw) * 1.5f - aqui.acZ) > Interiores::RAIO_ACAO; // perto da ação o E é o balcão: conversa no próximo lugar
    fase = !conversou && longe && j.caso && Interiores::quemAtende(aqui, j.npcs) >= 0 ? CONVERSAR : SAIR; fofocas0 = j.fofocas; etapa = 0; k = 0; t = 0;
  }
  /** Ao lado do funcionário com nome (longe do ponto da ação, para o E não ser compra): primeiro a fala dele, depois a fofoca. */
  void conversar(FrameInput &in, Player &pl, const Jogo &j) {
    const int q = Interiores::quemAtende(aqui, j.npcs);
    if (q < 0) { fase = SAIR; k = 0; t = 0; pl.teleport(JPH::RVec3(aqui.acX, aqui.chaoY + 0.1f, aqui.acZ)); return; } // foi embora: tenta no próximo lugar
    pl.teleport(JPH::RVec3(aqui.atX + std::cos(aqui.atYaw) * 1.5f, aqui.chaoY + 0.1f, aqui.atZ - std::sin(aqui.atYaw) * 1.5f));
    if (t < 0.4f) return;
    t = 0;
    if (etapa == 1 && (j.fofocas != fofocas0 || std::strstr(j.dialogo, j.npcs.quem(q)) != j.dialogo)) falhar("o funcionário não respondeu à primeira conversa");
    if (etapa == 2) {
      if (j.fofocas != fofocas0 + 1) falhar("o funcionário não contou a fofoca na segunda conversa");
      std::printf("conversa com %s: fala e fofoca\n", j.npcs.quem(q)); conversou = true; fase = SAIR; k = 0; pl.teleport(JPH::RVec3(aqui.acX, aqui.chaoY + 0.1f, aqui.acZ)); return;
    }
    in.pressE = true; ++etapa;
  }

  Fase fase = PROCURAR; std::vector<int> ordem; std::size_t n = 0, k = 0; std::vector<Vector2> caminho; InteriorInfo aqui; std::string so;
  float t = 0, ida = 0, hora0 = 12; double desde = -1; int etapa = 0, dia0 = 0, fofocas0 = 0, erros = 0, antes = 0, certos = 0; bool desceu = false, conversou = false; std::vector<std::uint32_t> vistas; int fechadas = 0, semCaminho = 0;
};
