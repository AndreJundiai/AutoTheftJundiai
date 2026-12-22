#include "render/Multidao.hpp"
#include "render/MeshData.hpp"
#include "render/ModeloGltf.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace {
// nomes dos clipes em anim_h.glb e anim_m.glb
constexpr const char *NOME[Multidao::N_CLIPES] = {"parado", "andar", "correr", "acenar", "sentar", "apontar", "comemorar", "empurrar", "pular", "torcer",
                                                    "conversar", "telefone", "ligacao", "olhar", "espera", "virar", "cair", "pousar", "entrar", "reagir", "fugir", "deitar", "dirigir"};
constexpr int PAI[19] = {-1, 0, 1, 2, 3, 2, 5, 6, 7, 2, 9, 10, 11, 0, 13, 14, 0, 16, 17}; // esqueleto comum (tools/blender/humano.py)
constexpr int PESCOCO = 3, CABECA = 4, MAO_D = 12, COXA_E = 13, COXA_D = 16;
float difAng(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
Quaternion misto(Quaternion a, Quaternion b, float t) { return QuaternionNlerp(a, a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? Quaternion{-b.x, -b.y, -b.z, -b.w} : b, t); }
}

bool Multidao::load(const char *pasta, const Fog::State &f) {
  fog = &f;
  const std::string dir = std::string(pasta) + "/";
  char *lista = LoadFileText((dir + "pessoas.txt").c_str());
  if (!lista) { TraceLog(LOG_WARNING, "ATJ: pessoas: lista %spessoas.txt não encontrada", dir.c_str()); return false; }

  // tabela de locs do shader do mundo + os atributos de osso (mesmo programa: os uniforms de luz e névoa valem)
  locsSkin = static_cast<int *>(MemAlloc(RL_MAX_SHADER_LOCATIONS * sizeof(int)));
  std::memcpy(locsSkin, f.sh.locs, RL_MAX_SHADER_LOCATIONS * sizeof(int));
  locsSkin[SHADER_LOC_VERTEX_BONEIDS] = f.locBoneIds;
  locsSkin[SHADER_LOC_VERTEX_BONEWEIGHTS] = f.locBoneWeights;
  locsSkin[SHADER_LOC_MATRIX_BONETRANSFORMS] = f.locBoneMatrices;
  skin = Shader{f.sh.id, locsSkin};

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
          if (t.id != rlGetTextureIdDefault()) { GenTextureMipmaps(&t); SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR); }
        }
        mod[n] = m;
        mulher[n] = g == 'm' || g == 'M';
        escala[n] = alt;
        std::snprintf(nomes[n], sizeof nomes[n], "%.*s", int(std::strcspn(arq, ".")), arq);
        if (std::strncmp(arq, "multidao", 8) == 0) fig[nFig++] = n;
        ++n;
      } else {
        TraceLog(LOG_WARNING, "ATJ: pessoas: %s não serve (esperava 2 malhas e 19 ossos)", caminho.c_str());
        if (m.meshCount > 0) UnloadModel(m);
      }
    }
    if (!fimLinha) break;
    p = fimLinha + 1;
  }
  UnloadFileText(lista);
  for (int g = 0; g < 2; ++g) {
    anims[g] = LoadModelAnimations((dir + (g ? "anim_m.glb" : "anim_h.glb")).c_str(), &animCount[g]);
    for (int c = 0; c < N_CLIPES; ++c) {
      clipe[g][c] = 0;
      for (int a = 0; a < animCount[g]; ++a) if (std::strstr(anims[g][a].name, NOME[c])) { clipe[g][c] = a; break; }
    }
  }
  if (n == 0 || animCount[0] == 0 || animCount[1] == 0) { unload(); return false; }
  for (int g = 0; g < 2; ++g) for (Clipe c : {ANDAR, CORRER, FUGIR}) medirPassada(g, c);
  { // telefone na mão: aparelho escuro com a tela acesa
    MeshData m; const Vector3 h{0.036f, 0.075f, 0.005f};
    const Vector3 p[8] = {{-h.x, -h.y, -h.z}, {h.x, -h.y, -h.z}, {h.x, h.y, -h.z}, {-h.x, h.y, -h.z}, {-h.x, -h.y, h.z}, {h.x, -h.y, h.z}, {h.x, h.y, h.z}, {-h.x, h.y, h.z}};
    constexpr int F[6][4] = {{4, 5, 6, 7}, {1, 0, 3, 2}, {5, 1, 2, 6}, {0, 4, 7, 3}, {7, 6, 2, 3}, {0, 1, 5, 4}};
    for (int f = 0; f < 6; ++f) m.quadOut(p[F[f][0]], p[F[f][1]], p[F[f][2]], p[F[f][3]], f == 0 ? Color{120, 170, 220, 255} : Color{24, 25, 30, 255}, {0, 0, 0});
    fone = m.upload(); matFone = LoadMaterialDefault(); matFone.shader = f.sh;
  }
  int nm = 0;
  for (int t = 0; t < n; ++t) nm += mulher[t];
  TraceLog(LOG_INFO, "ATJ: pessoas da rua: %d modelos (%d mulheres), %d animações, esqueleto na GPU", n, nm, animCount[0]);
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
  if (fone.vertexCount) { UnloadMesh(fone); matFone.shader = Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()}; UnloadMaterial(matFone); fone = Mesh{}; }
  if (locsSkin) MemFree(locsSkin);
  locsSkin = nullptr;
}

