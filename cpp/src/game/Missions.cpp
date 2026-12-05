#include "game/Missions.hpp"
#include "raylib.h"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include <cmath>
#include <cstdio>
extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

Missions *Missions::self = nullptr;
static std::string gPath;

Missions::~Missions() { if (L) lua_close(L); if (self == this) self = nullptr; }

// ---------------- funções que o Lua pode chamar (tabela `jogo`) ----------------
int Missions::l_hud(lua_State *L) { if (self) { std::snprintf(self->objBuf, sizeof self->objBuf, "%s", luaL_checkstring(L, 1)); self->ligacaoT = 0; } return 0; }
int Missions::l_ligacao(lua_State *L) { if (self) { self->ligDe = luaL_checkstring(L, 1); self->ligTx = luaL_checkstring(L, 2); self->ligacaoT = 7; } return 0; }
int Missions::l_falhar(lua_State *L) { if (self) { self->falha = luaL_checkstring(L, 1); self->falhou = true; } return 0; }
int Missions::l_dinheiro(lua_State *L) { if (self) self->dinheiroPendente += float(luaL_checknumber(L, 1)); return 0; }
int Missions::l_procurado(lua_State *L) { if (self) self->procuradoPendente = int(luaL_checkinteger(L, 1)); return 0; }
int Missions::l_dano(lua_State *L) { if (self) { self->dano += float(luaL_checknumber(L, 1)); lua_pushnumber(L, self->dano); return 1; } return 0; }

bool Missions::load(const std::string &path) {
  self = this; gPath = path;
  if (L) lua_close(L);
  L = luaL_newstate();
  luaL_openlibs(L);
  lua_newtable(L);
  const luaL_Reg fns[] = {{"hud", l_hud}, {"ligacao", l_ligacao}, {"falhar", l_falhar}, {"dinheiro", l_dinheiro}, {"procurado", l_procurado}, {"dano", l_dano}, {nullptr, nullptr}};
  luaL_setfuncs(L, fns, 0);
  lua_newtable(L); lua_setfield(L, -2, "var");
  lua_setglobal(L, "jogo");
  if (luaL_dofile(L, path.c_str()) != LUA_OK) { TraceLog(LOG_ERROR, "ATJ: erro no Lua: %s", lua_tostring(L, -1)); lua_pop(L, 1); return false; }
  lua_getglobal(L, "missoes");
  nMissoes = lua_istable(L, -1) ? int(lua_rawlen(L, -1)) : 0;
  lua_pop(L, 1);
  if (int(estados.size()) != nMissoes) estados.assign(std::size_t(nMissoes), Estado::NAO_INICIADA); // recarga (falha) mantém
  return nMissoes > 0;
}

void Missions::marcar(int m, Estado e) {
  if (m < 0 || m >= int(estados.size()) || estados[std::size_t(m)] == e) return;
  TraceLog(LOG_INFO, "ATJ: missao %d/%d: %s -> %s", m + 1, nMissoes, nomeEstado(estados[std::size_t(m)]), nomeEstado(e));
  estados[std::size_t(m)] = e;
}

void Missions::comecarEm(int m) {
  for (int i = 0; i < nMissoes; ++i) estados[std::size_t(i)] = i < m ? Estado::CONCLUIDA : Estado::NAO_INICIADA; // jogo salvo
  if (m >= 0 && m < nMissoes) { mi = m; iniciada = false; pausa = 1; }
  if (m >= nMissoes) fim = true;
}

bool Missions::pos(int lugar, float &x, float &z) const {
  if (lugar <= -100) { const std::size_t k = std::size_t(-100 - lugar); if (k >= pontos.size()) return false; x = pontos[k].x; z = pontos[k].z; return true; }
  return places.get(lugar, x, z);
}

bool Missions::destino(float &x, float &z) const {
  if (cur.temPonto) { x = cur.ptX; z = cur.ptZ; return true; }
  return !cur.lugares.empty() && pos(cur.lugares[0], x, z);
}

void Missions::definirPonto(const char *id, float x, float z) {
  for (Ponto &p : pontos) if (p.id == id) { p.x = x; p.z = z; return; }
  pontos.push_back({id, x, z});
}

