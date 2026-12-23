"""Quem é quem: aparência de cada pessoa do jogo (só dados). Personagens da história têm nome; o resto anda pela rua.
As pessoas são inventadas. Cores em hexadecimal; medidas em metros. Campos: ver pessoas.py (monta) e pintura.py."""
import glob
import json
import os

PRETO, CAST, CASTC, LOIRO, RUIVO, BRANCO, CINZA = '#1b1614', '#38241a', '#5a3c28', '#a8804a', '#7a3a20', '#d6d3cc', '#85817b'
CLARA, MEDIA, MORENA, PARDA, ESCURA, NEGRA = '#e2b597', '#cf9a78', '#b98059', '#9a6543', '#70452e', '#553322'
BR, AF, AS, MIX, MIX2 = {'caucasian': 1.0}, {'african': 1.0}, {'asian': 1.0}, {'caucasian': 0.55, 'african': 0.45}, {'caucasian': 0.7, 'asian': 0.3}


def c(idade=0.1, musculo=0.5, peso=0.5, raca=None, **rosto):
    r = {k.replace('__', '/').replace('_', '-').replace('X-', '*'): v for k, v in rosto.items()}
    return dict(idade=idade, musculo=musculo, peso=peso, raca=raca or MIX, rosto=r)


TENIS = lambda cor='#e8e8e6', faixa='#2b3a55': dict(cor=cor, sola='#f0f0ec', tenis=True, faixa=faixa)
SAPATO = lambda cor='#2a1c14': dict(cor=cor, sola='#1a1512')

