// Auto Theft Jundiaí — versão C++.
// Laço: entrada → máquina entrar/sair → física em passo fixo (Jolt) → mapa em blocos (threads) → câmera →
// desenho (raylib, shader de névoa) → HUD. Nada aloca dentro do laço nos quadros normais (provado nos testes);
// só os quadros em que um bloco do mapa entra/sai alocam (é carregamento) — o teste os separa.
//
// Modos:
//   atj                    mapa real de Jundiaí (Overture + relevo), começa no Dom Olívio
//   atj --cidade-teste     cidade de teste (sem internet)
//   atj --teste N pasta    roteiro automático na cidade de teste (determinístico, sem internet)
//   atj --teste-mapa N p.  roteiro automático no MAPA REAL (precisa de internet na 1ª vez; depois usa o cache)
//   atj --teste-dados      confere a leitura dos dados do mapa (sem janela)
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "core/AllocCounter.hpp"
#include "core/EventBus.hpp"
#include "physics/Physics.hpp"
#include "world/World.hpp"
#include "map/MapConfig.hpp"
#include "map/Projection.hpp"
#include "map/Streamer.hpp"
#include "map/Terrain.hpp"
#include "render/Fog.hpp"
#include "render/Post.hpp"
#include "render/Gente.hpp"
#include "ui/Titulo.hpp"
#include "world/DomOlivio.hpp"
#include "render/Manchas.hpp"
#include <future>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include "render/Hud.hpp"
#include "render/Shadow.hpp"
#include "render/Timecyc.hpp"
#include "game/Player.hpp"
#include "game/Vehicle.hpp"
#include "game/EnterExit.hpp"
#include "game/Guia.hpp"
#include "ai/RoadGraph.hpp"
#include "ai/Traffic.hpp"
#include "ai/Peds.hpp"
#include "game/Missions.hpp"
#include "game/PlacesIndex.hpp"
#include "game/Taxi.hpp"
#include "game/NamedNpcs.hpp"
#include "net/Http.hpp"
#include "platform/Plataforma.hpp"
#include "audio/Som.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <array>

using JPH::RVec3;

int testeDados(); // tools/TesteDados.cpp

/** Arquivo de dados: no PC em assets/ ao lado do executável (jogo empacotado) ou na pasta do repositório; no celular, dentro do APK. */
static std::string arquivo(const char *nome, const char *pastaRepo) { return Plataforma::arquivoDados(nome, pastaRepo); }

// Escala da interface: no celular a tela tem muitos pixels (ex.: 2400×1080) e o HUD foi desenhado para ~720 de altura;
// o HUD é desenhado num espaço lógico (uiW × uiH, ~400 de altura) ampliado por gUi. No PC gUi = 1 (nada muda).
static float gUi = 1.f;
static float uiW() { return float(GetScreenWidth()) / gUi; }
/** Celular: o HUD do JS no celular é desenhado em px de CSS (~400 de altura num celular deitado); aqui é igual. */
static float escalaUi() { return Plataforma::celular() ? std::fmax(1.f, float(GetScreenHeight()) / 400.f) : 1.f; }
static float uiH() { return float(GetScreenHeight()) / gUi; }

// Entrada de um quadro (teclado ou roteiro de teste): o resto do jogo não sabe de onde veio.
struct FrameInput { float fwd = 0, side = 0; bool run = false, pressE = false, handbrake = false; float lookYaw = 0, lookPitch = 0; };

static FrameInput keyboardInput() {
  FrameInput in;
  in.fwd = float(IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) - float(IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN));
  in.side = float(IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - float(IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT));
  in.run = IsKeyDown(KEY_LEFT_SHIFT);
  in.pressE = IsKeyPressed(KEY_E) || IsKeyPressed(KEY_F);
  in.handbrake = IsKeyDown(KEY_SPACE);
  const Vector2 md = GetMouseDelta();
  in.lookYaw = -md.x * 0.0035f; in.lookPitch = md.y * 0.0025f;
  return in;
}

/** Placa marrom de turismo (padrão brasileiro) com o nome do lugar, como textura (criada no início). */
static Texture2D signTexture(const std::string &l1, const std::string &l2) {
  Image im = GenImageColor(512, 192, Color{107, 62, 31, 255});
  ImageDrawRectangleLinesEx(&im, Rectangle{8, 8, 496, 176}, 6, RAYWHITE);
  const int w1 = MeasureText(l1.c_str(), 46);
  ImageDrawText(&im, l1.c_str(), 256 - w1 / 2, l2.empty() ? 72 : 46, 46, RAYWHITE);
  if (!l2.empty()) { const int w2 = MeasureText(l2.c_str(), 26); ImageDrawText(&im, l2.c_str(), 256 - w2 / 2, 112, 26, Color{255, 230, 180, 255}); }
  Texture2D t = LoadTextureFromImage(im); UnloadImage(im);
  return t;
}

/**
 * MINIMAPA (canto inferior esquerdo): ruas reais carregadas girando com a câmera (frente = para cima), jogador no
 * centro, viaturas piscando vermelho/azul, destino amarelo (preso na borda se longe). Só desenho: sem alocação.
 */
/** Corta o segmento p→q ao círculo (centro c, raio R). false se ficar todo de fora. */
static bool cortaCirculo(Vector2 &p, Vector2 &q, Vector2 c, float R) {
  const float dx = q.x - p.x, dy = q.y - p.y, fx = p.x - c.x, fy = p.y - c.y;
  const float A = dx * dx + dy * dy, B = 2 * (fx * dx + fy * dy), C = fx * fx + fy * fy - R * R;
  if (A < 1e-6f) return C <= 0;
  const float disc = B * B - 4 * A * C;
  if (disc <= 0) return false;
  const float sq = std::sqrt(disc), t0 = std::fmax(0.f, (-B - sq) / (2 * A)), t1 = std::fmin(1.f, (-B + sq) / (2 * A));
  if (t0 >= t1) return false;
  const Vector2 a{p.x + dx * t0, p.y + dy * t0}, b{p.x + dx * t1, p.y + dy * t1};
  p = a; q = b; return true;
}
/** Minimapa REDONDO (como o do jogo JS): ruas reais girando com a câmera, viaturas piscando, alvo e destino. */
static void minimapa(const RoadGraph &g, const Traffic &tr, float px, float pz, float yaw, float heading, bool temMarc, float mx, float mz, float simT,
                     float cx, float cy, float R) {
  const float k = R / 240.f, cs = std::cos(yaw), sn = std::sin(yaw);
  auto tela = [&](float x, float z) { const float dx = x - px, dz = z - pz; return Vector2{cx + (dx * cs - dz * sn) * k, cy + (dx * sn + dz * cs) * k}; };
  const Vector2 C{cx, cy};
  DrawCircleV({cx + 2, cy + 3}, R + 4, Color{0, 0, 0, 90});
  DrawCircleV(C, R, Color{32, 44, 40, 235});
  for (const RoadGraph::Edge &e : g.edges) {
    const RoadGraph::Node &A = g.nodes[e.a], &B = g.nodes[e.b];
    if (std::fabs(A.x - px) > 340 || std::fabs(A.z - pz) > 340) continue;
    Vector2 p = tela(A.x, A.z), q = tela(B.x, B.z);
    if (!cortaCirculo(p, q, C, R - 2)) continue;
    DrawLineEx(p, q, std::fmax(2.f, e.w * k * 0.9f), e.w >= 9 ? Color{196, 200, 206, 255} : Color{120, 132, 140, 255});
  }
  const bool pisca = int(simT * 4) % 2;
  for (int i = 0; i < Traffic::N; ++i) if (tr.act[std::size_t(i)] && (tr.cop[std::size_t(i)] || tr.alvo[std::size_t(i)])) {
    const Vector2 p = tela(tr.x[std::size_t(i)], tr.z[std::size_t(i)]);
    if (std::hypot(p.x - cx, p.y - cy) > R - 5) continue;
    DrawCircleV(p, 4.5f, tr.alvo[std::size_t(i)] ? Color{255, 160, 0, 255} : pisca ? Color{255, 50, 50, 255} : Color{60, 100, 255, 255});
  }
  if (temMarc) {
    Vector2 p = tela(mx, mz);
    const float dx = p.x - cx, dy = p.y - cy, d = std::sqrt(dx * dx + dy * dy), Rm = R - 9;
    if (d > Rm) { p.x = cx + dx / d * Rm; p.y = cy + dy / d * Rm; }
    DrawCircleV(p, 6.5f, Color{255, 212, 0, 255}); DrawCircleLinesV(p, 6.5f, Color{60, 40, 0, 255});
  }
  // seta do jogador (rumo relativo à câmera)
  const float a = heading - yaw + 3.14159265f, ax = std::sin(a), az = std::cos(a);
  Hud::tri({cx + ax * 10, cy + az * 10}, {cx - az * 6 - ax * 6, cy + ax * 6 - az * 6}, {cx + az * 6 - ax * 6, cy - ax * 6 - az * 6}, WHITE);
  DrawRing(C, R, R + 3.5f, 0, 360, 48, Color{235, 235, 235, 255});
}

/**
 * Controles de TOQUE no estilo do jogo JS no celular (src/ui/TouchControls.js + hud.css, "pointer: coarse"):
 *  - joystick FLUTUANTE: nasce onde o dedo encosta na área da esquerda (42% × 62% de baixo); raio 55;
 *  - arrastar o dedo no resto da tela gira a câmera;
 *  - botões redondos à direita (grade como a do JS): E grande; FREIO e BUZINA só dirigindo; TÁXI; GUIA abaixo do minimapa.
 * As posições ficam num lugar só (BotoesToque) para o desenho e o toque baterem. Medidas no espaço lógico (uiW × uiH).
 */
