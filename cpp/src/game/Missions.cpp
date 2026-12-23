#include "game/Missions.hpp"
#include "raylib.h"
#include "game/Guia.hpp"
#include "game/PlacesIndex.hpp"
#include "render/Multidao.hpp"
#include <algorithm>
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

static Missions::Objeto objetoDe(const std::string &s);
int Missions::l_item(lua_State *L) { if (self) self->item = objetoDe(luaL_checkstring(L, 1)); return 0; }

bool Missions::load(const std::string &path) {
  self = this; gPath = path;
  if (L) lua_close(L);
  L = luaL_newstate();
  luaL_openlibs(L);
  lua_newtable(L);
  const luaL_Reg fns[] = {{"hud", l_hud}, {"ligacao", l_ligacao}, {"falhar", l_falhar}, {"dinheiro", l_dinheiro}, {"procurado", l_procurado}, {"dano", l_dano}, {"item", l_item}, {nullptr, nullptr}};
  luaL_setfuncs(L, fns, 0);
  lua_newtable(L); lua_setfield(L, -2, "var");
  lua_setglobal(L, "jogo");
  lua_newtable(L); lua_setglobal(L, "decisoes"); decid.clear(); parceiro = -1;
  if (luaL_dofile(L, path.c_str()) != LUA_OK) { TraceLog(LOG_ERROR, "ATJ: erro no Lua: %s", lua_tostring(L, -1)); lua_pop(L, 1); return false; }
  lua_getglobal(L, "missoes");
  nMissoes = lua_istable(L, -1) ? int(lua_rawlen(L, -1)) : 0;
  lua_pop(L, 1);
  // elenco (tabela `personagens`, em ordem de id para o índice ser estável), ids das missões e a ordem antiga dos salvos
  elenco.clear(); ids.clear(); antigos.clear();
  lua_getglobal(L, "personagens");
  if (lua_istable(L, -1)) for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
    if (lua_type(L, -2) != LUA_TSTRING || !lua_istable(L, -1)) continue;
    Personagem p; p.id = lua_tostring(L, -2);
    lua_getfield(L, -1, "nome"); p.nome = lua_isstring(L, -1) ? lua_tostring(L, -1) : p.id; lua_pop(L, 1);
    lua_getfield(L, -1, "modelo"); p.modelo = lua_isstring(L, -1) ? lua_tostring(L, -1) : ""; lua_pop(L, 1);
    elenco.push_back(std::move(p));
  }
  lua_pop(L, 1);
  std::sort(elenco.begin(), elenco.end(), [](const Personagem &a, const Personagem &b) { return a.id < b.id; });
  lua_getglobal(L, "missoes");
  for (int i = 1; i <= nMissoes; ++i) { lua_rawgeti(L, -1, i); lua_getfield(L, -1, "id"); ids.push_back(lua_isstring(L, -1) ? lua_tostring(L, -1) : ""); lua_pop(L, 2); }
  lua_pop(L, 1);
  lua_getglobal(L, "ordem_antiga");
  if (lua_istable(L, -1)) for (int i = 1; i <= int(lua_rawlen(L, -1)); ++i) { lua_rawgeti(L, -1, i); antigos.push_back(lua_isstring(L, -1) ? lua_tostring(L, -1) : ""); lua_pop(L, 1); }
  lua_pop(L, 1);
  if (int(estados.size()) != nMissoes) estados.assign(std::size_t(nMissoes), Estado::NAO_INICIADA);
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
  if (m >= nMissoes) { fim = true; mi = nMissoes; } // sem o mi, o salvo seguinte voltava para a missão 1
}

void Missions::lerDecisoes() {
  decid.clear(); parceiro = -1;
  lua_getglobal(L, "decisoes");
  for (const std::string &m : ids) { // na ordem da história: o texto salvo não muda à toa
    lua_getfield(L, -1, m.c_str());
    if (lua_isinteger(L, -1)) decid += (decid.empty() ? "" : ",") + m + ":" + std::to_string(lua_tointeger(L, -1));
    lua_pop(L, 1);
  }
  lua_pop(L, 1);
  lua_getglobal(L, "parceiro"); // quem fica com o André depois da história: função do roteiro, devolve o id ou nil
  if (lua_isfunction(L, -1) && lua_pcall(L, 0, 1, 0) == LUA_OK && lua_isstring(L, -1)) parceiro = personagem(lua_tostring(L, -1));
  lua_pop(L, 1);
}

