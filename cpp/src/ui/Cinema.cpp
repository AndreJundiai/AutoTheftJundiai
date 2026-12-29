#include "ui/Cinema.hpp"
#include "audio/Som.hpp"
#include "net/Http.hpp"
#include "platform/Plataforma.hpp"
#include "raymath.h"
#include "rlgl.h"
#include "world/Obra.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
using nlohmann::json;
constexpr const char *ATOS[] = {"fala", "poe", "vai", "faz", "vira", "some", "som", "treme", "riso", "letreiro", "camera"};
constexpr const char *SONS[] = {"papel", "sino", "maquina", "extintor", "riso1", "riso2", "", "trovao", "batida"}; // na ordem de Cinema::Efeito
constexpr float ANDA = 1.25f, CORRE = 3.4f, AVISO = 5.f /* s: "apague o celular" */, POR_FRASE = 3.2f, CORTE = 0.35f /* s de escuro entre cenas */;
bool cor(const std::string &h, Color &c) { unsigned v = 0; if (h.size() != 7 || h[0] != '#' || std::sscanf(h.c_str() + 1, "%6x", &v) != 1) return false; c = {(unsigned char)(v >> 16), (unsigned char)(v >> 8 & 255), (unsigned char)(v & 255), 255}; return true; }
int osso(const std::string &n) { constexpr std::pair<const char *, int> O[] = {{"quadril", 0}, {"peito", 2}, {"cabeca", 4}, {"mao", 12}}; for (const auto &o : O) if (n == o.first) return o.second; return -1; }
json abrir(const std::string &arq) { std::ifstream a(arq); return a ? json::parse(a, nullptr, false) : json(json::value_t::discarded); }
float volta(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
/** Luz de palco gravada na cor: topo claro, lados um pouco mais escuros e o pé sombreado. */
void iluminar(MeshData &m) { for (std::size_t i = 0; i < m.verts(); ++i) if (m.inf[i * 2] == Mat::INTERIOR) { const float nx = std::fabs(m.nrm[i * 3]), ny = m.nrm[i * 3 + 1], h = std::clamp(m.pos[i * 3 + 1] / 2.6f, 0.f, 1.f), k = ny > 0.5f ? 0.95f : ny < -0.5f ? 0.7f : (nx > 0.5f ? 0.72f : 0.92f) * (0.74f + 0.3f * std::sqrt(h)); for (int c = 0; c < 3; ++c) m.col[i * 4 + std::size_t(c)] = (unsigned char)(std::min(255.f, float(m.col[i * 4 + std::size_t(c)]) * k)); } }
}