struct Toque {
  bool on = false; float jx = 0, jy = 0; bool e = false, t = false, freio = false, g = false, buzina = false;
  int stickId = -1; Vector2 stickO{};        // dedo do joystick e onde encostou
  int camId = -1; Vector2 camAntes{};        // dedo que gira a câmera
  bool dirigindo = false;                    // muda os botões (freio e buzina só no carro)
};
struct BotoesToque { Vector2 e, freio, buzina, taxi, guia; float rE, rM, rT; };
static BotoesToque botoesToque() {
  const float W = uiW(), H = uiH();
  BotoesToque b{};
  b.rE = 39; b.rM = 29; b.rT = 21;                                   // 78, 58 e 42 px (como no JS)
  const float col2 = W - 22 - b.rE, col1 = W - 22 - 2 * b.rE - 14 - b.rM;
  b.e = {col2, H - 26 - b.rE};
  b.taxi = {col1, H - 26 - b.rM};
  b.freio = {col1, H - 26 - 2 * b.rM - 14 - b.rM};
  b.buzina = {col1 - 2 * b.rM - 14, H - 26 - b.rM};                 // à esquerda do TÁXI (o alto da direita é do minimapa e do GUIA)
  b.guia = {W - 14 - b.rT, 234 + b.rT};                              // abaixo do minimapa (topo, direita)
  return b;
}
static bool dentro(Vector2 p, Vector2 c, float r) { const float dx = p.x - c.x, dy = p.y - c.y; return dx * dx + dy * dy <= (r + 6) * (r + 6); }
static void lerToque(Toque &tq, FrameInput &in) {
  const int n = GetTouchPointCount();
  const float W = uiW(), H = uiH();
  const BotoesToque b = botoesToque();
  bool eA = false, tA = false, gA = false, stickViu = false, camViu = false;
  tq.freio = tq.buzina = false;
  for (int i = 0; i < n; ++i) {
    const Vector2 p = Vector2Scale(GetTouchPosition(i), 1.f / gUi);
    const int id = GetTouchPointId(i);
    if (id == tq.stickId) { stickViu = true; continue; } // segue no joystick mesmo saindo da área
    if (id == tq.camId) { // segue girando a câmera
      in.lookYaw = -(p.x - tq.camAntes.x) * 0.008f; in.lookPitch = (p.y - tq.camAntes.y) * 0.005f; tq.camAntes = p; camViu = true; continue;
    }
    if (dentro(p, b.e, b.rE)) eA = true;
    else if (tq.dirigindo && dentro(p, b.freio, b.rM)) tq.freio = true;
    else if (tq.dirigindo && dentro(p, b.buzina, b.rM)) tq.buzina = true;
    else if (dentro(p, b.taxi, b.rM)) tA = true;
    else if (dentro(p, b.guia, b.rT)) gA = true;
    else if (tq.stickId < 0 && p.x < W * 0.42f && p.y > H * 0.38f) { tq.stickId = id; tq.stickO = p; stickViu = true; }
    else if (tq.camId < 0) { tq.camId = id; tq.camAntes = p; camViu = true; }
  }
  tq.jx = tq.jy = 0;
  if (stickViu) {
    for (int i = 0; i < n; ++i) if (GetTouchPointId(i) == tq.stickId) {
      const Vector2 p = Vector2Scale(GetTouchPosition(i), 1.f / gUi);
      const float dx = p.x - tq.stickO.x, dy = p.y - tq.stickO.y, d = std::sqrt(dx * dx + dy * dy), R = 55.f, k = d > R ? R / d : 1.f;
      tq.jx = dx * k / R; tq.jy = dy * k / R;
    }
  } else tq.stickId = -1;
  if (!camViu) tq.camId = -1;
  tq.e = eA && !tq.e ? (in.pressE = true, true) : eA; // borda de subida = apertou
  in.fwd = -tq.jy; in.side = tq.jx; in.handbrake = in.handbrake || tq.freio;
  in.run = in.run || (!tq.dirigindo && std::sqrt(tq.jx * tq.jx + tq.jy * tq.jy) > 0.95f); // joystick no limite = correr (como no JS)
  tq.t = tA; tq.g = gA;
}
/** Botão redondo do JS: fundo escuro translúcido, borda clara; amarelo enquanto apertado. */
static void botao(const Font &f, Vector2 c, float r, const char *rot, float tam, bool apertado) {
  DrawCircleV(c, r, apertado ? Color{255, 212, 0, 170} : Color{0, 0, 0, 102});
  DrawRing(c, r - 2, r, 0, 360, 40, Color{255, 255, 255, 136});
  const float lw = Hud::largura(f, rot, tam);
  Hud::texto(f, rot, c.x - lw / 2, c.y - tam * 0.6f, tam, apertado ? Color{17, 17, 17, 255} : RAYWHITE, !apertado);
}
static void desenharToque(const Toque &tq, const Font &fb, bool soGuia) {
  const float H = uiH();
  const BotoesToque b = botoesToque();
  if (soGuia) { botao(fb, b.guia, b.rT, "GUIA", 11, tq.g); return; } // Guia aberto: só o botão que fecha
  // joystick: base de 120 px (no lugar do dedo, ou parada no canto com 55% de opacidade) e pino de 50 px
  const bool ativo = tq.stickId >= 0;
  const Vector2 c = ativo ? tq.stickO : Vector2{40 + 60, H - 40 - 60};
  const unsigned char a = ativo ? 255 : 140;
  DrawCircleV(c, 60, Color{255, 255, 255, (unsigned char)(26 * a / 255)});
  DrawRing(c, 58, 60, 0, 360, 48, Color{255, 255, 255, (unsigned char)(85 * a / 255)});
  const Vector2 k{c.x + tq.jx * 55, c.y + tq.jy * 55};
  DrawCircleV({k.x, k.y + 2}, 25, Color{0, 0, 0, (unsigned char)(60 * a / 255)});
  DrawCircleV(k, 25, Color{255, 255, 255, (unsigned char)(204 * a / 255)});
  botao(fb, b.e, b.rE, "E", 30, tq.e);
  if (tq.dirigindo) { botao(fb, b.freio, b.rM, "FREIO", 12, tq.freio); botao(fb, b.buzina, b.rM, "BUZINA", 11, tq.buzina); }
  botao(fb, b.taxi, b.rM, "TÁXI", 14, tq.t);
  botao(fb, b.guia, b.rT, "GUIA", 11, tq.g);
}

/** Jogo salvo (texto simples ao lado do executável; no celular, na pasta interna do app): missão, dinheiro e lugares visitados. */
static std::string arquivoSave() { return Plataforma::pastaGravavel() + "atj-save.txt"; }
/** Opções do menu (qualidade 0..2 e som), ao lado do jogo salvo. */
static std::string arquivoOpcoes() { return Plataforma::pastaGravavel() + "atj-opcoes.txt"; }
static void lerOpcoes(int &qualidade, bool &som) {
  if (FILE *f = std::fopen(arquivoOpcoes().c_str(), "r")) {
    int q = qualidade, s = som ? 1 : 0;
    if (std::fscanf(f, "qualidade=%d som=%d", &q, &s) >= 1) { qualidade = q < 0 ? 0 : q > 2 ? 2 : q; som = s != 0; }
    std::fclose(f);
  }
}
static void gravarOpcoes(int qualidade, bool som) {
  if (FILE *f = std::fopen(arquivoOpcoes().c_str(), "w")) { std::fprintf(f, "qualidade=%d som=%d\n", qualidade, som ? 1 : 0); std::fclose(f); }
}

static void screenshot(const char *dir, const char *name) {
  Image im = LoadImageFromScreen();
  ExportImage(im, TextFormat("%s/%s", dir, name));
  UnloadImage(im);
}

