#include "core/Dinheiro.hpp"
#include "game/Programador.hpp"
#include "game/Frase.hpp"
#include "raylib.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
constexpr Color EU{120, 200, 255, 255}, CLAUDIO{236, 170, 110, 255}, OK{120, 214, 140, 255}, RUIM{240, 120, 110, 255}, FRACO{150, 158, 172, 255}, CLIENTE{244, 222, 130, 255};
constexpr const char *CRIAR_ID[Programador::N_CRIACOES] = {"rampa", "bloco", "torre", "bola", "letreiro", "robo", "palco", "disco", "fogos", "estatua", "fonte", "chuva", "sol", "limpar"};
Color hex(const std::string &s) { const unsigned v = unsigned(std::strtoul(s.c_str(), nullptr, 16)); return {(unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v, 255}; }
constexpr int VISITANTES = 40; constexpr float BONUS_VISITA = 0.25f; // da página cheia de gente
float sorte(int a, int b) { std::uint32_t h = std::uint32_t(a) * 2654435761u ^ std::uint32_t(b + 1) * 40503u; h ^= h >> 15; h *= 0x85ebca6bu; h ^= h >> 13; return float(h & 0xFFFFFFu) / 16777216.f; }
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
    for (const auto &p : n.palavras) { n.nomePalavra.push_back(p.texto); n.falas.push_back(j.at("falas").value(p.id, "")); }
    for (const auto &q : j.at("ramos")) { Ramo r; r.id = q.at("id"); r.nome = q.at("nome"); r.clientes = q.at("clientes").get<std::vector<std::string>>(); for (const auto &[id, v] : q.at("gosta").items()) { std::size_t k = 0; while (k < n.palavras.size() && n.palavras[k].id != id) ++k; if (k == n.palavras.size() || n.falas[k].empty()) return false; r.gosta[k] = v; } if (r.clientes.empty()) return false; n.nomeRamo.push_back(r.nome); n.ramos.push_back(std::move(r)); }
    n.comuns = j.at("comuns").get<std::vector<std::string>>(); if (!n.as.carregar(j.at("conversa")) || !n.mv.carregar(j.at("multiverso"))) { TraceLog(LOG_WARNING, "RJ: claudio.json: conversa ou multiverso incompleto"); return false; }
    for (const auto &q : j.at("encomendas")) {
      Encomenda e; { const std::string r = q.at("ramo"); while (e.ramo < int(n.ramos.size()) && n.ramos[std::size_t(e.ramo)].id != r) ++e.ramo; if (e.ramo == int(n.ramos.size())) return false; } e.cliente = q.at("cliente"); e.pedido = q.at("pedido"); e.paga = q.at("paga");
      for (const auto &id : q.at("precisa")) { std::size_t k = 0; while (k < n.palavras.size() && n.palavras[k].id != id.get<std::string>()) ++k; if (k == n.palavras.size()) { TraceLog(LOG_WARNING, "RJ: claudio.json: palavra desconhecida em %s", e.cliente.c_str()); return false; } e.precisa |= 1ull << k; }
      n.encomendas.push_back(std::move(e));
    }
  } catch (const nlohmann::json::exception &e) { TraceLog(LOG_WARNING, "RJ: claudio.json: %s", e.what()); return false; }
  if (n.niveis.empty() || n.encomendas.empty() || n.palavras.size() > 63 || n.ramos.empty() || n.ramos.size() > std::size_t(Aprendizado::RAMOS) || n.criacoes.size() != N_CRIACOES) return false;
  *this = std::move(n); sortear(); return true;
}

void Programador::por(Color c, const char *txt) { // a tela quebra as linhas; aqui só se corta o que não cabe, sem partir palavra
  while (*txt) {
    std::size_t n = std::strlen(txt); if (n > 640) { n = 640; while (n > 60 && txt[n] != ' ') --n; }
    if (nLinhas == MAX_LINHAS) { std::move(linhas.begin() + 1, linhas.end(), linhas.begin()); --nLinhas; }
    Linha &l = linhas[std::size_t(nLinhas++)]; std::snprintf(l.t, sizeof l.t, "%.*s", int(n), txt); l.c = c; txt += n; while (*txt == ' ') ++txt;
  }
}

