#!/usr/bin/env python3
"""
Páginas de créditos, licenças e privacidade do site, feitas dos mesmos textos que o jogo mostra (cpp/data/textos).

  python3 tools/publicar/paginas.py <pasta-de-saída>
"""
import html, os, sys
TEXTOS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'cpp', 'data', 'textos')
PAGINAS = (('creditos', 'Créditos'), ('licencas', 'Licenças de terceiros'), ('privacidade', 'Privacidade'))


def corpo(texto):
    s, lista = [], False
    for l in texto.splitlines():
        item = l.startswith('- ')
        if lista and not item and l and not l.startswith('> '): s.append('</ul>'); lista = False
        if l.startswith('## '): s.append(f'<h2>{html.escape(l[3:])}</h2>')
        elif l.startswith('# '): s.append(f'<h1>{html.escape(l[2:])}</h1>')
        elif l.startswith('> '):
            url, _, nome = l[2:].partition(' | ')
            a = f'<a href="{html.escape(url, True)}">{html.escape(nome or url)}</a>'
            s.append(f'<li>{a}</li>' if lista else f'<p>{a}</p>')
        elif item:
            if not lista: s.append('<ul>'); lista = True
            s.append(f'<li>{html.escape(l[2:])}</li>')
        elif l: s.append(f'<p>{html.escape(l)}</p>')
    return '\n'.join(s + (['</ul>'] if lista else []))


saida = sys.argv[1]; os.makedirs(saida, exist_ok=True)
for arq, nome in PAGINAS:
    menu = ' · '.join(f'<b>{n}</b>' if a == arq else f'<a href="{a}.html">{n}</a>' for a, n in PAGINAS)
    texto = open(os.path.join(TEXTOS, arq + '.txt'), encoding='utf-8').read()
    open(os.path.join(saida, arq + '.html'), 'w', encoding='utf-8').write(f'''<!doctype html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{nome} — Resenha Jundiaí</title>
<link rel="icon" href="icon-192.png">
<style>
  body {{ margin: 0 auto; max-width: 720px; padding: 20px 20px 60px; background: #14101f; color: #eceaf2; font: 16px/1.55 system-ui, sans-serif; overflow-wrap: anywhere; }}
  a {{ color: #ffc83d; }} h1 {{ font-size: 28px; line-height: 1.2; }} h2 {{ font-size: 19px; margin: 32px 0 6px; }} p {{ margin: 8px 0; }}
</style>
</head>
<body>
<p><a href="./">Voltar ao jogo</a> · {menu}</p>
{corpo(texto)}
</body>
</html>
''')
