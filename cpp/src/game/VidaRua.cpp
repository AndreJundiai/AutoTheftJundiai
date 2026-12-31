#include "game/VidaRua.hpp"
#include "ai/Peds.hpp"
#include "ai/Percepcao.hpp"
#include "audio/Voz.hpp"
#include "map/Streamer.hpp"
#include "render/Multidao.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
constexpr const char *CHAVES[] = {"bom_dia", "boa_tarde", "boa_noite", "onibus", "buzina", "susto", "batida", "esbarrao", "policia",
                                    "loja", "tropeco", "queda", "grito", "socorro", "socorrista", "revida", "ajuda", "implora", "filma", "denuncia", "roubado"};
constexpr int DONO_PONTO = 1000; // balões de quem espera o ônibus (os pedestres usam 0..N-1)
std::uint32_t embaralha(std::uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
/** Lugar da pessoa k no ponto: ao longo do banco (as 2 primeiras sentadas) ou em pé ao lado. */
void lugarNoPonto(float x, float z, float yaw, bool banco, int k, std::uint32_t h, float &ox, float &oz, bool &sentado) {
  if (banco) { // banco de rua: um em cada ponta
    const float s = k == 0 ? -0.42f : 0.42f; sentado = true;
    ox = x - std::cos(yaw) * s + std::sin(yaw) * 0.02f; oz = z + std::sin(yaw) * s + std::cos(yaw) * 0.02f; return;
  }
  const float dx = std::sin(yaw), dz = std::cos(yaw), ex = -dz, ez = dx;
  sentado = k < 2;
  const float ao = sentado ? (k == 0 ? -0.6f : 0.55f) : (k == 2 ? 1.95f : -2.3f) + float(h & 7u) * 0.05f, fr = sentado ? -0.32f : 0.15f + float((h >> 3) & 7u) * 0.05f;
  ox = x + ex * ao + dx * fr; oz = z + ez * ao + dz * fr;
}
}

bool VidaRua::carregar(const std::string &caminho) {
  static_assert(Peds::N <= MAX_P);
  par.fill(-1); dono.fill(-1);
  conversa.carregar(caminho);
  for (auto &u : ultimas) u.fill(-1);
  std::ifstream f(caminho);
  const nlohmann::json j = f ? nlohmann::json::parse(f, nullptr, false) : nlohmann::json();
  if (!j.is_object() || !j.contains("rua")) { TraceLog(LOG_WARNING, "RJ: falas da rua: chave 'rua' ausente em %s", caminho.c_str()); return false; }
  int n = 0;
  for (int t = 0; t < N_TEMAS; ++t)
    for (const auto &s : j["rua"].value(CHAVES[t], nlohmann::json::array())) {
      std::string q = s.get<std::string>();
      if (const std::size_t p = q.find("{jogador}"); p != std::string::npos) q.replace(p, 9, "André"); // trocado aqui: no laço só copia
      falas[t].push_back(std::move(q)); ++n;
    }
  TraceLog(LOG_INFO, "RJ: falas da rua: %d", n);
  return n > 0;
}

const char *VidaRua::fala(Tema tm) {
  const auto &v = falas[tm];
  if (v.empty()) return "";
  const int n = int(v.size()), evitar = std::min(3, n - 1); // tema curto evita menos
  auto &u = ultimas[tm]; int k = int(frand() * float(n)) % n;
  for (int volta = 0; volta < n; ++volta, k = (k + 1) % n) {
    bool repetida = false;
    for (int j = 0; j < evitar; ++j) repetida |= u[std::size_t((nUlt[tm] + 2 - j) % 3)] == k;
    if (!repetida) break;
  }
  u[std::size_t(nUlt[tm])] = k; nUlt[tm] = (nUlt[tm] + 1) % 3;
  return v[std::size_t(k)].c_str();
}

void VidaRua::dizerTexto(int dono, const char *s, Vector3 onde, int variante, bool mulher, float seg) {
  if (!*s) return;
  if (voz) { const auto j = Voz::jeito(variante, mulher); if (voz->dizer(dono, s, j, {onde.x, onde.y + 1.6f, onde.z})) seg = std::max(seg, voz->duracao(s, j) + 0.4f); }
  baloes.falar(dono, s, onde.x, onde.y, onde.z, seg); // a legenda aparece com ou sem voz
}

