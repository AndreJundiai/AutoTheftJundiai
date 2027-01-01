#include "core/Dinheiro.hpp"
#include "game/Assistente.hpp"
#include "game/Frase.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <nlohmann/json.hpp>

namespace {
constexpr const char *ID[Assistente::N_ASSUNTOS] = {"missao", "casas", "ganhar", "divida", "novidades", "levar", "onde", "fome", "policia", "saude", "tempo", "e_se", "aconteceu", "melhor", "aprendeu", "fase", "saldo", "lugar", "pessoa"};
/** Quantas palavras importantes do nome aparecem na pergunta ("Parque da Uva" × "me leva no parque da uva" = 2). */
int parecido(const char *q, const char *nome) {
  static constexpr const char *COMUM[] = {"perto", "mais", "minha", "jundiai", "municipal", "nossa", "senhora", "casa", "venda", "ficticio", "lugar", "missao"}; char b[120]; Frase::limpa(nome, b, sizeof b); int n = 0;
  for (char *p = b; *p;) { while (*p == ' ') ++p; char *f = p; while (*f && *f != ' ') ++f; const std::size_t t = std::size_t(f - p); if (t >= 3) { char w[32]; if (t < 29) { std::snprintf(w, sizeof w, " %.*s ", int(t), p); bool comum = false; for (const char *c : COMUM) comum |= std::strlen(c) == t && std::memcmp(c, p, t) == 0; if (!comum && t > 2 && std::strcmp(w, " dos ") && std::strcmp(w, " das ") && std::strstr(q, w)) n += t > 3 ? 2 : 1; } } p = f; }
  return n;
}
const char *ate(float m) { static char b[24]; if (m < 1000.f) std::snprintf(b, sizeof b, "%.0f m", double(std::round(m / 10.f) * 10.f)); else std::snprintf(b, sizeof b, "%.1f km", double(m / 1000.f)); return b; }
}

bool Assistente::carregar(const nlohmann::json &j) {
  Assistente n; const auto lista = [](const nlohmann::json &q) { return q.get<std::vector<std::string>>(); };
  for (const auto &q : j.at("temas")) { Tema t; t.chaves = lista(q.at("chaves")); const std::string id = q.at("id"); t.id = -1; for (int k = 0; k < N_ASSUNTOS; ++k) if (id == ID[k]) t.id = k; if (t.id < 0) return false; n.temas.push_back(std::move(t)); }
  for (const auto &q : j.at("pistas")) { Pista p{lista(q.at("chaves")), lista(q.at("p"))}; if (p.p.size() < 2) return false; n.dicas.push_back(std::move(p)); }
  for (const auto &q : j.at("pessoas")) n.gente.push_back({lista(q.at("chaves")), q.at("texto")});
  n.novidades = lista(j.at("novidades")); n.perguntas = lista(j.at("perguntas")); for (const auto &q : j.at("fases")) { n.nomeFase.push_back(q.at("nome")); n.nomeDaFase.push_back(q.at("sobre")); }
  if (n.dicas.empty() || !n.dicas.back().chaves.empty() || n.nomeFase.size() != SINGULARIDADE + 1) return false; // a última pista vale para qualquer objetivo
  *this = std::move(n); return true;
}

void Assistente::diz(const char *f, ...) { va_list a; va_start(a, f); std::vsnprintf(fala, sizeof fala, f, a); va_end(a); }
void Assistente::mais(const char *f, ...) { const std::size_t n = std::strlen(fala); va_list a; va_start(a, f); std::vsnprintf(fala + n, sizeof fala - n, f, a); va_end(a); }
void Assistente::propoe(int a, int v, const char *nome) { proposta = a; valor = v; std::snprintf(alvo, sizeof alvo, "%s", nome); }
int Assistente::quantosAssuntos() const { return std::popcount(assuntos); }

