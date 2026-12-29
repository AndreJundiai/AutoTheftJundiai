// atj --teste-cinema: os filmes do cinema (cpp/data/cinema) sem janela: roteiro válido, cenas que somam a duração, toda fala gravada e cabendo no tempo.
// atj --filme <id> <pasta> [s,s,...]: a sala de edição. Projeta o filme fora do jogo e guarda uma imagem de cada instante (sem lista: o meio de cada fala de três em três).
#include "game/SalaCinema.hpp"
#include "ui/Cinema.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <thread>

int testeCinema(const char *endereco) {
  int falhas = 0; const auto confere = [&](bool certo, const std::string &o, double v = 0) { std::printf("%s %s (%.1f)\n", certo ? "  ok  " : "FALHOU", o.c_str(), v); falhas += !certo; };
  const std::string pasta = ATJ_MISSOES "/cinema/"; DadosCinema d; std::string erro; confere(d.carregar(pasta + "cartaz.json", &erro), erro.empty() ? "cartaz.json" : erro, double(d.versao)); std::set<std::string> vistos;
  for (const auto &c : d.cartaz) { if (!vistos.insert(c.roteiro).second) continue;
    Cinema::Filme f; erro.clear(); if (!Cinema::ler(pasta, c.roteiro, f, &erro)) { confere(false, erro); continue; }
    float soma = 0; int falas = 0, mudas = 0, atropela = 0, atores = 0, ausente = 0; std::size_t longa = 0; Voz voz; confere(voz.carregar(pasta + c.roteiro + ".bin"), c.roteiro + ": vozes", voz.gravacoes());
    for (const auto &q : f.cenas) { soma += q.dura; float livre = 0; std::set<int> em; for (const auto &a : q.atos) { if (a.tipo == Cinema::Ato::POE) em.insert(a.quem); if (a.tipo == Cinema::Ato::SOME) em.erase(a.quem); if (a.tipo != Cinema::Ato::FALA) continue; ++falas; if (a.quem >= 0) ausente += !em.count(a.quem); longa = std::max(longa, a.texto.size()); const Voz::Jeito j = a.quem < 0 ? Voz::Jeito{f.vozNarra, f.tomNarra} : Voz::Jeito{f.figuras[std::size_t(a.quem)].voz, f.figuras[std::size_t(a.quem)].tom}; const float s = voz.duracao(a.texto.c_str(), j); mudas += s <= 0; atropela += a.em < livre || std::fabs(s - a.s) > 0.1f; livre = a.em + a.s; } }
    for (const auto &g : f.figuras) atores += g.objeto < 0;
    confere(std::fabs(soma - f.duracao) < 0.1f, c.roteiro + ": cenas somam a duração", soma); confere(mudas == 0 && falas > 20, c.roteiro + ": toda fala tem voz", falas); confere(atropela == 0, c.roteiro + ": nenhuma fala em cima da outra", atropela); confere(ausente == 0, c.roteiro + ": só fala quem está em cena", ausente); confere(longa < 190, c.roteiro + ": legenda cabe na tela (letras)", double(longa)); confere(atores <= Cinema::ATORES, c.roteiro + ": atores", atores);
  }
  { // cartaz: os dois cinemas com filme, datas, arquivo estragado, jogo salvo antigo e nada do mundo real nos textos
    for (std::size_t q = 0; q < 2; ++q) { int n = 0; for (const auto &c : d.cartaz) n += c.em[q] && DadosCinema::emCartaz(c, "2027-01-04"); confere(n >= 2 && n <= 8, "filmes em cartaz em cada cinema", n); }
    DadosCinema::Filme x; x.de = "2027-01-01"; x.ate = "2027-01-31"; confere(DadosCinema::emCartaz(x, "2027-01-01") && DadosCinema::emCartaz(x, "2027-01-31") && !DadosCinema::emCartaz(x, "2026-12-31") && !DadosCinema::emCartaz(x, "2027-02-01"), "de e ate valem, com as pontas");
    DadosCinema r = d; confere(!r.ler("{\"versao\": 9") && !r.ler("{\"versao\": 9}") && r.versao == d.versao && r.cartaz.size() == d.cartaz.size(), "cartaz estragado não troca o bom"); confere(!Cinema::nomeValido("../x") && !Cinema::nomeValido("") && Cinema::nomeValido("areia"), "nome de roteiro não sai da pasta");
    SalaCinema s; s.dados = d; s.abrir("1,30.50,1,120.0,1,vizinhadores"); confere(s.bilhete.ativo && s.bilhete.pos == 120.f && s.vistos.size() == 1 && s.vistos[0] == "plantao", "jogo salvo antigo abre"); s.vistos.push_back("areia"); SalaCinema t; t.dados = d; t.abrir(s.salvo()); confere(t.bilhete.roteiro == "plantao" && t.vistos == s.vistos, "ingresso e filmes vistos ficam no jogo salvo");
    std::string tudo; const auto junta = [&](const std::string &a) { std::ifstream f(pasta + a); tudo.append(std::istreambuf_iterator<char>(f), {}); }; junta("cartaz.json"); junta("cenarios.json"); for (const auto &v : vistos) junta(v + ".json");
    for (const char *m : {"Vingadores", "Duna", "Farofeiros", "Encantadas", "Jogos Vorazes", "Noite Infeliz", "Marvel", "Disney", "Arrakis", "Cinépolis", "Moviecom", "Multiplan", "Vizinhadores", "Marmiteiros", "Enfarinhadas", "Vorazes"}) if (tudo.find(m) != std::string::npos) confere(false, std::string("nome real no filme: ") + m);
  }
  if (endereco) { // atj --teste-cinema <endereço>: cartaz e filme que chegam pela rede (ATJ_CARTAZ aponta para o mesmo lugar)
    SalaCinema s; s.lerCartaz(pasta, false); const int antes = s.dados.versao; s.buscarCartaz(); bool trocou = false; for (int k = 0; k < 100 && !trocou; ++k) { trocou = s.trocarCartaz(); std::this_thread::sleep_for(std::chrono::milliseconds(50)); }
    confere(trocou && s.dados.versao > antes, "cartaz mais novo chega pela rede", s.dados.versao); SalaCinema g; g.lerCartaz(pasta, true); confere(g.dados.versao == s.dados.versao, "sem rede, vale o último baixado", g.dados.versao);
  }
  std::printf("%s\n", falhas ? "REPROVADO" : "APROVADO"); return falhas ? 1 : 0;
}