int Programador::nivel() const { int k = 0; for (std::size_t i = 0; i < niveis.size(); ++i) if (pontos >= niveis[i].pontos) k = int(i); return k; }
float Programador::valorCheio() const { const Encomenda *e = atual(); return e ? std::round(e->paga * niveis[std::size_t(nivel())].ganho) : 0.f; }

void Programador::abrir(int hoje) { if (niveis.empty()) return; if (hoje > 0) { if (diaVisto > 0 && hoje > diaVisto) mv.adiantar(hoje - diaVisto); diaVisto = hoje; } inicio(); guardado = NADA; }
void Programador::inicio() { tela = INICIO; nLinhas = 0; prompt[0] = 0; experimentar = false; }
void Programador::conversarTela() { tela = CONVERSA; emEncomenda = false; nLinhas = 0; prompt[0] = 0; as.proposta = Assistente::NADA; diz(CLAUDIO, "Oi, André! Pergunte sobre a cidade, a missão, o seu dinheiro ou os meus mundos. Missão eu não entrego pronta: dou pista."); }
void Programador::mundosTela() { tela = MUNDOS; emEncomenda = false; nLinhas = 0; prompt[0] = 0; tDia = folga = 0; aviso[0] = 0; }
void Programador::aprendiTela() { tela = APRENDI; emEncomenda = false; nLinhas = 0; prompt[0] = 0; }

/** Depois das encomendas escritas à mão: cliente novo, com o gosto escondido do ramo dele. Quem descobre o padrão é o Craudinho (e o jogador). */
void Programador::sortear() {
  if (ramos.empty() || vez < int(encomendas.size())) return;
  const int r = int(sorte(vez, 1) * float(ramos.size())) % int(ramos.size()); const Ramo &R = ramos[std::size_t(r)]; Encomenda e; e.ramo = r; e.cliente = R.clientes[std::size_t(int(sorte(vez, 2) * float(R.clientes.size()))) % R.clientes.size()];
  int oque = -1; float soma = 0, alvo = 0; for (std::size_t k = 0; k < palavras.size(); ++k) if (palavras[k].grupo == "oque") soma += R.gosta[k]; alvo = sorte(vez, 3) * soma;
  for (std::size_t k = 0; k < palavras.size(); ++k) if (palavras[k].grupo == "oque" && R.gosta[k] > 0) { oque = int(k); if ((alvo -= R.gosta[k]) <= 0) break; }
  if (oque < 0) return;
  e.precisa = 1ull << oque; e.pedido = falas[std::size_t(oque)]; int n = 0, melhor = -1; const auto poe = [&](std::size_t k) { e.precisa |= 1ull << k; e.pedido += n++ ? "; " : ": "; e.pedido += falas[k]; };
  for (std::size_t k = 0; k < palavras.size() && n < 4; ++k) if (palavras[k].grupo != "oque" && R.gosta[k] > 0) { if (melhor < 0 || R.gosta[k] > R.gosta[std::size_t(melhor)]) melhor = int(k); if (sorte(vez, 10 + int(k)) < R.gosta[k]) poe(k); }
  if (!n && melhor >= 0) poe(std::size_t(melhor)); e.pedido += "."; e.paga = 38.f + 11.f * float(n); gerada = std::move(e);
}

void Programador::encomenda() {
  const Encomenda *e = atual(); if (!e) return;
  tela = ENCOMENDA; emEncomenda = true; tentativa = 0; tem = 0; nTem = 0; testou = false; nLinhas = 0; prompt[0] = 0; nPrecisa = std::popcount(e->precisa);
  diz(CLIENTE, "%s: \"%s\"", e->cliente.c_str(), e->pedido.c_str()); diz(FRACO, "Paga até %s. Conte ao Craudinho o que fazer.", Hud::reais(float(std::round(valorCheio() * (1.f + bonusTeste))))); nDesc = 0;
  int qual = -1; for (int k = 0; k < int(palavras.size()); ++k) if (mem.sabe(e->ramo, k) && (qual < 0 || mem.certeza(e->ramo, k) > mem.certeza(e->ramo, qual))) qual = k; // o que ele já aprendeu desse tipo de cliente
  if (qual >= 0) diz(CLAUDIO, "Craudinho: Das %d páginas que fiz para %s, %d precisavam de \"%s\". Veja se é o caso deste.", mem.feitos[std::size_t(e->ramo)], ramos[std::size_t(e->ramo)].nome.c_str(), mem.viu[std::size_t(e->ramo)][std::size_t(qual)], palavras[std::size_t(qual)].texto.c_str());
}

