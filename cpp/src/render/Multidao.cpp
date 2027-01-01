#include "render/Multidao.hpp"
#include "game/CarModels.hpp"
#include "platform/Memoria.hpp"
#include "render/MeshData.hpp"
#include "render/ModeloGltf.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <cstdio>
#include <cstring>
#include <string>

namespace {
// nomes dos clipes em anim_h.glb e anim_m.glb
constexpr const char *NOME[Multidao::N_CLIPES] = {"parado", "andar", "correr", "acenar", "sentar", "apontar", "comemorar", "empurrar", "pular", "torcer",
                                                    "conversar", "telefone", "ligacao", "olhar", "espera", "virar", "cair", "pousar", "entrar", "reagir", "fugir", "deitar", "dirigir", "pilotar",
                                                    "agachar", "agachado", "lutar", "levantar"};
constexpr int PAI[19] = {-1, 0, 1, 2, 3, 2, 5, 6, 7, 2, 9, 10, 11, 0, 13, 14, 0, 16, 17}; // esqueleto comum (tools/blender/humano.py)
constexpr int PESCOCO = 3, CABECA = 4, BRACO_E = 6, BRACO_D = 10, MAO_D = 12, COXA_E = 13, COXA_D = 16;
float difAng(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
Quaternion inv(Quaternion q) { return {-q.x, -q.y, -q.z, q.w}; } // unitário: inverso = conjugado
Quaternion curto(Quaternion q) { return q.w < 0 ? Quaternion{-q.x, -q.y, -q.z, -q.w} : q; } // o lado de menor giro
/** Parte de `q` que gira em torno de `eixo` (unitário): a torção. O resto (q * inv(torção)) só aponta o osso. */
Quaternion torcao(Quaternion q, Vector3 eixo) {
  const float d = q.x * eixo.x + q.y * eixo.y + q.z * eixo.z, n = std::sqrt(d * d + q.w * q.w);
  return n < 1e-4f ? Quaternion{0, 0, 0, 1} : Quaternion{eixo.x * d / n, eixo.y * d / n, eixo.z * d / n, q.w / n};
}
/** Matriz de um osso: tira a posição de repouso (que não tem rotação), gira e leva para a pose. Rotação e posição, nunca escala. */
Matrix daPose(Quaternion q, Vector3 p, Vector3 repouso) {
  Matrix k = QuaternionToMatrix(q);
  const Vector3 j = Vector3RotateByQuaternion(repouso, q);
  k.m12 = p.x - j.x; k.m13 = p.y - j.y; k.m14 = p.z - j.z;
  return k;
}
Quaternion misto(Quaternion a, Quaternion b, float t) { return QuaternionNlerp(a, a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? Quaternion{-b.x, -b.y, -b.z, -b.w} : b, t); }
}

/**
 * O braço e o antebraço giram em torno do próprio eixo (virar a palma, levantar o braço). Com um osso só, a pele do ombro e do punho torce toda
 * num ponto, como papel de bala. Aqui o peso é dividido com dois ossos auxiliares por braço, que a pose monta em `auxiliares`: junto do ombro
 * a pele só aponta (sem torcer) e a torção entra aos poucos até o cotovelo; no antebraço ela acompanha a mão aos poucos até o punho.
 */
void Multidao::dividirTorcao(Model &m) {
  for (int k = 0; k < m.meshCount; ++k) {
    Mesh &a = m.meshes[k];
    for (int v = 0; v < a.vertexCount; ++v) {
      float w[N_MATRIZES] = {0};
      for (int j = 0; j < 4; ++j) w[a.boneIndices[v * 4 + j]] += a.boneWeights[v * 4 + j];
      const Vector3 p{a.vertices[v * 3], a.vertices[v * 3 + 1], a.vertices[v * 3 + 2]};
      for (int l = 0; l < 2; ++l) for (int parte = 0; parte < 2; ++parte) {
        const int b = (l ? BRACO_D : BRACO_E) + parte, aux = OSSOS + l * 2 + parte;
        if (w[b] <= 0) continue;
        const Vector3 o = m.skeleton.bindPose[b].translation, e = Vector3Subtract(m.skeleton.bindPose[b + 1].translation, o);
        const float t = std::clamp(Vector3DotProduct(Vector3Subtract(p, o), e) / Vector3DotProduct(e, e), 0.f, 1.f);
        const float cede = parte ? t : 1.f - t; // quanto vai para o auxiliar
        w[aux] = w[b] * cede; w[b] *= 1.f - cede;
      }
      float soma = 0; // as 4 maiores influências, somando 1
      for (int j = 0; j < 4; ++j) {
        const int i = int(std::max_element(w, w + N_MATRIZES) - w);
        a.boneIndices[v * 4 + j] = static_cast<unsigned char>(i); a.boneWeights[v * 4 + j] = w[i]; soma += w[i]; w[i] = 0;
      }
      for (int j = 0; j < 4; ++j) a.boneWeights[v * 4 + j] /= soma;
    }
    UpdateMeshBuffer(a, RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEINDICES, a.boneIndices, a.vertexCount * 4, 0);
    UpdateMeshBuffer(a, RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEWEIGHTS, a.boneWeights, a.vertexCount * 4 * int(sizeof(float)), 0);
  }
}

void Multidao::religar() {
  if (!locsSkin) return;
  std::memcpy(locsSkin, fog->sh.locs, RL_MAX_SHADER_LOCATIONS * sizeof(int));
  locsSkin[SHADER_LOC_VERTEX_BONEIDS] = fog->locBoneIds;
  locsSkin[SHADER_LOC_VERTEX_BONEWEIGHTS] = fog->locBoneWeights;
  locsSkin[SHADER_LOC_MATRIX_BONETRANSFORMS] = fog->locBoneMatrices;
}

Texture2D *Multidao::textura(int t) {
  if (t < 0 || t >= n) return nullptr;
  for (int k = 0; k < mod[t].materialCount; ++k) if (Texture2D &q = mod[t].materials[k].maps[MATERIAL_MAP_DIFFUSE].texture; q.id != rlGetTextureIdDefault()) return &q;
  return nullptr;
}

bool Multidao::load(const char *pasta, const Fog::State &f) {
  fog = &f;
  const std::string dir = std::string(pasta) + "/";
  char *lista = LoadFileText((dir + "pessoas.txt").c_str());
  if (!lista) { TraceLog(LOG_WARNING, "RJ: pessoas: lista %spessoas.txt não encontrada", dir.c_str()); return false; }

  if (char *extra = LoadFileText((dir + "pessoas.local.txt").c_str())) { // corpos do Mixamo instalados neste computador (docs/mixamo.md)
    char *junto = static_cast<char *>(MemAlloc(unsigned(std::strlen(lista) + std::strlen(extra) + 2)));
    std::strcpy(junto, lista); std::strcat(junto, "\n"); std::strcat(junto, extra);
    UnloadFileText(extra); UnloadFileText(lista); lista = junto;
  }
  // tabela de locs do shader do mundo + os atributos de osso (mesmo programa: os uniforms de luz e névoa valem)
  locsSkin = static_cast<int *>(MemAlloc(RL_MAX_SHADER_LOCATIONS * sizeof(int)));
  religar();
  skin = Shader{f.sh.id, locsSkin};
  es = rlGetVersion() == RL_OPENGL_ES_20 || rlGetVersion() == RL_OPENGL_ES_30;

  for (char *p = lista; *p && n < MAX_TIPOS;) {
    char *fimLinha = std::strchr(p, '\n');
    if (fimLinha) *fimLinha = 0;
    char arq[96] = {0}, g = 'h';
    float alt = 1.f;
    if (p[0] != '#' && std::sscanf(p, "%95s %c %f", arq, &g, &alt) >= 1) {
      const std::string caminho = dir + arq;
      Model m = ModeloGltf::carregar(caminho.c_str());
      if (m.meshCount == 2 && m.boneMatrices != nullptr && m.skeleton.boneCount == OSSOS) {
        for (int k = 0; k < m.materialCount; ++k) {
          m.materials[k].shader = skin;
          Texture2D &t = m.materials[k].maps[MATERIAL_MAP_DIFFUSE].texture;
          if (t.id != rlGetTextureIdDefault()) { GenTextureMipmaps(&t); Memoria::reduzir(t, Memoria::economia()); SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR); }
        }
        dividirTorcao(m);
        if (Memoria::economia()) for (int k = 0; k < m.meshCount; ++k) Memoria::soltarCopia(m.meshes[k]);
        mod[n] = m;
        mulher[n] = g == 'm' || g == 'M';
        escala[n] = alt;
        std::snprintf(nomes[n], sizeof nomes[n], "%.*s", int(std::strcspn(arq, ".")), arq);
        if (std::strncmp(arq, "multidao", 8) == 0) fig[nFig++] = n;
        ++n;
      } else {
        TraceLog(LOG_WARNING, "RJ: pessoas: %s não serve (esperava 2 malhas e 19 ossos)", caminho.c_str());
        if (m.meshCount > 0) UnloadModel(m);
      }
    }
    if (!fimLinha) break;
    p = fimLinha + 1;
  }
  UnloadFileText(lista);
  for (int g = 0; g < 2; ++g) {
    std::string arq = dir + (g ? "anim_m" : "anim_h");
    arq += FileExists((arq + ".local.glb").c_str()) ? ".local.glb" : ".glb"; // .local: com as animações do Mixamo (fora do Git)
    anims[g] = LoadModelAnimations(arq.c_str(), &animCount[g]);
    TraceLog(LOG_INFO, "RJ: animações: %s (%d clipes)", arq.c_str(), animCount[g]);
    for (int c = 0; c < N_CLIPES; ++c) {
      clipe[g][c] = 0;
      for (int a = 0; a < animCount[g]; ++a) if (std::strstr(anims[g][a].name, NOME[c])) { clipe[g][c] = a; break; }
    }
  }
  if (n == 0 || animCount[0] == 0 || animCount[1] == 0) { unload(); return false; }
  for (int g = 0; g < 2; ++g) for (Clipe c : {ANDAR, CORRER, FUGIR, AGACHADO}) medirPassada(g, c);
  { // telefone na mão: aparelho escuro com a tela acesa
    MeshData m; const Vector3 h{0.036f, 0.075f, 0.005f};
    const Vector3 p[8] = {{-h.x, -h.y, -h.z}, {h.x, -h.y, -h.z}, {h.x, h.y, -h.z}, {-h.x, h.y, -h.z}, {-h.x, -h.y, h.z}, {h.x, -h.y, h.z}, {h.x, h.y, h.z}, {-h.x, h.y, h.z}};
    constexpr int F[6][4] = {{4, 5, 6, 7}, {1, 0, 3, 2}, {5, 1, 2, 6}, {0, 4, 7, 3}, {7, 6, 2, 3}, {0, 1, 5, 4}};
    for (int f = 0; f < 6; ++f) m.quadOut(p[F[f][0]], p[F[f][1]], p[F[f][2]], p[F[f][3]], f == 0 ? Color{120, 170, 220, 255} : Color{24, 25, 30, 255}, {0, 0, 0});
    MeshData k; // capacete: casca de 13,5 cm com a viseira escura na frente
    constexpr int U = 14, V = 8; const Vector3 r{0.128f, 0.140f, 0.150f};
    auto P = [&](int u, int v) { const float a = 2 * PI * float(u) / U, b = PI * (0.80f * float(v) / V); return Vector3{r.x * std::sin(b) * std::sin(a), r.y * std::cos(b), r.z * std::sin(b) * std::cos(a)}; };
    const auto nor = [&](Vector3 p) { return Vector3Normalize({p.x / (r.x * r.x), p.y / (r.y * r.y), p.z / (r.z * r.z)}); }; // lisa: o verniz corre sem quinas
    for (int v = 0; v < V; ++v) for (int u = 0; u < U; ++u) {
      const bool viseira = v >= 3 && v <= 5 && (u < 3 || u >= U - 3);
      k.mat = viseira ? Mat::VIDRO_CARRO : Mat::LATARIA; const Color cc = viseira ? Color{18, 20, 26, 255} : v == 2 ? Color{210, 60, 40, 255} : Color{232, 232, 236, 255};
      const Vector3 q[4] = {P(u, v), P(u, v + 1), P(u + 1, v + 1), P(u + 1, v)}; for (const int i : {0, 1, 2, 0, 2, 3}) k.vert(q[i], nor(q[i]), {0, 0}, cc);
    }
    capacete = k.upload();
    MeshData u; // guarda-chuva: cabo e pano de 8 gomos (a cor vem do material); origem na mão
    { constexpr float R = 0.56f, Y = 0.62f; const Vector3 topo{0, Y + 0.26f, 0};
      auto B = [&](int q) { const float a = 2 * PI * float(q) / 8; return Vector3{R * std::sin(a), Y, R * std::cos(a)}; };
      auto M = [&](int q) { const float a = 2 * PI * float(q) / 8; return Vector3{R * 0.55f * std::sin(a), Y + 0.19f, R * 0.55f * std::cos(a)}; };
      for (int q = 0; q < 8; ++q) for (int lado = 0; lado < 2; ++lado) {
        const Color cc = lado ? Color{150, 150, 150, 255} : Color{255, 255, 255, 255};
        const Vector3 a = B(q), b = B(q + 1), d = M(q + 1), e = M(q);
        if (lado) { u.quad(a, e, d, b, cc); u.tri(e, topo, d, cc); } else { u.quad(a, b, d, e, cc); u.tri(e, d, topo, cc); }
      }
      constexpr float r = 0.009f; const Vector3 h[4] = {{-r, 0, -r}, {r, 0, -r}, {r, 0, r}, {-r, 0, r}};
      for (int q = 0; q < 4; ++q) { const Vector3 a = h[q], b = h[(q + 1) % 4]; u.quadOut({a.x, -0.12f, a.z}, {b.x, -0.12f, b.z}, {b.x, topo.y + 0.05f, b.z}, {a.x, topo.y + 0.05f, a.z}, Color{40, 40, 44, 255}, {0, 0.4f, 0}); }
    }
    guardaChuva = u.upload();
    fone = m.upload(); matFone = LoadMaterialDefault(); matFone.shader = f.sh;
  }
  int nm = 0;
  for (int t = 0; t < n; ++t) nm += mulher[t];
  TraceLog(LOG_INFO, "RJ: pessoas da rua: %d modelos (%d mulheres), %d animações, esqueleto na GPU", n, nm, animCount[0]);
  return true;
}

