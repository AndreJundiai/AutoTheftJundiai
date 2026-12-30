#include "game/Programador.hpp"
#include "game/Guia.hpp"
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
constexpr Color EU{120, 200, 255, 255}, CLAUDIO{236, 170, 110, 255}, OK{120, 214, 140, 255}, RUIM{240, 120, 110, 255}, FRACO{150, 158, 172, 255}, CLIENTE{244, 222, 130, 255};
constexpr const char *CRIAR_ID[Programador::N_CRIACOES] = {"rampa", "bloco", "torre", "bola", "letreiro", "robo", "palco", "disco", "fogos", "estatua", "fonte", "chuva", "sol", "limpar"};
Color hex(const std::string &s) { const unsigned v = unsigned(std::strtoul(s.c_str(), nullptr, 16)); return {(unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v, 255}; }
/** " texto sem acento " com pontuação virando espaço: a chave é procurada no começo das palavras. */
void limpo(const char *t, char *out, std::size_t cap) {
  out[0] = ' '; std::size_t n = 1 + Guia::semAcento(t, std::strlen(t), out + 1, cap - 2);
  for (std::size_t k = 1; k < n; ++k) if (!((out[k] >= 'a' && out[k] <= 'z') || (out[k] >= '0' && out[k] <= '9'))) out[k] = ' ';
  out[n] = ' '; out[n + 1] = 0;
}
bool tem1(const char *frase, const std::vector<std::string> &chaves) {
  for (const std::string &c : chaves) for (const char *p = std::strstr(frase, c.c_str()); p; p = std::strstr(p + 1, c.c_str())) if (p[-1] == ' ') return true;
  return false;
}
}

bool Programador::carregar(const std::string &arquivo) {
  std::ifstream f(arquivo); if (!f) return false;
  const auto j = nlohmann::json::parse(f, nullptr, false); if (j.is_discarded()) { TraceLog(LOG_WARNING, "RJ: claudio.json com erro de escrita"); return false; }
  Programador n;
  try {
    n.bonusTeste = j.at("bonusTeste"); n.semTeste = j.at("semTeste"); n.desconto = j.at("descontoPorTentativa"); n.horas = j.at("horasPorServico"); n.pensa = j.at("segundosPensando");
    for (const auto &q : j.at("niveis")) n.niveis.push_back({q.at("nome"), q.at("pontos"), q.at("ganho")});
    for (const auto &q : j.at("palavras")) n.palavras.push_back({q.at("id"), q.at("texto"), q.at("grupo"), q.at("chaves").get<std::vector<std::string>>()});
    for (const char *id : CRIAR_ID) for (const auto &q : j.at("criacoes")) if (q.at("id") == id) n.criacoes.push_back({q.at("id"), q.at("texto"), "", q.at("chaves").get<std::vector<std::string>>()});
    for (const auto &q : j.at("conversas")) n.conversas.push_back({q.at("chaves").get<std::vector<std::string>>(), q.at("resposta")});
    const auto valores = [&](const char *k, std::vector<Valor> &v) { for (const auto &q : j.at(k)) { Valor x; x.texto = q.at("texto"); if (q.at("valor").is_string()) x.c = hex(q.at("valor")); else x.v = q.at("valor"); x.chaves = q.at("chaves").get<std::vector<std::string>>(); v.push_back(std::move(x)); } };
    valores("cores", n.cores); valores("tamanhos", n.tamanhos); valores("quantidades", n.quantidades);
    for (const auto &q : j.at("encomendas")) {
      Encomenda e; e.cliente = q.at("cliente"); e.pedido = q.at("pedido"); e.paga = q.at("paga");
      for (const auto &id : q.at("precisa")) { std::size_t k = 0; while (k < n.palavras.size() && n.palavras[k].id != id.get<std::string>()) ++k; if (k == n.palavras.size()) { TraceLog(LOG_WARNING, "RJ: claudio.json: palavra desconhecida em %s", e.cliente.c_str()); return false; } e.precisa |= 1ull << k; }
      n.encomendas.push_back(std::move(e));
    }
  } catch (const nlohmann::json::exception &e) { TraceLog(LOG_WARNING, "RJ: claudio.json: %s", e.what()); return false; }
  if (n.niveis.empty() || n.encomendas.empty() || n.palavras.size() > 63 || n.criacoes.size() != N_CRIACOES) return false;
  *this = std::move(n); return true;
}