void Programador::criarLivre() { tela = CRIAR; emEncomenda = false; tentativa = 0; nLinhas = 0; prompt[0] = 0; diz(CLAUDIO, "Oi, André! Sou o Craudinho. Diga o que imaginar, com cor, tamanho e quantos, e eu simulo."); diz(FRACO, "Exemplo: três blocos azuis gigantes"); }

void Programador::escrever(const char *t) { const std::size_t n = std::strlen(prompt), m = std::strlen(t); if (n + m + 1 < sizeof prompt) std::memcpy(prompt + n, t, m + 1); }
void Programador::palavra(const char *t) { if (prompt[0]) { const std::size_t n = std::strlen(prompt); if (prompt[n - 1] != ' ') escrever(" "); } escrever(t); }
void Programador::apagar(bool tudo) { // um caractere (UTF-8) ou tudo
  if (tudo) { prompt[0] = 0; return; }
  std::size_t n = std::strlen(prompt); while (n > 0) { --n; const bool cont = (static_cast<unsigned char>(prompt[n]) & 0xC0) == 0x80; prompt[n] = 0; if (!cont) break; }
}

unsigned long long Programador::achar(const char *t) const {
  char q[MAX_PROMPT + 8], w[Aprendizado::TAM]; Frase::limpa(t, q, sizeof q); unsigned long long r = 0; for (std::size_t k = 0; k < palavras.size(); ++k) if (Frase::tem(q, palavras[k].chaves)) r |= 1ull << k;
  for (const char *p = q; *p;) { while (*p == ' ') ++p; const char *f = p; while (*f && *f != ' ') ++f; if (const auto n = std::size_t(f - p); n > 1 && n < sizeof w) { std::memcpy(w, p, n); w[n] = 0; if (const int k = mem.traduz(w); k >= 0) r |= 1ull << k; } p = f; } // palavras que aprendeu com o jogador
  return r;
}
/** Palavras que ele não entendeu neste texto: se a correção trouxer só uma coisa que faltava, é candidata a sinônimo dela. */
void Programador::desconhecidas(const char *t) {
  char q[MAX_PROMPT + 8]; Frase::limpa(t, q, sizeof q); nDesc = 0;
  for (const char *p = q; *p && nDesc < DESC;) { while (*p == ' ') ++p; const char *f = p; while (*f && *f != ' ') ++f; const auto n = std::size_t(f - p);
    if (n >= 3 && n < std::size_t(Aprendizado::TAM)) { char w[Aprendizado::TAM + 2]; std::snprintf(w, sizeof w, " %.*s ", int(n), p); bool sei = false; for (const auto &c : comuns) sei |= c.size() == n && std::memcmp(c.data(), p, n) == 0; for (const Palavra &k : palavras) sei |= Frase::tem(w, k.chaves); if (!sei && p[0] >= 'a') { std::memcpy(desc[nDesc], p, n); desc[nDesc++][n] = 0; } } p = f; }
}

bool Programador::entender(const char *t, Pedido &p) const {
  char q[MAX_PROMPT + 8]; Frase::limpa(t, q, sizeof q); p = Pedido{}; int tipo = -1; const char *onde = nullptr;
  if (Frase::tem(q, criacoes[LIMPAR].chaves)) tipo = LIMPAR;
  else for (int k = 0; k < LIMPAR; ++k) for (const std::string &c : criacoes[std::size_t(k)].chaves) if (const char *a = std::strstr(q, c.c_str()); a && a[-1] == ' ' && (!onde || a < onde)) { onde = a; tipo = k; } // o que foi dito primeiro
  if (tipo < 0) return false;
  p.tipo = tipo;
  for (const Valor &v : cores) if (Frase::tem(q, v.chaves)) { p.cor = v.c; p.temCor = true; break; }
  for (const Valor &v : tamanhos) if (Frase::tem(q, v.chaves)) p.tam = v.v;
  for (const Valor &v : quantidades) if (Frase::tem(q, v.chaves)) { p.quantos = int(v.v); break; }
  if (const char *e = std::strstr(t, "escrito "); e && tipo == LETREIRO) { std::size_t n = 0; for (e += 8; *e && n < 14; ++e) if (*e != '"' && *e != ' ') p.texto[n++] = *e; else if (*e == ' ' && n) { if (e[1] == 'n' || e[1] == 'd') break; p.texto[n++] = ' '; } while (n && (p.texto[n - 1] & 0x80 ? (p.texto[n - 1] & 0x40) != 0 : p.texto[n - 1] == ' ')) --n; p.texto[n] = 0; if (!n) std::snprintf(p.texto, sizeof p.texto, "RESENHA"); }
  return true;
}

