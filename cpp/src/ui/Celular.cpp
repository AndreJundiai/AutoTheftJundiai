#include "core/Dinheiro.hpp"
#include "ui/Celular.hpp"
#include "game/Evolucao.hpp"
#include "ui/Minimapa.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
constexpr Color FUNDO{18, 22, 30, 255}, VERDE{34, 116, 82, 255}, AZUL{44, 88, 150, 255}, VERM{168, 46, 46, 255}, CINZA{52, 60, 76, 255}, AMARELO{255, 212, 0, 255}, CLARO{226, 230, 236, 255}, FRACO{160, 168, 180, 255};
struct App { const char *nome; int tela; Color c; };
constexpr App APPS[] = {{"Mapa e GPS", Celular::MAPA, {40, 128, 96, 255}}, {"Contatos", Celular::CONTATOS, {60, 100, 176, 255}}, {"Banco", Celular::BANCO, {120, 84, 170, 255}}, {"Câmera", Celular::CAMERA, {86, 92, 104, 255}},
                        {"Mensagens", Celular::MENSAGENS, {36, 140, 150, 255}}, {"Emergência", Celular::EMERGENCIA, {178, 50, 50, 255}}, {"Agenda", Celular::AGENDA, {190, 120, 30, 255}}, {"Negócios", Celular::NEGOCIOS, {150, 62, 96, 255}}, {"Imóveis", Celular::IMOVEIS, {64, 122, 60, 255}}, {"Trabalhos", Celular::TRABALHOS, {176, 98, 34, 255}},
                        {"Ubora", Celular::CORRIDA, {22, 24, 28, 255}}, {"Craudinho Códi", Celular::CLAUDIO, {188, 104, 50, 255}}, {"Evolução", Celular::EVOLUCAO, {30, 120, 140, 255}}};
