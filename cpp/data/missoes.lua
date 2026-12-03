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
    },
  },
  {
    id = "bandeirada", titulo = "Bandeirada", recompensa = 400,
    ligacao = { de = "Cooperativa de Taxi", texto = "Falta motorista hoje. Pega o taxi branco e faz duas corridas pra gente?" },
    etapas = {
      { tipo = "entrar_carro", carro = "taxi", texto = "Entre no taxi branco (placa amarela no teto)" },
      { tipo = "taxi", corridas = 2, texto = "Aperte T para ligar o taximetro e faca 2 corridas" },
    },
  },
  {
    id = "maleta", titulo = "A Maleta do Parque", recompensa = 0,
    ligacao = { de = "Desconhecido", texto = "Tem uma maleta esquecida no Parque da Cidade. Quem chegar primeiro, leva." },
    etapas = {
      { tipo = "ir_ate", lugar = "parque-cidade", prazo = 360, texto = "Va ate o Parque da Cidade" },
      { tipo = "escolha", texto = "Dentro da maleta: R$ 1.500 e um cracha da Prefeitura. E agora?",
        opcoes = {
          { texto = "1 - Devolver no Paco Municipal (honesto)", etapas = {
              { tipo = "ir_ate", lugar = "paco", prazo = 360, texto = "Devolva a maleta no Paco Municipal" },
              { tipo = "esperar", segundos = 3, texto = "Prefeitura: 'Obrigado, cidadao! Aqui uma recompensa.'" } } },
          { texto = "2 - Ficar com o dinheiro (a policia vai atras)", etapas = {
              { tipo = "fugir", estrelas = 2, prazo = 240, texto = "Ficou com a maleta: despiste a policia!" },
              { tipo = "ir_ate", lugar = "jayme-cintra", prazo = 300, texto = "Esconda a maleta perto do Estadio Jayme Cintra" } } },
        } },
    },
    ao_concluir = function()
      if jogo.var.escolha == 1 then jogo.dinheiro(500); jogo.hud("Recompensa da Prefeitura: R$ 500")
      else jogo.dinheiro(1500); jogo.hud("Ficou com R$ 1.500 (e a consciencia pesada)") end
    end,
  },
  {
    id = "final", titulo = "FINAL: O Mirante do Japi", recompensa = 2000,
    ligacao = { de = "Tio Ze", texto = "Andre, voce virou lenda em Jundiai. Me encontra no alto da Serra do Japi pra ver o por do sol." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro" },
      { tipo = "ir_ate", lugar = "serra-japi", prazo = 600, texto = "Suba ate a Serra do Japi" },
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
