"""Roda dentro do Blender com janela (estudio.sh janela): liga o Rigify e o MPFB2, que a janela não liga sozinha."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import _extensoes  # noqa: E402

_extensoes.mpfb()  # liga o Rigify junto
