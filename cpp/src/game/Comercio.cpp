#include "core/Dinheiro.hpp"
#include "game/Comercio.hpp"
#include "game/Vehicle.hpp"
#include "ui/Painel.hpp"
#include <algorithm>
#include <cstdio>
#include <iterator>

namespace {
constexpr int PINTAR = Economia::PECAS + 1, NEGOCIO = Economia::PECAS + 2, VOLTAR = 90; // botões depois das peças (1..PECAS)
struct Tinta { const char *nome; Color cor; };
constexpr Tinta TINTAS[] = {{"Vermelho", {196, 28, 32, 255}}, {"Azul", {28, 84, 168, 255}}, {"Verde", {30, 110, 66, 255}}, {"Amarelo", {236, 196, 40, 255}}, {"Branco", {242, 242, 242, 255}}, {"Prata", {150, 152, 158, 255}}, {"Preto", {20, 20, 22, 255}}, {"Uva", {92, 34, 92, 255}}};
int negocioOficina(const Economia &e) { for (std::size_t i = 0; i < e.negocios.size(); ++i) if (e.negocios[i].id == "oficina") return int(i); return -1; }
}

void Comercio::montar(const Economia &e, Vehicle &c, int i, Physics &phys) {
  c.equipar(phys, {e.fator(i, Economia::MOTOR), e.fator(i, Economia::FREIOS), e.fator(i, Economia::PNEUS), e.fator(i, Economia::LATARIA)});
}

void Comercio::oficina(const Vivo &v, Vehicle &c, int i) {
  if (!eco || eco->pecas.empty()) return;
  carro = &c; indice = i; char t[260], b[72]; bool preso = false;
  for (const auto &p : eco->pecas) preso |= !liberado(p.missao);
  std::snprintf(t, sizeof t, "Veículo na porta: %s. As peças ficam nele. Você tem %s.%s", carSpec(c.type).nome, Hud::reais(v.dinheiro), preso ? "\nAs peças chegam depois que o Seu Dito reabrir a oficina do irmão." : "");
  v.painel.abrir(P_OFICINA, "Oficina", t);
  for (int k = 0; k < Economia::PECAS; ++k) {
    const auto p = Economia::Peca(k); const auto &d = eco->pecas[std::size_t(k)]; const float preco = eco->precoPeca(i, p);
    if (preco < 0) std::snprintf(b, sizeof b, "%s · no máximo", d.nome.c_str()); else std::snprintf(b, sizeof b, "%s %d/%d · %s", d.nome.c_str(), eco->nivel(i, p) + 1, Economia::NIVEIS, Hud::reais(preco));
    v.painel.botao(k + 1, b, preco >= 0 && v.dinheiro >= preco && liberado(d.missao));
  }
  std::snprintf(b, sizeof b, "Pintar · %s", Hud::reais(eco->pintura)); v.painel.botao(PINTAR, b, v.dinheiro >= eco->pintura);
  if (const int n = negocioOficina(*eco); n >= 0) {
    const auto &g = eco->negocios[std::size_t(n)]; const float caixa = eco->noCaixa(n, v.dia);
    if (!eco->dono(n)) std::snprintf(b, sizeof b, "Virar sócio · %s (rende %s por dia)", Hud::reais(g.preco), Hud::reais(g.renda));
    else if (caixa > 0) std::snprintf(b, sizeof b, "Pegar do caixa · %s", Hud::reais(caixa)); else std::snprintf(b, sizeof b, "Caixa vazio · volte amanhã");
    v.painel.botao(NEGOCIO, b, eco->dono(n) ? caixa > 0 : v.dinheiro >= g.preco && liberado(g.missao));
  }
}

bool Comercio::negociar(int n, float &dinheiro, int dia, char *recado, std::size_t cap) {
  if (!eco || n < 0 || n >= int(eco->negocios.size())) return false;
  const auto &g = eco->negocios[std::size_t(n)];
  if (eco->dono(n)) { const float r = eco->recolher(n, dia); if (r <= 0) return false; dinheiro += r; std::snprintf(recado, cap, "Caixa · %s: + %s", g.nome.c_str(), Hud::reais(r)); return true; }
  if (eco->comprar(n, dinheiro, dia, liberado(g.missao)) != Economia::Compra::FEITA) return false;
  std::snprintf(recado, cap, "%s: agora também é negócio seu. O caixa enche a cada dia.", g.nome.c_str()); return true;
}