void Programador::enviar() {
  if (tela == CONVERSA && prompt[0]) { diz(EU, "> %s", prompt); std::memcpy(pergunta, prompt, sizeof pergunta); prompt[0] = 0; guardado = PERGUNTOU; return; }
  if ((tela != ENCOMENDA && tela != CRIAR) || !prompt[0]) return;
  diz(EU, "> %s", prompt); falou = false; tela = PENSANDO; passo = 0; t = 0; ++tentativa;
  if (emEncomenda) { const unsigned long long novo = achar(prompt) & ~tem & atual()->precisa; if (tentativa > 1 && nDesc > 0 && nDesc <= 2 && std::popcount(novo) == 1) for (int k = 0; k < nDesc; ++k) mem.ouviu(desc[k], std::countr_zero(novo)); desconhecidas(prompt);
    tem |= achar(prompt); nTem = std::popcount(tem & atual()->precisa); std::size_t k = 0; while (k < palavras.size() && palavras[k].id != "testes") ++k; testou = k < palavras.size() && (tem >> k & 1); }
}

void Programador::corrigir() { if (!podeCorrigir()) return; prompt[0] = 0; tela = emEncomenda ? ENCOMENDA : CRIAR; }

void Programador::responderEncomenda() {
  const Encomenda &e = *atual(); const unsigned long long falta = e.precisa & ~tem;
  if (falta) {
    diz(CLAUDIO, "Craudinho: Fiz com o que você contou, mas ficou faltando coisa que o cliente pediu.");
    int k = 0; while (!(falta >> k & 1)) ++k; const std::string &g = palavras[std::size_t(k)].grupo; // dá a pista, não a resposta
    diz(FRACO, g == "oque" ? "Pista: que tipo de coisa ele quer: site, aplicativo, jogo…?" : g == "estilo" ? "Pista: releia o jeito que ele quer: cor, facilidade, onde vai usar." : "Pista: releia o pedido, tem uma função que você não citou.");
    if (nTem * 2 < nPrecisa) diz(RUIM, "O cliente não aceita assim: está muito longe do pedido.");
  } else if (!testou) diz(CLAUDIO, "Craudinho: Pronto, está tudo aí! Mas não testei, porque você não pediu. Entrego assim mesmo?");
  else diz(OK, "Craudinho: Pronto! Está do jeito que o cliente pediu e passou nos testes. Só não testei num aparelho de verdade.");
}

void Programador::entregar() {
  if (!podeEntregar()) return;
  const bool tudo = nTem == nPrecisa; float k = float(nTem) / float(std::max(1, nPrecisa)); if (!tudo) k *= 0.8f;
  k *= testou ? 1.f + bonusTeste : semTeste; k *= 1.f - desconto * float(std::max(0, tentativa - 1));
  ganho = std::max(5.f, std::round(valorCheio() * k)); const int antes = nivel(); nLinhas = 0; visitar(); pontos += tudo && testou ? 4 : tudo ? 2 : 1; ++projetos; ++vez; sortear(); guardado = ENTREGOU; tela = INICIO;
  if (tudo && testou) diz(CLIENTE, "Cliente: \"Ficou ótimo, funcionou de primeira!\" +%s", Hud::reais(ganho)); else if (tudo) diz(CLIENTE, "Cliente: \"Gostei, mas deu erro no primeiro dia e tive que esperar arrumar.\" +%s", Hud::reais(ganho)); else diz(CLIENTE, "Cliente: \"Serve, mas não era bem isso que eu pedi.\" +%s", Hud::reais(ganho));
  cresceu();
  if (nivel() > antes) diz(OK, "Você subiu para programador %s: agora os serviços pagam mais!", niveis[std::size_t(nivel())].nome.c_str());
}