int projetarFilme(const char *id, const char *saida, const char *quando) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN); SetTraceLogLevel(LOG_WARNING); InitWindow(640, 360, "cinema"); const Fog::State fog = Fog::load(SKYBLUE, 0.f); auto md = std::make_unique<Multidao>(); if (!md->load(ATJ_ASSETS "/models/pessoas", fog)) return 1;
  const Hud::Fontes fontes = Hud::load(ATJ_MISSOES "/fonts/Inter-SemiBold.otf", ATJ_MISSOES "/fonts/Inter-Bold.otf"); Cinema c; c.criar(md.get(), fog.sh, ATJ_MISSOES "/cinema/"); c.preparar(id, std::getenv("ATJ_LINHAS") ? std::atoi(std::getenv("ATJ_LINHAS")) : 360);
  std::vector<float> ts; if (quando) for (const char *p = quando; *p;) { char *f; ts.push_back(std::strtof(p, &f)); p = *f ? f + 1 : f; if (p == f && !*f) break; }
  for (int k = 0; k < 3000 && c.fase == Cinema::CARREGANDO; ++k) { c.update(0, {}, {0, 0, 1}); WaitTime(0.01); } if (c.fase != Cinema::PRONTO) { std::printf("o filme não abriu\n"); return 1; }
  if (ts.empty()) { int n = 0; for (const auto &q : c.filme().cenas) for (const auto &a : q.atos) if (a.tipo == Cinema::Ato::FALA && n++ % 3 == 0) ts.push_back(q.ini + a.em + a.s * 0.5f); }
  double gasto = 0; for (const float s : ts) { c.parar(); c.comecar(std::max(0.05f, s - 0.4f), false); for (int k = 0; k < 13; ++k) { c.update(0.0333f, {}, {0, 0, 1}, true); BeginDrawing(); const double a = GetTime(); c.quadro(0.0333f, fog, fontes); gasto += GetTime() - a; EndDrawing(); }
    if (const Texture2D *t = c.imagem()) { Image im = LoadImageFromTexture(*t); ImageFlipVertical(&im); ImageFormat(&im, PIXELFORMAT_UNCOMPRESSED_R8G8B8); ExportImage(im, TextFormat("%s/filme-%04d.png", saida, int(s))); UnloadImage(im); } }
  std::printf("%d imagens, %.1f ms por quadro\n", int(ts.size()), gasto * 1000.0 / double(std::max<std::size_t>(1, ts.size()) * 13)); c.descarregar(); CloseWindow(); return 0;
}