void VidaRua::falarSocorrista(int dono, Vector3 p) { dizerTexto(dono, fala(SOCORRISTA), p, dono, false, 3.f); }

void VidaRua::dizer(int i, Peds &p, Tema tm, float seg) { dizerFrase(i, p, fala(tm), seg); }

void VidaRua::dizerFrase(int i, Peds &p, const char *s, float seg) {
  const int v = p.variante(i);
  dizerTexto(i, s, {p.x[std::size_t(i)], p.y[std::size_t(i)], p.z[std::size_t(i)]}, v, p.multidao && p.multidao->pronto() && p.multidao->ehMulher(p.multidao->tipo(v)), seg);
}

int VidaRua::perto(const Peds &p, float px, float pz) const { return p.perto(px, pz, 2.2f); }

bool VidaRua::dizerDoTipo(int i, Peds &p, float seg) {
  const TipoRua *q = p.tipoDe(i); if (!q || q->falas.empty()) return false;
  const std::size_t k = std::size_t(i); const int v = p.variante(i);
  dizerTexto(i, q->falas[std::size_t(frand() * float(q->falas.size())) % q->falas.size()].c_str(), {p.x[k], p.y[k], p.z[k]}, v, p.multidao && p.multidao->pronto() && p.multidao->ehMulher(p.multidao->tipo(v)), seg);
  return true;
}

/** O gari varre, o pipoqueiro espera freguês, o carteiro confere o número: para, faz e segue andando. */
void VidaRua::trabalhar(int i, Peds &p, float dt, float dist) {
  const TipoRua *q = p.tipoDe(i); const std::size_t k = std::size_t(i);
  if (!q || q->paraMax <= 0 || p.state[k] != Peds::ANDANDO || par[k] >= 0 || (parada[k] -= dt) > 0) return;
  if (!p.naCalcada(i)) { parada[k] = 0.6f; return; } // termina de atravessar
  const float seg = q->paraMin + frand() * (q->paraMax - q->paraMin);
  parada[k] = q->andaMin + frand() * (q->andaMax - q->andaMin);
  p.parar(i, q->gesto, seg, p.yaw[k] + (frand() - 0.5f) * 1.2f); ++trabalhos;
  if (dist < 14.f && calma[k] <= 0 && frand() < 0.45f && dizerDoTipo(i, p, 3.2f)) calma[k] = 9;
}

void VidaRua::conversar(int i, Peds &p, float px, float pz) {
  const std::size_t k = std::size_t(i);
  p.parar(i, frand() < 0.25f ? Multidao::APONTAR : Multidao::CONVERSAR, 4.5f, std::atan2(px - p.x[k], pz - p.z[k]));
  if (par[k] >= 0) { par[std::size_t(par[k])] = -1; par[k] = -1; } // larga a conversa em que estava e atende o jogador
  if (frand() > 0.35f || !dizerDoTipo(i, p, 4.5f)) dizerFrase(i, p, conversa.comJogador(i, agora()), 4.5f); // quem está trabalhando às vezes fala do serviço
  calma[k] = 12;
}