void Multidao::unload() {
  for (int t = 0; t < n; ++t) {
    // o shader é o do mundo (descarregado por quem o criou): o modelo volta ao padrão antes de ser liberado
    for (int k = 0; k < mod[t].materialCount; ++k) mod[t].materials[k].shader = Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()};
    UnloadModel(mod[t]);
    mod[t] = Model{};
  }
  n = 0;
  nFig = 0;
  for (int g = 0; g < 2; ++g) { if (anims[g]) UnloadModelAnimations(anims[g], animCount[g]); anims[g] = nullptr; animCount[g] = 0; }
  if (fone.vertexCount) { UnloadMesh(fone); UnloadMesh(capacete); UnloadMesh(guardaChuva); matFone.shader = Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()}; UnloadMaterial(matFone); fone = Mesh{}; }
  if (locsSkin) MemFree(locsSkin);
  locsSkin = nullptr;
}

int Multidao::tipo(int variante, int genero) const {
  if (n == 0) return -1;
  if (variante >= FIXO) return std::min(variante - FIXO, n - 1);
  const unsigned v = unsigned(variante < 0 ? -variante : variante) * 2654435761u; // espalha variantes vizinhas
  const int total = nFig > 0 ? nFig : n;
  int k = int((v >> 8) % unsigned(total));
  const auto modelo = [&](int q) { return nFig > 0 ? fig[q] : q; };
  if (genero < 0) return modelo(k);
  for (int c = 0; c < total; ++c, k = (k + 1) % total) // o próximo modelo do gênero pedido
    if (mulher[modelo(k)] == (genero == 1)) return modelo(k);
  return modelo(k);
}

int Multidao::indice(const char *nome) const {
  for (int i = 0; i < n; ++i) if (std::strcmp(nomes[i], nome) == 0) return i;
  return -1;
}

Multidao::Clipe Multidao::clipePorNome(const char *nome) {
  for (int c = 0; c < N_CLIPES; ++c) if (std::strcmp(NOME[c], nome) == 0) return Clipe(c);
  return PARADO;
}

int Multidao::pai(int osso) { return PAI[osso]; }
const char *Multidao::nomeClipe(Clipe c) { return NOME[c]; }

void Multidao::comecar() const {
  const float um = 1.f;
  SetShaderValue(fog->sh, fog->locSkin, &um, SHADER_UNIFORM_FLOAT);
}

void Multidao::fim() const {
  const float zero = 0.f; const_cast<Multidao *>(this)->vestir(0);
  SetShaderValue(fog->sh, fog->locSkin, &zero, SHADER_UNIFORM_FLOAT);
}

/** Rotações globais dos ossos no ponto `fase` (0..1) do clipe e posição do quadril. */
void Multidao::amostra(const ModelAnimation &a, float fase, Quaternion *r, Vector3 &quadril) const {
  const float q = std::clamp(fase, 0.f, 1.f) * float(a.keyframeCount - 1);
  const int i = std::min(int(q), a.keyframeCount - 1), j = std::min(i + 1, a.keyframeCount - 1);
  const float u = q - float(i);
  const Transform *A = a.keyframePoses[i], *B = a.keyframePoses[j];
  for (int b = 0; b < OSSOS; ++b) r[b] = misto(A[b].rotation, B[b].rotation, u);
  quadril = Vector3Lerp(A[0].translation, B[0].translation, u);
}

