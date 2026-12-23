"""Base dos scripts do Blender: caminhos do projeto, argumentos e erros.

Todos funcionam dos dois jeitos:
    blender --background --python blender/scripts/NOME.py -- [opções]
    python blender/scripts/NOME.py [opções]          (com o módulo `pip install bpy`)
Os geradores de verdade ficam em tools/blender (carros.py, pessoas.py, mobiliario.py...); aqui só há comandos finos por cima deles.
"""
import os
import sys
import traceback

RAIZ = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
GERADORES = os.path.join(RAIZ, 'tools', 'blender')
CARROS = os.path.join(RAIZ, 'cpp', 'data', 'models', 'carros')
RUA = os.path.join(RAIZ, 'cpp', 'data', 'models', 'rua')
PESSOAS = os.path.join(RAIZ, 'public', 'models', 'pessoas')
BLEND = os.path.join(RAIZ, 'blender')
for p in (GERADORES, os.path.dirname(os.path.abspath(__file__))):
    if p not in sys.path:
        sys.path.insert(0, p)


def args():
    """Argumentos do script (depois de `--` quando é o Blender que abre)."""
    if '--' in sys.argv:
        return sys.argv[sys.argv.index('--') + 1:]
    return [] if os.path.basename(sys.argv[0]).lower().startswith('blender') else sys.argv[1:]


def chamar(modulo, argumentos):
    """Roda o main() de um gerador com os argumentos dados."""
    antes = sys.argv
    sys.argv = [modulo.__file__] + list(argumentos)
    try:
        modulo.main()
    finally:
        sys.argv = antes


def rodar(principal):
    """Executa principal(args) e sai com código 1 em qualquer erro (o Blender sozinho sairia com 0)."""
    try:
        codigo = principal(args()) or 0
    except SystemExit as e:
        codigo = e.code or 0
        if isinstance(codigo, str):  # a mensagem de erro; sem isto ela se perderia
            print(codigo, file=sys.stderr)
    except Exception:
        traceback.print_exc()
        codigo = 1
    sys.stdout.flush()
    sys.stderr.flush()
    if codigo:
        os._exit(codigo if isinstance(codigo, int) else 1)


def precisa(caminho, dica=''):
    if not os.path.exists(caminho):
        raise SystemExit(f'ERRO: não existe {os.path.relpath(caminho, RAIZ)}. {dica}')
    return caminho


def limpa():
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)


def registra_pessoa(nome, genero, altura, publicar=False):
    """Põe (ou atualiza) a pessoa na lista que o jogo lê: pessoas.txt, ou pessoas.local.txt se for só deste computador."""
    lista = os.path.join(PESSOAS, 'pessoas.txt' if publicar else 'pessoas.local.txt')
    arq = nome + ('.glb' if publicar else '.local.glb')
    linhas = open(lista, encoding='utf-8').read().splitlines() if os.path.exists(lista) else []
    nova = f'{arq} {genero} {altura:.3f}'
    onde = [i for i, l in enumerate(linhas) if l.split()[:1] == [arq]]
    if onde:
        linhas[onde[0]] = nova
    else:
        linhas.append(nova)
    with open(lista, 'w', encoding='utf-8') as f:
        f.write('\n'.join(linhas) + '\n')
    print(f'{os.path.relpath(lista, RAIZ)}: {nova}')
