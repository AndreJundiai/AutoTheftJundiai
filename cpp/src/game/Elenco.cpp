#include "game/Elenco.hpp"
#include "core/CameraRig.hpp"
#include "render/MeshData.hpp"
#include "render/Multidao.hpp"
#include "raymath.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float OLHOS = 1.58f; // altura da cabeça dos personagens
float difAng(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
void caixa(MeshData &m, Vector3 c, Vector3 h, Color col) {
  const Vector3 p[8] = {{c.x - h.x, c.y - h.y, c.z - h.z}, {c.x + h.x, c.y - h.y, c.z - h.z}, {c.x + h.x, c.y + h.y, c.z - h.z}, {c.x - h.x, c.y + h.y, c.z - h.z},
                        {c.x - h.x, c.y - h.y, c.z + h.z}, {c.x + h.x, c.y - h.y, c.z + h.z}, {c.x + h.x, c.y + h.y, c.z + h.z}, {c.x - h.x, c.y + h.y, c.z + h.z}};
  constexpr int F[6][4] = {{4, 5, 6, 7}, {1, 0, 3, 2}, {5, 1, 2, 6}, {0, 4, 7, 3}, {7, 6, 2, 3}, {0, 1, 5, 4}};
  for (const auto &f : F) m.quadOut(p[f[0]], p[f[1]], p[f[2]], p[f[3]], col, c);
}
/** Há prédio do mapa em cima da calçada? Então a pessoa fica na frente da parede. `rumo`: para onde está a rua. */
void foraDaParede(const Physics &phys, float &x, float chao, float &z, float rumo) {
  constexpr float VEM = 4.5f, FOLGA = 0.6f; // m: de onde sai o raio (na rua) e quanto sobra até a parede
  if (CameraRig::livre(phys, {x, chao + 60.f, z}, {x, chao + 2.2f, z}) >= 1.f) return; // céu aberto
  const float s = std::sin(rumo), c = std::cos(rumo), h = chao + 1.2f;
  const float f = CameraRig::livre(phys, {x + s * VEM, h, z + c * VEM}, {x, h, z});
  if (f >= 1.f) return; // só uma marquise por cima
  const float d = std::min(VEM, VEM * (1.f - f) + FOLGA);
  x += s * d; z += c * d;
}
/** Objetos com a base em y = 0 e a alça no alto (pendurados na mão pelo topo). */
Mesh malhaObjeto(Missions::Objeto o) {
  MeshData m;
  switch (o) {
  case Missions::MALETA:
    caixa(m, {0, 0.17f, 0}, {0.07f, 0.17f, 0.24f}, Color{44, 34, 28, 255});
    caixa(m, {0, 0.19f, 0}, {0.075f, 0.012f, 0.245f}, Color{150, 128, 70, 255});
    for (float s : {-0.12f, 0.12f}) caixa(m, {0.076f, 0.22f, s}, {0.006f, 0.025f, 0.02f}, Color{216, 186, 90, 255});
    for (float s : {-0.07f, 0.07f}) caixa(m, {0, 0.37f, s}, {0.012f, 0.035f, 0.012f}, Color{30, 24, 20, 255});
    caixa(m, {0, 0.41f, 0}, {0.014f, 0.012f, 0.085f}, Color{30, 24, 20, 255});
    break;
  case Missions::SACOLA:
    caixa(m, {0, 0.17f, 0}, {0.09f, 0.17f, 0.14f}, Color{236, 232, 220, 255});
    caixa(m, {0, 0.17f, 0}, {0.092f, 0.05f, 0.142f}, Color{40, 110, 60, 255});
    caixa(m, {0.02f, 0.40f, -0.05f}, {0.03f, 0.10f, 0.03f}, Color{206, 156, 88, 255}); // o pão
    caixa(m, {-0.02f, 0.38f, 0.05f}, {0.03f, 0.08f, 0.03f}, Color{214, 168, 100, 255});
    break;
  case Missions::CAIXA_UVA: {
    const Color mad{178, 132, 82, 255}, esc{146, 102, 60, 255};
    caixa(m, {0, 0.02f, 0}, {0.20f, 0.02f, 0.29f}, esc);
    for (float s : {-1.f, 1.f}) for (float h : {0.07f, 0.17f}) { caixa(m, {s * 0.20f, h, 0}, {0.012f, 0.04f, 0.30f}, mad); caixa(m, {0, h, s * 0.29f}, {0.20f, 0.04f, 0.012f}, mad); }
    for (int i = 0; i < 5; ++i) for (int k = 0; k < 7; ++k) { // cachos
      const float cx = -0.155f + 0.0775f * float(i), cz = -0.245f + 0.082f * float(k), cy = 0.19f + 0.025f * float((i * 3 + k * 5) % 3);
      caixa(m, {cx, cy, cz}, {0.036f, 0.045f, 0.038f}, (i + k) % 3 ? Color{92, 44, 118, 255} : Color{122, 62, 146, 255});
    }
    caixa(m, {0.05f, 0.27f, 0.08f}, {0.07f, 0.006f, 0.06f}, Color{74, 128, 52, 255}); // folha de parreira
    break;
  }
  case Missions::ENVELOPE:
    caixa(m, {0, 0.13f, 0}, {0.012f, 0.13f, 0.18f}, Color{206, 170, 112, 255});
    caixa(m, {0.013f, 0.15f, 0}, {0.002f, 0.02f, 0.03f}, Color{170, 34, 30, 255});
    break;
  case Missions::MARMITA: // três marmitas empilhadas numa cinta
    for (int i = 0; i < 3; ++i) { const float h = 0.04f + 0.085f * float(i); caixa(m, {0, h, 0}, {0.085f, 0.036f, 0.12f}, Color{190, 194, 200, 255}); caixa(m, {0, h + 0.038f, 0}, {0.09f, 0.006f, 0.125f}, Color{226, 228, 232, 255}); }
    for (float s : {-0.05f, 0.05f}) caixa(m, {0, 0.15f, s}, {0.092f, 0.15f, 0.008f}, Color{176, 60, 40, 255});
    caixa(m, {0, 0.33f, 0}, {0.012f, 0.03f, 0.07f}, Color{176, 60, 40, 255});
    break;
  case Missions::NOTA: // folha dobrada, com linhas escritas e carimbo
    caixa(m, {0, 0.12f, 0}, {0.004f, 0.12f, 0.085f}, Color{246, 242, 226, 255});
    for (int i = 0; i < 6; ++i) caixa(m, {0.005f, 0.205f - 0.022f * float(i), i % 2 ? 0.01f : 0.f}, {0.001f, 0.003f, i % 2 ? 0.05f : 0.065f}, Color{70, 74, 92, 255});
    caixa(m, {0.005f, 0.045f, -0.035f}, {0.001f, 0.018f, 0.028f}, Color{52, 92, 168, 255});
    break;
  case Missions::AGUA: // fardo: seis garrafas cintadas
    for (int i = 0; i < 2; ++i) for (int k = 0; k < 3; ++k) { const float x = -0.045f + 0.09f * float(i), z = -0.09f + 0.09f * float(k); caixa(m, {x, 0.12f, z}, {0.036f, 0.12f, 0.036f}, Color{150, 202, 232, 255}); caixa(m, {x, 0.27f, z}, {0.016f, 0.02f, 0.016f}, Color{36, 92, 176, 255}); }
    caixa(m, {0, 0.13f, 0}, {0.084f, 0.035f, 0.129f}, Color{240, 244, 248, 255}); caixa(m, {0, 0.33f, 0}, {0.01f, 0.03f, 0.05f}, Color{240, 244, 248, 255});
    break;
  case Missions::AMOSTRA: // frasco com tampa e etiqueta
    caixa(m, {0, 0.10f, 0}, {0.04f, 0.10f, 0.04f}, Color{132, 186, 196, 255}); caixa(m, {0, 0.22f, 0}, {0.03f, 0.025f, 0.03f}, Color{206, 60, 44, 255}); caixa(m, {0, 0.10f, 0}, {0.042f, 0.035f, 0.042f}, Color{246, 244, 236, 255});
    break;
  case Missions::VITRAL: { // painel de vidro colorido na moldura
    const Color c[5] = {{196, 48, 44, 255}, {236, 176, 44, 255}, {44, 116, 188, 255}, {64, 148, 84, 255}, {150, 70, 160, 255}};
    for (int i = 0; i < 3; ++i) for (int k = 0; k < 4; ++k) caixa(m, {0, 0.13f + 0.125f * float(k), -0.12f + 0.12f * float(i)}, {0.006f, 0.056f, 0.054f}, c[(i * 2 + k * 3) % 5]);
    for (float s : {-0.19f, 0.19f}) caixa(m, {0, 0.32f, s}, {0.014f, 0.27f, 0.012f}, Color{92, 66, 42, 255});
    for (float h : {0.055f, 0.585f}) caixa(m, {0, h, 0}, {0.014f, 0.014f, 0.20f}, Color{92, 66, 42, 255});
    break;
  }
  case Missions::MAPA: // rolo de papel com fita
    caixa(m, {0, 0.22f, 0}, {0.035f, 0.22f, 0.035f}, Color{238, 230, 206, 255}); caixa(m, {0, 0.24f, 0}, {0.038f, 0.02f, 0.038f}, Color{178, 44, 40, 255});
    break;
  default: caixa(m, {0, 0.05f, 0}, {0.05f, 0.05f, 0.05f}, WHITE); break;
  }
  return m.upload();
}
/** Anel dos pontos do céu (etapa `voo`), em pé, de raio 1: o desenho dá o tamanho. */
Mesh malhaAnel() {
  constexpr int N = 40; constexpr float G = 0.045f; MeshData m;
  const auto p = [](int k, float r, float z) { const float a = 2.f * PI * float(k) / float(N); return Vector3{std::cos(a) * r, std::sin(a) * r, z}; };
  for (int k = 0; k < N; ++k) {
    const Color c = k / 4 % 2 ? Color{255, 206, 40, 255} : Color{250, 250, 246, 255}; const Vector3 meio = p(k, 1.f, 0);
    const Vector3 a[4] = {p(k, 1 - G, -G), p(k, 1 + G, -G), p(k, 1 + G, G), p(k, 1 - G, G)}, b[4] = {p(k + 1, 1 - G, -G), p(k + 1, 1 + G, -G), p(k + 1, 1 + G, G), p(k + 1, 1 - G, G)};
    for (int i = 0; i < 4; ++i) m.quadOut(a[i], a[(i + 1) % 4], b[(i + 1) % 4], b[i], c, meio);
  }
  return m.upload();
}
}

