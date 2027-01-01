#include "core/Dinheiro.hpp"
#include "game/Ambientes.hpp"
#include "game/Parede.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include "render/Multidao.hpp"
#include "world/Obra.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr const char *TEXTO[Ambientes::TODAS] = {"[E] abrir a porta: casa da Dona Alzira", "[E] abrir a porta: casa do Seu Nivaldo", "[E] abrir a porta: apartamento da Bia", "[E] casa à venda", "[E] abrir a porta: casa da família Prado", "[E] apartamento à venda", "[E] ver o anúncio da casa"};
}

void Ambientes::criar(const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo;
  constexpr Color COR[TODAS] = {{122, 70, 44, 255}, {52, 104, 92, 255}, {112, 84, 146, 255}, {70, 122, 74, 255}, {44, 58, 92, 255}, {96, 38, 62, 255}, {128, 78, 40, 255}};
  for (int i = 0; i < TODAS; ++i) { // batente, folha com almofadas, maçaneta, degrau, marquise e número: encostada na parede, frente para +z
    MeshData m; m.mat = Mat::LISO; m.param = -1; std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1}; Obra o{m, cv, ci, f, 0}; const Color c = COR[i], b{236, 232, 222, 255};
    for (const float s : {-1.f, 1.f}) o.caixa(s * 0.58f, 0, 0.08f, 0.09f, 0, 2.3f, b); o.caixa(0, 0, 0.66f, 0.09f, 2.2f, 2.36f, b);
    o.caixa(0, 0.3f, 0.8f, 0.36f, -0.3f, 0.06f, Color{170, 166, 158, 255}); o.caixa(0, 0.35f, 0.9f, 0.45f, 2.5f, 2.58f, escurecer(c, 0.9f)); o.caixa(0.86f, 0.0f, 0.12f, 0.03f, 1.5f, 1.72f, Color{34, 52, 104, 255});
    if (i == A_VENDA || i == CENTRO || i == IMOVEL) { o.caixa(-1.15f, 0.12f, 0.03f, 0.03f, -0.3f, 1.9f, Color{120, 90, 60, 255}); o.caixa(-1.15f, 0.16f, 0.42f, 0.02f, 1.2f, 1.8f, Color{214, 60, 50, 255}); o.caixa(-1.15f, 0.185f, 0.34f, 0.006f, 1.42f, 1.58f, Color{250, 250, 246, 255}); } // placa de venda
    m.indexar(); batente[std::size_t(i)] = m.upload();
    MeshData w; w.mat = Mat::LISO; w.param = -1; Obra l{w, cv, ci, f, 0}; l.caixa(0.5f, -0.01f, 0.5f, 0.04f, 0.06f, 2.2f, c); // folha: a dobradiça é a origem
    for (const float z : {-1.f, 1.f}) { for (const float s : {0.27f, 0.73f}) for (const float y : {0.25f, 1.25f}) l.caixa(s, -0.01f + z * 0.045f, 0.17f, 0.012f, y, y + 0.75f, escurecer(c, 0.78f)); l.caixa(0.9f, -0.01f + z * 0.07f, 0.035f, 0.035f, 1.0f, 1.1f, Color{216, 180, 92, 255}); }
    w.indexar(); folha[std::size_t(i)] = w.upload();
  }
  tv.carregar();
}
void Ambientes::descarregar() { for (auto *v : {&batente, &folha}) for (Mesh &m : *v) if (m.vertexCount) { UnloadMesh(m); m = Mesh{}; } tv.descarregar(); som.fechar(); }