void Programador::por(Color c, const char *txt) { // quebra em pedaços de até 120 bytes, sem cortar palavra nem letra acentuada
  while (*txt) {
    std::size_t n = std::strlen(txt); if (n > 120) { n = 120; while (n > 60 && txt[n] != ' ') --n; }
    if (nLinhas == MAX_LINHAS) { std::move(linhas.begin() + 1, linhas.end(), linhas.begin()); --nLinhas; }
    Linha &l = linhas[std::size_t(nLinhas++)]; std::snprintf(l.t, sizeof l.t, "%.*s", int(n), txt); l.c = c; txt += n; while (*txt == ' ') ++txt;
  }
}

int Programador::nivel() const { int k = 0; for (std::size_t i = 0; i < niveis.size(); ++i) if (pontos >= niveis[i].pontos) k = int(i); return k; }
float Programador::valorCheio() const { const Encomenda *e = atual(); return e ? std::round(e->paga * niveis[std::size_t(nivel())].ganho) : 0.f; }

void Programador::abrir() { if (niveis.empty()) return; tela = INICIO; nLinhas = 0; prompt[0] = 0; guardado = NADA; }

void Programador::encomenda() {
  const Encomenda *e = atual(); if (!e) return;
  tela = ENCOMENDA; emEncomenda = true; tentativa = 0; tem = 0; nTem = 0; testou = false; nLinhas = 0; prompt[0] = 0; nPrecisa = __builtin_popcountll(e->precisa);
  diz(CLIENTE, "%s: \"%s\"", e->cliente.c_str(), e->pedido.c_str()); diz(FRACO, "Paga até R$ %.0f. Conte ao Cláudio o que fazer.", double(std::round(valorCheio() * (1.f + bonusTeste))));
}

void Programador::criarLivre() { tela = CRIAR; emEncomenda = false; tentativa = 0; nLinhas = 0; prompt[0] = 0; diz(CLAUDIO, "Oi, André! Sou o Cláudio. Diga o que imaginar, com cor, tamanho e quantos, e eu simulo."); diz(FRACO, "Exemplo: três blocos azuis gigantes"); }

void Programador::escrever(const char *t) { const std::size_t n = std::strlen(prompt), m = std::strlen(t); if (n + m + 1 < sizeof prompt) std::memcpy(prompt + n, t, m + 1); }
void Programador::palavra(const char *t) { if (prompt[0]) { const std::size_t n = std::strlen(prompt); if (prompt[n - 1] != ' ') escrever(" "); } escrever(t); }
void Programador::apagar(bool tudo) { // um caractere (UTF-8) ou tudo
  if (tudo) { prompt[0] = 0; return; }
  std::size_t n = std::strlen(prompt); while (n > 0) { --n; const bool cont = (static_cast<unsigned char>(prompt[n]) & 0xC0) == 0x80; prompt[n] = 0; if (!cont) break; }
}

unsigned long long Programador::achar(const char *t) const { char q[MAX_PROMPT + 8]; limpo(t, q, sizeof q); unsigned long long r = 0; for (std::size_t k = 0; k < palavras.size(); ++k) if (tem1(q, palavras[k].chaves)) r |= 1ull << k; return r; }

bool Programador::entender(const char *t, Pedido &p) const {
  char q[MAX_PROMPT + 8]; limpo(t, q, sizeof q); p = Pedido{}; int tipo = -1; const char *onde = nullptr;
  if (tem1(q, criacoes[LIMPAR].chaves)) tipo = LIMPAR;
  else for (int k = 0; k < LIMPAR; ++k) for (const std::string &c : criacoes[std::size_t(k)].chaves) if (const char *a = std::strstr(q, c.c_str()); a && a[-1] == ' ' && (!onde || a < onde)) { onde = a; tipo = k; } // o que foi dito primeiro
  if (tipo < 0) return false;
  p.tipo = tipo;
  for (const Valor &v : cores) if (tem1(q, v.chaves)) { p.cor = v.c; p.temCor = true; break; }
  for (const Valor &v : tamanhos) if (tem1(q, v.chaves)) p.tam = v.v;
  for (const Valor &v : quantidades) if (tem1(q, v.chaves)) { p.quantos = int(v.v); break; }
  if (const char *e = std::strstr(t, "escrito "); e && tipo == LETREIRO) { std::size_t n = 0; for (e += 8; *e && n < 14; ++e) if (*e != '"' && *e != ' ') p.texto[n++] = *e; else if (*e == ' ' && n) { if (e[1] == 'n' || e[1] == 'd') break; p.texto[n++] = ' '; } while (n && (p.texto[n - 1] & 0x80 ? (p.texto[n - 1] & 0x40) != 0 : p.texto[n - 1] == ' ')) --n; p.texto[n] = 0; if (!n) std::snprintf(p.texto, sizeof p.texto, "RESENHA"); }
  return true;
}

