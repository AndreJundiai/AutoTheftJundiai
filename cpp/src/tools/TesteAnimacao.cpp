// atj --teste-animacao <pasta>: prova contra o "homem elástico". Precisa de tela (xvfb-run num servidor); não usa mapa nem internet.
//  1) A pele que a PLACA deforma é igual à mesma conta feita no processador (pega matriz transposta, osso trocado, peso errado).
//  2) 1, 10, 30 e 50 pessoas, de 12 a 144 quadros por segundo, plano e ladeira, trocando de clipe a toda hora: osso nunca muda de
//     comprimento nem de escala, joelho e cotovelo não dobram ao contrário, o pescoço não passa do limite, nada salta e o pé não afunda.
//  3) O estado de uma pessoa não depende das outras que estão na tela.
#include "render/Fog.hpp"
#include "render/Multidao.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {
using M = Multidao;
constexpr int L = 512;
float subida = 0; // tangente da ladeira do cenário (sobe para +z)
float chaoTeste(void *, float, float z) { return z * subida; }

Vector3 gira(const Matrix &m, Vector3 v) { return {m.m0 * v.x + m.m4 * v.y + m.m8 * v.z, m.m1 * v.x + m.m5 * v.y + m.m9 * v.z, m.m2 * v.x + m.m6 * v.y + m.m10 * v.z}; }
/** Ângulo (graus) entre as rotações de dois ossos. */
float entre(const Matrix &a, const Matrix &b) {
  const float t = a.m0 * b.m0 + a.m1 * b.m1 + a.m2 * b.m2 + a.m4 * b.m4 + a.m5 * b.m5 + a.m6 * b.m6 + a.m8 * b.m8 + a.m9 * b.m9 + a.m10 * b.m10;
  return std::acos(std::clamp((t - 1) * 0.5f, -1.f, 1.f)) * RAD2DEG;
}

struct Pior { float v = 0; char onde[64] = "-"; void ver(float x, const char *clipe, int tipo, int osso) { if (x > v) { v = x; std::snprintf(onde, sizeof onde, "%s, modelo %d, osso %d", clipe, tipo, osso); } } };
struct Medidas { Pior osso, escala, joelho, cotovelo, pescoco, salto, afunda; };

void medir(const M &md, int t, M::Clipe c, Medidas &r, bool comPes) {
  const Matrix *o = md.ossos(t); const char *nome = M::nomeClipe(c);
  for (int b = 0; b < M::OSSOS; ++b) {
    const Matrix &k = o[b];
    const Vector3 x{k.m0, k.m1, k.m2}, y{k.m4, k.m5, k.m6}, z{k.m8, k.m9, k.m10};
    r.escala.ver(std::max({std::fabs(Vector3Length(x) - 1), std::fabs(Vector3Length(y) - 1), std::fabs(Vector3Length(z) - 1), std::fabs(Vector3DotProduct(Vector3CrossProduct(x, y), z) - 1)}), nome, t, b);
    if (const int p = M::pai(b); p >= 0) // a junta tem de estar no mesmo lugar vista pelos dois ossos: se não, o membro esticou
      r.osso.ver(Vector3Distance(Vector3Transform(md.junta(t, b), k), Vector3Transform(md.junta(t, b), o[p])) * 1000, nome, t, b);
  }
  auto dobra = [&](int a, float s) { // ângulo da 2ª barra para o lado proibido (+z do osso de cima é a frente do corpo)
    const Vector3 d = Vector3Normalize(gira(o[a + 1], Vector3Subtract(md.junta(t, a + 2), md.junta(t, a + 1))));
    return -s * std::asin(std::clamp(Vector3DotProduct(d, gira(o[a], {0, 0, 1})), -1.f, 1.f)) * RAD2DEG;
  };
  for (int a : {13, 16}) r.joelho.ver(dobra(a, -1), nome, t, a);
  for (int a : {6, 10}) r.cotovelo.ver(dobra(a, 1), nome, t, a);
  r.pescoco.ver(entre(o[2], o[4]), nome, t, 4);
  if (comPes) { // ponto mais baixo da sola contra o chão da ladeira, no espaço do modelo
    const float e = md.altura(t);
    for (int f : {15, 18}) for (float z : {-0.05f, 0.15f}) {
      const Vector3 q = Vector3Transform({md.junta(t, f).x, 0, md.junta(t, f).z + z}, o[f]);
      r.afunda.ver((q.z * e * subida - q.y * e) * 100, nome, t, f);
    }
  }
}