void Ambientes::procurar(float px, float pz, const Streamer &mapa, const RoadGraph &g, const Physics &phys, Portas &portas) {
  bool procurou = false;
  for (int i = 0; i < TODAS; ++i) {
    if (i == IMOVEL) { // o lugar vem do endereço do anúncio
      const Imoveis::Imovel *q = imoveis && !semVenda ? imoveis->atual() : nullptr; Casa &c = casas[IMOVEL]; Portas::Porta &p = portas.p[std::size_t(vaga(i))]; c.ok = p.ok = q != nullptr; if (!q) continue;
      c = {q->l.x, q->l.y, q->l.z, q->l.yaw, true, 0}; p = {tipo(i), c.x + std::sin(c.yaw) * 0.55f, c.y, c.z + std::cos(c.yaw) * 0.55f, c.yaw, minha(tipo(i)) ? "[E] minha casa: entrar ou garagem" : TEXTO[i], i, true, p.livre}; continue;
    }
    if ((semVenda && i == A_VENDA) || (i == CENTRO && (semVenda || !centro.tem))) { portas.p[std::size_t(vaga(i))].ok = false; continue; }
    Casa &c = casas[std::size_t(i)]; const float a = 0.6f + float(i) * 2.f * PI / float(CASAS), r = ajuste.raio + ajuste.passoRaio * float((i * 2) % CASAS), alvoX = i == CENTRO ? centro.x : ax + std::sin(a) * r, alvoZ = i == CENTRO ? centro.z : az + std::cos(a) * r;
    if (!c.ok && !procurou && std::hypot(alvoX - px, alvoZ - pz) < 180.f && mapa.ready(alvoX, alvoZ)) {
      procurou = true; // uma por segundo: raios na parede, pela calçada, cada vez mais longe do ponto pedido
      Parede::Lugar q = Parede::tentar(alvoX, alvoZ, c.tentativas++, 0.75f, mapa, g, phys); for (const Casa &o : casas) q.ok = q.ok && (!o.ok || &o == &casas[IMOVEL] || std::hypot(o.x - q.x, o.z - q.z) > 18.f);
      if (float cx, cz, r; !q.ok && c.tentativas > 24 && g.naCalcada(alvoX, alvoZ, 70.f, cx, cz, r)) q = {cx, mapa.height(cx, cz), cz, r, 0, true}; // bairro sem parede de frente para a rua: a porta fica na calçada
      if (q.ok) c = {q.x, q.y, q.z, q.yaw, true, c.tentativas};
    }
    Portas::Porta &p = portas.p[std::size_t(vaga(i))]; p.ok = c.ok; if (c.ok) p = {tipo(i), c.x + std::sin(c.yaw) * 0.55f, c.y, c.z + std::cos(c.yaw) * 0.55f, c.yaw, minha(tipo(i)) ? "[E] minha casa: entrar ou garagem" : TEXTO[i], i, true, p.livre};
  }
}

void Ambientes::desenharFolha(int i, float aberta) const {
  const Casa &c = casas[std::size_t(i)];
  DrawMesh(folha[std::size_t(i)], mat, MatrixMultiply(MatrixMultiply(MatrixRotateY(aberta * 1.6f), MatrixTranslate(-0.5f, 0, 0.08f)), MatrixMultiply(MatrixRotateY(c.yaw), MatrixTranslate(c.x, c.y, c.z))));
}

void Ambientes::desenharPortas(const Camera3D &cam, int semFolha) const {
  const Vector3 fr = Vector3Subtract(cam.target, cam.position);
  for (int i = 0; i < TODAS; ++i) if (const Casa &c = casas[std::size_t(i)]; c.ok) {
    const float dx = c.x - cam.position.x, dz = c.z - cam.position.z; if (dx * dx + dz * dz > 80.f * 80.f || dx * fr.x + dz * fr.z < -2.f) continue;
    if (vaga(i) != semFolha) desenharFolha(i, 0);
    DrawMesh(batente[std::size_t(i)], mat, MatrixMultiply(MatrixRotateY(c.yaw), MatrixTranslate(c.x + std::sin(c.yaw) * 0.08f, c.y, c.z + std::cos(c.yaw) * 0.08f)));
  }
}

