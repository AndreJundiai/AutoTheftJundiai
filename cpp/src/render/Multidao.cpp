#include "render/Multidao.hpp"
#include "render/ModeloGltf.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace {
// nomes dos clipes no pacote (em português) — e a ordem do catálogo, se o nome não vier no arquivo
constexpr const char *NOME[Multidao::N_CLIPES] = {"parado", "andar", "correr", "acenar", "sentar", "apontar", "comemorar", "empurrar", "pular", "torcer"};
constexpr int ORDEM[Multidao::N_CLIPES] = {0, 1, 2, 5, 7, 6, 8, 4, 3, 9};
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
    if (p[0] != '#' && std::sscanf(p, "%95s %c", arq, &g) >= 1) {
      const std::string caminho = dir + arq;
      Model m = ModeloGltf::carregar(caminho.c_str());
      if (m.meshCount > 0 && m.boneMatrices != nullptr && m.skeleton.boneCount <= 24) {
        for (int k = 0; k < m.materialCount; ++k) {
          m.materials[k].shader = skin;
          // textura pintada em pixels: filtro "nearest", como o autor pede
          const Texture2D &t = m.materials[k].maps[MATERIAL_MAP_DIFFUSE].texture;
          if (t.id != rlGetTextureIdDefault()) SetTextureFilter(t, TEXTURE_FILTER_POINT);
        }
        if (!anims) anims = LoadModelAnimations(caminho.c_str(), &animCount); // mesmo esqueleto em todos
        mod[n] = m;
        mulher[n] = g == 'm' || g == 'M';
        std::snprintf(nomes[n], sizeof nomes[n], "%.*s", int(std::strcspn(arq, ".")), arq);
        if (std::strncmp(arq, "multidao", 8) == 0) fig[nFig++] = n;
        ++n;
      } else {
        TraceLog(LOG_WARNING, "ATJ: pessoas: %s não serve (sem esqueleto ou mais de 24 ossos)", caminho.c_str());
        if (m.meshCount > 0) UnloadModel(m);
      }
    }
    if (!fimLinha) break;
    p = fimLinha + 1;
  }
  UnloadFileText(lista);
  if (n == 0 || !anims || animCount == 0) { unload(); return false; }

  for (int c = 0; c < N_CLIPES; ++c) {
    clipe[c] = -1;
    for (int a = 0; a < animCount && clipe[c] < 0; ++a)
      if (std::strstr(anims[a].name, NOME[c])) clipe[c] = a;
    if (clipe[c] < 0 && ORDEM[c] < animCount) clipe[c] = ORDEM[c];
  }
  // pré-aquece: o primeiro UpdateModelAnimation de cada modelo acontece aqui, não no meio do jogo
  for (int t = 0; t < n; ++t) UpdateModelAnimation(mod[t], anims[clipe[PARADO] >= 0 ? clipe[PARADO] : 0], 0.f);
  int nm = 0;
  for (int t = 0; t < n; ++t) nm += mulher[t];
  TraceLog(LOG_INFO, "ATJ: pessoas da rua: %d modelos (%d mulheres), %d animações, esqueleto na GPU", n, nm, animCount);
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
  if (anims) UnloadModelAnimations(anims, animCount);
  anims = nullptr; animCount = 0;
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

void Multidao::desenhar(int t, Clipe c, float fase, float x, float y, float z, float yaw, bool deitado) {
  if (t < 0 || t >= n) return;
  Model &m = mod[t];
  const int a = clipe[c] >= 0 ? clipe[c] : clipe[PARADO];
  if (a >= 0 && anims[a].keyframeCount > 1) {
    const float f = fase - std::floor(fase);
    UpdateModelAnimation(m, anims[a], f * float(anims[a].keyframeCount - 1));
  }
  m.transform = deitado ? MatrixMultiply(MatrixMultiply(MatrixRotateX(-PI * 0.5f), MatrixRotateY(yaw)), MatrixTranslate(x, y + 0.15f, z))
                        : MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(x, y, z));
  DrawModel(m, Vector3{0, 0, 0}, 1.f, WHITE);
}
