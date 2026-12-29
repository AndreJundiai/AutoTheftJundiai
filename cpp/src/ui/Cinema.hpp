#pragma once
#include "audio/Tocador.hpp"
#include "audio/Voz.hpp"
#include "raylib.h"
#include "render/Fog.hpp"
#include "render/Hud.hpp"
#include "render/Multidao.hpp"
#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>
/**
 * PROJETOR DO CINEMA: encena um filme ao vivo, como um teatro de bonecos com os personagens do jogo, e grava cada quadro numa textura (a tela da sala).
 * Nada é arquivo de vídeo: o filme é um roteiro (data/cinema/<id>.json, feito por tools/cinema/montar.py), as vozes dele (<id>.bin) e os cenários,
 * objetos e adereços de cenarios.json. Filme novo = só dados. O estado sai do tempo: dá para pausar, pular e voltar ao mesmo ponto.
 * Carrega numa thread quando o ingresso é comprado e só desenha enquanto alguém assiste; a cada quadro nada aloca (na troca de cena, só a música).
 */
class Cinema {
public:
  enum Fase : int { NADA, CARREGANDO, PRONTO, TRAILER, FILME, FIM, FALHOU };
  static constexpr int MAX_F = 24 /* figuras em cena */, ID_ATOR = 128, ATORES = 12 /* memórias de animação reservadas em Multidao */;
  static constexpr float SEM_Y = -99.f;
  struct Ato { enum Tipo : std::uint8_t { FALA, POE, VAI, FAZ, VIRA, SOME, SOM, TREME, RISO, LETREIRO, CAMERA };
    Tipo tipo = FALA; bool corre = false, move = false; int quem = -1, clipe = 0, som = -1; float em = 0, s = 0, x = 0, y = SEM_Y /* m acima do chão; SEM_Y = a altura não muda */, z = 0, yaw = 0; std::array<float, 6> de{}, ate{}; std::string texto; };
  struct Cena { std::string nome, musica; float ini = 0, dura = 0; int cenario = 0; Color luz = WHITE; std::vector<Ato> atos; };
  struct Figura { std::string id, nome, modelo; char voz = 's'; float tom = 1; int objeto = -1 /* -1: pessoa */, tipo = -1; std::vector<std::pair<int, Color>> aderecos; };
  struct Filme { std::string id, titulo, genero, creditos; float duracao = 0; char vozNarra = 's'; float tomNarra = 1; std::vector<Figura> figuras; std::vector<Cena> cenas; };
  struct Trailer { std::string titulo; std::vector<std::string> frases; };
  /** Lê e confere o roteiro. `erro` diz o que está errado. */
  /** `cenas`: pasta de cenarios.json, quando o filme veio da internet (vazia = a mesma). */
  static bool ler(const std::string &pasta, const std::string &id, Filme &f, std::string *erro = nullptr, const std::string &cenas = {});
  /** Onde fica, na internet, a pasta do cinema publicada com o jogo (GitHub Pages); no navegador, ao lado da página. */
  static std::string endereco(); /** Nome de roteiro aceito: só letras, números, - e _ (vira nome de arquivo). */ static bool nomeValido(const std::string &id);

  void criar(Multidao *md, const Shader &mundo, const std::string &pasta); void descarregar();
  std::vector<Trailer> trailers;
  /** Começa a carregar numa thread; `linhas`: altura da imagem. */
  void preparar(const std::string &id, int linhas); void soltar();
  bool comecar(float de, bool comTrailer); void parar();
  /** Uma vez por quadro. `ouvido` e `tela`: de onde vem o som. */
  void update(float dt, Vector3 ouvido, Vector3 tela, bool mudo = false);
  /** Refaz a imagem, fora de BeginMode3D. Mexe na luz e na câmera do shader do mundo: quem chama as devolve. true = desenhou. */
  bool quadro(float dt, const Fog::State &fog, const Hud::Fontes &fontes);
  const Texture2D *imagem() const { return (fase == TRAILER || fase == FILME) && tela.id ? &tela.texture : nullptr; }
  /** Fala na tela agora ("" = ninguém) e quem fala. */
  const char *legenda(const char **nome = nullptr) const;
  int fase = NADA; float t = 0 /* s de filme */, vel = 1 /* teste: filme acelerado */;
  float voltaPara() const; // ponto de onde retomar: o começo da fala que estava tocando
  const Filme &filme() const { return f; } const char *cena() const { return nCena >= 0 && nCena < int(f.cenas.size()) ? f.cenas[std::size_t(nCena)].nome.c_str() : ""; }
  int risos = 0, falasDitas = 0, cenasVistas = 0; // contadores (quem está na sala reage ao riso; teste)
private:
  enum Efeito : int { E_PAPEL, E_SINO, E_MAQUINA, E_EXTINTOR, E_RISO1, E_RISO2, N_EFEITOS, E_TROVAO, E_BATIDA };
  struct Texto { std::string t; float x, y, z, tam; Color cor; };
  struct Cenario { std::string id; Color ceu0 = BLACK, ceu1 = BLACK; std::array<float, 6> geral{}; std::vector<Texto> textos; Mesh malha{}; };
  struct Caixa { float c[6]; Color cor; bool acesa; }; struct Osso { int osso; float d[6]; };
  struct Carga; std::shared_ptr<Carga> carga; std::thread fio; void subir();
  struct Boneco { bool ha = false, corre = false, anda = false; float x = 0, y = 0, z = 0, ax = 0, ay = 0, az = 0, yaw = 0, base = 0, fase = 0; int clipe = 0; float nasceu = 0; };
  struct Lente { Vector3 de{}, para{}, de1{}, para1{}; float dura = 0, t = 0; };
  Filme f; std::vector<Cenario> cenarios; std::vector<Mesh> objetos; std::vector<std::vector<Mesh>> vestes; std::vector<std::vector<int>> ossos; // uma malha por osso de cada adereço
  Multidao *md = nullptr; Material mat{}; std::string pasta, pedido; int linhas = 360; RenderTexture2D tela{}; Voz voz; Tocador musica; std::array<Sound, N_EFEITOS> som{}; bool temSom = false;
  std::array<Boneco, MAX_F> b{}; Lente lente{}; int nCena = -1, prox = 0, falando = -1 /* ato */, quem = -1, plano = 0; float tFala = 0, treme = 0, tTrailer = 0, sobra = 0, tMusica = 0, abafa = 1; int letreiro = -1; const char *tocando = "";
  void entrarNaCena(int n, bool calado); void fazer(const Ato &a, int i, bool calado); void mover(float dt); void enquadrar(int q); void tocar(int e, float v = 1); void quadroTrailer(const Hud::Fontes &fontes); float trailerDura() const;
};
