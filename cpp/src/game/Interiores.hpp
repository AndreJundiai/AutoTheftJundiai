#pragma once
#include "world/Interiores.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string>

class Streamer;
class Peds;
class Multidao;
class NamedNpcs;

/**
 * Vida dentro dos PRÉDIOS EXPLORÁVEIS (o prédio, os móveis e a colisão vêm prontos do mapa: world/Interiores).
 *
 * - Clientes: cada interior perto do jogador ganha gente nas vagas montadas com ele (na fila, sentada comendo,
 *   andando entre as gôndolas), animada pela hora do jogo — sem estado por pessoa, nada aloca.
 * - Atendente: o NPC com nome do lugar (game/NamedNpcs) fica atrás do balcão; sem NPC, um atendente genérico.
 * - Ação: na frente do balcão (ou do caixa eletrônico) aparece "[E] comprar…" com o preço de interiores.json;
 *   comprar desconta o dinheiro e recupera a vida (ou saca dinheiro, com tempo de espera).
 */
class Interiores {
public:
  static constexpr float RAIO_ACAO = 1.6f; // distância do ponto da ação em que o E vale
  /** Lê os tipos de interiores.json (fora do laço). */
  bool carregar(const std::string &caminho, bool fraco) { return cat.carregar(caminho, fraco); }
  const CatalogoInteriores &catalogo() const { return cat; }
  /** A cada quadro: escolhe os interiores perto do jogador (até K) e em qual ele está. */
  void update(float dt, float px, float pz, const Streamer &mapa);
  float hora = 12; // hora do jogo (movimento das lojas)
  /** Clientes e atendente genérico dos interiores ativos (só com a câmera perto). */
  void draw(const Peds &peds, const Material &mat, const NamedNpcs &npcs, Vector3 cam) const;
  /** Texto da ação disponível onde o jogador está (ou nullptr). Buffer interno (válido até a próxima chamada). */
  const char *dica(float px, float pz) const;
  /** Faz a ação (E). Mexe no dinheiro e na vida; escreve a mensagem em `msg`. Devolve true se fez algo. */
  bool usar(float px, float pz, float &dinheiro, float &vida, char *msg, std::size_t cap);
  /** Quem está atrás do balcão: o NPC com nome (índice em NamedNpcs) ou -1 = o atendente genérico, de aparência `varianteAtende`. */
  static int quemAtende(const InteriorInfo &in, const NamedNpcs &npcs);
  static int varianteAtende(const InteriorInfo &in) { return int(in.semente % 24u); }
  /** Efeito da última ação que o jogo precisa cumprir (conserto, descanso, garagem) e o lugar da última ação; quem lê, limpa com `pedidoFeito`. */
  TipoInterior::Efeito pedido = TipoInterior::NADA; const InteriorInfo *onde = nullptr; float pago = 0, serviu = 0; // serviu: comida da última ação (game/Fome)
  void pedidoFeito() { pedido = TipoInterior::NADA; onde = nullptr; }
  /** O lugar em que o jogador está (vale só neste quadro). */ const InteriorInfo *atual() const { return dentro; }
  /** Quantos clientes há agora, e como está cada um (posição pela hora do jogo). `ciclo`: passos do andar. */
  int presentes(const InteriorInfo &in) const; struct Cliente { float x = 0, z = 0, yaw = 0, ciclo = 0; bool anda = false; }; Cliente cliente(const InteriorInfo &in, int i) const;
  /** Quem está no lugar do jogador abaixa e o balcão liga para a polícia (game/Convivio). */ void assustar(float seg) { if (dentro) { if (assustado != dentro->semente) atraso = 0; assustado = dentro->semente; susto = seg; } } float susto = 0;
  /** Nome do lugar em que o jogador está (ou nullptr). */
  const char *dentroDe() const { return dentro ? dentro->nome.c_str() : nullptr; }
  /** Tipo (nome genérico: "Farmácia") do lugar em que o jogador está; nullptr se nenhum ou se é a casa ou a garagem dele (o nome já diz tudo). */
  const char *tipoDentro() const { return dentro && !cat.tipos[std::size_t(dentro->tipo)].propria ? cat.tipos[std::size_t(dentro->tipo)].nome.c_str() : nullptr; }
  Vector2 minhas[2]{}; // portas da casa e da garagem do jogador (0,0 = ainda não carregou), para o minimapa
  int carregados() const { return nCarregados; }

private:
  static constexpr int K = 4;          // interiores com gente ao mesmo tempo
  static constexpr float RAIO = 45.f;  // distância do jogador ao prédio para ter gente dentro
  int acaoDe(float px, float pz) const;
  CatalogoInteriores cat;
  const InteriorInfo *ativo[K]{};
  int nAtivos = 0, nCarregados = 0;
  const InteriorInfo *dentro = nullptr;
  float t = 0, atraso = 0; std::uint32_t assustado = 0, lugarDele = 0; // atraso: quanto o relógio dos clientes assustados parou
  std::array<float, InteriorInfo::MAX_VAGAS> olha{}; float jx = 0, jz = 0; // quanto cada cliente deste lugar já virou para o jogador
  // tempo de espera por lugar (saque): semente do interior → hora em que libera
  struct Espera { std::uint32_t sem = 0; float ate = 0; };
  Espera espera[16]{};
  mutable char buf[160]{};
};
