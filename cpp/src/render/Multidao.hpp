#pragma once
#include <array>
#include "raylib.h"
#include "render/Fog.hpp"
/**
 * PESSOAS DA RUA: vários modelos diferentes (homens, mulheres, idosos, jovens, roupas e peles variadas), montados no
 * Blender por script (tools/blender/pessoas.py) sobre o corpo humano do MakeHuman (CC0). Lista: public/models/pessoas/pessoas.txt.
 *  - Cada pessoa tem duas malhas: perto (rosto, dedos, cabelo) e longe (~1.200 triângulos); troca pela distância a `olho`.
 *  - Animação NA GPU: um esqueleto de 19 ossos por gênero (anim_h.glb, anim_m.glb). Por pessoa, o quadro calcula só 19 matrizes
 *    (UpdateModelAnimation) e o shader do mundo deforma a malha (Fog::VS, uSkin). Nada de reenviar vértices
 *    por quadro, como o Nathan faz na CPU — muito mais barato, sobretudo no celular e no navegador.
 *  - Uma malha por modelo, compartilhada por todas as pessoas daquele modelo (um draw call por pessoa).
 *  - Mesmo programa de shader do mundo (luz, sombra do sol, névoa): a Multidao só usa outra tabela de "locs", com os
 *    atributos de osso ligados (ver Fog::State::locBone*).
 *  - Sem alocação no laço: modelos, animações e tabelas são carregados uma vez.
 */
class Multidao {
public:
  static constexpr int MAX_TIPOS = 60;
  static constexpr int FIXO = 1 << 20; // variante FIXO + k = exatamente o modelo k
  /** Jeito de segurar um objeto: posição dos braços por cima do clipe (só andando ou parado). SOMBRINHA é o guarda-chuva. */
  enum Pega : int { NADA, NA_BOLSA /* tirando ou guardando o guarda-chuva */, PROTEGE /* mão por cima da cabeça, sem guarda-chuva */, SOMBRINHA, DUAS_MAOS, APOIO, GUIA, EMPURRA, TOCAR, PESO, PESOS,
    MAOS_JUNTAS /* daqui em diante valem também para quem está sentado */, MAOS_ALTAS, MAO_ALTA, MICROFONE, PALMAS, TECLAS, BAQUETAS, REMAR, N_PEGAS };
  float largura = 1;        // da próxima pessoa desenhada: mais magra ou mais cheia (volta a 1 sozinho)
  int pega = NADA;          // da próxima pessoa desenhada (volta a NADA sozinho)
  bool montaria = false;    // a próxima pessoa PILOTANDO está a cavalo: pernas abertas dos lados da sela e sem capacete (volta a falso sozinho)
  float pedala = -1;        // rad: a próxima pessoa PILOTANDO está numa bicicleta com a pedivela neste giro: pernas nos pedais e sem capacete (volta a -1 sozinho)
  float chute = -1;         // 0..1: a próxima pessoa desenhada está dando um chute com a direita (volta a -1 sozinho)
  float remada = 0;         // REMAR: 1 = braços esticados à frente, -1 = remo puxado até o corpo
  float estica = -1;        // 0..1: a próxima pessoa estende a mão direita para pegar ou entregar algo na altura do balcão e recolhe (volta a -1 sozinho)
  float cabisbaixo = 0;     // rad: a próxima pessoa olha para baixo (oração) ou para o alto (negativo)
  /** Da próxima pessoa: 0 = roupa e andar do modelo; outro número = cores de roupa e jeito de andar próprios, sempre iguais para o mesmo número. Dois com o mesmo rosto não parecem a mesma pessoa. */
  unsigned jeito = 0;
  bool joelhos = false;     // a próxima pessoa está ajoelhada (com o clipe PARADO)
  bool trabalhando = false; // com DUAS_MAOS ou TOCAR: os braços se mexem (varrer, dedilhar)
  enum Clipe : int { PARADO, ANDAR, CORRER, ACENAR, SENTAR, APONTAR, COMEMORAR, EMPURRAR, PULAR, TORCER,
                     CONVERSAR, TELEFONE, LIGACAO, OLHAR, ESPERA, VIRAR, CAIR, POUSAR, ENTRAR, REAGIR, FUGIR, DEITAR, DIRIGIR, PILOTAR,
                     AGACHAR, AGACHADO, LUTAR, LEVANTAR, N_CLIPES };
  /** Duração (s) de cada clipe no pacote: `fase = t / duracao(c)` toca na velocidade certa. */
  static float duracao(Clipe c) { constexpr float D[N_CLIPES] = {3.2f, 1.f, 0.67f, 1.6f, 3.2f, 2.4f, 0.8f, 1.33f, 1.2f, 1.2f, 4.f, 4.f, 4.5f, 5.f, 5.f, 0.8f, 0.9f, 0.45f, 1.f, 1.f, 0.67f, 1.1f, 1.f, 3.f, 3.f, 1.f, 1.2f, 2.2f}; return D[c]; }
  /** Clipe que toca uma vez e para no fim (os outros repetem). */
  static bool umaVez(Clipe c) { return c == POUSAR || c == ENTRAR || c == REAGIR || c == DEITAR || c == DIRIGIR || c == LEVANTAR; }
  /** Metros por ciclo de ANDAR/CORRER/FUGIR/AGACHADO, medidos no próprio clipe: fase += metros / passada() e o pé não desliza. */
  float passada(int tipo, Clipe c) const { return tipo < 0 || tipo >= n ? 1.4f : passo[mulher[tipo]][c] * escala[tipo]; }
  /** Clipe pelo nome do pacote ("apontar", "torcer"…); PARADO se não existir. */
  static Clipe clipePorNome(const char *nome);
  /** Modelo pelo nome do arquivo sem extensão ("marta"); -1 se não veio no pacote. */
  int indice(const char *nome) const;

