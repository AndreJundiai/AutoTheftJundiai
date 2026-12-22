#include "game/ParqueVivo.hpp"
#include "ai/Peds.hpp"
#include "map/Streamer.hpp"
#include "render/Multidao.hpp"
#include <cmath>

namespace {
std::uint32_t hashU(std::uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
float frac01(std::uint32_t h) { return float(h & 0xffffu) / 65535.f; }
}

void ParqueVivo::update(float dt, float px, float pz, float h, const Streamer &mapa) {
  t += dt; hora = h;
  atual = nullptr; dentro = nullptr;
  float bd = 250.f;
  mapa.forEachParque([&](const ParqueInfo &p) {
    const float d = std::hypot(p.cx - px, p.cz - pz) - p.raio;
    if (d < bd) { bd = d; atual = &p; }
    if (d < 0.5f && p.dentro(px, pz)) dentro = &p;
  });
}

int ParqueVivo::pessoas() const {
  if (!atual) return 0;
  // dia cheio das 7h às 19h, transição de 1 h nas pontas
  const float dia = std::fmin(1.f, std::fmax(0.f, std::fmin(hora - 6.f, 20.f - hora)));
  return int(float(atual->pessoasNoite) + float(atual->pessoasDia - atual->pessoasNoite) * dia + 0.5f);
}

void ParqueVivo::draw(const Peds &peds, const Material &mat, const Streamer &mapa, Vector3 cam) const {
  if (!atual || atual->nPista < 2) return;
  const ParqueInfo &p = *atual;
  if ((p.cx - cam.x) * (p.cx - cam.x) + (p.cz - cam.z) * (p.cz - cam.z) > (p.raio + 90.f) * (p.raio + 90.f)) return;
  Multidao *md = peds.multidao && peds.multidao->pronto() ? peds.multidao : nullptr;
  if (md) md->comecar();
  const int n = pessoas();
  const float volta = p.acum[p.nPista];
  const std::uint32_t base = hashU(std::uint32_t(p.cx * 3.f) ^ std::uint32_t(p.cz * 7.f));
  for (int i = 0; i < n; ++i) {
    const std::uint32_t h = hashU(base + std::uint32_t(i) * 2654435761u);
    const int papel = i % 5, var = int(h % 97u);
    float x, z, yaw, fase; Multidao::Clipe clipe;
    if ((papel == 3 && p.nBancos > 0) || (papel == 4 && i % 10 == 9 && p.nBancos > 0)) { // sentado num banco
      const ParqueInfo::Banco &b = p.bancos[(h >> 5) % std::uint32_t(p.nBancos)];
      x = b.x; z = b.z; yaw = b.yaw; clipe = Multidao::SENTAR; fase = 0.5f;
    } else if (papel == 4) { // na praça: parado conversando ou acenando
      const float ang = frac01(h >> 3) * 6.2832f, r = 3.5f + frac01(h >> 9) * 4.f;
      x = p.pracaX + std::cos(ang) * r; z = p.pracaZ + std::sin(ang) * r; yaw = std::atan2(-std::cos(ang), -std::sin(ang)); // de frente para o centro da praça
      constexpr Multidao::Clipe NA_PRACA[8] = {Multidao::ACENAR, Multidao::CONVERSAR, Multidao::ESPERA, Multidao::CONVERSAR, Multidao::TELEFONE, Multidao::PARADO, Multidao::CONVERSAR, Multidao::ESPERA};
      clipe = NA_PRACA[h & 7u]; fase = t / Multidao::duracao(clipe) + frac01(h);
    } else { // na pista: caminhando (papéis 0 e 1) ou correndo (2); metade no sentido contrário
      const bool corre = papel == 2;
      const float v = (corre ? 2.7f : 1.15f) * (0.85f + 0.3f * frac01(h >> 7)), sentido = (h & 1u) ? 1.f : -1.f;
      const float s = frac01(h >> 11) * volta + sentido * v * t;
      const Vector2 q = p.naPista(s, yaw);
      const float lado = ((h >> 2) & 1u) ? 0.6f : -0.6f; // faixa da esquerda/direita da pista
      const float nx = std::cos(yaw), nz = -std::sin(yaw);
      x = q.x + nx * lado; z = q.y + nz * lado;
      if (sentido < 0) yaw += 3.1416f;
      clipe = corre ? Multidao::CORRER : Multidao::ANDAR;
      fase = t * v / (md ? md->passada(md->tipo(var), clipe) : 1.4f) + frac01(h);
    }
    const float y = mapa.height(x, z);
    if (md) md->desenhar(md->tipo(var), clipe, fase, x, y, z, yaw);
    else peds.drawStatic(mat, x, y, z, yaw, var, 0.f, false);
  }
  if (md) md->fim();
}