/**
 * Mede no próprio clipe, pela SOLA (calcanhar e ponta, não o tornozelo): a que altura fica o ponto mais baixo do ciclo (`chaoClipe`: a captura
 * de movimento deixa a pessoa alguns centímetros no ar) e quantos metros o corpo anda por ciclo para o pé de apoio não deslizar (`passo`).
 */
void Multidao::medirPassada(int g, Clipe c) {
  passo[g][c] = c == ANDAR ? 1.4f : 2.4f; chaoClipe[g][c] = 0;
  int tipoRef = 0; while (tipoRef < n && mulher[tipoRef] != (g == 1)) ++tipoRef;
  if (tipoRef == n) return;
  const Transform *rep = mod[tipoRef].skeleton.bindPose;
  constexpr int Q = 120; constexpr float ENCOSTA = 0.015f;
  static Vector3 sola[Q + 1][2][2];
  float baixo = 1e9f;
  for (int q = 0; q <= Q; ++q) {
    amostra(anims[g][clipe[g][c]], std::min(float(q) / Q, 0.9999f), rot, pos[0]); encadear(rep);
    for (int k = 0; k < 2; ++k) for (int p = 0; p < 2; ++p) {
      const int f = (k ? COXA_D : COXA_E) + 2;
      sola[q][k][p] = Vector3Add(pos[f], Vector3RotateByQuaternion({0, -rep[f].translation.y, p ? 0.12f : -0.04f}, rot[f]));
      baixo = std::min(baixo, sola[q][k][p].y);
    }
  }
  chaoClipe[g][c] = baixo;
  if (c == ANDAR) amostra(anims[g][clipe[g][DEITAR]], 1.f, rot, quadrilDeitado[g]);
  float soma = 0; int amostras = 0;
  for (int q = 1; q <= Q; ++q) for (int k = 0; k < 2; ++k) {
    const int p = sola[q][k][1].y < sola[q][k][0].y;
    const Vector3 a = sola[q - 1][k][p], b = sola[q][k][p];
    if (std::max(a.y, b.y) < baixo + ENCOSTA && b.z < a.z) { soma += (a.z - b.z) * Q; ++amostras; }
  }
  if (amostras > 0) passo[g][c] = std::clamp(soma / float(amostras), 0.5f, 4.f);
  TraceLog(LOG_INFO, "RJ: passada %s (%s): %.2f m por ciclo, sola a %.1f cm", NOME[c], g ? "m" : "h", double(passo[g][c]), double(baixo * 100));
}

/** Posição das juntas a partir das rotações: os ossos nunca esticam na mistura entre dois clipes. */
void Multidao::encadear(const Transform *rep) {
  for (int b = 1; b < OSSOS; ++b) pos[b] = Vector3Add(pos[PAI[b]], Vector3RotateByQuaternion(Vector3Subtract(rep[b].translation, rep[PAI[b]].translation), rot[PAI[b]]));
}

/** Joelho e cotovelo não passam de reto: se a mistura de poses dobrou para o lado proibido, a 2ª barra volta para a linha da 1ª. */
void Multidao::limitar(const Transform *rep, Quaternion *loc) {
  constexpr float FOLGA = 0.06f; // seno: ~3,5 graus de hiperextensão, natural
  for (int i : {BRACO_E, BRACO_D, COXA_E, COXA_D}) {
    const float s = i >= COXA_E ? -1.f : 1.f; // canela dobra para trás, antebraço para a frente (+z)
    const Vector3 d = Vector3RotateByQuaternion(Vector3Normalize(Vector3Subtract(rep[i + 2].translation, rep[i + 1].translation)), loc[i + 1]);
    if (s * d.z >= -FOLGA) continue;
    loc[i + 1] = QuaternionMultiply(QuaternionFromVector3ToVector3(d, Vector3Normalize({d.x, d.y, -s * FOLGA})), loc[i + 1]);
  }
}

/**
 * Pés no chão. IK de duas barras: cada pé vai à altura do terreno embaixo dele e acompanha a inclinação; a perna nunca passa do próprio
 * comprimento (quem desce é o quadril). Depois, se alguma sola ainda ficou abaixo do chão, o corpo sobe. `peso` (0..1) liga e desliga aos poucos.
 */
void Multidao::pesNoChao(const Transform *rep, float x, float z, float yaw, float esc, float peso) {
  constexpr float LIMITE = 0.38f; // m: desnível maior que isso é muro ou buraco, não ladeira
  const float s = std::sin(yaw), c = std::cos(yaw), h0 = chao(chaoUd, x, z);
  float alvo[2]; Vector3 tornozelo[2];
  const int coxa[2] = {COXA_E, COXA_D};
  for (int k = 0; k < 2; ++k) {
    const Vector3 p = tornozelo[k] = pos[coxa[k] + 2];
    alvo[k] = peso * std::clamp(chao(chaoUd, x + (p.x * c + p.z * s) * esc, z + (p.z * c - p.x * s) * esc) - h0, -LIMITE, LIMITE) / esc;
  }
  float tang = 0;
  if (std::fabs(alvo[0]) > 0.003f || std::fabs(alvo[1]) > 0.003f) {
    tang = peso * std::clamp((chao(chaoUd, x + s * 0.3f, z + c * 0.3f) - chao(chaoUd, x - s * 0.3f, z - c * 0.3f)) / 0.6f, -0.7f, 0.7f);
    pos[0].y += std::min(0.f, std::min(alvo[0], alvo[1])); // o quadril acompanha o pé mais baixo
    encadear(rep);
    const Quaternion pePlano = QuaternionFromAxisAngle({1, 0, 0}, -std::atan(tang));
    for (int k = 0; k < 2; ++k) {
      const int i = coxa[k];
      const Vector3 q = pos[i], joelho = pos[i + 1], velho = pos[i + 2];
      const Vector3 T{tornozelo[k].x, tornozelo[k].y + alvo[k], tornozelo[k].z};
      const float a = Vector3Distance(q, joelho), b = Vector3Distance(joelho, velho);
      Vector3 v = Vector3Subtract(T, q); const float d0 = Vector3Length(v), d = std::clamp(d0, std::fabs(a - b) + 0.02f, (a + b) * 0.998f);
      v = Vector3Scale(v, 1.f / std::max(d0, 1e-4f));
      // o joelho continua no plano em que já dobrava; com a perna quase reta, quem decide é a frente da própria coxa (não a do corpo)
      const Vector3 w = Vector3Normalize(Vector3Subtract(velho, q)), j = Vector3Subtract(joelho, q);
      Vector3 polo = Vector3Add(Vector3Subtract(j, Vector3Scale(w, Vector3DotProduct(j, w))), Vector3Scale(Vector3RotateByQuaternion({0, 0, 1}, rot[i]), 0.04f));
      polo = Vector3Normalize(Vector3Subtract(polo, Vector3Scale(v, Vector3DotProduct(polo, v))));
      const float cs = std::clamp((a * a + d * d - b * b) / (2 * a * d), -1.f, 1.f);
      const Vector3 u = Vector3Add(Vector3Scale(v, cs), Vector3Scale(polo, std::sqrt(1 - cs * cs))), novoJ = Vector3Add(q, Vector3Scale(u, a)), novoT = Vector3Add(q, Vector3Scale(v, d));
      rot[i] = QuaternionMultiply(QuaternionFromVector3ToVector3(Vector3Normalize(j), u), rot[i]);
      rot[i + 1] = QuaternionMultiply(QuaternionFromVector3ToVector3(Vector3Normalize(Vector3Subtract(velho, joelho)), Vector3Normalize(Vector3Subtract(novoT, novoJ))), rot[i + 1]);
      rot[i + 2] = QuaternionMultiply(pePlano, rot[i + 2]);
    }
    encadear(rep);
  }
  float fundo = 0;
  for (int k = 0; k < 2; ++k) for (float sola : {-0.05f, 0.15f}) { // calcanhar e ponta
    const int f = coxa[k] + 2;
    const Vector3 q = Vector3Add(pos[f], Vector3RotateByQuaternion({0, -rep[f].translation.y, sola}, rot[f]));
    fundo = std::max(fundo, alvo[k] + tang * (q.z - pos[f].z) - q.y);
  }
  if (fundo > 0.004f) { pos[0].y += (fundo - 0.004f) * std::min(1.f, peso * 4); encadear(rep); }
}

