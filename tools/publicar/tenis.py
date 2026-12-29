#!/usr/bin/env python3
"""Apaga as listras brancas do tênis do protagonista: lembram uma marca registrada, e a licença do modelo não cobre marca.

Uso: python3 tools/publicar/tenis.py            (precisa do Pillow; pode rodar de novo, não muda o que já está liso)
Troca a cor dentro das áreas abaixo na textura original e na de andre.glb. Rode depois de refazer andre.glb.
"""
import io, json, pathlib, struct
from PIL import Image, ImageDraw, ImageFilter

RAIZ = pathlib.Path(__file__).resolve().parents[2]
COURO = (46, 43, 43)
# áreas das listras (origem x, y e escala do recorte onde foram medidas; textura de 720 de lado) e os polígonos
def caixa(x0, y0, x1, y1): return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
AREAS = [
    (500, 45, 500 / 140, [caixa(188, 18, 308, 84), caixa(183, 210, 292, 270)]),
    (545, 122, 500 / 130, [caixa(182, 20, 284, 80), caixa(188, 210, 308, 275)]),
    (590, 205, 500 / 113, [caixa(218, 320, 340, 408), [(127, 176), (178, 235), (175, 247), (139, 300), (94, 246), (121, 205)]]),
    (195, 550, 500 / 105, [caixa(8, 148, 102, 280), caixa(188, 246, 314, 338)]),
]


def liso(im):
    im = im.convert('RGB'); lado = im.width; k = lado / 720
    onde = Image.new('L', im.size)
    d = ImageDraw.Draw(onde)
    for ox, oy, q, formas in AREAS:
        for f in formas: d.polygon([((ox + x / q) * k, (oy + y / q) * k) for x, y in f], fill=255)
    claro = Image.new('L', im.size); a, m, c = im.load(), onde.load(), claro.load(); n = 0
    for y in range(lado):
        for x in range(lado):
            if m[x, y]:
                p = a[x, y]
                if min(p) > 75 and max(p) - min(p) < 34: c[x, y] = 255; n += 1
    if n < lado * lado * 2e-5: return None  # já está liso
    claro = claro.filter(ImageFilter.MaxFilter(5 if lado > 1500 else 3)).filter(ImageFilter.GaussianBlur(lado / 2048))
    return Image.composite(Image.new('RGB', im.size, COURO), im, claro)


def jpeg(im): s = io.BytesIO(); im.save(s, 'JPEG', quality=90, optimize=True); return s.getvalue()


tex = RAIZ / 'public/models/nathan/textures/rp_nathan_animated_003_mat_baseColor.jpeg'
novo = liso(Image.open(tex))
if novo: tex.write_bytes(jpeg(novo))
glb = RAIZ / 'public/models/pessoas/andre.glb'
b = glb.read_bytes(); n = struct.unpack('<I', b[12:16])[0]; j = json.loads(b[20:20 + n]); bin_ = b[28 + n:]
qual = j['images'][0]['bufferView']; partes, pos = [], 0
novo2 = liso(Image.open(io.BytesIO(bin_[j['bufferViews'][qual].get('byteOffset', 0):][:j['bufferViews'][qual]['byteLength']])))
if novo2:
    for i, v in enumerate(j['bufferViews']):
        o = v.get('byteOffset', 0); d = jpeg(novo2) if i == qual else bin_[o:o + v['byteLength']]
        v['byteOffset'], v['byteLength'] = pos, len(d); d += b'\0' * (-len(d) % 4); partes.append(d); pos += len(d)
    corpo = b''.join(partes); j['buffers'][0]['byteLength'] = len(corpo)
    t = json.dumps(j, ensure_ascii=False, separators=(',', ':')).encode(); t += b' ' * (-len(t) % 4)
    glb.write_bytes(struct.pack('<4sII', b'glTF', 2, 28 + len(t) + len(corpo)) + struct.pack('<I4s', len(t), b'JSON') + t + struct.pack('<I4s', len(corpo), b'BIN\0') + corpo)
print('textura', 'refeita' if novo else 'já lisa', '| andre.glb', 'refeito' if novo2 else 'já liso')