void Programador::enviar() {
  if ((tela != ENCOMENDA && tela != CRIAR) || !prompt[0]) return;
  diz(EU, "> %s", prompt); falou = false; tela = PENSANDO; passo = 0; t = 0; ++tentativa;
  if (emEncomenda) { tem |= achar(prompt); nTem = __builtin_popcountll(tem & atual()->precisa); std::size_t k = 0; while (k < palavras.size() && palavras[k].id != "testes") ++k; testou = k < palavras.size() && (tem >> k & 1); }
}

void Programador::corrigir() { if (!podeCorrigir()) return; prompt[0] = 0; tela = emEncomenda ? ENCOMENDA : CRIAR; }

void Programador::responderEncomenda() {
  const Encomenda &e = *atual(); const unsigned long long falta = e.precisa & ~tem;
  if (falta) {
    diz(CLAUDIO, "Cláudio: Fiz com o que você contou, mas ficou faltando coisa que o cliente pediu.");
    int k = 0; while (!(falta >> k & 1)) ++k; const std::string &g = palavras[std::size_t(k)].grupo; // dá a pista, não a resposta
    diz(FRACO, g == "oque" ? "Pista: que tipo de coisa ele quer: site, aplicativo, jogo…?" : g == "estilo" ? "Pista: releia o jeito que ele quer: cor, facilidade, onde vai usar." : "Pista: releia o pedido, tem uma função que você não citou.");
    if (nTem * 2 < nPrecisa) diz(RUIM, "O cliente não aceita assim: está muito longe do pedido.");
  } else if (!testou) diz(CLAUDIO, "Cláudio: Pronto, está tudo aí! Mas não testei, porque você não pediu. Entrego assim mesmo?");
  else diz(OK, "Cláudio: Pronto! Está do jeito que o cliente pediu e passou nos testes. Só não testei num aparelho de verdade.");
}

void Programador::entregar() {
  if (!podeEntregar()) return;
  const bool tudo = nTem == nPrecisa; float k = float(nTem) / float(std::max(1, nPrecisa)); if (!tudo) k *= 0.8f;
  k *= testou ? 1.f + bonusTeste : semTeste; k *= 1.f - desconto * float(std::max(0, tentativa - 1));
  ganho = std::max(5.f, std::round(valorCheio() * k)); const int antes = nivel(); pontos += tudo && testou ? 4 : tudo ? 2 : 1; ++projetos; ++vez; guardado = ENTREGOU;
  nLinhas = 0; tela = INICIO;
  if (tudo && testou) diz(CLIENTE, "Cliente: \"Ficou ótimo, funcionou de primeira!\" +R$ %.0f", double(ganho)); else if (tudo) diz(CLIENTE, "Cliente: \"Gostei, mas deu erro no primeiro dia e tive que esperar arrumar.\" +R$ %.0f", double(ganho)); else diz(CLIENTE, "Cliente: \"Serve, mas não era bem isso que eu pedi.\" +R$ %.0f", double(ganho));
  if (nivel() > antes) diz(OK, "Você subiu para programador %s: agora os serviços pagam mais!", niveis[std::size_t(nivel())].nome.c_str());
}

void Programador::responder(const char *txt, bool certo) { diz(certo ? OK : RUIM, "Cláudio: %s", txt); }

bool Programador::pediu(const char *id) const { for (std::size_t k = 0; k < palavras.size(); ++k) if (palavras[k].id == id) return tem >> k & 1; return false; }