/** Ossos auxiliares da torção (ver dividirTorcao): braço sem torção e antebraço com a torção da mão. */
void Multidao::auxiliares(const Transform *rep) {
  for (int l = 0; l < 2; ++l) {
    const int b = l ? BRACO_D : BRACO_E;
    const Vector3 e0 = Vector3Normalize(Vector3Subtract(rep[b + 1].translation, rep[b].translation)), e1 = Vector3Normalize(Vector3Subtract(rep[b + 2].translation, rep[b + 1].translation));
    const Quaternion braco = curto(QuaternionMultiply(inv(rot[b - 1]), rot[b])), mao = curto(QuaternionMultiply(inv(rot[b + 1]), rot[b + 2]));
    // braço: com ele erguido acima da cabeça a "torção" passa de 90 graus só por causa da conta (o giro é do ombro inteiro); aí não se tira nada
    const Quaternion t0 = torcao(braco, e0);
    const float ang = 2 * std::acos(std::clamp(std::fabs(t0.w), 0.f, 1.f)), vale = 1.f - std::clamp((ang - 1.05f) / 0.9f, 0.f, 1.f); // 60 a 112 graus
    const Quaternion q[2] = {QuaternionMultiply(rot[b], inv(QuaternionSlerp({0, 0, 0, 1}, curto(t0), vale * vale * (3 - 2 * vale)))), QuaternionMultiply(rot[b + 1], torcao(mao, e1))};
    for (int k = 0; k < 2; ++k) matrizes[OSSOS + l * 2 + k] = daPose(q[k], pos[b + k], rep[b + k].translation);
  }
}

/** Manda os ossos montados em `matrizes` para a placa e desenha a malha. */
void Multidao::enviar(int t, bool perto, const Matrix &corpo) {
  if (soPose) return;
  Model &m = mod[t];
  const int malha = perto ? 0 : 1;
  rlEnableShader(skin.id);
  // O raylib guarda a matriz por linhas. No PC ele manda o OpenGL transpor; no OpenGL ES (celular e navegador) NÃO manda, e cada osso chegava
  // ao shader deitado: era o "homem elástico". Ali quem transpõe somos nós. Prova: atj --teste-animacao no build ES.
  const Matrix *envia = matrizes;
  if (es) { for (int b = 0; b < N_MATRIZES; ++b) deitadas[b] = MatrixTranspose(matrizes[b]); envia = deitadas; }
  rlSetUniformMatrices(skin.locs[SHADER_LOC_MATRIX_BONETRANSFORMS], envia, N_MATRIZES);
  DrawMesh(m.meshes[malha], m.materials[m.meshMaterial[malha]], corpo);
}

bool Multidao::poseNaTela(int id, float yaw, Quaternion *r) const {
  if (id < 0 || id >= MAX_ID || mem[id].tipo < 0) return false;
  r[0] = QuaternionMultiply(QuaternionFromAxisAngle({0, 1, 0}, yaw), mem[id].vista[0]);
  for (int b = 1; b < OSSOS; ++b) r[b] = QuaternionMultiply(r[PAI[b]], mem[id].vista[b]);
  return true;
}

void Multidao::deitado(int t, const Quaternion *r, Vector3 q, float &x, float &z, float &yaw) const {
  const Vector3 tronco = Vector3RotateByQuaternion({0, 1, 0}, r[2]); // do quadril para a cabeça
  if (std::hypot(tronco.x, tronco.z) > 0.2f) yaw = std::atan2(-tronco.x, -tronco.z);
  const Vector3 d = quadrilDeitado[t >= 0 && mulher[t]]; const float s = std::sin(yaw), c = std::cos(yaw), e = t >= 0 ? escala[t] : 1.f;
  x = q.x - (d.x * c + d.z * s) * e; z = q.z - (d.z * c - d.x * s) * e;
}

void Multidao::desenharSolto(int t, const Quaternion *rM, Vector3 q, float x, float y, float z, float yaw, int id) {
  vestir(std::exchange(jeito, 0u), mulher[t]);
  if (t < 0 || t >= n) return;
  const Transform *rep = mod[t].skeleton.bindPose; const Quaternion volta = QuaternionFromAxisAngle({0, 1, 0}, -yaw); const float e = escala[t];
  for (int b = 0; b < OSSOS; ++b) rot[b] = QuaternionMultiply(volta, rM[b]);
  pos[0] = Vector3Scale(Vector3RotateByQuaternion({q.x - x, q.y - y, q.z - z}, volta), 1.f / e);
  if (id >= 0 && id < MAX_ID) {
    Mem &m = mem[id]; m.tipo = t; m.c = N_CLIPES; m.x = x; m.z = z; m.mist = 1; m.ik = 0; m.cabeca = 0; m.pega = NADA; m.guarda = 0;
    m.vista[0] = rot[0]; for (int b = 1; b < OSSOS; ++b) m.vista[b] = QuaternionMultiply(inv(rot[PAI[b]]), rot[b]);
    m.vistaQuadril = pos[0];
  }
  encadear(rep);
  for (int b = 0; b < OSSOS; ++b) matrizes[b] = daPose(rot[b], pos[b], rep[b].translation);
  auxiliares(rep);
  const float dx = q.x - olho.x, dy = q.y - olho.y, dz = q.z - olho.z;
  ultimo = MatrixMultiply(MatrixMultiply(MatrixScale(e, e, e), MatrixRotateY(yaw)), MatrixTranslate(x, y, z)); pega = NADA;
  enviar(t, dx * dx + dy * dy + dz * dz < detalheAte * detalheAte, ultimo);
}

float Multidao::abrir(Mem *e, int t, Clipe c, int id, float x, float z) const {
  if (!e || !leva(id)) return 0;
  const bool calmo = c == ANDAR || c == PARADO || c == ESPERA || c == OLHAR || c == VIRAR;
  const float quer = !molhando(id) ? 0.f : calmo ? 1.f : 0.45f; // correndo ou brigando, vai fechado na mão
  if (e->guarda < 0 || e->tipo != t || std::fabs(e->x - x) + std::fabs(e->z - z) > 3.f) return e->guarda = quer; // chegou agora, já com ele
  return e->guarda += std::clamp(quer - e->guarda, -dtQuadro / 1.6f, dtQuadro / 2.2f);
}

/** Guarda-chuva na mão direita: sai da bolsa (até 0,3), sobe fechado (até 0,65) e o pano abre. */
void Multidao::sombrinhaNaMao(float g, int id, const Matrix &corpo) {
  const auto S = [](float a, float b, float x) { const float u = std::clamp((x - a) / (b - a), 0.f, 1.f); return u * u * (3 - 2 * u); };
  const float sai = S(0.12f, 0.32f, g), sobe = S(0.40f, 0.66f, g), u = S(0.66f, 0.96f, g), pano = 0.10f + 0.90f * u + 0.10f * std::sin(u * PI); // passa um pouco do ponto e assenta
  static constexpr Color CORES[5] = {{28, 30, 36, 255}, {150, 28, 34, 255}, {34, 62, 118, 255}, {60, 60, 64, 255}, {196, 150, 40, 255}};
  fim(); matFone.maps[MATERIAL_MAP_DIFFUSE].color = CORES[(id * 3) % 5];
  const float tamY = (2.1f - 1.1f * u) * (0.25f + 0.75f * sai), base = (0.10f - 0.62f * 2.1f) * (1.f - u) * (0.25f + 0.75f * sai); // fechado: o pano desce pelo cabo até perto da mão
  const Matrix forma = MatrixMultiply(MatrixMultiply(MatrixScale(pano, tamY, pano), MatrixTranslate(0, base, 0)), MatrixRotateX(2.25f * (1.f - sobe))); // fechado: fino, mais curto e apontado para o chão
  DrawMesh(guardaChuva, matFone, MatrixMultiply(MatrixMultiply(forma, MatrixTranslate(pos[MAO_D].x + 0.02f, pos[MAO_D].y + 0.05f * sobe, pos[MAO_D].z + 0.04f)), corpo));
  matFone.maps[MATERIAL_MAP_DIFFUSE].color = WHITE; comecar();
}

Matrix Multidao::naJunta(int o) const { return MatrixMultiply(MatrixMultiply(QuaternionToMatrix(rot[o]), MatrixTranslate(pos[o].x, pos[o].y, pos[o].z)), ultimo); }

Vector3 Multidao::mao(bool direita) const {
  const int o = direita ? MAO_D : MAO_D - 4; const float s = direita ? -1.f : 1.f; // a palma fica uns 8 cm adiante do punho, na direção do antebraço
  return Vector3Transform(Vector3Add(pos[o], Vector3RotateByQuaternion({s * 0.057f, -0.057f, 0.f}, rot[o])), ultimo);
}