void VidaRua::update(float dt, Peds &p, const Streamer *mapa, const RoadGraph &grafo, const Wanted &w, float h, float px, float pz, float yawJog, bool dirigindo, float vel, bool buzina) {
  t += dt; hora = h; procurado = w.level > 0; conversa.passar(dt);
  baloes.update(dt);
  buzinaCD -= dt;
  const bool soou = buzina && buzinaCD <= 0;
  if (soou) buzinaCD = 1.5f;
  vozes = std::min(3.f, vozes + dt * 1.2f); tLigou -= dt;
  if (percepcao) { Percebido e; for (int i = 0; i < Peds::N; ++i) if (percepcao->tirar(i, e)) reagir(i, e, p, w.pendente > 0); }
  const float fx = std::sin(yawJog), fz = std::cos(yawJog);
  for (int i = 0; i < Peds::N; ++i) {
    const std::size_t k = std::size_t(i);
    calma[k] -= dt;
    if (const int v = p.act[k] ? p.variante(i) : -1; v != dono[k]) { dono[k] = v; conversa.esquecer(i); irrita[k] = 0; }
    if (!p.act[k] || p.state[k] == Peds::CAIDO || p.state[k] == Peds::NALOJA) {
      par[k] = -1;
      if (!p.act[k] || p.morto[k]) { if (voz) voz->calar(i); baloes.calar(i); } // sumiu ou morreu: a voz para junto
      if (p.noBalcao(i) && !pediu[k] && std::hypot(p.x[k] - px, p.z[k] - pz) < 14.f) { pediu[k] = true; dizer(i, p, LOJA, 2.8f); } // faz o pedido
      continue;
    }
    pediu[k] = false;
    if (const bool f = p.state[k] == Peds::FUGINDO; f != fugia[k]) { // parou de correr: recupera o fôlego e vira para ver se passou
      fugia[k] = f; const float r = frand(), ox = p.deOndeX(i) - p.x[k], oz = p.deOndeZ(i) - p.z[k];
      if (!f && p.state[k] == Peds::ANDANDO && !p.guiado[k] && p.naCalcada(i) && std::hypot(ox, oz) < 90.f && r < NPC_CONFIG.olhaAtras) p.parar(i, r < 0.5f ? Multidao::OLHAR : Multidao::ESPERA, 1.8f + 4.f * r, std::atan2(ox, oz));
    }
    baloes.mover(i, p.x[k], p.y[k], p.z[k]);
    if (voz) voz->mover(i, {p.x[k], p.y[k] + 1.6f, p.z[k]});
    const float dx = p.x[k] - px, dz = p.z[k] - pz, d = std::sqrt(dx * dx + dz * dz), frente = (dx * fx + dz * fz) / (d + 1e-3f);
    // conversa em andamento: alterna falas e gestos; acaba quando um dos dois sai
    if (const int o = par[k]; o >= 0) {
      if (p.guiado[k] || p.state[k] != Peds::PARADO || !p.act[std::size_t(o)] || par[std::size_t(o)] != i) par[k] = -1;
      else if (i < o && (papoT[k] -= dt) <= 0) {
        int quem = i; const char *frase = conversa.seguir(i, quem);
        if (!frase) { p.parar(i, Multidao::ACENAR, 1.2f, p.rumo[k]); p.parar(o, Multidao::ACENAR, 1.2f, p.rumo[std::size_t(o)]); par[k] = par[std::size_t(o)] = -1; } // acabou o assunto: despedem-se
        else {
          const int ouve = quem == i ? o : i; const float seg = std::max(2.8f, voz ? voz->duracao(frase, Voz::jeito(p.variante(quem), p.multidao && p.multidao->pronto() && p.multidao->ehMulher(p.multidao->tipo(p.variante(quem))))) + 0.7f : 0.f);
          papoT[k] = seg;
          p.parar(quem, frand() < 0.15f ? Multidao::APONTAR : Multidao::CONVERSAR, seg + 2.f, p.rumo[std::size_t(quem)]); p.parar(ouve, ouve % 2 ? Multidao::ESPERA : Multidao::PARADO, seg + 2.f, p.rumo[std::size_t(ouve)]);
          if (d < 22.f) dizerFrase(quem, p, frase, seg);
        }
      }
    }
    irrita[k] = std::max(0.f, irrita[k] - dt * 0.12f); encostou[k] -= dt;
    if (!dirigindo && vel > 0.8f && d < 0.8f && frente > 0.2f && !p.tropecou(i) && encostou[k] <= 0) { // contato a pé: vale a velocidade CONTRA a pessoa, não a de quem só passa relando
      const NpcCorpo &C = NPC_CONFIG.corpo; const float contra = vel * frente - (p.state[k] == Peds::ANDANDO ? p.speed[k] * (std::sin(p.yaw[k]) * fx + std::cos(p.yaw[k]) * fz) : 0.f), deLado = std::fabs(dx * fz - dz * fx);
      const bool cai = vel > C.cairCom && deLado < C.deFrente && !p.guiado[k] && par[k] < 0, tromba = contra > C.trombar && deLado < 0.55f;
      if (cai || tromba || (contra > C.relar && d < 0.62f)) {
        encostou[k] = 0.7f; if (cai || tromba) conversa.trombou(i); p.encostar(i, px, pz, fx * vel, fz * vel); irrita[k] += cai || tromba ? 1.f : 0.5f; ++(cai || tromba ? esbarroes : relados); ++reacoes;
        if (cai) derrubou = i; else if (tromba) p.esbarrar(i);
        if (irrita[k] >= C.irritaCom && !cai && !p.guiado[k] && par[k] < 0) { // já é o terceiro: perde a paciência
          irrita[k] = 0; dizer(i, p, REVIDA, 2.6f); if (p.jeito(i) == Peds::REVIDA) p.brigar(i); else p.parar(i, Multidao::APONTAR, 2.4f, std::atan2(-dx, -dz));
        } else if (calma[k] <= 0 || (cai || tromba)) dizer(i, p, ESBARRAO, 2.4f);
        calma[k] = std::max(calma[k], cai || tromba ? 8.f : 5.f); continue;
      }
    }
    trabalhar(i, p, dt, d);
    if (calma[k] > 0) continue;
    const float paraMim = std::atan2(-dx, -dz);
    if (dirigindo) {
      if (p.state[k] == Peds::FUGINDO && d < 14.f) { dizer(i, p, SUSTO, 2.4f); calma[k] = 9; ++reacoes; } // tirou fina
      else if (soou && d < 16.f && frente > 0.2f) {
        if (d < 7.f && vel > 1.5f) p.assustar(i, px, pz, 1.6f);
        else p.parar(i, frand() < 0.6f ? Multidao::REAGIR : Multidao::APONTAR, 2.2f, paraMim);
        dizer(i, p, BUZINA, 2.6f); calma[k] = 7; ++reacoes;
      }
      continue;
    }
    if (w.level > 0 && (perseguido || (percepcao && percepcao->viuCrime(i)))) { // viu o que ele fez, ou vê a polícia atrás dele: abre caminho
      if (d < 5.f && p.state[k] != Peds::FUGINDO) { p.assustar(i, px, pz, 2.5f); dizer(i, p, POLICIA, 2.6f); calma[k] = 12; ++reacoes; }
      continue;
    }
    if (d < 3.4f && d > 0.9f && par[k] < 0 && !p.guiado[k] && !p.corredor[k] && p.state[k] == Peds::ANDANDO) { // cruzou com o jogador
      calma[k] = 14.f + frand() * 20.f;
      if (frand() < 0.55f) { p.parar(i, Multidao::ACENAR, 1.6f, paraMim); dizer(i, p, hora < 5.f || hora >= 18.5f ? BOA_NOITE : hora < 12.f ? BOM_DIA : BOA_TARDE, 2.6f); ++reacoes; }
    }
  }
  // sozinho na calçada: de vez em quando para para mexer no celular, atender uma ligação ou olhar em volta
  if ((tCelular -= dt) <= 0) {
    tCelular = 1.1f;
    const int i = int(frand() * float(Peds::N)) % Peds::N; const std::size_t k = std::size_t(i);
    if (p.act[k] && !p.guiado[k] && !p.ocupado(i) && p.naCalcada(i) && p.state[k] == Peds::ANDANDO && !p.corredor[k] && par[k] < 0 && calma[k] <= 0) {
      const float g = frand(), seg = 6.f + frand() * 10.f;
      p.parar(i, g < 0.45f ? Multidao::TELEFONE : g < 0.75f ? Multidao::LIGACAO : g < 0.9f ? Multidao::ESPERA : Multidao::OLHAR, seg, p.yaw[k] + (frand() - 0.5f) * 1.2f);
      calma[k] = seg + 15.f; ++celulares;
    }
  }
  // dois pedestres que se cruzam: às vezes param para conversar
  if ((tPares -= dt) <= 0) {
    tPares = 0.4f;
    for (int i = 0; i < Peds::N; ++i) {
      const std::size_t a = std::size_t(i);
      if (!p.act[a] || p.guiado[a] || p.state[a] != Peds::ANDANDO || p.corredor[a] || !p.naCalcada(int(a)) || par[a] >= 0 || calma[a] > 0) continue;
      for (int j = i + 1; j < Peds::N; ++j) {
        const std::size_t b = std::size_t(j);
        if (!p.act[b] || p.guiado[b] || p.state[b] != Peds::ANDANDO || p.corredor[b] || !p.naCalcada(int(b)) || par[b] >= 0 || calma[b] > 0) continue;
        const float dx = p.x[b] - p.x[a], dz = p.z[b] - p.z[a], d2 = dx * dx + dz * dz;
        if (d2 > 2.4f * 2.4f || d2 < 0.5f) continue;
        if (frand() > 0.7f) { calma[a] = 15; continue; } // nem todo mundo se conhece
        const float seg = 9.f + frand() * 10.f, r = std::atan2(dx, dz);
        if (!conversa.juntar(i, j, agora())) continue;
        p.parar(i, Multidao::PARADO, seg, r); p.parar(j, Multidao::PARADO, seg, r + PI);
        par[a] = j; par[b] = i; papoT[a] = papoT[b] = 0.4f; calma[a] = calma[b] = seg + 20.f; ++conversas;
        break;
      }
    }
  }
  // lojas abertas perto: alguém que passa na porta entra
  if (mapa && (tLoja -= dt) <= 0) {
    tLoja = 1.5f;
    mapa->forEachInterior([&](const InteriorInfo &q) {
      if (std::hypot(q.portaX - px, q.portaZ - pz) > 100.f || frand() > 0.7f * movimentoLoja(hora, q.comida)) return;
      for (int i = 0; i < Peds::N; ++i) {
        const std::size_t k = std::size_t(i);
        if (!p.act[k] || p.guiado[k] || p.state[k] != Peds::ANDANDO || par[k] >= 0 || calma[k] > 0 || std::hypot(p.x[k] - q.foraX, p.z[k] - q.foraZ) > 13.f) continue;
        if (p.visitar(i, grafo, q, 8.f + frand() * 14.f)) { calma[k] = 60.f; ++visitas; return; }
      }
    });
  }
  // pontos de ônibus perto
  if (mapa && (tPontos -= dt) <= 0) {
    tPontos = 1.f; nPontos = 0;
    mapa->forEachPontoOnibus([&](const PontoOnibus &q) {
      if (nPontos < PONTOS && std::hypot(q.x - px, q.z - pz) < 85.f) pontos[std::size_t(nPontos++)] = {q.x, q.z, q.yaw, embaralha(std::uint32_t(int(q.x * 4.f)) * 73856093u ^ std::uint32_t(int(q.z * 4.f)) * 19349663u), q.banco};
    });
  }
  if (mapa && (tOnibus -= dt) <= 0) { // alguém no ponto comenta
    tOnibus = 6.f + frand() * 8.f;
    for (int q = 0; q < nPontos; ++q) {
      const Ponto &o = pontos[std::size_t(q)]; const int n = pessoasNoPonto(o);
      if (n == 0 || o.banco || std::hypot(o.x - px, o.z - pz) > 16.f) continue;
      const int k = int(frand() * float(n)) % n; float x, z; bool sent;
      lugarNoPonto(o.x, o.z, o.yaw, o.banco, k, embaralha(o.sem + std::uint32_t(k)), x, z, sent);
      const int v = int(embaralha(o.sem + std::uint32_t(k)) % 97u);
      dizerTexto(DONO_PONTO + q, fala(ONIBUS), {x, mapa->height(x, z) + (sent ? -0.35f : 0.2f), z}, v, p.multidao && p.multidao->pronto() && p.multidao->ehMulher(p.multidao->tipo(v)), 3.2f);
      break;
    }
  }
}

