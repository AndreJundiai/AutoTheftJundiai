#include "world/Interiores.hpp"
#include "map/Triangulate.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>

// ---------------------------------------------------------------------------------------------------------------
// Catálogo (interiores.json)
// ---------------------------------------------------------------------------------------------------------------
namespace {
Color cor(const nlohmann::json &j, const char *k, Color padrao) {
  if (!j.contains(k) || !j[k].is_string()) return padrao;
  const std::string s = j[k].get<std::string>();
  if (s.size() != 7 || s[0] != '#') return padrao;
  const unsigned v = unsigned(std::stoul(s.substr(1), nullptr, 16));
  return Color{(unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v, 255};
}
bool letra(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
}

bool CatalogoInteriores::carregar(const std::string &caminho) {
  std::ifstream f(caminho);
  if (!f) return false;
  nlohmann::json j = nlohmann::json::parse(f, nullptr, false);
  if (j.is_discarded() || !j.contains("tipos")) return false;
  raio = j.value("raio_m", raio); areaMin = j.value("area_min_m2", areaMin); areaMax = j.value("area_max_m2", areaMax);
  tipos.clear(); excluir.clear();
  for (const auto &e : j.value("excluir", nlohmann::json::array())) excluir.push_back(e.get<std::string>());
  for (const auto &t : j["tipos"]) {
    TipoInterior ti;
    ti.id = t.value("id", ""); ti.nome = t.value("nome", ti.id);
    for (const auto &p : t.value("palavras", nlohmann::json::array())) ti.palavras.push_back(p.get<std::string>());
    const std::string lay = t.value("layout", "prateleiras");
    ti.layout = lay == "mesas" ? TipoInterior::MESAS : lay == "atendimento" ? TipoInterior::ATENDIMENTO : lay == "vitrine" ? TipoInterior::VITRINE : TipoInterior::PRATELEIRAS;
    ti.piso = cor(t, "piso", {220, 216, 206, 255}); ti.parede = cor(t, "parede", {240, 238, 232, 255});
    ti.destaque = cor(t, "destaque", {40, 90, 160, 255}); ti.balcao = cor(t, "balcao", {230, 225, 215, 255}); ti.detalhe = cor(t, "detalhe", {200, 160, 60, 255});
    for (const auto &p : t.value("produtos", nlohmann::json::array())) { nlohmann::json w{{"c", p}}; ti.produtos.push_back(cor(w, "c", ti.destaque)); }
    if (ti.produtos.empty()) ti.produtos.push_back(ti.destaque);
    if (t.contains("acao")) {
      const auto &a = t["acao"];
      ti.acaoTexto = a.value("texto", ""); ti.acaoMsg = a.value("msg", "");
      ti.preco = a.value("preco", 0.f); ti.valor = a.value("valor", 0.f); ti.espera = a.value("espera_s", 0.f);
      ti.efeito = a.value("efeito", "vida") == "dinheiro" ? TipoInterior::DINHEIRO : TipoInterior::VIDA;
    }
    ti.clientes = std::clamp(t.value("clientes", 3), 0, InteriorInfo::MAX_VAGAS);
    if (!ti.id.empty() && !ti.palavras.empty()) tipos.push_back(std::move(ti));
  }
  return !tipos.empty();
}

namespace {
/** `p` aparece em `texto` no começo de uma palavra (as de até 3 letras: a palavra inteira)? */
bool casa(const std::string &texto, const std::string &p) {
  for (std::size_t at = texto.find(p); at != std::string::npos; at = texto.find(p, at + 1)) {
    if (at > 0 && letra(texto[at - 1])) continue;                       // começo de palavra
    const std::size_t fim = at + p.size();
    if (p.size() <= 3 && fim < texto.size() && letra(texto[fim])) continue; // "bar" não casa com "barbearia"
    return true;
  }
  return false;
}
}

int CatalogoInteriores::tipoDe(const std::string &texto) const {
  for (const std::string &p : excluir) if (casa(texto, p)) return -1;
  for (std::size_t t = 0; t < tipos.size(); ++t)
    for (const std::string &p : tipos[t].palavras) if (casa(texto, p)) return int(t);
  return -1;
}

bool InteriorInfo::dentro(float x, float z) const {
  if ((x - cx) * (x - cx) + (z - cz) * (z - cz) > raio * raio) return false;
  bool in = false;
  for (std::size_t i = 0, n = contorno.size(), j = n - 1; i < n; j = i++) {
    const Vector2 &a = contorno[i], &b = contorno[j];
    if ((a.y > z) != (b.y > z) && x < (b.x - a.x) * (z - a.y) / (b.y - a.y) + a.x) in = !in;
  }
  return in;
}

// ---------------------------------------------------------------------------------------------------------------
// Geometria
// ---------------------------------------------------------------------------------------------------------------
namespace {
Color escurecer(Color c, float k) { return Color{(unsigned char)(c.r * k), (unsigned char)(c.g * k), (unsigned char)(c.b * k), 255}; }
std::uint32_t hashU(std::uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }

/** Moldura do salão: origem no meio da porta, u ao longo da fachada, v para dentro. */
struct Moldura {
  float ox, oz, ex, ez, ix, iz;
  Vector3 p(float u, float v, float y) const { return {ox + ex * u + ix * v, y, oz + ez * u + iz * v}; }
  float yaw(float du, float dv) const { const float dx = ex * du + ix * dv, dz = ez * du + iz * dv; return std::atan2(dx, dz); }
};

/** Quem monta: malha (com material INTERIOR) + colisão + moldura. */
struct Obra {
  MeshData &m;
  std::vector<float> &cv;
  std::vector<std::uint32_t> &ci;
  const Moldura &f;
  float y0; // piso
  void colTri(Vector3 a, Vector3 b, Vector3 c) {
    const std::uint32_t k = std::uint32_t(cv.size() / 3);
    for (const Vector3 &q : {a, b, c}) cv.insert(cv.end(), {q.x, q.y, q.z});
    ci.insert(ci.end(), {k, k + 1, k + 2});
  }
  /** Caixa no salão: centro (u,v), meia-largura (hu,hv), de y0+ya a y0+yb. `col` = vira colisão. */
  void caixa(float u, float v, float hu, float hv, float ya, float yb, Color c, bool col = false) {
    const Vector3 q[8] = {f.p(u - hu, v - hv, y0 + ya), f.p(u + hu, v - hv, y0 + ya), f.p(u + hu, v + hv, y0 + ya), f.p(u - hu, v + hv, y0 + ya),
                          f.p(u - hu, v - hv, y0 + yb), f.p(u + hu, v - hv, y0 + yb), f.p(u + hu, v + hv, y0 + yb), f.p(u - hu, v + hv, y0 + yb)};
    const Vector3 cen = f.p(u, v, y0 + (ya + yb) * 0.5f);
    const int fc[5][4] = {{4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}}; // topo e 4 lados (o fundo nunca aparece)
    for (const auto &k : fc) {
      m.quadOut(q[k[0]], q[k[1]], q[k[2]], q[k[3]], c, cen, false);
      if (col) { colTri(q[k[0]], q[k[1]], q[k[2]]); colTri(q[k[0]], q[k[2]], q[k[3]]); }
    }
  }
  /** Retângulo vertical virado para +u (lado = +1) ou −u (−1), no plano u = u0: produtos nas prateleiras. */
  void faceU(float u0, float lado, float va, float vb, float ya, float yb, Color c) {
    const Vector3 a = f.p(u0, va, y0 + ya), b = f.p(u0, vb, y0 + ya), cc = f.p(u0, vb, y0 + yb), d = f.p(u0, va, y0 + yb);
    m.quadOut(a, b, cc, d, c, f.p(u0 - lado, (va + vb) * 0.5f, y0 + (ya + yb) * 0.5f), false);
  }
  /** Retângulo vertical virado para −v (para a porta), no plano v = v0. */
  void faceV(float v0, float lado, float ua, float ub, float ya, float yb, Color c) {
    const Vector3 a = f.p(ua, v0, y0 + ya), b = f.p(ub, v0, y0 + ya), cc = f.p(ub, v0, y0 + yb), d = f.p(ua, v0, y0 + yb);
    m.quadOut(a, b, cc, d, c, f.p((ua + ub) * 0.5f, v0 - lado, y0 + (ya + yb) * 0.5f), false);
  }
};

bool dentroPoly(const std::vector<Vector3> &p, float x, float z) {
  bool in = false;
  for (std::size_t i = 0, n = p.size(), j = n - 1; i < n; j = i++)
    if ((p[i].z > z) != (p[j].z > z) && x < (p[j].x - p[i].x) * (z - p[i].z) / (p[j].z - p[i].z) + p[i].x) in = !in;
  return in;
}
float distSeg(float px, float pz, const Vector3 &a, const Vector3 &b) {
  const float vx = b.x - a.x, vz = b.z - a.z, l2 = vx * vx + vz * vz;
  const float t = l2 > 0 ? std::clamp(((px - a.x) * vx + (pz - a.z) * vz) / l2, 0.f, 1.f) : 0.f;
  return std::hypot(px - (a.x + vx * t), pz - (a.z + vz * t));
}

/** Maior retângulo (na moldura) dentro do contorno, a `margem` das paredes. Grade de `s` m. */
bool salao(const std::vector<Vector3> &pts, const Moldura &f, float margem, float &u0, float &u1, float &v0, float &v1) {
  float umin = 1e9f, umax = -1e9f, vmax = 0;
  for (const Vector3 &q : pts) {
    const float dx = q.x - f.ox, dz = q.z - f.oz, u = dx * f.ex + dz * f.ez, v = dx * f.ix + dz * f.iz;
    umin = std::min(umin, u); umax = std::max(umax, u); vmax = std::max(vmax, v);
  }
  constexpr float s = 0.5f;
  const int nu = std::min(240, int(std::ceil((umax - umin) / s))), nv = std::min(240, int(std::ceil(vmax / s)));
  if (nu < 4 || nv < 4) return false;
  std::vector<int> h(std::size_t(nu), 0), pilha; pilha.reserve(std::size_t(nu) + 1);
  float melhor = 0;
  for (int iv = 0; iv < nv; ++iv) {
    for (int iu = 0; iu < nu; ++iu) {
      const Vector3 c = f.p(umin + (float(iu) + 0.5f) * s, (float(iv) + 0.5f) * s, 0);
      bool ok = dentroPoly(pts, c.x, c.z);
      for (std::size_t k = 0, n = pts.size(); ok && k < n; ++k) ok = distSeg(c.x, c.z, pts[k], pts[(k + 1) % n]) >= margem;
      h[std::size_t(iu)] = ok ? h[std::size_t(iu)] + 1 : 0;
    }
    // maior retângulo no histograma desta linha (pilha)
    pilha.clear();
    for (int iu = 0; iu <= nu; ++iu) {
      const int hh = iu < nu ? h[std::size_t(iu)] : 0;
      while (!pilha.empty() && h[std::size_t(pilha.back())] >= hh) {
        const int alt = h[std::size_t(pilha.back())]; pilha.pop_back();
        const int esq = pilha.empty() ? 0 : pilha.back() + 1, larg = iu - esq;
        const float W = float(larg) * s, D = float(alt) * s;
        const float area = std::min(W, 24.f) * std::min(D, 24.f) - (float(iv - alt + 1) * s) * 0.5f; // prefere perto da porta
        if (W >= 3.6f && D >= 3.6f && area > melhor) {
          melhor = area;
          u0 = umin + float(esq) * s; u1 = umin + float(iu) * s; v0 = float(iv - alt + 1) * s; v1 = float(iv + 1) * s;
        }
      }
      if (iu < nu) pilha.push_back(iu);
    }
  }
  if (melhor <= 0) return false;
  // salão no máximo 24×24 m (galpão enorme: só a frente é mobiliada), centrado na porta no sentido da fachada
  if (u1 - u0 > 24.f) { const float c = std::clamp(0.f, u0 + 12.f, u1 - 12.f); u0 = c - 12.f; u1 = c + 12.f; }
  if (v1 - v0 > 24.f) v1 = v0 + 24.f;
  return true;
}

void vaga(InteriorInfo &info, const Moldura &f, float u, float v, float yaw, std::uint8_t pose, float u2 = 0, float v2 = 0) {
  if (info.nVagas >= InteriorInfo::MAX_VAGAS) return;
  InteriorInfo::Vaga &g = info.vagas[info.nVagas++];
  const Vector3 a = f.p(u, v, 0), b = f.p(u2, v2, 0);
  g.x = a.x; g.z = a.z; g.yaw = yaw; g.pose = pose; g.x2 = pose == InteriorInfo::ANDANDO ? b.x : a.x; g.z2 = pose == InteriorInfo::ANDANDO ? b.z : a.z;
}

/** Balcão de atendimento no fundo (com prateleira atrás e caixa registradora). */
/** Caminho de quem entra: da porta (u = 0) pelo corredor livre (`uc`: onde ele fica no fundo) até a faixa na frente do balcão. */
void caminho(InteriorInfo &info, const Moldura &f, float uCor, float u0, float u1, float v0, float v1, float b0, float b1) {
  const auto p = [&](float u, float v) { const Vector3 q = f.p(u, v, 0); return Vector2{q.x, q.z}; };
  if (u0 > -0.4f || u1 < 0.4f || uCor < u0 + 0.4f || uCor > u1 - 0.4f) return; // a porta não dá no salão
  info.nRota = 0;
  info.rota[info.nRota++] = p(0, std::max(0.9f, v0 + 0.55f));
  if (std::fabs(uCor) > 0.3f) info.rota[info.nRota++] = p(uCor, std::max(0.9f, v0 + 0.55f));
  info.rota[info.nRota++] = p(uCor, v1 - 2.1f);
  info.balcao[0] = p(std::clamp(b0, u0 + 0.5f, u1 - 0.5f), v1 - 2.1f); info.balcao[1] = p(std::clamp(b1, u0 + 0.5f, u1 - 0.5f), v1 - 2.1f);
  info.nBalcao = InteriorInfo::MAX_BALCAO; info.balcaoYaw = f.yaw(0, 1);
}

void balcaoFundo(Obra &o, const TipoInterior &t, float u0, float u1, float v0, float v1, bool vitrine, InteriorInfo &info, std::uint32_t sem) {
  const Moldura &f = o.f;
  const float uc = (u0 + u1) * 0.5f, Lc = std::min(u1 - u0 - 1.6f, 4.5f), vb = v1 - 1.3f;
  o.caixa(uc, vb, Lc * 0.5f, 0.3f, 0, vitrine ? 0.9f : 1.0f, t.balcao, true);
  o.caixa(uc, vb, Lc * 0.5f + 0.04f, 0.34f, vitrine ? 0.9f : 1.0f, vitrine ? 0.94f : 1.05f, t.detalhe);
  o.faceV(vb - 0.305f, 1, uc - Lc * 0.5f, uc + Lc * 0.5f, 0.25f, 0.45f, t.destaque); // faixa da marca na frente do balcão
  if (vitrine) { // pães em cima, protetor de vidro na frente
    for (float u = uc - Lc * 0.5f + 0.25f; u < uc + Lc * 0.5f - 0.15f; u += 0.32f)
      o.caixa(u, vb, 0.12f, 0.18f, 0.94f, 1.06f, t.produtos[hashU(sem + std::uint32_t(u * 31)) % t.produtos.size()]);
    o.faceV(vb - 0.36f, 1, uc - Lc * 0.5f, uc + Lc * 0.5f, 0.94f, 1.32f, Color{205, 226, 232, 255});
  } else {
    o.caixa(uc + Lc * 0.3f, vb, 0.18f, 0.16f, 1.05f, 1.25f, Color{48, 50, 56, 255}); // caixa registradora
  }
  // prateleira no fundo, cheia de produtos
  const float vs = v1 - 0.25f;
  o.caixa(uc, vs, std::min(u1 - u0 - 0.4f, 6.f) * 0.5f, 0.2f, 0, 2.0f, escurecer(t.parede, 0.82f), true);
  const float L2 = std::min(u1 - u0 - 0.4f, 6.f) * 0.5f;
  for (float y : {0.4f, 0.85f, 1.3f, 1.7f})
    for (float u = uc - L2 + 0.1f; u < uc + L2 - 0.25f; u += 0.3f)
      o.faceV(vs - 0.205f, 1, u, u + 0.24f, y, y + 0.28f, t.produtos[hashU(sem * 7 + std::uint32_t((u + 50) * 13) + std::uint32_t(y * 10)) % t.produtos.size()]);
  // atendente numa ponta do balcão; a compra é na outra, na frente do caixa (E perto do atendente = conversar)
  const Vector3 at = f.p(uc - Lc * 0.3f, v1 - 0.8f, 0), ac = f.p(uc + Lc * 0.3f, vb - 0.9f, 0);
  info.atX = at.x; info.atZ = at.z; info.atYaw = f.yaw(0, -1);
  info.acX = ac.x; info.acZ = ac.z;
  caminho(info, f, 0, u0, u1, v0, v1, uc - Lc * 0.3f, uc + Lc * 0.02f);
}

void prateleiras(Obra &o, const TipoInterior &t, float u0, float u1, float v0, float v1, InteriorInfo &info, std::uint32_t sem) {
  const float va = v0 + 0.9f, vb = v1 - 2.5f;
  if (vb - va < 1.5f) return;
  int n = 0;
  for (float u = u0 + 1.35f; u <= u1 - 1.35f; u += 2.1f) {
    if (std::fabs(u) < 1.3f) continue; // corredor da porta até o balcão
    o.caixa(u, (va + vb) * 0.5f, 0.35f, (vb - va) * 0.5f, 0, 1.45f, escurecer(t.parede, 0.85f), true);
    o.caixa(u, va - 0.02f, 0.37f, 0.03f, 1.45f, 1.75f, t.destaque); // testeira da gôndola
    for (float lado : {-1.f, 1.f})
      for (float y : {0.3f, 0.7f, 1.1f})
        for (float v = va + 0.06f; v < vb - 0.3f; v += 0.32f)
          o.faceU(u + lado * 0.355f, lado, v, v + 0.27f, y, y + 0.3f, t.produtos[hashU(sem + std::uint32_t(u * 17 + 99) + std::uint32_t(v * 7) + std::uint32_t(y * 5) + std::uint32_t(lado + 1)) % t.produtos.size()]);
    // cliente no corredor ao lado: anda ao longo da gôndola (ida e volta) ou para olhando a prateleira
    const float ua = u + 1.05f;
    if (ua < u1 - 0.4f) {
      if (n % 2 == 0) vaga(info, o.f, ua, va + 0.3f, 0, InteriorInfo::ANDANDO, ua, vb - 0.3f);
      else vaga(info, o.f, ua, (va + vb) * 0.5f, o.f.yaw(-1, 0), InteriorInfo::PARADO);
    }
    ++n;
  }
}

void mesas(Obra &o, const TipoInterior &t, float u0, float u1, float va, float vb, InteriorInfo &info, std::uint32_t sem) {
  if (vb - va < 1.4f) return;
  int k = 0;
  for (float v = va + 0.7f; v <= vb - 0.7f; v += 2.2f)
    for (float u = u0 + 1.1f; u <= u1 - 1.1f; u += 2.4f) {
      if (std::fabs(u) < 1.1f) continue; // corredor da porta
      o.caixa(u, v, 0.4f, 0.4f, 0.72f, 0.77f, t.produtos[0], true); // tampo (toalha)
      o.caixa(u, v, 0.06f, 0.06f, 0, 0.72f, escurecer(t.balcao, 0.7f), true);
      for (float lado : {-1.f, 1.f}) {
        const float uc = u + lado * 0.62f;
        o.caixa(uc, v, 0.2f, 0.2f, 0.42f, 0.47f, t.destaque);                     // assento
        o.caixa(uc + lado * 0.18f, v, 0.03f, 0.2f, 0.47f, 0.95f, t.destaque);      // encosto
        for (float du : {-0.16f, 0.16f}) for (float dv : {-0.16f, 0.16f}) o.caixa(uc + du, v + dv, 0.02f, 0.02f, 0, 0.42f, escurecer(t.destaque, 0.6f));
        if (hashU(sem + std::uint32_t(k)) % 3 != 0) vaga(info, o.f, uc, v, o.f.yaw(-lado, 0), InteriorInfo::SENTADO); // sentado olhando a mesa
        ++k;
      }
      // prato e copo
      o.caixa(u - 0.15f, v, 0.12f, 0.12f, 0.77f, 0.79f, Color{245, 245, 240, 255});
      o.caixa(u + 0.2f, v + 0.15f, 0.04f, 0.04f, 0.77f, 0.9f, t.produtos[hashU(sem + std::uint32_t(k) * 5) % t.produtos.size()]);
    }
}

void atendimento(Obra &o, const TipoInterior &t, float u0, float u1, float v0, float v1, InteriorInfo &info) {
  const Moldura &f = o.f;
  const float uc = (u0 + u1) * 0.5f, L = u1 - u0 - 1.0f, vb = v1 - 1.3f;
  o.caixa(uc, vb, L * 0.5f, 0.35f, 0, 1.1f, t.balcao, true);
  o.caixa(uc, vb, L * 0.5f + 0.04f, 0.38f, 1.1f, 1.14f, t.destaque);
  o.faceV(vb - 0.355f, 1, uc - L * 0.5f, uc + L * 0.5f, 0.2f, 0.4f, t.detalhe);
  for (float u = uc - L * 0.5f; u <= uc + L * 0.5f + 0.01f; u += 1.8f) o.caixa(u, vb, 0.02f, 0.36f, 1.14f, 1.75f, Color{196, 222, 232, 255}); // divisórias de vidro
  for (float u = uc - L * 0.5f + 0.9f; u < uc + L * 0.5f; u += 1.8f) o.caixa(u, vb + 0.1f, 0.22f, 0.15f, 1.14f, 1.45f, Color{40, 44, 52, 255}); // monitores
  // caixas eletrônicos na parede do lado (u0), virados para +u
  int nA = 0;
  for (float v = v0 + 0.9f; v < vb - 1.6f && nA < 3; v += 1.0f, ++nA) {
    o.caixa(u0 + 0.3f, v, 0.3f, 0.38f, 0, 1.6f, Color{70, 78, 88, 255}, true);
    o.faceU(u0 + 0.605f, 1, v - 0.25f, v + 0.25f, 1.05f, 1.4f, Color{40, 110, 190, 255}); // tela
    o.caixa(u0 + 0.3f, v, 0.31f, 0.39f, 1.6f, 1.75f, t.detalhe);
  }
  // fila com pedestais e fita
  for (float v = vb - 1.2f; v > v0 + 1.4f; v -= 1.2f)
    for (float du : {-0.65f, 0.65f}) {
      o.caixa(uc + du, v, 0.03f, 0.03f, 0, 0.95f, Color{190, 190, 196, 255});
      if (v - 1.2f > v0 + 1.4f) o.caixa(uc + du, v - 0.6f, 0.01f, 0.6f, 0.86f, 0.92f, t.destaque);
    }
  const Vector3 at = f.p(uc, v1 - 0.75f, 0);
  info.atX = at.x; info.atZ = at.z; info.atYaw = f.yaw(0, -1);
  const Vector3 ac = f.p(u0 + 1.15f, v0 + 0.9f, 0);
  info.acX = ac.x; info.acZ = ac.z;
  caminho(info, f, uc, u0, u1, v0, v1, uc - 0.9f, uc + 0.9f); // entra pela fila; a fila é de quem vem da rua
  if (nA > 1) vaga(info, f, u0 + 1.15f, v0 + 1.9f, f.yaw(-1, 0), InteriorInfo::PARADO); // alguém no 2º caixa eletrônico
}
}

namespace InteriorGeo {
bool montar(const CatalogoInteriores &cat, int tipo, const std::vector<Vector3> &pts, int aresta, float portaU, float chaoY, float tetoY,
            std::uint32_t sem, MalhaInterior &out, std::vector<float> &cv, std::vector<std::uint32_t> &ci, InteriorInfo &info) {
  if (tipo < 0 || tipo >= int(cat.tipos.size()) || pts.size() < 3) return false;
  const TipoInterior &t = cat.tipos[std::size_t(tipo)];
  const std::size_t n = pts.size();
  const Vector3 &A = pts[std::size_t(aresta)], &B = pts[(std::size_t(aresta) + 1) % n];
  const float L = std::hypot(B.x - A.x, B.z - A.z);
  if (L < PORTA_L + 1.f) return false;
  Moldura f{};
  f.ex = (B.x - A.x) / L; f.ez = (B.z - A.z) / L;
  f.ix = f.ez; f.iz = -f.ex; // contorno horário: para dentro
  f.ox = A.x + f.ex * portaU; f.oz = A.z + f.ez * portaU;
  if (!dentroPoly(pts, f.ox + f.ix * 0.6f, f.oz + f.iz * 0.6f)) { f.ix = -f.ix; f.iz = -f.iz; }
  float u0, u1, v0, v1;
  if (!salao(pts, f, 0.6f, u0, u1, v0, v1)) return false;

  MeshData &m = out.malha;
  m.mat = Mat::INTERIOR; m.param = 0;
  Obra o{m, cv, ci, f, chaoY};
  // ---- piso e teto (o contorno inteiro) ----
  std::vector<Tri::P> poly; poly.reserve(n);
  for (const Vector3 &q : pts) poly.push_back({q.x, q.z});
  std::vector<std::uint32_t> tris;
  if (Tri::earcut(poly, tris)) {
    const Color teto = escurecer(t.parede, 0.93f);
    for (std::size_t i = 0; i + 2 < tris.size(); i += 3) {
      Vector3 a{poly[tris[i]].x, chaoY, poly[tris[i]].z}, b{poly[tris[i + 1]].x, chaoY, poly[tris[i + 1]].z}, c{poly[tris[i + 2]].x, chaoY, poly[tris[i + 2]].z};
      if ((b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z) < 0) std::swap(b, c); // normal para cima
      m.tri(a, b, c, t.piso, false);
      o.colTri(a, b, c);
      m.tri({a.x, tetoY, a.z}, {c.x, tetoY, c.z}, {b.x, tetoY, b.z}, teto, false); // teto: para baixo
    }
  }
  // ---- paredes por dentro (recuadas 10 cm), com faixa da marca, rodapé e o vão da porta ----
  for (std::size_t k = 0; k < n; ++k) {
    const Vector3 &a = pts[k], &b = pts[(k + 1) % n];
    const float lk = std::hypot(b.x - a.x, b.z - a.z);
    if (lk < 0.05f) continue;
    const float kx = (b.x - a.x) / lk, kz = (b.z - a.z) / lk;
    float nx = kz, nz = -kx;
    const float mx = (a.x + b.x) * 0.5f, mz = (a.z + b.z) * 0.5f;
    if (!dentroPoly(pts, mx + nx * 0.3f, mz + nz * 0.3f)) { nx = -nx; nz = -nz; }
    auto parede = [&](float t0, float t1, float ya, float yb, float rec, Color c) {
      const Vector3 p0{a.x + kx * t0 + nx * rec, ya, a.z + kz * t0 + nz * rec}, p1{a.x + kx * t1 + nx * rec, ya, a.z + kz * t1 + nz * rec};
      const Vector3 fora{(p0.x + p1.x) * 0.5f - nx, (ya + yb) * 0.5f, (p0.z + p1.z) * 0.5f - nz};
      m.quadOut(p0, p1, {p1.x, yb, p1.z}, {p0.x, yb, p0.z}, c, fora, false); // face para dentro
    };
    auto paredeToda = [&](float t0, float t1) {
      parede(t0, t1, chaoY, tetoY, 0.1f, t.parede);
      parede(t0, t1, chaoY, chaoY + 0.12f, 0.11f, escurecer(t.parede, 0.6f));
      if (tetoY - chaoY > 2.9f) parede(t0, t1, chaoY + 2.35f, chaoY + 2.6f, 0.11f, t.destaque);
    };
    if (int(k) == aresta) {
      const float d0 = portaU - PORTA_L * 0.5f, d1 = portaU + PORTA_L * 0.5f;
      paredeToda(0, d0); paredeToda(d1, lk);
      parede(d0, d1, chaoY + PORTA_H, tetoY, 0.1f, t.parede);
      // batentes (espessura da parede no vão)
      for (float d : {d0, d1}) {
        const Vector3 p0{a.x + kx * d, chaoY, a.z + kz * d}, p1{a.x + kx * d + nx * 0.1f, chaoY, a.z + kz * d + nz * 0.1f};
        const Vector3 cen{a.x + kx * portaU, chaoY + 1.f, a.z + kz * portaU};
        m.quadOut(p0, p1, {p1.x, chaoY + PORTA_H, p1.z}, {p0.x, chaoY + PORTA_H, p0.z}, escurecer(t.destaque, 0.8f), Vector3{2 * p0.x - cen.x, chaoY + 1.f, 2 * p0.z - cen.z}, false);
      }
    } else {
      paredeToda(0, lk);
    }
  }
  // ---- lâmpadas no teto ----
  m.mat = Mat::LUZ_INTERIOR;
  for (float v = v0 + 1.5f; v < v1 - 0.5f; v += 3.f)
    for (float u = u0 + 1.5f; u < u1 - 0.5f; u += 3.f) {
      const float y = tetoY - 0.02f;
      const Vector3 a = f.p(u - 0.6f, v - 0.18f, y), b = f.p(u + 0.6f, v - 0.18f, y), c = f.p(u + 0.6f, v + 0.18f, y), d = f.p(u - 0.6f, v + 0.18f, y);
      m.quadOut(a, b, c, d, Color{255, 250, 236, 255}, Vector3{(a.x + c.x) * 0.5f, y + 1.f, (a.z + c.z) * 0.5f}, false);
    }
  m.mat = Mat::INTERIOR;
  // ---- móveis ----
  switch (t.layout) {
    case TipoInterior::ATENDIMENTO: atendimento(o, t, u0, u1, v0, v1, info); break;
    case TipoInterior::PRATELEIRAS:
      balcaoFundo(o, t, u0, u1, v0, v1, false, info, sem);
      prateleiras(o, t, u0, u1, v0, v1, info, sem);
      break;
    case TipoInterior::VITRINE:
      balcaoFundo(o, t, u0, u1, v0, v1, true, info, sem);
      mesas(o, t, u0, u1, v0 + 0.4f, v1 - 2.8f, info, sem);
      break;
    case TipoInterior::MESAS:
      balcaoFundo(o, t, u0, u1, v0, v1, false, info, sem);
      mesas(o, t, u0, u1, v0 + 0.4f, v1 - 2.8f, info, sem);
      break;
  }
  // ---- pontos de jogo ----
  info.tipo = tipo; info.comida = t.layout == TipoInterior::MESAS || t.layout == TipoInterior::VITRINE; info.chaoY = chaoY; info.semente = sem;
  info.portaX = f.ox; info.portaZ = f.oz; info.foraX = f.ox - f.ix * 1.2f; info.foraZ = f.oz - f.iz * 1.2f;
  info.contorno.clear(); info.cx = 0; info.cz = 0;
  for (const Vector3 &q : pts) { info.contorno.push_back({q.x, q.z}); info.cx += q.x; info.cz += q.z; }
  info.cx /= float(n); info.cz /= float(n); info.raio = 0;
  for (const Vector3 &q : pts) info.raio = std::max(info.raio, std::hypot(q.x - info.cx, q.z - info.cz));
  // caixa da malha (recorte por distância e câmera)
  Vector3 lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
  for (std::size_t i = 0; i + 2 < m.pos.size(); i += 3) {
    lo.x = std::min(lo.x, m.pos[i]); lo.y = std::min(lo.y, m.pos[i + 1]); lo.z = std::min(lo.z, m.pos[i + 2]);
    hi.x = std::max(hi.x, m.pos[i]); hi.y = std::max(hi.y, m.pos[i + 1]); hi.z = std::max(hi.z, m.pos[i + 2]);
  }
  out.caixa = {lo, hi};
  return true;
}
}