/** Braços na posição de quem segura alguma coisa (rotações globais a partir do repouso a 45°). +x = esquerda da pessoa, +z = frente. */
/** Cores da roupa: tom de cima e de baixo, com o brilho do tecido original (listra e xadrez continuam). O shader deixa pele, cabelo e sapato como são. */
void Multidao::vestir(unsigned j, bool moca) {
  if (soPose || (j == 0 && !vestido)) return;
  // cores de roupa usada, nenhuma viva como tinta (as da ficha passam pela mesma ideia em pintura.usada)
  static constexpr float TOM[][3] = {{0.70f, 0.33f, 0.32f}, {0.31f, 0.41f, 0.65f}, {0.34f, 0.55f, 0.42f}, {0.81f, 0.68f, 0.40f}, {0.52f, 0.40f, 0.60f}, {0.76f, 0.51f, 0.37f}, {0.38f, 0.59f, 0.62f}, {0.74f, 0.52f, 0.59f},
                                     {0.56f, 0.49f, 0.41f}, {0.52f, 0.54f, 0.57f}, {0.42f, 0.48f, 0.34f}, {0.75f, 0.73f, 0.69f}};
  static constexpr float CALCA[][3] = {{0.36f, 0.43f, 0.58f}, {0.49f, 0.47f, 0.46f}, {0.60f, 0.53f, 0.42f}, {0.39f, 0.38f, 0.41f}, {0.44f, 0.47f, 0.38f}, {0.39f, 0.48f, 0.54f}};
  const unsigned h = j * 2654435761u; const float *a = TOM[(h >> 7) % std::size(TOM)], *b = CALCA[(h >> 17) % std::size(CALCA)];
  // w = -1 liga a troca; x e y = quanto cada peça muda (algumas ficam na cor do modelo)
  const float liga[4] = {j == 0 ? 0.f : (h >> 23) % 5 == 0 ? 0.f : 0.85f, j == 0 ? 0.f : (h >> 26) % 3 == 0 ? 0.f : 0.75f, moca ? 0.835f : 0.885f /* barra da camisa (m) */, j == 0 ? 0.f : -1.f};
  SetShaderValue(fog->sh, fog->locRecolor, liga, SHADER_UNIFORM_VEC4);
  if (j != 0) { SetShaderValue(fog->sh, fog->locShirt, a, SHADER_UNIFORM_VEC3); SetShaderValue(fog->sh, fog->locPants, b, SHADER_UNIFORM_VEC3); }
  vestido = j != 0;
}

/** Cada um anda do seu jeito: braço solto ou contido, costas retas ou curvas, ombro que gira, quadril que requebra. Tudo sai do passo da própria perna, então nunca perde o ritmo. */
void Multidao::andarProprio(unsigned j, Clipe c, float k) {
  const unsigned h = j * 2246822519u; const auto s = [h](int b) { return float((h >> b) & 63u) / 31.5f - 1.f; }; // -1..1
  const auto gira = [&](int o, Vector3 eixo, float a) { rot[o] = QuaternionMultiply(QuaternionFromAxisAngle(eixo, a * k), rot[o]); };
  const bool anda = c == ANDAR || c == CORRER || c == FUGIR; const float costas = 0.035f + 0.065f * s(2), queixo = 0.05f * s(8);
  for (int b = 1; b < COXA_E; ++b) gira(b, {1, 0, 0}, costas * (b == 1 ? 0.5f : 1.f)); // postura
  gira(PESCOCO, {1, 0, 0}, -costas * 0.4f); gira(CABECA, {1, 0, 0}, queixo - costas * 0.8f);
  if (!anda) return;
  const float e = Vector3RotateByQuaternion({0, -1, 0}, rot[COXA_E]).z, d = Vector3RotateByQuaternion({0, -1, 0}, rot[COXA_D]).z, passo = std::clamp((e - d) * 0.5f, -0.8f, 0.8f); // perna esquerda à frente: positivo
  const float solto = (c == ANDAR ? 0.42f : 0.20f) * s(14), ombro = 0.10f + 0.10f * s(20), requebro = c == ANDAR ? 0.045f + 0.045f * s(26) : 0.02f;
  for (int o = 0; o < 3; ++o) { gira(BRACO_E + o, {1, 0, 0}, passo * solto); gira(BRACO_D + o, {1, 0, 0}, -passo * solto); } // braço contrário à perna
  for (int b = 2; b < COXA_E; ++b) gira(b, {0, 1, 0}, passo * ombro);  // ombro acompanha o braço
  gira(PESCOCO, {0, 1, 0}, -passo * ombro * 0.5f); gira(CABECA, {0, 1, 0}, -passo * ombro); // a cabeça continua olhando para a frente
  for (int b = 1; b < COXA_E; ++b) gira(b, {0, 0, 1}, passo * requebro);
}

void Multidao::gesticular(unsigned j, Clipe c, float fase) {
  const unsigned h = j * 2654435761u; const auto s = [h](int b) { return float((h >> b) & 63u) / 31.5f - 1.f; }; // -1..1
  const auto gira = [&](int o, Vector3 eixo, float a) { rot[o] = QuaternionMultiply(QuaternionFromAxisAngle(eixo, a), rot[o]); };
  const auto tronco = [&](Vector3 eixo, float a) { for (int b = 1; b < COXA_E; ++b) gira(b, eixo, a); };
  const auto braco = [&](int o0, int de, Vector3 eixo, float a) { for (int o = de; o < 3; ++o) gira(o0 + o, eixo, a); }; // de = 1: só do cotovelo para baixo
  const float t = relogio * (0.85f + 0.2f * s(3)) + s(9) * 20.f, lado = s(15) > 0 ? 1.f : -1.f;
  if (c == CONVERSAR) { // um fala com a mão esquerda, outro com a direita; uns gesticulam muito, outros quase nada
    const float solto = 0.35f + 0.65f * (0.5f + 0.5f * s(20)), marca = std::max(0.f, std::sin(t * 1.3f)), bate = 0.5f + 0.5f * std::sin(t * 5.2f); const int meu = lado > 0 ? BRACO_E : BRACO_D;
    braco(meu, 0, {1, 0, 0}, -0.28f * solto * marca); braco(meu, 1, {1, 0, 0}, -0.45f * solto * marca * bate); braco(meu, 1, {0, 1, 0}, lado * 0.35f * solto * std::sin(t * 0.9f));
    tronco({0, 1, 0}, 0.07f * solto * std::sin(t * 0.7f)); tronco({1, 0, 0}, 0.05f * solto * marca);
    gira(CABECA, {1, 0, 0}, 0.09f * marca * std::sin(t * 4.1f)); gira(CABECA, {0, 0, 1}, 0.10f * s(24) * std::sin(t * 0.8f));
  } else if (c == ESPERA) { // quem ouve concorda com a cabeça de vez em quando e inclina o pescoço
    const float ouve = std::max(0.f, std::sin(t * 0.55f)); gira(CABECA, {1, 0, 0}, 0.11f * ouve * ouve * std::max(0.f, std::sin(t * 5.f))); gira(CABECA, {0, 0, 1}, 0.07f * s(24));
  } else if (c == REAGIR) { // o encostão torce o corpo para um lado, não só para trás
    const float k = std::sin(std::clamp(fase, 0.f, 1.f) * PI); tronco({0, 1, 0}, lado * 0.34f * k); tronco({0, 0, 1}, lado * 0.10f * k); gira(PESCOCO, {0, 1, 0}, -lado * 0.18f * k); gira(CABECA, {0, 1, 0}, -lado * 0.30f * k); // olha para quem bateu
  } else if (c == CAIR) { // caindo, os braços procuram equilíbrio e as pernas procuram o chão
    const float w = relogio * 9.f; braco(BRACO_E, 0, {1, 0, 0}, 0.55f * std::sin(w)); braco(BRACO_D, 0, {1, 0, 0}, 0.55f * std::sin(w + 2.4f)); braco(BRACO_E, 1, {0, 0, 1}, 0.25f * std::cos(w)); braco(BRACO_D, 1, {0, 0, 1}, -0.25f * std::cos(w + 2.4f));
    for (int o = 0; o < 3; ++o) { gira(COXA_E + o, {1, 0, 0}, 0.30f * std::sin(w * 0.8f)); gira(COXA_D + o, {1, 0, 0}, -0.30f * std::sin(w * 0.8f)); }
  } else if (c == LUTAR) { // ginga: ninguém fica duro na guarda
    const float w = t * 4.4f; tronco({0, 0, 1}, 0.035f * std::sin(w)); tronco({1, 0, 0}, 0.03f * std::sin(w * 0.5f)); gira(CABECA, {1, 0, 0}, 0.05f);
  }
}

float Multidao::curva(Mem *e, Clipe c, float yaw) {
  if (!e || dtQuadro <= 0) return 0;
  const float giro = e->rumo > 1e8f ? 0.f : difAng(yaw - e->rumo) / dtQuadro; e->rumo = yaw;
  const float quer = c == CORRER || c == FUGIR ? std::clamp(giro * 0.075f, -0.20f, 0.20f) : c == ANDAR ? std::clamp(giro * 0.03f, -0.07f, 0.07f) : 0.f;
  return e->tomba += (quer - e->tomba) * std::min(1.f, dtQuadro * 6.f);
}

