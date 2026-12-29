// TESTE DAS CIDADES GERADAS (atj --teste-viagem): só a conta, sem janela e sem internet. Cada receita da lista precisa ser coerente e repetível.
// Com um id (atj --teste-viagem porto-alegre), só aquela cidade.
#include "map/MapConfig.hpp"
#include "viagem/TravelManager.hpp"
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
int testeViagem(const std::string &configuracao, const std::string &pastaCidades, const std::string &so) {
  int falhas = 0; const auto ok = [&](bool q, const char *n) { std::printf("  %-66s %s\n", n, q ? "ok" : "FALHOU"); falhas += !q; };
  TravelConfig cfg; ok(cfg.carregar(configuracao) && !cfg.cidades.empty(), "viagem.json tem cidades"); ok(cfg.primeiraGratis && cfg.primeiraIdaEVolta && cfg.primeiraQualquerCidade && cfg.primeiraTraslado, "1a viagem: gratis, ida e volta, qualquer cidade, com traslado");
  const Projection p(MapConfig::INICIO_LON, MapConfig::INICIO_LAT);
  for (const std::string &id : cfg.cidades) { if (!so.empty() && so != id) continue;
    CityRecipe r; std::string erro; std::printf("%s\n", id.c_str()); if (!r.carregar(pastaCidades + "/" + id + ".json", &erro)) { std::printf("  %s\n", erro.c_str()); ++falhas; continue; }
    CityGenerator a(p, r), b(p, r), c(p, r, r.seed + 1); a.gerarTudo(); b.gerarTudo(); c.gerarTudo(); const auto &q = a.relatorio();
    std::printf("  %d ruas (%.0f km), %d predios, %d lugares\n", q.ruas, double(q.km), q.predios, q.lugares); for (const auto &f : q.faltas) std::printf("  falta: %s\n", f.c_str());
    ok(a.impressao() == b.impressao(), "mesma cidade e semente: resultado igual"); ok(a.impressao() != c.impressao(), "outra semente: resultado diferente"); ok(c.relatorio().ok, "outra semente tambem e coerente");
    ok(q.componentes == 1, "toda rua se liga ao acesso do aeroporto"); ok(!q.naRua, "nenhum predio sobre rua"); ok(!q.naAgua, "nenhum predio sobre a agua"); ok(!q.noAeroporto, "nenhuma rua dentro do aeroporto"); ok(q.ok, "checagem do gerador");
    ok(r.bairros.size() >= 3 && r.marcos.size() >= 2, "3 bairros e 2 pontos marcantes ou mais");
    std::set<std::string> cats; int terminais = 0; for (const auto &l : a.lugares()) if (l.cat >= 0) { const std::string &k = a.texto(l.cat); cats.insert(k); terminais += k == "airport"; }
    for (const char *k : {"hospital", "police_station", "clothing_store", "hotel"}) ok(cats.count(k) > 0, k); ok(cats.count("restaurant") || cats.count("steakhouse") || cats.count("bakery"), "comida");
    ok(terminais == int(!r.aeroportos.empty()), "um aeroporto so, e nenhum nos bairros");
    for (const auto &ae : r.aeroportos) { // direção e proporção reais: a posição no jogo bate com a direção e a distância verdadeiras
      const float d = std::hypot(ae.tx, ae.tz), real = ae.distanciaKm * 1000.f * r.escala, g = std::atan2(ae.tx, -ae.tz) * RAD2DEG, dif = std::remainder(g - ae.direcao, 360.f);
      std::printf("  %s (%s): %.0f m a %.0f graus; na escala da cidade deveria ser %.0f m a %.0f graus%s\n", ae.nome.c_str(), ae.codigo.c_str(), double(d), double(g), double(real), double(ae.direcao), ae.confirmado ? "" : " [NAO CONFIRMADO]");
      ok(std::fabs(dif) < 12.f && std::fabs(d - real) < real * 0.15f, "aeroporto na direcao e na distancia certas"); }
  }
  { // passagem, preço, primeira viagem grátis, desistência e jogo salvo
    TravelManager t; t.carregar(configuracao, pastaCidades); const int a = t.acharId("porto-alegre"), b = t.acharId("toquio"); std::printf("passagem: Porto Alegre R$ %.0f e Toquio R$ %.0f depois da primeira\n", double(t.config.precoBase + t.config.precoPorKm * t.km(a)), double(t.config.precoBase + t.config.precoPorKm * t.km(b)));
    const auto espera = [&] { while (!t.destinoPronto()) t.passo(); }; ok(t.preco(a) <= 0 && t.preco(b) <= 0, "1a ida gratis para qualquer cidade"); t.comprar(a); ok(t.salvo() == "-,0,0,porto-alegre", "passagem no salvo"); t.embarcou(p, 0); ok(t.salvo() == "-,0,0,porto-alegre", "no meio do voo vale o de antes"); (void)t.cancelou(); ok(t.preco(b) <= 0 && t.bilhete() == TravelManager::NENHUMA, "voo cancelado: a gratuidade volta");
    while (!t.liberar()) {} t.comprar(a); t.embarcou(p, 0); espera(); t.chegou(); ok(t.aqui() == a && t.preco(TravelManager::JUNDIAI) <= 0, "a volta da 1a viagem e gratis"); const std::string s = t.salvo(); TravelManager u; u.carregar(configuracao, pastaCidades); u.abrir(s); ok(u.aqui() == a && u.salvo() == s && u.preco(TravelManager::JUNDIAI) <= 0, "reabrir o jogo: mesma cidade e volta gratis");
    t.comprar(TravelManager::JUNDIAI); t.embarcou(p, 0); ok(t.destinoPronto(), "Jundiai esta sempre pronta"); t.chegou(); while (!t.liberar()) {} ok(!t.cidade(), "cidade fora da memoria"); ok(t.preco(a) > 0 && t.preco(b) > t.preco(a), "a 2a viagem e cobrada, e mais longe custa mais");
    t.comprar(b); t.embarcou(p, t.preco(b)); ok(t.pagoNoVoo() > 0 && t.cancelou() > 0, "desistencia devolve o dinheiro"); u.abrir("lixo"); ok(u.aqui() == TravelManager::JUNDIAI, "salvo de antes das viagens: Jundiai"); while (!t.liberar()) {}
  }
  std::printf("%s\n", falhas ? "REPROVADO" : "APROVADO"); return falhas != 0;
}