PESSOAS = {
    # ---- personagens da história ----
    'zelia': dict(mulher=True, altura=0.965, pele=CLARA, corpo=c(0.95, 0.35, 0.66, BR, nose__nose_volume_incr=0.4), cabelo=dict(estilo='coque', cor='#b9b5ae', grisalho=0.6), sobrancelha=CINZA, oculos=True, batom='#a85a58',
                  camisa=dict(tipo='social', cor='#7a4a9a', cor2='#f0d9ee', cor3='#c9a0d8', manga=1.55, estampa='flor', folga=0.016, semBolso=True), saia=dict(cor='#3b3448', compr=-0.52, abre=0.05), sapato=SAPATO('#3a2a2a')),
    'lu': dict(mulher=True, altura=1.0, pele=MORENA, corpo=c(0.05, 0.55, 0.45, MIX), cabelo=dict(estilo='rabo', cor=CAST, compr=0.27), batom='#b4565a',
               camisa=dict(tipo='camiseta', cor='#5b2a72', cor2='#e8c34a', manga=0.55, estampa='logo', folga=0.011), calca=dict(tipo='jeans', cor='#35507c', folga=0.008), sapato=TENIS('#d9d4cc', '#7a3a8a')),
    'rafa': dict(altura=1.0, pele=MEDIA, corpo=c(0.0, 0.68, 0.40, MIX), cabelo=dict(estilo='topete', cor=PRETO), barba=0.5,
                 camisa=dict(tipo='jaqueta', cor='#b3202a', cor2='#ececec', manga=1.93, estampa='mangas', folga=0.017), calca=dict(tipo='jeans', cor='#22252e', folga=0.010), sapato=TENIS('#f0f0f0', '#c02028')),
    'tiao': dict(altura=0.985, pele=ESCURA, corpo=c(0.35, 0.55, 0.62, AF), cabelo=dict(estilo='raspado', cor=PRETO), barba=2, chapeu=dict(tipo='bone', cor='#1f5c36', logo='#f0e6c0'),
                 camisa=dict(tipo='polo', cor='#2f7a4a', manga=0.62, folga=0.016), calca=dict(tipo='jeans', cor='#4a4338', folga=0.013), sapato=TENIS('#3a3a3e', '#e0e0e0')),
    'marta': dict(mulher=True, altura=1.03, pele=NEGRA, corpo=c(0.12, 0.5, 0.42, AF), cabelo=dict(estilo='black', cor=PRETO), batom='#8a2f3a',
                  camisa=dict(tipo='blazer', cor='#2f6f9a', baixo='#f2efe8', manga=1.93, folga=0.013, barra=-0.09), calca=dict(tipo='social', cor='#1f2a44', folga=0.010), sapato=SAPATO('#20202a')),
    'cardim': dict(altura=1.02, pele=CLARA, corpo=c(0.72, 0.5, 0.74, BR, chin__chin_width_incr=0.5), cabelo=dict(estilo='curto', cor='#a9a59e', grisalho=0.7, entradas=1.2), sobrancelha='#7d7972', barba=1, barbaCor='#a8a49c',
                   camisa=dict(tipo='blazer', cor='#33343c', baixo='#f0eeea', gravata='#7a1a24', manga=1.95, folga=0.017, barra=-0.10), calca=dict(tipo='social', cor='#2c2d35', folga=0.013), sapato=SAPATO('#16110e')),
    'rosa': dict(mulher=True, altura=0.985, pele=PARDA, corpo=c(0.62, 0.45, 0.68, MIX), cabelo=dict(estilo='medio', cor=CAST, grisalho=0.25, compr=0.15, volume=0.012), batom='#a04a4c',
                 camisa=dict(tipo='camiseta', cor='#d98a2b', cor2='#fff0d0', cor3='#a8451e', manga=0.6, estampa='flor', folga=0.017, solta=True, barra=-0.09), calca=dict(tipo='social', cor='#2b3c5c', folga=0.012), sapato=SAPATO('#5a4030')),
    'bento': dict(altura=1.01, pele=PARDA, corpo=c(0.55, 0.6, 0.45, MIX), cabelo=dict(estilo='curto', cor=PRETO, grisalho=0.3), barba=0.5, chapeu=dict(tipo='palha', cor='#dcc182', fita='#4a2418'),
                  camisa=dict(tipo='social', cor='#d9cfae', manga=1.30, folga=0.017), calca=dict(tipo='jeans', cor='#3a4a66', folga=0.013), sapato=SAPATO('#4a2f1e')),
    # ---- gente da rua ----
    'multidao_01': dict(altura=1.0, pele=MEDIA, corpo=c(0.1, 0.55, 0.5, MIX), cabelo=dict(estilo='curto', cor=CAST), barba=0.5, camisa=dict(tipo='camiseta', cor='#3b6ea5', cor2='#f2f2f2', manga=0.6, estampa='logo'), calca=dict(tipo='jeans', cor='#2f456b', folga=0.011), sapato=TENIS()),
    'multidao_02': dict(mulher=True, altura=1.0, pele=CLARA, corpo=c(0.0, 0.5, 0.40, MIX2), cabelo=dict(estilo='longo', cor=CASTC, compr=0.27), batom='#b85a62', camisa=dict(tipo='regata', cor='#e8e2d8', manga=0.12, decote=0.9, folga=0.009), calca=dict(tipo='jeans', cor='#5a7aa8', folga=0.007), sapato=TENIS('#f0eeea', '#d08a9a')),
    'multidao_03': dict(altura=1.03, pele=NEGRA, corpo=c(0.05, 0.8, 0.45, AF), cabelo=dict(estilo='crespo', cor=PRETO), barba=1, camisa=dict(tipo='camiseta', cor='#e6e3da', manga=0.62, folga=0.011), calca=dict(tipo='treino', cor='#24262c', cor2='#e8e8e8', folga=0.014), sapato=TENIS('#1c1c20', '#e04030')),
    'multidao_04': dict(mulher=True, altura=0.97, pele=PARDA, corpo=c(0.35, 0.45, 0.78, MIX), cabelo=dict(estilo='coque', cor=PRETO), camisa=dict(tipo='camiseta', cor='#1f8a84', manga=0.75, folga=0.016, solta=True, barra=-0.10), calca=dict(tipo='legging', cor='#1c1d22', folga=0.006), sapato=TENIS('#3a3a44', '#40c0b0')),
    'multidao_05': dict(altura=0.98, pele=CLARA, corpo=c(0.85, 0.35, 0.62, BR), cabelo=dict(estilo='curto', cor=BRANCO, entradas=1.8), sobrancelha=CINZA, oculos=True, camisa=dict(tipo='social', cor='#a9bfd6', cor2='#3a5a86', manga=0.75, estampa='xadrez', folga=0.018), calca=dict(tipo='social', cor='#6b6250', folga=0.014), sapato=SAPATO('#4a3626')),
    'multidao_06': dict(altura=1.0, pele=MORENA, corpo=c(0.25, 0.5, 0.66, MIX), cabelo=dict(estilo='raspado', cor=PRETO), barba=1, chapeu=dict(tipo='bone', cor='#23324f', logo='#e8e8e8'), camisa=dict(tipo='polo', cor='#c0392b', manga=0.65, folga=0.017), calca=dict(tipo='jeans', cor='#3b3f4a', compr=0.46, folga=0.020), sapato=TENIS('#e4e4e0', '#c0392b')),
    'multidao_07': dict(altura=1.02, pele=MEDIA, corpo=c(0.3, 0.5, 0.5, MIX2), cabelo=dict(estilo='topete', cor=CAST), camisa=dict(tipo='blazer', cor='#4a5568', baixo='#dfe6ee', gravata='#23407a', manga=1.94, folga=0.014, barra=-0.09), calca=dict(tipo='social', cor='#363e4d', folga=0.012), sapato=SAPATO()),
    'multidao_09': dict(mulher=True, altura=1.02, pele=ESCURA, corpo=c(0.05, 0.55, 0.48, AF), cabelo=dict(estilo='longo', cor=PRETO, compr=0.24, cacho=1, volume=0.022), batom='#8c3040', camisa=dict(tipo='regata', cor='#e0a020', cor2='#f6e6b0', cor3='#c0402a', manga=0.14, estampa='flor', decote=0.9, folga=0.009), saia=dict(cor='#e0a020', cor2='#f6e6b0', cor3='#c0402a', estampa='flor', compr=-0.40, abre=0.055), sapato=SAPATO('#8a5a34')),
    'multidao_10': dict(altura=0.99, pele=PARDA, corpo=c(0.15, 0.6, 0.35, MIX), cabelo=dict(estilo='curto', cor=PRETO), camisa=dict(tipo='moletom', cor='#5c6068', manga=1.93, folga=0.021, barra=-0.08), calca=dict(tipo='jeans', cor='#27324a', folga=0.012), sapato=TENIS('#c8c8c4', '#404048')),
    'multidao_11': dict(altura=1.04, pele=CLARA, corpo=c(0.0, 0.62, 0.42, BR), cabelo=dict(estilo='topete', cor=LOIRO), camisa=dict(tipo='camiseta', cor='#2f3b46', cor2='#d8d4c8', manga=0.6, estampa='listra', folga=0.012), calca=dict(tipo='jeans', cor='#7d7460', compr=0.48, folga=0.017), sapato=TENIS('#efefec', '#5a8a5a')),
    'multidao_12': dict(mulher=True, altura=0.99, pele=MEDIA, corpo=c(0.2, 0.45, 0.5, MIX), cabelo=dict(estilo='medio', cor=PRETO, compr=0.13, volume=0.010), oculos=True, batom='#a8505a', camisa=dict(tipo='social', cor='#f0ece4', manga=1.90, folga=0.013, semBolso=True), saia=dict(cor='#2a2c3a', compr=-0.38, abre=0.006, roda=0.2), sapato=SAPATO('#1c1c22')),
    'multidao_15': dict(altura=0.97, pele=MORENA, corpo=c(0.75, 0.45, 0.55, MIX), cabelo=dict(estilo='careca', cor=CINZA), barba=1, barbaCor='#b5b1a9', camisa=dict(tipo='polo', cor='#e2ddd0', cor2='#2b5a86', manga=0.68, estampa='faixa', folga=0.017), calca=dict(tipo='social', cor='#3f4a5c', folga=0.014), sapato=SAPATO('#5a4632')),
    'multidao_16': dict(altura=1.01, pele=ESCURA, corpo=c(0.4, 0.75, 0.6, AF), cabelo=dict(estilo='raspado', cor=PRETO), barba=0.5, camisa=dict(tipo='uniforme', cor='#e07a1f', cor2='#e8e8a0', manga=0.72, estampa='faixa', folga=0.017), calca=dict(tipo='social', cor='#3a4048', folga=0.016), sapato=SAPATO('#1e1a18')),
    'multidao_17': dict(altura=1.0, pele='#dcae88', corpo=c(0.1, 0.45, 0.38, AS), cabelo=dict(estilo='topete', cor=PRETO), oculos=True, camisa=dict(tipo='aberta', cor='#4a6a4e', baixo='#eceae4', manga=1.35, folga=0.016, barra=-0.09), calca=dict(tipo='jeans', cor='#2a2d36', folga=0.009), sapato=TENIS('#e8e8e4', '#202020')),
    'multidao_18': dict(altura=0.99, pele=MEDIA, corpo=c(0.45, 0.4, 0.85, MIX), cabelo=dict(estilo='curto', cor=CAST, entradas=1.0), barba=2, camisa=dict(tipo='social', cor='#8a3a34', cor2='#2a2020', manga=1.25, estampa='xadrez', folga=0.018), calca=dict(tipo='jeans', cor='#3c5278', folga=0.014), sapato=SAPATO('#5a3a24')),
    'multidao_19': dict(mulher=True, altura=0.97, pele=CLARA, corpo=c(0.9, 0.3, 0.55, BR), cabelo=dict(estilo='medio', cor=BRANCO, compr=0.10, volume=0.014), sobrancelha=CINZA, batom='#b06a68', camisa=dict(tipo='social', cor='#6f9ab8', cor2='#ffffff', cor3='#3a5f88', manga=1.6, estampa='flor', folga=0.017, semBolso=True, solta=True, barra=-0.10), calca=dict(tipo='social', cor='#584a4a', folga=0.013), sapato=SAPATO('#6a4a3a')),
    'multidao_20': dict(altura=1.02, pele=PARDA, corpo=c(0.0, 0.6, 0.45, MIX), cabelo=dict(estilo='black', cor=PRETO), camisa=dict(tipo='camiseta', cor='#1d1e22', cor2='#e0b030', manga=0.68, estampa='logo', folga=0.017, barra=-0.08), calca=dict(tipo='treino', cor='#7c8088', cor2='#22252c', compr=0.5, folga=0.018), sapato=TENIS('#f0f0ee', '#e0b030')),
    'multidao_21': dict(altura=1.0, pele=CLARA, corpo=c(0.2, 0.55, 0.45, BR), cabelo=dict(estilo='curto', cor=RUIVO), barba=1, camisa=dict(tipo='jaqueta', cor='#4b3a2e', manga=1.93, folga=0.018), calca=dict(tipo='jeans', cor='#34486a', folga=0.010), sapato=SAPATO('#6a4426')),
    'multidao_23': dict(altura=1.0, pele=MORENA, corpo=c(0.3, 0.6, 0.55, MIX), cabelo=dict(estilo='curto', cor=PRETO), chapeu=dict(tipo='bone', cor='#d8b020', logo='#203a70'), camisa=dict(tipo='camiseta', cor='#e8c51e', cor2='#1f7a3a', manga=0.66, estampa='mangas', folga=0.015), calca=dict(tipo='jeans', cor='#2a4a8a', compr=0.47, folga=0.018), sapato=TENIS('#202226', '#e8c51e')),
    'multidao_24': dict(altura=1.01, pele=NEGRA, corpo=c(0.65, 0.5, 0.5, AF), cabelo=dict(estilo='raspado', cor='#6a6762'), barba=1, barbaCor='#8f8b84', camisa=dict(tipo='social', cor='#e6ecf2', manga=1.92, folga=0.015), calca=dict(tipo='social', cor='#26303f', folga=0.013), sapato=SAPATO('#201812')),
}


def junta(base, muda):
    """Mistura dicionários campo a campo; None apaga o campo."""
    r = dict(base)
    for k, v in muda.items():
        if v is None:
            r.pop(k, None)
        elif isinstance(v, dict) and isinstance(r.get(k), dict) and k != 'raca':
            r[k] = junta(r[k], v)
        else:
            r[k] = junta({}, v) if isinstance(v, dict) else v
    return r


# Pessoas criadas ou mudadas por blender/scripts/criar_personagem.py: um JSON por pessoa. "base" copia outra pessoa; nome repetido muda a daqui.
FICHAS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'blender', 'characters')


def com_ficha(nome, ficha):
    """Pessoa completa a partir da ficha dela."""
    base = PESSOAS.get(ficha.get('base', nome), {})
    return junta(base, {k: v for k, v in ficha.items() if k != 'base'})


for _arq in sorted(glob.glob(os.path.join(FICHAS, '*.json'))):
    _nome = os.path.basename(_arq)[:-5]
    with open(_arq, encoding='utf-8') as _f:
        PESSOAS[_nome] = com_ficha(_nome, json.load(_f))
