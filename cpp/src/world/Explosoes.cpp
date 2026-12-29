#if defined(_WIN32) // o cabeçalho do Effekseer puxa windows.h, que repete nomes do raylib (Rectangle, CloseWindow, ShowCursor, LoadImage...): entra primeiro e sem essas partes
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI
#define NOUSER
#include <windows.h>
#ifndef WINGDIAPI
#define WINGDIAPI __declspec(dllimport) // o GL/gl.h do Windows precisa disto, que mora na parte deixada de fora
#endif
#undef near
#undef far
#endif
#include "world/Explosoes.hpp"
#include "core/AllocCounter.hpp"
#include "core/Log.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <Effekseer.h>
#include <EffekseerRendererGL.h>
#include <Jolt/Jolt.h>
#include <Jolt/Core/Memory.h>
#include <cstdio>
#include <cstring>
#include <string>

#if defined(__EMSCRIPTEN__)
#include <GLES3/gl3.h>
// O WebGL não mapeia buffer. O caminho ES 2 que usamos não chama estas funções; elas só precisam existir para ligar o programa.
extern "C" { void *glMapBufferRange(GLenum, GLintptr, GLsizeiptr, GLbitfield) { return nullptr; } GLboolean glUnmapBuffer(GLenum) { return GL_FALSE; } }
#endif

// O desenho do Effekseer cita o gerador de shaders dos materiais do editor. Nossos efeitos não têm material: fica de fora do download.
#include <EffekseerMaterialCompiler/OpenGL/EffekseerMaterialCompilerGL.h>
Effekseer::CompiledMaterialBinary *Effekseer::MaterialCompilerGL::Compile(Effekseer::MaterialFile *) { return nullptr; }