  /** Carrega os modelos listados em `pasta`/pessoas.txt (linhas "arquivo.glb h|m"). */
  bool load(const char *pasta, const Fog::State &fog);
  /** O shader do mundo foi trocado (Fog::variante): copia de novo a tabela de locais. */
  void religar();
  void unload();
  bool pronto() const { return n > 0; }
  int tipos() const { return n; }
  /** Modelo para uma "variante" qualquer (inteiro estável por pessoa); genero: -1 qualquer, 0 homem, 1 mulher. */
  int tipo(int variante, int genero = -1) const; // só figurantes: os personagens da história (nome próprio) não se repetem na rua

  Vector3 olho{};           // câmera do quadro (quem desenha atualiza)
  float detalheAte = 13.f;  // m: até aqui, a malha de perto
  float chuva = 0;          // 0..1: com chuva, parte dos pedestres abre o guarda-chuva
  /** Liga a animação na GPU (uma vez antes de um grupo de desenhos) e desliga no fim. */
  void comecar() const;
  void fim() const;
  /**
   * Desenha uma pessoa com os pés em (x,y,z), virada para `yaw` (0 = olhando para +Z).
   * `fase` é a posição no clipe de 0 a 1 (repete). `id` (0..MAX_ID-1, fixo por pessoa) liga a memória de animação:
   * mistura suave na troca de clipe e cabeça que acompanha o jogador. -1 = sem memória (figurante).
   */
  void desenhar(int tipo, Clipe clipe, float fase, float x, float y, float z, float yaw, int id = -1, float inclina = 0);
  /** Quem foi desenhado de pé a poucos passos do jogador (`eu`) no último quadro: ele não atravessa ninguém, seja da rua, de loja, do Empório ou do lago. */
  struct Firme { float x, y, z; }; std::array<Firme, 24> firme{}; int nFirme = 0; Vector3 eu{1e9f, 0, 0};

  /** Onde ficou a junta `osso` da última pessoa desenhada, com a rotação dela, no mundo: para pendurar um objeto. */
  Matrix naJunta(int osso) const;
  /** Textura da roupa e da pele do modelo (Pintura troca a do André); nulo = sem modelo. */
  Texture2D *textura(int tipo);
  /** Palma da mão da última pessoa desenhada, no mundo. */
  Vector3 mao(bool direita) const;

