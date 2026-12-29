// atj --teste-shopping: os dados dos shoppings (cpp/data/shoppings.json) e a planta que sai deles, sem janela: lojas sem vaga repetida, preços,
// falas curtas, e todo lugar da planta alcançável a pé pelos dois andares, com a planta girada como no mapa.
#include "world/PlantaShopping.hpp"
#include <cmath>
#include <cstdio>
#include <set>
#include <algorithm>

int testeShopping() {
  int falhas = 0; const auto confere = [&](bool certo, const char *o, double v = 0) { std::printf("%s %s (%.1f)\n", certo ? "  ok  " : "FALHOU", o, v); falhas += !certo; };
  DadosShopping d; std::string erro; confere(d.carregar(ATJ_MISSOES "/shoppings.json", &erro), erro.empty() ? "shoppings.json" : erro.c_str());
  int lojas = 0, abertas = 0, itens = 0, ruins = 0; std::size_t fala = 0;
  for (const auto &c : d.centro) for (const auto &a : c.andares) { std::set<int> vaga; for (const auto &l : a.lojas) {
    ++lojas; abertas += l.aberta; ruins += l.vaga < 0 || l.vaga >= DadosShopping::VAGAS || !vaga.insert(l.vaga).second || l.nome.empty() || (l.aberta && l.itens.empty() && l.tipo != DadosShopping::CINEMA && l.tipo != DadosShopping::ESCADA); fala = std::max({fala, l.fala.size(), l.provoca.size()});
    for (const auto &i : l.itens) { ++itens; ruins += i.nome.empty() || i.preco < 0 || i.preco > 900 || i.vida < 0 || i.vida > 100; ruins += l.comida() && i.preco <= 0; } } }
  for (const auto &f : d.falas) { ruins += f.empty(); for (const auto &t : f) fala = std::max(fala, t.size()); }
  confere(lojas >= 20 && abertas >= 12, "lojas", lojas); confere(itens >= 25 && ruins == 0, "itens sem erro", itens); confere(fala < 110, "falas curtas (letras)", double(fala)); confere(d.publico.horas.size() >= 12, "movimento por hora", double(d.publico.horas.size()));
  for (int q = 0; q < 2; ++q) { const auto &p = d.centro[std::size_t(q)].patio; confere(p.tem && p.carro.valor > 0 && p.moto.valor > 0 && p.moto.valor < p.carro.valor && p.perdido > p.carro.valor, "preços do pátio", p.carro.valor); confere(p.saida >= 10 && p.saidaReal >= 90, "tempo para sair depois de pagar (s de verdade)", p.saidaReal); }
  for (int q = 0; q < 2; ++q) { if (!d.centro[std::size_t(q)].ok()) continue;
    const float g = 0.65f; const Moldura f{120, -340, std::cos(g), std::sin(g), -std::sin(g), std::cos(g)}; Planta p; confere(PlantaShopping::montar(d, q, f, 12.f, p, true, d.centro[std::size_t(q)].patio.coberto ? 9.f : 0.f), "planta montada");
    const int n = int(p.nos.size()); int sem = 0, fora = 0, porta = -1; confere(n > 40 && n <= Planta::MAX_NOS, "nós", n);
    for (int a = 0; a < n; ++a) for (int b = 0; b < n; ++b) if (a != b) sem += p.prox[std::size_t(a * Planta::MAX_NOS + b)] == 255;
    confere(sem == 0, "todo nó alcança todo nó", sem);
    for (const auto &s : p.postos) { if (s.papel == Papel::PORTA_LOJAS) porta = s.no; const float dx = s.x - f.ox, dz = s.z - f.oz, u = dx * f.ex + dz * f.ez, v = dx * f.ix + dz * f.iz; const bool sala = p.cinema && u > PlantaShopping::Sala::U0 && u < PlantaShopping::Sala::U1 && v < PlantaShopping::Sala::V1; fora += std::fabs(u) > PlantaShopping::L || v < -PlantaShopping::RECUO || (v > PlantaShopping::FUNDO && !sala) || s.no >= n; if (s.no >= 0 && s.no < n) fora += std::fabs(p.nos[std::size_t(s.no)].y - s.y) > 1.f; }
    confere(fora == 0 && p.postos.size() < 400, "lugares dentro do prédio e no andar certo", double(p.postos.size())); confere(porta >= 0, "gente entra pela porta da rua");
    int balcoes = 0; for (const auto &a : p.acoes) balcoes += a.id >= AcaoSala::BALCAO; int ab = 0; for (const auto &a : d.centro[std::size_t(q)].andares) for (const auto &l : a.lojas) ab += l.aberta && l.tipo != DadosShopping::ESCADA; confere(balcoes == ab, "um balcão por loja aberta", balcoes);
    confere(p.m.verts() / 3 < 60000, "triângulos", double(p.m.verts() / 3));
  }
  std::printf("%s\n", falhas ? "REPROVADO" : "APROVADO"); return falhas ? 1 : 0;
}