/** Cópia da malha deformada no processador com as matrizes que o jogo montou. */
Mesh peleNoProcessador(const Mesh &m, const Matrix *o) {
  Mesh r{}; r.vertexCount = m.vertexCount; r.triangleCount = m.triangleCount;
  const auto nv = unsigned(m.vertexCount);
  r.vertices = static_cast<float *>(MemAlloc(nv * 12)); r.normals = static_cast<float *>(MemAlloc(nv * 12)); r.texcoords = static_cast<float *>(MemAlloc(nv * 8));
  r.indices = static_cast<unsigned short *>(MemAlloc(unsigned(m.triangleCount) * 6));
  std::copy_n(m.texcoords, nv * 2, r.texcoords); std::copy_n(m.indices, m.triangleCount * 3, r.indices);
  for (int v = 0; v < m.vertexCount; ++v) {
    Vector3 p{}, n{}; const Vector3 a{m.vertices[v * 3], m.vertices[v * 3 + 1], m.vertices[v * 3 + 2]}, b{m.normals[v * 3], m.normals[v * 3 + 1], m.normals[v * 3 + 2]};
    for (int k = 0; k < 4; ++k) if (const float w = m.boneWeights[v * 4 + k]; w > 0) {
      const Matrix &q = o[m.boneIndices[v * 4 + k]];
      p = Vector3Add(p, Vector3Scale(Vector3Transform(a, q), w)); n = Vector3Add(n, Vector3Scale(gira(q, b), w));
    }
    r.vertices[v * 3] = p.x; r.vertices[v * 3 + 1] = p.y; r.vertices[v * 3 + 2] = p.z;
    r.normals[v * 3] = n.x; r.normals[v * 3 + 1] = n.y; r.normals[v * 3 + 2] = n.z;
  }
  UploadMesh(&r, false);
  return r;
}
bool corpo(const Image &im, int i) { const auto *p = static_cast<const unsigned char *>(im.data) + i * 4; return !(p[0] > 240 && p[1] < 15 && p[2] > 240); }
}