bool Ambientes::porta(const Portas::Porta &p, Vivo &v) {
  if (p.tipo == tipo(IMOVEL) && imoveis && imoveis->atual()) {
    vendo = IMOVEL; if (!minha(p.tipo)) { painelImovel(v); return true; }
    const Imoveis::Imovel &q = *imoveis->atual(); char t[200], b[72], n[32]; if (q.comprado) std::snprintf(t, sizeof t, "%s, %s. Casa própria.", q.rua.c_str(), q.bairro.c_str()); else std::snprintf(t, sizeof t, "%s, %s. Aluguel pago por mais %d dia%s.", q.rua.c_str(), q.bairro.c_str(), q.ate - imoveis->hoje, q.ate - imoveis->hoje == 1 ? "" : "s");
    v.painel.abrir(P_ENTRADA, "Minha casa", t); v.painel.botao(1, "Entrar"); v.painel.botao(2, "Garagem");
    if (!q.comprado && q.aluguel > 0) { std::snprintf(b, sizeof b, "Pagar mais %d dias · %s", imoveis->diasAluguel, Imoveis::reais(q.aluguel, n, sizeof n)); v.painel.botao(3, b, v.dinheiro >= q.aluguel); }
    if (!q.comprado && q.venda > 0) { std::snprintf(b, sizeof b, "Comprar · %s", Imoveis::reais(q.venda, n, sizeof n)); v.painel.botao(4, b, v.dinheiro >= q.venda); }
    return true;
  }
  if (p.tipo != tipo(A_VENDA) && p.tipo != tipo(CENTRO)) return false;
  vendo = p.tipo == tipo(CENTRO) ? CENTRO : A_VENDA; const bool noCentro = vendo == CENTRO;
  if (minha(p.tipo)) { v.painel.abrir(P_ENTRADA, noCentro ? "Meu apartamento" : "Minha casa", "Entre para dormir, comer e trocar de roupa, ou peça um veículo da garagem."); v.painel.botao(1, "Entrar"); v.painel.botao(2, "Garagem"); return true; }
  const float preco = noCentro ? ajuste.precoCentro : ajuste.preco; const bool livre = !noCentro || centro.livre;
  char t[260], b[72]; std::snprintf(t, sizeof t, "Sala, cozinha, quarto, banheiro e garagem. Sua, você dorme, salva o jogo e come de graça.\nVocê tem %s.%s%s", Hud::reais(v.dinheiro), livre ? "" : " À venda depois da missão ", livre ? "" : centro.falta); v.painel.abrir(P_CASA, noCentro ? "Apartamento no Centro" : "Casa à venda", t);
  std::snprintf(b, sizeof b, "Comprar · %s", Hud::reais(preco)); v.painel.botao(1, b, livre && v.dinheiro >= preco); v.painel.botao(2, "Visitar por dentro"); return true;
}

/** Anúncio da casa: endereço, tamanho e o preço pedido na data da consulta. */
void Ambientes::painelImovel(Vivo &v) const {
  const Imoveis::Imovel &q = *imoveis->atual(); char t[300], b[72], n[32], tem[32];
  std::snprintf(t, sizeof t, "%s, %s.\n%d m², %d quarto%s. Preço pedido em %s.\nVocê tem %s.", q.rua.c_str(), q.bairro.c_str(), q.m2, q.quartos, q.quartos == 1 ? "" : "s", imoveis->data.c_str(), Imoveis::reais(v.dinheiro, tem, sizeof tem));
  v.painel.abrir(P_IMOVEL, q.venda > 0 && q.aluguel > 0 ? "Casa à venda ou para alugar" : q.venda > 0 ? "Casa à venda" : "Casa para alugar", t);
  if (q.aluguel > 0) { std::snprintf(b, sizeof b, "Alugar por %d dias · %s", imoveis->diasAluguel, Imoveis::reais(q.aluguel, n, sizeof n)); v.painel.botao(1, b, v.dinheiro >= q.aluguel); }
  if (q.venda > 0) { std::snprintf(b, sizeof b, "Comprar · %s", Imoveis::reais(q.venda, n, sizeof n)); v.painel.botao(2, b, v.dinheiro >= q.venda); }
  v.painel.botao(3, "Visitar por dentro");
}

void Ambientes::entrou(Vivo &v) { sentou = false; if (v.salas.tipo() == tipo(IMOVEL) && imoveis && imoveis->atual()) { v.salas.renomear(minha(tipo(IMOVEL)) ? "Minha casa" : imoveis->atual()->rua.c_str()); return; } if (minha(v.salas.tipo())) v.salas.renomear(v.salas.tipo() == tipo(CENTRO) ? "Meu apartamento" : "Minha casa"); }
bool Ambientes::camera(Camera3D &cam, const Salas &s) const {
  if (!sentou || !tv.ligada || s.de().telas.empty()) return false;
  const Planta::Tela &q = s.de().telas[0]; const float d = 1.55f; cam.position = {q.x + std::sin(q.yaw) * d, q.y + 0.06f, q.z + std::cos(q.yaw) * d}; cam.target = {q.x, q.y - 0.17f, q.z}; cam.fovy = 46.f; return true;
}
void Ambientes::saiu(Vivo &v) { if (v.salas.susto >= 3) denuncia = true; levantar(v); tv.ligada = false; som.fechar(); noAr = -1; }