constexpr const char *NOMES[] = {"Celular", "Mapa e GPS", "Contatos", "Banco", "Câmera", "Mensagens", "Emergência", "Agenda", "Negócios", "Imóveis", "Trabalhos", "Ubora", "Evolução"};
/** Desenho de cada aplicativo, só com formas simples. */
void icone(int t, float x, float y, float s) {
  const Color w = WHITE;
  switch (t) {
  case Celular::MAPA: DrawCircleV({x, y - s * 0.12f}, s * 0.26f, w); Hud::tri({x - s * 0.24f, y}, {x + s * 0.24f, y}, {x, y + s * 0.42f}, w); DrawCircleV({x, y - s * 0.12f}, s * 0.1f, APPS[0].c); break;
  case Celular::CONTATOS: DrawCircleV({x, y - s * 0.16f}, s * 0.18f, w); DrawRectangleRounded({x - s * 0.3f, y + s * 0.08f, s * 0.6f, s * 0.3f}, 0.8f, 6, w); break;
  case Celular::BANCO: Hud::tri({x - s * 0.38f, y - s * 0.1f}, {x + s * 0.38f, y - s * 0.1f}, {x, y - s * 0.38f}, w); for (int k = -1; k <= 1; ++k) DrawRectangleRec({x + float(k) * s * 0.22f - s * 0.05f, y - s * 0.04f, s * 0.1f, s * 0.28f}, w); DrawRectangleRec({x - s * 0.36f, y + s * 0.27f, s * 0.72f, s * 0.09f}, w); break;
  case Celular::CAMERA: DrawRectangleRounded({x - s * 0.36f, y - s * 0.2f, s * 0.72f, s * 0.48f}, 0.3f, 6, w); DrawRectangleRec({x - s * 0.12f, y - s * 0.3f, s * 0.24f, s * 0.12f}, w); DrawCircleV({x, y + s * 0.04f}, s * 0.15f, APPS[3].c); break;
  case Celular::MENSAGENS: DrawRectangleRounded({x - s * 0.36f, y - s * 0.3f, s * 0.72f, s * 0.46f}, 0.4f, 6, w); Hud::tri({x - s * 0.2f, y + s * 0.12f}, {x + s * 0.04f, y + s * 0.12f}, {x - s * 0.2f, y + s * 0.36f}, w); break;
  case Celular::EMERGENCIA: DrawRectangleRec({x - s * 0.1f, y - s * 0.34f, s * 0.2f, s * 0.68f}, w); DrawRectangleRec({x - s * 0.34f, y - s * 0.1f, s * 0.68f, s * 0.2f}, w); break;
  case Celular::NEGOCIOS: DrawRectangleRec({x - s * 0.32f, y - s * 0.04f, s * 0.64f, s * 0.38f}, w); for (int k = 0; k < 4; ++k) DrawRectangleRounded({x - s * 0.38f + float(k) * s * 0.19f, y - s * 0.3f, s * 0.17f, s * 0.28f}, 0.5f, 6, k % 2 ? Color{255, 196, 210, 255} : w); DrawRectangleRec({x - s * 0.08f, y + s * 0.08f, s * 0.16f, s * 0.26f}, APPS[7].c); break; // toldo e porta
  case Celular::IMOVEIS: Hud::tri({x - s * 0.4f, y}, {x + s * 0.4f, y}, {x, y - s * 0.38f}, w); DrawRectangleRec({x - s * 0.27f, y - s * 0.02f, s * 0.54f, s * 0.36f}, w); DrawRectangleRec({x - s * 0.07f, y + s * 0.1f, s * 0.14f, s * 0.24f}, APPS[8].c); break; // casa
  case Celular::EVOLUCAO: for (int k = 0; k < 3; ++k) DrawRectangleRec({x - s * 0.3f + s * 0.22f * float(k), y + s * (0.12f - 0.18f * float(k)), s * 0.16f, s * (0.2f + 0.18f * float(k))}, w); break; // barras que sobem
  case Celular::TRABALHOS: DrawRectangleRounded({x - s * 0.36f, y - s * 0.14f, s * 0.72f, s * 0.46f}, 0.24f, 6, w); DrawRectangleRoundedLinesEx({x - s * 0.14f, y - s * 0.27f, s * 0.28f, s * 0.14f}, 0.4f, 6, s * 0.06f, w); DrawRectangleRec({x - s * 0.36f, y + s * 0.04f, s * 0.72f, s * 0.05f}, APPS[9].c); DrawRectangleRec({x - s * 0.06f, y, s * 0.12f, s * 0.13f}, APPS[9].c); break; // maleta
  case Celular::CLAUDIO: // notebook aberto com o sinal de "digite aqui"
    DrawRectangleRounded({x - s * 0.32f, y - s * 0.28f, s * 0.64f, s * 0.44f}, 0.14f, 6, w); DrawRectangleRec({x - s * 0.26f, y - s * 0.22f, s * 0.52f, s * 0.32f}, Color{24, 27, 36, 255}); DrawRectangleRounded({x - s * 0.40f, y + s * 0.19f, s * 0.80f, s * 0.09f}, 0.8f, 6, w);
    Hud::tri({x - s * 0.18f, y - s * 0.14f}, {x - s * 0.18f, y + s * 0.02f}, {x - s * 0.05f, y - s * 0.06f}, AMARELO); DrawRectangleRec({x + s * 0.01f, y, s * 0.17f, s * 0.045f}, AMARELO); break;
  case Celular::CORRIDA: // um carro de lado com a seta de "bora"
    DrawRectangleRounded({x - s * 0.38f, y + s * 0.02f, s * 0.76f, s * 0.2f}, 0.6f, 6, w); DrawRectangleRounded({x - s * 0.2f, y - s * 0.12f, s * 0.38f, s * 0.2f}, 0.6f, 6, w);
    for (int k = -1; k <= 1; k += 2) { DrawCircleV({x + float(k) * s * 0.2f, y + s * 0.23f}, s * 0.1f, AMARELO); DrawCircleV({x + float(k) * s * 0.2f, y + s * 0.23f}, s * 0.045f, w); }
    Hud::tri({x - s * 0.02f, y - s * 0.38f}, {x - s * 0.02f, y - s * 0.18f}, {x + s * 0.18f, y - s * 0.28f}, AMARELO); DrawRectangleRec({x - s * 0.2f, y - s * 0.31f, s * 0.2f, s * 0.06f}, AMARELO); break;
  default: DrawRectangleRounded({x - s * 0.32f, y - s * 0.28f, s * 0.64f, s * 0.6f}, 0.2f, 6, w); DrawRectangleRec({x - s * 0.32f, y - s * 0.14f, s * 0.64f, s * 0.05f}, APPS[6].c); for (int k = 0; k < 3; ++k) DrawRectangleRec({x - s * 0.22f + float(k) * s * 0.17f, y + s * 0.02f, s * 0.1f, s * 0.1f}, APPS[6].c); break;
  }
}
}