// id do roteiro → índice no Guia, ou −100−k para os pontos de jogo (caixa, dom, casa)
static int lugarIdx(const Guia &g, const std::vector<Missions::Ponto> &pts, const char *id) {
  for (std::size_t k = 0; k < pts.size(); ++k) if (pts[k].id == id) return -100 - int(k);
  for (std::size_t i = 0; i < g.lugares.size(); ++i) if (g.lugares[i].id == id) return int(i);
  return -1;
}

// lê a etapa atual da tabela Lua para a struct (só no começo da etapa: aqui pode alocar)
void Missions::lerEtapa() {
  cur = Etapa{};
  lua_getglobal(L, "missoes"); lua_rawgeti(L, -1, mi + 1); lua_getfield(L, -1, "etapas");
  const int n = int(lua_rawlen(L, -1));
  if (si >= n) { cur.tipo = NADA; lua_pop(L, 3); return; }
  lua_rawgeti(L, -1, si + 1);
  auto str = [&](const char *k) { lua_getfield(L, -1, k); std::string v = lua_isstring(L, -1) ? lua_tostring(L, -1) : ""; lua_pop(L, 1); return v; };
  auto num = [&](const char *k, float d) { lua_getfield(L, -1, k); const float v = lua_isnumber(L, -1) ? float(lua_tonumber(L, -1)) : d; lua_pop(L, 1); return v; };
  const std::string tipo = str("tipo");
  cur.tipo = tipo == "entrar_carro" ? ENTRAR : tipo == "ir_ate" ? IR : tipo == "esperar" ? ESPERAR : tipo == "corrida" ? CORRIDA : tipo == "perseguir" ? PERSEGUIR
           : tipo == "fugir" ? FUGIR : tipo == "taxi" ? TAXI : tipo == "escolha" ? ESCOLHA : tipo == "fim" ? FIM : tipo == "comprar" ? COMPRAR : NADA;
  cur.texto = str("texto"); cur.carro = str("carro");
  cur.prazo = num("prazo", 0); cur.raio = num("raio", 18); cur.segundos = num("segundos", 3); cur.carga = num("carga", 0);
  cur.estrelas = int(num("estrelas", 0)); cur.corridas = int(num("corridas", 1));
  cur.distancia = num("distancia", 0); cur.custo = num("custo", 0);
  lua_getfield(L, -1, "a_pe"); cur.aPe = lua_toboolean(L, -1); lua_pop(L, 1);
  if (cur.tipo == COMPRAR && cur.raio == 18) cur.raio = 3.5f;
  const std::string lug = str("lugar"), ate = str("ate");
  if (!lug.empty()) cur.lugares.push_back(lugarIdx(guia, pontos, lug.c_str()));
  if (!ate.empty()) cur.lugares.push_back(lugarIdx(guia, pontos, ate.c_str()));
  lua_getfield(L, -1, "pontos");
  if (lua_istable(L, -1)) for (int i = 1; i <= int(lua_rawlen(L, -1)); ++i) { lua_rawgeti(L, -1, i); cur.lugares.push_back(lugarIdx(guia, pontos, lua_tostring(L, -1))); lua_pop(L, 1); }
  lua_pop(L, 1);
  lua_getfield(L, -1, "opcoes");
  if (lua_istable(L, -1)) for (int i = 1; i <= int(lua_rawlen(L, -1)); ++i) { lua_rawgeti(L, -1, i); lua_getfield(L, -1, "texto"); cur.opcoes.push_back(lua_isstring(L, -1) ? lua_tostring(L, -1) : "?"); lua_pop(L, 2); }
  lua_pop(L, 1);
  lua_pop(L, 4);
}

// chama missoes[mi].<fn>(ev, a, b) se existir
void Missions::callLua(const char *fn, const char *ev, float a, float b) {
  lua_getglobal(L, "missoes"); lua_rawgeti(L, -1, mi + 1); lua_getfield(L, -1, fn);
  if (lua_isfunction(L, -1)) {
    int na = 0;
    if (ev) { lua_pushstring(L, ev); lua_pushnumber(L, a); lua_pushnumber(L, b); na = 3; }
    if (lua_pcall(L, na, 0, 0) != LUA_OK) { TraceLog(LOG_ERROR, "ATJ: erro no Lua (%s): %s", fn, lua_tostring(L, -1)); lua_pop(L, 1); }
    lua_pop(L, 2);
  } else lua_pop(L, 3);
}