/** Visitantes simulados usam a página: cada um procura o que gente daquele ramo costuma querer. O que mais fez falta vira lição, e página cheia paga mais. */
void Programador::visitar() {
  const Encomenda &e = *atual(); const Ramo &R = ramos[std::size_t(e.ramo)]; std::array<int, 64> falta{}; int ficou = 0;
  for (int v = 0; v < VISITANTES; ++v) { bool sai = false; for (std::size_t k = 0; k < palavras.size() && !sai; ++k) if (palavras[k].grupo != "oque" && R.gosta[k] > 0 && !(tem >> k & 1) && sorte(vez * 64 + v, int(k)) < R.gosta[k] * 0.55f) { ++falta[k]; sai = true; } ficou += !sai; }
  int pior = 0; for (int k = 1; k < 64; ++k) if (falta[std::size_t(k)] > falta[std::size_t(pior)]) pior = k;
  const float extra = std::round(valorCheio() * BONUS_VISITA * float(ficou) / float(VISITANTES)); ganho += extra; mem.visitantes += VISITANTES; const int sabia = mem.padroes();
  diz(CLAUDIO, "Craudinho: Simulei %d visitantes: %d ficaram e %d desistiram.", VISITANTES, ficou, VISITANTES - ficou); if (falta[std::size_t(pior)] >= 4) diz(FRACO, "%d saíram porque queriam a página \"%s\". Anotei para a próxima.", falta[std::size_t(pior)], palavras[std::size_t(pior)].texto.c_str());
  mem.fez(e.ramo, e.precisa, falta[std::size_t(pior)] >= 8 ? pior : -1); if (mem.padroes() > sabia) diz(OK, "Craudinho: Descobri um padrão novo sobre %s!", R.nome.c_str());
}
void Programador::cresceu() { const int antes = as.fase; as.crescer(mem, mv); if (as.fase == antes) return; if (as.fase == Assistente::SINGULARIDADE) { tela = FINAL; tDia = 0; experimentar = false; } else { diz(OK, "O Craudinho evoluiu: agora é %s!", as.nomeFase[std::size_t(as.fase)].c_str()); std::snprintf(aviso, sizeof aviso, "O Craudinho evoluiu: agora é %s!", as.nomeFase[std::size_t(as.fase)].c_str()); } }
void Programador::conversar(const Assistente::Mundo &m) {
  as.perguntar(pergunta, m, mem, mv, nomePalavra, nomeRamo); const char *c = !as.entendeu ? conversa(pergunta) : nullptr; diz(CLAUDIO, "Craudinho: %s", c ? c + (c[0] == '!') : as.fala);
  if (as.acao == Assistente::TESTAR) { mundo = as.valor / 100; mv.mudar(mundo, as.valor % 100); as.acao = Assistente::NADA; }
  cresceu();
}
void Programador::mudarRegra(int r) { mv.mudar(mundo, r); std::snprintf(aviso, sizeof aviso, "%s: %s. Medindo o que muda…", mv.regras[std::size_t(r)].c_str(), mv.tem(mv.mundos[std::size_t(mundo)], r) ? "ligado" : "desligado"); }

void Programador::responder(const char *txt, bool certo) { diz(certo ? OK : RUIM, "Craudinho: %s", txt); }

bool Programador::pediu(const char *id) const { for (std::size_t k = 0; k < palavras.size(); ++k) if (palavras[k].id == id) return tem >> k & 1; return false; }

/** Conversa fora do trabalho: a primeira que combina com o que foi escrito. */
const char *Programador::conversa(const char *txt) const { char q[MAX_PROMPT + 8]; Frase::limpa(txt, q, sizeof q); for (const Conversa &c : conversas) if (Frase::tem(q, c.chaves)) return c.resposta.c_str(); return nullptr; }

