#!/usr/bin/env python3
"""
CARTAZ DA SEMANA: escolhe quais filmes do jogo passam nos dois shoppings e escreve cpp/data/cinema/cartaz.json.
O jogo leva uma cópia e, com internet, busca a mais nova no GitHub Pages do projeto. Nenhum site de cinema é lido pelo jogo do jogador nem por aqui:
quem roda a ferramenta passa a lista de títulos (um por linha: "Título | gênero | shopping | de | ate"; só o título é obrigatório).

  python3 tools/cinema/cartaz.py semana 2027-01-04 titulos.txt     monta o cartaz com os que têm paródia; o resto vai para a lista de pendentes
  python3 tools/cinema/cartaz.py pendentes                         mostra os pendentes e o rascunho de cada um
  python3 tools/cinema/cartaz.py aprovar <roteiro> [ambos|maxi-shopping|jundiai-shopping]     depois de ler, corrigir e gravar as vozes (montar.py)
  python3 tools/cinema/cartaz.py conferir                          confere o cartaz atual

PENDENTES ficam em tools/cinema/pendentes.json, fora do pacote do jogo, e nunca aparecem nele. Para cada um sai um rascunho de roteiro de 4 minutos em
tools/cinema/rascunhos/, com nome inventado e do gênero certo. Rascunho não entra em cartaz sozinho: alguém lê, muda o que quiser e aprova.
"""
import json, os, random, re, sys, unicodedata, zlib
AQUI = os.path.dirname(os.path.abspath(__file__))
DADOS = os.path.join(AQUI, '..', '..', 'cpp', 'data', 'cinema')
CARTAZ, PARODIAS, PENDENTES, RASCUNHOS = (os.path.join(DADOS, 'cartaz.json'), os.path.join(AQUI, 'parodias.json'), os.path.join(AQUI, 'pendentes.json'), os.path.join(AQUI, 'rascunhos'))
SHOPPINGS = ('ambos', 'maxi-shopping', 'jundiai-shopping')
GENEROS = ('acao', 'terror', 'comedia', 'animacao', 'drama', 'romance', 'ficcao')


def liso(t): return re.sub(r'\s+', ' ', unicodedata.normalize('NFD', t).encode('ascii', 'ignore').decode().lower()).strip()
def le(p, vazio): return json.load(open(p, encoding='utf-8')) if os.path.exists(p) else vazio
def dia(t):
    if t and not re.fullmatch(r'\d{4}-\d\d-\d\d', t): raise SystemExit('data fora do formato AAAA-MM-DD: ' + t)
    return t


def escreve(p, d):
    """JSON legível: item de lista numa linha só."""
    s = json.dumps(d, ensure_ascii=False, indent=1)
    s = re.sub(r'\{\n\s+("(?:filme|titulo|nome)"[^{}]*?)\n\s+\}', lambda m: '{' + re.sub(r'\n\s+', ' ', m.group(1)) + '}', s)
    s = re.sub(r'\[\n\s+([^\[\]{}]*?)\n\s+\]', lambda m: '[' + re.sub(r'\n\s+', ' ', m.group(1)) + ']', s)
    json.loads(s); open(p, 'w', encoding='utf-8').write(s + '\n')


def filme(r):
    p = os.path.join(DADOS, r + '.json')
    if not re.fullmatch(r'[a-z0-9_-]{1,39}', r) or not os.path.exists(p) or not os.path.exists(p[:-5] + '.bin'): raise SystemExit('sem roteiro gravado para "%s": rode montar.py antes' % r)
    j = json.load(open(p, encoding='utf-8')); return j['titulo'], j['genero']


def item(r, shopping='ambos', de='', ate=''):
    if shopping not in SHOPPINGS: raise SystemExit('shopping desconhecido: ' + shopping)
    t, g = filme(r); return dict(filme=t, shopping=shopping, sala=1, genero=g, de=dia(de), ate=dia(ate), roteiro=r)


