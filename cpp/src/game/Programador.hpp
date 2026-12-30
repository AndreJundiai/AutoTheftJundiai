#pragma once
#include "raylib.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <vector>
#include "game/Assistente.hpp"
#include "game/Aprendizado.hpp"
#include "game/Multiverso.hpp"
/**
 * PROFISSÃO DE PROGRAMADOR: no notebook, o André escreve prompts para o Craudinho Códi (personagem do jogo). Dois usos:
 *  - ENCOMENDA: o cliente conta o que quer com as palavras dele; o prompt precisa traduzir isso. Faltou coisa, o cliente recusa ou paga menos; dá para
 *    corrigir com outro prompt. Pedir para testar evita o erro que aparece depois da entrega. Serviço bem feito sobe de nível e paga melhor.
 *  - PROJETO LIVRE: a cena pedida roda no simulador do notebook (ui/Simulador). O Craudinho programa: não faz nada aparecer na cidade.
 * APRENDER: cada página entregue vira experiência (game/Aprendizado); acabadas as encomendas escritas à mão, os clientes são sorteados do gosto escondido do ramo.
 * CONVERSA (game/Assistente), MULTIVERSO (game/Multiverso) e a evolução dele, do estágio até a singularidade.
 * Ele trabalha à vista: lê, planeja, faz por partes dizendo quanto falta, testa, acha o próprio erro, corrige e avisa o que não testou.
 * Tudo por palavras-chave de data/claudio.json: nada vai para a internet. Só lógica: a tela é ui/Notebook e quem executa é o jogo. `update` não aloca.
 */
class Programador {
public:
  enum Tela : int { FECHADO, INICIO, ENCOMENDA, CRIAR, PENSANDO, RESPOSTA, CONVERSA, MUNDOS, APRENDI, FINAL /* singularidade */ };
  enum Evento : int { NADA, ENTREGOU /* `ganho` reais e `horas` de serviço */, CRIOU /* `criar` */, PERGUNTOU /* o jogo chama `conversar` com o retrato da partida */ };
  enum Criacao : int { RAMPA, BLOCO, TORRE, BOLA, LETREIRO, ROBO, PALCO, DISCO, FOGOS, ESTATUA, FONTE, CHUVA, SOL, LIMPAR, N_CRIACOES };
  struct Palavra { std::string id, texto, grupo; std::vector<std::string> chaves; };
  struct Ramo { std::string id, nome; std::vector<std::string> clientes; std::array<float, Aprendizado::PALAVRAS> gosta{}; };
  struct Encomenda { int ramo = 0; std::string cliente, pedido; float paga = 0; unsigned long long precisa = 0; };
  struct Valor { std::string texto; float v = 0; Color c{}; std::vector<std::string> chaves; };
  struct Nivel { std::string nome; int pontos = 0; float ganho = 1; };
  struct Pedido { int tipo = 0, quantos = 1; Color cor{47, 111, 224, 255}; bool temCor = false; float tam = 1; char texto[20] = "RESENHA"; };
  struct Conversa { std::vector<std::string> chaves; std::string resposta; };
  struct Linha { char t[660] = ""; Color c{}; };
  static constexpr int MAX_LINHAS = 40, MAX_PROMPT = 220, MAX_TENTATIVAS = 3;
  bool carregar(const std::string &arquivo);
  /** `hoje`: dia do jogo; os mundos simulados viveram o tempo em que o notebook ficou fechado. */ void abrir(int hoje = 0); void inicio(); void fechar() { tela = FECHADO; }
  bool aberto() const { return tela != FECHADO; }
  void encomenda(); void criarLivre(); /** Vai para a encomenda `i` da lista (teste). */ void encomendaDe(int i) { vez = std::max(0, i); encomenda(); }
  /** Outra encomenda, sem perder a vez de ninguém. */ void outra() { ++vez; sortear(); encomenda(); }
  void conversarTela(); void mundosTela(); void aprendiTela();
  /** Responde à pergunta que está em `pergunta`. */ void conversar(const Assistente::Mundo &m);
  /** Liga ou desliga uma regra no mundo aberto. */ void mudarRegra(int r);
  void escrever(const char *t); void palavra(const char *t); void apagar(bool tudo);
  void enviar();
  /** Entrega o que o Craudinho fez (só com a resposta na tela e pelo menos metade do pedido atendido). */
  bool podeEntregar() const { return tela == RESPOSTA && emEncomenda && nTem * 2 >= nPrecisa; }
  bool podeCorrigir() const { return tela == RESPOSTA && (!emEncomenda || (tentativa < MAX_TENTATIVAS && (nTem < nPrecisa || !testou))); }
  void corrigir(); void entregar();
  Evento update(float dt);
  /** Quanto do trabalho já foi feito (0..1) e quantos segundos faltam. */ float progresso() const { return tela == PENSANDO ? std::min(1.f, t / pensa) : 1.f; }
  float falta() const { return std::max(0.f, pensa - t); }
  /** Alguma palavra daquele grupo já reconhecida nesta encomenda (id do claudio.json). */ bool pediu(const char *id) const;
  /** O simulador conta como ficou a cena. */
  void responder(const char *t, bool certo);
  int nivel() const; float valorCheio() const; /** Segundos na tela da singularidade. */ float noFinal() const { return tDia; }
  /** O que o prompt escrito pede para o mundo; falso se não reconheceu nada. */
  bool entender(const char *t, Pedido &p) const;
  /** Palavras do pedido reconhecidas no texto (um bit por palavra). */ unsigned long long achar(const char *t) const;
  std::string salvo() const; void abrirSalvo(const std::string &s);
  Aprendizado mem; Multiverso mv; Assistente as; std::vector<Ramo> ramos; std::vector<std::string> nomePalavra, nomeRamo; int mundo = 0; bool experimentar = false; char aviso[260] = "", pergunta[MAX_PROMPT] = "";
  int tela = FECHADO, pontos = 0, projetos = 0, nLinhas = 0, tentativa = 0, nPrecisa = 0, nTem = 0; bool emEncomenda = false, testou = false, falou = false /* só conversou: não há o que mostrar */; float ganho = 0, horas = 1; char prompt[MAX_PROMPT] = ""; Pedido criar; int nCriar = 0;
  std::array<Linha, MAX_LINHAS> linhas{}; std::vector<Palavra> palavras, criacoes; std::vector<Encomenda> encomendas; std::vector<Conversa> conversas; std::vector<Valor> cores, tamanhos, quantidades; std::vector<Nivel> niveis;
  const Encomenda *atual() const { return encomendas.empty() ? nullptr : vez < int(encomendas.size()) ? &encomendas[std::size_t(vez)] : &gerada; }
private:
  int vez = 0, passo = 0, diaVisto = 0, nDesc = 0; float tDia = 0, folga = 0; static constexpr int DESC = 4; char desc[DESC][Aprendizado::TAM]{}; std::vector<std::string> falas, comuns; Encomenda gerada; float t = 0, bonusTeste = 0.2f, semTeste = 0.75f, desconto = 0.1f, pensa = 3.6f; unsigned long long tem = 0; Evento guardado = NADA;
  template <class... A> void diz(Color c, const char *f, A... a) { if constexpr (sizeof...(A) == 0) por(c, f); else { char b[660]; std::snprintf(b, sizeof b, f, a...); por(c, b); } }
  void sortear(); void visitar(); void cresceu(); void desconhecidas(const char *t);
  void por(Color c, const char *txt); void responderEncomenda(); void etapa(int k); const char *conversa(const char *txt) const;
};
