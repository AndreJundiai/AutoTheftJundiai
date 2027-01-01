#include "core/Dinheiro.hpp"
#include "world/DadosShopping.hpp"
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
constexpr const char *TIPOS[DadosShopping::N_TIPOS] = {"mercado", "farmacia", "moveis", "roupa", "servico", "doce", "esporte", "lanche", "restaurante", "academia", "cinema", "boliche", "joia", "escada", "fliperama", "galeria", "livraria", "barbearia", "karaoke", "massagem", "foto", "sinuca", "danca"};
constexpr const char *ATIVIDADES[DadosShopping::N_ATIVIDADES] = {"senta", "corre", "canta", "danca", "joga", "posa", "pesos"};
constexpr const char *FALAS[DadosShopping::N_FALAS] = {"publico", "guarda", "aviso", "acompanha", "expulsa", "limpeza", "som", "cancela", "fura", "lava", "perfume", "alarme", "manobrista"};
constexpr const char *IDS[2] = {"jundiai-shopping", "maxi-shopping"}; // os mesmos de src/map/LugaresJundiai.json
bool cor(const std::string &h, Color &c) { unsigned v = 0; if (h.size() != 7 || h[0] != '#' || std::sscanf(h.c_str() + 1, "%6x", &v) != 1) return false; c = {(unsigned char)(v >> 16), (unsigned char)(v >> 8 & 255), (unsigned char)(v & 255), 255}; return true; }
}