bool Celular::carregar(const std::string &arq) {
  std::ifstream f(arq); if (!f) return false;
  const auto j = nlohmann::json::parse(f, nullptr, false); if (j.is_discarded()) { TraceLog(LOG_WARNING, "RJ: celular.json com erro"); return false; }
  precoAmbulancia = j.value("ambulancia", precoAmbulancia); espera190 = j.value("chamada", espera190);
  if (j.contains("contatos")) for (const auto &c : j["contatos"]) {
    Contato q; q.nome = c.value("nome", ""); q.sub = c.value("sub", ""); q.preco = c.value("preco", 0.f); const std::string z = c.value("faz", "conversa"); q.faz = z == "taxi" ? TAXI : z == "guincho" ? GUINCHO : CONVERSA;
    if (c.contains("falas")) for (const auto &t : c["falas"]) q.falas.push_back(t.get<std::string>());
    if (!q.nome.empty() && !q.falas.empty() && contatos.size() < 12) contatos.push_back(q);
  }
  return !contatos.empty();
}

void Celular::receber(const char *de, const char *txt, int dia, float hora) {
  for (int k = MSG - 1; k > 0; --k) msg[std::size_t(k)] = msg[std::size_t(k - 1)];
  Msg &m = msg[0]; std::snprintf(m.de, sizeof m.de, "%s", de); std::snprintf(m.txt, sizeof m.txt, "%s", txt); m.dia = dia; m.min = int(hora * 60.f); m.nova = true;
  nMsg = std::min(MSG, nMsg + 1); if (!(aberto && tela == MENSAGENS)) naoLidas = std::min(9, naoLidas + 1);
}

void Celular::observar(const Dados &d, float dt) {
  char b[200];
  if (antesD < 0) { antesD = d.dinheiro; antesDiv = d.divida; std::snprintf(antesPas, sizeof antesPas, "%s", d.passagem); std::snprintf(antesMis, sizeof antesMis, "%s", d.missao); return; } // o que veio do jogo salvo não é novidade
  if (std::fabs(d.dinheiro - antesD) > 0.009f) { somaMov += d.dinheiro - antesD; antesD = d.dinheiro; tMov = 1.f; } // junta o que cai no mesmo segundo
  if (tMov > 0 && (tMov -= dt) <= 0 && std::fabs(somaMov) > 0.009f) { for (int k = EXT - 1; k > 0; --k) mov[std::size_t(k)] = mov[std::size_t(k - 1)]; mov[0] = {somaMov, d.dia, int(d.hora * 60.f)}; nMov = std::min(EXT, nMov + 1); somaMov = 0; }
  if (d.divida > antesDiv + 0.5f) { std::snprintf(b, sizeof b, "Sua dívida agora é de %s. Pague quando puder, pelo aplicativo Banco.", Hud::reais(d.divida)); receber("Banco do Bairro", b, d.dia, d.hora); }
  else if (antesDiv > 0.5f && d.divida < 0.01f) receber("Banco do Bairro", "Dívida quitada. Obrigado!", d.dia, d.hora);
  antesDiv = d.divida;
  if (std::strcmp(antesPas, d.passagem)) { std::snprintf(antesPas, sizeof antesPas, "%s", d.passagem); if (*d.passagem) { std::snprintf(b, sizeof b, "Passagem para %s confirmada. Passe pelo raio-X e siga para o portão.", d.passagem); receber("Aeroporto", b, d.dia, d.hora); } }
  if (std::strcmp(antesMis, d.missao)) { std::snprintf(antesMis, sizeof antesMis, "%s", d.missao); if (*d.missao) { std::snprintf(b, sizeof b, "Tenho um pedido para você: %s. Os detalhes estão na agenda.", d.missao); receber("Recado", b, d.dia, d.hora); } }
}

void Celular::linha(int acao, int valor, const char *a, const char *b, const char *d, Color c, bool ativo) {
  if (n >= MAX) return;
  Linha &l = lin[std::size_t(n++)]; l.acao = acao; l.valor = valor; l.c = c; l.ativo = ativo && acao != NADA;
  std::snprintf(l.a, sizeof l.a, "%s", a); std::snprintf(l.b, sizeof l.b, "%s", b); std::snprintf(l.d, sizeof l.d, "%s", d);
}