void Ambientes::levantar(Vivo &v) { if (sentou) { sentou = false; v.player.clipeForcado = -1; v.player.recuo = 0; } }

const char *Ambientes::dica(const Salas &s, float px, float pz) const {
  if (sentou) return s.de().telas.empty() || !Planta::ehCasa(s.tipo()) ? "ande para levantar" : tv.ligada ? (std::snprintf(texto, sizeof texto, "[E] %s · ande para levantar", tv.canal + 1 < Tv::CANAIS ? "próximo canal" : "desligar a TV"), texto) : "[E] ligar a TV · ande para levantar";
  const char *t = nullptr; const int a = s.acao(px, pz, &t);
  if (a == AcaoSala::TV) { if (!tv.ligada) return "[E] ligar a TV"; std::snprintf(texto, sizeof texto, "[E] canal %d, %s · %s", tv.canal + 1, Tv::nome(tv.canal), tv.canal + 1 < Tv::CANAIS ? "próximo" : "desligar"); return texto; }
  return t;
}

void Ambientes::acao(int a, Vivo &v) {
  if (sentou) { if (v.salas.de().telas.empty() || !Planta::ehCasa(v.salas.tipo())) return; a = AcaoSala::TV; }
  const bool casa = Planta::ehCasa(v.salas.tipo()), daqui = minha(v.salas.tipo());
  switch (a) {
  case AcaoSala::TV: // um botão só: liga, passa os quatro canais e desliga
    if (!tv.ligada) { tv.ligada = true; tv.canal = 0; tv.recomecar(); } else if (++tv.canal >= Tv::CANAIS) { tv.canal = 0; tv.ligada = false; }
    break;
  case AcaoSala::GELADEIRA:
    if (v.vida >= 99.5f && v.fome.nivel > 80.f) v.avisar("Você está sem fome", 3.f);
    else if (v.relogio() - comeu < ajuste.horasGeladeira) v.avisar("Você acabou de comer. Espere um pouco.", 3.f);
    else { comeu = v.relogio(); v.comer(60.f, ajuste.vidaGeladeira); v.avisar("Pão com queijo e suco de uva: a fome passou", 4.f); }
    break;
  case AcaoSala::CAMA:
    if (casa && !daqui) { v.avisar(!comMorador(v.salas.tipo()) ? "Compre a casa para dormir aqui" : "Essa cama não é sua!", 3.f); break; }
    v.painel.abrir(P_CAMA, "Sua cama", "Dormir recupera toda a vida e salva o jogo. O dia passa de verdade."); v.painel.botao(1, "Dormir até as 7h"); v.painel.botao(2, "Cochilar 3 horas"); v.painel.botao(3, "Só salvar o jogo"); v.painel.botao(4, "Guarda-roupa"); break;
  case AcaoSala::SENTAR: {
    const Vector3 p = v.player.position(); const Planta::Posto *g = v.salas.lugarPerto(Papel::ASSENTO, p.x, p.z); if (!g) break;
    sentou = true; v.player.teleport(JPH::RVec3(g->x + std::sin(g->yaw) * 0.72f, v.salas.de().entrada.y, g->z + std::cos(g->yaw) * 0.72f)); v.player.heading = g->yaw; v.player.speed = 0; v.player.clipeForcado = Multidao::SENTAR; v.player.faseForcada = 0.5f; v.player.recuo = 0.72f; v.camYaw = g->yaw + PI;
    break; }
  default: break;
  }
}

