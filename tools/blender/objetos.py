"""Objetos que as pessoas da rua carregam, e o cachorro do passeio: python tools/blender/objetos.py [saida] [objetos...]

Cada arquivo tem as malhas `perto` e `longe`, como o mobiliário (mesmo gravador). Origens, com a frente em +z:
  na mão (vassoura, bengala, sacola, maleta)     a mão, com a peça para baixo
  no peito (mochila, mochila_entrega, bolsa, violao)   a junta do peito, com a pessoa de pé
  capacete_obra                                   a junta da cabeça
  carrinho                                        o chão, embaixo do puxador
  cachorro / cachorro_pata / cachorro_rabo        o chão entre as patas / o ombro / a raiz do rabo; o pelo é claro e o jogo dá a cor
Desenhos genéricos, sem marca. Quem usa: cpp/src/render/Acessorios.cpp.
"""
import math
import os
import sys

import mobiliario as M
import bmesh
from mathutils import Matrix, Vector

C = M.C
C.PECAS.update({'bone_p': (C.LISO, (244, 244, 244), 1), 'palha_v': (C.LISO, (196, 160, 88), 0), 'cabo_v': (C.LISO, (170, 118, 70), 0), 'sacola_p': (C.LISO, (232, 236, 240), 0), 'couro': (C.LISO, (92, 56, 34), 0),
                'lona_a': (C.LISO, (36, 64, 118), 0), 'lona_v': (C.LISO, (196, 46, 42), 0), 'lona_e': (C.LISO, (226, 92, 34), 0), 'tira': (C.LISO, (34, 36, 42), 0),
                'pele_c': (C.LISO, (232, 232, 232), 1), 'pele_f': (C.LISO, (150, 142, 138), 1), 'pipoca': (C.LISO, (250, 238, 190), 0), 'vidro_o': (C.LISO, (150, 176, 186), 0),
                'violao_t': (C.LISO, (206, 142, 72), 0), 'violao_l': (C.LISO, (112, 58, 30), 0), 'legume': (C.LISO, (70, 132, 52), 0)})
C.NOMES[:] = list(C.PECAS)
C.ID.update({n: i for i, n in enumerate(C.NOMES)})


def elipse(bm, L, c, r, peca, perto, giroX=0.0):
    m = Matrix.Translation(Vector(c)) @ Matrix.Rotation(giroX, 4, 'X') @ Matrix.Diagonal((*r, 1))
    v = bmesh.ops.create_uvsphere(bm, u_segments=12 if perto else 6, v_segments=8 if perto else 4, radius=1.0, matrix=m)['verts']
    for f in {f for q in v for f in q.link_faces}:
        f[L] = C.ID[peca]


def fundir(bm, L, monta, passo, tris, cor):
    """Junta volumes que se atravessam numa pele só (sem emenda na luz): `monta` cria as partes, `cor(v)` diz a peça de cada face."""
    import bpy
    b2, L2 = M.novo(); monta(b2, L2); me = bpy.data.meshes.new('fundir'); b2.to_mesh(me); b2.free()
    ob = bpy.data.objects.new('fundir', me); bpy.context.scene.collection.objects.link(ob)
    r = ob.modifiers.new('r', 'REMESH'); r.mode = 'VOXEL'; r.voxel_size = passo
    q = ob.modifiers.new('s', 'SMOOTH'); q.factor = 0.5; q.iterations = 8
    n = len(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.polygons) * 2
    d = ob.modifiers.new('d', 'DECIMATE'); d.ratio = min(1.0, tris / n)
    pronta = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get())); antes = len(bm.faces); bm.from_mesh(pronta); bm.faces.ensure_lookup_table()
    for f in bm.faces[antes:]: f[L] = C.ID[cor(f.calc_center_median())]; f.smooth = True
    bpy.data.objects.remove(ob); bpy.data.meshes.remove(me); bpy.data.meshes.remove(pronta)


def vassoura(bm, L, p):
    C.tubo(bm, L, [(0, 0.42, -0.10), (0, -0.86, 0.23)], 0.013, 'cabo_v', 7 if p else 3)
    C.caixa(bm, L, (0, -0.885, 0.235), (0.14, 0.028, 0.030), 'verm_p', 0.01 if p else 0)
    for k in range(9 if p else 1):
        x = -0.125 + k * 0.03125 if p else 0
        C.caixa(bm, L, (x * 1.12, -0.965, 0.245), (0.012 if p else 0.14, 0.062, 0.030), 'palha_v')