void Celular::montar(const Dados &d) {
  n = 0; char b[200], q[40];
  switch (tela) {
  case INICIO: for (const App &a : APPS) linha(a.tela == CLAUDIO ? NOTEBOOK : ABRIR, a.tela, a.nome, "", "", a.c); break;
  case MAPA:
    if (d.gps) { std::snprintf(b, sizeof b, "Rota marcada: %s", d.gpsNome); linha(GPS_LIMPA, 0, "Desligar o GPS", b, "", VERM); }
    for (int k = 0; k < d.nDestinos; ++k) { const Destino &o = d.destino[std::size_t(k)]; const float m = std::hypot(o.x - d.x, o.z - d.z); if (m < 1000) std::snprintf(q, sizeof q, "%.0f m", double(m)); else std::snprintf(q, sizeof q, "%.1f km", double(m) * 0.001); linha(GPS, k, o.nome, "", q, VERDE); }
    linha(GUIA, 0, "Todos os lugares", "Abre o Guia da cidade", "", AZUL); break;
  case CONTATOS:
    for (std::size_t k = 0; k < contatos.size(); ++k) { const Contato &c = contatos[k]; if (c.preco > 0) std::snprintf(q, sizeof q, "%s", Hud::reais(c.preco)); else q[0] = 0; linha(LIGAR, int(k), c.nome.c_str(), c.sub.c_str(), q, AZUL, d.dinheiro >= c.preco); } break;
  case BANCO:
    std::snprintf(q, sizeof q, "%s", Hud::reais(d.dinheiro)); linha(NADA, 0, "Saldo", "", q);
    std::snprintf(q, sizeof q, "%s", Hud::reais(d.divida)); linha(NADA, 0, "Dívida", d.divida > 0.009f ? "Multas e contas que faltou pagar. Sem juros." : "Nada em aberto", q);
    std::snprintf(q, sizeof q, "%s", Hud::reais(d.hospital)); linha(NADA, 0, "Conta do hospital", d.hospital > 0.009f ? "Já está dentro da dívida acima" : "Nada em aberto", q);
    if (d.nQuedas > 0) { std::snprintf(q, sizeof q, "%s", Hud::reais(d.prejuizoQuedas)); std::snprintf(b, sizeof b, "%d queda%s · %d prédio%s no chão · %d pessoa%s no cemitério", d.nQuedas, d.nQuedas > 1 ? "s" : "", d.prediosCaidos, d.prediosCaidos == 1 ? "" : "s", d.sepultados, d.sepultados == 1 ? "" : "s"); linha(NADA, 0, "Prejuízo das quedas", b, q); }
    if (d.divida > 0.009f) {
      const float tudo = std::min(d.divida, d.dinheiro); if (d.divida > 50.f) linha(PAGAR, 50, "Pagar R$ 50", "", "", VERDE, d.dinheiro >= 50.f);
      std::snprintf(b, sizeof b, d.dinheiro >= d.divida ? "Quitar tudo · %s" : "Pagar o que tenho · %s", Hud::reais(tudo)); linha(PAGAR, 1000000, b, "", "", VERDE, tudo > 0.009f);
    }
    for (int k = 0; k < nMov; ++k) { const Mov &m = mov[std::size_t(k)]; std::snprintf(b, sizeof b, "Dia %d, %02d:%02d", m.dia, m.min / 60 % 24, m.min % 60); std::snprintf(q, sizeof q, "%s %s", m.v > 0 ? "+" : "-", Hud::reais(float(std::fabs(m.v)))); linha(NADA, 0, m.v > 0 ? "Entrada" : "Saída", b, q); } break;
  case CAMERA:
    linha(FOTO, 0, "Tirar foto", "Sem botões nem placar na imagem", "", VERDE); linha(SELFIE, 0, "Selfie", "A câmera vira para você", "", AZUL);
    if (fotos > 0) { std::snprintf(b, sizeof b, "%d foto(s) neste jogo", fotos); linha(BAIXAR, 0, "Guardar a última no aparelho", b, "", CINZA); } break;
  case MENSAGENS:
    if (nMsg == 0) linha(NADA, 0, "Nenhuma mensagem", "Avisos do banco, do aeroporto e das missões chegam aqui.");
    for (int k = 0; k < nMsg; ++k) { const Msg &m = msg[std::size_t(k)]; std::snprintf(q, sizeof q, "%02d:%02d", m.min / 60 % 24, m.min % 60); linha(NADA, 0, m.de, m.txt, q); } break;
  case EMERGENCIA:
    std::snprintf(b, sizeof b, d.vida < 99.f ? "Curativo no local · %s" : "Para quem está ferido na rua. Para você: %s", Hud::reais(precoAmbulancia)); linha(AMBULANCIA, 0, "Chamar ambulância", b, "", VERM);
    linha(POLICIA, 0, d.procurado > 0 ? "Ligar e se entregar" : "Chamar a polícia", d.procurado > 0 ? "Fique parado e espere. A multa sai menor." : "A viatura vem até aqui e afasta quem estiver agredindo você", "", AZUL); linha(NADA, 0, "Use só se precisar", "Trote atrasa o socorro de quem precisa de verdade."); break;
  case NEGOCIOS: { // a renda espera no caixa: recolher e comprar são a mesma ação, quem decide é o jogo
    float soma = 0; for (int k = 0; k < d.nNegocios; ++k) if (d.negocio[std::size_t(k)].dono) soma += d.negocio[std::size_t(k)].renda;
    std::snprintf(q, sizeof q, "%s/dia", Hud::reais(soma)); std::snprintf(b, sizeof b, "O caixa guarda até %d dias. Passe aqui para recolher.", d.diasGuardados); linha(NADA, 0, "Sua renda", b, q);
    if (d.temGaragem) linha(CARRO, 0, "Pedir meu carro", "A garagem deixa ele no meio-fio, perto de você", "", AZUL);
    for (int k = 0; k < d.nNegocios; ++k) {
      const Negocio &g = d.negocio[std::size_t(k)];
      if (g.dono) { std::snprintf(b, sizeof b, g.caixa > 0 ? "Seu · toque para recolher o caixa" : "Seu · rende %s por dia", Hud::reais(g.renda)); std::snprintf(q, sizeof q, "%s", Hud::reais(g.caixa)); linha(NEGOCIO, k, g.nome, b, q, VERDE, g.caixa > 0); }
      else { if (*g.falta) std::snprintf(b, sizeof b, "Libera depois da missão \"%s\"", g.falta); else std::snprintf(b, sizeof b, "À venda · rende %s por dia", Hud::reais(g.renda)); std::snprintf(q, sizeof q, "%s", Hud::reais(g.preco)); linha(NEGOCIO, k, g.nome, b, q, AZUL, !*g.falta && d.dinheiro >= g.preco); }
    } break; }
  case IMOVEIS: // casas anunciadas em Jundiaí; tocar marca a rota
    if (d.nAnuncios) { std::snprintf(b, sizeof b, "Preços pedidos em %s. Toque para marcar no GPS.", d.dataAnuncio); linha(NADA, 0, "Casas em Jundiaí, as mais perto", b); }
    else linha(NADA, 0, "Nenhum anúncio agora", "As casas aparecem quando você está em Jundiaí e o mapa termina de carregar.");
    for (int k = 0; k < d.nAnuncios; ++k) {
      const Casa &c = d.anuncio[std::size_t(k)]; const float m = std::hypot(c.x - d.x, c.z - d.z); if (m < 1000) std::snprintf(q, sizeof q, "%.0f m", double(m)); else std::snprintf(q, sizeof q, "%.1f km", double(m) * 0.001);
      if (*c.situacao) std::snprintf(b, sizeof b, "%s · %s", c.bairro, c.situacao); else std::snprintf(b, sizeof b, "%s · %d m², %d quarto%s%s%s%s%s%s", c.bairro, c.m2, c.quartos, c.quartos == 1 ? "" : "s", *c.venda ? " · venda " : "", c.venda, *c.aluguel ? " · aluguel " : "", c.aluguel, *c.aluguel ? "/mês" : "");
      linha(GPS_CASA, k, c.rua, b, q, *c.situacao ? VERDE : AZUL);
    } break;
  case TRABALHOS: // bicos: tocar começa; com um em andamento, o primeiro botão encerra
    if (d.trabalhando >= 0) linha(TRABALHO, -1, "Encerrar o trabalho", d.linhaTrabalho, "", VERM); else linha(NADA, 0, "Escolha um trabalho", "O caminho aparece no mapa e na coluna de luz.");
    if (*d.programador && d.trabalhando < 0) linha(NOTEBOOK, 0, "Programador", d.programador, "", {188, 104, 50, 255});
    for (int fechados = 0; fechados < 2; ++fechados) for (int k = 0; k < d.nTrabalhos; ++k) { // primeiro os que já dá para fazer
      const Trabalho &g = d.trabalho[std::size_t(k)]; if ((*g.falta != 0) != (fechados == 1)) continue; if (*g.falta) std::snprintf(b, sizeof b, "Libera depois da missão \"%s\"", g.falta); else std::snprintf(b, sizeof b, "%s", g.texto);
      linha(TRABALHO, k, g.nome, b, g.marca, k == d.trabalhando ? VERDE : AZUL, !*g.falta && k != d.trabalhando);
    } break;
  case EVOLUCAO: // o que o personagem aprendeu fazendo
    linha(NADA, 0, "Você melhora com o uso", d.corpo); for (int k = 0; k < Evolucao::N; ++k) { const int v = d.evolucao[std::size_t(k)]; char barra[24]; for (int i = 0; i < 10; ++i) barra[i] = i < v / 10 ? '|' : '.'; barra[10] = 0; std::snprintf(b, sizeof b, "%s", Evolucao::COMO[k]); std::snprintf(q, sizeof q, "%s %d", barra, v / 10); linha(NADA, 0, Evolucao::NOME[k], b, q); }
    if (d.nCachos) { std::snprintf(q, sizeof q, "%d de 50", d.totalCachos); linha(NADA, 0, "Cachos dourados", d.totalCachos >= 50 ? "Coleção completa!" : "Escondidos perto dos lugares conhecidos. Toque para marcar no GPS.", q);
      for (int k = 0; k < d.nCachos; ++k) { const auto &c = d.cachos[std::size_t(k)]; std::snprintf(b, sizeof b, c.faltam ? c.faltam == 1 ? "Falta 1" : "Faltam %d" : "Completo", c.faltam); linha(GPS_LUGAR, c.guia, c.nome, b, "", c.faltam ? AZUL : VERDE, c.faltam > 0); } } break;
  case CORRIDA: // carro por aplicativo: tocar no destino chama
    if (*d.linhaCorrida) { linha(NADA, 0, "Corrida em andamento", d.linhaCorrida); linha(LARGAR_CARRO, 0, d.naCorrida ? "Descer aqui" : "Cancelar a corrida", d.naCorrida ? "Paga só o que andou" : "Sem custo enquanto você não entrou", "", VERM); break; }
    linha(NADA, 0, "Para onde vamos?", "Um Versonão vem buscar você. O preço já sai fechado e você paga na chegada.");
    for (int k = 0; k < d.nDestinos; ++k) {
      const Destino &o = d.destino[std::size_t(k)]; const float m = std::hypot(o.x - d.x, o.z - d.z); if (m < 120.f) continue; // dá para ir a pé
      std::snprintf(b, sizeof b, d.dinheiro >= o.preco ? "%.1f km" : "%.1f km · dinheiro insuficiente", double(m) * 0.001); std::snprintf(q, sizeof q, "%s", Hud::reais(o.preco)); linha(PEDIR_CARRO, k, o.nome, b, q, AZUL, d.dinheiro >= o.preco);
    }
    linha(NADA, 0, "Outro lugar?", "Escolha no Guia da cidade ou no GPS: ele aparece nesta lista."); break;
  case AGENDA:
    linha(NADA, 0, *d.missao ? d.missao : "Sem missão agora", d.objetivo, "Missão");
    linha(NADA, 0, d.proximoCulto, "Próximo culto", "Igreja"); for (const char *c : d.culto) if (*c) linha(NADA, 0, c, "Todos os dias");
    linha(NADA, 0, *d.passagem ? d.passagem : "Nenhuma passagem comprada", *d.passagem ? d.voo : "Compre no balcão do aeroporto", "Voo");
    std::snprintf(q, sizeof q, "%s", Hud::reais(d.hospital)); linha(NADA, 0, "Conta do hospital", d.hospital > 0.009f ? "Pague pelo Banco" : "Nada em aberto", q);
    std::snprintf(q, sizeof q, "%s", Hud::reais(d.divida)); linha(NADA, 0, "Dívidas", "", q); linha(NADA, 0, d.casa, "Moradia", "Casa"); break;
  default: break;
  }
}