int main(int argc, char **argv) {
  const bool testeDadosModo = argc >= 2 && std::strcmp(argv[1], "--teste-dados") == 0;
  if (testeDadosModo) { Http::init(); const int r = testeDados(); Http::shutdown(); return r; }
  const bool testeCidade = argc >= 3 && std::strcmp(argv[1], "--teste") == 0;
  const bool testeMapa = argc >= 3 && std::strcmp(argv[1], "--teste-mapa") == 0;
  const bool testeMissoes = argc >= 3 && std::strcmp(argv[1], "--teste-missoes") == 0;
  const bool testeFotos = argc >= 3 && std::strcmp(argv[1], "--fotos-lugares") == 0; // uma foto do alto de cada lugar do Guia
  const bool teste = testeCidade || testeMapa || testeMissoes || testeFotos;
  const bool cidadeTeste = testeCidade || (argc >= 2 && std::strcmp(argv[1], "--cidade-teste") == 0);
  const float testeSeg = teste ? float(std::atof(argv[2])) : 0;
  const char *saida = argc >= 4 ? argv[3] : ".";

  // ---- opções do menu (gravadas em atj-opcoes.txt): GRÁFICOS baixo/médio/alto e SOM ----
  // baixo = como o preset "baixo" do jogo JS no celular (cena em ~400 linhas, sem sombra, neblina perto, menos gente);
  // médio = padrão do celular (~560 linhas, sem sombra); alto = padrão do PC (tela cheia, sombra do sol).
  // ATJ_LEVE=1 força o baixo e ATJ_LEVE=0 o alto (testes e comparação).
  int qualidade = Plataforma::celular() ? 1 : 2; bool somLigado = true;
  lerOpcoes(qualidade, somLigado);
  if (const char *lv = std::getenv("ATJ_LEVE")) qualidade = lv[0] != '0' ? 0 : 2;
  SetConfigFlags((qualidade < 2 ? 0 : FLAG_MSAA_4X_HINT) | (teste ? 0 : FLAG_VSYNC_HINT) | FLAG_WINDOW_RESIZABLE);
  int telaW = 1280, telaH = 720; // ATJ_TELA=2340x1080: janela do tamanho da tela de um celular (com ATJ_CELULAR, para comparar)
  if (const char *t = std::getenv("ATJ_TELA")) std::sscanf(t, "%dx%d", &telaW, &telaH);
  InitWindow(telaW, telaH, "Auto Theft Jundiai (C++)");
  Http::init();
  if (!teste) { Som::init(); Som::ligar(somLigado); }

  Alloc::install(); // pool do Jolt + contador: ANTES de criar o mundo físico (toda memória do Jolt vem da arena)
  Physics phys;
  const Color SKY{165, 196, 222, 255};
  const Fog::State fog = Fog::load(SKY, 1.f / 520.f); // densidade da névoa: ver aplicarQualidade
  Material carMat = LoadMaterialDefault();
  carMat.shader = fog.sh;
  Material sombraMat = LoadMaterialDefault(); // carros na passada da sombra
  sombraMat.shader = fog.depth;
  Shadow::State sombra; Shadow::load(sombra);
  Manchas::State manchas; Manchas::load(manchas);
  bool sombraOn = true; float linhasCena = 0; // ver aplicarQualidade
  Post::State post; Post::load(post);
  const bool posOn = !(std::getenv("ATJ_FILTRO") && std::getenv("ATJ_FILTRO")[0] == '0'); // filtro de cor (PC fraco: ATJ_FILTRO=0)
  Hud::Fontes fontes = Hud::load(arquivo("fonts/Inter-SemiBold.otf", ATJ_MISSOES).c_str(), arquivo("fonts/Inter-Bold.otf", ATJ_MISSOES).c_str());
  // hora do dia: começa às 15:30 (como as capturas do jogo JS); no jogo anda 1 hora a cada 2 minutos; ATJ_HORA fixa
  float hora = std::getenv("ATJ_HORA") ? float(std::atof(std::getenv("ATJ_HORA"))) : 15.5f;
  const bool horaFixa = std::getenv("ATJ_HORA") != nullptr;

  // ---- Guia de Jundiaí (mesmo JSON do jogo web) e placas de turismo ----
  Guia guia;
  guia.load(arquivo("LugaresJundiai.json", ATJ_DATA));
  std::vector<Texture2D> signTex;
  // a fonte padrão do raylib não tem acentos: placa em MAIÚSCULAS sem acento (ex.: ESTACAO JUNDIAI)
  auto placa = [](const std::string &t) { std::string u = Guia::semAcento(t); for (char &ch : u) ch = char(std::toupper((unsigned char)ch)); return u; };
  for (const Lugar &l : guia.lugares) signTex.push_back(signTexture(placa(l.placa1.empty() ? l.nome : l.placa1), placa(l.placa2)));

  // ---- mundo: mapa real em blocos (padrão) ou cidade de teste ----
  Projection proj(MapConfig::INICIO_LON, MapConfig::INICIO_LAT);
  Terrain ter(proj);
  { float cx, cz; proj.toXZ(MapConfig::CENTRO_LON, MapConfig::CENTRO_LAT, cx, cz); const float cc[2] = {cx, cz}; SetShaderValue(fog.sh, fog.locCentro, cc, SHADER_UNIFORM_VEC2); } // mosaico português no Centro
  std::unique_ptr<Streamer> mapa;
  World world;
  bool usaMapa = !cidadeTeste;
  // ---- tela de título (fora dos testes): o mapa carrega por trás; JOGAR quando o primeiro bloco estiver pronto ----
  const bool comTitulo = !teste && usaMapa;
  Titulo::Estado tit; Titulo::iniciar(tit);
  int missaoSave = -1; bool novoJogo = false;
  std::future<DomPose> domFut; DomPose domPose;
  if (char *txt = LoadFileText(arquivoSave().c_str())) { int m = -1; if (std::sscanf(txt, "missao=%d", &m) == 1) missaoSave = m; UnloadFileText(txt); }
  auto quadroTitulo = [&](float prog, const char *txt, bool pronto) {
    BeginDrawing(); ClearBackground(BLACK); BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi});
    const Titulo::Acao a = Titulo::quadro(tit, fontes, uiW(), uiH(), gUi, std::min(GetFrameTime(), 0.05f), prog, txt, pronto, missaoSave,
                                          qualidade == 0 ? "BAIXO" : qualidade == 1 ? "MÉDIO" : "ALTO", somLigado ? "LIGADO" : "DESLIGADO");
    EndMode2D(); EndDrawing();
    if (a == Titulo::Acao::QUALIDADE) { qualidade = (qualidade + 1) % 3; gravarOpcoes(qualidade, somLigado); }
    if (a == Titulo::Acao::SOM) { somLigado = !somLigado; Som::ligar(somLigado); gravarOpcoes(qualidade, somLigado); }
    return a;
  };
  if (usaMapa) {
    // tela de carregamento: relevo da origem (altura 0 = ponto inicial) e o 1º bloco, sem travar a janela
    gUi = escalaUi();
    // tela de carregamento com a fonte do jogo, no mesmo espaço lógico do HUD (legível no celular)
    auto carregando = [&](const char *linha2) {
      BeginDrawing(); ClearBackground(Color{11, 16, 32, 255}); BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi});
      Hud::textoCentro(fontes.bold, "Carregando Jundiaí", uiW() / 2, uiH() * 0.38f, 26, Color{255, 212, 0, 255});
      Hud::textoCentro(fontes.reg, "ruas, prédios e relevo (Overture Maps + AWS Terrain Tiles)", uiW() / 2, uiH() * 0.38f + 38, 15, RAYWHITE);
      if (linha2) Hud::textoCentro(fontes.reg, linha2, uiW() / 2, uiH() * 0.38f + 64, 14, Color{200, 200, 200, 255});
      EndMode2D(); EndDrawing();
    };
    if (comTitulo) { EnableCursor(); quadroTitulo(0.02f, "relevo da cidade", false); } else carregando(nullptr);
    ter.ensure(-60, -60, 60, 60);
    ter.setOrigin();
    mapa = std::make_unique<Streamer>(phys, proj, ter, 2);
    mapa->setGuia(&guia);
    // Dom Olívio: acha o lugar pelas ruas (baixa o tile de ruas na 1ª vez) ANTES dos blocos de perto, que já saem com
    // o relevo nivelado e sem os prédios genéricos ali. Numa thread: o título continua respondendo.
    domFut = std::async(std::launch::async, [&] { Alloc::threadDeFundo(); return mapa->acharDom(0, 0); });
    auto domPronto = [&] {
      if (domFut.valid() && domFut.wait_for(std::chrono::seconds(0)) == std::future_status::ready) domPose = domFut.get();
      return !domFut.valid();
    };
    const double t0 = GetTime();
    // título: fica até o jogador apertar JOGAR (sem prazo: no celular a 1ª vez pode levar minutos baixando o mapa)
    bool jogar = false;
    while (comTitulo && !jogar && !WindowShouldClose()) {
      const bool pronto = domPronto() && mapa->ready(0, 0);
      if (!pronto && domPronto()) mapa->update(0, 0);
      const float seg = float(GetTime() - t0);
      const float prog = pronto ? 1.f : std::min(0.95f, 0.05f + 0.9f * float(mapa->chunks()) / 9.f);
      const char *txt = TextFormat("ruas, prédios e relevo de Jundiaí · blocos prontos: %d · baixando: %d · %.0f s%s", mapa->chunks(), mapa->pending(), seg,
                                   seg > 90 ? " · internet lenta? continue esperando" : "");
      Titulo::Acao a = quadroTitulo(prog, txt, pronto);
      // ATJ_DEMO=pasta: capturas do título e da introdução e entra sozinho (conferir sem tocar na tela)
      if (const char *demo = std::getenv("ATJ_DEMO")) {
        static float tPronto = -1; static bool f0 = false;
        if (!f0 && seg > 1.f) { f0 = true; screenshot(demo, "titulo-carregando.png"); }
        if (pronto && tPronto < 0) tPronto = seg;
        if (pronto && seg - tPronto > 2.f) { screenshot(demo, "titulo.png"); a = Titulo::Acao::JOGAR; }
      }
      if (a == Titulo::Acao::NOVO) { std::remove(arquivoSave().c_str()); novoJogo = true; missaoSave = -1; }
      if (a == Titulo::Acao::JOGAR || a == Titulo::Acao::NOVO) {
        jogar = true;
        if (missaoSave < 0) { // jogo novo: introdução em cartelas (o mapa continua chegando por trás)
          float ti = 0;
          while (!WindowShouldClose()) {
            if (domPronto()) mapa->update(0, 0);
            BeginDrawing(); BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi});
            bool fim = Titulo::intro(ti, fontes, uiW(), uiH(), std::min(GetFrameTime(), 0.05f));
            EndMode2D(); EndDrawing();
            if (const char *demo = std::getenv("ATJ_DEMO")) { static bool f1 = false; if (!f1 && ti > 1.4f) { f1 = true; screenshot(demo, "intro.png"); } if (ti > 2.f) fim = true; }
            if (fim) break;
          }
        }
      }
    }
    if (domFut.valid()) { domFut.wait(); domPronto(); } // testes: sem título, espera aqui
    while (!comTitulo && !mapa->ready(0, 0) && GetTime() - t0 < 120 && !WindowShouldClose()) {
      mapa->update(0, 0);
      carregando(TextFormat("blocos prontos: %d · baixando: %d · %.0f s", mapa->chunks(), mapa->pending(), GetTime() - t0));
    }
    if (!mapa->ready(0, 0)) { TraceLog(LOG_WARNING, "ATJ: mapa real nao carregou (sem internet?) — usando a cidade de teste"); mapa.reset(); usaMapa = false; }
  }
  if (!usaMapa) world.build(phys);
  // ---- fase 4: índice dos lugares do Guia (thread), missões em Lua, táxi, NPCs com nome ----
  PlacesIndex lugaresIdx(proj, guia);
  if (usaMapa) lugaresIdx.start();
  Missions missoes(guia, lugaresIdx);
  const bool temMissoes = usaMapa && missoes.load(arquivo("missoes.lua", ATJ_MISSOES)) && !testeMapa && !testeFotos;
  Taxi taxi;
  NamedNpcs npcs;
  int alvoIdx = -1, alvoDest = -1;
  std::array<bool, 64> visitado{}; int nVisitados = 0;
  bool guiaAberto = false; int guiaSel = 0, gpsLugar = -1;
  float guiaTopo = 0, guiaTopo0 = 0, guiaY0 = 0, guiaArrasto = 0;
  if (std::getenv("ATJ_GUIA_ABERTO")) guiaAberto = true; // para capturas do Guia // rolagem do Guia (primeira linha visível; arrasto com o dedo)
  float dinheiro = 150.f, dinheiroSalvo = -1;
  Toque toque; toque.on = Plataforma::celular() || std::getenv("ATJ_TOQUE") != nullptr;
  // jogo salvo: missão, dinheiro e lugares visitados (não nos testes)
  if (!teste && temMissoes && !novoJogo) {
    if (char *txt = LoadFileText(arquivoSave().c_str())) {
      int m = 0, vis = 0; float din = 0; unsigned long long bits = 0;
      if (std::sscanf(txt, "missao=%d dinheiro=%f visitados=%llu", &m, &din, &bits) >= 2) {
        missoes.comecarEm(m); dinheiroSalvo = din;
        for (int i = 0; i < 64; ++i) if (bits >> i & 1ull) { visitado[std::size_t(i)] = true; ++vis; }
        nVisitados = vis;
      }
      UnloadFileText(txt);
    }
  }
  char dialogo[200] = ""; float dialogoT = 0;

  // ---- jogador e carros (na rua mais perto do início, mão direita) ----
  // Empório Dom Olívio (prédio modelado, como no jogo web): o André começa na frente da loja; os carros ficam
  // estacionados na Rua do Retiro, em frente
  DomOlivio dom;
  if (usaMapa && domPose.ok) {
    static int cpsDom[256]; int nc = 0;
    for (int ch = 32; ch < 127; ++ch) cpsDom[nc++] = ch;
    for (int ch = 160; ch < 256; ++ch) cpsDom[nc++] = ch;
    Font fd = LoadFontEx(arquivo("fonts/Inter-Bold.otf", ATJ_MISSOES).c_str(), 150, cpsDom, nc);
    dom.build(domPose, phys, fog.sh, fd);
    UnloadFont(fd);
  }
  float domX = 0, domZ = 0;
  if (dom.pronto()) { float lx, lz; domPose.mundo(0, DomCfg::SET, lx, lz); domX = lx; domZ = lz; } // rua em frente à porta
  Vector3 roadPos{4, 0, 0}; float roadH = 0;
  if (usaMapa && !mapa->nearestRoad(domX, domZ, roadPos, roadH)) roadPos = {4, mapa->height(4, 0), 0};
  const float fx = std::sin(roadH), fz = std::cos(roadH), rx = fz, rz = -fx; // frente e direita do carro
  Player player;
  Vector3 pStart{roadPos.x + rx * -5.5f - fx * 3, 0, roadPos.z + rz * -5.5f - fz * 3};
  if (dom.pronto()) dom.inicio(pStart.x, pStart.z);
  const float pY = usaMapa ? mapa->height(pStart.x, pStart.z) + 0.3f : 0.1f;
  player.create(phys, RVec3(pStart.x, pY, pStart.z), arquivo("models/nathan/scene.gltf", ATJ_ASSETS).c_str());
  player.usarShader(fog.sh);
  player.setShader(fog.sh);
  // fila de carros estacionados ao longo da rua: um de cada modelo
  const CarType tipos[] = {CarType::SEDAN, CarType::TAXI, CarType::PICAPE, CarType::HATCH, CarType::ESPORTIVO};
  const Color cores[] = {{196, 28, 32, 255}, {242, 242, 242, 255}, {40, 72, 120, 255}, {236, 196, 40, 255}, {20, 20, 22, 255}};
  Vehicle carros[5];
  Vehicle *cars[5];
  for (int i = 0; i < 5; ++i) {
    const float back = -7.5f * i, x = roadPos.x + fx * back, z = roadPos.z + fz * back;
    const float y = (usaMapa ? mapa->height(x, z) : 0.f) + 1.0f;
    carros[i].create(phys, RVec3(x, y, z), roadH, tipos[i], cores[i]);
    cars[i] = &carros[i];
  }
  Vehicle &car = carros[0];
  EnterExit ee;
  EventBus<> bus;
  // ---- fase 3: malha viária, trânsito + polícia, pedestres, procurado ----
  RoadGraph grafo; std::uint32_t grafoVer = ~0u;
  std::vector<const std::vector<RoadPiece> *> listas; listas.reserve(32);
  Traffic transito; transito.init(phys);
  // pontos de jogo do roteiro (caixa do Dom, porta, casa) e pontos sorteados na rua (etapas com `distancia`)
  {
    float cx = pStart.x, cz = pStart.z, px2 = pStart.x, pz2 = pStart.z;
    if (dom.pronto()) { dom.caixa(cx, cz); dom.porta(px2, pz2); }
    missoes.definirPonto("caixa", cx, cz); missoes.definirPonto("dom", px2, pz2); missoes.definirPonto("casa", pStart.x, pStart.z);
    missoes.pontoUd = &grafo;
    missoes.pontoNaRua = [](void *ud, float x, float z, float dist, float &ox, float &oz) {
      const RoadGraph &g = *static_cast<const RoadGraph *>(ud);
      if (g.empty()) return false;
      const float alvo = dist * 0.8f; // pelas ruas anda-se ~25% a mais que em linha reta
      float best = 1e9f;
      for (const RoadGraph::Node &n : g.nodes) {
        const float d = std::hypot(n.x - x, n.z - z), sc = std::fabs(d - alvo) - (n.count >= 3 ? 25.f : 0.f); // prefere esquina
        if (sc < best) { best = sc; ox = n.x; oz = n.z; }
      }
      return best < alvo * 0.5f;
    };
  }
  Peds pedestres; pedestres.init();
  // ---- qualidade escolhida no título: resolução da cena, sombra, névoa, distâncias, população e gente de verdade ----
  {
    const char *sEnv = std::getenv("ATJ_SOMBRA");
    sombraOn = sEnv ? sEnv[0] != '0' : qualidade >= 1; // como o JS: sombra do sol no Médio e no Alto
    linhasCena = qualidade == 0 ? 400.f : qualidade == 1 ? 560.f : Plataforma::celular() ? 720.f : 0.f; // 0 = tela cheia
    Fog::floatu(fog.sh, fog.locDensity, qualidade == 0 ? 1.f / 330.f : qualidade == 1 ? 1.f / 420.f : 1.f / 520.f);
    if (mapa) { if (qualidade == 0) mapa->setDistancias(1000.f, 380.f, 520.f); else if (qualidade == 1) mapa->setDistancias(1400.f, 500.f, 700.f); }
    transito.limite = qualidade == 0 ? 12 : qualidade == 1 ? 18 : Traffic::N;
    pedestres.limite = qualidade == 0 ? 14 : qualidade == 1 ? 22 : Peds::N;
  }
  Gente gente;
  if (!std::getenv("ATJ_SEM_GENTE") && gente.load(arquivo("models/nathan/scene.gltf", ATJ_ASSETS).c_str(), qualidade == 0 ? 2 : qualidade == 1 ? 3 : Plataforma::celular() ? 5 : 8, fog)) {
    pedestres.gente = &gente; pedestres.fog = &fog;
  }
  if (!teste) DisableCursor();
  Wanted procurado;
  phys.sys.OptimizeBroadPhase();

  Camera3D cam{}; cam.up = {0, 1, 0}; cam.fovy = 70; cam.projection = CAMERA_PERSPECTIVE;
  // plano próximo a 0,3 m (o padrão do raylib é 0,05): a precisão da profundidade ao longe melhora ~6× — sem
  // "z-fighting" no asfalto e nas faixas; o longe vai a 2 km (a névoa já esconde antes disso)
  rlSetClipPlanes(0.3, 2000.0);
  float yaw = dom.pronto() ? dom.giroOlhandoLoja() : roadH + PI * 0.5f, pitch = 0.35f, camDist = 4.2f, camDbg = 0, camOcioso = 0;
  if (const char *cv = std::getenv("ATJ_CAMERA")) { float d = camDist, p = pitch, gy = 0; std::sscanf(cv, "%f,%f,%f", &d, &p, &gy); camDbg = d; pitch = p; yaw += gy; } // capturas: distância, inclinação, giro extra
  char toast[240] = ""; float toastT = 0;
  int cardLugar = -1; float cardT = 0; // cartão do Guia (curiosidade do lugar visitado)
  char rua[96] = "Jundiaí"; float ruaT = 0;
  bool debugHud = std::getenv("ATJ_DEBUG") != nullptr; int dia = 1;

  const float STEP = 1.f / 60.f;
  float acc = 0, simT = 0;
  // estatísticas do teste
  bool entrou = false, saiu = false; int scriptE = 0; Vector3 carStart = car.position(phys); float maxSpeed = 0, maxDist = 0, tDrive = 0;
  std::uint64_t allocLoop = 0, poolLoop = 0; int frames = 0, medidos = 0, carregando = 0; double cpuSum = 0, cpuMax = 0;
  float fimT = 0, segurarT = 0, fugaT = 0, marcX = 0, marcZ = 0; bool temMarc = false;
  float tPerseg = 0, minDistPolicia = 1e9f; int maxPolicia = 0, maxTransito = 0, maxPedestres = 0; bool shotPolicia = false;
  bool shotAlto = false, shotCarros = false, shot0 = false, shot1 = false, shot2 = false, fotoNoQuadro = false;
  const float scriptStart = testeMapa ? 1.2f : 0.5f; // no mapa: antes, duas fotos (vista do alto e os carros)

  if (dinheiroSalvo >= 0) dinheiro = dinheiroSalvo;
  int fotoI = 0, fotoFase = 0; float fotoEspera = 0;
  const bool rastrear = std::getenv("ATJ_RASTREAR") != nullptr; int nRastro = 0;
  while (!WindowShouldClose()) {
    const double t0 = GetTime();
    Alloc::quadroNovo();
    const std::uint64_t a0 = Alloc::count(), p0 = Alloc::poolHits();
    const float dt = teste ? STEP : std::min(GetFrameTime(), 0.05f);
    simT += dt;

    // ---- entrada (teclado ou roteiro de teste) ----
    FrameInput in = teste ? FrameInput{} : keyboardInput();
    if (Plataforma::celular()) { in.lookYaw = in.lookPitch = 0; gUi = escalaUi(); }
    if (teste && !testeMissoes) {
      if (ee.estado == Estado::APE && !entrou) { // anda até a porta do motorista e aperta E
        const Vector3 p = player.position(), c = car.position(phys), r = car.right(phys);
        const Vector3 door = {c.x - r.x * 1.6f, 0, c.z - r.z * 1.6f}, d = {door.x - p.x, 0, door.z - p.z};
        const float L = std::sqrt(d.x * d.x + d.z * d.z);
        const float cy = std::cos(yaw), sy = std::sin(yaw); // mundo → comandos relativos à câmera
        if (L > 1.2f && simT > scriptStart) { in.fwd = -(d.x * sy + d.z * cy) / L; in.side = (d.x * cy - d.z * sy) / L; }
        if (L <= 1.2f && scriptE == 0) { in.pressE = true; scriptE = 1; }
      } else if (ee.estado == Estado::DIRIGINDO) {
        tDrive += dt;
        if (tDrive < 3.5f) in.fwd = 1;                                  // acelera
        else if (tDrive < 5.0f) { in.fwd = 0.6f; in.side = 0.5f; }     // curva
        else if (tDrive < 8.0f) { in.fwd = -1; }                        // freia até parar
        if (tDrive >= 6.0f && std::fabs(car.speed(phys)) < 1.0f && scriptE == 1) { in.pressE = true; scriptE = 2; in.fwd = 0; }
      }
    }
    yaw += in.lookYaw; pitch = Clamp(pitch + in.lookPitch, 0.05f, 1.2f);
    bool eQuadro = in.pressE; // E deste quadro (a missão do caixa também usa)
    int tecla = 0; bool teclaT = false;
    toque.dirigindo = ee.estado == Estado::DIRIGINDO;
    if (!teste && (toque.on || GetTouchPointCount() > 1)) { toque.on = true; const bool tAntes = toque.t, gAntes = toque.g; lerToque(toque, in); if (toque.t && !tAntes) teclaT = true; if (toque.g && !gAntes) guiaAberto = !guiaAberto; }
    if (!teste) {
      teclaT = teclaT || IsKeyPressed(KEY_T); // o botão TÁXI do toque também vale
      if (IsKeyPressed(KEY_G)) guiaAberto = !guiaAberto;
      if (guiaAberto) {
        const int n = int(guia.lugares.size());
        if (IsKeyPressed(KEY_DOWN)) guiaSel = (guiaSel + 1) % n;
        if (IsKeyPressed(KEY_UP)) guiaSel = (guiaSel + n - 1) % n;
        if (IsKeyPressed(KEY_ENTER)) { gpsLugar = guiaSel; guiaAberto = false; }
        // linhas do Guia (as mesmas medidas do desenho): celular mais altas e com rolagem pelo dedo
        const bool gc = Plataforma::celular();
        const float gy0 = gc ? 74.f : 118.f, gh = gc ? 30.f : 22.f, gfim = gc ? uiH() - 24.f : uiH() - 130.f;
        const int vis = std::max(1, int((gfim - gy0) / gh));
        if (!toque.on) { // teclado: a seleção sempre visível
          guiaTopo = float(std::max(int(guiaTopo), guiaSel - vis + 1));
          if (guiaSel < int(guiaTopo)) guiaTopo = float(guiaSel);
        }
        if (toque.on) {
          const Vector2 m = Vector2Scale(GetMousePosition(), 1.f / gUi);
          if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { guiaY0 = m.y; guiaTopo0 = guiaTopo; guiaArrasto = 0; }
          if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            guiaArrasto = std::fmax(guiaArrasto, std::fabs(m.y - guiaY0));
            if (guiaArrasto > 8) guiaTopo = std::clamp(guiaTopo0 - (m.y - guiaY0) / gh, 0.f, float(std::max(0, n - vis)));
          }
          if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && guiaArrasto <= 8 && m.y >= gy0 && m.y < gy0 + vis * gh && m.x > 16 && m.x < uiW() - 70) { // tocou numa linha: marca no GPS
            const int i = int(guiaTopo) + int((m.y - gy0) / gh);
            if (i >= 0 && i < n) { guiaSel = i; gpsLugar = i; guiaAberto = false; }
          }
        }
        in.fwd = in.side = 0; in.pressE = false; // menu aberto: o jogador fica parado
      }
      if (IsKeyPressed(KEY_ONE)) tecla = 1;
      if (IsKeyPressed(KEY_TWO)) tecla = 2;
    }
    // E perto de um NPC com nome (a pé e sem porta de carro perto): conversa em vez de entrar no carro
    if (in.pressE && ee.estado == Estado::APE) {
      const Vector3 pp = player.position();
      const int k = npcs.perto(pp.x, pp.z);
      bool portaPerto = false;
      for (Vehicle *v : cars) if (EnterExit::distPorta(phys, *v, pp) < ee.tune.raioPorta) portaPerto = true;
      // roubar um carro do trânsito (estilo GTA): o carro estacionado do mesmo modelo assume o lugar e a cor dele
      // (pool fixo: nada é criado no laço) e o carro some do trânsito
      const int ti = portaPerto || !mapa ? -1 : transito.civilPerto(pp.x, pp.z, 4.5f);
      if (ti >= 0) {
        for (Vehicle &v : carros)
          if (v.type == transito.type[std::size_t(ti)]) {
            v.teleport(phys, transito.x[std::size_t(ti)], transito.y[std::size_t(ti)] + 0.4f, transito.z[std::size_t(ti)], transito.yaw[std::size_t(ti)]);
            v.malhaEmprestada = transito.malha(ti);
            transito.roubar(phys, ti);
            portaPerto = true;
            break;
          }
      }
      if (k >= 0 && !portaPerto) { std::snprintf(dialogo, sizeof dialogo, "%s: \"%s\"", npcs.quem(k), npcs.falar(k)); dialogoT = 6; in.pressE = false; }
    }

    // ---- roteiro automático das missões (--teste-missoes): atalhos de teleporte para cumprir cada etapa ----
    if (testeMissoes && temMissoes) {
      const int te = missoes.tipoEtapa();
      Vehicle *meu = ee.estado == Estado::DIRIGINDO ? ee.carro : nullptr;
      auto levar = [&](float x, float z, float hd) { // teleporta o carro e segura no ar até o bloco do destino carregar
        if (!meu) return;
        const bool pronto = mapa->ready(x, z);
        meu->teleport(phys, x, mapa->height(x, z) + (pronto ? 1.1f : 3.f), z, hd);
        if (pronto) segurarT = 0.3f;
      };
      if (segurarT > 0) segurarT -= dt; // depois de pousar, espera parar
      else if (te == 0 && !meu) ee.forcar(player, missoes.pedeTaxi() ? &carros[1] : &carros[0], bus);
      else if ((te == 10 || (te == 1 && missoes.pedeAPe())) && meu) in.pressE = true; // sai do carro: esta etapa é a pé
      else if ((te == 10 || (te == 1 && missoes.pedeAPe())) && ee.estado == Estado::APE) { // vai a pé até o ponto (e paga no caixa)
        float mx, mz;
        if (missoes.marcador(mx, mz)) { player.teleport(RVec3(mx + 0.5f, mapa->height(mx, mz) + 0.4f, mz + 0.5f)); segurarT = 0.5f; if (te == 10) eQuadro = true; }
      }
      else if ((te == 1 || te == 3) && meu) { float mx, mz; if (missoes.marcador(mx, mz)) levar(mx + 3, mz + 3, 0); }
      else if (te == 4 && meu && alvoIdx >= 0) { // encosta atrás do fujão
        const float hx = std::sin(transito.yaw[std::size_t(alvoIdx)]), hz = std::cos(transito.yaw[std::size_t(alvoIdx)]);
        meu->teleport(phys, transito.x[std::size_t(alvoIdx)] - hx * 5.5f, transito.y[std::size_t(alvoIdx)] + 0.6f, transito.z[std::size_t(alvoIdx)] - hz * 5.5f, transito.yaw[std::size_t(alvoIdx)]);
      }
      else if (te == 5 && procurado.level > 0 && (fugaT += dt) > 2.f) { procurado = Wanted{}; fugaT = 0; }
      else if (te == 6 && meu) {
        if (!taxi.on) taxi.toggle(true, bus);
        else if (taxi.estado == Taxi::BUSCANDO) levar(taxi.paxX + 2, taxi.paxZ + 2, 0);
        else if (taxi.estado == Taxi::LEVANDO) levar(taxi.destX + 3, taxi.destZ + 3, 0);
      }
      else if (te == 7) tecla = 2; // escolhe ficar com a maleta (cobre a fuga + esconderijo)
    }

    // ---- --fotos-lugares: leva o carro até cada lugar do Guia, espera o bloco carregar e fotografa do alto ----
    float fotoLX = 0, fotoLZ = 0; bool fotoLugarAgora = false;
    if (testeFotos && usaMapa) {
      if (ee.estado != Estado::DIRIGINDO) ee.forcar(player, &carros[0], bus);
      else {
        // ATJ_FOTOS=catedral,mercadao: só esses lugares (para comparar rápido)
        auto pulado = [&](int i) { const char *f = std::getenv("ATJ_FOTOS"); return f && !std::strstr(f, guia.lugares[std::size_t(i)].id.c_str()); };
        while (fotoI < int(guia.lugares.size()) && ((!lugaresIdx.get(fotoI, fotoLX, fotoLZ) && lugaresIdx.finished()) || pulado(fotoI))) ++fotoI;
        if (fotoI >= int(guia.lugares.size())) break;
        if (lugaresIdx.get(fotoI, fotoLX, fotoLZ)) {
          const bool pronto = mapa->ready(fotoLX, fotoLZ);
          ee.carro->teleport(phys, fotoLX + 4, mapa->height(fotoLX + 4, fotoLZ + 4) + 40.f, fotoLZ + 4, 0); // fica no alto, fora da foto
          fotoEspera = pronto ? fotoEspera + dt : 0.f;
          fotoLugarAgora = fotoEspera > 2.5f; // bloco pronto e vizinhos assentados
        }
      }
    }

    // ---- entrar/sair (máquina de estados) ----
    ee.update(phys, player, cars, 5, in.pressE, dt, bus);

    // ---- comandos para o carro ou para o jogador, e física em passo fixo ----
    DriveInput drv{};
    if (ee.estado == Estado::DIRIGINDO) { drv.throttle = std::max(0.f, in.fwd); drv.brake = std::max(0.f, -in.fwd); drv.steer = in.side; drv.handbrake = in.handbrake ? 1.f : 0.f; }
    else if (ee.carro) drv.brake = 1; // entrando/saindo: freia
    for (Vehicle *v : cars) v->drive(phys, v == ee.carro ? drv : DriveInput{0, 0, 0.3f, 1});
    FootInput foot{};
    if (ee.estado == Estado::APE) { // a pé: o comando é relativo à câmera
      const float cy = std::cos(yaw), sy = std::sin(yaw);
      foot.mx = -sy * in.fwd + cy * in.side; foot.mz = -cy * in.fwd - sy * in.side;
      const float l = std::sqrt(foot.mx * foot.mx + foot.mz * foot.mz); if (l > 1) { foot.mx /= l; foot.mz /= l; }
      foot.run = in.run;
    }
    acc += dt;
    while (acc >= STEP) {
      if (ee.estado == Estado::APE) player.updateFoot(phys, foot, STEP);
      phys.step(STEP);
      acc -= STEP;
    }

    // ---- mapa: pede/solta blocos em volta de quem está jogando (threads fazem o trabalho pesado) ----
    const Vector3 foco = ee.estado == Estado::DIRIGINDO ? car.position(phys) : player.position();
    if (mapa) mapa->update(foco.x, foco.z);
    // malha viária refeita só quando um bloco entrou/saiu (quadro de carregamento)
    if (mapa && mapa->version != grafoVer) { grafoVer = mapa->version; mapa->roadLists(listas); grafo.build(listas); mapa->busy = true; }
    {
      const Vector3 camF = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
      const bool dirigindo = ee.estado == Estado::DIRIGINDO;
      const Vector3 cp = dirigindo ? ee.carro->position(phys) : player.position();
      const float cv = dirigindo ? ee.carro->speed(phys) : -1.f;
      if (mapa) {
        transito.update(phys, grafo, ter, procurado, bus, dt, foco.x, foco.z, cv, camF, simT);
        pedestres.update(grafo, ter, procurado, bus, dt, foco.x, foco.z, cp.x, cp.z, cv, camF);
      }
      // procurado: preso se ficar 3 s parado com viatura colada; a polícia perde o rastro longe por 12 s
      if (procurado.level > 0) {
        const float dp = transito.nearestPolice(foco.x, foco.z);
        const float vel = dirigindo ? std::fabs(cv) : player.speed;
        procurado.cercado = (dp < 7.f && vel < 2.f) ? procurado.cercado + dt : std::max(0.f, procurado.cercado - dt);
        if (procurado.cercado > 3.f) { procurado = Wanted{}; dinheiro *= 0.9f; bus.push({Ev::Preso}); }
        procurado.semPolicia = dp > 140.f ? procurado.semPolicia + dt : 0.f;
        if (procurado.semPolicia > 12.f) { --procurado.level; procurado.semPolicia = 0; if (procurado.level == 0) bus.push({Ev::PoliciaPerdeu}); }
      }
      // NPCs com nome nos lugares por perto (nascer monta textos: quadro de troca)
      if (mapa && npcs.update(dt, foco.x, foco.z, *mapa, grafo, ter)) mapa->busy = true;
      // táxi
      const bool noTaxi = dirigindo && ee.carro->type == CarType::TAXI;
      if (teclaT) taxi.toggle(noTaxi, bus);
      if (mapa) dinheiro += taxi.update(dt, noTaxi, cp.x, cp.z, cv < 0 ? 0 : cv, procurado.level, grafo, ter, lugaresIdx, guia, bus);
      // missões: contexto → motor (Lua só nas transições) → comandos de volta
      if (temMissoes) {
        MissionCtx mc; mc.px = cp.x; mc.pz = cp.z; mc.dirigindo = dirigindo; mc.tipoCarro = dirigindo ? int(ee.carro->type) : -1;
        mc.vel = dirigindo ? std::fabs(cv) : player.speed; mc.procurado = procurado.level; mc.corridasTaxi = taxi.corridas; mc.tecla = tecla;
        mc.e = eQuadro && ee.estado == Estado::APE;
        if (alvoIdx >= 0 && transito.act[std::size_t(alvoIdx)] && transito.alvo[std::size_t(alvoIdx)]) {
          mc.alvoIdx = alvoIdx; mc.alvoX = transito.x[std::size_t(alvoIdx)]; mc.alvoZ = transito.z[std::size_t(alvoIdx)];
          if (alvoDest >= 0) mc.alvoChegou = std::hypot(mc.alvoX - grafo.nodes[std::size_t(alvoDest)].x, mc.alvoZ - grafo.nodes[std::size_t(alvoDest)].z) < 25.f;
        }
        MissionCmd cmd;
        missoes.update(mc, cmd, dt, bus);
        if (cmd.setProcurado >= 0) { procurado = Wanted{}; procurado.level = cmd.setProcurado; }
        dinheiro += cmd.dinheiro;
        if (cmd.aviso) { std::snprintf(toast, sizeof toast, "%s · R$ %.2f", cmd.aviso, double(-cmd.dinheiro)); toastT = 4; }
        if (cmd.removerAlvo && alvoIdx >= 0) { transito.removeAlvo(phys, alvoIdx); alvoIdx = -1; }
        if (cmd.spawnAlvo) { // o fujão sai 60 m à frente, na rua, e corre para o destino
          alvoDest = grafo.nearestNode(cmd.alvoAteX, cmd.alvoAteZ);
          alvoIdx = transito.spawnAlvo(phys, grafo, ter, cmd.alvoDeX + camF.x * 60.f, cmd.alvoDeZ + camF.z * 60.f, alvoDest);
        }
        if (alvoIdx >= 0) transito.freio[std::size_t(alvoIdx)] = cmd.freioAlvo;
        if (missoes.mudou) { missoes.mudou = false; if (mapa) mapa->busy = true;
          if (testeMissoes) std::printf("[%6.1f s] missao %d/%d etapa %d (tipo %d): %s\n", simT, missoes.missao() + 1, missoes.total(), missoes.etapa(), missoes.tipoEtapa(), missoes.objetivo()), std::fflush(stdout); }
      }
      // Guia: chegou perto de um lugar pela 1ª vez → curiosidade
      if (mapa && int(simT * 2) != int((simT - dt) * 2)) // 2×/s
        for (int i = 0; i < int(guia.lugares.size()) && i < 64; ++i) {
          float lx, lz;
          if (visitado[std::size_t(i)] || !lugaresIdx.get(i, lx, lz) || std::hypot(lx - cp.x, lz - cp.z) > 45.f) continue;
          visitado[std::size_t(i)] = true; ++nVisitados;
          cardLugar = i; cardT = 9.f; bus.push({Ev::LugarVisitado, float(i)});
          if (gpsLugar == i) gpsLugar = -1;
        }
    }

    // ---- eventos → HUD (o HUD não conhece a máquina de estados) ----
    bus.drain([&](const Event &e) {
      if (temMissoes) { MissionCmd c2; missoes.onEvent(e, c2); }
      if (e.type == Ev::Batida) taxi.batida();
      switch (e.type) {
      case Ev::MissaoOk: {
        std::snprintf(toast, sizeof toast, "MISSÃO CONCLUÍDA! + R$ %.0f", e.b);
        if (!teste) { unsigned long long bits = 0; for (int i = 0; i < 64; ++i) if (visitado[std::size_t(i)]) bits |= 1ull << i;
          SaveFileText(arquivoSave().c_str(), TextFormat("missao=%d dinheiro=%.2f visitados=%llu\n", missoes.missao(), dinheiro + e.b, bits)); }
        Som::batida(0.2f);
        break;
      }
      case Ev::MissaoFalhou: std::snprintf(toast, sizeof toast, "%s", missoes.objetivo()); break;
      case Ev::CorridaOk: std::snprintf(toast, sizeof toast, "Corrida de táxi: R$ %.2f%s", e.a, e.b > 0 ? " (com gorjeta)" : ""); break;
      case Ev::LugarVisitado: return;
      case Ev::EntrouNoCarro: std::snprintf(toast, sizeof toast, "Entrou no carro (W acelera, S freia/ré, Espaço freio de mão)"); entrou = true; break;
      case Ev::SaiuDoCarro: std::snprintf(toast, sizeof toast, "Saiu do carro"); saiu = true; break;
      case Ev::EntradaRecusada: std::snprintf(toast, sizeof toast, "Carro andando rápido demais para entrar (%.0f km/h)", e.a * 3.6f); break;
      case Ev::SaidaBloqueada: std::snprintf(toast, sizeof toast, e.a < 0 ? "Sem espaço para sair dos dois lados" : "Pare o carro para sair"); break;
      case Ev::Batida: Som::batida(std::fmin(1.f, e.a / 15.f)); std::snprintf(toast, sizeof toast, e.b > 0 ? "Bateu na viatura! Procurado +1" : "Batida a %.0f km/h", e.a * 3.6f); break;
      case Ev::Atropelou: std::snprintf(toast, sizeof toast, "Atropelamento! A polícia foi chamada"); break;
      case Ev::Preso: std::snprintf(toast, sizeof toast, "PRESO! Pagou 10%% de fiança"); break;
      case Ev::PoliciaPerdeu: std::snprintf(toast, sizeof toast, "A polícia perdeu você de vista"); break;
      default: break;
      }
      toastT = 3;
    });
    toastT -= dt; cardT -= dt;
    if (IsKeyPressed(KEY_F3)) debugHud = !debugHud;

    // ---- câmera em terceira pessoa (porte do CameraRig.js do jogo web) ----
    // a pé: 4,2 m, mira no ombro (1,55 m); no carro: 8 m + 0,08 × velocidade e, 1 s sem mexer na câmera, ela volta
    // sozinha para trás do carro (pitch 0,28); o campo de visão abre com a velocidade (70° + 0,35 × m/s)
    Vector3 target;
    camOcioso = (in.lookYaw != 0 || in.lookPitch != 0) ? 0.f : camOcioso + dt;
    float vCarro = 0;
    if (ee.estado == Estado::DIRIGINDO) {
      target = ee.carro->position(phys); target.y += 1.2f;
      vCarro = std::fabs(ee.carro->speed(phys));
      if (camOcioso > 1.f) {
        const Vector3 f = ee.carro->forward(phys);
        const float want = std::atan2(-f.x, -f.z); // atrás do carro
        float diff = want - yaw; while (diff > PI) diff -= 2 * PI; while (diff < -PI) diff += 2 * PI;
        yaw += diff * std::min(1.f, 2.5f * dt);
        pitch += (0.28f - pitch) * std::min(1.f, 2.f * dt);
      }
      maxSpeed = std::max(maxSpeed, std::fabs(car.speed(phys)) * 3.6f);
      maxDist = std::max(maxDist, Vector3Distance(car.position(phys), carStart));
    } else { target = player.position(); target.y += 1.55f; }
    {
      const float wantD = ee.estado == Estado::DIRIGINDO ? 8.f + vCarro * 0.08f : 4.2f;
      camDist += (wantD - camDist) * std::min(1.f, 3.f * dt);
      const float fov = 70.f + vCarro * 0.35f;
      cam.fovy += (fov - cam.fovy) * std::min(1.f, 3.f * dt);
    }
    if (camDbg > 0) camDist = camDbg;
    cam.target = target;
    cam.position = {target.x + std::sin(yaw) * std::cos(pitch) * camDist, target.y + std::sin(pitch) * camDist, target.z + std::cos(yaw) * std::cos(pitch) * camDist};
    { // câmera não atravessa parede: raio do alvo até a câmera só contra o que é estático (prédios, muros, chão)
      const JPH::RRayCast ray{JPH::RVec3(target.x, target.y, target.z), JPH::Vec3(cam.position.x - target.x, cam.position.y - target.y, cam.position.z - target.z)};
      JPH::RayCastResult hit;
      const JPH::SpecifiedObjectLayerFilter soEstatico(Layer::STATIC);
      if (phys.sys.GetNarrowPhaseQuery().CastRay(ray, hit, {}, soEstatico)) {
        const float k = std::max(0.08f, hit.mFraction - 0.3f / std::max(camDist, 0.5f)); // 30 cm antes da parede
        cam.position = {target.x + (cam.position.x - target.x) * k, target.y + (cam.position.y - target.y) * k, target.z + (cam.position.z - target.z) * k};
      }
    }
    if (usaMapa) { const float g = mapa->height(cam.position.x, cam.position.z) + 0.5f; if (cam.position.y < g) cam.position.y = g; } // não entra no morro
    // teste no mapa: duas fotos antes do roteiro (vista do alto e a fila de carros)
    bool fotoAlto = false, fotoCarros = false;
    if (testeMapa && !shotAlto && simT > 0.4f) { fotoAlto = true; cam.target = {roadPos.x, roadPos.y, roadPos.z}; cam.position = {roadPos.x + 170, roadPos.y + 130, roadPos.z + 170}; }
    else if (testeMapa && !shotCarros && simT > 0.8f) {
      fotoCarros = true;
      const Vector3 mid{roadPos.x - fx * 15, roadPos.y + 0.6f, roadPos.z - fz * 15};
      cam.target = mid; cam.position = {mid.x + rx * 9 + fx * 9, mid.y + 3.5f, mid.z + rz * 9 + fz * 9};
    }
    if (fotoLugarAgora) { // mesmo enquadramento das capturas do jogo JS: de cima, a ~45°
      const float h = mapa->height(fotoLX, fotoLZ);
      if (fotoFase == 0) { cam.target = {fotoLX, h + 6, fotoLZ}; cam.position = {fotoLX + 55, h + 60, fotoLZ + 55}; }
      else { // ao nível da rua: da rua mais perto, olhando para o lugar
        Vector3 rp; float rh;
        if (!mapa->nearestRoad(fotoLX + 20, fotoLZ + 20, rp, rh)) rp = {fotoLX + 20, h, fotoLZ + 20};
        cam.position = {rp.x, mapa->height(rp.x, rp.z) + 2.2f, rp.z}; cam.target = {fotoLX, h + 5, fotoLZ};
      }
    }
    // teste: perseguição — câmera do alto mostrando a viatura mais perto e o jogador
    bool fotoPolicia = false;
    if (testeMapa && tPerseg > 0 && !shotPolicia && transito.police() > 0 && transito.nearestPolice(foco.x, foco.z) < 45.f) {
      int k = -1; float bd = 1e9f;
      for (int i = 0; i < Traffic::N; ++i) if (transito.act[i] && transito.cop[i]) { const float d = std::hypot(transito.x[i] - foco.x, transito.z[i] - foco.z); if (d < bd) { bd = d; k = i; } }
      if (k >= 0) {
        fotoPolicia = true;
        const Vector3 mid{(transito.x[k] + foco.x) * 0.5f, transito.y[k], (transito.z[k] + foco.z) * 0.5f};
        cam.target = mid; cam.position = {mid.x + 14, mid.y + 11, mid.z + 14};
      }
    }
    Fog::frame(fog, cam.position);
    // ---- hora do dia → cores do céu, do sol e da luz ambiente (Timecyc, sem alocar) ----
    if (!teste && !horaFixa) { hora += dt / 120.f; if (hora >= 24.f) { hora -= 24.f; ++dia; } }
    const Timecyc::Amostra tc = Timecyc::sample(hora);
    const Vector3 sunDir = Timecyc::sunDirection(hora);
    Fog::vec3u(fog.sh, fog.locFogCol, tc.horizon);
    Fog::vec3u(fog.sh, fog.locSun, sunDir);
    Fog::vec3u(fog.sh, fog.locSunCol, Vector3Scale(tc.sun, tc.sunI * 0.40f));
    Fog::vec3u(fog.sh, fog.locAmbSky, Vector3Scale(tc.ambSky, tc.ambI * 0.50f));
    Fog::vec3u(fog.sh, fog.locAmbGround, Vector3Scale(tc.ambGround, tc.ambI * 0.50f));
    Fog::vec3u(fog.sh, fog.locSkyRefl, Vector3Lerp(tc.horizon, tc.skyTop, 0.45f));
    Fog::floatu(fog.sh, fog.locNight, tc.night);
    Fog::floatu(fog.sh, fog.locTime, simT);

    // ---- desenho ----
    BeginDrawing();
    // sombra do sol: prédios, árvores e carros perto da câmera, vistos do sol (mapa de profundidade)
    const bool comSombra = sombraOn && mapa && sombra.ok && sunDir.y > 0.08f;
    if (comSombra) {
      const Vector3 fw = Vector3Normalize(Vector3{cam.target.x - cam.position.x, 0, cam.target.z - cam.position.z});
      const Vector3 fc = Vector3Add(cam.target, Vector3Scale(fw, 60.f));
      Shadow::begin(sombra, fc, sunDir);
      mapa->drawCasters(fc, Shadow::AREA * 0.75f, fog.depth);
      dom.drawCasters(fog.depth);
      for (Vehicle *v : cars) v->draw(phys, sombraMat);
      transito.draw(sombraMat, simT);
      Shadow::end();
    }
    Shadow::bind(sombra, fog, comSombra);
    if (posOn) Post::begin(post, linhasCena > 0 ? std::fmin(1.f, linhasCena / float(GetScreenHeight())) : 1.f); // celular: menos linhas, esticadas
    ClearBackground(Timecyc::toColor(tc.horizon));
    DrawRectangleGradientV(0, 0, posOn ? post.w : GetScreenWidth(), (posOn ? post.h : GetScreenHeight()) / 2, Timecyc::toColor(tc.skyTop), Timecyc::toColor(tc.horizon)); // céu
    BeginMode3D(cam);
    if (mapa) mapa->draw(cam, fog.sh); else world.draw();
    dom.draw(cam.position);
    { // sombra de contato embaixo de pessoas e carros (como o BlobShadows do JS)
      auto chao = [&](float x, float z) { return mapa ? mapa->height(x, z) : 0.f; };
      Manchas::begin();
      if (ee.estado == Estado::APE) { const Vector3 pp = player.position(); Manchas::add(manchas, pp.x, chao(pp.x, pp.z), pp.z, 0.95f, 0.95f, 0); }
      for (int i = 0; i < Peds::N; ++i)
        if (pedestres.act[std::size_t(i)] && Vector3Distance(cam.position, Vector3{pedestres.x[std::size_t(i)], cam.position.y, pedestres.z[std::size_t(i)]}) < 90.f)
          Manchas::add(manchas, pedestres.x[std::size_t(i)], chao(pedestres.x[std::size_t(i)], pedestres.z[std::size_t(i)]), pedestres.z[std::size_t(i)], 0.85f, 0.85f, 0);
      for (int i = 0; i < Traffic::N; ++i)
        if (transito.act[std::size_t(i)]) Manchas::add(manchas, transito.x[std::size_t(i)], chao(transito.x[std::size_t(i)], transito.z[std::size_t(i)]), transito.z[std::size_t(i)], 2.3f, 4.9f, transito.yaw[std::size_t(i)]);
      for (Vehicle *v : cars) { const Vector3 c = v->position(phys), f = v->forward(phys); Manchas::add(manchas, c.x, chao(c.x, c.z), c.z, 2.3f, 4.9f, std::atan2(f.x, f.z)); }
      Manchas::end();
    }
    for (Vehicle *v : cars) v->draw(phys, carMat);
    transito.draw(carMat, simT);
    gente.comecar(cam.position);
    pedestres.draw(carMat);
    if (mapa) mapa->drawSigns(cam, signTex.data(), int(signTex.size()));
    taxi.draw(pedestres, carMat, simT);
    npcs.draw(pedestres, carMat);
    { // coluna de luz no destino (missão > táxi > GPS do Guia)
      float bx, bz; bool tem = temMissoes && missoes.marcador(bx, bz);
      Color bc{255, 212, 0, 110};
      if (!tem && taxi.marcador(bx, bz)) { tem = true; bc = Color{255, 240, 120, 110}; }
      if (!tem && gpsLugar >= 0 && lugaresIdx.get(gpsLugar, bx, bz)) { tem = true; bc = Color{255, 140, 26, 110}; }
      if (tem) { const float h = mapa ? mapa->height(bx, bz) : 0; DrawCylinder({bx, h, bz}, 1.6f, 1.6f, 70.f, 12, bc); marcX = bx; marcZ = bz; temMarc = true; } else temMarc = false;
    }
    player.draw(dt);
    dom.drawVidro(cam.position);
    EndMode3D();
    if (posOn) Post::end(post, simT);
    BeginMode2D(Camera2D{{0, 0}, {0, 0}, 0.f, gUi}); // HUD no espaço lógico (ver gUi)
    // ================= HUD (estilo do jogo JS: Inter, cartões escuros, relógio, estrelas, minimapa redondo) =================
    {
      const Font &FR = fontes.reg, &FB = fontes.bold;
      const int W = int(uiW()), H = int(uiH());
      // celular: layout do JS no celular (hud.css, "pointer: coarse"); PC: layout do JS no PC
      const bool cel = Plataforma::celular();
      const Vector3 pp = ee.estado == Estado::DIRIGINDO ? ee.carro->position(phys) : player.position();
      // relógio (topo, centro): hora do jogo · dia · sol/lua
      {
        const int hh = int(hora), mm = int((hora - hh) * 60.f);
        const char *rel = TextFormat("%02d:%02d  ·  Dia %d", hh, mm, dia);
        const float tr = cel ? 14.f : 19.f, ch = cel ? 24.f : 32.f, y0 = cel ? H - 30.f - ch : 10.f; // celular: embaixo, no centro
        const float lw = Hud::largura(FB, rel, tr) + (cel ? 44 : 58);
        Hud::cartao(W / 2.f - lw / 2, y0, lw, ch, 170);
        Hud::texto(FB, rel, W / 2.f - lw / 2 + (cel ? 10 : 14), y0 + (ch - tr) / 2 - 1, tr, RAYWHITE, false);
        const float ix = W / 2.f + lw / 2 - (cel ? 15 : 20), iy = y0 + ch / 2;
        if (tc.night < 0.5f) { DrawCircleV({ix, iy}, 6.5f, Color{255, 214, 90, 255}); for (int k = 0; k < 8; ++k) { const float a = k * 0.785f; DrawLineEx({ix + std::cos(a) * 8.5f, iy + std::sin(a) * 8.5f}, {ix + std::cos(a) * 11.f, iy + std::sin(a) * 11.f}, 1.6f, Color{255, 214, 90, 255}); } }
        else { DrawCircleV({ix, iy}, 7.f, Color{230, 232, 240, 255}); DrawCircleV({ix + 3.5f, iy - 2.5f}, 6.f, Color{18, 20, 24, 255}); }
      }
      // procurado (estrelas) e dinheiro (topo, direita)
      for (int st = 0; st < 5; ++st) {
        const float er = cel ? 9.5f : 13.f, sx = cel ? W - 18 - er - (4 - st) * 24.f : W - 156 + st * 30.f, sy = cel ? 28.f : 30.f;
        Hud::estrela(sx + 1.5f, sy + 1.5f, er, Color{0, 0, 0, 110});
        const bool on = st < procurado.level, pisca = on && procurado.semPolicia < 1.f && int(simT * 3) % 2;
        Hud::estrela(sx, sy, er, on ? (pisca ? Color{255, 255, 255, 255} : Color{255, 212, 0, 255}) : Color{40, 42, 46, 200});
      }
      { const char *rs = Hud::reais(dinheiro); const float tm = cel ? 22.f : 30.f; Hud::texto(FB, rs, W - (cel ? 18 : 22) - Hud::largura(FB, rs, tm), cel ? 44.f : 52.f, tm, Color{120, 214, 96, 255}); }
      if (!cel) Hud::texto(FR, TextFormat("%d FPS  ·  F3 info", GetFPS()), W - 22 - Hud::largura(FR, TextFormat("%d FPS  ·  F3 info", GetFPS()), 14), 90, 14, Color{220, 220, 220, 190});
      // painel de depuração (F3)
      if (debugHud) {
        const char *est = ee.estado == Estado::APE ? "a pé" : ee.estado == Estado::ENTRANDO ? "entrando no carro" : ee.estado == Estado::DIRIGINDO ? "dirigindo" : "saindo do carro";
        Hud::cartao(14, 56, 430, 110, 190);
        Hud::texto(FB, "Auto Theft Jundiaí (C++ · raylib + Jolt)", 26, 64, 17, Color{255, 212, 0, 255}, false);
        Hud::texto(FR, TextFormat("Estado: %s   Velocidade: %.0f km/h", est, ee.estado == Estado::DIRIGINDO ? std::fabs(ee.carro->speed(phys)) * 3.6f : player.speed * 3.6f), 26, 88, 15, RAYWHITE, false);
        if (mapa) Hud::texto(FR, TextFormat("Mapa: %d blocos · %d prédios · %d ruas · baixando %d", mapa->chunks(), mapa->buildings(), mapa->roads(), mapa->pending()), 26, 108, 14, Color{190, 230, 190, 255}, false);
        if (mapa) Hud::texto(FR, TextFormat("trânsito %d (polícia %d) · pedestres %d · sombra %s", transito.active(), transito.police(), pedestres.active(), comSombra ? "sim" : "não"), 26, 128, 14, Color{200, 200, 200, 255}, false);
        Hud::texto(FR, "E entrar/sair · WASD · Shift correr · Espaço freio · T táxi · G Guia · H buzina", 26, 146, 13, LIGHTGRAY, false);
      }
      float yEsq = debugHud ? 176.f : 56.f;
      if (cel && temMissoes) { // #mission do JS: max 46vw, borda amarela à esquerda, título 15, objetivo 14
        const char *ti = missoes.terminou() ? "FIM — Auto Theft Jundiaí" : TextFormat("Missão %d/%d — %s", std::min(missoes.missao() + 1, missoes.total()), missoes.total(), missoes.titulo());
        const float mw = std::fmin(460.f, W * 0.46f), tw = mw - 28;
        const float h1 = Hud::quebrar(FB, ti, 0, 0, tw, 15, WHITE, false), h2 = Hud::quebrar(FR, missoes.objetivo(), 0, 0, tw, 14, WHITE, false);
        const float mh = h1 + h2 + 16;
        Hud::cartao(18, 16, mw, mh, 140);
        DrawRectangleRounded({18, 16, 4, mh}, 1.f, 4, Color{255, 212, 0, 255});
        Hud::quebrar(FB, ti, 32, 22, tw, 15, Color{255, 212, 0, 255});
        Hud::quebrar(FR, missoes.objetivo(), 32, 24 + h1, tw, 14, RAYWHITE);
        yEsq = 16 + mh + 8;
        const auto &op = missoes.opcoes();
        for (std::size_t k = 0; k < op.size(); ++k) {
          const float oh = Hud::quebrar(FR, op[k].c_str(), 0, 0, tw, 14, WHITE, false) + 12;
          Hud::cartao(18, yEsq, mw, oh, 175); Hud::quebrar(FR, op[k].c_str(), 32, yEsq + 6, tw, 14, Color{255, 230, 160, 255}); yEsq += oh + 6;
        }
      }
      // táxi e destino (esquerda, topo)
      if (taxi.linha()[0]) { const float lw = Hud::largura(FR, taxi.linha(), 16) + 28; Hud::cartao(14, yEsq, lw, 30, 180); Hud::texto(FR, taxi.linha(), 28, yEsq + 6, 16, Color{255, 240, 120, 255}, false); yEsq += 38; }
      if (temMarc) { const char *d = TextFormat("Destino: %.0f m", std::hypot(marcX - pp.x, marcZ - pp.z)); const float lw = Hud::largura(FR, d, 16) + 28; Hud::cartao(14, yEsq, lw, 30, 180); Hud::texto(FR, d, 28, yEsq + 6, 16, Color{255, 200, 120, 255}, false); }
      // missão: título + objetivo (topo, centro, abaixo do relógio)
      if (temMissoes && (!cel || missoes.terminou())) {
        const char *ti = missoes.terminou() ? "FIM — Auto Theft Jundiaí" : TextFormat("Missão %d/%d · %s", std::min(missoes.missao() + 1, missoes.total()), missoes.total(), missoes.titulo());
        const float lw = std::fmax(Hud::largura(FB, ti, 20), Hud::largura(FR, missoes.objetivo(), 16)) + 40;
        if (!cel) {
          Hud::cartao(W / 2.f - lw / 2, 50, lw, 62, 185);
          Hud::textoCentro(FB, ti, W / 2.f, 57, 20, Color{255, 212, 0, 255});
          Hud::textoCentro(FR, missoes.objetivo(), W / 2.f, 84, 16, RAYWHITE);
        }
        const auto &op = missoes.opcoes();
        for (std::size_t k = 0; !cel && k < op.size(); ++k) { Hud::cartao(W / 2.f - 300, 122 + k * 40.f, 600, 34, 190); Hud::texto(FR, op[k].c_str(), W / 2.f - 286, 129 + k * 40.f, 18, Color{255, 230, 160, 255}, false); }
        if (missoes.terminou()) { // tela final
          Hud::cartao(W / 2.f - 290, 130, 580, 220, 215);
          Hud::textoCentro(FB, "Você zerou Auto Theft Jundiaí!", W / 2.f, 148, 28, Color{255, 212, 0, 255});
          Hud::textoCentro(FR, TextFormat("Tempo: %d min  ·  Ganhou: %s", int(missoes.tempoTotal / 60), Hud::reais(missoes.ganho)), W / 2.f, 200, 18, RAYWHITE);
          Hud::textoCentro(FR, TextFormat("Batidas: %d  ·  Atropelamentos: %d  ·  Prisões: %d", missoes.batidas, missoes.atropelamentos, missoes.prisoes), W / 2.f, 230, 18, RAYWHITE);
          Hud::textoCentro(FR, TextFormat("Lugares do Guia visitados: %d/%d  ·  Corridas de táxi: %d", nVisitados, int(guia.lugares.size()), taxi.corridas), W / 2.f, 260, 18, RAYWHITE);
          Hud::textoCentro(FR, "Modo livre: continue explorando Jundiaí", W / 2.f, 306, 16, LIGHTGRAY);
        }
      }
      // cartão da direita: ligação da missão ou curiosidade do Guia
      if (temMissoes && missoes.ligacaoT > 0) {
        const float cw = cel ? std::fmin(420.f, W * 0.42f) : 360.f, tt = cel ? 14.f : 16.f, th = Hud::quebrar(FR, missoes.ligacaoTexto(), 0, 0, cw - 32, tt, WHITE, false);
        const float x = cel ? W / 2.f - cw / 2 : W - cw - 18, y = cel ? H - 64 - (th + 44) : 118.f;
        Hud::cartao(x, y, cw, th + (cel ? 44 : 50), 210);
        Hud::texto(FB, TextFormat("Ligação · %s", missoes.ligacaoDe()), x + 16, y + 10, cel ? 15 : 18, Color{125, 230, 110, 255}, false);
        Hud::quebrar(FR, missoes.ligacaoTexto(), x + 16, y + (cel ? 32 : 36), cw - 32, tt, Color{235, 235, 235, 255});
      } else if (cardT > 0 && cardLugar >= 0) {
        const auto &Lg = guia.lugares[std::size_t(cardLugar)];
        const char *rod = TextFormat("(%d/%d lugares de Jundiaí visitados)", nVisitados, int(guia.lugares.size()));
        const float cw = cel ? std::fmin(420.f, W * 0.42f) : 330.f, t1 = Hud::quebrar(FB, Lg.nome.c_str(), 0, 0, cw - 54, 18, WHITE, false), t2 = Hud::quebrar(FR, Lg.texto.c_str(), 0, 0, cw - 32, 15, WHITE, false);
        const float ch = t1 + t2 + 46, x = cel ? W / 2.f - cw / 2 : W - cw - 18, y = cel ? H - 64 - ch : 118.f;
        Hud::cartao(x, y, cw, ch, 215);
        DrawCircleV({x + 22, y + 20}, 6.5f, Color{226, 60, 52, 255}); Hud::tri({x + 16.5f, y + 22}, {x + 22, y + 31}, {x + 27.5f, y + 22}, Color{226, 60, 52, 255}); DrawCircleV({x + 22, y + 20}, 2.4f, WHITE);
        Hud::quebrar(FB, Lg.nome.c_str(), x + 38, y + 10, cw - 54, 18, Color{125, 230, 110, 255});
        Hud::quebrar(FR, Lg.texto.c_str(), x + 16, y + 16 + t1, cw - 32, 15, Color{235, 235, 235, 255});
        Hud::texto(FR, rod, x + 16, y + 20 + t1 + t2, 13, Color{190, 190, 190, 255}, false);
      }
      // aviso rápido (baixo, centro)
      if (cel && toastT > 0 && toast[0]) { // #toast do JS: letra grande no alto, abaixo do cartão da missão
        const float lw = std::fmin(W * 0.56f, Hud::largura(FB, toast, 18)), ty = std::fmax(H * 0.18f, yEsq + 4);
        Hud::quebrar(FB, toast, W / 2.f - lw / 2, ty, lw + 1, 18, Color{150, 240, 130, 255}, true, true); }
      else if (toastT > 0 && toast[0]) { const float lw = Hud::largura(FR, toast, 18) + 36; Hud::cartao(W / 2.f - lw / 2, H - 150, lw, 36, 200); Hud::textoCentro(FR, toast, W / 2.f, H - 142, 18, Color{150, 240, 130, 255}); }
      // diálogo com NPC / convite para falar
      if (dialogoT > 0) {
        dialogoT -= dt;
        const float dw = cel ? std::fmin(420.f, W * 0.42f) : 840.f, dtm = cel ? 14.f : 17.f, dh = Hud::quebrar(FR, dialogo, 0, 0, dw - 32, dtm, WHITE, false) + 22;
        const float dy = cel ? H - 64 - dh : H - 104.f;
        Hud::cartao(W / 2.f - dw / 2, dy, dw, dh, 210); Hud::quebrar(FR, dialogo, W / 2.f - dw / 2 + 16, dy + 10, dw - 32, dtm, RAYWHITE);
      }
      else if (ee.estado == Estado::APE) { const int k = npcs.perto(pp.x, pp.z); if (k >= 0) { const char *t = TextFormat("[E] Falar com %s", npcs.quem(k)); const float tp = cel ? 16.f : 18.f, lw = Hud::largura(FR, t, tp) + 32, yp = cel ? H * 0.6f : H - 96.f; Hud::cartao(W / 2.f - lw / 2, yp, lw, tp + 16, 200); Hud::textoCentro(FR, t, W / 2.f, yp + 7, tp, RAYWHITE); } }
      // menu do Guia de Jundiaí
      if (guiaAberto) {
        // celular: tela cheia escura (#guia do JS), linhas de 30 px com rolagem; PC: cartão com a descrição embaixo
        const float gy0 = cel ? 74.f : 118.f, gh = cel ? 30.f : 22.f, gfim = cel ? H - 24.f : H - 130.f, gt = cel ? 15.f : 16.f, gx = cel ? 22.f : 70.f;
        if (cel) DrawRectangle(0, 0, W, H, Color{11, 15, 20, 245}); else Hud::cartao(40, 40, W - 80.f, H - 80.f, 235);
        Hud::texto(FB, TextFormat("Guia de Jundiaí  (%d/%d visitados)", nVisitados, int(guia.lugares.size())), cel ? 22.f : 64.f, cel ? 16.f : 56.f, cel ? 22.f : 24.f, Color{255, 212, 0, 255}, false);
        Hud::texto(FR, toque.on ? "arraste para rolar · toque num lugar para marcar no GPS · GUIA fecha" : "setas escolhem · Enter marca no GPS · G fecha", cel ? 22.f : 64.f, cel ? 46.f : 88.f, cel ? 13.f : 15.f, LIGHTGRAY, false);
        const int t0 = int(guiaTopo);
        for (int i = t0; i < int(guia.lugares.size()); ++i) {
          float lx, lz; const bool ok = lugaresIdx.get(i, lx, lz);
          const float yy = gy0 + (i - t0) * gh;
          if (yy + gh > gfim + 1) break;
          if (cel) DrawRectangleRounded({gx - 8, yy + 1, W - 2 * gx - 50.f, gh - 4}, 0.35f, 6, i == gpsLugar ? Color{255, 140, 26, 60} : Color{255, 255, 255, 18});
          else if (i == guiaSel) DrawRectangleRounded({58, yy - 2, W - 116.f, 22}, 0.4f, 6, Color{255, 212, 0, 40});
          const float ty = cel ? yy + (gh - 4 - gt) / 2 : yy;
          Hud::texto(FR, TextFormat("%s  %s", visitado[std::size_t(i)] ? "✓" : "•", guia.lugares[std::size_t(i)].nome.c_str()), gx, ty, gt, !cel && i == guiaSel ? Color{255, 212, 0, 255} : visitado[std::size_t(i)] ? Color{140, 220, 120, 255} : RAYWHITE, false);
          const char *dd = ok ? TextFormat("%.1f km", std::hypot(lx - pp.x, lz - pp.z) / 1000.f) : "procurando…";
          Hud::texto(FR, dd, (cel ? W - 2 * gx - 50.f + gx - 16 : W - 90.f) - Hud::largura(FR, dd, gt), ty, gt, Color{200, 200, 200, 255}, false);
        }
        if (!cel) Hud::quebrar(FR, guia.lugares[std::size_t(guiaSel)].texto.c_str(), 64, H - 120.f, W - 140.f, 16, Color{200, 220, 255, 255});
      }
      // minimapa redondo + nome da rua
      const bool guiaTela = cel && guiaAberto; // celular: o Guia ocupa a tela; minimapa, rua e velocímetro saem
      if (!guiaTela && grafo.edges.size() && !(testeMapa && (fotoAlto || fotoCarros || fotoPolicia))) {
        const float hd = ee.estado == Estado::DIRIGINDO ? std::atan2(ee.carro->forward(phys).x, ee.carro->forward(phys).z) : player.heading;
        if (cel) minimapa(grafo, transito, foco.x, foco.z, yaw, hd, temMarc, marcX, marcZ, simT, W - 14 - 60.f, 104 + 60.f, 60.f); // topo, direita, 120 px
        else minimapa(grafo, transito, foco.x, foco.z, yaw, hd, temMarc, marcX, marcZ, simT, 18 + 105.f, H - 30 - 105.f, 105.f);
      }
      if (mapa && !guiaTela) {
        if ((ruaT -= dt) <= 0) { ruaT = 0.5f; const char *n = mapa->nomeRua(foco.x, foco.z); std::snprintf(rua, sizeof rua, "%s", n ? n : "Jundiaí"); }
        if (cel) Hud::textoCentro(FB, rua, W / 2.f, H - 8 - 16.f, 14, RAYWHITE); // embaixo, no centro (abaixo do relógio)
        else Hud::texto(FB, rua, 250, H - 62.f, 20, RAYWHITE);
      }
      if (cel && !guiaTela && ee.estado == Estado::DIRIGINDO) { // velocímetro (#speed do JS no celular)
        const char *v = TextFormat("%d", int(std::fabs(ee.carro->speed(phys)) * 3.6f + 0.5f));
        const float vw = Hud::largura(FB, v, 30), uw = Hud::largura(FR, " km/h", 12);
        const float vx = W - 260.f; Hud::texto(FB, v, vx - vw - uw, H - 26 - 34.f, 30, RAYWHITE); Hud::texto(FR, " km/h", vx - uw, H - 26 - 18.f, 12, RAYWHITE);
      }
      // créditos dos dados (pequeno, rodapé)
      Hud::texto(FR, "Mapa © colaboradores do OpenStreetMap · Overture Maps Foundation · Relevo: AWS Terrain Tiles · Modelo humano \"Nathan Animated 003\" por Renderpeople (CC-BY 4.0) · Fonte Inter (OFL)", cel ? 18 : 14, H - (cel ? 10.f : 18.f), cel ? 7 : 11, Color{230, 230, 230, cel ? (unsigned char)120 : (unsigned char)150}, false);
    }
    if (toque.on) desenharToque(toque, fontes.bold, guiaAberto && Plataforma::celular());
    if (Plataforma::celular() || std::getenv("ATJ_FPS")) Hud::texto(fontes.reg, TextFormat("%d fps", GetFPS()), uiW() * 0.5f - 14.f, 4.f, 9, Color{230, 230, 230, 150}, false); // quadros por segundo (celular)
    EndMode2D();
    EndDrawing();

    // ---- som (só números atômicos para a thread de áudio) ----
    Som::update(ee.estado == Estado::DIRIGINDO ? ee.carro->speed(phys) : 0.f, std::max(0.f, in.fwd), ee.estado == Estado::DIRIGINDO,
                procurado.level > 0 ? transito.nearestPolice(foco.x, foco.z) : -1.f, !teste && (IsKeyDown(KEY_H) || toque.buzina));
    Som::ambiente(ee.estado == Estado::DIRIGINDO ? 0.f : player.speed, tc.night > 0.5f);

    // ---- fotos do teste (o PNG é gravado fora da medição de tempo) ----
    { // ATJ_FOTO_EM=2,12: capturas da tela nesses segundos do teste (tela-2.png, tela-12.png) — para comparar o HUD
      static float fotoEm[8]; static int nFotoEm = -1, proxFoto = 0;
      if (nFotoEm < 0) { nFotoEm = 0; if (const char *f = std::getenv("ATJ_FOTO_EM")) for (const char *q = f; *q && nFotoEm < 8;) { fotoEm[nFotoEm++] = float(std::atof(q)); while (*q && *q != ',') ++q; if (*q) ++q; } }
      const char *demo = std::getenv("ATJ_DEMO");
      if (demo && !teste && proxFoto < nFotoEm && simT >= fotoEm[proxFoto]) { screenshot(demo, TextFormat("jogo-%d.png", int(fotoEm[proxFoto]))); if (++proxFoto == nFotoEm) break; }
      if (teste && proxFoto < nFotoEm && simT >= fotoEm[proxFoto]) { screenshot(saida, TextFormat("tela-%d.png", int(fotoEm[proxFoto]))); ++proxFoto; fotoNoQuadro = true; }
    }
    if (fotoAlto) { shotAlto = true; screenshot(saida, "mapa-alto.png"); fotoNoQuadro = true; }
    if (fotoCarros) { shotCarros = true; screenshot(saida, "carros.png"); fotoNoQuadro = true; }
    if (teste && !shot0 && simT > scriptStart + 1.1f && ee.estado == Estado::APE && !entrou) { shot0 = true; screenshot(saida, "andando.png"); fotoNoQuadro = true; }
    if (teste && !shot1 && tDrive > 2.0f) { shot1 = true; screenshot(saida, "dirigindo.png"); fotoNoQuadro = true; }
    if (teste && saiu && !shot2) { shot2 = true; screenshot(saida, "saiu.png"); fotoNoQuadro = true; if (testeMapa) { procurado.add(2); tPerseg = simT; } }
    if (testeMapa && tPerseg > 0) { maxPolicia = std::max(maxPolicia, transito.police()); minDistPolicia = std::min(minDistPolicia, transito.nearestPolice(foco.x, foco.z)); }
    if (testeMapa) { maxTransito = std::max(maxTransito, transito.active()); maxPedestres = std::max(maxPedestres, pedestres.active()); }
    if (fotoLugarAgora) {
      screenshot(saida, TextFormat("%02d-%s%s.png", fotoI + 1, guia.lugares[std::size_t(fotoI)].id.c_str(), fotoFase ? "-rua" : ""));
      std::printf("foto %02d %s%s\n", fotoI + 1, guia.lugares[std::size_t(fotoI)].id.c_str(), fotoFase ? " (rua)" : ""); std::fflush(stdout);
      fotoNoQuadro = true;
      if (fotoFase == 0) { fotoFase = 1; fotoEspera = 2.0f; } else { fotoFase = 0; ++fotoI; fotoEspera = 0; }
    }
    if (fotoPolicia) { shotPolicia = true; screenshot(saida, "policia.png"); fotoNoQuadro = true; }

    // ---- medições do teste: quadros normais (sem bloco do mapa entrando/saindo) ----
    const double cpu = (GetTime() - t0) * 1000.0;
    const bool carregou = mapa && mapa->busy;
    if (++frames > 60) {
      if (carregou) ++carregando;
      else {
        allocLoop += Alloc::count() - a0; poolLoop += Alloc::poolHits() - p0;
        if (rastrear && Alloc::count() != a0 && nRastro++ < 25) std::printf("[aloc] quadro %d simT %.1f: %llu (missao %d etapa %d tipo %d, estado %d, taxi %d)\n", frames, simT, (unsigned long long)(Alloc::count() - a0), missoes.missao(), missoes.etapa(), missoes.tipoEtapa(), int(ee.estado), int(taxi.estado));
        if (rastrear && Alloc::count() != a0 && nRastro <= 25) { std::fflush(stdout); Alloc::mostrarQuadro(); }
        if (!fotoNoQuadro) { cpuSum += cpu; cpuMax = std::max(cpuMax, cpu); ++medidos; }
      }
    }
    { static const int qr = std::getenv("ATJ_RASTREAR_QUADRO") ? std::atoi(std::getenv("ATJ_RASTREAR_QUADRO")) : 200;
      if (frames == qr) Alloc::arm(20); } // diagnóstico opcional (ATJ_RASTREAR=1): pilhas das alocações a partir do quadro qr
    fotoNoQuadro = false;
    if (teste && simT >= testeSeg) break;
    if (testeMissoes && missoes.terminou() && (fimT += dt) > 2.f) { screenshot(saida, "fim.png"); break; }
  }

  int code = 0;
  if (teste) {
    medidos = std::max(1, medidos);
    std::printf("\n=== TESTE (C++%s) ===\n", testeMapa ? ", mapa real de Jundiai" : ", cidade de teste");
    if (mapa) std::printf("mapa: %d blocos · %d prédios · %d ruas (quadros com bloco entrando/saindo: %d)\n", mapa->chunks(), mapa->buildings(), mapa->roads(), carregando);
    std::printf("quadros: %d · tempo médio do quadro: %.2f ms · pior: %.2f ms\n", frames, cpuSum / medidos, cpuMax);
    std::printf("entrou no carro: %s · saiu do carro: %s · velocidade máx: %.0f km/h · distância do carro: %.1f m\n", entrou ? "sim" : "NAO", saiu ? "sim" : "NAO", maxSpeed, maxDist);
    std::printf("alocações no SISTEMA nos quadros normais (depois do aquecimento): %llu · blocos do pool reaproveitados: %.1f por quadro\n", (unsigned long long)allocLoop, double(poolLoop) / medidos);
    const bool mapaOk = !testeMapa || (mapa && mapa->buildings() > 500 && mapa->roads() > 100);
    const bool vidaOk = !testeMapa || (maxTransito >= 8 && maxPedestres >= 8 && maxPolicia >= 1);
    if (testeMapa) std::printf("trânsito (máx): %d · pedestres (máx): %d · viaturas na perseguição: %d · viatura mais perto: %.0f m\n", maxTransito, maxPedestres, maxPolicia, minDistPolicia);
    if (testeMapa) std::printf("mapa real carregado: %s\n", mapaOk ? "sim" : "NAO");
    code = (entrou && saiu && maxDist > 10 && allocLoop == 0 && mapaOk && vidaOk) ? 0 : 1;
    if (testeMissoes) {
      std::printf("missões: %d/%d concluídas · terminou o jogo: %s · lugares do Guia achados: %d/%d · corridas de táxi: %d · dinheiro: R$ %.0f\n",
                  missoes.missao(), missoes.total(), missoes.terminou() ? "sim" : "NAO", lugaresIdx.found(), int(guia.lugares.size()), taxi.corridas, dinheiro);
      code = (missoes.terminou() && allocLoop == 0) ? 0 : 1;
    }
    std::printf("%s\n", code == 0 ? "APROVADO" : "REPROVADO");
  }
  transito.unload(); pedestres.unload();
  for (Texture2D &t : signTex) UnloadTexture(t);
  mapa.reset();
  for (Vehicle &v : carros) v.unload();
  player.unload();
  if (!usaMapa) world.unload();
  gente.unload();
  UnloadShader(fog.sh); UnloadShader(fog.depth); Post::unload(post); Shadow::unload(sombra); Manchas::unload(manchas); Hud::unload(fontes);
  Som::shutdown();
  Http::shutdown();
  CloseWindow();
  return code;
}