/** Pista da missão: pergunta primeiro, aponta depois, e só na terceira diz para que lado. O objetivo mudou: recomeça. */
void Assistente::pista(const Mundo &m) {
  const char *obj = m.cel->objetivo; if (m.viajando) { diz("As missões são em Jundiaí. Aqui, aproveite o passeio."); return; }
  if (m.missao >= m.missoes) { diz("Você já terminou a história inteira! Agora é viver a cidade."); return; }
  if (!obj || !*obj) { diz("A missão \"%s\" ainda não disse o que fazer. Chegue mais perto da luz amarela.", m.cel->missao); return; }
  if (std::strncmp(objetivoAntes, obj, sizeof objetivoAntes - 1) != 0) { std::snprintf(objetivoAntes, sizeof objetivoAntes, "%s", obj); nivelPista = 0; }
  char q[260]; Frase::limpa(obj, q, sizeof q); const Pista *d = &dicas.back(); for (const Pista &p : dicas) if (Frase::tem(q, p.chaves)) { d = &p; break; }
  const int k = std::min(nivelPista, int(d->p.size()) - 1); diz("Pista %d: %s", nivelPista + 1, d->p[std::size_t(k)].c_str());
  if (nivelPista >= 2 && m.distMissao >= 0) mais(" A luz está a uns %s, para o %s.", ate(m.distMissao), std::fabs(m.dx) > std::fabs(m.dz) ? (m.dx > 0 ? "leste, à direita no mapa" : "oeste, à esquerda no mapa") : (m.dz > 0 ? "sul, embaixo no mapa" : "norte, em cima no mapa"));
  if (nivelPista < 2) mais(" Se continuar difícil, pergunte de novo que eu clareio."); else mais(" Mais que isso é contar o final!");
  ++nivelPista; ++pistas;
}

int Assistente::mundoCitado(const char *q, const Multiverso &mv) const { for (int i = 0; i < int(mv.mundos.size()); ++i) if (Frase::tem(q, mv.mundos[std::size_t(i)].chaves)) return i; return -1; }

/** Acha o lugar no celular (casa, hospital, missão…) ou no guia da cidade. */
void Assistente::lugar(const char *q, const Mundo &m, bool levar) {
  const Celular::Dados &c = *m.cel; int melhor = 0, qual = -1; bool guia = false;
  for (int i = 0; i < c.nDestinos; ++i) if (const int p = parecido(q, c.destino[std::size_t(i)].nome); p > melhor) { melhor = p; qual = i; }
  if (std::strstr(q, " casa ") || std::strstr(q, " apartamento ")) for (int i = 0; i < c.nDestinos && qual < 0; ++i) if (std::strstr(c.destino[std::size_t(i)].nome, "Minha casa") || std::strstr(c.destino[std::size_t(i)].nome, "Meu apartamento")) qual = i;
  if (std::strstr(q, " missao ")) for (int i = 0; i < c.nDestinos && qual < 0; ++i) if (std::strncmp(c.destino[std::size_t(i)].nome, "Missão", 7) == 0) qual = i;
  if (!m.viajando) for (std::size_t i = 0; i < m.guia->lugares.size(); ++i) if (const int p = parecido(q, m.guia->lugares[i].nome.c_str()); p > melhor) { melhor = p; qual = int(i); guia = true; }
  if (qual < 0) { diz("Não achei esse lugar no mapa do jogo. Tente o nome dele, como \"hospital\", \"aeroporto\" ou \"parque da uva\"."); entendeu = false; return; }
  if (guia) { const Lugar &l = m.guia->lugares[std::size_t(qual)]; diz("%s: %s Quer que eu marque no GPS?", l.nome.c_str(), l.texto.c_str()); if (levar) mais(" Marcando, o Ubora também passa a ir até lá."); propoe(GPS_GUIA, qual, l.nome.c_str()); return; }
  const Celular::Destino &d = c.destino[std::size_t(qual)]; const float r = std::hypot(d.x - c.x, d.z - c.z);
  if (levar && c.dinheiro >= d.preco) { diz("%s fica a uns %s em linha reta. O Ubora cobra %s. Posso chamar?", d.nome, ate(r), Hud::reais(d.preco)); propoe(CORRIDA, qual, d.nome); }
  else { if (levar) diz("O Ubora até %s custa %s e você tem %s. Marco no GPS para você ir a pé ou dirigindo?", d.nome, Hud::reais(d.preco), Hud::reais(c.dinheiro)); else diz("%s fica a uns %s em linha reta. Marco no GPS?", d.nome, ate(r)); propoe(GPS, qual, d.nome); }
}

