#include "ui/Abertura.hpp"
#include "platform/Plataforma.hpp"
#include "core/Controle.hpp"
#include "raylib.h"
#include "render/Glsl.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
// biblioteca de um arquivo só, MIT (CMakeLists baixa a versão fixa); os avisos dela não são nossos
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wconversion"
#endif
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace {
const char *FS = R"(#version 330
in vec2 fragTexCoord; in vec4 fragColor;
uniform sampler2D texture0; uniform sampler2D uCb; uniform sampler2D uCr; // luz e as duas cores (BT.601, faixa de TV)
out vec4 finalColor;
void main() {
  float y = 1.16438 * (texture(texture0, fragTexCoord).r - 0.0627), b = texture(uCb, fragTexCoord).r - 0.5020, r = texture(uCr, fragTexCoord).r - 0.5020;
  finalColor = vec4(clamp(vec3(y + 1.59603 * r, y - 0.39176 * b - 0.81297 * r, y + 2.01723 * b), 0.0, 1.0), 1.0) * fragColor;
})";

/** Fila do som: a thread principal enche, a do áudio esvazia (um de cada lado, sem trava). Global: o callback do raylib não leva ponteiro. */
constexpr std::uint32_t FILA = 1u << 16; // amostras estéreo: ~1,5 s
float fila[FILA * 2];
std::atomic<std::uint32_t> posto{0}, saiu{0};
void somDaAbertura(void *saida, unsigned int n) {
  float *o = static_cast<float *>(saida);
  std::uint32_t s = saiu.load(std::memory_order_relaxed); const std::uint32_t ate = posto.load(std::memory_order_acquire);
  for (unsigned int i = 0; i < n; ++i) {
    if (s == ate) { o[i * 2] = o[i * 2 + 1] = 0.f; continue; }
    std::memcpy(o + i * 2, fila + (s % FILA) * 2, 8); ++s;
  }
  saiu.store(s, std::memory_order_release);
}
Texture2D plano(const plm_plane_t &q) {
  Image im{q.data, int(q.width), int(q.height), 1, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE};
  Texture2D t = LoadTextureFromImage(im); SetTextureFilter(t, TEXTURE_FILTER_BILINEAR); SetTextureWrap(t, TEXTURE_WRAP_CLAMP);
  return t;
}
}

struct Abertura::Estado {
  unsigned char *dados = nullptr; plm_t *v = nullptr;
  Shader sh{}; int locCb = -1, locCr = -1;
  Texture2D y{}, cb{}, cr{};
  AudioStream som{}; bool comSom = false, fimSom = false, fimVideo = false;
  double relogio = 0, visto = 0, aberta = 0; int n = 0, taxa = 44100;
  double parado = 0; std::uint32_t saiuAntes = 0; // som sem andar: segue pelo relógio comum

  ~Estado() {
    if (comSom) { StopAudioStream(som); UnloadAudioStream(som); }
    for (Texture2D *t : {&y, &cb, &cr}) if (t->id) UnloadTexture(*t);
    if (sh.id) UnloadShader(sh);
    if (v) plm_destroy(v);
    if (dados) UnloadFileData(dados);
  }
  void encherSom() {
    while (comSom && !fimSom && posto.load(std::memory_order_relaxed) - saiu.load(std::memory_order_acquire) < FILA / 2) {
      const plm_samples_t *a = plm_decode_audio(v);
      if (!a) { fimSom = true; break; }
      const std::uint32_t p0 = posto.load(std::memory_order_relaxed);
      for (unsigned int i = 0; i < a->count; ++i) std::memcpy(fila + ((p0 + i) % FILA) * 2, a->interleaved + i * 2, 8);
      posto.store(p0 + a->count, std::memory_order_release);
    }
  }
  void encherVideo() {
    // no máximo 4 por quadro da tela: atrasado, pula imagem sem congelar
    const plm_frame_t *q = nullptr;
    for (int k = 0; k < 4 && !fimVideo && visto <= relogio; ++k) {
      const plm_frame_t *d = plm_decode_video(v);
      if (!d) { fimVideo = true; break; }
      q = d; visto = d->time + 1.0 / std::max(1.0, plm_get_framerate(v)); ++n;
    }
    if (!q) return;
    if (!y.id) { y = plano(q->y); cb = plano(q->cb); cr = plano(q->cr); }
    else { UpdateTexture(y, q->y.data); UpdateTexture(cb, q->cb.data); UpdateTexture(cr, q->cr.data); }
  }
};