void Multidao::posarBracos(int p, bool anda, float fase, int id) {
  struct Braco { Vector3 cima, baixo; }; struct Jeito { bool d, e; Braco D, E; };
  static constexpr Jeito J[N_PEGAS] = {
    {},
    {true, false, {{0.02f, -0.94f, 0.30f}, {0.80f, -0.44f, 0.42f}}, {}},                                            // mão direita na bolsa, do lado esquerdo da cintura
    {false, true, {}, {{0.50f, 0.42f, 0.62f}, {-0.70f, 0.66f, -0.10f}}},                                            // mão esquerda cobrindo a cabeça
    {true, false, {{-0.22f, -0.93f, 0.28f}, {0.28f, 0.62f, 0.72f}}, {}},                                            // guarda-chuva na frente do peito
    {true, true, {{-0.30f, -0.90f, 0.22f}, {0.30f, -0.62f, 0.72f}}, {{0.34f, -0.80f, 0.44f}, {-0.62f, 0.10f, 0.78f}}}, // vassoura: direita embaixo, esquerda em cima
    {true, false, {{-0.20f, -0.97f, 0.10f}, {-0.08f, -0.86f, 0.50f}}, {}},                                          // bengala
    {true, false, {{-0.22f, -0.96f, 0.16f}, {-0.16f, -0.58f, 0.80f}}, {}},                                          // guia do cachorro
    {true, true, {{-0.24f, -0.90f, 0.36f}, {0.04f, -0.52f, 0.85f}}, {{0.24f, -0.90f, 0.36f}, {-0.04f, -0.52f, 0.85f}}}, // empurrando
    {true, true, {{-0.52f, -0.84f, 0.12f}, {0.62f, -0.36f, 0.70f}}, {{0.46f, -0.86f, 0.20f}, {0.30f, 0.02f, 0.95f}}},   // violão
    {true, false, {{-0.16f, -0.98f, 0.02f}, {-0.10f, -0.99f, 0.08f}}, {}},                                          // peso numa mão
    {true, true, {{-0.18f, -0.98f, 0.02f}, {-0.12f, -0.99f, 0.08f}}, {{0.18f, -0.98f, 0.02f}, {0.12f, -0.99f, 0.08f}}}, // peso nas duas
    {true, true, {{-0.20f, -0.90f, 0.38f}, {0.46f, 0.56f, 0.69f}}, {{0.20f, -0.90f, 0.38f}, {-0.46f, 0.56f, 0.69f}}},   // mãos juntas no peito (oração)
    {true, true, {{-0.62f, 0.62f, 0.48f}, {-0.16f, 0.96f, 0.22f}}, {{0.62f, 0.62f, 0.48f}, {0.16f, 0.96f, 0.22f}}},     // duas mãos levantadas
    {true, false, {{-0.52f, 0.70f, 0.48f}, {-0.10f, 0.97f, 0.22f}}, {}},                                            // uma mão levantada
    {true, false, {{-0.34f, -0.80f, 0.50f}, {0.36f, 0.86f, 0.36f}}, {}},                                            // microfone na boca
    {true, true, {{-0.30f, -0.76f, 0.58f}, {0.42f, 0.42f, 0.80f}}, {{0.30f, -0.76f, 0.58f}, {-0.42f, 0.42f, 0.80f}}},   // palmas
    {true, true, {{-0.16f, -0.93f, 0.34f}, {-0.10f, -0.12f, 0.98f}}, {{0.16f, -0.93f, 0.34f}, {0.10f, -0.12f, 0.98f}}}, // teclado
    {true, true, {{-0.26f, -0.88f, 0.40f}, {0.02f, 0.10f, 0.99f}}, {{0.26f, -0.88f, 0.40f}, {-0.02f, 0.10f, 0.99f}}},   // baquetas
    {true, true, {{-0.16f, -0.86f, 0.40f}, {0.10f, -0.42f, 0.90f}}, {{0.16f, -0.86f, 0.40f}, {-0.10f, -0.42f, 0.90f}}},   // remos
  };
  const Jeito &j = J[p];
  Vector3 bD = j.D.baixo, bE = j.E.baixo, cD = j.D.cima, cE = j.E.cima;
  const float passo = anda ? std::sin(fase * 2 * PI) : 0.f, t = relogio + float(id) * 1.7f;
  if (p == DUAS_MAOS && trabalhando) { const float s = std::sin(t * 3.6f); bD.x += s * 0.34f; bE.x += s * 0.10f; cD.x += s * 0.10f; }
  else if (p == TOCAR && trabalhando) { bD.y += std::sin(t * 11.f) * 0.16f; bE.x += std::sin(t * 1.3f) * 0.05f; }
  else if (p == MAOS_ALTAS || p == MAO_ALTA) { const float s = std::sin(t * 1.5f) * 0.16f; bD.x += s; cD.x += s * 0.5f; bE.x += s; cE.x += s * 0.5f; } // balançam juntas, devagar
  else if (p == PALMAS) { const float s = 0.24f * (0.5f + 0.5f * std::sin(relogio * 8.8f)); bD.x += s; bE.x -= s; }
  else if (p == TECLAS) { bD.y += std::sin(t * 7.f) * 0.07f; bE.y += std::sin(t * 5.3f + 1.f) * 0.07f; bD.x += std::sin(t * 0.9f) * 0.16f; bE.x += std::sin(t * 0.7f) * 0.12f; }
  else if (p == BAQUETAS) { bD.y += 0.35f * std::fabs(std::sin(relogio * 8.8f)); bE.y += 0.35f * std::fabs(std::sin(relogio * 4.4f)); bD.x += 0.2f * std::sin(relogio * 2.2f); }
  else if (p == REMAR) { cD.z = cE.z = 0.18f + 0.52f * remada; cD.x -= 0.10f * (1.f - remada); cE.x += 0.10f * (1.f - remada); }
  else if (p == APOIO) bD.z += passo * 0.22f;
  else if (p == PESO || p == PESOS) { cD.z += passo * 0.10f; bD.z += passo * 0.10f; cE.z -= passo * 0.10f; bE.z -= passo * 0.10f; }
  if (j.d) { constexpr Vector3 R{-0.70710678f, -0.70710678f, 0}; rot[MAO_D - 2] = QuaternionFromVector3ToVector3(R, Vector3Normalize(cD)); rot[MAO_D - 1] = rot[MAO_D] = QuaternionFromVector3ToVector3(R, Vector3Normalize(bD)); }
  if (j.e) { constexpr Vector3 R{0.70710678f, -0.70710678f, 0}; rot[MAO_D - 6] = QuaternionFromVector3ToVector3(R, Vector3Normalize(cE)); rot[MAO_D - 5] = rot[MAO_D - 4] = QuaternionFromVector3ToVector3(R, Vector3Normalize(bE)); }
}

/**
 * Pose de quem está na água, misturada por `k` à do clipe. `corre` = 0: em pé, boiando, com os braços abrindo e fechando à flor da água e as
 * pernas pedalando; 1: deitado de frente, em nado crawl (uma braçada completa por volta de `fase`). `fundo` = m que os pés estão abaixo da
 * superfície e `e` = escala da pessoa: deitado, o quadril sobe até perto da superfície.
 */
void Multidao::nadar(float k, float corre, float fase, float fundo, float e) {
  const auto X = [](float a) { return QuaternionFromAxisAngle({1, 0, 0}, a); };
  const auto mistura = [&](int b, const Quaternion &q) { rot[b] = QuaternionSlerp(rot[b], q, k); };
  const float w = fase * 2 * PI, deita = 0.16f + 1.12f * corre;
  const Quaternion rola = QuaternionFromAxisAngle({0, 1, 0}, 0.34f * corre * std::sin(w)), corpo = QuaternionMultiply(X(deita), rola);
  for (int b = 0; b < COXA_E; ++b) if (b != PESCOCO && b != CABECA && !(b >= BRACO_E && b < BRACO_E + 3) && !(b >= BRACO_D && b < BRACO_D + 3)) mistura(b, corpo);
  mistura(PESCOCO, X(deita * 0.72f)); mistura(CABECA, X(deita * 0.36f)); // o rosto fica fora da água, olhando para a frente
  for (int s = 0; s < 2; ++s) {
    const float l = s ? -1.f : 1.f, a = w + (s ? PI : 0.f), sa = std::sin(a), ca = std::cos(a), volta = std::max(0.f, -sa); // a = 0: braço esticado à frente; puxa por baixo e volta por cima
    const float a2 = a + 1.25f * volta + 0.30f * std::max(0.f, sa);
    const float t = w * 0.5f, abre = 0.5f + 0.5f * std::sin(t);
    const Vector3 repouso = Vector3Normalize({l, -1.f, 0});
    const auto gira = [&](Vector3 boia, Vector3 crawl) { return QuaternionSlerp(QuaternionMultiply(X(0.16f), QuaternionFromVector3ToVector3(repouso, Vector3Normalize(boia))), QuaternionMultiply(corpo, QuaternionFromVector3ToVector3(repouso, Vector3Normalize(crawl))), corre); };
    const int o = s ? BRACO_D : BRACO_E;
    mistura(o, gira({l * 0.80f, -0.42f, 0.42f}, {l * (0.22f + 0.30f * volta), ca, sa}));
    const Quaternion ante = gira({l * (0.75f - 1.05f * abre), 0.02f, 0.75f}, {l * 0.06f, std::cos(a2), std::sin(a2)}); mistura(o + 1, ante); mistura(o + 2, ante);
    const float pe = std::sin(w * 3.f + (s ? PI : 0.f)), pedal = std::sin(t * 1.6f + (s ? PI : 0.f)); const int p = s ? COXA_D : COXA_E;
    const float coxa = (deita + 0.10f + 0.20f * pe) * corre + (-0.55f + 0.45f * pedal) * (1 - corre), canela = (deita + 0.26f + 0.24f * std::sin(w * 3.f + (s ? PI : 0.f) - 0.9f)) * corre + (0.35f + 0.45f * pedal) * (1 - corre);
    mistura(p, X(coxa)); mistura(p + 1, X(canela)); mistura(p + 2, X(canela + 0.7f * corre));
  }
  const float alto = (fundo + 0.01f + 0.025f * std::sin(w * 2.f)) / e; pos[0].y += (alto - pos[0].y) * corre * k; pos[0].y += 0.03f * std::sin(w * 0.5f) * (1 - corre) * k;
}