void Missions::startMissao(MissionCmd &cmd, EventBus<> &bus) {
  (void)cmd;
  iniciada = true; si = 0; dano = 0;
  marcar(mi, Estado::EM_ANDAMENTO);
  lua_getglobal(L, "missoes"); lua_rawgeti(L, -1, mi + 1);
  lua_getfield(L, -1, "titulo"); tit = lua_isstring(L, -1) ? lua_tostring(L, -1) : "Missao"; lua_pop(L, 1);
  lua_getfield(L, -1, "ligacao");
  if (lua_istable(L, -1)) { lua_getfield(L, -1, "de"); ligDe = lua_tostring(L, -1); lua_pop(L, 1); lua_getfield(L, -1, "texto"); ligTx = lua_tostring(L, -1); lua_pop(L, 1); ligacaoT = 8; }
  lua_pop(L, 3);
  callLua("ao_iniciar");
  bus.push({Ev::MissaoInicio, float(mi)});
  startEtapa(cmd, bus);
}

void Missions::startEtapa(MissionCmd &cmd, EventBus<> &bus) {
  mudou = true;
  lerEtapa();
  t = 0; hold = 0; ponto = 0; alvoPedido = false;
  if (cur.tipo == FUGIR) cmd.setProcurado = cur.estrelas;
  if (cur.tipo == PERSEGUIR) alvoPedido = false; // o pedido sai no update, quando o destino estiver localizado
  if (cur.tipo == TAXI) corridas0 = -1;          // marca na primeira atualização
  if (cur.tipo == NADA) { concluirEtapa(cmd, bus); return; }
  if (cur.distancia > 0 && pontoNaRua) cur.temPonto = pontoNaRua(pontoUd, ultX, ultZ, cur.distancia, cur.ptX, cur.ptZ);
  bus.push({Ev::MissaoEtapa, float(si)});
}

void Missions::concluirEtapa(MissionCmd &cmd, EventBus<> &bus) {
  if (cur.tipo == PERSEGUIR) cmd.removerAlvo = true;
  ++si;
  lua_getglobal(L, "missoes"); lua_rawgeti(L, -1, mi + 1); lua_getfield(L, -1, "etapas");
  const int n = int(lua_rawlen(L, -1));
  lua_getfield(L, -2, "recompensa"); const float rec = lua_isnumber(L, -1) ? float(lua_tonumber(L, -1)) : 0; lua_pop(L, 4);
  if (si < n) { startEtapa(cmd, bus); return; }
  // missão concluída
  callLua("ao_concluir");
  mudou = true;
  cmd.dinheiro += rec; ganho += rec;
  bus.push({Ev::MissaoOk, float(mi), rec});
  marcar(mi, Estado::CONCLUIDA);
  ++mi; iniciada = false; pausa = 5;
  if (mi >= nMissoes) fim = true;
}

void Missions::falhar(const char *motivo, EventBus<> &bus) {
  mudou = true;
  falha = motivo; falhou = false;
  std::snprintf(objBuf, sizeof objBuf, "MISSAO FALHOU: %s", motivo);
  bus.push({Ev::MissaoFalhou, float(mi)});
  TraceLog(LOG_INFO, "ATJ: missao %d falhou: %s", mi + 1, motivo);
  marcar(mi, Estado::NAO_INICIADA); // recomeça do zero
  // recomeça a missão do zero (recarrega o roteiro: desfaz etapas inseridas por uma escolha)
  const int keep = mi; const float ganhoAntes = ganho; const int b = batidas, a = atropelamentos, p = prisoes; const float tt = tempoTotal;
  load(gPath);
  mi = keep; ganho = ganhoAntes; batidas = b; atropelamentos = a; prisoes = p; tempoTotal = tt;
  iniciada = false; pausa = 4;
}

void Missions::pularEtapa() { concluir = true; }

void Missions::onEvent(const Event &e, MissionCmd &cmd) {
  (void)cmd;
  if (!L || fim) return;
  const char *ev = e.type == Ev::Batida ? "batida" : e.type == Ev::Atropelou ? "atropelou" : e.type == Ev::Preso ? "preso" : nullptr;
  if (e.type == Ev::Batida) ++batidas;
  if (e.type == Ev::Atropelou) ++atropelamentos;
  if (e.type == Ev::Preso) { ++prisoes; if (iniciada && pausa <= 0) { this->falha = "Voce foi preso"; falhou = true; } }
  if (ev && iniciada) callLua("ao_evento", ev, e.a, e.b);
}