Celular::Acao Celular::entrada(Vector2 m, bool aperta, bool segura, bool solta, int passo, bool ok, bool volta, int &valor) {
  if (!aberto) return NADA;
  if (volta) { voltar(); return aberto ? NADA : FECHOU; }
  int esc = -1;
  if (aperta) { apertou = true; y0 = m.y; rola0 = rola; arrasto = 0; }
  if (segura && apertou) { arrasto = std::max(arrasto, std::fabs(m.y - y0)); if (arrasto > 8.f && CheckCollisionPointRec(m, corpo)) rola = std::clamp(rola0 - (m.y - y0), 0.f, std::max(0.f, alto - visivel)); }
  if (solta && apertou) {
    apertou = false;
    if (arrasto <= 8.f) {
      if (CheckCollisionPointRec(m, rFecha) || !CheckCollisionPointRec(m, corpo)) { aberto = false; return FECHOU; } // tocar fora guarda o celular
      if (CheckCollisionPointRec(m, rVolta)) { voltar(); return aberto ? NADA : FECHOU; }
      if (CheckCollisionPointRec(m, area)) for (int k = 0; k < n; ++k) if (lin[std::size_t(k)].ativo && CheckCollisionPointRec(m, lin[std::size_t(k)].r)) esc = k;
    }
  }
  if (passo && n) for (int v = 0; v < n; ++v) { foco = foco < 0 ? (passo > 0 ? 0 : n - 1) : (foco + passo + n) % n; if (lin[std::size_t(foco)].ativo || tela == MENSAGENS) break; }
  if (passo && foco >= 0) { const Rectangle r = lin[std::size_t(foco)].r; if (r.y < area.y) rola = std::max(0.f, rola - (area.y - r.y)); else if (r.y + r.height > area.y + area.height) rola += r.y + r.height - area.y - area.height; }
  if (ok && foco >= 0 && foco < n && lin[std::size_t(foco)].ativo) esc = foco;
  if (esc < 0) return NADA;
  valor = lin[std::size_t(esc)].valor; const auto a = Acao(lin[std::size_t(esc)].acao);
  if (a == ABRIR) { ir(valor); return NADA; }
  return a;
}