void Ambientes::escolha(int op, Vivo &v, int &entrarEm) {
  const int d = v.painel.dono; v.painel.fechar();
  if (d == P_CASA) {
    const bool noCentro = vendo == CENTRO; const float preco = noCentro ? ajuste.precoCentro : ajuste.preco;
    if (op == 1 && (v.dinheiro < preco || (noCentro && !centro.livre))) return; // o botão já fica apagado; a regra vale de qualquer jeito
    if (op == 1) { v.dinheiro -= preco; (noCentro ? centro.comprado : comprada) = true; v.salvar = true; v.avisar("A casa é sua! Aqui você dorme, salva e come de graça.", 6.f); v.noticias.anotar(Noticiario::CASA); }
    entrarEm = vaga(vendo);
  } else if (d == P_IMOVEL || (d == P_ENTRADA && op >= 3)) { // casa anunciada: alugar, comprar, visitar
    const Imoveis::Imovel *q = imoveis ? imoveis->atual() : nullptr; if (!q) return;
    const bool aluga = d == P_IMOVEL ? op == 1 : op == 3, compra = d == P_IMOVEL ? op == 2 : op == 4; const float preco = aluga ? q->aluguel : compra ? q->venda : 0; if ((aluga || compra) && (preco <= 0 || v.dinheiro < preco)) return;
    if (aluga) { imoveis->alugar(); char t[96]; std::snprintf(t, sizeof t, "Casa alugada até o dia %d. A chave é sua!", q->ate); v.avisar(t, 6.f); } else if (compra) { imoveis->comprar(); v.avisar("A casa é sua! Aqui você dorme, salva e come de graça.", 6.f); v.noticias.anotar(Noticiario::CASA); }
    if (aluga || compra) { v.dinheiro -= preco; v.salvar = true; } if (d == P_IMOVEL) entrarEm = vaga(IMOVEL);
  } else if (d == P_ENTRADA) {
    if (op == 1) { entrarEm = vaga(vendo); return; }
    v.painel.abrir(P_GARAGEM, "Garagem", "Qual você quer na porta? Ele chega desamassado."); for (std::size_t i = 0; i < veiculo.size(); ++i) if (veiculo[i]) v.painel.botao(int(i) + 1, veiculo[i]);
  } else if (d == P_GARAGEM) {
    v.pedeCarro = op - 1;
  } else if (d == P_CAMA) {
    if (op == 4) v.guardaRoupa = true;
    else if (op == 3) { v.salvar = true; v.avisar("Jogo salvo", 3.f); }
    else { horasSono = op == 2 ? 3.f : 0.f; v.trans.iniciar(Transicao::SONO, op == 2 ? "Cochilando…" : "Boa noite", 0.9f, 1.6f); }
  }
}

/** Imagem e som da TV: notícia lida na hora em que aparece, trilha no desenho e no jogo, previsão falada no tempo. */
void Ambientes::telas(float dt, const Hud::Fontes &f, const Vivo &v) {
  tv.quadro(dt, f, v.noticias, v.dia, v.hora, chuva, nullptr);
  const int quer = !tv.ligada ? -1 : tv.canal == 0 ? 100 + tv.manchete() : tv.canal;
  if (quer != noAr) {
    noAr = quer; const Noticiario::Item *q = quer >= 100 ? v.noticias.da(quer - 100) : quer == 3 && chuva ? &v.noticias.previsao(chuva(nullptr, v.relogio() + 4.f) > 0.1f) : nullptr;
    if (quer < 0) som.fechar(); else som.abrir(pastaSom.c_str(), q ? q->som.c_str() : quer == 1 ? "sertanejo2.ogg" : "noticias.ogg", 0, q == nullptr);
  }
  som.update(dt, tv.canal == 1 || tv.canal == 2 ? 0.22f : 0.55f, 0.12f);
}

void Ambientes::acordar(Vivo &v) {
  if (horasSono > 0) { v.hora += horasSono; if (v.hora >= 24.f) { v.hora -= 24.f; ++v.dia; } } else { if (v.hora >= 7.f) ++v.dia; v.hora = 7.f; }
  v.vida = 100.f; v.salvar = true; v.avisar("Jogo salvo · vida cheia", 5.f);
}

void Ambientes::update(float dt, FrameInput &in, Vivo &v) {
  (void)dt;
  if (!v.salas.ativa()) { if (sentou) levantar(v); return; }
  if (sentou) { if (std::fabs(in.fwd) + std::fabs(in.side) > 0.3f) levantar(v); in.fwd = in.side = 0; in.pular = false; }
}