def bengala(bm, L, p):
    a = [(0, 0.0, -0.075), (0, 0.022, -0.045), (0, 0.026, 0.0), (0, 0.016, 0.04), (0, -0.03, 0.055), (0, -0.84, 0.055)]
    C.tubo(bm, L, a if p else a[2:], 0.012, 'couro', 7 if p else 3)
    C.tubo(bm, L, [(0, -0.83, 0.055), (0, -0.87, 0.055)], 0.016, 'preto_p', 7 if p else 3)


def sacola(bm, L, p):
    for s in (1, -1):
        C.tubo(bm, L, [(0, -0.03, 0), (s * 0.012, -0.10, 0.05), (s * 0.03, -0.17, 0.07)], 0.006, 'sacola_p', 4 if p else 3)
        C.tubo(bm, L, [(0, -0.03, 0), (s * 0.012, -0.10, -0.05), (s * 0.03, -0.17, -0.07)], 0.006, 'sacola_p', 4 if p else 3)
    elipse(bm, L, (0, -0.29, 0), (0.075, 0.135, 0.125), 'sacola_p', p)
    if p:
        elipse(bm, L, (0.01, -0.17, 0.03), (0.035, 0.07, 0.035), 'legume', p)
        elipse(bm, L, (-0.01, -0.175, -0.04), (0.04, 0.04, 0.04), 'laranja_p', p)


def maleta(bm, L, p):
    C.tubo(bm, L, [(0, -0.11, -0.07), (0, -0.075, -0.06), (0, -0.075, 0.06), (0, -0.11, 0.07)], 0.010, 'preto_p', 6 if p else 3)
    C.caixa(bm, L, (0, -0.25, 0), (0.048, 0.14, 0.20), 'couro', 0.014 if p else 0)
    if p:
        C.caixa(bm, L, (0, -0.205, 0), (0.050, 0.006, 0.202), 'preto_p')
        for z in (-0.10, 0.10):
            C.caixa(bm, L, (0.050, -0.20, z), (0.004, 0.016, 0.014), 'aco')


def _alcas(bm, L, p, peca):
    for s in (1, -1):
        C.tubo(bm, L, [(s * 0.105, 0.17, -0.115), (s * 0.115, 0.215, -0.02), (s * 0.115, 0.15, 0.10), (s * 0.12, 0.0, 0.135), (s * 0.155, -0.10, 0.03), (s * 0.12, -0.13, -0.11)], 0.016, peca, 6 if p else 3)


def mochila(bm, L, p):
    C.caixa(bm, L, (0, 0.0, -0.20), (0.145, 0.205, 0.085), 'lona_a', 0.05 if p else 0, segs=3)
    C.caixa(bm, L, (0, -0.06, -0.295), (0.105, 0.095, 0.028), 'lona_a', 0.02 if p else 0)
    if p:
        C.caixa(bm, L, (0, 0.045, -0.318), (0.09, 0.005, 0.006), 'tira')
        _alcas(bm, L, p, 'tira')


def mochila_entrega(bm, L, p):
    C.caixa(bm, L, (0, -0.02, -0.335), (0.215, 0.225, 0.205), 'lona_e', 0.018 if p else 0)
    C.caixa(bm, L, (0, 0.13, -0.335), (0.218, 0.012, 0.208), 'branco_p')
    if p:
        M.disco(bm, L, 0, -0.06, -0.5425, 0.07, 'branco_p', 16, frente=-1)
        _alcas(bm, L, p, 'tira')


def bolsa(bm, L, p):
    n = 14 if p else 6
    C.tubo(bm, L, [(math.sin(a) * 0.175, 0.03 + math.sin(a) * -0.19 - 0.02, math.cos(a) * 0.155 - 0.005) for a in (2 * math.pi * k / n for k in range(n + 1))], 0.014, 'tira', 5 if p else 3)
    C.caixa(bm, L, (0.215, -0.30, 0.0), (0.055, 0.125, 0.165), 'lona_a', 0.02 if p else 0)
    C.caixa(bm, L, (0.262, -0.255, 0.0), (0.014, 0.075, 0.168), 'amarelo_p', 0.008 if p else 0)