void Celular::desenhar(const Dados &d, const Hud::Fontes &f, float W, float H, bool celular) {
  if (!aberto) return;
  const float e = celular ? 1.f : std::clamp(std::min(W / 900.f, H / 460.f), 1.f, 1.6f), w = 268.f * e, h = std::min(H - 12.f, 430.f * e), x = (W - w) * 0.5f, y = (H - h) * 0.5f;
  corpo = {x, y, w, h};
  DrawRectangleRounded({x - 4, y - 4, w + 8, h + 8}, 0.12f, 10, Color{6, 7, 10, 255}); DrawRectangleRounded(corpo, 0.1f, 10, FUNDO);
  Hud::texto(f.bold, TextFormat("%02d:%02d", int(d.hora) % 24, int(d.hora * 60.f) % 60), x + 16 * e, y + 7 * e, 12 * e, CLARO, false);
  { const char *s = TextFormat("Dia %d", d.dia); Hud::texto(f.reg, s, x + w - 16 * e - Hud::largura(f.reg, s, 12 * e), y + 7 * e, 12 * e, CLARO, false); }
  Hud::texto(f.bold, NOMES[tela], x + 16 * e, y + 26 * e, 18 * e, AMARELO, false);
  const float base = y + h - 46.f * e; float topo = y + 52.f * e; // 46: voltar e fechar, do tamanho do dedo
  if (tela == MAPA && d.ruas) { const float R = std::min(66.f * e, (base - topo) * 0.28f); Minimapa::desenhar(*d.ruas, *d.transito, d.x, d.z, d.camera, d.rumo, d.temMarca, d.mx, d.mz, d.t, x + w * 0.5f, topo + R + 2, R); topo += 2 * R + 10 * e; }
  if (tela == CAMERA && miniatura.id) { const float hm = 92.f * e, wm = std::min(w - 28 * e, hm * float(miniatura.width) / float(miniatura.height)); DrawTexturePro(miniatura, {0, 0, float(miniatura.width), float(miniatura.height)}, {x + (w - wm) * 0.5f, topo, wm, hm}, {0, 0}, 0, WHITE); topo += hm + 8 * e; }
  area = {x + 8 * e, topo, w - 16 * e, base - topo}; visivel = area.height;
  const bool grade = tela == INICIO; const float vao = 6.f * e; float yy = topo - rola; int visto = 0;
  BeginScissorMode(int(area.x * GetScreenWidth() / W), int(area.y * GetScreenHeight() / H), int(area.width * GetScreenWidth() / W) + 1, int(area.height * GetScreenHeight() / H) + 1);
  for (int k = 0; k < n; ++k) {
    Linha &l = lin[std::size_t(k)];
    if (grade) {
      const float lw = (area.width - 2 * vao) / 3.f, lh = std::min(92.f * e, (area.height - float((n - 1) / 3) * vao) / float((n + 2) / 3)); l.r = {area.x + float(k % 3) * (lw + vao), topo + float(k / 3) * (lh + vao), lw, lh};
      const float s = std::min(lh * 0.6f, 50.f * e), cx = l.r.x + lw * 0.5f; DrawRectangleRounded({cx - s * 0.5f, l.r.y + 3 * e, s, s}, 0.32f, 8, l.c); icone(l.valor, cx, l.r.y + 3 * e + s * 0.5f, s);
      Hud::texto(f.bold, l.a, cx - Hud::largura(f.bold, l.a, 12 * e) * 0.5f, l.r.y + s + 7 * e, 12 * e, CLARO, false);
      if (l.valor == MENSAGENS && naoLidas > 0) { DrawCircleV({cx + s * 0.5f - 2, l.r.y + 6 * e}, 9 * e, VERM); const char *q = TextFormat("%d", naoLidas); Hud::texto(f.bold, q, cx + s * 0.5f - 2 - Hud::largura(f.bold, q, 12 * e) * 0.5f, l.r.y - 1 * e, 12 * e, WHITE, false); }
      if (foco == k) DrawRectangleRoundedLinesEx(l.r, 0.2f, 6, 2, AMARELO);
      yy = l.r.y + lh + rola; continue;
    }
    const float ld = *l.d ? Hud::largura(f.bold, l.d, 13 * e) + 8 * e : 0.f, li = area.width - 20 * e, hs = *l.b ? Hud::quebrar(f.reg, l.b, 0, 0, li, 12 * e, WHITE, false) : 0.f, lh = std::max(l.acao != NADA ? 46.f * e : 30.f * e, 24.f * e + hs + 6 * e);
    l.r = {area.x, yy, area.width, lh}; yy += lh + vao;
    if (l.r.y > area.y + area.height || l.r.y + lh < area.y) continue;
    ++visto; DrawRectangleRounded(l.r, 0.2f, 6, l.acao == NADA ? Color{30, 35, 46, 255} : l.ativo ? l.c : Color{44, 46, 52, 255});
    if (foco == k) DrawRectangleRoundedLinesEx(l.r, 0.2f, 6, 2, AMARELO);
    float ta = 14.f * e; if (const float lw = Hud::largura(f.bold, l.a, ta); lw > li - ld) ta *= (li - ld) / lw;
    const float ya = hs > 0 ? l.r.y + 6 * e : l.r.y + (lh - ta * 1.2f) * 0.5f; Hud::texto(f.bold, l.a, l.r.x + 10 * e, ya, ta, l.acao == NADA || l.ativo ? WHITE : Color{130, 132, 138, 255}, false);
    if (*l.d) Hud::texto(f.bold, l.d, l.r.x + l.r.width - 10 * e - Hud::largura(f.bold, l.d, 13 * e), ya, 13 * e, AMARELO, false);
    if (hs > 0) Hud::quebrar(f.reg, l.b, l.r.x + 10 * e, l.r.y + 24 * e, li, 12 * e, l.acao == NADA ? FRACO : Color{226, 232, 240, 230});
  }
  EndScissorMode(); (void)visto;
  alto = yy + rola - topo; rola = std::clamp(rola, 0.f, std::max(0.f, alto - visivel));
  if (alto > visivel + 1) DrawRectangleRounded({x + w - 6 * e, topo + (area.height - 30 * e) * (rola / (alto - visivel)), 3 * e, 30 * e}, 1, 4, Color{255, 255, 255, 110}); // tem mais: arraste
  rVolta = {x + 10 * e, base + 2, (w - 26 * e) * 0.5f, 40 * e}; rFecha = {rVolta.x + rVolta.width + 6 * e, base + 2, rVolta.width, 40 * e};
  for (int k = 0; k < 2; ++k) { const Rectangle r = k ? rFecha : rVolta; const char *t = k ? "Guardar" : tela == INICIO ? "Sair" : "Voltar"; DrawRectangleRounded(r, 0.4f, 6, Color{40, 46, 58, 255}); Hud::texto(f.bold, t, r.x + (r.width - Hud::largura(f.bold, t, 14 * e)) * 0.5f, r.y + 12 * e, 14 * e, CLARO, false); }
}