/** Conversa fora do trabalho: a primeira que combina com o que foi escrito. */
const char *Programador::conversa(const char *txt) const { char q[MAX_PROMPT + 8]; limpo(txt, q, sizeof q); for (const Conversa &c : conversas) if (tem1(q, c.chaves)) return c.resposta.c_str(); return nullptr; }

/** O trabalho à vista, passo a passo. */
void Programador::etapa(int k) {
  int partes = 0; const bool simples = !emEncomenda && (criar.tipo == LIMPAR || criar.tipo == CHUVA || criar.tipo == SOL), errei = std::strlen(prompt) % 3 != 0; // nem todo trabalho sai com erro
  if (simples && k > 0) { if (k == 2) diz(OK, "+ %s", criacoes[std::size_t(criar.tipo)].texto.c_str()); return; }
  if (emEncomenda) partes = __builtin_popcountll(tem); else partes = criar.quantos;
  switch (k) {
  case 0: diz(FRACO, "· Lendo o que você escreveu…"); break;
  case 1: if (emEncomenda) diz(CLAUDIO, "Plano: 1) montar a base  2) fazer %d parte%s  3) %s", partes, partes == 1 ? "" : "s", testou ? "testar tudo" : "entregar"); else diz(CLAUDIO, "Plano: 1) modelar  2) pôr na cena %s  3) testar", partes == 1 ? "a peça" : TextFormat("as %d peças", partes)); break;
  case 2: if (emEncomenda) { for (std::size_t i = 0; i < palavras.size(); ++i) if ((tem >> i & 1) && palavras[i].id != "testes") diz(OK, "+ %s", palavras[i].texto.c_str()); } else if (criar.tipo == LETREIRO) diz(OK, "+ um letreiro escrito %s", criar.texto); else diz(OK, "+ %s%s", criacoes[std::size_t(criar.tipo)].texto.c_str(), criar.tam > 1.1f ? ", em tamanho grande" : criar.tam < 0.9f ? ", em tamanho pequeno" : ""); break;
  case 3: if (emEncomenda && !testou) diz(FRACO, "· Juntando as partes…"); else if (!errei) diz(FRACO, "· Testando…"); else diz(RUIM, "· Testando: %d de %d passaram. Achei um erro, e foi meu.", 3 + partes, 4 + partes); break;
  default: if (!emEncomenda || testou) diz(OK, errei ? "· Corrigi e testei de novo: %d de %d." : "· Passou em todos os testes: %d de %d.", 4 + partes, 4 + partes); break;
  }
}

Programador::Evento Programador::update(float dt) {
  if (guardado != NADA) { const Evento e = guardado; guardado = NADA; return e; }
  if (tela != PENSANDO) return NADA;
  constexpr int ETAPAS = 5; t += dt;
  if (passo == 0 && t <= 0.2f) return NADA;
  if (passo == 0) { // conversa ou pedido que não dá: responde logo, sem fingir que trabalhou
    const bool sei = emEncomenda ? tem != 0 : entender(prompt, criar);
    if (!sei || (!emEncomenda && conversa(prompt) && conversa(prompt)[0] == '!')) {
      if (t < 0.9f) return NADA;
      const char *c = conversa(prompt); tela = RESPOSTA;
      if (c) diz(CLAUDIO, "Cláudio: %s", c[0] == '!' ? c + 1 : c); else if (emEncomenda) diz(CLAUDIO, "Cláudio: Não achei no seu texto nada do que o cliente quer. Me conta que tipo de programa é e o que ele precisa ter?"); else responder("Isso eu não sei simular ainda. Tente uma das palavras da lista, como rampa, bola ou letreiro.", false);
      if (emEncomenda) --tentativa; else falou = true;
      return NADA;
    }
  }
  if (passo < ETAPAS && t > pensa * float(passo) / float(ETAPAS)) etapa(passo++);
  if (t < pensa) return NADA;
  tela = RESPOSTA; if (emEncomenda) { responderEncomenda(); return NADA; }
  return CRIOU;
}

std::string Programador::salvo() const { char b[48]; std::snprintf(b, sizeof b, "%d:%d:%d", pontos, projetos, vez); return b; }
void Programador::abrirSalvo(const std::string &s) { int a, b, c; if (std::sscanf(s.c_str(), "%d:%d:%d", &a, &b, &c) == 3 && a >= 0 && b >= 0 && c >= 0) { pontos = a; projetos = b; vez = c; } }