  /** Pose que está na tela da pessoa `id`, em rotações do mundo (19 ossos): é dela que o corpo solto parte. false = nunca desenhada. */
  bool poseNaTela(int id, float yaw, Quaternion *rot) const;
  /**
   * Corpo solto pela física (ai/Corpos): `rotM` = rotação de cada osso no mundo, `quadril` no mundo. Guarda a pose na memória de `id` como se
   * a pessoa estivesse com os pés em (x,y,z) virada para `yaw`: o clipe seguinte (DEITAR, LEVANTAR) parte dela sem salto.
   */
  void desenharSolto(int tipo, const Quaternion *rotM, Vector3 quadril, float x, float y, float z, float yaw, int id);
  /** Onde fica quem está deitado de costas (fim de DEITAR) com este quadril e esta cabeça: pés em (x,z), virado para `yaw`. */
  void deitado(int tipo, const Quaternion *rotM, Vector3 quadril, float &x, float &z, float &yaw) const;

  /** Pessoa dentro de um veículo: o quadril fica em `base` (matriz do assento no mundo). Clipes DIRIGIR (fase = volante), PILOTAR e SENTAR. */
  void desenharNoBanco(int tipo, Clipe clipe, float fase, const Matrix &base, int id = -1);

  // ---- controlador de animação ----
  static constexpr int MAX_ID = 177; // de 128 a 139 são dos atores do cinema (ui/Cinema)
  enum Faixa : int { ID_PEDESTRE = 0, ID_ELENCO = 50, ID_JOGADOR = 70, ID_LIVRE = 71, ID_EMPORIO = 140, ID_DONO = 176 }; // quem usa quais ids
  static constexpr float MISTURA = 0.25f; // s: transição entre dois clipes
  /** Altura do relevo desenhado em (x,z): os pés se adaptam à ladeira (IK). Nulo = chão plano. */
  float (*chao)(void *, float, float) = nullptr; void *chaoUd = nullptr;
  /** Quanto a pessoa afunda na água em (x,z) com os pés na altura y (m; 0 = no seco). Fundo: quem anda passa a nadar. Nulo = sem água. */
  float (*agua)(void *, float, float, float) = nullptr; void *aguaUd = nullptr;
  Vector3 atencao{0, -1e6f, 0}; // cabeça do jogador: quem está perto olha para ela
  /** Apaga a memória de animação de todos (troca de cenário). */
  void esquecer() { for (Mem &m : mem) m = Mem{}; relogio = 0; }
  /** Uma vez por quadro, antes dos desenhos. */
  void quadro(float dt) { dtQuadro = dt; relogio += dt; }