void Elenco::init() { for (int o = 0; o < Missions::N_OBJETOS; ++o) objetos[o] = malhaObjeto(Missions::Objeto(o)); anel = malhaAnel(); }
void Elenco::unload() { for (Mesh &m : objetos) UnloadMesh(m); UnloadMesh(anel); }

void Elenco::ligar(const Missions &m, Multidao *mult) {
  md = mult;
  modelo.fill(0);
  const auto &ps = m.personagens();
  for (std::size_t i = 0; i < ps.size() && i < modelo.size(); ++i) {
    const int k = md ? md->indice(ps[i].modelo.c_str()) : -1;
    if (md && k < 0) TraceLog(LOG_WARNING, "ATJ: personagem %s sem o modelo '%s'", ps[i].id.c_str(), ps[i].modelo.c_str());
    modelo[i] = k < 0 ? int(i) : k;
  }
}

int Elenco::vaga(Vector3 j) const {
  int b = 0; float bd = -1;
  for (int i = 0; i < N; ++i) {
    const std::size_t k = std::size_t(i);
    if (!act[k]) return i;
    const float d = std::hypot(x[k] - j.x, z[k] - j.z);
    if (d > bd) { bd = d; b = i; } // tudo ocupado: reaproveita o mais longe
  }
  return b;
}

