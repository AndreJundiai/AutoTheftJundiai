-- Missões de Auto Theft Jundiaí (versão C++).
--
-- Cada ETAPA é um dado: { tipo = ..., parâmetros }. O motor em C++ confere a condição a cada quadro (sem chamar o
-- Lua, sem alocar). O Lua só roda nas transições e nos EVENTOS (batida, atropelamento, prisão), pelas funções
-- opcionais da missão: ao_iniciar(), ao_evento(ev, a, b), ao_concluir().
--
-- Tipos de etapa:
--   entrar_carro { carro = "taxi" (opcional) }        entrar num carro (de um tipo, se pedir)
--   ir_ate      { lugar | distancia, prazo, raio, carga, a_pe }
--                                                     chegar num lugar (Guia ou ponto de jogo) ou num ponto da rua a
--                                                     `distancia` m; carga = dano máximo (carga frágil); a_pe = sem carro
--   comprar     { lugar, custo }                      entrar na loja a pé e pagar no caixa (tecla E)
--   esperar     { segundos }                          pausa curta (diálogo)
--   corrida     { pontos = {lugares...}, prazo }      passar por todos os pontos, em ordem, no tempo
--   perseguir   { ate = lugar | distancia, prazo }    um carro foge até o lugar: encoste nele e segure 2,5 s
--   fugir       { estrelas, prazo }                   a polícia chega com N estrelas: despiste todas
--   taxi        { corridas }                          completar corridas de táxi (T dentro do táxi)
--   escolha     { opcoes = { {texto, etapas}, ... } } o jogador escolhe (tecla 1 ou 2): as etapas da opção entram em seguida
--   fim         {}                                    tela final com as estatísticas
-- Lugares: os ids do Guia (src/map/LugaresJundiai.json) ou os pontos de jogo "caixa" (caixa do Dom Olívio),
-- "dom" (porta do Dom) e "casa" (onde o André começa). A POSIÇÃO vem dos dados do mapa em tempo de execução.
--
-- A história é a mesma do jogo web (src/systems/MissionManager.js): 8 missões, começando nas compras no Dom Olívio.
--
-- Funções que o jogo oferece ao Lua (tabela `jogo`):
--   jogo.hud(texto) · jogo.ligacao(de, texto) · jogo.falhar(motivo) · jogo.dinheiro(n) · jogo.procurado(n)
--   jogo.dano(n) -> dano total da carga · jogo.var (tabela livre para a missão guardar coisas)