  // ---- para os testes (tools/TesteAnimacao) ----
  static constexpr int OSSOS = 19;
  /** Matrizes da última pessoa desenhada com este modelo: repouso -> pose, no espaço do modelo. */
  const Matrix *ossos(int tipo) const { (void)tipo; return matrizes; }
  Vector3 junta(int tipo, int osso) const { return mod[tipo].skeleton.bindPose[osso].translation; }
  static int pai(int osso);
  static const char *nomeClipe(Clipe c);
  const Mesh &malha(int tipo) const { return mod[tipo].meshes[0]; }
  const Material &material(int tipo) const { return mod[tipo].materials[mod[tipo].meshMaterial[0]]; }
  float altura(int tipo) const { return escala[tipo]; }
  bool ehMulher(int tipo) const { return mulher[tipo]; }

private:
  static constexpr int N_MATRIZES = OSSOS + 4; // + os auxiliares da torção: braço e antebraço, esquerdo e direito (o shader tem 24)
  /** Memória de animação de uma pessoa: só ela usa. `vista` = pose que está na tela; `dif` = o que falta sumir da pose anterior. */
  struct Mem {
    Clipe c = PARADO; int tipo = -1, pega = 0; float guarda = -1; // guarda-chuva: 0 guardado, 0,45 fechado na mão, 1 aberto (-1 = ainda sem medida)
    float dura = MISTURA; // s da mistura em curso (mais longa ao sair do corpo solto)
    float rumo = 1e9f, tomba = 0; // direção do quadro anterior e inclinação lateral na curva
    float mist = 1, cabeca = 0, ik = -1, x = 1e9f, z = 0;
    float agua = -1 /* ainda sem medida */, nada = 0, braco = 0; // m dentro da água · 0 boiando, 1 nadando de frente · braçadas
    Quaternion vista[OSSOS], dif[OSSOS]; Vector3 vistaQuadril{}, difQuadril{};
  };
  Mem mem[MAX_ID]{};
  float dtQuadro = 0, relogio = 0;
  float passo[2][N_CLIPES]{}, chaoClipe[2][N_CLIPES]{};
  Quaternion rot[OSSOS]{}; Vector3 pos[OSSOS]{}; // pose em montagem (espaço do modelo)
  Matrix ultimo{}; // corpo -> mundo da última pessoa desenhada
  void andarProprio(unsigned j, Clipe c, float forca); // balanço, postura e requebro de cada um
  void gesticular(unsigned j, Clipe c, float fase); // conversa, espera, tropeço, queda e luta de cada um, por cima do clipe
  float curva(Mem *e, Clipe c, float yaw);              // quanto o corpo deita para dentro da curva (rad)
  void vestir(unsigned j, bool moca = false);                             // manda as cores da roupa para a placa
  bool vestido = false;
  void posarBracos(int pega, bool anda, float fase, int id);
  void nadar(float k, float corre, float fase, float fundo, float e);
  const Matrix *assento = nullptr; // desenho em andamento vem de desenharNoBanco
  Mesh capacete{}, guardaChuva{};
  static bool leva(int id) { return id >= ID_PEDESTRE && id < ID_ELENCO && (id * 7) % 10 < 6; } // quem saiu de casa com guarda-chuva
  bool molhando(int id) const { return chuva > 0.08f + 0.022f * float((id * 13) % 10); } // cada um abre no seu tempo, conforme a chuva aperta
  float abrir(Mem *e, int t, Clipe c, int id, float x, float z) const; // anda a fase do guarda-chuva
  void sombrinhaNaMao(float g, int id, const Matrix &corpo);
  Vector3 quadrilDeitado[2]{}; // fim do clipe DEITAR (homem, mulher)
  void enviar(int t, bool perto, const Matrix &corpo);
public:
  bool soPose = false; // teste dos ossos: calcula a pose e não manda a malha para a placa
private:
  Mesh fone{}; Material matFone{};
  void amostra(const ModelAnimation &a, float fase, Quaternion *r, Vector3 &quadril) const;
  void medirPassada(int g, Clipe c);
  void encadear(const Transform *repouso);
  void pesNoChao(const Transform *repouso, float x, float z, float yaw, float esc, float peso);
  static void limitar(const Transform *repouso, Quaternion *loc);
  void auxiliares(const Transform *repouso);
  static void dividirTorcao(Model &m);
  Matrix matrizes[N_MATRIZES]{}, deitadas[N_MATRIZES]{}; // da pessoa em desenho; `deitadas` só no OpenGL ES
  bool es = false;
  Model mod[MAX_TIPOS]{};
  bool mulher[MAX_TIPOS]{};
  float escala[MAX_TIPOS]{}; // altura da pessoa em relação ao corpo médio
  char nomes[MAX_TIPOS][24]{}; // nome do arquivo sem extensão
  int fig[MAX_TIPOS]{}, nFig = 0; // índices dos figurantes (multidao_*.glb)
  int n = 0;
  ModelAnimation *anims[2]{}; // [0] homem, [1] mulher
  int animCount[2]{};
  int clipe[2][N_CLIPES]{};   // índice em anims de cada clipe
  Shader skin{};            // mesmo programa do mundo, locs com os ossos
  int *locsSkin = nullptr;
  const Fog::State *fog = nullptr;
};
