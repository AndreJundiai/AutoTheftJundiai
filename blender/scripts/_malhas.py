"""Lê as malhas da cena do Blender para os vetores que andre.converte espera, com uma textura só (o jogo usa um material por pessoa)."""
import io

import numpy as np

import _esqueletos as E


def _cor(mt):
    """(imagem do Blender ou None, cor lisa RGB 0-1) da cor base de um material."""
    cor = np.array([0.8, 0.8, 0.8])
    if mt is None:
        return None, cor
    cor = np.array(mt.diffuse_color[:3])
    for nd in (mt.node_tree.nodes if mt.node_tree else []):
        if nd.type == 'BSDF_PRINCIPLED':
            cor = np.array(nd.inputs['Base Color'].default_value[:3])
            fila, visto = [l.from_node for l in nd.inputs['Base Color'].links], set()
            while fila:  # a imagem pode estar atrás de um nó de mistura
                n = fila.pop()
                if n.type == 'TEX_IMAGE' and n.image and n.image.size[0]:
                    return n.image, cor
                if n.name not in visto:
                    visto.add(n.name)
                    fila += [l.from_node for s in n.inputs for l in s.links]
    return None, cor


def _pixels(img, lado):
    from PIL import Image
    w, h = img.size
    a = np.empty(w * h * 4, 'f4')
    img.pixels.foreach_get(a)
    a = (np.clip(a.reshape(h, w, 4)[::-1, :, :3], 0, 1) * 255).astype('u1')
    return Image.fromarray(a).resize((lado, lado), Image.LANCZOS)


def atlas(materiais, lado=1024):
    """[(material)] -> (bytes JPEG, [(u0, v0, tamanho, repete)] por material), v contado de cima para baixo como no glTF."""
    from PIL import Image
    fontes = [_cor(m) for m in materiais]
    unicas = []  # materiais iguais dividem o quadro
    onde = []
    for img, cor in fontes:
        ch = img.name if img else tuple(np.round(cor, 3))
        if ch not in unicas:
            unicas.append(ch)
        onde.append(unicas.index(ch))
    n = int(np.ceil(np.sqrt(len(unicas))))
    q = lado // n
    folha = Image.new('RGB', (lado, lado), (128, 128, 128))
    for k, ch in enumerate(unicas):
        img, cor = fontes[onde.index(k)]
        if img:
            ped = _pixels(img, q)
        else:
            srgb = np.where(cor <= 0.0031308, cor * 12.92, 1.055 * np.maximum(cor, 1e-6) ** (1 / 2.4) - 0.055)
            ped = Image.new('RGB', (q, q), tuple(int(x) for x in np.clip(srgb * 255, 0, 255)))
        folha.paste(ped, (k % n * q, k // n * q))
    buf = io.BytesIO()
    folha.save(buf, 'JPEG', quality=90)
    return buf.getvalue(), [((k % n) * q / lado, (k // n) * q / lado, q / lado, n) for k in onde]


def le_corpo(objetos, pesos=None):
    """Junta as malhas: (V, N, U, F, W, imagem). Um vértice por canto de face, nos eixos do jogo. pesos(obj) -> (n vértices, 19) ou None."""
    mats, dados = [], []
    for o in objetos:
        me = o.data
        me.calc_loop_triangles()
        if not len(me.loop_triangles):
            continue
        base = len(mats)
        mats += list(me.materials) or [None]
        dados.append((o, me, base))
    if not dados:
        raise SystemExit('ERRO: o arquivo não tem malha')
    imagem, quadro = atlas(mats)
    Vs, Ns, Us, Fs, Ws, n0 = [], [], [], [], [], 0
    for o, me, base in dados:
        Mw = np.array(o.matrix_world)
        co = np.empty(len(me.vertices) * 3)
        me.vertices.foreach_get('co', co)
        co = co.reshape(-1, 3) @ Mw[:3, :3].T + Mw[:3, 3]
        li = np.empty(len(me.loops), int)
        me.loops.foreach_get('vertex_index', li)
        uv = np.zeros((len(li), 2))
        if me.uv_layers:
            uv = np.empty(len(li) * 2)
            (me.uv_layers.active or me.uv_layers[0]).data.foreach_get('uv', uv)
            uv = uv.reshape(-1, 2)
        uv = np.stack([uv[:, 0], 1 - uv[:, 1]], 1)  # o glTF conta v de cima para baixo
        T = np.array([t.loops[:] for t in me.loop_triangles])
        quem = np.array([t.material_index for t in me.loop_triangles]) + base
        for m in np.unique(quem):  # leva cada face para o quadro do material dela; textura repetida volta para o intervalo de 0 a 1
            u0, v0, tam, n = quadro[min(m, len(quadro) - 1)]
            if n == 1:
                continue
            f = T[quem == m]
            u = uv[f] - np.floor(uv[f].min(1, keepdims=True))
            borda = 0.004 / tam
            uv[f] = np.clip(u, borda, 1 - borda) * tam + [u0, v0]
        nor = np.array([c.vector[:] for c in me.corner_normals]) @ np.linalg.inv(Mw[:3, :3])
        nor /= np.maximum(np.linalg.norm(nor, axis=1, keepdims=True), 1e-9)
        Vs.append(co[li] @ E.B.T); Ns.append(nor @ E.B.T); Us.append(uv); Fs.append(T + n0)
        if pesos:
            Ws.append(pesos(o)[li])
        n0 += len(li)
    V, N, U, F = (np.concatenate(x) for x in (Vs, Ns, Us, Fs))
    return V, N, U, F, np.concatenate(Ws) if pesos else None, (imagem, 'image/jpeg')


def pesos_dos_grupos(arm, ossos):
    """Função pesos(obj) a partir dos grupos de vértices: dedos somam na mão, rosto na cabeça, o resto no parente conhecido."""
    pai = lambda n: (lambda b: b.parent.name if b and b.parent else None)(arm.data.bones.get(n))

    def f(o):
        alvo = {g.index: E.osso_do_jogo(g.name, pai, ossos) for g in o.vertex_groups}
        W = np.zeros((len(o.data.vertices), 19))
        for v in o.data.vertices:
            for g in v.groups:
                W[v.index, alvo[g.group]] += g.weight
        W[W.sum(1) < 1e-6, 0] = 1
        return W / W.sum(1, keepdims=True)
    return f
