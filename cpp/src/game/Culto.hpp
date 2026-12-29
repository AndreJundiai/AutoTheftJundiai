#pragma once
#include "audio/Tocador.hpp"
#include "core/Entrada.hpp"
#include "game/Ambientes.hpp"
#include "game/Parede.hpp"
#include "game/CarModels.hpp"
#include "render/Hud.hpp"
#include "world/Moldura.hpp"
#include <array>
#include <string>
#include <vector>
class PlacesIndex;
/**
 * IGREJA VIVA: onde fica (o La Torre do mapa; se o mapa não tiver, um prédio perto do começo do jogo), os cultos pelo relógio do jogo, quem chega,
 * a banda, o telão e o que o jogador faz lá dentro (sentar, orar, louvar e ofertar, sempre por escolha). Nome, horários e falas: data/igreja.json.
 * Lá dentro não existe violência (vale para todo ambiente fechado) e na entrada ela fica desligada: `paz()`.
 */
class Culto {
public:
  enum Etapa : int { FECHADO, CHEGADA, LOUVOR, ORACAO, PALAVRA, SAIDA };
  enum Dono : int { P_OFERTA = 4 };
  static constexpr int PORTA = 6, DE_FORA = 8; static constexpr float PAZ = 13.f, RECUO = 6.f; // vaga em Portas, gente na calçada, raio de paz (m)
  bool carregar(const std::string &json, const std::string &somPasta);
  void criar(const Shader &mundo, Multidao *m); void descarregar();
  const std::string &nome() const { return nm; } const std::string &aviso() const { return av; }
  const std::vector<std::string> &procurar() const { return busca; }
  Etapa etapa(int dia, float hora, float *resta = nullptr) const;
  /** "19h30 · Culto da Noite": o próximo (ou o de agora). */
  const char *proximo(int dia, float hora) const; void linhaHorario(int i, char *b, std::size_t n) const; int horarios() const { return int(cultos.size()); }
  /** Na rua, uma vez por segundo. */
  void achar(float px, float pz, float ancX, float ancZ, const PlacesIndex &idx, const Streamer &mapa, const RoadGraph &g, Physics &phys, Portas &portas);
  bool achou() const { return l.ok; } const Parede::Lugar &onde() const { return l; }
  /** Dentro da área de respeito, na entrada. */
  bool paz(float x, float z) const { const float dx = x - l.x, dz = z - l.z; return l.ok && dx * dx + dz * dz < PAZ * PAZ; }
  /** Calçada da entrada: carro não passa daqui para dentro. */
  bool semCarro(float x, float z) const { const float dx = x - l.x, dz = z - l.z, s = std::sin(l.yaw), c = std::cos(l.yaw); return l.ok && std::fabs(dx * c - dz * s) < 7.f && dx * s + dz * c < l.calcada + 0.8f && dx * s + dz * c > -2.f; }
  void rua(float dt, float px, float pz, int dia, float hora); void desenharRua(const Camera3D &cam, const Font &f, const Material &carro);
  // dentro
  void entrou(Vivo &v); void saiu(Vivo &v);
  /** A sala foi montada atrás da porta (chega a gente) ou desmontada (o som para). */ void montou(Vivo &v); void desmontou(Vivo &v);
  /** Moldura da sala: porta em (0, 0), v para dentro do prédio. */
  Moldura moldura() const { const float s = std::sin(l.yaw), c = std::cos(l.yaw); return {l.x, l.z, -c, s, -s, -c}; } float piso() const { return l.y + 0.05f; }
  float aberta = 0; // porta de vidro que corre: 0 fechada, 1 aberta
  bool acao(int a, Vivo &v); void escolha(int op, Vivo &v);
  void update(float dt, FrameInput &in, Vivo &v);
  void telao(float dt, const Hud::Fontes &f, const Vivo &v);
  const Texture2D *imagem() const { return &tela.texture; }
  bool ocupado() const { return gesto != 0; } int gestoDoJogador() const { return gesto; }
  bool fora = false; // jogador em outra cidade: esta igreja é de Jundiaí
  int lugarNoIndice = -1; // PlacesIndex::nomear(procurar())
  int golpesBarrados = 0, ofertado = 0, etapaAgora = FECHADO; float pressaTeste = 1;
  const Tocador &musica() const { return som; }
private:
  struct Horario { unsigned dias = 127; float ini = 0, fim = 0; std::string nome; };
  bool noDia(const Horario &h, int dia) const { return h.dias >> unsigned((dia - 1) % 7) & 1u; }
  void gestos(Vivo &v); void falar(Vivo &v, int et, float dt); void lotar(Vivo &v, int quantos); bool chamarFiel(Vivo &v, bool naPorta);
  std::string nm = "Igreja", local, av, pasta; std::vector<std::string> busca, letras; std::vector<Horario> cultos; std::array<std::vector<std::string>, 6> falas; std::vector<int> ofertas; float hChegada = 0.75f, kLouvor = 0.45f, kOracao = 0.2f;
  Parede::Lugar l; int tentativas = 0; float esperou = 0; bool procurou = false; JPH::BodyID corpos; Mesh fachada{}, folha{}; float tVolume = 0; Material mat{}; Multidao *md = nullptr;
  std::array<float, DE_FORA> fx{}, fz{}, fyaw{}, ff{}; std::array<int, DE_FORA> fm{}; std::array<bool, DE_FORA> fa{}; float tFora = 0; int nFora = 0; bool perto = false;
  RenderTexture2D tela{}; float tTela = 0; Tocador som, voz; int faixa = -1, gesto = 0, fala = 0, etapaAntes = -1; float tFala = 0, tChega = 0, tGesto = 0, tempo = 0; mutable char txt[96] = "";
};
