// atj --teste-shopping: os dados dos shoppings (cpp/data/shoppings.json) e a planta que sai deles, sem janela: lojas sem vaga repetida, preços,
// falas curtas, e todo lugar da planta alcançável a pé pelos dois andares, com a planta girada como no mapa.
#include "game/Brincadeiras.hpp"
#include "game/Festas.hpp"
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
    ++lojas; abertas += l.aberta; ruins += l.vaga < 0 || l.vaga >= DadosShopping::VAGAS || !vaga.insert(l.vaga).second || l.nome.empty() || (l.aberta && l.itens.empty() && l.tipo != DadosShopping::CINEMA && l.tipo != DadosShopping::ESCADA && l.tipo != DadosShopping::GALERIA); fala = std::max({fala, l.fala.size(), l.provoca.size()});
    for (const auto &i : l.itens) { ++itens; ruins += i.nome.empty() || i.preco < 0 || i.preco > 900 || i.vida < 0 || i.vida > 100; ruins += l.comida() && i.preco <= 0; } } }
  for (const auto &f : d.falas) { ruins += f.empty(); for (const auto &t : f) fala = std::max(fala, t.size()); }
  confere(lojas >= 20 && abertas >= 12, "lojas", lojas); confere(itens >= 25 && ruins == 0, "itens sem erro", itens); confere(fala < 110, "falas curtas (letras)", double(fala)); confere(d.publico.horas.size() >= 12, "movimento por hora", double(d.publico.horas.size()));
  for (int q = 0; q < 2; ++q) { const auto &p = d.centro[std::size_t(q)].patio; confere(p.tem && p.carro.valor > 0 && p.moto.valor > 0 && p.moto.valor < p.carro.valor && p.perdido > p.carro.valor, "preços do pátio", p.carro.valor); confere(p.saida >= 10 && p.saidaReal >= 90, "tempo para sair depois de pagar (s de verdade)", p.saidaReal); }
  for (int q = 0; q < 2; ++q) { if (!d.centro[std::size_t(q)].ok()) continue;
    const float g = 0.65f; const Moldura f{120, -340, std::cos(g), std::sin(g), -std::sin(g), std::cos(g)}; Planta p; confere(PlantaShopping::montar(d, q, f, 12.f, p, true, d.centro[std::size_t(q)].patio.coberto ? 9.f : 0.f), "planta montada");
    const int n = int(p.nos.size()); int sem = 0, fora = 0, porta = -1, naNova = 0; const int andares = int(d.centro[std::size_t(q)].andares.size()), partes = 2 * andares; confere(n > 40 && n <= Planta::MAX_NOS, "nós", n);
    for (int a = 0; a < n; ++a) for (int b = 0; b < n; ++b) if (a != b) sem += p.prox[std::size_t(a * Planta::MAX_NOS + b)] == 255;
    confere(sem == 0, "todo nó alcança todo nó", sem);
    for (const auto &s : p.postos) { if (s.papel == Papel::PORTA_LOJAS) porta = s.no; const float dx = s.x - f.ox, dz = s.z - f.oz, u = dx * f.ex + dz * f.ez, v = dx * f.ix + dz * f.iz; const bool sala = p.cinema && u > PlantaShopping::Sala::U0 && u < PlantaShopping::Sala::U1 && v < PlantaShopping::Sala::V1; const auto al = PlantaShopping::ALA[q]; const bool nova = p.ala && std::fabs(u - al.u) <= PlantaShopping::L && v >= al.v && v <= al.v + PlantaShopping::FUNDO, galeria = p.ala && q == 0 && u >= PlantaShopping::GAL_U0 && u <= PlantaShopping::GAL_U1 && v >= PlantaShopping::FUNDO && v <= PlantaShopping::GAL_V1; naNova += nova;
      fora += (!nova && !galeria && (std::fabs(u) > PlantaShopping::L || v < -PlantaShopping::RECUO || (v > PlantaShopping::FUNDO && !sala))) || s.no >= n; if (s.no >= 0 && s.no < n) fora += std::fabs(p.nos[std::size_t(s.no)].y - s.y) > 1.f; }
    confere(fora == 0 && p.postos.size() < 1400 /* Salas::ocupado */, "lugares dentro do prédio e no andar certo", double(p.postos.size())); confere(porta >= 0, "gente entra pela porta da rua");
    int balcoes = 0; for (const auto &a : p.acoes) balcoes += a.id >= AcaoSala::BALCAO; int ab = 0; for (const auto &a : d.centro[std::size_t(q)].andares) for (const auto &l : a.lojas) ab += l.aberta && l.tipo != DadosShopping::ESCADA && l.tipo != DadosShopping::GALERIA; confere(balcoes == ab, "um balcão por loja aberta", balcoes);
    confere(p.m.verts() / 3 < std::size_t(20000 * partes), "triângulos (até 20 mil por andar de cada ala)", double(p.m.verts() / 3)); confere(p.ala && naNova > 100, "gente e lugares na ala nova", naNova); confere(andares == (q == 0 ? 3 : 2), "andares", andares); confere(int(p.idas.size()) == 2 * 2 * 2 * (andares - 1), "duas escadas rolantes por andar e ala", double(p.idas.size()));
    int faz = 0, semLugar = 0, tipos = 0; for (int a = 0; a < andares; ++a) for (const auto &l : d.centro[std::size_t(q)].andares[std::size_t(a)].lojas) { bool at = false; for (const auto &i : l.itens) at = at || i.tempo > 0; if (!at) continue; ++faz; tipos |= 1 << l.tipo; bool tem = false; for (const auto &b : p.acoes) if (b.id == AcaoSala::BALCAO + PlantaShopping::numero(a, l.vaga)) for (const auto &s : p.postos) tem = tem || (s.papel == Papel::ATIVIDADE && std::fabs(s.y - b.y) < 1.5f && std::hypot(s.x - b.x, s.z - b.z) < 9.f); semLugar += !tem; if (!tem) std::printf("  sem lugar: %s\n", l.id.c_str()); } confere(faz >= 8 && semLugar == 0, "toda atividade tem o lugar dela", faz);
    Planta s; confere(PlantaShopping::montar(d, q, f, 12.f, s, true, 0.f, false) && !s.ala && s.nos.size() < p.nos.size(), "sem espaço no prédio, monta sem a ala nova", double(s.nos.size())); int sozinho = 0; for (int a = 0; a < int(s.nos.size()); ++a) for (int b = 0; b < int(s.nos.size()); ++b) if (a != b) sozinho += s.prox[std::size_t(a * Planta::MAX_NOS + b)] == 255; confere(sozinho == 0, "e todo nó dela alcança todo nó", sozinho);
  }
  { // boliche: a conta e a física
    using B = Brincadeiras; const auto conta = [](std::initializer_list<int> l, int r = B::RODADAS) { return B::pontos(l.begin(), int(l.size()), r); }; const auto quem = [](std::initializer_list<int> l) { int r, b; B::vez(l.begin(), int(l.size()), r, b); return r * 10 + b; };
    confere(conta({10, 10, 10, 10, 10, 10, 10}) == 150 && conta({10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10}, 10) == 300, "boliche: tudo strike", conta({10, 10, 10, 10, 10, 10, 10})); confere(conta({5, 5, 3, 4, 10, 2, 3, 1, 1}) == 13 + 7 + 15 + 5 + 2, "boliche: bônus de spare e de strike", conta({5, 5, 3, 4, 10, 2, 3, 1, 1})); confere(conta({9, 1, 9, 1, 9, 1, 9, 1, 9, 1, 9}) == 95, "boliche: tudo spare", 95);
    confere(quem({}) == 0 && quem({3}) == 1 && quem({3, 4}) == 10 && quem({10}) == 10 && quem({10, 10, 10, 10}) == 40 && quem({10, 10, 10, 10, 3, 4}) == 50 && quem({10, 10, 10, 10, 10, 3}) == 42 && quem({10, 10, 10, 10, 10, 3, 4}) == 50 && quem({0, 0, 0, 0, 0, 0, 0, 0, 7, 3}) == 42, "boliche: de quem é a vez");
    static B j; const auto joga = [&](float b, float r, float v, float ef = 0) { j.arrumar(true); j.rolar(b, r, v); float t = 0; for (; t < 7.f && !(t > 1.2f && j.bolaParou()); t += 1.f / 240.f) j.passoBoliche(1.f / 240.f, ef); return t < 7.f ? B::PINOS - j.emPe() : -99; };
    int strikes = 0, n = 0, soma = 0, presos = 0; for (int a = -7; a <= 7; ++a) for (int k = 0; k < 5; ++k) { const int c = joga(0.05f * float(a), -0.006f * float(a), 5.f + float(k)); presos += c < 0; soma += std::max(0, c); strikes += c == 10; ++n; } confere(presos == 0, "boliche: todo lance termina", presos); confere(strikes >= 4 && strikes < n * 2 / 3, "boliche: strike sai, mas não sempre", strikes); std::printf("  %d lances perto do meio: média de %.1f pinos\n", n, double(soma) / n);
    confere(joga(0.38f, 0.075f, 7.f) == 0 && j.bola.calha, "boliche: torto cai na canaleta"); const int reta = joga(0.25f, 0, 6.f); const float fimReto = j.bola.b; joga(0.25f, 0, 6.f, -1.f); confere(j.bola.b < fimReto - 0.05f, "boliche: o efeito puxa a bola", double(reta));
    // basquete: a força do meio da faixa verde cai; muito fraca ou muito forte, não
    const auto arremessa = [&](float forca, float lado) { j.cestas = 0; j.resta = 30; j.aroX = 0; j.voando.fill(false); j.arremessar(lado, forca); for (int i = 0; i < 240 * 3; ++i) j.passoBasquete(1.f / 240.f); return j.cestas; }; float lo = 0, hi = 0; for (float f = 4.4f; f < 7.f; f += 0.02f) if (arremessa(f, 0)) { if (lo == 0) lo = f; hi = f; }
    confere(arremessa(B::FORCA_BOA, 0) == 1 && !arremessa(4.6f, 0) && !arremessa(B::FORCA_BOA, 1), "basquete: a força boa cai, a fraca e a torta não", B::FORCA_BOA); std::printf("  cai de %.2f a %.2f m/s\n", double(lo), double(hi));
    j.encher(); int pel = 0; for (bool q : j.gha) pel += q; confere(pel >= 8, "pelúcias na máquina", pel); j.fichas = 7; j.partidas = 2; j.recordeBoliche = 88; const std::string g = j.salvo(); static B k; k.abrir(g); confere(k.fichas == 7 && k.partidas == 2 && k.recordeBoliche == 88, "fichas e recorde no jogo salvo");
  }
  { const auto e = [&](const char *dia) { const int i = Festas::daData(d, dia); return i < 0 ? std::string("-") : d.festas[std::size_t(i)].id; }; confere(e("12-01") == "natal" && e("12-31") == "natal" && e("01-01") == "uva" && e("02-29") == "uva" && e("06-15") == "junina" && e("07-31") == "junina" && e("03-01") == "-" && e("08-10") == "-" && e("") == "-", "festas nas datas certas", double(d.festas.size())); }
  std::printf("%s\n", falhas ? "REPROVADO" : "APROVADO"); return falhas ? 1 : 0;
}
