#pragma once
#include "raylib.h"
#include <array>
#include <string>
#include <vector>
/**
 * DADOS DOS SHOPPINGS (data/shoppings.json): andares, lojas, produtos, preços, horários e falas. Lidos uma vez no começo; durante o jogo só se lê.
 * Quem desenha é world/PlantaShopping; quem conduz é game/CentroCompras.
 */
struct DadosShopping {
  enum Tipo : int { MERCADO, FARMACIA, MOVEIS, ROUPA, SERVICO, DOCE, ESPORTE, LANCHE, RESTAURANTE, ACADEMIA, CINEMA, BOLICHE, JOIA, ESCADA /* a loja é a escada da garagem */, FLIPERAMA, GALERIA /* a loja é a passagem para a ala nova */, LIVRARIA, BARBEARIA, KARAOKE, MASSAGEM, FOTO, SINUCA, DANCA, N_TIPOS };
  static constexpr int POR_ALA = 12, VAGAS = 2 * POR_ALA; // por andar, em cada ala: 0 a 5 no fundo, 6 a 8 na frente à esquerda, 9 a 11 na frente à direita; de 12 em diante, a ala nova
  struct Item { int treino = 0; /* academia: 1 fôlego, 2 força (game/Evolucao) */ std::string nome, mimo, cartaz /* nome e preço, para o painel da loja */; float preco = 0, vida = 0, rapido = 0, perfume = 0 /* min do jogo */; float tempo = 0 /* s que a atividade dura (0 = é uma compra) */; int faz = 0 /* Atividade */; int presente = 0, fichas = 0 /* do Quentura Park */, partidas = 0 /* de boliche */; bool roupa = false, coroa = false, montar = false, raspadinha = false, alarme = false, divide = false; };
  enum Atividade : int { SENTA, CORRE, CANTA, DANCA_, JOGA, POSA, PESOS, N_ATIVIDADES }; // o que o jogador faz com o corpo enquanto ela dura
  struct Loja { std::string id, nome, fala, provoca, simbolo, dica; int tipo = SERVICO, vaga = 0; Color cor = WHITE, cor2 = WHITE; bool aberta = false, bip = false /* fila com bip antes da mesa */; std::vector<Item> itens; std::array<std::vector<std::string>, 3> montar;
    bool comida() const { return tipo == LANCHE || tipo == RESTAURANTE; } };
  struct Andar { std::string nome, letreiro; std::vector<Loja> lojas; };
  /** Pátio: preço fixo até `ate` horas e `hora` por hora a mais; tempos em minutos do jogo, menos `saidaReal` (s de verdade depois de pagar). */
  struct Tarifa { float valor = 18, ate = 0, hora = 0, gratis = 20; }; struct PatioDados { bool tem = false; Tarifa carro, moto; float perdido = 50, saida = 15, saidaReal = 90, almoco = 60, lavagem = 25, manobrista = 0; bool coberto = false; /* garagem embaixo do prédio */ std::string lavaNome, andar; };
  struct Centro { std::string id, nome, frase; PatioDados patio; std::vector<Andar> andares; struct Cartaz { std::string nome, genero; }; std::array<Cartaz, 3> filmes; /* cartazes acesos no saguão do cinema (game/SalaCinema escreve antes de o mapa montar) */ bool ok() const { return !andares.empty(); } };
  std::array<std::vector<std::string>, N_ATIVIDADES> plateia; /* recados de quem assiste */ std::vector<std::string> quadros; // legendas da galeria
  std::array<Centro, 2> centro; // na ordem de Shopping::Qual (JundiAQUI, Míni)
  struct Horario { float abre = 10, fecha = 22, abreDom = 14, fechaDom = 20, comidaAbre = 11, comidaFecha = 22; } horario;
  struct Regras { float correr = 4, some = 40, expulso = 24, comer = 5, esperaMin = 5, esperaMax = 9; int estrelas = 2, raspadinha = 1; } regras;
  struct Publico { int minimo = 8, maximo = 30; float sabado = 1.25f; std::vector<float> horas; } publico; // `horas`: movimento de 0 a 1, a partir da hora em que abre
  /** Brincadeiras (game/Brincadeiras): pontos para ganhar um brinde e recados. */
  struct Brincadeiras { int boliche = 70, basquete = 20; float basqueteSegundos = 30, garraSegundos = 20, garraFirme = 0.45f /* chance de a garra segurar no pior encaixe */; std::vector<std::string> pelucias, strike, spare, canaleta, cesta; } brincadeiras;
  /** Decoração por data (game/Festas). `de` e `ate`: "MM-DD" do calendário de verdade. */
  struct Festa { std::string id, de, ate, titulo, dica, quem, modelo, ganha; std::vector<std::string> falas; float vida = 0; int presente = 0; }; std::vector<Festa> festas;
  enum Fala : int { F_PUBLICO, F_GUARDA, F_AVISO, F_ACOMPANHA, F_EXPULSA, F_LIMPEZA, F_SOM, F_CANCELA, F_FURA, F_LAVA, F_PERFUME, F_ALARME, F_MANOBRISTA, N_FALAS };
  std::array<std::vector<std::string>, N_FALAS> falas;
  /** false = arquivo ausente ou com erro; `erro` diz qual. */
  bool carregar(const std::string &arquivo, std::string *erro = nullptr);
};