def capacete_obra(bm, L, p):
    n, m = (14, 6) if p else (8, 3)
    c = (0, 0.105, 0.015)
    V = [[bm.verts.new((c[0] + 0.122 * math.cos(b) * math.sin(a), c[1] + 0.125 * math.sin(b), c[2] + 0.142 * math.cos(b) * math.cos(a))) for a in (2 * math.pi * k / n for k in range(n))]
         for b in (math.pi / 2 * i / m for i in range(m))]
    t = bm.verts.new((c[0], c[1] + 0.125, c[2]))
    aba = [bm.verts.new((c[0] + 0.140 * math.sin(a), c[1] - 0.008, c[2] + (0.205 if math.cos(a) > 0 else 0.160) * math.cos(a))) for a in (2 * math.pi * k / n for k in range(n))]
    faces = []
    for k in range(n):
        q = (k + 1) % n
        for i in range(m - 1):
            faces.append((V[i][k], V[i][q], V[i + 1][q], V[i + 1][k]))
        faces.append((V[m - 1][k], V[m - 1][q], t))
        faces.append((aba[k], aba[q], V[0][q], V[0][k]))
        faces.append((V[0][k], V[0][q], aba[q], aba[k]))
    for f in faces[:]:
        try:
            bm.faces.new(f)[L] = C.ID['amarelo_p']
        except ValueError:  # a aba por baixo usa os mesmos vértices: cópia 3 mm abaixo
            bm.faces.new([bm.verts.new(v.co - Vector((0, 0.003, 0))) for v in f])[L] = C.ID['amarelo_p']
    C.caixa(bm, L, (0, c[1] + 0.112, c[2]), (0.012, 0.022, 0.085), 'amarelo_p', 0.008 if p else 0)


def bone(bm, L, p):
    """Boné do jogador: copa e aba curva para a frente. Branco: quem desenha escolhe a cor."""
    n, m = (18, 6) if p else (9, 3)
    c = (0, 0.106, 0.008); rx, ry, rz = 0.097, 0.090, 0.119
    V = [[bm.verts.new((c[0] + rx * math.cos(b) ** 0.8 * math.sin(a), c[1] + ry * math.sin(b), c[2] + rz * math.cos(b) ** 0.8 * math.cos(a))) for a in (2 * math.pi * k / n for k in range(n))]
         for b in (math.pi / 2 * i / m for i in range(m))]
    t = bm.verts.new((c[0], c[1] + ry, c[2])); base = [bm.verts.new(v.co - Vector((0, 0.022, 0))) for v in V[0]]
    faces = []
    for k in range(n):
        q = (k + 1) % n
        faces.append((base[k], base[q], V[0][q], V[0][k]))
        faces += [(V[i][k], V[i][q], V[i + 1][q], V[i + 1][k]) for i in range(m - 1)] + [(V[m - 1][k], V[m - 1][q], t)]
    s = 10 if p else 4; d, f, d2, f2 = [], [], [], []
    for k in range(s + 1):
        a = math.radians(-62 + 124 * k / s); x, z = math.sin(a), math.cos(a); avanca = 0.075 * max(0.0, math.cos(a * 1.45)); cai = 0.022 * (x * x) / 0.78
        for baixo, dd, ff in ((0, d, f), (0.004, d2, f2)):
            dd.append(bm.verts.new((c[0] + rx * x, c[1] - 0.016 - baixo, c[2] + rz * z - 0.004))); ff.append(bm.verts.new((c[0] + rx * x * 1.04, c[1] - 0.020 - cai - baixo, c[2] + rz * z + avanca)))
    for k in range(s):
        faces.append((d[k], f[k], f[k + 1], d[k + 1])); faces.append((d2[k + 1], f2[k + 1], f2[k], d2[k])); faces.append((f[k], f2[k], f2[k + 1], f[k + 1]))
    for q in faces:
        bm.faces.new(q)[L] = C.ID['bone_p']
    if p: elipse(bm, L, (c[0], c[1] + ry + 0.002, c[2]), (0.008, 0.005, 0.008), 'bone_p', False)


def oculos(bm, L, p):
    """Óculos escuros do jogador, presos à junta da cabeça."""
    y, z = 0.058, 0.118
    for s in (1, -1):
        elipse(bm, L, (s * 0.032, y, z), (0.026, 0.019, 0.006), 'preto_p', p)
        C.caixa(bm, L, (s * 0.071, y + 0.006, z - 0.055), (0.0025, 0.004, 0.052), 'preto_p', 0)
        C.caixa(bm, L, (s * 0.064, y + 0.006, z - 0.006), (0.009, 0.005, 0.004), 'preto_p', 0)
    C.caixa(bm, L, (0, y + 0.006, z + 0.003), (0.010, 0.003, 0.003), 'preto_p', 0)