int VidaRua::pessoasNoPonto(const Ponto &o) const {
  const std::uint32_t s = o.sem;
  const float dia = std::clamp(std::min(hora - 5.f, 22.5f - hora), 0.f, 1.f); // de madrugada ninguém
  if (o.banco) return int(float(s % 3u) * dia + 0.5f); // 0, 1 ou 2 sentados
  return int(float(1u + s % std::uint32_t(POR_PONTO)) * dia + 0.5f);
}

void VidaRua::evento(const Event &e, Peds &p, float, float) {
  const int vit = int(e.b); if (vit < 0 || vit >= Peds::N || e.type == Ev::Batida) return; const auto k = std::size_t(vit);
  if (e.type == Ev::Tropecou) { if (calma[k] <= 6) { dizer(vit, p, TROPECO, 2.4f); calma[k] = 8; } }
  else if (e.type == Ev::Atropelou || e.type == Ev::AtropeloRua) { par[k] = -1; if (!p.grave(vit)) dizer(vit, p, QUEDA, 3.f); }
  else if (e.type == Ev::Golpe) { // quem apanha responde do jeito dele
    par[k] = -1; if (p.state[k] == Peds::CAIDO || calma[k] > 6.f) return;
    dizer(vit, p, p.state[k] == Peds::BRIGANDO ? REVIDA : p.guiado[k] || p.jeito(vit) == Peds::PEDE_AJUDA ? AJUDA : p.jeito(vit) == Peds::IMPLORA ? IMPLORA : TROPECO, 2.4f); calma[k] = 8;
  }
}

