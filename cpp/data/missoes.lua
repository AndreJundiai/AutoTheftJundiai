-- Missões de Auto Theft Jundiaí (versão C++).
--
-- Cada ETAPA é um dado: { tipo = ..., parâmetros }. O motor em C++ confere a condição a cada quadro (sem chamar o
-- Lua, sem alocar). O Lua só roda nas transições e nos EVENTOS (batida, atropelamento, prisão), pelas funções
-- opcionais da missão: ao_iniciar(), ao_evento(ev, a, b), ao_concluir().
--
-- Tipos de etapa:
--   entrar_carro { carro = "taxi" (opcional) }        entrar num carro (de um tipo, se pedir)
--   ir_ate      { lugar, prazo, raio, carga }         chegar num lugar do Guia (carga = dano máximo: carga frágil)
--   esperar     { segundos }                          pausa curta (diálogo)
--   corrida     { pontos = {lugares...}, prazo }      passar por todos os pontos, em ordem, no tempo
--   perseguir   { ate = lugar, prazo }                um carro foge até o lugar: encoste nele e segure 2,5 s
--   fugir       { estrelas, prazo }                   a polícia chega com N estrelas: despiste todas
--   taxi        { corridas }                          completar corridas de táxi (T dentro do táxi)
--   escolha     { opcoes = { {texto, etapas}, ... } } o jogador escolhe (tecla 1 ou 2): as etapas da opção entram em seguida
--   fim         {}                                    tela final com as estatísticas
-- Lugares: os ids do Guia (src/map/LugaresJundiai.json). A POSIÇÃO vem dos dados do mapa em tempo de execução.
--
-- Funções que o jogo oferece ao Lua (tabela `jogo`):
--   jogo.hud(texto) · jogo.ligacao(de, texto) · jogo.falhar(motivo) · jogo.dinheiro(n) · jogo.procurado(n)
--   jogo.dano(n) -> dano total da carga · jogo.var (tabela livre para a missão guardar coisas)

missoes = {
  {
    id = "tio_ze", titulo = "O Carro do Tio Ze", recompensa = 300,
    ligacao = { de = "Mae", texto = "Andre, o Tio Ze deixou o carro aqui na Rua do Retiro. Leva pra ele na Catedral, que ele ta na missa!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Entre num dos carros estacionados na Rua do Retiro" },
      { tipo = "ir_ate", lugar = "catedral", prazo = 300, texto = "Leve o carro ate a Catedral do Desterro" },
      { tipo = "esperar", segundos = 4, texto = "Tio Ze: 'Chegou inteiro? Milagre! Ja que ta aqui, me ajuda com uma coisa...'" },
    },
  },
  {
    id = "corredor_cultural", titulo = "Corrida do Corredor Cultural", recompensa = 600,
    ligacao = { de = "Tio Ze", texto = "Aposto R$ 600 que voce nao passa pelo Corredor Cultural inteiro em 4 minutos. Valendo!" },
    etapas = {
      { tipo = "corrida", pontos = { "solar", "polytheama", "pinacoteca", "argos", "fepasa" }, prazo = 240,
        texto = "Passe pelos pontos do Centro Historico, em ordem" },
    },
  },
  {
    id = "carga_de_vinho", titulo = "Carga de Vinho", recompensa = 900,
    ligacao = { de = "Seu Benedito", texto = "Preciso de caixas de vinho la da Rota da Uva pro Mercadao. E vinho caro, hein: nada de bater!" },
    etapas = {
      { tipo = "ir_ate", lugar = "rota-vinho", prazo = 420, texto = "Va ate a vinicola buscar as caixas" },
      { tipo = "esperar", segundos = 3, texto = "Carregando as caixas... devagar com elas!" },
      { tipo = "ir_ate", lugar = "mercadao", prazo = 480, carga = 100, texto = "Leve o vinho ate o Mercadao SEM BATER" },
    },
    ao_evento = function(ev, a, b)
      if ev == "batida" then
        local total = jogo.dano(a * 4)
        if total < 100 then jogo.hud(string.format("Garrafas tilintando! Carga %d%% quebrada", math.floor(total))) end
      end
    end,
  },
  {
    id = "esportivo", titulo = "O Esportivo Fujao", recompensa = 1200,
    ligacao = { de = "Tio Ze", texto = "Roubaram o esportivo do meu cunhado! Ta indo pra Estacao. Encosta nele e nao deixa sair!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro" },
      { tipo = "perseguir", ate = "estacao", prazo = 180, texto = "Alcance o esportivo e feche ele por 2,5 s" },
    },
  },
  {
    id = "blitz", titulo = "Blitz na Avenida", recompensa = 800,
    ligacao = { de = "Desconhecido", texto = "O carro que voce dirige ta com placa fria. A policia ja ta vindo. Some!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Entre num carro" },
      { tipo = "fugir", estrelas = 3, prazo = 240, texto = "Despiste a policia (3 estrelas)" },
      { tipo = "fim" },
    },
  },
}

-- Ajudante usado pelo motor: põe as etapas da opção escolhida logo depois da etapa atual.
function __escolher(mi, si, k)
  local m = missoes[mi]
  local op = m.etapas[si].opcoes[k]
  for i, e in ipairs(op.etapas) do table.insert(m.etapas, si + i, e) end
  jogo.var.escolha = k
end