def semana(quando, arquivo):
    c, par, pend, novos, ids = le(CARTAZ, {}), le(PARODIAS, {}), le(PENDENTES, []), [], set()
    for l in open(arquivo, encoding='utf-8'):
        q = [x.strip() for x in l.split('|')] + [''] * 5
        if not q[0] or q[0][0] == '#': continue
        r = next((v for k, v in par.items() if k != '_' and re.search(r'\b' + re.escape(k) + r'\b', liso(q[0]))), None)
        if r and r not in ids: ids.add(r); novos.append(item(r, q[2] or 'ambos', q[3], q[4]))
        elif not r and not any(p['titulo'] == q[0] for p in pend):
            g = liso(q[1]) if liso(q[1]) in GENEROS else 'comedia'; pend.append(dict(titulo=q[0], genero=g, rascunho=rascunho(q[0], g)))
    if not novos: raise SystemExit('nenhum título tem paródia: o cartaz não muda')
    c.update(versao=c.get('versao', 0) + 1, semana=dia(quando), cartaz=novos); escreve(CARTAZ, c); escreve(PENDENTES, pend); conferir()
    print('%d em cartaz, %d pendentes (fora do jogo)' % (len(novos), len(pend)))


def aprovar(r, shopping='ambos'):
    c, pend = le(CARTAZ, {}), le(PENDENTES, []); c['cartaz'] = [x for x in c['cartaz'] if x['roteiro'] != r] + [item(r, shopping)]; c['versao'] += 1
    escreve(CARTAZ, c); escreve(PENDENTES, [p for p in pend if p['rascunho'] != r]); conferir()


def conferir():
    c = le(CARTAZ, {}); vistos = set()
    for x in c['cartaz']:
        t, _ = filme(x['roteiro']); assert t == x['filme'], ('título diferente do roteiro', x); assert x['shopping'] in SHOPPINGS and x['roteiro'] not in vistos, x; vistos.add(x['roteiro'])
        if dia(x['de']) and dia(x['ate']): assert x['de'] <= x['ate'], x
    for s in SHOPPINGS[1:]: assert any(x['shopping'] in ('ambos', s) for x in c['cartaz']), 'sem filme em ' + s
    print('cartaz versão %d, semana %s: %d filmes' % (c['versao'], c['semana'], len(c['cartaz'])))