void VidaRua::reagir(int i, const Percebido &e, Peds &p, bool temCrime) {
  const auto k = std::size_t(i); const bool urgente = e.grav >= NPC_CONFIG.urgente;
  if (!p.act[k] || p.state[k] == Peds::CAIDO || p.state[k] == Peds::NALOJA || p.state[k] == Peds::BRIGANDO || p.state[k] == Peds::INDO_A || p.socorrido[k]) return;
  if (!urgente && (calma[k] > 6.f || p.state[k] == Peds::FUGINDO)) return; // já está cuidando de outra coisa
  const float d = std::hypot(p.x[k] - e.x, p.z[k] - e.z), rumo = std::atan2(e.x - p.x[k], e.z - p.z[k]), r = frand();
  const auto grita = [&](Tema t) { if (podeFalar()) dizer(i, p, t, 2.4f); };
  if (p.guiado[k]) { if (e.tipo == Est::TIRO || (e.tipo == Est::ATROPELO && d < 6.f)) p.assustar(i, e.x, e.z, 4.f); return; } // morador da história: só foge do perigo
  if (e.tipo == Est::SIRENE) { if (r < 0.4f && p.state[k] == Peds::ANDANDO && p.naCalcada(i)) p.parar(i, Multidao::OLHAR, 1.2f + r * 2.f, rumo); return; }
  if (e.viu && (e.tipo == Est::BATIDA || e.jogador)) conversa.viu(i, e.tipo == Est::BATIDA ? Conversas::BATIDA : Conversas::CRIME, e.jogador); // vira assunto
  ++reacoes; par[k] = -1; const Peds::Jeito j = p.jeito(i);
  if (e.tipo == Est::TIRO) { // ninguém fica por perto: uns correm na hora, outros travam agachados
    if (!e.viu && d > 45.f && r < 0.5f) { p.parar(i, Multidao::OLHAR, 1.f + r, rumo); calma[k] = 2; return; }
    if (j == Peds::REVIDA && d > 22.f && r < 0.6f && !p.ocupado(i)) { p.parar(i, Multidao::TELEFONE, 3.f + 4.f * r, rumo); ++filmando; grita(FILMA); calma[k] = 5; return; } // o corajoso filma de longe
    if ((j == Peds::IMPLORA || r > 0.9f) && d > 6.f) { p.parar(i, Multidao::AGACHAR, 3.5f + 3.f * r, rumo + PI); grita(GRITO); calma[k] = 7; return; }
    p.assustar(i, e.x, e.z, 6.f + 5.f * r); grita(GRITO); calma[k] = 12; return;
  }
  if (!e.viu) { // só ouviu: vira para ver o que é (e, se ainda der, vê)
    if (p.state[k] == Peds::ANDANDO || p.state[k] == Peds::PARADO) p.parar(i, Multidao::OLHAR, 1.4f + 1.4f * r, rumo);
    calma[k] = 2; return;
  }
  calma[k] = 11.f + 4.f * r; const bool maos = !p.ocupado(i), liga = temCrime && maos && tLigou <= 0 && d > 5.f;
  const auto filma = [&](float seg) { p.parar(i, maos ? Multidao::TELEFONE : Multidao::OLHAR, seg, rumo); if (maos) { ++filmando; grita(FILMA); } };
  const auto telefona = [&] { p.parar(i, Multidao::LIGACAO, 7.f, rumo); tLigou = 8.f; }; // a fala e o efeito vêm de game/Policia, que escolhe quem já está ligando
  const auto &C = NPC_CONFIG; // curiosos: vão ver de perto, cada um de um lado, e uns filmam
  const auto junta = [&] { return maos && j != Peds::FOGE && d > C.curiosoDe && d < C.curiosoAte && frand() < C.curioso && p.irAte(i, e.x - (e.x - p.x[k]) / d * C.curiosoPerto + (r - 0.5f) * 3.f, e.z - (e.z - p.z[k]) / d * C.curiosoPerto + (frand() - 0.5f) * 3.f, r < 0.35f ? Multidao::TELEFONE : r < 0.6f ? Multidao::APONTAR : Multidao::OLHAR, 5.f + 6.f * r); };
  switch (e.tipo) {
  case Est::BATIDA:
    if (d < 5.f) { p.assustar(i, e.x, e.z, 1.8f + r); grita(SUSTO); }
    else if (junta()) grita(BATIDA);
    else { p.parar(i, r < 0.6f ? Multidao::APONTAR : Multidao::OLHAR, 3.f + 4.f * r, rumo); grita(BATIDA); }
    return;
  case Est::CORPO:
    if (j == Peds::FOGE || d < 3.f) { p.assustar(i, e.x, e.z, 3.f + 2.f * r); grita(GRITO); }
    else if (junta()) grita(SUSTO);
    else { p.parar(i, r < 0.5f ? Multidao::APONTAR : Multidao::OLHAR, 3.f + 4.f * r, rumo); grita(GRITO); }
    return;
  case Est::ATROPELO:
    if (d < 6.f || j == Peds::FOGE) { p.assustar(i, e.x, e.z, 2.f + 2.f * r); grita(GRITO); }
    else if (liga && (j == Peds::PEDE_AJUDA || r < 0.25f)) telefona();
    else { p.parar(i, r < 0.6f ? Multidao::APONTAR : Multidao::OLHAR, 4.f + 3.f * r, rumo); grita(d < 11.f ? GRITO : BATIDA); }
    return;
  default: // agressão e roubo
    if (d < 5.f || j == Peds::FOGE) { p.assustar(i, e.x, e.z, 4.f + 3.f * r); grita(GRITO); }
    else if (liga && (j == Peds::PEDE_AJUDA || r < 0.3f)) telefona();
    else if (j == Peds::IMPLORA && r < 0.6f) { p.assustar(i, e.x, e.z, 3.f); grita(GRITO); }
    else filma(5.f + 4.f * r);
  }
}