namespace {
std::string texto(const char16_t *p) { std::string s; for (; *p; ++p) s += char(*p); return s; } // nossos nomes são ASCII
// Lê pelos arquivos do raylib: no Android eles vêm de dentro do APK.
class Arquivo : public Effekseer::FileReader {
public:
  Arquivo(unsigned char *d, int n) : dado(d), tam(std::size_t(n)) {}
  ~Arquivo() override { UnloadFileData(dado); }
  size_t Read(void *b, size_t n) override { n = std::min(n, tam - std::size_t(pos)); std::memcpy(b, dado + pos, n); pos += int(n); return n; }
  void Seek(int p) override { pos = p; }
  int GetPosition() const override { return pos; }
  size_t GetLength() const override { return tam; }
private:
  unsigned char *dado; std::size_t tam; int pos = 0;
};
class Arquivos : public Effekseer::FileInterface {
public:
  Effekseer::FileReaderRef OpenRead(const char16_t *p) override { int n = 0; unsigned char *d = LoadFileData(texto(p).c_str(), &n); return d ? Effekseer::MakeRefPtr<Arquivo>(d, n) : nullptr; }
  Effekseer::FileWriterRef OpenWrite(const char16_t *) override { return nullptr; }
};
class Texturas : public Effekseer::TextureLoader {
public:
  explicit Texturas(Effekseer::Backend::GraphicsDeviceRef g) : gpu(std::move(g)) {}
  Effekseer::TextureRef Load(const char16_t *p, Effekseer::TextureType) override {
    Image im = LoadImage(texto(p).c_str()); if (!im.data) return nullptr;
    ImageFormat(&im, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Effekseer::Backend::TextureParameter t; t.Format = Effekseer::Backend::TextureFormatType::R8G8B8A8_UNORM; t.Size = {im.width, im.height, 1}; t.MipLevelCount = 1;
    Effekseer::CustomVector<uint8_t> px; px.assign(static_cast<const uint8_t *>(im.data), static_cast<const uint8_t *>(im.data) + im.width * im.height * 4); UnloadImage(im);
    auto r = Effekseer::MakeRefPtr<Effekseer::Texture>(); r->SetBackend(gpu->CreateTexture(t, px)); return r;
  }
private:
  Effekseer::Backend::GraphicsDeviceRef gpu;
};
void *EFK_STDCALL pega(unsigned n) { return JPH::Allocate(n); }
void EFK_STDCALL larga(void *p, unsigned) { if (p) JPH::Free(p); }
void *EFK_STDCALL pegaAlinhado(unsigned n, unsigned a) { return JPH::AlignedAllocate(n, a); }
void EFK_STDCALL largaAlinhado(void *p, unsigned) { if (p) JPH::AlignedFree(p); }
}

struct Explosoes::Dentro { EffekseerRendererGL::RendererRef tela; Effekseer::ManagerRef m; Effekseer::EffectRef explosao, fogo, rocha; float t = 0; };

Explosoes::Explosoes() = default;
Explosoes::~Explosoes() = default;

bool Explosoes::abrir(const char *pasta, bool leve) {
  Effekseer::SetMallocFunc(pega); Effekseer::SetFreeFunc(larga); Effekseer::SetAlignedMallocFunc(pegaAlinhado); Effekseer::SetAlignedFreeFunc(largaAlinhado);
  auto d = std::make_unique<Dentro>(); const int max = leve ? 400 : 900;
#if defined(ATJ_GLES)
  const auto tipo = EffekseerRendererGL::OpenGLDeviceType::OpenGLES2;
#else
  const auto tipo = EffekseerRendererGL::OpenGLDeviceType::OpenGL3;
#endif
  d->tela = EffekseerRendererGL::Renderer::Create(max, tipo); if (d->tela == nullptr) { Log::aviso("ATJ: efeitos: o desenho do Effekseer nao abriu"); return false; }
  d->tela->SetRestorationOfStatesFlag(true); // devolve o OpenGL como estava: o raylib não percebe
  d->m = Effekseer::Manager::Create(max); d->m->SetSpriteRenderer(d->tela->CreateSpriteRenderer());
  const auto arq = Effekseer::MakeRefPtr<Arquivos>();
  d->m->SetTextureLoader(Effekseer::MakeRefPtr<Texturas>(d->tela->GetGraphicsDevice()));
  d->m->GetSetting()->SetEffectLoader(Effekseer::Effect::CreateEffectLoader(arq));
  const auto abre = [&](const char *nome) { char16_t w[512]; int n = 0; for (const char *c = TextFormat("%s/%s.efk", pasta, nome); *c && n < 511; ++c) w[n++] = char16_t(*c); w[n] = 0; return Effekseer::Effect::Create(d->m, w); };
  d->explosao = abre("explosao"); d->fogo = abre("fogo"); d->rocha = abre("rocha");
  if (d->explosao == nullptr || d->fogo == nullptr || d->rocha == nullptr) { Log::aviso("ATJ: efeitos: faltam arquivos em %s", pasta); return false; }
  // aquecimento: três explosões e dois fogos desenhados uma vez na abertura; as listas internas crescem agora, e não no meio do jogo
  d->tela->SetCameraMatrix(Effekseer::Matrix44().LookAtRH({0, 3, 14}, {0, 1, 0}, {0, 1, 0})); d->tela->SetProjectionMatrix(Effekseer::Matrix44().PerspectiveFovRH_OpenGL(1.2f, 1.7f, 0.5f, 100.f));
  for (int i = 0; i < 3; ++i) d->m->Play(d->explosao, float(i), 0, 0);
  for (int i = 0; i < FOGOS; ++i) d->m->Play(d->fogo, float(i), 0, 0);
  for (int i = 0; i < 3; ++i) d->m->Play(d->rocha, float(i), 0, 0);
  Effekseer::Manager::UpdateParameter u; u.DeltaFrame = 5; for (int i = 0; i < 40; ++i) { d->m->Update(u); if (i % 3 == 0) { d->tela->BeginRendering(); d->m->Draw(); d->tela->EndRendering(); } }
  d->m->StopAllEffects(); d->m->Update(u); d->m->Update(u);
  dentro = std::move(d); Log::info("ATJ: efeitos: explosao, fogo e rocha prontos (Effekseer, ate %d particulas)", max); return true;
}
void Explosoes::fechar() { if (!dentro) return; dentro->m->StopAllEffects(); dentro->explosao.Reset(); dentro->fogo.Reset(); dentro->rocha.Reset(); dentro->m.Reset(); dentro->tela.Reset(); dentro.reset(); }

void Explosoes::explodir(Vector3 p) { const Alloc::NoPool np; if (dentro) dentro->m->Play(dentro->explosao, p.x, p.y, p.z); }
void Explosoes::rocha(Vector3 p) { const Alloc::NoPool np; if (dentro) dentro->m->Play(dentro->rocha, p.x, p.y, p.z); }

void Explosoes::fogo(int chave, Vector3 p) {
  if (!dentro) return;
  const Alloc::NoPool np; Chama *livre = nullptr;
  for (Chama &c : chama) { if (c.chave == chave) { c.viva = true; dentro->m->SetLocation(c.h, p.x, p.y, p.z); return; } if (c.chave < 0) livre = &c; }
  if (livre) *livre = {chave, dentro->m->Play(dentro->fogo, p.x, p.y, p.z), true};
}

void Explosoes::update(float dt) {
  if (!dentro) return;
  const Alloc::NoPool np;
  for (Chama &c : chama) if (c.chave >= 0) { if (!c.viva) { dentro->m->StopRoot(c.h); c = {}; } else c.viva = false; } // o que já subiu termina de queimar
  dentro->t += dt; if (dentro->m->GetTotalInstanceCount() == 0) { dentro->m->Flip(); return; }
  Effekseer::Manager::UpdateParameter u; u.DeltaFrame = std::min(dt, 0.1f) * 60.f; dentro->m->Update(u);
}

void Explosoes::desenhar() {
  if (!dentro || dentro->m->GetTotalInstanceCount() == 0) return;
  const Alloc::NoPool np; rlDrawRenderBatchActive();
  const float16 v = MatrixToFloatV(rlGetMatrixModelview()), p = MatrixToFloatV(rlGetMatrixProjection());
  Effekseer::Matrix44 a, b; std::memcpy(a.Values, v.v, sizeof v.v); std::memcpy(b.Values, p.v, sizeof p.v);
  dentro->tela->SetTime(dentro->t); dentro->tela->SetCameraMatrix(a); dentro->tela->SetProjectionMatrix(b);
  dentro->tela->BeginRendering(); dentro->m->Draw(); dentro->tela->EndRendering();
}
int Explosoes::particulas() const { return dentro ? dentro->m->GetTotalInstanceCount() : 0; }