int testeAnimacao(const char *pasta, const char *pessoas, int parte) {
  const bool tudo = parte == 0; // 1 = pele, isolamento e fotos; 2 e 3 = metade das multidões cada (rodam juntas no ctest)
  int falhas = 0;
  auto confere = [&](bool ok, const std::string &oque, const char *detalhe) { std::printf("  %s %-46s %s\n", ok ? "ok   " : "FALHA", oque.c_str(), detalhe); std::fflush(stdout); falhas += !ok; };
  SetConfigFlags(FLAG_WINDOW_HIDDEN); SetTraceLogLevel(LOG_WARNING);
  InitWindow(1280, 720, "teste de animacao");
  std::printf("caminho grafico: %s\n", rlGetVersion() == RL_OPENGL_ES_30 || rlGetVersion() == RL_OPENGL_ES_20 ? "OpenGL ES (celular e navegador)" : "OpenGL (PC)");
  const Fog::State fog = Fog::load(SKYBLUE, 0.f);
  Fog::vec3u(fog.sh, fog.locSun, Vector3Normalize({0.4f, 0.8f, 0.6f})); Fog::vec3u(fog.sh, fog.locSunCol, {0.75f, 0.72f, 0.66f});
  Fog::luzSimples(fog, {0.5f, 0.52f, 0.56f}, {0.34f, 0.32f, 0.3f}); Fog::vec3u(fog.sh, fog.locAmbGround, {0.34f, 0.32f, 0.3f});
  auto md = std::make_unique<M>();
  if (!md->load(pessoas, fog)) { std::printf("FALHA: pessoas não carregaram de %s\n", pessoas); return 1; }

  // ---- 1) placa x processador ----
  std::printf("1) pele na placa x no processador (%d modelos)\n", md->tipos());
  const RenderTexture2D rt = LoadRenderTexture(L, L);
  Camera3D cam{}; cam.position = {2.2f, 1.4f, 2.6f}; cam.target = {0, 0.95f, 0}; cam.up = {0, 1, 0}; cam.fovy = 2.6f; cam.projection = CAMERA_ORTHOGRAPHIC;
  md->olho = cam.position; Fog::frame(fog, cam.position);
  Pior dif;
  if (tudo || parte == 1) {
  for (int t = 0; t < md->tipos(); ++t) for (M::Clipe c : {M::ANDAR, M::CORRER, M::SENTAR, M::TORCER}) {
    if (t % 4 != int(c) % 4 && t > 3) continue; // todos os modelos, cada um em pelo menos um clipe
    BeginTextureMode(rt); ClearBackground(MAGENTA); ClearBackground(Color{255, 0, 255, 255}); BeginMode3D(cam); md->comecar(); md->desenhar(t, c, 0.3f, 0, 0, 0, 0); md->fim(); EndMode3D(); EndTextureMode();
    Image a = LoadImageFromTexture(rt.texture);
    Mesh cp = peleNoProcessador(md->malha(t), md->ossos(t)); const float e = md->altura(t);
    Material mt = LoadMaterialDefault(); mt.shader = fog.sh; mt.maps[MATERIAL_MAP_DIFFUSE].texture = md->material(t).maps[MATERIAL_MAP_DIFFUSE].texture;
    BeginTextureMode(rt); ClearBackground(Color{255, 0, 255, 255}); BeginMode3D(cam); DrawMesh(cp, mt, MatrixScale(e, e, e)); EndMode3D(); EndTextureMode();
    Image b = LoadImageFromTexture(rt.texture);
    int area = 0, fora = 0;
    for (int i = 0; i < L * L; ++i) { const bool x = corpo(a, i), y = corpo(b, i); area += y; fora += x != y; }
    dif.ver(area ? 100.f * float(fora) / float(area) : 100.f, M::nomeClipe(c), t, 0);
    if (t == 0) { ImageFlipVertical(&a); ImageFlipVertical(&b); ExportImage(a, TextFormat("%s/placa-%s.png", pasta, M::nomeClipe(c))); ExportImage(b, TextFormat("%s/processador-%s.png", pasta, M::nomeClipe(c))); }
    UnloadImage(a); UnloadImage(b); UnloadMesh(cp); mt.maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{}; mt.shader = Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()}; UnloadMaterial(mt);
  }
  confere(dif.v < 0.5f, "silhueta diferente (% do corpo)", TextFormat("%.2f (%s)", double(dif.v), dif.onde));

  // ---- roupa própria: muda o tecido, não muda o rosto (o corpo fica parado no mesmo clipe; só a cor é comparada) ----
  {
    int modelos = 0, mudou = 0; Pior rosto;
    Camera3D frente{}; frente.position = {0, 1, 4}; frente.target = {0, 1, 0}; frente.up = {0, 1, 0}; frente.fovy = 2.2f; frente.projection = CAMERA_ORTHOGRAPHIC;
    const RenderTexture2D folha = LoadRenderTexture(1600, 1000); Camera3D larga = frente; larga.fovy = 10.4f; larga.position = {0, 5, 12}; larga.target = {0, 5, 0};
    BeginTextureMode(folha); ClearBackground(Color{190, 196, 204, 255}); BeginMode3D(larga); md->comecar(); md->detalheAte = 99;
    int col = 0; for (int t = 0; t < md->tipos() && col < 14; t += 3) if (const int q = md->tipo(t * 5 + 1); q >= 0) { for (int k = 0; k < 5; ++k) { md->jeito = k ? unsigned(k * 977 + t * 31) : 0u; md->desenhar(q, M::ANDAR, 0.12f, float(col) * 1.12f - 7.3f, float(k) * 2.05f + 0.1f, 0, 0.35f); } ++col; }
    md->fim(); EndMode3D(); EndTextureMode(); { Image f = LoadImageFromTexture(folha.texture); ImageFlipVertical(&f); ExportImage(f, TextFormat("%s/roupas.png", pasta)); UnloadImage(f); } UnloadRenderTexture(folha);
    for (int t = 0; t < md->tipos(); t += 2) {
      Image im[2]; for (int k = 0; k < 2; ++k) { BeginTextureMode(rt); ClearBackground(Color{255, 0, 255, 255}); BeginMode3D(frente); md->comecar(); md->jeito = k ? 1u + unsigned(t) * 31u : 0u; md->largura = 1.002f /* mesma largura nas duas */; md->desenhar(t, M::SENTAR, 0.5f, 0, 0.25f, 0, 0); md->fim(); EndMode3D(); EndTextureMode(); im[k] = LoadImageFromTexture(rt.texture); }
      const auto *A = static_cast<const unsigned char *>(im[0].data), *B = static_cast<const unsigned char *>(im[1].data);
      int pano = 0, alto = L; for (int y = L - 1; y >= 0; --y) for (int x = 0; x < L; ++x) if (corpo(im[0], y * L + x)) alto = std::min(alto, L - 1 - y); // linha mais alta do corpo (a imagem vem de cabeça para baixo)
      const int fimRosto = alto + int(0.20f / 2.2f * float(L)); double soma = 0; int cont = 0;
      for (int y = 0; y < L; ++y) for (int x = 0; x < L; ++x) { const int i = y * L + x; if (!corpo(im[0], i) || !corpo(im[1], i)) continue; const int d = std::abs(A[i * 4] - B[i * 4]) + std::abs(A[i * 4 + 1] - B[i * 4 + 1]) + std::abs(A[i * 4 + 2] - B[i * 4 + 2]);
        if (L - 1 - y < fimRosto) { soma += d; ++cont; } else pano += d > 30; }
      if (t == 24) for (int k = 0; k < 2; ++k) { Image c = ImageCopy(im[k]); ImageFlipVertical(&c); ExportImage(c, TextFormat("%s/roupa-%d.png", pasta, k)); UnloadImage(c); }
      rosto.ver(float(soma / std::max(1, cont)), "rosto", t, 0); ++modelos; mudou += pano > 150; UnloadImage(im[0]); UnloadImage(im[1]);
    }
    confere(mudou * 10 >= modelos * 6 && rosto.v < 6.f, "a roupa muda de cor e o rosto não", TextFormat("%d de %d; rosto %.1f (%s)", mudou, modelos, double(rosto.v), rosto.onde));
  }

  // ---- pele: quanto cada aresta da malha muda de tamanho em relação ao repouso ----
  std::printf("   pele: arestas que esticam mais de 1,6x e que encolhem abaixo de 0,6x na dobra (%% da malha), por clipe\n");
  {
    std::vector<Vector3> pele; float media = 0, piorMedia = 0; int nm = 0;
    BeginTextureMode(rt); BeginMode3D(cam); md->comecar();
    for (int k = 0; k < M::N_CLIPES; ++k) {
      Pior p; double soma = 0, dobra = 0; int cont = 0;
      for (int t = 0; t < md->tipos(); ++t) for (float f : {0.05f, 0.2f, 0.35f, 0.5f, 0.65f, 0.8f, 0.95f}) {
        md->desenhar(t, M::Clipe(k), f, 0, 0, 0, 0);
        const Mesh &m = md->malha(t); const Matrix *o = md->ossos(t); pele.assign(std::size_t(m.vertexCount), Vector3{});
        for (int v = 0; v < m.vertexCount; ++v) for (int j = 0; j < 4; ++j) if (const float w = m.boneWeights[v * 4 + j]; w > 0)
          pele[std::size_t(v)] = Vector3Add(pele[std::size_t(v)], Vector3Scale(Vector3Transform({m.vertices[v * 3], m.vertices[v * 3 + 1], m.vertices[v * 3 + 2]}, o[m.boneIndices[v * 4 + j]]), w));
        int ruins = 0, dobras = 0, total = 0;
        for (int i = 0; i < m.triangleCount * 3; ++i) {
          const int a = m.indices[i], b = m.indices[i % 3 == 2 ? i - 2 : i + 1];
          const Vector3 A{m.vertices[a * 3], m.vertices[a * 3 + 1], m.vertices[a * 3 + 2]}, B{m.vertices[b * 3], m.vertices[b * 3 + 1], m.vertices[b * 3 + 2]};
          const float antes0 = Vector3Distance(A, B); if (antes0 < 0.008f) continue; // aresta curta demais: só ruído
          const float r = Vector3Distance(pele[std::size_t(a)], pele[std::size_t(b)]) / antes0; ++total; ruins += r > 1.6f; dobras += r < 0.625f;
        }
        const float pc = 100.f * float(ruins) / float(std::max(1, total)); soma += pc; dobra += 100. * dobras / std::max(1, total); ++cont; p.ver(pc, M::nomeClipe(M::Clipe(k)), t, int(f * 100));
      }
      const float m = float(soma / cont); media += m; ++nm; piorMedia = std::max(piorMedia, m);
      std::printf("      %-10s estica: media %.2f pior %.2f (%s%%) | dobra: media %.2f\n", M::nomeClipe(M::Clipe(k)), double(m), double(p.v), p.onde, dobra / cont);
    }
    md->fim(); EndMode3D(); EndTextureMode();
    confere(media / float(nm) < 0.35f && piorMedia < 0.8f, "pele esticada: media e pior clipe (%)", TextFormat("%.2f e %.2f", double(media / float(nm)), double(piorMedia)));
  }

  }

  // ---- 2) multidões, taxas de quadros, ladeiras e trocas de clipe ----
  std::printf("2) comprimento dos ossos, articulacoes e saltos\n");
  md->chao = chaoTeste; md->chaoUd = nullptr; md->soPose = true; // daqui em diante só se medem os ossos (a imagem foi conferida na parte 1)
  const RenderTexture2D mini = LoadRenderTexture(64, 36);
  Camera3D alto{}; alto.position = {0, 3, 12}; alto.target = {0, 1, 0}; alto.up = {0, 1, 0}; alto.fovy = 60;
  constexpr int REVEZA[] = {M::PARADO, M::ANDAR, M::CORRER, M::FUGIR, M::PARADO, M::CONVERSAR, M::ANDAR, M::OLHAR, M::TELEFONE, M::VIRAR, M::ACENAR, M::ESPERA, M::REAGIR, M::CORRER, M::TORCER, M::SENTAR, M::PULAR, M::POUSAR, M::LIGACAO, M::APONTAR, M::COMEMORAR, M::CAIR, M::EMPURRAR, M::DEITAR, M::LEVANTAR, M::AGACHAR, M::AGACHADO, M::LUTAR};
  struct Pessoa { int k = 0; float troca = 0, fase = 0, desde = 0; bool foraDoChao = false; };
  // quem estava deitado, sentado ou no ar tem 0,25 s (o tempo da mistura) para pôr os pés na ladeira
  auto semPes = [](int c) { return c == M::SENTAR || c == M::DEITAR || c == M::CAIR || c == M::PULAR || c == M::LEVANTAR; };
  Matrix antes[50][M::OSSOS]; std::vector<Matrix> sozinho;
  struct Cenario { int n; float fps, ladeira; int parte; };
  for (const Cenario s : {Cenario{1, 60, 0, 2}, {10, 30, 0, 2}, {30, 60, 0.15f, 2}, {50, 30, 0.30f, 3}, {50, 12, -0.30f, 3}, {10, 144, 0.30f, 3}}) {
    if (!tudo && parte != s.parte) continue;
    subida = s.ladeira; const float dt = 1 / s.fps; Medidas r; Pessoa ps[50]; md->esquecer();
    double ms = 0; int quadros = int(12 * s.fps); if (quadros > 480) quadros = 480;
    for (int q = 0; q < quadros; ++q) {
      const float T = float(q) * dt; md->quadro(dt); md->olho = {0, 1.6f, 5}; md->atencao = {3 * std::sin(T * 1.7f), 1.6f, 3 * std::cos(T * 1.7f)};
      const auto t0 = std::chrono::steady_clock::now();
      BeginTextureMode(mini); ClearBackground(BLACK); BeginMode3D(alto); md->comecar();
      for (int i = 0; i < s.n; ++i) {
        Pessoa &p = ps[i]; const int t = (i * 7) % md->tipos();
        if (T >= p.troca) { p.foraDoChao = q > 0 && (semPes(REVEZA[p.k]) || (p.foraDoChao && T - p.desde < 0.25f)); p.desde = T; p.k = (p.k + 1 + (i % 3)) % int(std::size(REVEZA)); p.troca = T + 0.12f + 0.31f * float((i * 5 + p.k * 3) % 5); p.fase = 0; } // trocas rápidas, no meio da mistura também
        const auto c = M::Clipe(REVEZA[p.k]); p.fase += dt / M::duracao(c);
        const float x = float(i % 10) * 1.2f - 5.4f, z = float(i / 10) * -1.5f;
        md->jeito = i % 2 ? 1u + unsigned(i) * 31u : 0u; // metade com o andar próprio
        md->desenhar(t, c, p.fase, x, chaoTeste(nullptr, x, z), z, 0, i);
        medir(*md, t, c, r, (!p.foraDoChao || T - p.desde >= 0.25f) && (c == M::ANDAR || c == M::PARADO || c == M::CORRER || c == M::CONVERSAR || c == M::ESPERA || c == M::AGACHAR || c == M::AGACHADO || c == M::LUTAR));
        const Matrix *o = md->ossos(t);
        if (q > 0) for (int b = 1; b < M::OSSOS; ++b) { // velocidade angular da junta (em relação ao osso pai), em graus por 1/30 s
          const Matrix l0 = MatrixMultiply(antes[i][b], MatrixTranspose(antes[i][M::pai(b)])), l1 = MatrixMultiply(o[b], MatrixTranspose(o[M::pai(b)]));
          r.salto.ver(entre(l0, l1) / std::max(1.f, dt * 30), M::nomeClipe(c), t, b);
        }
        std::copy_n(o, M::OSSOS, antes[i]);
      }
      md->fim(); EndMode3D(); EndTextureMode();
      ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }
    std::printf(" %d pessoa(s), %.0f quadros/s, ladeira de %.0f%% (%.2f ms por quadro)\n", s.n, double(s.fps), double(s.ladeira * 100), ms / quadros);
    confere(r.osso.v < 1.f, "osso esticou (mm)", TextFormat("%.3f (%s)", double(r.osso.v), r.osso.onde));
    confere(r.escala.v < 0.002f, "osso mudou de escala", TextFormat("%.5f (%s)", double(r.escala.v), r.escala.onde));
    confere(r.joelho.v < 8.f, "joelho ao contrario (graus)", TextFormat("%.1f (%s)", double(r.joelho.v), r.joelho.onde));
    confere(r.cotovelo.v < 8.f, "cotovelo ao contrario (graus)", TextFormat("%.1f (%s)", double(r.cotovelo.v), r.cotovelo.onde));
    confere(r.pescoco.v < 80.f, "cabeca girada em relacao ao peito (graus)", TextFormat("%.1f (%s)", double(r.pescoco.v), r.pescoco.onde));
    confere(r.salto.v < 45.f, "salto de uma junta (graus por 1/30 s)", TextFormat("%.1f (%s)", double(r.salto.v), r.salto.onde));
    confere(r.afunda.v < 5.f, "sola abaixo do chao (cm)", TextFormat("%.1f (%s)", double(r.afunda.v), r.afunda.onde));
  }

  // ---- pé que desliza: anda na velocidade medida do clipe e mede quanto o pé de apoio sai do lugar em cada ciclo ----
  if (tudo || parte == 1) {
    subida = 0; md->esquecer(); Pior desliza;
    BeginTextureMode(mini); BeginMode3D(alto); md->comecar();
    for (int t = 0; t < md->tipos(); ++t) for (M::Clipe c : {M::ANDAR, M::CORRER, M::FUGIR, M::AGACHADO}) {
      constexpr int Q = 60; const float passada = md->passada(t, c); float andou = 0, baixo = 1e9f; Vector3 pes[Q + 1][2][2]; int apoios = 0;
      for (int q = 0; q <= Q; ++q) {
        const float f = float(q) / Q; md->desenhar(t, c, f, 0, 0, 0, 0); const Matrix *o = md->ossos(t);
        for (int k = 0; k < 2; ++k) for (int p = 0; p < 2; ++p) { // calcanhar e ponta de cada pé, em metros do mundo
          const int pe = k ? 18 : 15; Vector3 s = Vector3Scale(Vector3Transform({md->junta(t, pe).x, 0, md->junta(t, pe).z + (p ? 0.12f : -0.04f)}, o[pe]), md->altura(t)); s.z += f * passada;
          pes[q][k][p] = s; baixo = std::min(baixo, s.y);
        }
      }
      for (int q = 1; q <= Q; ++q) for (int k = 0; k < 2; ++k) { // apoio: o ponto mais baixo do pé, a menos de 1,5 cm do ponto mais baixo do ciclo
        const int p = pes[q][k][1].y < pes[q][k][0].y;
        if (std::max(pes[q][k][p].y, pes[q - 1][k][p].y) < baixo + 0.015f) { andou += std::fabs(pes[q][k][p].z - pes[q - 1][k][p].z); ++apoios; }
      }
      if (apoios < 6) desliza.ver(100, "sem apoio", t, 0); // sem pé no chão não há o que medir: é falha, não aprovação
      desliza.ver(100 * andou / (2 * passada), M::nomeClipe(c), t, 0);
      if (t < 2) std::printf("      %-9s modelo %d: passada %.2f m, %d de 120 amostras com apoio, sola mais baixa a %.1f cm, o pe de apoio anda %.1f cm por passo\n", M::nomeClipe(c), t, double(passada), apoios, double(baixo * 100), double(andou * 50));
    }
    md->fim(); EndMode3D(); EndTextureMode();
    confere(desliza.v < 12.f, "pe de apoio deslizando (% da passada)", TextFormat("%.1f (%s)", double(desliza.v), desliza.onde));
  }

  // ---- 3) uma pessoa não mexe nos ossos da outra ----
  if (tudo || parte == 1) {
  std::printf("3) cada pessoa com o seu estado\n"); subida = 0;
  float maior = 0;
  for (int rodada = 0; rodada < 2; ++rodada) {
    md->esquecer(); int k = 0;
    for (int q = 0; q < 60; ++q) {
      md->quadro(1 / 30.f); BeginTextureMode(mini); BeginMode3D(alto); md->comecar();
      if (rodada) for (int i = 1; i < 30; ++i) md->desenhar(3, M::Clipe((q / 9 + i) % M::N_CLIPES), float(q) * 0.03f, float(i), 0, 0, 0, i); // todos com o MESMO modelo
      md->desenhar(3, q < 25 ? M::ANDAR : M::CONVERSAR, float(q) * 0.03f, 0, 0, 0, 0, 0);
      const Matrix *o = md->ossos(3);
      for (int b = 0; b < M::OSSOS; ++b, ++k) if (!rodada) sozinho.push_back(o[b]); else maior = std::max(maior, entre(sozinho[std::size_t(k)], o[b]));
      md->fim(); EndMode3D(); EndTextureMode();
    }
  }
  confere(maior < 0.1f, "diferenca com 29 vizinhos (graus)", TextFormat("%.3f", double(maior)));

  md->soPose = false;
  // ---- fotos: a mesma multidão em plano e ladeira, para olhar ----
  for (int n : {1, 10, 30, 50}) {
    md->esquecer(); subida = n == 30 ? 0.2f : 0.f; const int col = n == 1 ? 1 : n == 10 ? 5 : 10, lin = (n + col - 1) / col;
    const RenderTexture2D g = LoadRenderTexture(1600, 900);
    Camera3D cf{}; cf.position = {0.f, n == 1 ? 1.3f : 3.4f, n == 1 ? 3.f : 4.6f + 0.35f * float(col)}; cf.target = {0, 0.85f, -0.6f * float(lin - 1)}; cf.up = {0, 1, 0}; cf.fovy = 45;
    md->olho = cf.position; md->detalheAte = 100; Fog::frame(fog, cf.position); md->quadro(0.f);
    BeginTextureMode(g); ClearBackground(Color{150, 170, 190, 255}); BeginMode3D(cf); md->comecar();
    for (int i = 0; i < n; ++i) { const float x = (float(i % col) - float(col - 1) * 0.5f) * 1.15f, z = float(i / col) * -1.7f; md->desenhar((i * 3) % md->tipos(), M::Clipe(i % M::N_CLIPES), 0.1f + 0.37f * float(i % 3), x, chaoTeste(nullptr, x, z), z, 0.5f, i); }
    md->fim(); EndMode3D(); EndTextureMode();
    Image im = LoadImageFromTexture(g.texture); ImageFlipVertical(&im); ExportImage(im, TextFormat("%s/pessoas-%d.png", pasta, n)); UnloadImage(im); UnloadRenderTexture(g);
  }
  }
  UnloadRenderTexture(rt); UnloadRenderTexture(mini); md->unload(); UnloadShader(fog.sh); UnloadShader(fog.depth); CloseWindow();
  std::printf(falhas ? "%d FALHA(S)\n" : "animacao: tudo certo\n", falhas);
  return falhas ? 1 : 0;
}