/** O trabalho à vista, passo a passo. */
void Programador::etapa(int k) {
  int partes = 0; const bool simples = !emEncomenda && (criar.tipo == LIMPAR || criar.tipo == CHUVA || criar.tipo == SOL), errei = sorte(int(std::strlen(prompt)), projetos) < 0.7f / (1.f + 0.12f * float(mem.padroes() + mem.vocabulario())); // quanto mais aprende, menos erra
  if (simples && k > 0) { if (k == 2) diz(OK, "+ %s", criacoes[std::size_t(criar.tipo)].texto.c_str()); return; }
  if (emEncomenda) partes = std::popcount(tem); else partes = criar.quantos;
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
  if (tela == MUNDOS) { // um dia lá a cada segundo aqui
    constexpr float DIA = 1.f; if ((tDia += dt) < DIA) return NADA;
    tDia = 0; const Multiverso::Mundo &w = mv.mundos[std::size_t(mundo)]; if (experimentar && w.testando < 0 && (folga += 1.f) > 6.f) { folga = 0; const int r = mv.duvida(); mv.mudar(mundo, r, true); std::snprintf(aviso, sizeof aviso, "O Craudinho está testando: %s \"%s\" por %d dias.", mv.tem(w, r) ? "ligou" : "desligou", mv.regras[std::size_t(r)].c_str(), Multiverso::TESTE); }
    if (mv.dia()) { const int r = mv.concluiu, k = mv.maiorEfeito(r); const float v = mv.aprendeu[std::size_t(r)].media(k); std::snprintf(aviso, sizeof aviso, "Conclusão: %s, %s %s uns %.0f pontos (medi %d vez%s).", mv.seRegra[std::size_t(r)].c_str(), mv.medidas[std::size_t(k)].c_str(), v > 0 ? "sobe" : "cai", double(std::fabs(v)), mv.aprendeu[std::size_t(r)].vezes, mv.aprendeu[std::size_t(r)].vezes > 1 ? "es" : ""); cresceu(); }
    return NADA;
  }
  if (tela == FINAL) { tDia += dt; return NADA; }
  if (tela != PENSANDO) return NADA;
  constexpr int ETAPAS = 5; t += dt;
  if (passo == 0 && t <= 0.2f) return NADA;
  if (passo == 0) { // conversa ou pedido que não dá: responde logo, sem fingir que trabalhou
    const bool sei = emEncomenda ? tem != 0 : entender(prompt, criar);
    if (!sei || (!emEncomenda && conversa(prompt) && conversa(prompt)[0] == '!')) {
      if (t < 0.9f) return NADA;
      const char *c = conversa(prompt); tela = RESPOSTA;
      if (c) diz(CLAUDIO, "Craudinho: %s", c[0] == '!' ? c + 1 : c); else if (emEncomenda) diz(CLAUDIO, "Craudinho: Não achei no seu texto nada do que o cliente quer. Me conta que tipo de programa é e o que ele precisa ter?"); else responder("Isso eu não sei simular ainda. Tente uma das palavras da lista, como rampa, bola ou letreiro.", false);
      if (emEncomenda) --tentativa; else falou = true;
      return NADA;
    }
  }
  if (passo < ETAPAS && t > pensa * float(passo) / float(ETAPAS)) etapa(passo++);
  if (t < pensa) return NADA;
  tela = RESPOSTA; if (emEncomenda) { responderEncomenda(); return NADA; }
  return CRIOU;
}

// "pontos:projetos:vez:dia|memória|mundos|conversa"; jogo salvo antes da memória tem só os três primeiros números
std::string Programador::salvo() const { char b[64]; std::snprintf(b, sizeof b, "%d:%d:%d:%d|", pontos, projetos, vez, diaVisto); return b + mem.salvo() + "|" + mv.salvo() + "|" + as.salvo(); }
void Programador::abrirSalvo(const std::string &s) {
  int a, b, c, d = 0; if (std::sscanf(s.c_str(), "%d:%d:%d:%d", &a, &b, &c, &d) < 3 || a < 0 || b < 0 || c < 0) return;
  pontos = a; projetos = b; vez = c; diaVisto = std::max(0, d); sortear();
  const char *p = std::strchr(s.c_str(), '|'); if (!p) return; mem.abrir(p + 1); if ((p = std::strchr(p + 1, '|'))) { mv.abrir(p + 1); if ((p = std::strchr(p + 1, '|'))) as.abrir(p + 1); }
}