def violao(bm, L, p):
    """Corpo na barriga, braço para a esquerda da pessoa (+x), um pouco para cima."""
    a = math.radians(20)
    e, u = Vector((math.cos(a), math.sin(a), 0)), Vector((-math.sin(a), math.cos(a), 0))
    o = Vector((-0.10, -0.20, 0.17))
    n = 24 if p else 10

    def contorno(t):  # dois bojos e a cintura
        x = -0.235 * math.cos(t)
        r = 0.185 * math.sqrt(max(0, 1 - ((x + 0.06) / 0.18) ** 2)) if x < -0.02 else 0
        s = 0.135 * math.sqrt(max(0, 1 - ((x - 0.115) / 0.13) ** 2)) if x > -0.02 else 0
        return x, max(r, s, 0.0 if abs(x) > 0.234 else 0.112 if -0.12 < x < 0.16 else 0) * (1 if math.sin(t) >= 0 else -1)
    aneis = []
    for z in (0.0, 0.095):
        aneis.append([bm.verts.new(o + e * x + u * y + Vector((0, 0, z))) for x, y in (contorno(2 * math.pi * (k + 0.5) / n) for k in range(n))])
    for k in range(n):
        q = (k + 1) % n
        bm.faces.new((aneis[0][k], aneis[0][q], aneis[1][q], aneis[1][k]))[L] = C.ID['violao_l']
    bm.faces.new(aneis[1])[L] = C.ID['violao_t']
    bm.faces.new(aneis[0][::-1])[L] = C.ID['violao_l']
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    f = o + Vector((0, 0, 0.098))
    if p:
        q = f + e * 0.05
        M.disco(bm, L, q.x, q.y, q.z + 0.001, 0.045, 'preto_p', 16)
        r = f - e * 0.12
        C.tubo(bm, L, [r - u * 0.05, r + u * 0.05], 0.010, 'preto_p', 5)
    C.tubo(bm, L, [f + e * 0.10, f + e * 0.62], 0.024, 'violao_l', 6 if p else 3)
    C.tubo(bm, L, [f + e * 0.62, f + e * 0.76 - Vector((0, 0, 0.03))], 0.034, 'violao_l', 6 if p else 3)
    if p:
        C.tubo(bm, L, [f + e * 0.05 + Vector((0, 0, 0.022)), f + e * 0.66 + Vector((0, 0, 0.026))], 0.004, 'sacola_p', 3)
        C.tubo(bm, L, [(-0.24, -0.27, 0.20), (-0.19, -0.05, -0.02), (-0.10, 0.12, -0.13), (0.10, 0.215, -0.04), (0.14, 0.10, 0.12), (0.16, -0.10, 0.22)], 0.012, 'tira', 5)


def carrinho(bm, L, p):
    """Carrinho de pipoca: o puxador fica em z = 0, a pessoa atrás."""
    z = 0.55
    C.caixa(bm, L, (0, 0.62, z), (0.30, 0.24, 0.34), 'lona_v', 0.02 if p else 0)
    C.caixa(bm, L, (0, 0.88, z), (0.32, 0.02, 0.36), 'aco', 0.008 if p else 0)
    if p:
        for sx in (1, -1):
            for sz in (1, -1):
                C.tubo(bm, L, [(sx * 0.28, 0.88, z + sz * 0.32), (sx * 0.28, 1.42, z + sz * 0.32)], 0.012, 'aco', 5)
        elipse(bm, L, (0, 0.93, z), (0.25, 0.16, 0.29), 'pipoca', p)
        for k in range(3):
            C.caixa(bm, L, (-0.2 + k * 0.2, 0.62, z + 0.343), (0.045, 0.23, 0.003), 'branco_p')
            C.caixa(bm, L, (0.303, 0.62, z - 0.22 + k * 0.22), (0.003, 0.23, 0.045), 'branco_p')
            C.caixa(bm, L, (-0.303, 0.62, z - 0.22 + k * 0.22), (0.003, 0.23, 0.045), 'branco_p')
    else:
        C.caixa(bm, L, (0, 1.12, z), (0.27, 0.24, 0.31), 'pipoca')
    C.caixa(bm, L, (0, 1.45, z), (0.36, 0.035, 0.40), 'lona_v', 0.015 if p else 0)
    C.caixa(bm, L, (0, 1.505, z), (0.24, 0.025, 0.28), 'branco_p', 0.01 if p else 0)
    for sx in (1, -1):
        r = 0.21
        C.tubo(bm, L, [(sx * 0.335, r, z + 0.08), (sx * 0.365, r, z + 0.08)], r, 'preto_p', 18 if p else 8)
        if p:
            C.tubo(bm, L, [(sx * 0.333, r, z + 0.08), (sx * 0.369, r, z + 0.08)], r * 0.80, 'aco', 14)
        C.tubo(bm, L, [(sx * 0.24, 0.84, z - 0.32), (sx * 0.24, 0.93, 0.02)], 0.014, 'aco', 6 if p else 3)
        C.tubo(bm, L, [(sx * 0.22, 0.40, z - 0.26), (sx * 0.22, 0.0, z - 0.28)], 0.014, 'ferro', 5 if p else 3)
    C.tubo(bm, L, [(-0.26, 0.93, 0.02), (0.26, 0.93, 0.02)], 0.016, 'preto_p', 7 if p else 3)