void Elenco::virar(std::size_t k, float r, float dt) { yaw[k] += difAng(r - yaw[k]) * std::min(1.f, dt * 7.f); }

void Elenco::update(float dt, const Missions &m, Vector3 jog, float yawJog, bool dirigindo, float velJog, const Physics &phys, Altura altura, void *ud) {
  t += dt;
  focoOk = false;
  // trilha do jogador a pé
  if (!dirigindo) {
    const bool vazia = nTrilha == 0; const Vector2 ult = vazia ? Vector2{} : trilha[std::size_t((iniTrilha + nTrilha - 1) % TRILHA)];
    if (!vazia && std::hypot(ult.x - jog.x, ult.y - jog.z) > 12.f) nTrilha = 0; // teleporte
    if (nTrilha == 0 || std::hypot(ult.x - jog.x, ult.y - jog.z) > 0.6f) {
      if (nTrilha == TRILHA) { iniTrilha = (iniTrilha + 1) % TRILHA; --nTrilha; }
      trilha[std::size_t((iniTrilha + nTrilha++) % TRILHA)] = {jog.x, jog.z};
    }
  } else nTrilha = 0;

  // encontro marcado: garante os atores no lugar (o anfitrião no ponto; os outros ao lado, na calçada)
  float ex = 0, ez = 0, er = 0;
  const bool enc = m.encontro(ex, ez, er) && std::hypot(ex - jog.x, ez - jog.z) < 130.f;
  if (enc) {
    rua = er;
    const auto &pr = m.presentes();
    for (std::size_t p = 0; p < pr.size() && p < 3; ++p) {
      if (achar(pr[p]) >= 0 && pr[p] == m.acompanhante()) continue; // já veio junto
      int i = achar(pr[p]);
      const float lado = p == 0 ? 0.f : p == 1 ? 1.15f : -1.15f, wx = ex + std::cos(er) * lado, wz = ez - std::sin(er) * lado;
      if (i < 0 || std::hypot(x[std::size_t(i)] - wx, z[std::size_t(i)] - wz) > 5.5f) { // folga: foraDaParede pode ter chegado a pessoa para a frente
        if (i < 0) i = vaga(jog);
        const std::size_t k = std::size_t(i);
        act[k] = true; noCarro[k] = false; quemE[k] = pr[p]; x[k] = wx; z[k] = wz; foraDaParede(phys, x[k], altura(ud, wx, wz), z[k], er); yaw[k] = er; fase[k] = float(p) * 0.37f; clipe[k] = Multidao::PARADO; vel[k] = 0;
      }
    }
  }
  const Dialogo *cena = m.cena();
  const int comp = m.acompanhante();
  if (comp >= 0 && !cena && achar(comp) < 0) { // voltou de uma falha ou do jogo salvo: aparece atrás do jogador (ou já no carro)
    const std::size_t k = std::size_t(vaga(jog));
    act[k] = true; noCarro[k] = dirigindo; quemE[k] = comp; x[k] = jog.x - std::sin(yawJog) * 2.f; z[k] = jog.z - std::cos(yawJog) * 2.f; y[k] = altura(ud, x[k], z[k]); yaw[k] = yawJog; fase[k] = 0; clipe[k] = Multidao::PARADO; nTrilha = 0;
  }
  for (int i = 0; i < N; ++i) {
    const std::size_t k = std::size_t(i);
    if (!act[k]) continue;
    const float dx = jog.x - x[k], dz = jog.z - z[k], d = std::sqrt(dx * dx + dz * dz);
    int quer = Multidao::PARADO;
    if (quemE[k] == comp && !cena) { // acompanhante
      if (dirigindo) { noCarro[k] = true; x[k] = jog.x; z[k] = jog.z; continue; }
      if (noCarro[k]) { noCarro[k] = false; x[k] = jog.x + std::cos(yawJog) * 1.6f; z[k] = jog.z - std::sin(yawJog) * 1.6f; yaw[k] = yawJog; nTrilha = 0; } // desce pelo lado do passageiro
      if (d > 2.0f && nTrilha > 0) {
        const float v = d > 6.f ? 4.4f : d > 3.f ? 2.3f : 1.4f;
        const Vector2 a = trilha[std::size_t(iniTrilha)]; float vx = a.x - x[k], vz = a.y - z[k]; const float L = std::sqrt(vx * vx + vz * vz) + 1e-4f;
        if (L < 0.35f) { iniTrilha = (iniTrilha + 1) % TRILHA; --nTrilha; }
        else { const float p = std::min(L, v * dt); x[k] += vx / L * p; z[k] += vz / L * p; virar(k, std::atan2(vx, vz), dt); }
        quer = v > 3.f ? Multidao::CORRER : Multidao::ANDAR; vel[k] = v;
      } else if (d < 9.f) virar(k, std::atan2(dx, dz), dt);
      if (d > 45.f) { x[k] = jog.x - std::sin(yawJog) * 2.f; z[k] = jog.z - std::cos(yawJog) * 2.f; nTrilha = 0; }
    } else {
      if (noCarro[k] && dirigindo && velJog > 2.f) { x[k] = jog.x; z[k] = jog.z; continue; } // só desce com o carro parado
      if (noCarro[k]) { // desembarcou (a missão acabou a carona): fica na calçada, despedindo
        noCarro[k] = false; x[k] = jog.x + std::cos(yawJog) * 2.6f; z[k] = jog.z - std::sin(yawJog) * 2.6f; yaw[k] = std::atan2(jog.x - x[k], jog.z - z[k]); fase[k] = 0;
      }
      bool noEncontro = false;
      if (enc) for (int q : m.presentes()) noEncontro = noEncontro || q == quemE[k];
      if (!noEncontro && d > 42.f) { act[k] = false; continue; }
      if (d < 18.f) virar(k, std::atan2(dx, dz), dt);
      if (cena) { // quem fala gesticula; quem ouve olha
        if (cena->atual().quem == quemE[k]) quer = cena->atual().clipe;
        if (cena->atual().quem == quemE[k] || (!focoOk && noEncontro)) { focoX = x[k]; focoZ = z[k]; focoOk = true; }
      } else if (noEncontro && d < 26.f && d > 5.f) quer = Multidao::ACENAR; // "aqui!"
    }
    if (quer != clipe[k]) { clipe[k] = quer; fase[k] = 0; }
    const auto c = Multidao::Clipe(quer);
    fase[k] += quer == Multidao::ANDAR || quer == Multidao::CORRER ? dt * vel[k] / (md ? md->passada(modelo[std::size_t(std::clamp(quemE[k], 0, int(modelo.size()) - 1))], c) : 1.4f) : dt / Multidao::duracao(c);
    y[k] = altura(ud, x[k], z[k]);
  }
}