void Comercio::estilo(const Vivo &v, Onde o) {
  if (!est || est->grupos.empty()) return;
  onde = o; char t[120], b[72]; if (o == CASA) std::snprintf(t, sizeof t, "O que você já comprou fica guardado aqui."); else std::snprintf(t, sizeof t, "O que for comprado é seu para sempre. Você tem %s.", Hud::reais(v.dinheiro));
  v.painel.abrir(P_ESTILO, o == ROUPAS ? "Loja de roupas" : o == BARBEARIA ? "Barbearia e tatuagem" : "Guarda-roupa", t);
  for (int g = 0; g < Estilo::GRUPOS; ++g) if (const auto &d = est->grupos[std::size_t(g)]; d.roupa == (o != BARBEARIA)) { std::snprintf(b, sizeof b, "%s · %s", d.nome.c_str(), est->usando(g)->nome.c_str()); v.painel.botao(g + 1, b); }
}

void Comercio::itens(const Vivo &v, int g) {
  grupo = g; const auto &d = est->grupos[std::size_t(g)]; char t[80], b[72]; std::snprintf(t, sizeof t, "Você tem %s.", Hud::reais(v.dinheiro)); v.painel.abrir(P_ITENS, d.nome.c_str(), t);
  for (int i = 0; i < int(d.itens.size()); ++i) {
    const auto &q = d.itens[std::size_t(i)]; const bool tem = est->tem(g, i), usa = est->qual(g) == i, livre = liberado(q.missao); if (onde == CASA && !tem) continue;
    if (usa) std::snprintf(b, sizeof b, "%s · em uso", q.nome.c_str()); else if (tem) std::snprintf(b, sizeof b, "%s", q.nome.c_str()); else if (!livre) std::snprintf(b, sizeof b, "%s · depois de uma missão", q.nome.c_str()); else std::snprintf(b, sizeof b, "%s · %s", q.nome.c_str(), Hud::reais(q.preco));
    v.painel.botao(i + 1, b, !usa && (tem || (livre && v.dinheiro >= q.preco)));
  }
  v.painel.botao(VOLTAR, "Voltar");
}

void Comercio::escolha(int op, const Vivo &v) {
  const int de = v.painel.dono; v.painel.fechar();
  if (de == P_ESTILO) { if (est && op >= 1 && op <= Estilo::GRUPOS) itens(v, op - 1); return; }
  if (de == P_ITENS) {
    if (!est) return;
    if (op == VOLTAR) { estilo(v, onde); return; }
    const bool novo = !est->tem(grupo, op - 1); if (!est->escolher(grupo, op - 1, v.dinheiro, liberado(est->grupos[std::size_t(grupo)].itens[std::size_t(op - 1)].missao))) return;
    if (novo && grupo == Estilo::BONE) v.vida = std::min(100.f, v.vida + 10.f); // o boné já dava vida: sol nenhum
    roupaNova = est->grupos[std::size_t(grupo)].roupa; v.salvar = true; itens(v, grupo); return; // a lista continua aberta: dá para experimentar
  }
  if (!eco || !carro) return;
  char t[120];
  if (de == P_PINTURA) {
    if (op < 1 || op > int(std::size(TINTAS)) || v.dinheiro < eco->pintura) return;
    v.dinheiro -= eco->pintura; carro->cor = TINTAS[op - 1].cor; v.salvar = true;
    std::snprintf(t, sizeof t, "Pintura nova: %s", TINTAS[op - 1].nome); v.avisar(t); return;
  }
  if (op == PINTAR) { v.painel.abrir(P_PINTURA, "Pintura", "Escolha a cor. Fica pronta na hora."); int k = 0; for (const Tinta &c : TINTAS) v.painel.botao(++k, c.nome); return; }
  if (op == NEGOCIO) {
    const int n = negocioOficina(*eco); if (n < 0) return;
    if (negociar(n, v.dinheiro, v.dia, t, sizeof t)) { v.salvar = true; v.avisar(t); } return;
  }
  if (op < 1 || op > Economia::PECAS) return;
  const auto p = Economia::Peca(op - 1); const auto &d = eco->pecas[std::size_t(p)];
  if (eco->melhorar(indice, p, v.dinheiro, liberado(d.missao)) != Economia::Compra::FEITA) return;
  montar(*eco, *carro, indice, v.phys); v.salvar = true;
  std::snprintf(t, sizeof t, "%s: nível %d instalado", d.nome.c_str(), eco->nivel(indice, p)); v.avisar(t);
  oficina(v, *carro, indice); // o balcão continua aberto para a próxima peça
}
