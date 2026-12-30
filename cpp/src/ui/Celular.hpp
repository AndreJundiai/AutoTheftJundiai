#pragma once
#include "raylib.h"
#include "render/Hud.hpp"
#include <array>
#include <string>
#include <vector>
class RoadGraph; class Traffic;
/**
 * CELULAR DO PERSONAGEM: mapa/GPS, contatos, banco, câmera, mensagens, emergência e agenda. Só tela e escolha: o jogo (main) entrega os dados do
 * quadro em `Dados` e executa a `Acao` que volta. As linhas são montadas a cada quadro em vetor fixo; nada aloca com o jogo rodando.
 */
class Celular {
public:
  enum Tela : int { INICIO, MAPA, CONTATOS, BANCO, CAMERA, MENSAGENS, EMERGENCIA, AGENDA, NEGOCIOS, IMOVEIS, TRABALHOS, CORRIDA, EVOLUCAO, N_TELAS, CLAUDIO /* só o ícone: abre o notebook */ };
  enum Acao : int { NADA, FECHOU, GPS /* valor: destino */, GPS_CASA /* valor: qual anúncio */, GPS_LUGAR /* valor: lugar do Guia */, GPS_LIMPA, GUIA, PAGAR /* valor: R$ */, FOTO, SELFIE, BAIXAR, AMBULANCIA, POLICIA, LIGAR /* valor: contato */, NEGOCIO /* valor: qual; compra ou recolhe */, CARRO /* a garagem extra traz o carro */, TRABALHO /* valor: qual começa; -1 encerra */, PEDIR_CARRO /* valor: destino */, LARGAR_CARRO /* cancela, ou desce antes */, NOTEBOOK /* profissão de programador */, ABRIR /* valor: tela (tratado aqui) */ };
  enum Faz : int { CONVERSA, TAXI, GUINCHO };
  struct Destino { const char *nome; float x, z, preco = 0; /* R$ da corrida */ };
  static constexpr int DESTINOS = 14, MAX_NEGOCIOS = 8, MAX_CASAS = 10, MAX_TRABALHOS = 8;
  struct Casa { const char *rua = "", *bairro = "", *situacao = ""; int m2 = 0, quartos = 0; char venda[24] = "", aluguel[24] = ""; float x = 0, z = 0; };
  struct Negocio { const char *nome = "", *falta = "" /* missão que libera; "" = liberado */; float preco = 0, renda = 0, caixa = 0; bool dono = false; };
  struct Trabalho { const char *nome = "", *falta = "" /* missão que libera; "" = liberado */; char texto[120] = "", marca[28] = ""; };
  struct Dados {
    std::array<int, 5> evolucao{}; const char *corpo = "";
    struct Cachos { const char *nome = ""; int guia = -1, faltam = 0; }; std::array<Cachos, 24> cachos{}; int nCachos = 0, totalCachos = 0; // coleção (game/Colecao)
    int nQuedas = 0, prediosCaidos = 0, sepultados = 0; float prejuizoQuedas = 0; // game/Quedas
    float dinheiro = 0, divida = 0, hospital = 0, vida = 100, hora = 12; int dia = 1, procurado = 0;
    const char *missao = "", *objetivo = "", *passagem = "", *voo = "", *culto[3] = {"", "", ""}, *proximoCulto = "", *casa = ""; bool cenaEmergencia = false;
    std::array<Negocio, MAX_NEGOCIOS> negocio{}; int nNegocios = 0, diasGuardados = 0; bool temGaragem = false;
    std::array<Casa, MAX_CASAS> anuncio{}; int nAnuncios = 0; const char *dataAnuncio = "";
    std::array<Trabalho, MAX_TRABALHOS> trabalho{}; int nTrabalhos = 0, trabalhando = -1; const char *linhaTrabalho = "", *linhaCorrida = "" /* "" = nenhuma */, *programador = ""; bool naCorrida = false;
    std::array<Destino, DESTINOS> destino{}; int nDestinos = 0; bool gps = false; const char *gpsNome = "";
    const RoadGraph *ruas = nullptr; const Traffic *transito = nullptr; float x = 0, z = 0, camera = 0, rumo = 0, mx = 0, mz = 0; bool temMarca = false; float t = 0;
  };
  struct Contato { std::string nome, sub; int faz = CONVERSA; float preco = 0; std::vector<std::string> falas; int vez = 0; };
  bool carregar(const std::string &json);
  void descarregar() { if (miniatura.id) UnloadTexture(miniatura); miniatura = {}; }
  bool aberto = false; int tela = INICIO, naoLidas = 0, fotos = 0; float precoAmbulancia = 60, espera190 = 60; std::vector<Contato> contatos; Texture2D miniatura{};
  void abrir(int t = INICIO) { aberto = true; ir(t); apertou = false; }
  /** Volta uma tela; na inicial, fecha. */
  void voltar() { if (tela == INICIO) aberto = false; else ir(INICIO); }
  /** Mensagem nova (a mais velha sai). */
  void receber(const char *de, const char *txt, int dia, float hora);
  /** Olha os dados do quadro (aberto ou fechado) e escreve o que mudou: dívida, passagem, missão e extrato do banco. */
  void observar(const Dados &d, float dt);
  void montar(const Dados &d);
  Acao entrada(Vector2 m, bool aperta, bool segura, bool solta, int passo, bool ok, bool volta, int &valor);
  void desenhar(const Dados &d, const Hud::Fontes &f, float W, float H, bool celular);
  int linhas() const { return n; } // teste
  bool tem(int acao) const { for (int k = 0; k < n; ++k) if (lin[std::size_t(k)].acao == acao && lin[std::size_t(k)].ativo) return true; return false; }
private:
  static constexpr int MAX = 40, MSG = 10, EXT = 6;
  struct Linha { int acao = 0, valor = 0; bool ativo = true; Color c{}; char a[72] = "", b[220] = "", d[28] = ""; Rectangle r{}; float h = 0; };
  std::array<Linha, MAX> lin{}; int n = 0, foco = -1; float rola = 0, rola0 = 0, y0 = 0, arrasto = 0, alto = 0, visivel = 1; bool apertou = false; Rectangle corpo{}, rVolta{}, rFecha{}, area{};
  struct Msg { char de[28] = "", txt[200] = ""; int dia = 0, min = 0; bool nova = false; }; std::array<Msg, MSG> msg{}; int nMsg = 0;
  struct Mov { float v = 0; int dia = 0, min = 0; }; std::array<Mov, EXT> mov{}; int nMov = 0; float antesD = -1, somaMov = 0, tMov = 0, antesDiv = -1; char antesPas[48] = "", antesMis[72] = ""; bool viuPas = false;
  void ir(int t) { tela = t; rola = 0; foco = -1; if (t == MENSAGENS) naoLidas = 0; }
  void linha(int acao, int valor, const char *a, const char *b = "", const char *d = "", Color c = {52, 60, 76, 255}, bool ativo = true);
};