const char *Missions::titulo() const { return fim ? "FIM - Auto Theft Jundiai" : tit.c_str(); }

bool Missions::marcador(float &x, float &z) const {
  if (!iniciada || pausa > 0) return false;
  if ((cur.tipo == IR || cur.tipo == COMPRAR) && destino(x, z)) return true;
  if (cur.tipo == CORRIDA && ponto < int(cur.lugares.size())) return pos(cur.lugares[std::size_t(ponto)], x, z);
  if (cur.tipo == PERSEGUIR) return destino(x, z);
  return false;
}

void Missions::update(const MissionCtx &c, MissionCmd &cmd, float dt, EventBus<> &bus) {
  if (!L || fim) return;
  tempoTotal += dt;
  ligacaoT -= dt;
  ultX = c.px; ultZ = c.pz;
  // pedidos feitos de dentro do Lua (jogo.dinheiro / jogo.procurado)
  if (dinheiroPendente != 0) { cmd.dinheiro += dinheiroPendente; ganho += dinheiroPendente; dinheiroPendente = 0; }
  if (procuradoPendente >= 0) { cmd.setProcurado = procuradoPendente; procuradoPendente = -1; }
  if (pausa > 0) { pausa -= dt; if (pausa > 0) return; }
  if (!iniciada) { startMissao(cmd, bus); return; }
  if (falhou) { falhar(falha.c_str(), bus); cmd.removerAlvo = true; cmd.setProcurado = 0; return; }
  if (concluir) { concluir = false; concluirEtapa(cmd, bus); return; }
  t += dt;
  if (cur.distancia > 0 && !cur.temPonto && pontoNaRua) cur.temPonto = pontoNaRua(pontoUd, c.px, c.pz, cur.distancia, cur.ptX, cur.ptZ); // malha ainda chegando
  if (cur.prazo > 0 && t > cur.prazo) { falhar("Tempo esgotado", bus); cmd.removerAlvo = true; return; }
  const int resta = cur.prazo > 0 ? int(cur.prazo - t) : -1;
  char tempo[24] = "";
  if (resta >= 0) std::snprintf(tempo, sizeof tempo, " · %d:%02d", resta / 60, resta % 60);
  float x, z;
  switch (cur.tipo) {
  case ENTRAR: {
    const bool ok = c.dirigindo && (cur.carro.empty() || (cur.carro == "taxi" && c.tipoCarro == 3));
    std::snprintf(objBuf, sizeof objBuf, "%s", cur.texto.c_str());
    if (ok) concluirEtapa(cmd, bus);
    break;
  }
  case IR: {
    if (!destino(x, z)) { std::snprintf(objBuf, sizeof objBuf, "%s (localizando o lugar no mapa...)", cur.texto.c_str()); t -= dt; break; }
    const float d = std::hypot(x - c.px, z - c.pz);
    if (cur.aPe && c.dirigindo) { std::snprintf(objBuf, sizeof objBuf, "Saia do carro: esta parte e A PE · %.0f m%s", d, tempo); break; }
    if (cur.carga > 0) std::snprintf(objBuf, sizeof objBuf, "%s · %.0f m · carga %d%%%s", cur.texto.c_str(), d, int(100 - std::min(100.f, dano * 100.f / cur.carga)), tempo);
    else std::snprintf(objBuf, sizeof objBuf, "%s · %.0f m%s", cur.texto.c_str(), d, tempo);
    if (cur.carga > 0 && dano >= cur.carga) { falhar("A carga quebrou", bus); break; }
    if (d < cur.raio) { bus.push({Ev::Chegou}); concluirEtapa(cmd, bus); }
    break;
  }
  case ESPERAR:
    std::snprintf(objBuf, sizeof objBuf, "%s", cur.texto.c_str());
    if (t >= cur.segundos) concluirEtapa(cmd, bus);
    break;
  case CORRIDA: {
    if (ponto >= int(cur.lugares.size())) { concluirEtapa(cmd, bus); break; }
    const int lug = cur.lugares[std::size_t(ponto)];
    if (!pos(lug, x, z)) { std::snprintf(objBuf, sizeof objBuf, "Corrida: localizando os pontos..."); t -= dt; break; }
    const float d = std::hypot(x - c.px, z - c.pz);
    std::snprintf(objBuf, sizeof objBuf, "Corrida %d/%d: %s · %.0f m%s", ponto + 1, int(cur.lugares.size()), lug >= 0 ? guia.lugares[std::size_t(lug)].nomeAscii.c_str() : "?", d, tempo);
    if (d < cur.raio) { ++ponto; bus.push({Ev::Chegou, float(ponto)}); }
    break;
  }
  case PERSEGUIR: {
    if (!destino(x, z)) { std::snprintf(objBuf, sizeof objBuf, "Localizando o destino do fujao..."); t -= dt; break; }
    if (!alvoPedido) { // o fujão aparece na rua, 60 m à frente, e corre para o destino
      alvoPedido = true; cmd.spawnAlvo = true; cmd.alvoDeX = c.px; cmd.alvoDeZ = c.pz; cmd.alvoAteX = x; cmd.alvoAteZ = z;
      std::snprintf(objBuf, sizeof objBuf, "%s", cur.texto.c_str());
      break;
    }
    if (c.alvoIdx < 0) break;
    const float d = std::hypot(c.alvoX - c.px, c.alvoZ - c.pz);
    if (d < 7.f && c.dirigindo) hold += dt; else hold = std::max(0.f, hold - dt * 0.5f);
    cmd.freioAlvo = hold > 0.4f;
    std::snprintf(objBuf, sizeof objBuf, "%s · %.0f m · segurando %.1f/2,5 s%s", cur.texto.c_str(), d, hold, tempo);
    if (hold >= 2.5f) { bus.push({Ev::Chegou}); concluirEtapa(cmd, bus); }
    else if (c.alvoChegou) { falhar("O esportivo chegou no destino e sumiu", bus); cmd.removerAlvo = true; }
    else if (d > 420.f) { falhar("Voce perdeu o esportivo de vista", bus); cmd.removerAlvo = true; }
    break;
  }
  case FUGIR:
    std::snprintf(objBuf, sizeof objBuf, "%s · %d estrela(s)%s", cur.texto.c_str(), c.procurado, tempo);
    if (t > 1.f && c.procurado == 0) concluirEtapa(cmd, bus);
    break;
  case TAXI:
    if (corridas0 < 0) corridas0 = c.corridasTaxi;
    std::snprintf(objBuf, sizeof objBuf, "%s · %d/%d", cur.texto.c_str(), c.corridasTaxi - corridas0, cur.corridas);
    if (c.corridasTaxi - corridas0 >= cur.corridas) concluirEtapa(cmd, bus);
    break;
  case ESCOLHA:
    std::snprintf(objBuf, sizeof objBuf, "%s", cur.texto.c_str());
    if (c.tecla >= 1 && c.tecla <= int(cur.opcoes.size())) {
      lua_getglobal(L, "__escolher"); lua_pushinteger(L, mi + 1); lua_pushinteger(L, si + 1); lua_pushinteger(L, c.tecla);
      if (lua_pcall(L, 3, 0, 0) != LUA_OK) { TraceLog(LOG_ERROR, "ATJ: erro no Lua (__escolher): %s", lua_tostring(L, -1)); lua_pop(L, 1); }
      concluirEtapa(cmd, bus);
    }
    break;
  case COMPRAR: { // entrar na loja a pé, ir ao caixa e apertar E para pagar
    if (!destino(x, z)) { std::snprintf(objBuf, sizeof objBuf, "%s", cur.texto.c_str()); break; }
    const float d = std::hypot(x - c.px, z - c.pz);
    if (c.dirigindo) { std::snprintf(objBuf, sizeof objBuf, "Saia do carro e entre na loja · %.0f m", d); break; }
    if (d < cur.raio) {
      std::snprintf(objBuf, sizeof objBuf, "[E] Pagar as compras no caixa (R$ %.2f)", double(cur.custo));
      if (c.e) {
        cmd.usouE = true; cmd.dinheiro -= cur.custo; cmd.aviso = "Comprou pao frances, leite e cafe";
        bus.push({Ev::Chegou}); concluirEtapa(cmd, bus);
      }
    } else std::snprintf(objBuf, sizeof objBuf, "%s · %.0f m", cur.texto.c_str(), d);
    break;
  }
  case FIM: if (!fim) marcar(mi, Estado::CONCLUIDA); fim = true; break;
  case NADA: concluirEtapa(cmd, bus); break;
  }
}