void Multidao::desenhar(int t, Clipe c, float fase, float x, float y, float z, float yaw, int id, float inclina) {
  if (t < 0 || t >= n) return;
  Model &m = mod[t];
  const int g = mulher[t];
  if (id != ID_JOGADOR && !assento && c != SENTAR && c != ENTRAR && c != CAIR && c != DEITAR && nFirme < int(firme.size()) && std::fabs(x - eu.x) + std::fabs(z - eu.z) < 2.5f && std::fabs(y - eu.y) < 1.2f) firme[std::size_t(nFirme++)] = {x, y, z};
  const Transform *rep = m.skeleton.bindPose;
  const float dx = x - olho.x, dy = y + 1.f - olho.y, dz = z - olho.z, d2 = dx * dx + dy * dy + dz * dz;
  const bool perto = d2 < detalheAte * detalheAte;
  if (id != ID_JOGADOR && dx * dx + dz * dz < 0.42f * 0.42f && std::fabs(dy) < 1.1f) return; // colado na lente: mostraria o rosto por dentro
  fase = umaVez(c) ? std::clamp(fase, 0.f, 1.f) : fase - std::floor(fase);
  Mem *e = id >= 0 && id < MAX_ID ? &mem[id] : nullptr;
  float molha = agua && !assento && c != SENTAR && c != ENTRAR ? agua(aguaUd, x, y, z) : 0.f; // m dentro da água
  if (e && (e->agua < 0 || std::fabs(e->x - x) + std::fabs(e->z - z) > 3.f)) e->agua = molha; // acabou de aparecer: já na altura certa
  if (e) { e->agua += (molha - e->agua) * std::min(1.f, dtQuadro * 5.f); if (molha <= 0 && e->agua < 0.02f) e->agua = 0; molha = e->agua; }
  const float nado = std::clamp((molha - 0.85f) * 5.f, 0.f, 1.f); y -= molha;
  amostra(anims[g][clipe[g][c]], fase, rot, pos[0]);
  pos[0].y -= chaoClipe[g][c];
  const unsigned meu = std::exchange(jeito, 0u); vestir(meu, g == 1);
  if (meu && !assento && (c == ANDAR || c == CORRER || c == FUGIR || c == PARADO || c == ESPERA || c == CONVERSAR)) andarProprio(meu, c, 1.f);
  if (perto && !assento && chute < 0) gesticular(meu ? meu : unsigned(std::max(id, 0)) + 1u, c, fase);
  const float guarda = abrir(e, t, c, id, x, z);
  const bool livreBraco = c == ANDAR || c == PARADO || c == ESPERA || c == OLHAR || c == VIRAR;
  const int segura = pega != NADA ? (livreBraco || (c == SENTAR && pega >= MAOS_JUNTAS) ? pega : int(NADA)) : !livreBraco ? int(NADA) : guarda > 0.42f ? int(SOMBRINHA) : guarda > 0 ? int(NA_BOLSA) : id >= ID_PEDESTRE && id < ID_ELENCO && !leva(id) && id % 2 && molhando(id) && c == ANDAR ? int(PROTEGE) : int(NADA);
  if (segura != NADA) posarBracos(segura, c == ANDAR, fase, id);
  pega = NADA; const float baixa = cabisbaixo; const bool ajoelhado = joelhos; cabisbaixo = 0; joelhos = false;
  if (baixa != 0) { const Quaternion qb = QuaternionFromAxisAngle({1, 0, 0}, baixa); rot[PESCOCO] = QuaternionMultiply(QuaternionFromAxisAngle({1, 0, 0}, baixa * 0.5f), rot[PESCOCO]); rot[CABECA] = QuaternionMultiply(qb, rot[CABECA]); }
  if (ajoelhado) { // coxas de pé, canelas deitadas para trás e o quadril desce a altura do joelho
    for (const int k : {COXA_E, COXA_D}) { rot[k + 1] = QuaternionMultiply(QuaternionFromAxisAngle({1, 0, 0}, 1.52f), rot[k + 1]); rot[k + 2] = QuaternionMultiply(QuaternionFromAxisAngle({1, 0, 0}, 2.5f), rot[k + 2]); }
    pos[0].y -= rep[COXA_D + 1].translation.y - 0.07f;
  }
  if (chute >= 0) { // recolhe o joelho, estica a perna para a frente e volta
    const float u = std::min(1.f, chute), sobe = std::sin(u * PI), dobra = std::clamp(1.f - std::fabs(u - 0.18f) * 5.f, 0.f, 1.f) + 0.5f * std::max(0.f, u - 0.7f);
    const Quaternion qc = QuaternionFromAxisAngle({1, 0, 0}, -1.35f * sobe - 0.25f * dobra), qj = QuaternionFromAxisAngle({1, 0, 0}, -1.35f * sobe + 1.25f * dobra);
    rot[COXA_D] = QuaternionMultiply(qc, rot[COXA_D]); rot[COXA_D + 1] = QuaternionMultiply(qj, rot[COXA_D + 1]); rot[COXA_D + 2] = QuaternionMultiply(qj, rot[COXA_D + 2]);
    inclina = -0.22f * sobe; chute = -1;
  }
  if (estica >= 0) { // a mão sai do corpo, chega ao balcão, para um instante e volta
    const float u = std::min(1.f, estica), k = std::clamp(std::min(u, 1.f - u) * 3.2f, 0.f, 1.f), q = k * k * (3 - 2 * k); const Vector3 rep45 = Vector3Normalize({-1, -1, 0});
    rot[BRACO_D] = QuaternionSlerp(rot[BRACO_D], QuaternionFromVector3ToVector3(rep45, Vector3Normalize({-0.16f, -0.52f, 0.84f})), q);
    const Quaternion ante = QuaternionFromVector3ToVector3(rep45, Vector3Normalize({0.05f, 0.06f, 1.f})); rot[BRACO_D + 1] = QuaternionSlerp(rot[BRACO_D + 1], ante, q); rot[MAO_D] = QuaternionSlerp(rot[MAO_D], ante, q);
    inclina += 0.16f * q; estica = -1;
  }
  const bool pedalando = pedala >= 0;
  if (pedalando) { // cada pé segue o seu pedal: a coxa e a canela são achadas pelo triângulo quadril–joelho–tornozelo
    const Vector3 banco = ModelosCarro::banco(CarType::BICICLETA); const float inv1 = 1.f / escala[t];
    for (int s = 0; s < 2; ++s) {
      const int k = s ? COXA_D : COXA_E; const float a = pedala + (s ? 0.f : PI), l1 = Vector3Distance(rep[k].translation, rep[k + 1].translation), l2 = Vector3Distance(rep[k + 1].translation, rep[k + 2].translation);
      const Vector3 q = Vector3RotateByQuaternion(Vector3Subtract(rep[k].translation, rep[0].translation), rot[0]); // articulação da coxa a partir do quadril
      const float y1 = (ModelosCarro::PEDAL.y + ModelosCarro::BRACO_PEDAL * std::cos(a) + 0.10f - banco.y) * inv1 - q.y, z1 = (ModelosCarro::PEDAL.z + ModelosCarro::BRACO_PEDAL * std::sin(a) - 0.09f - banco.z) * inv1 - q.z;
      const float d = std::clamp(std::hypot(y1, z1), std::fabs(l1 - l2) + 0.02f, l1 + l2 - 0.004f), rumo = std::atan2(z1, -y1), coxa = rumo + std::acos(std::clamp((l1 * l1 + d * d - l2 * l2) / (2 * l1 * d), -1.f, 1.f));
      const float canela = std::atan2(std::sin(rumo) * d - std::sin(coxa) * l1, std::cos(rumo) * d - std::cos(coxa) * l1);
      rot[k] = QuaternionFromAxisAngle({1, 0, 0}, -coxa); rot[k + 1] = QuaternionFromAxisAngle({1, 0, 0}, -canela); rot[k + 2] = QuaternionFromAxisAngle({1, 0, 0}, 0.16f + 0.14f * std::sin(a));
    }
    pedala = -1;
  }
  const bool aCavalo = std::exchange(montaria, false);
  if (aCavalo) for (const int k : {COXA_E, COXA_D}) { // coxa para a frente e para fora, canela caindo junto da barriga do cavalo
    const float l = rep[k].translation.x > 0 ? 1.f : -1.f; const Quaternion abre = QuaternionFromAxisAngle({0, 0, 1}, 0.50f * l), fecha = QuaternionFromAxisAngle({0, 0, 1}, 0.06f * l);
    rot[k] = QuaternionMultiply(abre, QuaternionFromAxisAngle({1, 0, 0}, -0.85f)); rot[k + 1] = QuaternionMultiply(fecha, QuaternionFromAxisAngle({1, 0, 0}, 0.16f)); rot[k + 2] = QuaternionFromAxisAngle({1, 0, 0}, -0.08f);
  }
  // Tudo que mistura poses trabalha com a rotação de cada osso EM RELAÇÃO AO PAI: misturar rotações globais dobra cotovelo e joelho ao contrário
  Quaternion loc[OSSOS]; loc[0] = rot[0];
  for (int b = 1; b < OSSOS; ++b) loc[b] = QuaternionMultiply(inv(rot[PAI[b]]), rot[b]);
  if (e) {
    if (std::fabs(e->x - x) + std::fabs(e->z - z) > 3.f || e->tipo != t) { *e = Mem{}; e->tipo = t; e->agua = molha; e->guarda = guarda; } // outra pessoa na mesma vaga (ou teleporte)
    else if (e->c != c || e->pega != segura) {
      // Troca de clipe: guarda a diferença entre a pose que está na tela e a do clipe novo, e a diferença some aos poucos. O clipe novo já
      // toca inteiro por baixo; se outra troca vier no meio, parte-se de novo do que está na tela. Nunca há dois clipes disputando os ossos.
      for (int b = 0; b < OSSOS; ++b) e->dif[b] = curto(QuaternionMultiply(e->vista[b], inv(loc[b])));
      e->difQuadril = Vector3Subtract(e->vistaQuadril, pos[0]); e->mist = 0; e->dura = e->c == N_CLIPES ? 0.7f : MISTURA; // N_CLIPES: vinha do corpo solto
    }
    e->x = x; e->z = z; e->c = c; e->pega = segura;
    if (e->mist < 1) {
      e->mist = std::min(1.f, e->mist + dtQuadro / e->dura);
      const float k = 1.f - e->mist * e->mist * (3 - 2 * e->mist);
      for (int b = 0; b < OSSOS; ++b) loc[b] = QuaternionNormalize(QuaternionMultiply(QuaternionSlerp({0, 0, 0, 1}, e->dif[b], k), loc[b]));
      pos[0] = Vector3Add(pos[0], Vector3Scale(e->difQuadril, k));
    }
  }
  limitar(rep, loc);
  if (e) { std::copy_n(loc, OSSOS, e->vista); e->vistaQuadril = pos[0]; }
  rot[0] = loc[0];
  for (int b = 1; b < OSSOS; ++b) rot[b] = QuaternionMultiply(rot[PAI[b]], loc[b]);
  if (inclina != 0) for (int b = 1; b < COXA_E; ++b) rot[b] = QuaternionMultiply(QuaternionFromAxisAngle({1, 0, 0}, inclina), rot[b]); // corpo à frente (disparada, ladeira)
  if (const float tomba = assento || nado > 0 ? 0.f : curva(e, c, yaw); std::fabs(tomba) > 1e-3f) for (int b = 1; b < COXA_E; ++b) rot[b] = QuaternionMultiply(QuaternionFromAxisAngle({0, 0, 1}, -tomba), rot[b]); // deita para dentro da curva
  if (nado > 0) {
    const float quer = c == ANDAR ? 0.86f : c == CORRER || c == FUGIR ? 1.f : 0.f; float corre = quer, volta = relogio * 0.8f;
    if (e) { e->nada += (quer - e->nada) * std::min(1.f, dtQuadro * 4.f); corre = e->nada; e->braco += dtQuadro * (0.55f + (c == ANDAR ? 0.f : quer * 0.45f)); e->braco -= 100.f * std::floor(e->braco * 0.01f); volta = e->braco; }
    nadar(nado, corre, volta, molha, escala[t]);
  }
  // cabeça: acompanha o jogador que passa perto; sem ninguém, passeia devagar. Nos clipes que já usam a cabeça ela volta ao lugar aos poucos
  if (perto) {
    constexpr float MAX_CABECA = 0.95f; // rad (~55 graus), dividido entre peito alto, pescoço e cabeça
    const bool livre = c != DEITAR && c != TELEFONE && c != ENTRAR && c != OLHAR && c != LUTAR && c != LEVANTAR;
    static float semMemoria; // figurante: a cabeça depende só da distância
    float &cab = e ? e->cabeca : semMemoria;
    float quer = livre ? 0.16f * std::sin(relogio * 0.53f + (e ? float(id) * 2.1f : x + z)) : 0.f;
    const float ax = atencao.x - x, az = atencao.z - z, da = ax * ax + az * az;
    if (livre && id != ID_JOGADOR && da < 36.f && da > 0.2f && std::fabs(atencao.y - y) < 4.f) { const float r = difAng(std::atan2(ax, az) - yaw); if (std::fabs(r) < 1.75f) quer = std::clamp(r, -MAX_CABECA, MAX_CABECA); }
    if (e) cab += (quer - cab) * std::min(1.f, dtQuadro * 4.5f); else cab = quer * std::clamp((6.f - std::sqrt(da)) * 0.7f, 0.15f, 1.f);
    rot[PESCOCO] = QuaternionMultiply(QuaternionFromAxisAngle({0, 1, 0}, cab * 0.5f), rot[PESCOCO]);
    rot[CABECA] = QuaternionMultiply(QuaternionFromAxisAngle({0, 1, 0}, cab), rot[CABECA]);
  }
  encadear(rep);
  if (perto && chao) {
    const float quer = c != SENTAR && c != DEITAR && c != CAIR && c != ENTRAR && c != DIRIGIR && c != PILOTAR && c != PULAR && !ajoelhado && molha <= 0 && (c != LEVANTAR || fase > 0.6f) ? 1.f : 0.f;
    float ik = quer;
    if (e) ik = e->ik = e->ik < 0 ? quer : e->ik + std::clamp(quer - e->ik, -dtQuadro / MISTURA, dtQuadro / MISTURA);
    if (ik > 0) pesNoChao(rep, x, z, yaw, escala[t], ik);
  }
  for (int b = 0; b < OSSOS; ++b) matrizes[b] = daPose(rot[b], pos[b], rep[b].translation);
  auxiliares(rep);
  if (meu && std::fabs(largura - 1.f) < 1e-3f) largura = 0.95f + 0.11f * float((meu * 40503u >> 9) & 63u) / 63.f; // uns mais magros, outros mais cheios
  const float lg = std::exchange(largura, 1.f); const Matrix tam = MatrixScale(escala[t] * lg, escala[t], escala[t] * lg);
  // no banco, o quadril da pose vai exatamente para a origem do assento (vale para qualquer altura de pessoa)
  const Matrix corpo = assento ? MatrixMultiply(MatrixMultiply(MatrixTranslate(-pos[0].x, -pos[0].y, -pos[0].z), tam), *assento)
                               : MatrixMultiply(MatrixMultiply(tam, MatrixRotateY(yaw)), MatrixTranslate(x, y, z));
  enviar(t, perto, corpo); ultimo = corpo;
  if (c == PILOTAR && !pedalando && !aCavalo) { // capacete preso à cabeça
    fim();
    DrawMesh(capacete, matFone, MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixTranslate(0, 0.105f, 0.02f), QuaternionToMatrix(rot[CABECA])), MatrixTranslate(pos[CABECA].x, pos[CABECA].y, pos[CABECA].z)), corpo));
    comecar();
  }
  if (guarda > 0.14f && !assento) sombrinhaNaMao(guarda, id, corpo);
  if (perto && (c == TELEFONE || c == LIGACAO) && (!e || e->mist > 0.6f)) { // aparelho na palma da mão direita
    fim();
    constexpr float R = 0.70710678f; // repouso: braço a 45°; y = ao longo da mão, z = para fora da palma
    const Matrix naMao{R, -R, 0, -0.07f, -R, -R, 0, -0.085f, 0, 0, -1, 0.012f, 0, 0, 0, 1};
    DrawMesh(fone, matFone, MatrixMultiply(MatrixMultiply(naMao, MatrixMultiply(QuaternionToMatrix(rot[MAO_D]), MatrixTranslate(pos[MAO_D].x, pos[MAO_D].y, pos[MAO_D].z))), corpo));
    comecar();
  }
}

void Multidao::desenharNoBanco(int t, Clipe c, float fase, const Matrix &base, int id) {
  assento = &base;
  desenhar(t, c, fase, base.m12, base.m13 - 0.6f, base.m14, std::atan2(base.m8, base.m10), id);
  assento = nullptr;
}