def cachorro(bm, L, p):
    def corpo(bm, L):
        elipse(bm, L, (0, 0.400, 0.13), (0.094, 0.128, 0.150), 'pele_c', True)     # peito
        elipse(bm, L, (0, 0.425, -0.03), (0.084, 0.098, 0.240), 'pele_c', True)    # barriga, mais fina
        elipse(bm, L, (0, 0.420, -0.185), (0.088, 0.108, 0.112), 'pele_c', True)   # garupa
        for s in (1, -1):
            elipse(bm, L, (s * 0.060, 0.345, 0.150), (0.034, 0.085, 0.052), 'pele_c', True)
            elipse(bm, L, (s * 0.062, 0.345, -0.190), (0.036, 0.098, 0.066), 'pele_c', True)
        C.tubo(bm, L, [(0, 0.42, 0.17), (0, 0.53, 0.270), (0, 0.63, 0.345)], 0.058, 'pele_c', 10)
        elipse(bm, L, (0, 0.655, 0.372), (0.064, 0.062, 0.080), 'pele_c', True, 0.25)
        elipse(bm, L, (0, 0.628, 0.455), (0.033, 0.032, 0.078), 'pele_f', True, 0.15)
    mancha = lambda v: 'pele_f' if v.z > 0.425 or (v.y > 0.43 and -0.16 < v.z < -0.02 and v.x > -0.03) or (v.y > 0.66 and v.x > 0.012 and v.z < 0.42) else 'pele_c'
    fundir(bm, L, corpo, 0.011 if p else 0.02, 1300 if p else 220, mancha)
    if p:
        elipse(bm, L, (0, 0.640, 0.530), (0.015, 0.012, 0.012), 'preto_p', p)
        C.tubo(bm, L, [(0, 0.500, 0.240), (0, 0.520, 0.262)], 0.066, 'verm_p', 12)
        for s in (1, -1):
            elipse(bm, L, (s * 0.034, 0.676, 0.434), (0.009, 0.010, 0.008), 'preto_p', False)
            elipse(bm, L, (s * 0.066, 0.664, 0.345), (0.013, 0.052, 0.030), 'pele_f', p, -0.35)


def cachorro_pata(bm, L, p):
    C.tubo(bm, L, [(0, 0.03, 0), (0, -0.10, 0.012)], 0.040, 'pele_c', 8 if p else 4)
    C.tubo(bm, L, [(0, -0.09, 0.012), (0, -0.20, -0.012), (0, -0.335, 0.0)], 0.024, 'pele_c', 7 if p else 3)
    elipse(bm, L, (0, -0.345, 0.014), (0.028, 0.022, 0.042), 'branco_p', p)


def cachorro_rabo(bm, L, p):
    C.tubo(bm, L, [(0, 0, 0.03), (0, 0.05, -0.05), (0, 0.13, -0.085), (0, 0.21, -0.065)], 0.019, 'pele_c', 6 if p else 3)


OBJETOS = {f.__name__: f for f in (vassoura, bengala, sacola, maleta, mochila, mochila_entrega, bolsa, capacete_obra, violao, carrinho, cachorro, cachorro_pata, cachorro_rabo, bone, oculos)}


def main():
    saida = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../cpp/data/models/rua')
    os.makedirs(saida, exist_ok=True)
    for nome in sys.argv[2:] or OBJETOS:
        malhas = []
        for perto in (True, False):
            bm, L = M.novo()
            OBJETOS[nome](bm, L, perto)
            malhas.append(('perto' if perto else 'longe', (bm, L), False))
        M.grava(saida, nome, malhas)


if __name__ == '__main__':
    main()