bool DadosShopping::carregar(const std::string &arquivo, std::string *erro) {
  const auto falha = [&](const std::string &m) { if (erro) *erro = m; TraceLog(LOG_WARNING, "RJ: shoppings.json: %s", m.c_str()); return false; };
  std::ifstream f(arquivo); if (!f) return falha("arquivo ausente");
  const auto j = nlohmann::json::parse(f, nullptr, false); if (j.is_discarded()) return falha("erro de escrita");
  try {
    const auto &h = j.at("horario"); horario = {h.value("abre", 10.f), h.value("fecha", 22.f), h.value("abre_domingo", 14.f), h.value("fecha_domingo", 20.f), h.value("comida_abre", 11.f), h.value("comida_fecha", 22.f)};
    const auto &r = j.at("regras"); regras = {r.value("correr_segundos", 4.f), r.value("aviso_some", 40.f), r.value("expulso_horas", 24.f), r.value("comer_segundos", 5.f), r.value("espera_min", 5.f), r.value("espera_max", 9.f), r.value("estrelas_barram", 2), r.value("raspadinha_por_dia", 1)};
    const auto &p = j.at("publico"); publico.minimo = p.value("minimo", 8); publico.maximo = p.value("maximo", 30); publico.sabado = p.value("sabado", 1.25f); publico.horas = p.at("horas").get<std::vector<float>>(); if (publico.horas.empty()) return falha("publico.horas vazio");
    for (int k = 0; k < N_FALAS; ++k) { falas[std::size_t(k)] = j.at("falas").at(FALAS[k]).get<std::vector<std::string>>(); if (falas[std::size_t(k)].empty()) return falha(std::string("falas vazias: ") + FALAS[k]); }
    for (int k = 0; k < N_ATIVIDADES; ++k) if (plateia[std::size_t(k)] = j.at("plateia").at(ATIVIDADES[k]).get<std::vector<std::string>>(); plateia[std::size_t(k)].empty()) return falha(std::string("plateia vazia: ") + ATIVIDADES[k]);
    if (quadros = j.at("quadros").get<std::vector<std::string>>(); quadros.empty()) return falha("quadros vazio");
    { const auto &b = j.at("brincadeiras"); Brincadeiras &o = brincadeiras; o.boliche = b.value("boliche_brinde", 70); o.basquete = b.value("basquete_brinde", 20); o.basqueteSegundos = b.value("basquete_segundos", 30.f); o.garraSegundos = b.value("garra_segundos", 20.f); o.garraFirme = b.value("garra_firme", 0.45f);
      for (const auto &[n, l] : {std::pair<const char *, std::vector<std::string> *>{"pelucias", &o.pelucias}, {"strike", &o.strike}, {"spare", &o.spare}, {"canaleta", &o.canaleta}, {"cesta", &o.cesta}}) { *l = b.at(n).get<std::vector<std::string>>(); if (l->empty()) return falha(std::string("brincadeiras vazias: ") + n); } if (o.basqueteSegundos < 5 || o.garraSegundos < 5) return falha("brincadeiras: tempo curto demais"); }
    festas.clear(); for (const auto &x : j.at("festas")) { Festa &o = festas.emplace_back(); o.id = x.at("id"); o.de = x.at("de"); o.ate = x.at("ate"); o.titulo = x.at("titulo"); o.dica = "[E] " + x.at("dica").get<std::string>(); o.quem = x.at("quem"); o.modelo = x.at("modelo"); o.ganha = x.at("ganha"); o.falas = x.at("falas").get<std::vector<std::string>>(); o.vida = x.value("vida", 0.f); o.presente = x.value("presente", 0); if (o.de.size() != 5 || o.ate.size() != 5 || o.de > o.ate || o.falas.empty()) return falha("festa com data ou falas erradas: " + o.id); }
    for (const auto &s : j.at("shoppings")) {
      const std::string id = s.at("id"); int q = -1; for (int k = 0; k < 2; ++k) if (id == IDS[k]) q = k; if (q < 0) return falha("shopping desconhecido: " + id);
      Centro &c = centro[std::size_t(q)]; c = {}; c.id = id; c.nome = s.at("nome"); c.frase = s.value("frase", "");
      if (s.contains("patio")) { const auto &t = s["patio"]; PatioDados &e = c.patio; e.tem = true; const auto tar = [&](const char *n) { const auto &x = t.at(n); return Tarifa{x.at("valor"), x.value("ate_horas", 0.f), x.value("hora_a_mais", 0.f), x.value("gratis_minutos", 20.f)}; };
        e.carro = tar("carro"); e.moto = tar("moto"); e.perdido = t.value("tiquete_perdido", 50.f); e.saida = t.value("saida_minutos", 15.f); e.saidaReal = t.value("saida_segundos_reais", 90.f); e.almoco = t.value("almoco_gratis", 0.f); e.lavagem = t.value("lavagem", 25.f); e.lavaNome = t.value("lava_rapido", "Lava-rápido"); e.coberto = t.value("coberto", false); e.manobrista = t.value("manobrista", 0.f); e.andar = t.value("andar", "G1"); if (e.carro.valor <= 0 || e.moto.valor <= 0 || e.saidaReal < 90.f) return falha("patio: preco ou tempo invalido em " + id); }
      for (const auto &a : s.at("andares")) {
        Andar &an = c.andares.emplace_back(); an.nome = a.at("nome"); an.letreiro = a.value("entrada", a.value("praca", "")); std::array<bool, VAGAS> usada{};
        for (const auto &l : a.at("lojas")) {
          Loja &o = an.lojas.emplace_back(); o.id = l.at("id"); o.nome = l.at("nome"); o.fala = l.value("fala", ""); o.provoca = l.value("provoca", ""); o.simbolo = l.value("simbolo", ""); o.vaga = l.at("vaga"); o.aberta = l.value("aberta", false); o.bip = l.value("bip", false); o.dica = "[E] " + o.nome;
          if (o.vaga < 0 || o.vaga >= VAGAS || usada[std::size_t(o.vaga)]) return falha("vaga repetida ou invalida: " + o.id); usada[std::size_t(o.vaga)] = true;
          const std::string t = l.at("tipo"); o.tipo = -1; for (int k = 0; k < N_TIPOS; ++k) if (t == TIPOS[k]) o.tipo = k; if (o.tipo < 0) return falha("tipo desconhecido em " + o.id);
          if (!cor(l.at("cor"), o.cor) || !cor(l.at("cor2"), o.cor2)) return falha("cor invalida em " + o.id);
          if (l.contains("itens")) for (const auto &i : l["itens"]) { Item &t2 = o.itens.emplace_back(); t2.nome = i.at("nome"); t2.mimo = i.value("mimo", ""); { char b[96]; std::snprintf(b, sizeof b, "%s  %s", t2.nome.c_str(), Hud::reais(i.at("preco").get<double>())); t2.cartaz = b; } t2.preco = i.at("preco"); t2.vida = i.value("vida", 0.f); t2.rapido = i.value("rapido", 0.f); t2.presente = i.value("presente", 0); t2.fichas = i.value("fichas", 0); t2.partidas = i.value("partidas", 0); t2.roupa = i.value("roupa", false); t2.coroa = i.value("coroa", false); t2.montar = i.value("montar", false); t2.raspadinha = i.value("raspadinha", false); t2.perfume = i.value("perfume", 0.f); t2.alarme = i.value("alarme", false); t2.divide = i.value("divide", false); t2.treino = i.value("treino", 0); t2.tempo = i.value("tempo", 0.f); if (t2.tempo > 0) { const std::string z = i.at("faz"); t2.faz = -1; for (int k = 0; k < N_ATIVIDADES; ++k) if (z == ATIVIDADES[k]) t2.faz = k; if (t2.faz < 0 || t2.tempo > 40.f) return falha("atividade errada em " + o.id); } if (t2.preco < 0) return falha("preco negativo em " + o.id); }
          if (l.contains("montar")) { if (l["montar"].size() != 3) return falha("montar precisa de 3 escolhas em " + o.id); for (std::size_t k = 0; k < 3; ++k) o.montar[k] = l["montar"][k].get<std::vector<std::string>>(); }
          if (o.aberta && o.tipo != ESCADA && o.tipo != GALERIA && o.tipo != CINEMA /* vende por data/cinema/cartaz.json */ && (o.itens.empty() || o.itens.size() > 7 || o.fala.empty())) return falha("loja aberta precisa de fala e de 1 a 7 itens: " + o.id);
          for (const Item &i : o.itens) if (i.montar && o.montar[2].empty()) return falha("faltam as escolhas de " + o.id);
        }
      }
    }
  } catch (const nlohmann::json::exception &e) { return falha(e.what()); }
  return true;
}
