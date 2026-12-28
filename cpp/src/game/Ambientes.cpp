#include "game/Ambientes.hpp"
#include "game/Parede.hpp"
#include "map/Streamer.hpp"
#include "raymath.h"
#include "render/Multidao.hpp"
#include "world/Obra.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr const char *TEXTO[Ambientes::CASAS] = {"[E] entrar: casa da Dona Alzira", "[E] entrar: casa do Seu Nivaldo", "[E] entrar: apartamento da Bia", "[E] casa à venda", "[E] entrar: casa da família Prado"};
}

void Ambientes::criar(const Shader &mundo) {
  mat = LoadMaterialDefault(); mat.shader = mundo;
  constexpr Color COR[CASAS] = {{122, 70, 44, 255}, {52, 104, 92, 255}, {112, 84, 146, 255}, {70, 122, 74, 255}, {44, 58, 92, 255}};
  for (int i = 0; i < CASAS; ++i) { // batente, folha com almofadas, maçaneta, degrau, marquise e número: encostada na parede, frente para +z
    MeshData m; m.mat = Mat::LISO; m.param = -1; std::vector<float> cv; std::vector<std::uint32_t> ci; const Moldura f{0, 0, 1, 0, 0, 1}; Obra o{m, cv, ci, f, 0}; const Color c = COR[i], b{236, 232, 222, 255};
    for (const float s : {-1.f, 1.f}) o.caixa(s * 0.58f, 0, 0.08f, 0.09f, 0, 2.3f, b); o.caixa(0, 0, 0.66f, 0.09f, 2.2f, 2.36f, b); o.caixa(0, -0.01f, 0.5f, 0.05f, 0, 2.2f, c);
    for (const float s : {-0.23f, 0.23f}) for (const float y : {0.25f, 1.25f}) o.caixa(s, 0.045f, 0.17f, 0.012f, y, y + 0.75f, escurecer(c, 0.78f));
    o.caixa(0.4f, 0.075f, 0.035f, 0.035f, 1.0f, 1.1f, Color{216, 180, 92, 255}); o.caixa(0, 0.3f, 0.8f, 0.36f, -0.3f, 0.06f, Color{170, 166, 158, 255}); o.caixa(0, 0.35f, 0.9f, 0.45f, 2.5f, 2.58f, escurecer(c, 0.9f)); o.caixa(0.86f, 0.0f, 0.12f, 0.03f, 1.5f, 1.72f, Color{34, 52, 104, 255});
    if (i == A_VENDA) { o.caixa(-1.15f, 0.12f, 0.03f, 0.03f, -0.3f, 1.9f, Color{120, 90, 60, 255}); o.caixa(-1.15f, 0.16f, 0.42f, 0.02f, 1.2f, 1.8f, Color{214, 60, 50, 255}); o.caixa(-1.15f, 0.185f, 0.34f, 0.006f, 1.42f, 1.58f, Color{250, 250, 246, 255}); } // placa de venda
    m.indexar(); folha[std::size_t(i)] = m.upload();
  }
  tv.carregar();
}
void Ambientes::descarregar() { for (Mesh &m : folha) if (m.vertexCount) { UnloadMesh(m); m = Mesh{}; } tv.descarregar(); som.fechar(); }

void Ambientes::procurar(float px, float pz, const Streamer &mapa, const RoadGraph &g, const Physics &phys, Portas &portas) {
  bool procurou = false;
  for (int i = 0; i < CASAS; ++i) {
    if (semVenda && i == A_VENDA) { portas.p[std::size_t(1 + i)].ok = false; continue; }
    Casa &c = casas[std::size_t(i)]; const float a = 0.6f + float(i) * 2.f * PI / float(CASAS), r = ajuste.raio + ajuste.passoRaio * float((i * 2) % CASAS), alvoX = ax + std::sin(a) * r, alvoZ = az + std::cos(a) * r;
    if (!c.ok && !procurou && std::hypot(alvoX - px, alvoZ - pz) < 180.f && mapa.ready(alvoX, alvoZ)) {
      procurou = true; // uma por segundo: raios na parede, pela calçada, cada vez mais longe do ponto pedido
      Parede::Lugar q = Parede::tentar(alvoX, alvoZ, c.tentativas++, 0.75f, mapa, g, phys); for (const Casa &o : casas) q.ok = q.ok && (!o.ok || std::hypot(o.x - q.x, o.z - q.z) > 18.f);
      if (float cx, cz, r; !q.ok && c.tentativas > 24 && g.naCalcada(alvoX, alvoZ, 70.f, cx, cz, r)) q = {cx, mapa.height(cx, cz), cz, r, 0, true}; // bairro sem parede de frente para a rua: a porta fica na calçada
      if (q.ok) c = {q.x, q.y, q.z, q.yaw, true, c.tentativas};
    }
    Portas::Porta &p = portas.p[std::size_t(1 + i)]; p.ok = c.ok; if (c.ok) p = {Planta::Tipo(Planta::CASA1 + i), c.x + std::sin(c.yaw) * 0.55f, c.y, c.z + std::cos(c.yaw) * 0.55f, c.yaw, i == A_VENDA && comprada ? "[E] entrar na minha casa" : TEXTO[i], i, true};
  }
}