void VidaRua::draw(const Peds &p, const Streamer &mapa, Vector3 cam) const {
  Multidao *md = p.multidao && p.multidao->pronto() ? p.multidao : nullptr;
  if (!md || nPontos == 0) return;
  md->comecar();
  for (int q = 0; q < nPontos; ++q) {
    const Ponto &o = pontos[std::size_t(q)];
    if (std::hypot(o.x - cam.x, o.z - cam.z) > 80.f || (o.banco && mapa.faltaPeca(o.x, o.z, 1.5f))) continue; // levaram o banco: ninguém fica sentado no ar
    const int n = pessoasNoPonto(o);
    for (int k = 0; k < n; ++k) {
      const std::uint32_t h = embaralha(o.sem + std::uint32_t(k)); float x, z; bool sent;
      lugarNoPonto(o.x, o.z, o.yaw, o.banco, k, h, x, z, sent);
      // o ponto fica sobre a calçada (0,26 m acima do relevo, como no Cenario)
      const Multidao::Clipe c = sent ? Multidao::SENTAR : (h >> 6) % 3u == 0 ? Multidao::TELEFONE : (h >> 6) % 3u == 1 ? Multidao::ESPERA : Multidao::PARADO;
      md->desenhar(md->tipo(int(h % 97u)), c, t / Multidao::duracao(c) + float(h & 15u) * 0.06f, x, mapa.height(x, z) + (sent ? 0.26f : 0.2f), z, o.yaw + (sent ? 0.f : (k == 2 ? 0.5f : -0.4f)));
    }
  }
  md->fim();
}