// ---------------------------------------------------------------- roteiro
std::string Cinema::endereco() {
#ifdef __EMSCRIPTEN__
  return "cinema/";
#else
  const char *e = std::getenv("ATJ_CARTAZ"); return e ? e : "https://andrejundiai.github.io/AutoTheftJundiai/cpp/cinema/";
#endif
}
bool Cinema::nomeValido(const std::string &id) { return !id.empty() && id.size() < 40 && std::all_of(id.begin(), id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'; }); }
bool Cinema::ler(const std::string &pasta, const std::string &id, Filme &f, std::string *erro, const std::string &cenas) {
  const auto falha = [&](const std::string &m) { if (erro) *erro = id + ": " + m; TraceLog(LOG_WARNING, "ATJ: cinema: %s: %s", id.c_str(), m.c_str()); return false; };
  const json j = abrir(pasta + id + ".json"), c = abrir((cenas.empty() ? pasta : cenas) + "cenarios.json"); if (j.is_discarded() || c.is_discarded()) return falha("roteiro ou cenários ausentes");
  try {
    f = {}; f.id = id; f.titulo = j.at("titulo"); f.genero = j.value("genero", ""); f.creditos = j.value("creditos", ""); f.duracao = j.at("duracao");
    if (j.contains("narrador") && j["narrador"].is_object()) { f.vozNarra = j["narrador"].value("voz", "s")[0]; f.tomNarra = j["narrador"].value("tom", 1.f); }
    std::vector<std::string> nomesC, nomesO, nomesA; for (const auto &[k, v] : c.at("cenarios").items()) nomesC.push_back(k); for (const auto &[k, v] : c.at("objetos").items()) nomesO.push_back(k); for (const auto &[k, v] : c.at("adereco").items()) if (k[0] != '_') nomesA.push_back(k);
    const auto onde = [](const std::vector<std::string> &l, const std::string &n) { const auto i = std::find(l.begin(), l.end(), n); return i == l.end() ? -1 : int(i - l.begin()); };
    for (const auto &[k, v] : j.at("elenco").items()) {
      Figura g; g.id = k; g.nome = v.at("nome"); g.modelo = v.at("modelo"); g.voz = v.value("voz", "s")[0]; g.tom = v.value("tom", 1.f);
      for (const auto &a : v.value("aderecos", json::array())) { Color q; const int n = onde(nomesA, a.at(0)); if (n < 0 || !cor(a.at(1), q)) return falha("adereço de " + k); g.aderecos.push_back({n, q}); }
      f.figuras.push_back(std::move(g));
    }
    if (int(f.figuras.size()) > ATORES) return falha("atores demais");
    const auto figura = [&](const std::string &n) -> int { for (std::size_t i = 0; i < f.figuras.size(); ++i) if (f.figuras[i].id == n) return int(i); std::string base = n; while (!base.empty() && base.back() >= '0' && base.back() <= '9') base.pop_back(); const int o = onde(nomesO, base); if (o < 0) return -1; Figura g; g.id = n; g.objeto = o; f.figuras.push_back(g); return int(f.figuras.size()) - 1; };
    float soma = 0;
    for (const auto &q : j.at("cenas")) {
      Cena e; e.nome = q.at("nome"); e.musica = "musica_" + q.value("musica", std::string("calma")) + ".ogg"; e.dura = q.at("dura"); e.ini = soma; soma += e.dura; e.cenario = onde(nomesC, q.at("cenario")); if (e.cenario < 0 || !cor(q.value("luz", "#ffffff"), e.luz)) return falha("cenário de " + e.nome);
      float antes = 0;
      for (const auto &x : q.at("atos")) {
        Ato a; const std::string tp = x.at("ato"); int k = 0; while (k < 11 && tp != ATOS[k]) ++k; if (k == 11) return falha("ato desconhecido: " + tp); a.tipo = Ato::Tipo(k); a.em = x.at("em"); if (a.em < antes - 0.01f || a.em > e.dura) return falha("ato fora de hora em " + e.nome); antes = a.em;
        const std::string w = x.value("quem", std::string()); if (!w.empty() && (a.quem = figura(w)) < 0) return falha("quem é " + w + "?");
        a.s = x.value("s", 0.f); a.x = x.value("x", 0.f); a.y = x.value("y", SEM_Y); a.z = x.value("z", 0.f); a.yaw = x.value("yaw", 0.f) * DEG2RAD; a.texto = x.value("texto", std::string()); if (a.tipo == Ato::TREME) a.s = x.at("forca");
        if (const std::string cl = x.value("clipe", std::string()); !cl.empty()) { a.corre = cl == "correr"; const auto id2 = Multidao::clipePorNome(cl.c_str()); if (id2 == Multidao::PARADO && cl != "parado") return falha("gesto desconhecido: " + cl); a.clipe = int(id2); }
        if (a.tipo == Ato::SOM) { const std::string n = x.at("nome"); for (int i = 0; i < int(std::size(SONS)); ++i) if (n == SONS[i]) a.som = i; if (a.som < 0) return falha("som desconhecido: " + n); }
        if (a.tipo == Ato::CAMERA) { a.de = x.at("de").get<std::array<float, 6>>(); a.move = x.contains("ate") && x["ate"].is_array(); a.ate = a.move ? x["ate"].get<std::array<float, 6>>() : a.de; }
        if (a.tipo == Ato::FALA && (a.texto.empty() || a.s <= 0 || a.em + a.s > e.dura)) return falha("fala que não cabe em " + e.nome);
        e.atos.push_back(std::move(a));
      }
      f.cenas.push_back(std::move(e));
    }
    if (f.cenas.empty() || std::fabs(soma - f.duracao) > 0.1f) return falha("a soma das cenas não dá a duração"); if (int(f.figuras.size()) > MAX_F) return falha("figuras demais");
  } catch (const std::exception &e) { return falha(e.what()); }
  return true;
}

// ---------------------------------------------------------------- carga numa thread
struct Cinema::Carga {
  Filme f; std::vector<Cenario> cenarios; std::vector<MeshData> malhas, objetos; std::vector<std::vector<MeshData>> vestes; std::vector<std::vector<int>> ossos; std::vector<std::uint8_t> vozes; std::array<Wave, N_EFEITOS> som{};
  std::atomic<int> estado{0}; // 0 lendo · 1 pronto · 2 falhou
  void ler(const std::string pasta, const std::string id, bool comSom) {
    std::string de = pasta; // filme que entrou em cartaz depois deste jogo: baixa uma vez e guarda no cache
    if (!std::ifstream(pasta + id + ".json") && nomeValido(id)) { de = Http::cacheDir() + "/cinema/"; if (!std::ifstream(de + id + ".json")) { std::vector<std::uint8_t> t, z; const long a = Http::get(endereco() + id + ".json", t), b = a == 200 ? Http::get(endereco() + id + ".bin", z) : 0; if (a == 200 && b == 200) { Http::writeFile(de + id + ".bin", z); Http::writeFile(de + id + ".json", t); } } }
    if (!Cinema::ler(de, id, f, nullptr, pasta)) { estado = 2; return; }
    try {
      const json c = abrir(pasta + "cenarios.json"); const Moldura m{0, 0, 1, 0, 0, 1}; std::vector<float> cv; std::vector<std::uint32_t> ci;
      const auto pecas = [&](const json &l, MeshData &d) { d.param = -1; Obra o{d, cv, ci, m, 0}; for (const auto &x : l) { const bool r = x.is_object(); const auto &p = r ? x.at("p") : x; Color k; if (!cor(p.at(6), k)) continue; d.mat = p.size() > 7 && p[7] == 1 ? Mat::LUZ_INTERIOR : Mat::INTERIOR; const int n = r ? x.at("r").get<int>() : 1; for (int i = 0; i < n; ++i) { const float a = float(i), dx = r ? x["d"][0].get<float>() * a : 0, dy = r ? x["d"][1].get<float>() * a : 0, dz = r ? x["d"][2].get<float>() * a : 0; o.caixa(p[0].get<float>() + dx, p[1].get<float>() + dz, p[2], p[3], p[4].get<float>() + dy, p[5].get<float>() + dy, k); } } iluminar(d); d.indexar(); };
      for (const auto &[k, v] : c.at("cenarios").items()) { Cenario e; e.id = k; cor(v["ceu"][0], e.ceu0); cor(v["ceu"][1], e.ceu1); e.geral = v.at("geral").get<std::array<float, 6>>(); for (const auto &t : v.value("textos", json::array())) { Texto q{t[0], t[1], t[2], t[3], t[4], WHITE}; cor(t[5], q.cor); e.textos.push_back(q); } cenarios.push_back(std::move(e)); pecas(v.at("pecas"), malhas.emplace_back()); }
      for (const auto &[k, v] : c.at("objetos").items()) pecas(v, objetos.emplace_back());
      std::vector<const json *> A; for (const auto &[k, v] : c.at("adereco").items()) if (k[0] != '_') A.push_back(&v);
      for (const Figura &g : f.figuras) { auto &vs = vestes.emplace_back(); auto &os = ossos.emplace_back(); for (const auto &[a, k] : g.aderecos) for (const auto &x : *A[std::size_t(a)]) { const int q = osso(x[0]); if (q < 0) continue; std::size_t w = 0; while (w < os.size() && os[w] != q) ++w; if (w == os.size()) { os.push_back(q); vs.emplace_back(); vs[w].param = -1; vs[w].mat = Mat::INTERIOR; } Obra o{vs[w], cv, ci, m, 0}; const float hy = x[5]; o.caixa(x[1], x[3], x[4], x[6], x[2].get<float>() - hy, x[2].get<float>() + hy, k); } for (MeshData &d : vs) d.indexar(); }
    } catch (const std::exception &e) { TraceLog(LOG_WARNING, "ATJ: cinema: cenários: %s", e.what()); estado = 2; return; }
    if (std::ifstream a(de + id + ".bin", std::ios::binary); a) vozes.assign(std::istreambuf_iterator<char>(a), {});
    else Http::get(endereco() + id + ".bin", vozes); // navegador: as vozes ficam ao lado da página e só descem para quem comprou ingresso
    if (comSom) for (int i = 0; i < N_EFEITOS; ++i) som[std::size_t(i)] = LoadWave((pasta + SONS[i] + ".ogg").c_str());
    estado = 1;
  }
  ~Carga() { for (Wave &w : som) if (w.data) UnloadWave(w); }
};

void Cinema::criar(Multidao *m, const Shader &mundo, const std::string &p) { md = m; mat = LoadMaterialDefault(); mat.shader = mundo; pasta = p; }

void Cinema::preparar(const std::string &id, int l) {
  if (fase != NADA && fase != FALHOU && pedido == id) return; soltar(); pedido = id; linhas = l; fase = CARREGANDO; carga = std::make_shared<Carga>();
  fio = std::thread([c = carga, p = pasta, id, s = IsAudioDeviceReady()] { c->ler(p, id, s); });
}
void Cinema::subir() {
  if (fio.joinable()) fio.join(); Carga &c = *carga; if (c.estado != 1) { carga.reset(); fase = FALHOU; return; }
  f = std::move(c.f); cenarios = std::move(c.cenarios); for (std::size_t i = 0; i < cenarios.size(); ++i) cenarios[i].malha = c.malhas[i].upload(); for (MeshData &d : c.objetos) objetos.push_back(d.upload()); ossos = std::move(c.ossos); for (auto &v : c.vestes) { auto &n = vestes.emplace_back(); for (MeshData &d : v) n.push_back(d.upload()); }
  for (Figura &g : f.figuras) if (g.objeto < 0 && (g.tipo = md->indice(g.modelo.c_str())) < 0) { TraceLog(LOG_WARNING, "ATJ: cinema: sem o modelo %s", g.modelo.c_str()); g.tipo = md->tipo(int(g.id.size()) * 7); }
  if (!c.vozes.empty()) voz.carregar(std::move(c.vozes)); for (int i = 0; i < N_EFEITOS; ++i) if (c.som[std::size_t(i)].data) { som[std::size_t(i)] = LoadSoundFromWave(c.som[std::size_t(i)]); temSom = true; }
  tela = LoadRenderTexture(linhas * 16 / 9, linhas); SetTextureFilter(tela.texture, TEXTURE_FILTER_BILINEAR); carga.reset(); fase = PRONTO; nCena = -1;
  TraceLog(LOG_INFO, "ATJ: cinema: %s pronto: %d cenas, %d vozes, imagem de %d linhas", f.titulo.c_str(), int(f.cenas.size()), voz.gravacoes(), linhas);
}
void Cinema::soltar() {
  if (fio.joinable()) fio.join(); carga.reset(); musica.fechar(); tocando = ""; voz.descarregar(); for (Sound &s : som) { if (temSom && s.frameCount) UnloadSound(s); s = {}; } temSom = false;
  for (Cenario &c : cenarios) if (c.malha.vertexCount) UnloadMesh(c.malha); for (Mesh &m : objetos) UnloadMesh(m); for (auto &v : vestes) for (Mesh &m : v) UnloadMesh(m);
  cenarios.clear(); objetos.clear(); vestes.clear(); ossos.clear(); if (tela.id) UnloadRenderTexture(tela); tela = {}; f = {}; fase = NADA; pedido.clear(); nCena = -1; falando = -1;
}
void Cinema::descarregar() { soltar(); }

// ---------------------------------------------------------------- passagem do tempo
float Cinema::trailerDura() const { float s = AVISO; for (const Trailer &q : trailers) s += POR_FRASE * float(q.frases.size() + 1); return s; }
bool Cinema::comecar(float de, bool comTrailer) {
  if (fase == CARREGANDO && carga && carga->estado) subir(); if (fase == CARREGANDO || fase == NADA || fase == FALHOU) return false;
  t = std::clamp(de, 0.f, f.duracao - 1.f); nCena = -1; tTrailer = 0; sobra = 1; risos = 0; fase = comTrailer && t < 0.1f ? TRAILER : FILME;
  if (fase == TRAILER) { tocando = "musica_heroi.ogg"; musica.abrir(pasta.c_str(), tocando, 0, true); }
  return true;
}
void Cinema::parar() { if (fase == TRAILER || fase == FILME || fase == FIM) { fase = PRONTO; musica.fechar(); tocando = ""; voz.calar(1); falando = -1; } }
float Cinema::voltaPara() const { return nCena >= 0 && falando >= 0 ? f.cenas[std::size_t(nCena)].ini + std::max(0.f, f.cenas[std::size_t(nCena)].atos[std::size_t(falando)].em - 0.3f) : t; }

void Cinema::tocar(int e, float v) { if (e == E_TROVAO) { Som::trovao(0.8f * v); return; } if (e == E_BATIDA) { Som::batida(0.6f * v); return; } if (e >= 0 && e < N_EFEITOS && som[std::size_t(e)].frameCount) { SetSoundVolume(som[std::size_t(e)], v); PlaySound(som[std::size_t(e)]); } }

/** `calado`: refazendo a cena até um ponto do meio (retomada): sem som. */
void Cinema::entrarNaCena(int n, bool calado) {
  nCena = n; prox = 0; falando = letreiro = quem = -1; b.fill({}); treme = 0; lente = {}; ++cenasVistas; plano = n * 7; enquadrar(-1);
  const Cena &c = f.cenas[std::size_t(n)]; if (!calado && c.musica != tocando) { tocando = c.musica.c_str(); musica.abrir(pasta.c_str(), tocando, 0, true); }
}
void Cinema::fazer(const Ato &a, int i, bool calado) {
  Boneco *k = a.quem >= 0 && a.quem < MAX_F ? &b[std::size_t(a.quem)] : nullptr; const Cena &c = f.cenas[std::size_t(nCena)];
  switch (a.tipo) {
  case Ato::POE: if (k) { *k = {}; k->ha = true; k->x = k->ax = a.x; k->z = k->az = a.z; k->y = k->ay = a.y > SEM_Y ? a.y : 0.f; k->yaw = k->base = a.yaw; k->clipe = a.clipe; k->fase = float(a.quem) * 0.37f; k->nasceu = t; } break;
  case Ato::VAI: if (k && k->ha) { k->ax = a.x; k->az = a.z; k->corre = a.corre; k->anda = true; if (a.y > SEM_Y) k->ay = a.y; k->clipe = a.clipe == Multidao::SENTAR ? a.clipe : int(Multidao::PARADO); /* sentado: vai montado */ } break;
  case Ato::FAZ: if (k) { k->clipe = a.clipe; k->fase = 0; } break;
  case Ato::VIRA: if (k) k->base = a.yaw; break;
  case Ato::SOME: if (k) k->ha = false; break;
  case Ato::SOM: if (!calado) tocar(a.som); break;
  case Ato::TREME: treme = a.s; break;
  case Ato::RISO: ++risos; if (!calado) tocar(risos % 2 ? E_RISO1 : E_RISO2, 0.55f); break;
  case Ato::LETREIRO: letreiro = i; break;
  case Ato::CAMERA: lente = {{a.de[0], a.de[1], a.de[2]}, {a.de[3], a.de[4], a.de[5]}, {a.ate[0], a.ate[1], a.ate[2]}, {a.ate[3], a.ate[4], a.ate[5]}, a.s, 0}; break;
  case Ato::FALA: falando = i; quem = a.quem; tFala = a.s; ++falasDitas; if (lente.t >= lente.dura) enquadrar(a.quem);
    if (!calado && vel < 1.5f) { const Voz::Jeito j = a.quem < 0 ? Voz::Jeito{f.vozNarra, f.tomNarra} : Voz::Jeito{f.figuras[std::size_t(a.quem)].voz, f.figuras[std::size_t(a.quem)].tom}; const char *txt = a.texto.c_str(); (void)c; voz.calar(1); voz.dizer(1 + (i & 1), txt, j, voz.ouvido(), 0.95f); } break;
  }
}

/** Escolhe o plano: quem fala, de frente e sem ninguém tapando; narração em plano aberto. */
void Cinema::enquadrar(int q) {
  const Cena &c = f.cenas[std::size_t(nCena)]; const auto &g = cenarios[std::size_t(c.cenario)].geral; ++plano; const unsigned h = hashU(unsigned(plano) * 131u + 7u);
  const Vector3 G{g[0], g[1], g[2]}, A{g[3], g[4], g[5]}; if (q < 0 || !b[std::size_t(q)].ha || h % 6u == 0) { const float e = h & 8u ? 1.f : -1.f; lente = {{G.x + e * 0.8f, G.y, G.z * 1.04f}, A, {G.x - e * 0.5f, G.y - 0.1f, G.z * 0.92f}, A, 0, 0}; lente.dura = 0; lente.t = 0; return; }
  const Boneco &k = b[std::size_t(q)]; const bool senta = k.clipe == Multidao::SENTAR; const float alto = (senta ? 1.16f : 1.56f) + k.y, d = h % 6u < 3u ? 1.75f : 2.9f, vira = std::clamp(volta(k.base), -0.9f, 0.9f) * 0.6f; float melhor = 1e9f; Vector3 P{};
  for (const float a0 : {0.38f, -0.38f, 0.75f, -0.75f, 0.05f, 1.1f, -1.1f}) { const float a = vira + (h & 16u ? a0 : -a0); const Vector3 o{k.x + std::sin(a) * d, alto - 0.08f, k.z + std::cos(a) * d}; float nota = std::fabs(a - vira) * 0.4f;
    for (int i = 0; i < MAX_F; ++i) if (const Boneco &u = b[std::size_t(i)]; i != q && u.ha) { const float vx = o.x - k.x, vz = o.z - k.z, s = std::clamp(((u.x - k.x) * vx + (u.z - k.z) * vz) / (d * d), 0.f, 1.2f), e = std::hypot(k.x + vx * s - u.x, k.z + vz * s - u.z); if (s > 0.12f && e < 0.62f) nota += (0.62f - e) * 9.f; }
    if (nota < melhor) { melhor = nota; P = o; } }
  const Vector3 olha{k.x, alto - (d > 2.f ? 0.44f : 0.22f), k.z}; lente = {P, olha, {P.x + (olha.x - P.x) * 0.07f, P.y, P.z + (olha.z - P.z) * 0.07f}, olha, 0, 0};
}

void Cinema::mover(float dt) {
  const float fx = quem >= 0 && tFala > 0 ? b[std::size_t(quem)].x : 1e9f, fz = quem >= 0 ? b[std::size_t(quem)].z : 0;
  for (int i = 0; i < int(f.figuras.size()); ++i) { Boneco &k = b[std::size_t(i)]; if (!k.ha) continue; k.y += std::clamp(k.ay - k.y, -0.9f * dt, 0.9f * dt); const Figura &g = f.figuras[std::size_t(i)]; const float dx = k.ax - k.x, dz = k.az - k.z, d = std::hypot(dx, dz), v = k.corre ? CORRE : ANDA; const bool monta = k.clipe == Multidao::SENTAR; float alvo = k.base;
    if (k.anda && d > 0.03f) { const float p = std::min(d, v * dt); k.x += dx / d * p; k.z += dz / d * p; alvo = std::atan2(dx, dz); if (g.objeto < 0 && !monta) k.fase += p / std::max(0.4f, md->passada(g.tipo, k.corre ? Multidao::CORRER : Multidao::ANDAR)); else k.fase += dt; if (p >= d - 1e-4f) { k.anda = false; k.base = monta || g.objeto >= 0 ? alvo : std::clamp(volta(alvo), -1.f, 1.f) * 0.5f; } }
    else { k.fase += dt; if (g.objeto < 0 && k.clipe != Multidao::SENTAR && i != quem && fx < 1e8f) alvo = std::clamp(volta(std::atan2(fx - k.x, fz - k.z)), -1.45f, 1.45f); } // quem escuta olha para quem fala, sem dar as costas à plateia
    k.yaw += volta(alvo - k.yaw) * std::min(1.f, dt * 5.f); }
}

void Cinema::update(float dt, Vector3 ouvido, Vector3 onde, bool mudo) {
  if (fase == CARREGANDO && carga && carga->estado) subir(); if (fase != TRAILER && fase != FILME) return; sobra += dt;
  const Vector3 fr = Vector3Normalize(Vector3Subtract(onde, ouvido)); voz.update(ouvido, fr); musica.update(dt, mudo ? 0.f : 0.30f * abafa, 0); abafa += ((tFala > 0 && fase == FILME ? 0.38f : 0.9f) - abafa) * std::min(1.f, dt * 3.f);
  if (fase == TRAILER) { if ((tTrailer += dt * vel) >= trailerDura()) { fase = FILME; musica.fechar(); tocando = ""; } return; }
  float resta = dt * vel; // passos curtos: o filme acelerado ou retomado chega ao mesmo estado
  while (resta > 0 || nCena < 0) {
    int n = nCena < 0 ? 0 : nCena; if (nCena < 0) while (n + 1 < int(f.cenas.size()) && t >= f.cenas[std::size_t(n + 1)].ini) ++n;
    if (nCena < 0) { entrarNaCena(n, false); const Cena &c = f.cenas[std::size_t(n)]; const float ate = t - c.ini; for (float q = 0; q < ate; q += 0.1f) { t = c.ini + q; tFala -= 0.1f; lente.t += 0.1f; while (prox < int(c.atos.size()) && c.atos[std::size_t(prox)].em <= q) { fazer(c.atos[std::size_t(prox)], prox, true); ++prox; } mover(0.1f); } t = c.ini + ate; if (falando >= 0 && tFala < 0) { falando = quem = -1; } }
    const float p = std::min(resta, 0.1f); resta -= p; t += p; tFala -= p; lente.t += p; treme = std::max(0.f, treme - p * 1.6f); const Cena &c = f.cenas[std::size_t(nCena)]; if (tFala < -0.35f && falando >= 0) { falando = -1; quem = -1; }
    if (t >= f.duracao) { fase = FIM; musica.fechar(); tocando = ""; falando = -1; return; }
    if (t >= c.ini + c.dura && nCena + 1 < int(f.cenas.size())) { entrarNaCena(nCena + 1, false); }
    const Cena &e = f.cenas[std::size_t(nCena)]; while (prox < int(e.atos.size()) && e.atos[std::size_t(prox)].em <= t - e.ini) { fazer(e.atos[std::size_t(prox)], prox, false); ++prox; }
    mover(p);
  }
}

const char *Cinema::legenda(const char **nome) const {
  if (nome) *nome = ""; if (fase != FILME || nCena < 0 || falando < 0) return ""; const Ato &a = f.cenas[std::size_t(nCena)].atos[std::size_t(falando)]; if (nome && a.quem >= 0) *nome = f.figuras[std::size_t(a.quem)].nome.c_str(); return a.texto.c_str();
}

// ---------------------------------------------------------------- imagem
void Cinema::quadroTrailer(const Hud::Fontes &F) {
  const float W = float(tela.texture.width), H = float(tela.texture.height), e = H / 360.f; ClearBackground(Color{8, 8, 12, 255}); float s = tTrailer;
  const auto centro = [&](const Font &q, const char *txt, float y, float tam, Color c, float k) { c.a = (unsigned char)(255.f * std::clamp(k, 0.f, 1.f)); float g = tam * e; const float l = Hud::largura(q, txt, g); if (l > W * 0.92f) g *= W * 0.92f / l; Hud::texto(q, txt, (W - Hud::largura(q, txt, g)) * 0.5f, y * H, g, c, false); };
  const auto some = [](float x, float dura) { return std::min(x / 0.5f, (dura - x) / 0.5f); };
  if (s < AVISO) { const float k = some(s, AVISO), x = W * 0.5f, y = H * 0.34f; DrawRectangleRounded({x - 22 * e, y - 40 * e, 44 * e, 80 * e}, 0.25f, 6, Fade(Color{70, 78, 96, 255}, k)); DrawRectangleRec({x - 17 * e, y - 30 * e, 34 * e, 56 * e}, Fade(Color{140, 200, 240, 255}, k * (0.6f + 0.4f * std::sin(s * 9.f)))); DrawLineEx({x - 48 * e, y - 48 * e}, {x + 48 * e, y + 48 * e}, 9 * e, Fade(Color{224, 54, 48, 255}, k)); centro(F.bold, "Apague o celular", 0.66f, 34, WHITE, k); centro(F.reg, "A sua tia pode esperar duas horas. A nossa não espera.", 0.80f, 17, Color{200, 204, 214, 255}, k); return; }
  s -= AVISO; for (const Trailer &q : trailers) { const float dura = POR_FRASE * float(q.frases.size() + 1); if (s >= dura) { s -= dura; continue; } const int i = int(s / POR_FRASE); const float x = s - POR_FRASE * float(i), k = some(x, POR_FRASE);
    for (int r = 0; r < 14; ++r) { const float a = float(r) * 0.449f + s * 0.12f; DrawTriangle({W * 0.5f, H * 0.5f}, {W * 0.5f + std::cos(a + 0.12f) * W, H * 0.5f + std::sin(a + 0.12f) * W}, {W * 0.5f + std::cos(a) * W, H * 0.5f + std::sin(a) * W}, Color{40, 30, 60, 70}); DrawTriangle({W * 0.5f, H * 0.5f}, {W * 0.5f + std::cos(a) * W, H * 0.5f + std::sin(a) * W}, {W * 0.5f + std::cos(a + 0.12f) * W, H * 0.5f + std::sin(a + 0.12f) * W}, Color{40, 30, 60, 70}); }
    if (i < int(q.frases.size())) centro(F.reg, q.frases[std::size_t(i)].c_str(), 0.44f, 26.f + x * 1.4f, WHITE, k); else { centro(F.bold, q.titulo.c_str(), 0.38f, 42.f + x * 2.f, Color{255, 196, 60, 255}, k); centro(F.reg, "EM BREVE", 0.62f, 20, Color{210, 214, 224, 255}, k); } return; }
}

bool Cinema::quadro(float dt, const Fog::State &fog, const Hud::Fontes &F) {
  if (!imagem()) return false; if (sobra < 0.030f) return false; (void)dt; const float passo = std::min(sobra, 0.1f); sobra = 0; // 30 imagens por segundo bastam
  if (fase == TRAILER || nCena < 0) { BeginTextureMode(tela); quadroTrailer(F); EndTextureMode(); return true; }
  const Cena &c = f.cenas[std::size_t(nCena)]; const Cenario &ce = cenarios[std::size_t(c.cenario)]; const float rel = t - c.ini, W = float(tela.texture.width), H = float(tela.texture.height);
  Camera3D cam{}; const float u = lente.dura > 0 ? std::clamp(lente.t / lente.dura, 0.f, 1.f) : 1.f - std::exp(-lente.t * 0.16f), s = lente.dura > 0 ? u * u * (3 - 2 * u) : u; cam.position = Vector3Lerp(lente.de, lente.de1, s); cam.target = Vector3Lerp(lente.para, lente.para1, s); cam.up = {0, 1, 0}; cam.fovy = 38; cam.projection = CAMERA_PERSPECTIVE;
  if (treme > 0) { const float a = treme * 0.05f; cam.position.x += a * std::sin(t * 61.f); cam.position.y += a * std::sin(t * 73.f + 1.f); cam.target.x += a * std::sin(t * 57.f + 2.f); }
  const Vector3 luz{float(c.luz.r) / 255.f, float(c.luz.g) / 255.f, float(c.luz.b) / 255.f}; Fog::vec3u(fog.sh, fog.locSunCol, {0, 0, 0}); Fog::vec3u(fog.sh, fog.locSun, {0, 0, 0}) /* sem lado de sol nem a sombra da rua no rosto dos atores */; Fog::floatu(fog.sh, fog.locNight, 0); Fog::luzSimples(fog, Vector3Scale(luz, 0.86f), Vector3Scale(luz, 0.60f)); Fog::frame(fog, cam.position);
  BeginTextureMode(tela); ClearBackground(BLACK); DrawRectangleGradientV(0, 0, int(W), int(H), ce.ceu0, ce.ceu1);
  BeginMode3D(cam); DrawMesh(ce.malha, mat, MatrixIdentity());
  const auto chao = md->chao; const Vector3 at = md->atencao, ol = md->olho; const float ch = md->chuva; md->chao = nullptr; md->atencao = {0, -1e6f, 0}; md->olho = cam.position; md->chuva = 0; md->quadro(passo);
  static std::array<std::pair<const Mesh *, Matrix>, 48> veste; int nv = 0; md->comecar();
  for (int i = 0; i < int(f.figuras.size()); ++i) { const Boneco &k = b[std::size_t(i)]; const Figura &g = f.figuras[std::size_t(i)]; if (!k.ha || g.objeto >= 0) continue;
    Multidao::Clipe q = Multidao::Clipe(k.clipe); float fa = k.fase / Multidao::duracao(q); if (k.anda && q != Multidao::SENTAR) { q = k.corre ? Multidao::CORRER : Multidao::ANDAR; fa = k.fase; } else if (q == Multidao::SENTAR) fa = 0.5f; else if (i == quem && tFala > 0) { q = Multidao::CONVERSAR; fa = k.fase / Multidao::duracao(q); }
    md->desenhar(g.tipo, q, fa, k.x, k.y, k.z, k.yaw, ID_ATOR + i); const auto &v = vestes[std::size_t(i)]; for (std::size_t w = 0; w < v.size() && nv < int(veste.size()); ++w) veste[std::size_t(nv++)] = {&v[w], md->naJunta(ossos[std::size_t(i)][w])}; }
  md->fim(); md->chao = chao; md->atencao = at; md->olho = ol; md->chuva = ch;
  rlDisableBackfaceCulling(); for (int i = 0; i < nv; ++i) DrawMesh(*veste[std::size_t(i)].first, mat, veste[std::size_t(i)].second); rlEnableBackfaceCulling();
  for (int i = 0; i < int(f.figuras.size()); ++i) if (const Boneco &k = b[std::size_t(i)]; k.ha && f.figuras[std::size_t(i)].objeto >= 0) DrawMesh(objetos[std::size_t(f.figuras[std::size_t(i)].objeto)], mat, MatrixMultiply(MatrixRotateY(k.yaw), MatrixTranslate(k.x, k.y, k.z)));
  rlDrawRenderBatchActive(); rlDisableBackfaceCulling(); for (const Texto &q : ce.textos) { const float tm = 40.f, e = q.tam / tm; const Vector2 m = MeasureTextEx(F.bold, q.t.c_str(), tm, 0); rlPushMatrix(); rlTranslatef(q.x, q.y, q.z); rlScalef(e, -e, e); DrawTextEx(F.bold, q.t.c_str(), {-m.x * 0.5f, -m.y * 0.5f}, tm, 0, q.cor); rlPopMatrix(); } rlDrawRenderBatchActive(); rlEnableBackfaceCulling();
  EndMode3D();
  const float e = H / 360.f; const auto centro = [&](const Font &q, const char *txt, float y, float tam, Color k, float a) { k.a = (unsigned char)(255.f * std::clamp(a, 0.f, 1.f)); float g = tam * e; const float l = Hud::largura(q, txt, g); if (l > W * 0.92f) g *= W * 0.92f / l; Hud::texto(q, txt, (W - Hud::largura(q, txt, g)) * 0.5f, y * H, g, k); };
  if (letreiro >= 0) { const Ato &a = c.atos[std::size_t(letreiro)]; const float x = rel - a.em, k = std::min(x / 0.6f, (5.5f - x) / 0.8f); if (k > 0) { char tx[96]; std::snprintf(tx, sizeof tx, "%s", a.texto.c_str()); char *seg = std::strchr(tx, '|'); if (seg) *seg++ = 0; centro(F.bold, tx, 0.34f, 46, Color{255, 200, 64, 255}, k); if (seg) centro(F.bold, seg, 0.52f, 30, WHITE, k); } }
  float preto = std::max(1.f - rel / CORTE, 1.f - (c.dura - rel) / CORTE); const bool ultima = nCena + 1 == int(f.cenas.size());
  if (ultima && !f.creditos.empty()) { const float x = 8.f - (c.dura - rel); if (x > 0) { DrawRectangle(0, 0, int(W), int(H), Fade(BLACK, std::min(1.f, x))); centro(F.bold, "FIM", 0.30f, 52, Color{255, 200, 64, 255}, x - 0.6f); centro(F.bold, f.titulo.c_str(), 0.52f, 24, WHITE, x - 1.f); centro(F.reg, f.creditos.c_str(), 0.66f, 15, Color{206, 210, 220, 255}, x - 1.4f); } }
  if (preto > 0) DrawRectangle(0, 0, int(W), int(H), Fade(BLACK, std::min(1.f, preto)));
  EndTextureMode(); return true;
}