void Ambientes::desenharPortas(const Camera3D &cam) const {
  const Vector3 fr = Vector3Subtract(cam.target, cam.position);
  for (int i = 0; i < CASAS; ++i) if (const Casa &c = casas[std::size_t(i)]; c.ok) {
    const float dx = c.x - cam.position.x, dz = c.z - cam.position.z; if (dx * dx + dz * dz > 80.f * 80.f || dx * fr.x + dz * fr.z < -2.f) continue;
    DrawMesh(folha[std::size_t(i)], mat, MatrixMultiply(MatrixRotateY(c.yaw), MatrixTranslate(c.x + std::sin(c.yaw) * 0.08f, c.y, c.z + std::cos(c.yaw) * 0.08f)));
  }
}

bool Ambientes::porta(const Portas::Porta &p, Vivo &v) {
  if (p.tipo != Planta::CASA1 + A_VENDA || comprada) return false;
  char t[200], b[72]; std::snprintf(t, sizeof t, "Sala, cozinha, quarto e banheiro. Sua, você dorme, salva o jogo e come de graça.\nVocê tem R$ %.0f.", double(v.dinheiro)); v.painel.abrir(P_CASA, "Casa à venda", t);
  std::snprintf(b, sizeof b, "Comprar · R$ %.0f", double(ajuste.preco)); v.painel.botao(1, b, v.dinheiro >= ajuste.preco); v.painel.botao(2, "Visitar por dentro"); return true;
}

void Ambientes::entrou(Vivo &v) { sentou = false; if (comprada && v.salas.tipo() == Planta::CASA1 + A_VENDA) v.salas.renomear("Minha casa"); }
bool Ambientes::camera(Camera3D &cam, const Salas &s) const {
  if (!sentou || !tv.ligada || s.de().telas.empty()) return false;
  const Planta::Tela &q = s.de().telas[0]; const float d = 1.55f; cam.position = {q.x + std::sin(q.yaw) * d, q.y + 0.06f, q.z + std::cos(q.yaw) * d}; cam.target = {q.x, q.y - 0.17f, q.z}; cam.fovy = 46.f; return true;
}
void Ambientes::saiu(Vivo &v) { if (v.salas.susto >= 3) denuncia = true; levantar(v); tv.ligada = false; som.fechar(); noAr = -1; }

void Ambientes::levantar(Vivo &v) { if (sentou) { sentou = false; v.player.clipeForcado = -1; v.player.recuo = 0; } }

const char *Ambientes::dica(const Salas &s, float px, float pz) const {
  if (sentou) return s.de().telas.empty() || s.tipo() > Planta::CASA5 ? "ande para levantar" : tv.ligada ? (std::snprintf(texto, sizeof texto, "[E] %s · ande para levantar", tv.canal + 1 < Tv::CANAIS ? "próximo canal" : "desligar a TV"), texto) : "[E] ligar a TV · ande para levantar";
  const char *t = nullptr; const int a = s.acao(px, pz, &t);
  if (a == AcaoSala::TV) { if (!tv.ligada) return "[E] ligar a TV"; std::snprintf(texto, sizeof texto, "[E] canal %d, %s · %s", tv.canal + 1, Tv::nome(tv.canal), tv.canal + 1 < Tv::CANAIS ? "próximo" : "desligar"); return texto; }
  return t;
}

void Ambientes::acao(int a, Vivo &v) {
  if (sentou) { if (v.salas.de().telas.empty() || v.salas.tipo() > Planta::CASA5) return; a = AcaoSala::TV; }
  const bool casa = v.salas.tipo() >= Planta::CASA1 && v.salas.tipo() <= Planta::CASA5, minha = casa && comprada && v.salas.tipo() == Planta::CASA1 + A_VENDA;
  switch (a) {
  case AcaoSala::TV: // um botão só: liga, passa os quatro canais e desliga
    if (!tv.ligada) { tv.ligada = true; tv.canal = 0; tv.recomecar(); } else if (++tv.canal >= Tv::CANAIS) { tv.canal = 0; tv.ligada = false; }
    break;
  case AcaoSala::GELADEIRA:
    if (v.vida >= 99.5f) v.avisar("Você está sem fome", 3.f);
    else if (v.relogio() - comeu < ajuste.horasGeladeira) v.avisar("Você acabou de comer. Espere um pouco.", 3.f);
    else { comeu = v.relogio(); v.vida = std::min(100.f, v.vida + ajuste.vidaGeladeira); v.avisar("Pão com queijo e suco de uva: vida recuperada", 4.f); }
    break;
  case AcaoSala::CAMA:
    if (casa && !minha) { v.avisar(v.salas.tipo() == Planta::CASA1 + A_VENDA ? "Compre a casa para dormir aqui" : "Essa cama não é sua!", 3.f); break; }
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
    if (op == 1 && v.dinheiro >= ajuste.preco) { v.dinheiro -= ajuste.preco; comprada = true; v.salvar = true; v.avisar("A casa é sua! Aqui você dorme, salva e come de graça.", 6.f); v.noticias.anotar(Noticiario::CASA); }
    entrarEm = 1 + A_VENDA;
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