void Missions::definirDecisoes(const std::string &s) {
  if (!L) return;
  lua_getglobal(L, "decisoes");
  for (std::size_t i = 0; i < s.size();) {
    const std::size_t f = std::min(s.find(',', i), s.size()), p = s.find(':', i);
    if (p != std::string::npos && p < f) if (const int k = std::atoi(s.c_str() + p + 1); k > 0 && indice(s.substr(i, p - i).c_str()) >= 0) { lua_pushinteger(L, k); lua_setfield(L, -2, s.substr(i, p - i).c_str()); }
    i = f + 1;
  }
  lua_pop(L, 1);
  lerDecisoes();
}

void Missions::diario(int m, std::string &tituloM, std::string &resumo) {
  tituloM.clear(); resumo.clear();
  if (!L || m < 0 || m >= nMissoes) return;
  lua_getglobal(L, "missoes"); lua_rawgeti(L, -1, m + 1);
  lua_getfield(L, -1, "titulo"); if (lua_isstring(L, -1)) tituloM = lua_tostring(L, -1); lua_pop(L, 1);
  lua_getfield(L, -1, "diario");
  if (lua_isfunction(L, -1) && lua_pcall(L, 0, 1, 0) != LUA_OK) TraceLog(LOG_ERROR, "ATJ: erro no Lua (diario): %s", lua_tostring(L, -1));
  else if (lua_isstring(L, -1)) resumo = lua_tostring(L, -1);
  lua_pop(L, 3);
}