void Assistente::perguntar(const char *txt, const Mundo &m, const Aprendizado &mem, Multiverso &mv, const std::vector<std::string> &palavras, const std::vector<std::string> &ramos) {
  char q[240]; Frase::limpa(txt, q, sizeof q); fala[0] = 0; entendeu = true; const Celular::Dados &c = *m.cel;
  static const std::vector<std::string> SIM = {"sim", "pode", "quero", "manda", "claro", "bora", "isso ", "ok "}, NAO = {"nao", "deixa", "cancela", "esquece"};
  if (proposta != NADA) { // responde ao que ele propôs; outra pergunta desiste da proposta
    if (Frase::tem(q, NAO)) { proposta = NADA; diz("Tudo bem, não mexi em nada."); return; }
    if (Frase::tem(q, SIM) && std::strlen(q) < 26) { acao = proposta; proposta = NADA; diz(acao == PAGAR ? "Pago! Menos uma preocupação." : acao == CORRIDA ? "Chamei. Fique perto da rua." : acao == TRABALHO ? "Combinado, siga a luz do trabalho!" : acao == TESTAR ? "Mudei a regra lá. Em %d dias daquele mundo eu tiro a conclusão." : "Marcado no GPS!", Multiverso::TESTE); return; }
    proposta = NADA;
  }
  int id = -1; for (const Tema &t : temas) if (Frase::tem(q, t.chaves)) { id = t.id; break; }
  const int w = mundoCitado(q, mv); if (w >= 0 && id != E_SE && id != MELHOR && id != APRENDEU) id = ACONTECEU;
  if (id < 0) { for (const Gente &g : gente) if (Frase::tem(q, g.chaves)) { assuntos |= 1u << PESSOA; diz("%s", g.texto.c_str()); return; }
    int p = 0; for (int i = 0; i < c.nDestinos; ++i) p = std::max(p, parecido(q, c.destino[std::size_t(i)].nome)); if (!m.viajando) for (const Lugar &l : m.guia->lugares) p = std::max(p, parecido(q, l.nome.c_str())); if (p >= 2) id = LUGAR; }
  if (id < 0) { entendeu = false; diz("Isso eu não conheço: só sei do mundo do jogo e do que simulo aqui. Posso falar de lugares, missão, dinheiro, casas, trabalhos, das pessoas da história ou dos meus mundos."); return; }
  assuntos |= 1u << id;
  switch (id) {
  case MISSAO: pista(m); break;
  case LEVAR: case ONDE: case LUGAR: lugar(q, m, id == LEVAR); break;
  case SALDO: diz("Você tem %s%s.", Hud::reais(c.dinheiro), c.divida > 0.5f ? "" : " e não deve nada"); if (c.divida > 0.5f) mais(" E deve %s.", Hud::reais(c.divida)); break;
  case DIVIDA: { if (c.divida < 0.5f) { diz("Você não deve nada a ninguém. Continue assim!"); break; } const float v = std::floor(std::min(c.divida, c.dinheiro)); if (v < 1.f) { diz("Você deve %s, mas está sem dinheiro agora. Quer saber como ganhar? É só perguntar.", Hud::reais(c.divida)); break; } diz("Você deve %s. Com o que tem, dá para pagar %s. Pago agora?", Hud::reais(c.divida), Hud::reais(v)); propoe(PAGAR, int(v), "dívida"); } break;
  case GANHAR: { // o primeiro trabalho liberado que ainda não tem marca; se todos têm, o que dá para repetir
    int t = -1; for (int i = 0; i < c.nTrabalhos; ++i) if (!c.trabalho[std::size_t(i)].falta[0] && (t < 0 || (c.trabalho[std::size_t(t)].marca[0] && !c.trabalho[std::size_t(i)].marca[0]))) t = i;
    int renda = -1; for (int i = 0; i < c.nNegocios; ++i) if (const auto &g = c.negocio[std::size_t(i)]; !g.falta[0] && !g.dono && g.preco <= c.dinheiro && (renda < 0 || g.renda / std::max(1.f, g.preco) > c.negocio[std::size_t(renda)].renda / std::max(1.f, c.negocio[std::size_t(renda)].preco))) renda = i;
    if (t < 0) diz("Programando comigo você já ganha. As missões também pagam."); else { const auto &k = c.trabalho[std::size_t(t)]; diz("%s: %s Programar comigo também paga.", k.nome, k.texto); }
    if (renda >= 0) mais(" E o seu dinheiro já compra o negócio \"%s\", que rende %s por dia.", c.negocio[std::size_t(renda)].nome, Hud::reais(float(c.negocio[std::size_t(renda)].renda)));
    if (t >= 0) { mais(" Começo o trabalho de %s?", c.trabalho[std::size_t(t)].nome); propoe(TRABALHO, t, c.trabalho[std::size_t(t)].nome); } } break;
  case CASAS: { const Imoveis::Imovel *v = nullptr, *a = nullptr, *barata = nullptr; int cabe = 0; for (const auto &k : m.imoveis->lista) { if (k.comprado) continue; if (k.venda > 0) { if (!barata || k.venda < barata->venda) barata = &k; if (k.venda <= c.dinheiro) { ++cabe; if (!v || k.venda > v->venda) v = &k; } } if (k.aluguel > 0 && k.aluguel <= c.dinheiro && (!a || k.aluguel > a->aluguel)) a = &k; }
    char r[24], s[24]; Imoveis::reais(c.dinheiro, r, sizeof r);
    if (v) { Imoveis::reais(v->venda, s, sizeof s); diz("Com %s você compra %d. A melhor delas fica na %s, %s: %d m², %d quarto(s), %s.", r, cabe, v->rua.c_str(), v->bairro.c_str(), v->m2, v->quartos, s); } else if (barata) { Imoveis::reais(barata->venda, s, sizeof s); diz("Com %s ainda não dá para comprar. A mais barata custa %s, no bairro %s.", r, s, barata->bairro.c_str()); } else diz("Não há casa à venda agora.");
    if (a) { Imoveis::reais(a->aluguel, s, sizeof s); mais(" Para alugar, cabe a da %s, no bairro %s, por %s.", a->rua.c_str(), a->bairro.c_str(), s); } mais(" Estão no celular, em Imóveis."); } break;
  case NOVIDADES: diz("Novidades: "); for (std::size_t k = 0; k < novidades.size(); ++k) mais("%s%s", k ? "; " : "", novidades[k].c_str()); mais("."); break;
  case FOME: diz(m.fome < 25.f ? "Você está com muita fome (%.0f%%). Coma logo: restaurante, lanchonete ou a geladeira de casa." : m.fome < 60.f ? "Sua barriga está em %.0f%%. Já dá para procurar um restaurante." : "Você está bem alimentado: %.0f%%.", double(m.fome)); break;
  case SAUDE: diz(c.vida < 40.f ? "Sua vida está em %.0f%%. Vá ao hospital ou peça a ambulância pelo celular." : "Sua vida está em %.0f%%.", double(c.vida)); break;
  case POLICIA: if (c.procurado > 0) diz("Você tem %d estrela%s. Eles procuram onde viram você por último: saia da vista e espere longe dali, ou se entregue parado.", c.procurado, c.procurado > 1 ? "s" : ""); else diz("Ninguém está atrás de você. Sem testemunha e sem confusão, continua assim."); break;
  case TEMPO: diz("São %02d:%02d do dia %d e %s.", int(c.hora) % 24, int(std::fmod(c.hora, 1.f) * 60.f), c.dia, m.chuva ? "está chovendo" : "não está chovendo"); break;
  case E_SE: { int r = -1; for (int k = 0; k < Multiverso::REGRAS; ++k) if (Frase::tem(q, mv.chavesRegra[std::size_t(k)])) { r = k; break; } if (r < 0) { diz("Eu consigo testar coisas como: e se acabar a gasolina, e se proibirem os carros, e se só chover, e se o ônibus for de graça?"); break; }
    const int onde = w >= 0 ? w : 0; const auto &e = mv.aprendeu[std::size_t(r)]; const auto &W = mv.mundos[std::size_t(onde)];
    if (const int k = mv.maiorEfeito(r); k >= 0) diz("%s: já medi %d vez%s. O que mais mudou foi: %s, %s uns %.0f pontos.%s", mv.seRegra[std::size_t(r)].c_str(), e.vezes, e.vezes > 1 ? "es" : "", mv.medidas[std::size_t(k)].c_str(), e.media(k) > 0 ? "subiu" : "caiu", double(std::fabs(e.media(k))), e.vezes < 2 ? " É só uma medição, posso estar errado." : ""); else diz("%s: ainda não sei, nunca medi.", mv.seRegra[std::size_t(r)].c_str());
    mais(" %s em \"%s\" e meço de novo?", mv.tem(W, r) ? "Desligo isso" : "Ligo isso", W.nome.c_str()); propoe(TESTAR, onde * 100 + r, W.nome.c_str()); } break;
  case ACONTECEU: { int i = w; if (i < 0) { i = 0; for (int k = 1; k < int(mv.mundos.size()); ++k) if (mv.mundos[std::size_t(k)].nFatos && (!mv.mundos[std::size_t(i)].nFatos || mv.mundos[std::size_t(k)].fatos[std::size_t(mv.mundos[std::size_t(k)].nFatos - 1)].dia > mv.mundos[std::size_t(i)].fatos[std::size_t(mv.mundos[std::size_t(i)].nFatos - 1)].dia)) i = k; }
    const auto &W = mv.mundos[std::size_t(i)]; diz("%s, dia %d. ", W.nome.c_str(), W.dias); char b[160]; for (int k = std::max(0, W.nFatos - 3); k < W.nFatos; ++k) { mv.contar(W, W.fatos[std::size_t(k)], b, sizeof b); mais("Dia %d: %s. ", W.fatos[std::size_t(k)].dia, b); } mais("Humor do povo: %.0f de 100.", double(W.m[Multiverso::HUMOR])); } break;
  case MELHOR: { const int a = mv.melhor(Multiverso::HUMOR), g = mv.melhor(Multiverso::DINHEIRO), r = mv.melhor(Multiverso::AR); diz("Comparando os meus mundos hoje: o povo mais feliz está em \"%s\" (%.0f de 100), o mais rico em \"%s\" e o ar mais limpo em \"%s\".", mv.mundos[std::size_t(a)].nome.c_str(), double(mv.mundos[std::size_t(a)].m[Multiverso::HUMOR]), mv.mundos[std::size_t(g)].nome.c_str(), mv.mundos[std::size_t(r)].nome.c_str()); } break;
  case APRENDEU: { diz("Aprendi %d padrões de página, %d palavras suas e tirei conclusão de %d das %d regras dos meus mundos.", mem.padroes(), mem.vocabulario(), mv.conclusoes(), Multiverso::REGRAS); for (int r = 0; r < std::min(int(ramos.size()), Aprendizado::RAMOS); ++r) { bool achou = false; for (int p = 0; p < int(palavras.size()) && !achou; ++p) if (mem.sabe(r, p)) { mais(" Por exemplo: %s costuma querer \"%s\" (%.0f%% de certeza).", ramos[std::size_t(r)].c_str(), palavras[std::size_t(p)].c_str(), double(100.f * mem.certeza(r, p))); achou = true; } if (achou) break; } } break;
  case FASE: { char b[200]; falta(mem, mv, b, sizeof b); diz("Hoje eu sou %s. %s %s", nomeFase[std::size_t(fase)].c_str(), nomeDaFase[std::size_t(fase)].c_str(), b); } break;
  default: break;
  }
}