missoes = {
  {
    id = "compras_no_dom", titulo = "Compras no Dom", recompensa = 40,
    ligacao = { de = "Mãe", texto = "André, passa no Dom Olívio aqui na Rua do Retiro e compra pão, leite e café pra casa, por favor!" },
    etapas = {
      { tipo = "comprar", lugar = "caixa", custo = 30.30, texto = "Entre no Dom Olívio, pegue as compras e pague no caixa" },
      { tipo = "entrar_carro", texto = "Leve as compras até um dos carros estacionados na Rua do Retiro" },
      { tipo = "esperar", segundos = 4, texto = "Mãe: 'Obrigada, filho! Agora vai lá que seu amigo está te ligando...'" },
    },
  },
  {
    id = "recado", titulo = "O Recado na Esquina", recompensa = 60,
    ligacao = { de = "Número desconhecido", texto = "André, tenho um serviço pra você. Meu contato está numa esquina a uns 300 metros. Vá A PÉ e não demore!" },
    etapas = {
      { tipo = "ir_ate", distancia = 300, a_pe = true, raio = 5, prazo = 150, texto = "Vá a pé até o contato (marcador amarelo)" },
      { tipo = "esperar", segundos = 4, texto = "Contato: 'Toma essa maleta. Leve ao ponto de entrega e não abra!'" },
    },
  },
  {
    id = "entrega", titulo = "Entrega Sob Pressão", recompensa = 120,
    ligacao = { de = "Número desconhecido", texto = "Pega um carro e leva a maleta até o ponto de entrega, uns 1,5 km pelas avenidas." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro (ou roube um) — tecla E" },
      { tipo = "ir_ate", distancia = 800, raio = 14, texto = "Leve a maleta ao ponto de entrega" },
      { tipo = "fugir", estrelas = 1, prazo = 180, texto = "Uma viatura viu a maleta! Despiste a polícia antes da entrega" },
      { tipo = "ir_ate", distancia = 700, raio = 9, texto = "Leve a maleta ao ponto de entrega" },
      { tipo = "esperar", segundos = 3, texto = "Número desconhecido: 'Entrega feita. Bom trabalho, André.'" },
    },
  },
  {
    id = "interceptacao", titulo = "Interceptação Estratégica", recompensa = 150,
    ligacao = { de = "Número desconhecido", texto = "Um carro está rodando no bairro com um item nosso. Feche a passagem dele com o seu carro, sem destruí-lo." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para fechar o alvo" },
      { tipo = "perseguir", distancia = 700, prazo = 180, texto = "Intercepte o carro e feche a frente dele" },
      { tipo = "esperar", segundos = 3, texto = "Número desconhecido: 'Item recuperado. Você é dos nossos, André.'" },
    },
  },
  {
    id = "corrida", titulo = "Corrida na Avenida", recompensa = 180,
    ligacao = { de = "Primo do Zé", texto = "Bora ver se você é piloto mesmo, André. Cinco pontos de controle pelo Centro, contra o relógio!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Entre num carro para correr" },
      { tipo = "corrida", pontos = { "solar", "polytheama", "pinacoteca", "argos", "fepasa" }, prazo = 300,
        texto = "Passe pelos pontos de controle, em ordem" },
      { tipo = "esperar", segundos = 3, texto = "Primo do Zé: 'Que isso! Tá aprovado, piloto.'" },
    },
  },
  {
    id = "blitz", titulo = "Fuga da Blitz", recompensa = 200,
    ligacao = { de = "Número desconhecido", texto = "André, a polícia montou uma blitz e anotou a placa do carro que você usou. Pega um carro e DESPISTA as viaturas!" },
    etapas = {
      { tipo = "entrar_carro", texto = "Entre num carro" },
      { tipo = "fugir", estrelas = 2, prazo = 150, texto = "Despiste a polícia — fique longe das viaturas" },
      { tipo = "esperar", segundos = 3, texto = "Número desconhecido: 'Sumiu do radar. Esse é dos bons.'" },
    },
  },
  {
    id = "carro_do_chefe", titulo = "O Carro do Chefe", recompensa = 250,
    ligacao = { de = "O Chefe", texto = "Pega um carro e traz pra minha garagem SEM UM ARRANHÃO. Três batidas fortes e você está fora." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro para o chefe" },
      { tipo = "ir_ate", distancia = 1000, raio = 12, carga = 3, texto = "Leve o carro até a garagem do chefe (sem bater)" },
      { tipo = "esperar", segundos = 3, texto = "O Chefe: 'Inteirinho. Amanhã a gente conversa sobre o serviço grande.'" },
    },
    ao_evento = function(ev, a, b)
      if ev == "batida" and a > 4 then
        local total = jogo.dano(1)
        if total < 3 then jogo.hud(string.format("Batida! (%d/3) — cuidado com o carro do chefe", math.floor(total))) end
      end
    end,
  },
  {
    id = "final", titulo = "Acerto de Contas (FINAL)", recompensa = 500,
    ligacao = { de = "Zé", texto = "André! O chefe passou a perna em todo mundo e está fugindo com o dinheiro da Festa da Uva. Fecha ele! Depois some e vai pra casa." },
    etapas = {
      { tipo = "entrar_carro", texto = "Pegue um carro" },
      { tipo = "perseguir", distancia = 800, prazo = 240, texto = "Persiga e feche o carro do chefe" },
      { tipo = "fugir", estrelas = 1, prazo = 180, texto = "Alguém chamou a polícia! Despiste" },
      { tipo = "ir_ate", lugar = "casa", raio = 8, texto = "Volte para casa, na Rua do Retiro" },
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