# ---------------------------------------------------------------- rascunhos: esqueleto de 5 cenas; o gênero muda título, lugar, música, ameaça e falas
G = {
 'acao': dict(nomes=['Missão Quase Possível de Pagar', 'Resgate na Rotatória', 'Velocidade de Lombada'], lugar=['garagem', 'avenida', 'feira'], musica=['heroi', 'tensa', 'heroi'], perigo='o último ônibus', coisa='a mala errada',
  abre='Ela tinha uma hora, um plano e um pneu murcho.', heroi=['Eu não corro. Eu chego atrasada com estilo.', 'Segura firme: lombada!', 'Quem mexe com {coisa} mexe com o bairro inteiro.'], vilao=['Ninguém me para. Nem o semáforo.', 'Eu calculei tudo. Menos a chuva.'], fecho='O bairro estava salvo. O pneu, não.'),
 'terror': dict(nomes=['O Barulho da Laje', 'Não Atenda o Interfone', 'A Visita Que Não Ia Embora'], lugar=['corredor', 'elevador', 'salanatal'], musica=['tensa', 'tensa', 'calma'], perigo='o barulho do andar de cima', coisa='o interfone',
  abre='Toda noite, às três e quinze, alguém arrastava um móvel. O andar de cima estava vazio.', heroi=['Se for fantasma, que pague condomínio.', 'Eu não vou olhar. Eu vou ouvir com atenção.', 'Fui ver {coisa}. Estava fora do gancho e respirando.'], vilao=['Eu só queria uma xícara de açúcar.', 'Faz trinta anos que eu procuro a chave.'], fecho='O barulho parou. E isso foi muito pior.'),
 'comedia': dict(nomes=['Casamento na Fila do Banco', 'Meu Cunhado É um Drone', 'Férias no Quintal'], lugar=['patio', 'assembleia', 'casapraia'], musica=['comica', 'comica', 'festa'], perigo='a visita da sogra', coisa='a travessa de vidro',
  abre='Era para ser um almoço simples. Vieram quarenta.', heroi=['Eu disse "aparece lá em casa" por educação!', 'Tem cadeira? Não. Tem muro.', 'Se quebrar {coisa}, a gente muda de cidade.'], vilao=['Eu não vou demorar. Trouxe só três malas.', 'Está uma delícia. Quem foi que errou o sal?'], fecho='No fim, sobrou comida, faltou cadeira e ninguém foi embora.'),
 'animacao': dict(nomes=['O Semáforo Que Queria Ser Lua', 'Panelas em Fuga', 'A Banca do Fim do Arco-Íris'], lugar=['padaria', 'praca', 'terraco'], musica=['calma', 'festa', 'festa'], perigo='a gaveta escura', coisa='a colher de pau',
  abre='Quando a cidade dorme, as coisas conversam. E reclamam do horário.', heroi=['Eu quero brilhar para alguém que não esteja com pressa.', 'Atrás de mim! Sem fazer barulho de tampa!', 'Quem tem {coisa} nunca está sozinho.'], vilao=['Aqui na gaveta ninguém sai do lugar.', 'Eu também já quis ver o céu.'], fecho='De manhã estava tudo no lugar. Menos um sorriso, que ficou torto.'),
 'drama': dict(nomes=['A Última Carta do Correio', 'Outono na Estação', 'O Banco da Praça'], lugar=['portaria', 'praca', 'represa'], musica=['calma', 'calma', 'calma'], perigo='a despedida', coisa='a carta',
  abre='Há vinte anos ele se sentava no mesmo banco, à mesma hora, com o mesmo chapéu.', heroi=['Eu guardei o lugar. Alguém tinha que guardar.', 'Não é saudade. É vento no olho.', 'Eu li {coisa} tantas vezes que ela já me conhece.'], vilao=['Eu fui embora sem dizer. Pesou mais que a mala.', 'Você ainda põe dois cafés na mesa?'], fecho='O café esfriou. A conversa, não.'),
 'romance': dict(nomes=['Amor em Duas Vagas', 'Te Encontro no Terminal', 'Pastel para Dois'], lugar=['feira', 'praca', 'terraco'], musica=['calma', 'festa', 'calma'], perigo='o ônibus das seis', coisa='o guarda-chuva',
  abre='Os dois esperavam o mesmo ônibus havia um ano. Nenhum dos dois precisava dele.', heroi=['Eu moro para o outro lado. Eu só gosto da fila.', 'Quer um pedaço? É de queijo. É o meu preferido. Pega.', 'Eu esqueci {coisa} de propósito. Três vezes.'], vilao=['Eu devolvi molhado para você reclamar comigo.', 'Se você entrar nesse ônibus, eu entro também. E eu enjoo.'], fecho='O ônibus passou. Eles nem viram.'),
 'ficcao': dict(nomes=['Planeta Garagem', 'O Dia em Que a Hora Parou', 'Contato: Terceiro Andar'], lugar=['sonho', 'terraco', 'escritorio'], musica=['tensa', 'heroi', 'heroi'], perigo='a nave sem seta', coisa='o controle remoto',
  abre='No ano de dois mil e noventa e nove, a fila do cartório finalmente andou.', heroi=['Eles vieram em paz. E pararam em vaga de idoso.', 'Computador, abrir porta. Por favor. Obrigada.', 'Quem apertou {coisa}? O domingo voltou duas vezes!'], vilao=['Terráquea, leve-me ao seu síndico.', 'No meu planeta, ninguém chega "daqui a cinco minutos".'], fecho='A nave partiu. Deixou um círculo no asfalto e nenhuma multa.'),
}