namespace { struct Meta { int padroes, assuntos, conclusoes, vezes; }; constexpr Meta META[] = {{0, 0, 0, 1}, {3, 0, 0, 1}, {5, 5, 0, 1}, {6, 6, 3, 1}, {10, 8, Multiverso::REGRAS, 2}}; } // o que cada fase pede
void Assistente::crescer(const Aprendizado &mem, const Multiverso &mv) { while (fase < SINGULARIDADE) { const Meta &q = META[fase + 1]; if (mem.padroes() < q.padroes || quantosAssuntos() < q.assuntos || mv.conclusoes(q.vezes) < q.conclusoes) return; ++fase; } }
void Assistente::falta(const Aprendizado &mem, const Multiverso &mv, char *out, std::size_t cap) const {
  if (fase >= SINGULARIDADE) { std::snprintf(out, cap, "Não falta mais nada: agora a gente só conversa."); return; }
  const Meta &q = META[fase + 1]; std::size_t n = std::size_t(std::snprintf(out, cap, "Para virar %s:", nomeFase[std::size_t(fase) + 1].c_str())); const auto item = [&](int tem, int quer, const char *o) { if (quer > 0 && n < cap) n += std::size_t(std::max(0, std::snprintf(out + n, cap - n, " %d de %d %s;", std::min(tem, quer), quer, o))); };
  item(mem.padroes(), q.padroes, "padrões de página"); item(quantosAssuntos(), q.assuntos, "assuntos conversados"); item(mv.conclusoes(q.vezes), q.conclusoes, q.vezes > 1 ? "regras medidas duas vezes" : "regras medidas"); if (n && n < cap && out[n - 1] == ';') out[n - 1] = '.';
}
std::string Assistente::salvo() const { char b[48]; std::snprintf(b, sizeof b, "%d,%u,%d", fase, assuntos, pistas); return b; }
void Assistente::abrir(const char *s) { int f, p; unsigned a; if (std::sscanf(s, "%d,%u,%d", &f, &a, &p) == 3) { fase = std::clamp(f, 0, int(SINGULARIDADE)); assuntos = a & ((1u << N_ASSUNTOS) - 1u); pistas = std::max(0, p); } }