Abertura::Abertura(const char *arquivo) {
  auto e = std::make_unique<Estado>(); int tam = 0;
  if (!Plataforma::existe(arquivo) || !(e->dados = LoadFileData(arquivo, &tam))) { TraceLog(LOG_WARNING, "ATJ: abertura: sem %s", arquivo); return; }
  e->v = plm_create_with_memory(e->dados, std::size_t(tam), 0);
  if (!e->v || !plm_has_headers(e->v) || plm_get_width(e->v) <= 0) { TraceLog(LOG_WARNING, "ATJ: abertura: %s nao e um video MPEG-1", arquivo); return; }
  e->sh = LoadShaderFromMemory(nullptr, Glsl::fonte(FS).c_str());
  e->locCb = GetShaderLocation(e->sh, "uCb"); e->locCr = GetShaderLocation(e->sh, "uCr");
  if (IsAudioDeviceReady() && plm_get_num_audio_streams(e->v) > 0) {
    e->taxa = std::max(1, plm_get_samplerate(e->v));
    posto = 0; saiu = 0; e->comSom = true; e->encherSom();
    e->som = LoadAudioStream(unsigned(e->taxa), 32, 2); SetAudioStreamCallback(e->som, somDaAbertura); PlayAudioStream(e->som);
  } else plm_set_audio_enabled(e->v, 0);
  e->aberta = GetTime();
  TraceLog(LOG_INFO, "ATJ: abertura: %dx%d, %.1f s, som %s", plm_get_width(e->v), plm_get_height(e->v), plm_get_duration(e->v), e->comSom ? "ligado" : "sem placa");
  p = std::move(e);
}
Abertura::~Abertura() = default;
float Abertura::tempo() const { return p ? float(p->visto) : 0.f; }
int Abertura::quadros() const { return p ? p->n : 0; }

void Abertura::quadro(const Hud::Fontes &f, float W, float H, float escala) {
  if (!p) return;
  Estado &e = *p;
  const double dt = std::min(double(GetFrameTime()), 0.25);
  e.encherSom();
  const std::uint32_t s = saiu.load(std::memory_order_acquire);
  e.parado = e.comSom && s != e.saiuAntes ? 0 : e.parado + dt; e.saiuAntes = s;
  if (e.comSom && e.parado < 0.3) e.relogio = std::max(e.relogio, double(s) / e.taxa); // manda o som
  else e.relogio += dt;
  e.encherVideo();

  BeginDrawing(); ClearBackground(BLACK);
  const float tw = float(GetScreenWidth()), th = float(GetScreenHeight());
  if (e.y.id) { // inteiro na tela, com faixa preta se a proporção for outra
    const float vw = float(plm_get_width(e.v)), vh = float(plm_get_height(e.v)), k = std::min(tw / vw, th / vh);
    BeginShaderMode(e.sh); SetShaderValueTexture(e.sh, e.locCb, e.cb); SetShaderValueTexture(e.sh, e.locCr, e.cr);
    DrawTexturePro(e.y, {0, 0, vw, vh}, {(tw - vw * k) * 0.5f, (th - vh * k) * 0.5f, vw * k, vh * k}, {0, 0}, 0.f, WHITE);
    EndShaderMode();
  }
  BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, escala});
  const float larg = Hud::largura(f.bold, "PULAR", 15);
  DrawRectangleRounded({W - larg - 52, H - 50, larg + 32, 34}, 0.3f, 6, Color{0, 0, 0, 150});
  Hud::texto(f.bold, "PULAR", W - larg - 36, H - 41, 15, RAYWHITE);
  EndMode2D(); EndDrawing();

  const ComandoMenu c = Controle::menu();
  const bool pulou = GetTime() - e.aberta > 0.4 && (c.ok || c.voltar || IsMouseButtonReleased(MOUSE_BUTTON_LEFT));
  if (pulou || (e.fimVideo && e.relogio >= e.visto)) { TraceLog(LOG_INFO, "ATJ: abertura: %s em %.1f s (%d imagens)", pulou ? "pulada" : "fim", e.relogio, e.n); p.reset(); }
}
