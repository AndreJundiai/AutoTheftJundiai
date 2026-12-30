#pragma once
#include <string>
#include <vector>
#include <nlohmann/json_fwd.hpp>
#include "game/Guia.hpp"
#include "game/Imoveis.hpp"
#include "game/Aprendizado.hpp"
#include "game/Multiverso.hpp"
#include "ui/Celular.hpp"
/**
 * CONVERSA COM O CRAUDINHO sobre o jogo: ele responde com os dados que o jogo já tem (lugares, casas, trabalhos, missão, dinheiro, mundos simulados), então
 * tudo que entrar no jogo ele passa a saber. Nas missões dá só pistas, cada vez mais claras se perguntarem de novo, e nunca a resposta. O que mexe na
 * partida (GPS, corrida, dívida, trabalho) ele propõe e só faz depois do "sim". Assunto de fora do jogo: ele diz que não conhece.
 */
class Assistente {
public:
  enum Acao : int { NADA, GPS /* alvo */, GPS_GUIA /* valor: lugar do guia */, CORRIDA /* alvo */, PAGAR /* valor: R$ */, TRABALHO /* valor */, TESTAR /* valor: mundo * 100 + regra */ };
  enum Assunto : int { MISSAO, CASAS, GANHAR, DIVIDA, NOVIDADES, LEVAR, ONDE, FOME, POLICIA, SAUDE, TEMPO, E_SE, ACONTECEU, MELHOR, APRENDEU, FASE, SALDO, LUGAR, PESSOA, N_ASSUNTOS };
  enum Fase : int { ESTAGIARIO, PROGRAMADOR, PROFESSOR, EXPLORADOR, SINGULARIDADE };
  /** O retrato da partida na hora da pergunta. */
  struct Mundo { const Celular::Dados *cel = nullptr; const Guia *guia = nullptr; const Imoveis *imoveis = nullptr; int missao = 0, missoes = 0; float distMissao = -1 /* m; -1 = sem luz no mapa */, dx = 0, dz = 0, fome = 100; bool chuva = false, viajando = false; };
  bool carregar(const nlohmann::json &j);
  /** Resposta em `fala`; se propôs algo, `proposta` espera o "sim". */ void perguntar(const char *txt, const Mundo &m, const Aprendizado &mem, Multiverso &mv, const std::vector<std::string> &palavras, const std::vector<std::string> &ramos);
  /** Fase do Craudinho, pelo que ele aprendeu nesta partida (nunca volta). */ void crescer(const Aprendizado &mem, const Multiverso &mv);
  /** O que falta para a próxima fase. */ void falta(const Aprendizado &mem, const Multiverso &mv, char *out, std::size_t cap) const;
  int quantosAssuntos() const;
  std::string salvo() const; void abrir(const char *s);
  char fala[640] = "", alvo[72] = ""; int acao = NADA /* confirmada: o jogo executa e zera */, proposta = NADA, valor = 0, fase = ESTAGIARIO, pistas = 0; unsigned assuntos = 0; bool entendeu = false;
  std::vector<std::string> perguntas, nomeFase, nomeDaFase;
private:
  struct Tema { int id = 0; std::vector<std::string> chaves; }; struct Pista { std::vector<std::string> chaves; std::vector<std::string> p; }; struct Gente { std::vector<std::string> chaves; std::string texto; };
  std::vector<Tema> temas; std::vector<Pista> dicas; std::vector<Gente> gente; std::vector<std::string> novidades; char objetivoAntes[200] = ""; int nivelPista = 0;
  void diz(const char *f, ...); void mais(const char *f, ...); void propoe(int a, int v, const char *nome); void pista(const Mundo &m);
  void lugar(const char *q, const Mundo &m, bool levar); int mundoCitado(const char *q, const Multiverso &mv) const;
};
