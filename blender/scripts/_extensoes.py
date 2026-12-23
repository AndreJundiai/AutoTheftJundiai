"""Liga o Rigify (vem com o Blender) e o MPFB2 (MakeHuman para o Blender) sem abrir a janela."""
import os

import _comum as C

MPFB = os.environ.get('MPFB_DADOS', os.path.expanduser('~/.local/share/atj-estudio/mpfb2/src/mpfb/data')).rstrip('/')
MPFB = os.path.dirname(MPFB)  # .../src/mpfb


def rigify():
    import bpy  # noqa: F401  (antes de addon_utils)
    import addon_utils
    if addon_utils.enable('rigify', default_set=True) is None:
        raise SystemExit('ERRO: este Blender não tem o Rigify')


def mpfb():
    """Registra o MPFB2 como extensão do usuário e devolve o pacote `services` dele. A pasta de recursos do usuário é
    BLENDER_USER_RESOURCES (blender/instalar.sh cria uma só do projeto), para não mexer no Blender de uso normal."""
    import importlib

    import bpy  # antes de addon_utils
    import addon_utils
    C.precisa(MPFB, 'Rode blender/instalar.sh.')
    rigify()
    pasta = bpy.utils.user_resource('EXTENSIONS', path='user_default', create=True)
    ligacao = os.path.join(pasta, 'mpfb')
    if not os.path.exists(ligacao):
        os.symlink(MPFB, ligacao, target_is_directory=True)
    if addon_utils.enable('bl_ext.user_default.mpfb', default_set=True) is None:
        raise SystemExit('ERRO: o MPFB2 não ligou neste Blender (precisa do 4.2 ou mais novo)')
    return importlib.import_module('bl_ext.user_default.mpfb.services')