def rascunho(titulo, genero):
    """Escreve o rascunho e devolve o nome dele. O mesmo título dá sempre o mesmo rascunho; do original não se usa nada além do gênero."""
    g = G[genero]; r = random.Random(zlib.crc32(liso(titulo).encode())); usados = {os.path.splitext(x)[0] for x in os.listdir(RASCUNHOS)} if os.path.isdir(RASCUNHOS) else set()
    livres = [n for n in g['nomes'] if re.sub(r'[^a-z0-9]+', '-', liso(n)).strip('-')[:36] not in usados]; nome = r.choice(livres) if livres else '%s %d' % (r.choice(g['nomes']), len(usados) + 1)
    ident = re.sub(r'[^a-z0-9]+', '-', liso(nome)).strip('-')[:36]; mulher, homem, amiga, vizinho = r.choice(['Marlene', 'Odete', 'Jussara', 'Iara']), r.choice(['Valter', 'Dirceu', 'Anselmo', 'Heitor']), r.choice(['Neusa', 'Cida', 'Lourdes']), r.choice(['Seu Abel', 'Seu Nico', 'Seu Durval'])
    f = lambda t: t.format(coisa=g['coisa'], perigo=g['perigo']); h, v = [f(x) for x in g['heroi']], [f(x) for x in g['vilao']]; a, b, c = g['lugar']; m = g['musica']
    t = f'''# RASCUNHO automático de {genero}: leia, corrija e deixe engraçado antes de aprovar. Nada daqui vai ao jogo sem `cartaz.py aprovar {ident}`.
titulo {nome}
genero {genero}
duracao 240
narrador s 0.88
quem heroina | {mulher} | {r.choice(['multidao_09', 'multidao_02', 'rosa'])} | f 1.02
quem rival | {homem} | {r.choice(['multidao_07', 'cardim', 'multidao_21'])} | s 0.90
quem amiga | {amiga} | {r.choice(['multidao_12', 'multidao_19', 'zelia'])} | f 0.94
quem vizinho | {vizinho} | {r.choice(['multidao_05', 'multidao_15', 'bento'])} | s 1.06

cena Começo | 45 | {a} | #ffe8c8 | {m[0]}
letreiro {nome}
poe heroina -1 0 20
poe amiga 1 0 -20
narra {g['abre']}
heroina: {h[0]}
amiga: {mulher}, você está falando sozinha de novo.
heroina: Eu estou narrando a minha vida. Alguém tem que prestar atenção.
riso
amiga: E o que a vida está dizendo?
heroina: Que vem aí {g['perigo']}.

cena O problema | 48 | {a} | #ffd8b0 | tensa
poe heroina -1 0 20
poe amiga -2.4 0.2 35
poe vizinho 7 0.3 -90
vai vizinho 1.2 0.2
vizinho: Vocês viram? Levaram {g['coisa']}!
heroina: Quem?
vizinho: Um homem de cara séria e sapato novo.
amiga: Aqui no bairro ninguém tem sapato novo.
riso
heroina: Então a gente segue o barulho da sola.
narra E foi assim, sem plano e sem lanche, que a história começou.

cena O encontro | 52 | {b} | #ffc8a0 | {m[1]}
poe heroina -1.4 0 25
poe amiga -2.8 0.2 40
poe rival 1.6 -0.2 -25
rival: {v[0]}
heroina: {h[1]}
rival: Você não sabe com quem está falando.
amiga: Ninguém sabe. O senhor não se apresentou.
riso
rival: {homem}. E isso muda tudo.
heroina: Para mim não mudou nada. {amiga}, mudou para você?
amiga: Fiquei com um pouco de fome.
riso

cena A verdade | 50 | {b} | #ffb890 | calma
poe heroina -1 0 20
poe rival 1 0 -20
heroina: {h[2]}
espera 1
rival: {v[1]}
heroina: Por que você não disse antes?
rival: Porque ninguém nunca perguntou.
espera 1
heroina: Então eu pergunto. Quer sentar?
narra Às vezes a cena mais difícil é a que não tem barulho nenhum.

cena O fim | 45 | {c} | #ffe0b8 | {m[2]}
poe heroina -1 0 20
poe rival 0.8 0 -15
poe amiga -2.6 0.2 40
poe vizinho 2.6 0.2 -40
vizinho: Olha só! Apareceu {g['coisa']}!
amiga: Estava onde?
vizinho: Onde sempre esteve. Eu é que não olhei direito.
riso
rival: Eu ajudei a procurar.
heroina: Ajudou. Do seu jeito.
faz amiga comemorar
narra {g['fecho']}

creditos Uma história de Jundiaí · Vozes sintéticas
'''
    os.makedirs(RASCUNHOS, exist_ok=True); open(os.path.join(RASCUNHOS, ident + '.txt'), 'w', encoding='utf-8').write(t); return ident


if __name__ == '__main__':
    a = sys.argv[1:]
    if a[:1] == ['semana'] and len(a) == 3: semana(a[1], a[2])
    elif a[:1] == ['pendentes']: [print('%-12s %-40s rascunhos/%s.txt' % (p['genero'], p['titulo'], p['rascunho'])) for p in le(PENDENTES, [])] or print('nenhum pendente')
    elif a[:1] == ['aprovar'] and len(a) in (2, 3): aprovar(*a[1:])
    elif a[:1] == ['conferir']: conferir()
    else: raise SystemExit(__doc__)