bool Missions::vale(int etapa) {
  lua_getglobal(L, "missoes"); lua_rawgeti(L, -1, mi + 1); lua_getfield(L, -1, "etapas"); lua_rawgeti(L, -1, etapa + 1); lua_getfield(L, -1, "se");
  bool v = true;
  if (lua_isfunction(L, -1)) { if (lua_pcall(L, 0, 1, 0) != LUA_OK) TraceLog(LOG_ERROR, "ATJ: erro no Lua (se): %s", lua_tostring(L, -1)); else v = lua_toboolean(L, -1); }
  lua_pop(L, 5);
  return v;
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

static Missions::Objeto objetoDe(const std::string &s) {
  return s == "maleta" ? Missions::MALETA : s == "sacola" ? Missions::SACOLA : s == "caixa_uva" ? Missions::CAIXA_UVA : s == "envelope" ? Missions::ENVELOPE : Missions::NENHUM;
}
static const char *plural(Missions::Objeto o) {
  constexpr const char *N[Missions::N_OBJETOS] = {"itens", "maletas", "sacolas", "caixas de uva", "envelopes"}; return N[o];
}

// lista de falas {{"quem", "texto", "gesto"}, ...} da etapa no topo da pilha (quem = id do personagem ou "andre")
void Missions::lerFalas(const char *campo, std::vector<Fala> &v) {
  lua_getfield(L, -1, campo);
  if (lua_istable(L, -1)) for (int i = 1; i <= int(lua_rawlen(L, -1)); ++i) {
    lua_rawgeti(L, -1, i);
    if (lua_istable(L, -1)) {
      auto s = [&](int k) { lua_rawgeti(L, -1, k); std::string r = lua_isstring(L, -1) ? lua_tostring(L, -1) : ""; lua_pop(L, 1); return r; };
      Fala f; const std::string quem = s(1);
      f.quem = personagem(quem); f.texto = s(2); f.clipe = int(Multidao::clipePorNome(s(3).c_str()));
      if (f.quem < 0 && quem != "andre") TraceLog(LOG_WARNING, "ATJ: missao %d: personagem desconhecido '%s'", mi + 1, quem.c_str());
      v.push_back(std::move(f));
    }
    lua_pop(L, 1);
  }
  lua_pop(L, 1);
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
           : tipo == "fugir" ? FUGIR : tipo == "taxi" ? TAXI : tipo == "escolha" ? ESCOLHA : tipo == "fim" ? FIM : tipo == "comprar" ? COMPRAR : tipo == "falar" ? FALAR : tipo == "coletar" ? COLETAR : tipo == "seguir" ? SEGUIR : NADA;
  cur.texto = str("texto"); cur.carro = str("carro");
  cur.prazo = num("prazo", 0); cur.raio = num("raio", 18); cur.segundos = num("segundos", 3); cur.carga = num("carga", 0);
  cur.estrelas = int(num("estrelas", 0)); cur.corridas = int(num("corridas", 1));
  cur.distancia = num("distancia", 0); cur.custo = num("custo", 0);
  lua_getfield(L, -1, "a_pe"); cur.aPe = lua_toboolean(L, -1); lua_pop(L, 1);
  if (cur.tipo == COMPRAR && cur.raio == 18) cur.raio = 3.5f;
  auto flag = [&](const char *k) { lua_getfield(L, -1, k); const bool v = lua_toboolean(L, -1); lua_pop(L, 1); return v; };
  cur.embarca = flag("embarca"); cur.desce = flag("desce"); cur.tira = flag("tira"); cur.aqui = flag("aqui");
  cur.objeto = objetoDe(str("objeto")); cur.da = objetoDe(str("da"));
  cur.n = std::clamp(int(num("n", 3)), 1, MAX_ITENS); cur.min = num("min", 14); cur.max = num("max", 110);
  lerFalas("conversa", cur.conversa);
  if (cur.tipo == FALAR) { // quem está na cena: o anfitrião (`com`) e quem mais tem fala
    lerFalas("falas", cur.falas);
    cur.com = personagem(str("com"));
    if (cur.com >= 0) cur.presentes.push_back(cur.com);
    for (const Fala &f : cur.falas) if (f.quem >= 0 && std::find(cur.presentes.begin(), cur.presentes.end(), f.quem) == cur.presentes.end()) cur.presentes.push_back(f.quem);
  }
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
  iniciada = true; si = 0; dano = 0; passageiro = -1; item = NENHUM; legendas.parar();
  marcar(mi, Estado::EM_ANDAMENTO);
  lua_getglobal(L, "missoes"); lua_rawgeti(L, -1, mi + 1);
  lua_getfield(L, -1, "titulo"); tit = lua_isstring(L, -1) ? lua_tostring(L, -1) : "Missao"; lua_pop(L, 1);
  lua_getfield(L, -1, "ligacao");
  if (lua_isfunction(L, -1) && lua_pcall(L, 0, 1, 0) != LUA_OK) TraceLog(LOG_ERROR, "ATJ: erro no Lua (ligacao): %s", lua_tostring(L, -1)); // muda conforme as decisões
  if (lua_istable(L, -1)) { lua_getfield(L, -1, "de"); ligDe = lua_tostring(L, -1); lua_pop(L, 1); lua_getfield(L, -1, "texto"); ligTx = lua_tostring(L, -1); lua_pop(L, 1); ligacaoT = 8; }
  lua_pop(L, 3);
  callLua("ao_iniciar");
  retorno = {}; voltar = false;
  while (!vale(si)) ++si;
  bus.push({Ev::MissaoInicio, float(mi)});
  startEtapa(cmd, bus);
}

void Missions::startEtapa(MissionCmd &cmd, EventBus<> &bus) {
  mudou = true;
  lerEtapa();
  t = 0; hold = 0; ponto = 0; alvoPedido = false;
  // ponto de retorno: o começo desta etapa; se ela é de carro e veio logo depois de "pegue um carro", volta para lá
  const bool deCarro = cur.tipo == PERSEGUIR || cur.tipo == SEGUIR || cur.tipo == FUGIR || cur.tipo == CORRIDA || cur.tipo == IR;
  if (cur.tipo != ESPERAR && cur.tipo != NADA && !(deCarro && retorno.entrar)) retorno = {si, passageiro, item, cur.tipo == ENTRAR};
  if (cur.tipo == FUGIR) cmd.setProcurado = cur.estrelas;
  if (cur.tipo == PERSEGUIR) alvoPedido = false; // o pedido sai no update, quando o destino estiver localizado
  if (cur.tipo == TAXI) corridas0 = -1;          // marca na primeira atualização
  if (cur.tipo == NADA) { concluirEtapa(cmd, bus); return; }
  conversa.parar(); falou = false; nPegos = 0; pego.fill(false);
  if (!cur.conversa.empty()) { textoLegenda = cur.conversa; legendas.iniciar(textoLegenda, true); }
  if (cur.distancia > 0 && naRua() && pontoNaRua) cur.temPonto = pontoNaRua(pontoUd, ultX, ultZ, cur.distancia, cur.ptX, cur.ptZ);
  bus.push({Ev::MissaoEtapa, float(si)});
}

void Missions::concluirEtapa(MissionCmd &cmd, EventBus<> &bus) {
  if (cur.tipo == PERSEGUIR || cur.tipo == SEGUIR) cmd.removerAlvo = true;
  if (cur.tira) item = NENHUM;
  if (cur.da != NENHUM) item = cur.da;
  if (cur.embarca) passageiro = cur.com;
  if (cur.desce) passageiro = -1;
  retorno.entrar = retorno.entrar && cur.tipo == ENTRAR;
  ++si;
  lua_getglobal(L, "missoes"); lua_rawgeti(L, -1, mi + 1); lua_getfield(L, -1, "etapas");
  const int n = int(lua_rawlen(L, -1));
  lua_getfield(L, -2, "recompensa"); const float rec = lua_isnumber(L, -1) ? float(lua_tonumber(L, -1)) : 0; lua_pop(L, 4);
  while (si < n && !vale(si)) ++si;
  if (si < n) { startEtapa(cmd, bus); return; }
  // missão concluída
  callLua("ao_concluir");
  mudou = true;
  cmd.dinheiro += rec; ganho += rec;
  bus.push({Ev::MissaoOk, float(mi), rec});
  marcar(mi, Estado::CONCLUIDA);
  passageiro = -1; item = NENHUM;
  ++mi; iniciada = false; pausa = 5;
  if (mi >= nMissoes) { fim = true; std::snprintf(objBuf, sizeof objBuf, "Modo livre"); }
}

void Missions::falhar(const char *motivo, EventBus<> &bus) {
  mudou = true;
  falha = motivo; falhou = false;
  std::snprintf(objBuf, sizeof objBuf, "FALHOU: %s · voltando ao último ponto", motivo);
  bus.push({Ev::MissaoFalhou, float(mi)});
  TraceLog(LOG_INFO, "ATJ: missao %d falhou: %s", mi + 1, motivo);
  conversa.parar(); legendas.parar(); passageiro = retorno.passageiro; item = retorno.item;
  pausa = 4; voltar = true;
}

void Missions::pularEtapa() { concluir = true; }

void Missions::onEvent(const Event &e, MissionCmd &cmd) {
  (void)cmd;
  if (!L || fim) return;
  const char *ev = e.type == Ev::Batida ? "batida" : e.type == Ev::Atropelou ? "atropelou" : e.type == Ev::Preso ? "preso" : nullptr;
  if (e.type == Ev::Batida) ++batidas;
  if (e.type == Ev::Atropelou) ++atropelamentos;
  if (e.type == Ev::Preso) { ++prisoes; if (iniciada && pausa <= 0) { this->falha = "Você foi preso"; falhou = true; } }
  if (ev && iniciada) callLua("ao_evento", ev, e.a, e.b);
}

const char *Missions::titulo() const { return fim ? "FIM - Auto Theft Jundiai" : tit.c_str(); }

bool Missions::marcador(float &x, float &z) const {
  if (!iniciada || pausa > 0) return false;
  if ((cur.tipo == IR || cur.tipo == COMPRAR) && destino(x, z)) return true;
  if (cur.tipo == CORRIDA && ponto < int(cur.lugares.size())) return pos(cur.lugares[std::size_t(ponto)], x, z);
  if (cur.tipo == PERSEGUIR) return destino(x, z);
  if (cur.tipo == FALAR) return !conversa.ativo() && destino(x, z);
  if (cur.tipo == COLETAR && cur.fixo) { // o objeto que falta mais perto
    float bd = 1e9f; int b = -1;
    for (int k = 0; k < cur.n; ++k) { const float d = std::hypot(itX[std::size_t(k)] - ultX, itZ[std::size_t(k)] - ultZ); if (!pego[std::size_t(k)] && d < bd) { bd = d; b = k; } }
    if (b >= 0) { x = itX[std::size_t(b)]; z = itZ[std::size_t(b)]; return true; }
  }
  return false;
}

/** Passa o encontro do ponto do mapa para a calçada mais perto, quando a malha viária de lá já chegou. */
void Missions::localizarEncontro(const MissionCtx &c) {
  float x, z, ox, oz, r;
  if (cur.fixo) return;
  if (cur.aqui) { cur.ptX = encX; cur.ptZ = encZ; cur.rumo = encRumo; cur.temPonto = cur.fixo = true; return; }
  if (cur.distancia > 0 && cur.distancia <= PERTO_M && pontoNaCalcada) { // perto: direto numa calçada em volta do jogador
    for (int k = 0; k < 8; ++k) {
      const float a = 0.7f + 0.785f * float(k);
      if (!pontoNaCalcada(pontoUd, c.px + std::cos(a) * cur.distancia, c.pz + std::sin(a) * cur.distancia, 60.f, ox, oz, r)) continue;
      const float d = std::hypot(ox - c.px, oz - c.pz);
      if (d < cur.distancia * 0.4f || d > cur.distancia * 1.7f) continue;
      cur.ptX = ox; cur.ptZ = oz; cur.rumo = r; cur.temPonto = cur.fixo = true; return;
    }
    return;
  }
  if (!destino(x, z)) return;
  if (!cur.lugares.empty() && cur.lugares[0] <= -100) { // ponto de jogo (casa, dom): já é calçada
    cur.ptX = x; cur.ptZ = z; cur.rumo = std::atan2(c.px - x, c.pz - z); cur.temPonto = cur.fixo = true; return;
  }
  if (std::hypot(x - c.px, z - c.pz) >= 320.f || !pontoNaCalcada) return;
  for (int k = 0; k < 9; ++k) { // o próprio ponto; se ali só há pista ou canteiro, em volta dele
    const float a = 0.785f * float(k), raio = k ? 40.f : 0.f;
    if (!pontoNaCalcada(pontoUd, x + std::cos(a) * raio, z + std::sin(a) * raio, 160.f, ox, oz, r)) continue;
    cur.ptX = ox; cur.ptZ = oz; cur.rumo = r; cur.temPonto = cur.fixo = true; return;
  }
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
  if (voltar) { voltar = false; dano = 0; si = retorno.si; startEtapa(cmd, bus); return; }
  if (falhou) { falhar(falha.c_str(), bus); cmd.removerAlvo = true; cmd.setProcurado = 0; return; }
  if (concluir) { concluir = false; concluirEtapa(cmd, bus); return; }
  t += dt;
  legendas.update(dt, false);
  if (cur.tipo == FALAR) localizarEncontro(c);
  if (cur.distancia > 0 && naRua() && !cur.temPonto && pontoNaRua) cur.temPonto = pontoNaRua(pontoUd, c.px, c.pz, cur.distancia, cur.ptX, cur.ptZ); // malha ainda chegando
  if (conversa.ativo()) t -= dt; // o relógio para durante a cena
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
    if (cur.aPe && c.dirigindo) { std::snprintf(objBuf, sizeof objBuf, "Saia do carro: esta parte é A PÉ · %.0f m%s", d, tempo); break; }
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
    if (!destino(x, z)) { std::snprintf(objBuf, sizeof objBuf, "Localizando o destino do fujão..."); t -= dt; break; }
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
    else if (d > 420.f) { falhar("Você perdeu o esportivo de vista", bus); cmd.removerAlvo = true; }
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
      lerDecisoes();
      concluirEtapa(cmd, bus);
    }
    break;
  case COMPRAR: { // entrar na loja a pé, ir ao caixa e apertar E para pagar
    if (!destino(x, z)) { std::snprintf(objBuf, sizeof objBuf, "%s", cur.texto.c_str()); break; }
    const float d = std::hypot(x - c.px, z - c.pz);
    if (c.dirigindo) { std::snprintf(objBuf, sizeof objBuf, "Saia do carro e entre na loja · %.0f m", d); break; }
    if (d < cur.raio && c.dinheiro < cur.custo) std::snprintf(objBuf, sizeof objBuf, "Faltam R$ %.2f: faça uma corrida de táxi e volte", double(cur.custo - c.dinheiro));
    else if (d < cur.raio) {
      std::snprintf(objBuf, sizeof objBuf, "[E] Pagar as compras no caixa (R$ %.2f)", double(cur.custo));
      if (c.e) {
        cmd.usouE = true; cmd.dinheiro -= cur.custo; cmd.aviso = "Comprou pão francês, leite e café";
        bus.push({Ev::Chegou}); concluirEtapa(cmd, bus);
      }
    } else std::snprintf(objBuf, sizeof objBuf, "%s · %.0f m", cur.texto.c_str(), d);
    break;
  }
  case FALAR: {
    if (falou) { // cena: o jogador fica parado e passa as falas com E
      conversa.update(dt, c.e); cmd.usouE = c.e; cmd.travar = conversa.ativo();
      if (!conversa.ativo()) { bus.push({Ev::Chegou}); concluirEtapa(cmd, bus); }
      break;
    }
    if (!destino(x, z)) { std::snprintf(objBuf, sizeof objBuf, "%s (localizando no mapa...)", cur.texto.c_str()); t -= dt; break; }
    const float d = std::hypot(x - c.px, z - c.pz);
    if (d < 40.f && c.procurado > 0) { std::snprintf(objBuf, sizeof objBuf, "Despiste a polícia antes de falar com %s%s", nomeDe(cur.com), tempo); break; }
    if (c.dirigindo && cur.fixo && d < 1.4f && c.vel > 5.f) { std::snprintf(objBuf, sizeof objBuf, "Você atropelou %s", nomeDe(cur.com)); falha = objBuf; falhou = true; break; }
    if (c.dirigindo && d < 14.f) { std::snprintf(objBuf, sizeof objBuf, "Pare e saia do carro para falar com %s", nomeDe(cur.com)); break; }
    std::snprintf(objBuf, sizeof objBuf, "%s · %.0f m%s", cur.texto.c_str(), d, tempo);
    if (cur.fixo && !c.dirigindo && d < 2.4f) { falou = true; encX = x; encZ = z; encRumo = cur.rumo; conversa.iniciar(cur.falas, false); cmd.travar = true; }
    break;
  }
  case COLETAR: {
    if (!cur.fixo) { // espalha os objetos pelas calçadas em volta, um em cada direção
      bool ok = pontoNaRua && pontoNaCalcada;
      for (int k = 0; ok && k < cur.n; ++k) {
        const float a = 6.2831853f * float(k) / float(cur.n) + float(mi), dist = cur.distancia > 0 ? cur.distancia : 60.f; float r;
        ok = pontoNaCalcada(pontoUd, c.px + std::cos(a) * dist, c.pz + std::sin(a) * dist, 90.f, itX[std::size_t(k)], itZ[std::size_t(k)], r);
        for (int j = 0; ok && j < k; ++j) // caiu na mesma calçada de outro: afasta ao longo dela
          if (std::hypot(itX[std::size_t(j)] - itX[std::size_t(k)], itZ[std::size_t(j)] - itZ[std::size_t(k)]) < 4.f) { itX[std::size_t(k)] += std::cos(r) * 6.f * float(k); itZ[std::size_t(k)] -= std::sin(r) * 6.f * float(k); break; }
      }
      cur.fixo = ok;
      if (!ok) { std::snprintf(objBuf, sizeof objBuf, "%s", cur.texto.c_str()); t -= dt; break; }
    }
    float perto = 1e9f;
    for (int k = 0; k < cur.n; ++k) {
      if (pego[std::size_t(k)]) continue;
      const float d = std::hypot(itX[std::size_t(k)] - c.px, itZ[std::size_t(k)] - c.pz);
      if (d < (c.dirigindo ? 3.6f : 1.7f) && c.vel < 9.f) { pego[std::size_t(k)] = true; ++nPegos; bus.push({Ev::Coletou, float(nPegos), float(cur.n)}); }
      else perto = std::min(perto, d);
    }
    if (nPegos >= cur.n) { bus.push({Ev::Chegou}); concluirEtapa(cmd, bus); break; }
    std::snprintf(objBuf, sizeof objBuf, "%s · %d/%d %s · %.0f m%s", cur.texto.c_str(), nPegos, cur.n, plural(cur.objeto), perto, tempo);
    break;
  }
  case SEGUIR: { // ir atrás sem ser visto: nem perto demais nem longe demais
    if (!destino(x, z)) { std::snprintf(objBuf, sizeof objBuf, "Localizando o carro..."); t -= dt; break; }
    if (!alvoPedido) { alvoPedido = true; hold = 0; cmd.spawnAlvo = true; cmd.alvoDeX = c.px; cmd.alvoDeZ = c.pz; cmd.alvoAteX = x; cmd.alvoAteZ = z; std::snprintf(objBuf, sizeof objBuf, "%s", cur.texto.c_str()); break; }
    if (c.alvoIdx < 0) break;
    const float d = std::hypot(c.alvoX - c.px, c.alvoZ - c.pz);
    const bool colado = d < cur.min && t > 4.f, sumindo = d > cur.max;
    hold = colado || sumindo ? hold + dt : std::max(0.f, hold - dt * 0.7f);
    std::snprintf(objBuf, sizeof objBuf, "%s · %.0f m%s", colado ? "Perto demais! Ele vai desconfiar" : sumindo ? "Ele está sumindo! Acelere" : cur.texto.c_str(), d, tempo);
    if (c.alvoChegou) { bus.push({Ev::Chegou}); concluirEtapa(cmd, bus); }
    else if (hold > 5.f) { falhar(colado ? "Ele percebeu que estava sendo seguido" : "Você perdeu o carro de vista", bus); cmd.removerAlvo = true; }
    break;
  }
  case FIM: if (!fim) marcar(mi, Estado::CONCLUIDA); fim = true; break;
  case NADA: concluirEtapa(cmd, bus); break;
  }
}