int Multidao::tipo(int variante, int genero) const {
  if (n == 0) return -1;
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

void Multidao::comecar() const {
  const float um = 1.f;
  SetShaderValue(fog->sh, fog->locSkin, &um, SHADER_UNIFORM_FLOAT);
}

void Multidao::fim() const {
  const float zero = 0.f;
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

/** Quanto o corpo anda por ciclo: velocidade do pé para trás enquanto está apoiado (os clipes são "no lugar"). */
void Multidao::medirPassada(int g, Clipe c) {
  passo[g][c] = c == ANDAR ? 1.4f : 2.4f;
  const ModelAnimation &a = anims[g][clipe[g][c]];
  if (a.keyframeCount < 8) return;
  float soma = 0; int k = 0;
  for (int pe : {COXA_E + 2, COXA_D + 2}) {
    float mn = 1e9f;
    for (int f = 0; f < a.keyframeCount; ++f) mn = std::min(mn, a.keyframePoses[f][pe].translation.y);
    for (int f = 0; f + 1 < a.keyframeCount; ++f) {
      const Vector3 p = a.keyframePoses[f][pe].translation, q = a.keyframePoses[f + 1][pe].translation;
      if (std::max(p.y, q.y) < mn + 0.025f && q.z < p.z) { soma += (p.z - q.z) * float(a.keyframeCount - 1); ++k; }
    }
  }
  if (k > 0) passo[g][c] = std::clamp(soma / float(k), 0.6f, 4.f);
  TraceLog(LOG_INFO, "ATJ: passada %s (%s): %.2f m por ciclo", NOME[c], g ? "m" : "h", double(passo[g][c]));
}

/** Posição das juntas a partir das rotações: os ossos nunca esticam na mistura entre dois clipes. */
void Multidao::encadear(const Transform *rep) {
  for (int b = 1; b < OSSOS; ++b) pos[b] = Vector3Add(pos[PAI[b]], Vector3RotateByQuaternion(Vector3Subtract(rep[b].translation, rep[PAI[b]].translation), rot[PAI[b]]));
}

/** IK de duas barras nas pernas: cada pé vai à altura do terreno embaixo dele e acompanha a inclinação. */
void Multidao::pesNoChao(const Transform *rep, float x, float z, float yaw, float esc) {
  constexpr float LIMITE = 0.38f; // m: desnível maior que isso é muro ou buraco, não ladeira
  const float s = std::sin(yaw), c = std::cos(yaw), h0 = chao(chaoUd, x, z);
  float alvo[2]; Vector3 tornozelo[2];
  const int coxa[2] = {COXA_E, COXA_D};
  for (int k = 0; k < 2; ++k) {
    const Vector3 p = tornozelo[k] = pos[coxa[k] + 2];
    alvo[k] = std::clamp(chao(chaoUd, x + (p.x * c + p.z * s) * esc, z + (p.z * c - p.x * s) * esc) - h0, -LIMITE, LIMITE) / esc;
  }
  if (std::fabs(alvo[0]) < 0.006f && std::fabs(alvo[1]) < 0.006f) return; // plano
  const float subida = std::atan2(chao(chaoUd, x + s * 0.3f, z + c * 0.3f) - chao(chaoUd, x - s * 0.3f, z - c * 0.3f), 0.6f);
  const float desce = std::min(0.f, std::min(alvo[0], alvo[1])); // o quadril acompanha o pé mais baixo
  pos[0].y += desce;
  encadear(rep);
  const Quaternion pePlano = QuaternionFromAxisAngle({1, 0, 0}, -subida);
  for (int k = 0; k < 2; ++k) {
    const int i = coxa[k];
    const Vector3 q = pos[i], joelho = pos[i + 1], velho = pos[i + 2];
    const Vector3 T{tornozelo[k].x, tornozelo[k].y + alvo[k], tornozelo[k].z};
    const float a = Vector3Distance(q, joelho), b = Vector3Distance(joelho, velho);
    Vector3 v = Vector3Subtract(T, q); const float d0 = Vector3Length(v), d = std::clamp(d0, std::fabs(a - b) + 0.02f, (a + b) * 0.998f);
    v = Vector3Scale(v, 1.f / std::max(d0, 1e-4f));
    Vector3 polo = Vector3Add(Vector3Subtract(joelho, q), {0, 0, 0.05f}); // o joelho continua para onde já apontava
    polo = Vector3Normalize(Vector3Subtract(polo, Vector3Scale(v, Vector3DotProduct(polo, v))));
    const float cs = std::clamp((a * a + d * d - b * b) / (2 * a * d), -1.f, 1.f);
    const Vector3 u = Vector3Add(Vector3Scale(v, cs), Vector3Scale(polo, std::sqrt(1 - cs * cs))), novoJ = Vector3Add(q, Vector3Scale(u, a)), novoT = Vector3Add(q, Vector3Scale(v, d));
    rot[i] = QuaternionMultiply(QuaternionFromVector3ToVector3(Vector3Normalize(Vector3Subtract(joelho, q)), u), rot[i]);
    rot[i + 1] = QuaternionMultiply(QuaternionFromVector3ToVector3(Vector3Normalize(Vector3Subtract(velho, joelho)), Vector3Normalize(Vector3Subtract(novoT, novoJ))), rot[i + 1]);
    rot[i + 2] = QuaternionMultiply(pePlano, rot[i + 2]);
  }
  encadear(rep);
}

void Multidao::desenhar(int t, Clipe c, float fase, float x, float y, float z, float yaw, int id, float inclina) {
  if (t < 0 || t >= n) return;
  Model &m = mod[t];
  const int g = mulher[t];
  const Transform *rep = m.skeleton.bindPose;
  const float dx = x - olho.x, dy = y + 1.f - olho.y, dz = z - olho.z, d2 = dx * dx + dy * dy + dz * dz;
  const bool perto = d2 < detalheAte * detalheAte;
  fase = umaVez(c) ? std::clamp(fase, 0.f, 1.f) : fase - std::floor(fase);
  Mem *e = id >= 0 && id < MAX_ID ? &mem[id] : nullptr;
  amostra(anims[g][clipe[g][c]], fase, rot, pos[0]);
  if (e) {
    if (std::fabs(e->x - x) + std::fabs(e->z - z) > 3.f) { *e = Mem{}; e->c = c; } // outra pessoa na mesma vaga (ou teleporte)
    if (e->c != c) { // troca de clipe: o antigo continua andando enquanto some
      const bool locomocao = (e->c == ANDAR || e->c == CORRER || e->c == FUGIR) && (c == ANDAR || c == CORRER || c == FUGIR);
      e->ant = e->c; e->faseAnt = locomocao ? fase : e->fase; e->c = c; e->mist = 0;
    }
    e->x = x; e->z = z; e->fase = fase;
    if (e->mist < 1) {
      e->mist = std::min(1.f, e->mist + dtQuadro / MISTURA);
      e->faseAnt += dtQuadro / duracao(e->ant);
      if (umaVez(e->ant)) e->faseAnt = std::min(e->faseAnt, 1.f); else e->faseAnt -= std::floor(e->faseAnt);
      Quaternion r[OSSOS]; Vector3 q;
      amostra(anims[g][clipe[g][e->ant]], e->faseAnt, r, q);
      const float k = e->mist * e->mist * (3 - 2 * e->mist);
      for (int b = 0; b < OSSOS; ++b) rot[b] = misto(r[b], rot[b], k);
      pos[0] = Vector3Lerp(q, pos[0], k);
    }
  }
  if (inclina != 0) for (int b : {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}) rot[b] = QuaternionMultiply(QuaternionFromAxisAngle({1, 0, 0}, inclina), rot[b]); // corpo à frente (disparada, ladeira)
  // cabeça: acompanha o jogador que passa perto; sem ninguém, passeia devagar
  if (perto && c != DEITAR && c != TELEFONE && c != ENTRAR) {
    static float semMemoria; // figurante: a cabeça depende só da distância
    float &cab = e ? e->cabeca : semMemoria;
    float quer = 0.16f * std::sin(relogio * 0.53f + (e ? float(id) * 2.1f : x + z));
    const float ax = atencao.x - x, az = atencao.z - z, da = ax * ax + az * az;
    if (id != ID_JOGADOR && da < 36.f && da > 0.2f && std::fabs(atencao.y - y) < 4.f) { const float r = difAng(std::atan2(ax, az) - yaw); if (std::fabs(r) < 1.75f) quer = std::clamp(r, -1.15f, 1.15f); }
    if (e) cab += (quer - cab) * std::min(1.f, dtQuadro * 4.5f); else cab = quer * std::clamp((6.f - std::sqrt(da)) * 0.7f, 0.15f, 1.f);
    rot[PESCOCO] = QuaternionMultiply(QuaternionFromAxisAngle({0, 1, 0}, cab * 0.35f), rot[PESCOCO]);
    rot[CABECA] = QuaternionMultiply(QuaternionFromAxisAngle({0, 1, 0}, cab), rot[CABECA]);
  }
  encadear(rep);
  if (perto && chao && c != SENTAR && c != DEITAR && c != CAIR && c != ENTRAR && c != DIRIGIR && c != PULAR) pesNoChao(rep, x, z, yaw, escala[t]);
  // matriz de cada osso: tira a posição de repouso (que não tem rotação), gira e leva para a pose
  for (int b = 0; b < OSSOS; ++b) {
    Matrix k = QuaternionToMatrix(rot[b]);
    const Vector3 j = Vector3RotateByQuaternion(rep[b].translation, rot[b]);
    k.m12 = pos[b].x - j.x; k.m13 = pos[b].y - j.y; k.m14 = pos[b].z - j.z;
    m.boneMatrices[b] = k;
  }
  const Matrix corpo = MatrixMultiply(MatrixMultiply(MatrixScale(escala[t], escala[t], escala[t]), MatrixRotateY(yaw)), MatrixTranslate(x, y, z));
  const int malha = perto ? 0 : 1;
  rlEnableShader(skin.id);
  rlSetUniformMatrices(skin.locs[SHADER_LOC_MATRIX_BONETRANSFORMS], m.boneMatrices, m.skeleton.boneCount);
  DrawMesh(m.meshes[malha], m.materials[m.meshMaterial[malha]], corpo);
  if (perto && (c == TELEFONE || c == LIGACAO) && (!e || e->mist > 0.6f)) { // aparelho na palma da mão direita
    fim();
    constexpr float R = 0.70710678f; // repouso: braço a 45°; y = ao longo da mão, z = para fora da palma
    const Matrix naMao{R, -R, 0, -0.07f, -R, -R, 0, -0.085f, 0, 0, -1, 0.012f, 0, 0, 0, 1};
    DrawMesh(fone, matFone, MatrixMultiply(MatrixMultiply(naMao, MatrixMultiply(QuaternionToMatrix(rot[MAO_D]), MatrixTranslate(pos[MAO_D].x, pos[MAO_D].y, pos[MAO_D].z))), corpo));
    comecar();
  }
}