void Elenco::draw(const Missions &m, const Material &mat, Vector3 jog, float yawJog, bool aPe, Altura altura, void *ud) const {
  if (md && md->pronto() && ativos() > 0) {
    md->comecar();
    for (int i = 0; i < N; ++i) {
      const std::size_t k = std::size_t(i);
      if (act[k] && !noCarro[k]) md->desenhar(modelo[std::size_t(std::clamp(quemE[k], 0, int(modelo.size()) - 1))], Multidao::Clipe(clipe[k]), fase[k], x[k], y[k], z[k], yaw[k], Multidao::ID_ELENCO + i);
    }
    md->fim();
  }
  // objeto na mão direita do André
  if (aPe && m.naMao() != Missions::NENHUM) {
    const bool caixaG = m.naMao() == Missions::CAIXA_UVA || m.naMao() == Missions::VITRAL; // caixa e vitral vão na frente, com as duas mãos
    const float s = std::sin(yawJog), c = std::cos(yawJog), fr = caixaG ? 0.36f : 0.06f, ld = caixaG ? 0.f : -0.27f, h = caixaG ? 0.88f : 0.42f;
    DrawMesh(objetos[m.naMao()], mat, MatrixMultiply(MatrixRotateY(caixaG ? yawJog + PI * 0.5f : yawJog), MatrixTranslate(jog.x + s * fr + c * ld, jog.y + h, jog.z + c * fr - s * ld)));
  }
  // anéis da etapa de voo: o próximo é grande e gira devagar; os outros esperam menores
  int agora = 0; const int ceu = m.pontosCeu(agora);
  for (int k = agora; k < ceu; ++k) {
    float ax, az, alto; m.pontoCeu(k, ax, az, alto); const float raio = k == agora ? 24.f : 11.f;
    DrawMesh(anel, mat, MatrixMultiply(MatrixMultiply(MatrixScale(raio, raio, raio), MatrixRotateY(std::atan2(jog.x - ax, jog.z - az))), MatrixTranslate(ax, altura(ud, ax, az) + alto, az)));
  }
  // objetos no chão: giram e flutuam um pouco
  Missions::Objeto tipo; const int n = m.itens(tipo);
  for (int k = 0; k < n; ++k) {
    float ix, iz;
    if (!m.itemNoChao(k, ix, iz) || std::hypot(ix - jog.x, iz - jog.z) > 160.f) continue;
    DrawMesh(objetos[tipo], mat, MatrixMultiply(MatrixMultiply(MatrixScale(1.5f, 1.5f, 1.5f), MatrixRotateY(t * 1.4f + float(k))), MatrixTranslate(ix, altura(ud, ix, iz) + 0.25f + std::sin(t * 2.2f + float(k)) * 0.08f, iz)));
  }
}

bool Elenco::camera(const Missions &m, CameraRig &rig, const Physics &phys, Vector3 jog, Altura altura, void *ud) const {
  const Dialogo *d = m.cena();
  if (!d || !focoOk) return false;
  const Vector3 a{jog.x, altura(ud, jog.x, jog.z) + OLHOS, jog.z}, b{focoX, altura(ud, focoX, focoZ) + OLHOS, focoZ}; // jogador e quem conversa com ele
  Vector3 e = Vector3Subtract(b, a); e.y = 0;
  e = Vector3Length(e) > 0.2f ? Vector3Normalize(e) : Vector3{std::sin(rua + PI), 0, std::cos(rua + PI)};
  Vector3 lado{e.z, 0, -e.x};
  if (lado.x * std::sin(rua) + lado.z * std::cos(rua) < 0) lado = Vector3Negate(lado); // a câmera fica do lado da rua, livre de muro
  const float aprox = std::min(0.35f, d->tempo() * 0.05f);
  Vector3 pos, alvo; float fov;
  if (d->linha() == 0) { // plano aberto com os dois
    const Vector3 meio = Vector3Scale(Vector3Add(a, b), 0.5f);
    const Vector3 olho{meio.x, meio.y + 0.25f, meio.z};
    // tenta seis lugares (os dois lados, três recuos) e fica no que não tem parede atrás nem poste ou tronco na frente dos dois
    constexpr float RECUO[3] = {-0.8f, 1.0f, -2.2f};
    float melhor = -1, f = 1; pos = olho;
    for (int k = 0; k < 6; ++k) {
      const float s = k < 3 ? 3.5f - aprox : aprox - 3.5f;
      const Vector3 c = Vector3Add(olho, Vector3Add(Vector3Scale(lado, s), Vector3Scale(e, RECUO[k % 3])));
      const float g = CameraRig::livre(phys, olho, c), nota = std::min(g, 0.95f) + std::min(CameraRig::livre(phys, c, a), 0.9f) + std::min(CameraRig::livre(phys, c, b), 0.9f) - 0.02f * float(k)
                         - (tapado && tapado(tapadoUd, c, a) ? 0.8f : 0.f) - (tapado && tapado(tapadoUd, c, b) ? 0.8f : 0.f);
      if (nota > melhor) { melhor = nota; pos = c; f = g; }
      if (nota > 2.7f) break;
    }
    if (f < 0.95f) pos = Vector3Lerp(olho, pos, std::max(0.25f, f - 0.1f)); // parede dos dois lados: chega mais perto
    alvo = meio; alvo.y -= 0.35f; fov = 46;
  } else { // por cima do ombro de quem ouve
    const bool andre = d->atual().quem < 0;
    const Vector3 ouve = andre ? b : a, fala = andre ? a : b, dir = andre ? Vector3Negate(e) : e;
    pos = Vector3Add(ouve, Vector3Add(Vector3Scale(dir, -(0.95f - aprox)), Vector3Scale(lado, 0.62f))); pos.y += 0.16f;
    alvo = Vector3Add(fala, Vector3Scale(lado, 0.12f)); alvo.y -= 0.12f; fov = 40;
    if (const float f = CameraRig::livre(phys, fala, pos); f < 0.98f) { pos = Vector3Lerp(fala, pos, std::max(0.3f, f - 0.12f)); fov = 52; } // parede entre os dois: a câmera passa para o lado de quem fala
  }
  pos.y = std::max(pos.y, altura(ud, pos.x, pos.z) + 0.6f);
  rig.cam.position = pos; rig.cam.target = alvo; rig.cam.fovy = fov;
  return true;
}
