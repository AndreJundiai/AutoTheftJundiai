"""Foto de estúdio de um ou mais .glb, para conferir o modelo fora do jogo:
python tools/blender/foto.py saida.png a.glb [b.glb ...] [--malha corpo_longe] [--giro 35] [--clipe andar 0.3]
Carros saem montados (com as 4 rodas) e pintados. Pessoas saem na pose pedida."""
import math
import os
import sys

import bpy

args = sys.argv[1:]


def abre_portas(o, juntas, nome):
    """Gira os vértices das portas da frente (parte 1 e 2) na dobradiça, como o shader do jogo faz."""
    l = next(x.split() for x in open(juntas) if x.startswith(nome + ' '))
    dx, dz = float(l[1]), float(l[3])
    uv = o.data.uv_layers[-1].data
    feito = set()
    for lp in o.data.loops:
        x = uv[lp.index].uv[0]
        s = PARTES_PORTA.get(round((x - math.floor(x + 0.5)) / 0.05))
        if s and lp.vertex_index not in feito:
            feito.add(lp.vertex_index)
            v = o.data.vertices[lp.vertex_index].co
            px, pz = v.x - s * dx, -v.y - dz  # Blender: y = -z do jogo
            c, q = math.cos(-s * abre), math.sin(-s * abre)
            v.x, v.y = s * dx + px * c + pz * q, -(dz - px * q + pz * c)



def opcao(nome, n, padrao):
    if nome not in args:
        return padrao
    i = args.index(nome)
    v = args[i + 1:i + 1 + n]
    del args[i:i + 1 + n]
    return v


giro = float(opcao('--giro', 1, ['35'])[0])
malha = opcao('--malha', 1, ['corpo_perto'])[0]
abre = math.radians(float(opcao('--porta', 1, ['0'])[0]))  # abertura das portas da frente
clipe, fase = opcao('--clipe', 2, ['parado', '0'])  # aceita listas: "andar,andar" "0,0.5" (um por arquivo)
clipes, fases = clipe.split(','), fase.split(',')
anim = opcao('--anim', 1, None)  # anim_h.glb ou anim_m.glb: os clipes ficam num arquivo à parte
PARTES_PORTA = {1: 1, 2: -1}
RODAS = {'viatura': (.8, 1.4, -.3, .33), 'ambulancia': (.88, 1.7, -.27, .36), 'onibus': (1.06, 3.15, -.13, .5, -2.75), 'caminhao': (.88, 2.35, -.21, .42, -1.75), 'moto': (0, .65, -.33, .3), 'sedan': (.8, 1.4, -.3, .33), 'taxi': (.8, 1.4, -.3, .33), 'hatch': (.76, 1.25, -.3, .31), 'picape': (.85, 1.65, -.25, .38), 'esportivo': (.84, 1.35, -.3, .34), 'suv': (.88, 1.5, -.23, .40), 'furgao': (.88, 1.7, -.27, .36)}
TINTAS = [(.30, .02, .02), (.02, .08, .25), (.5, .5, .52), (.75, .75, .75), (.6, .12, .01), (.04, .05, .06), (.72, .72, .72)]
foco = opcao('--rosto', 1, None)  # altura do centro (m): chega perto, um rosto por coluna
saida, arqs = args[0], args[1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
cena = bpy.context.scene
colunas = min(4, len(arqs))
larg = alt = 0.4
raizes = []
if anim:
    bpy.ops.import_scene.gltf(filepath=anim[0])
    for o in list(bpy.data.objects):
        for t in (o.animation_data.nla_tracks if o.animation_data else []):
            for f in t.strips:
                f.action.use_fake_user = True
        bpy.data.objects.remove(o)
for n, a in enumerate(arqs):
    antes = set(bpy.data.objects)
    clipe, fase = clipes[n % len(clipes)], fases[n % len(fases)]
    if not anim:
        for ac in list(bpy.data.actions):
            bpy.data.actions.remove(ac)
    bpy.ops.import_scene.gltf(filepath=a)
    novos = [o for o in bpy.data.objects if o not in antes]
    nome = os.path.basename(a)[:-4]
    raiz = bpy.data.objects.new(f'r{n}', None)
    cena.collection.objects.link(raiz)
    raizes.append(raiz)
    for o in [o for o in novos if o.parent is None]:
        o.parent = raiz
    for o in novos:
        if o.type == 'ARMATURE' and (anim or o.animation_data):
            o.animation_data or o.animation_data_create()
            ac = next((x for x in bpy.data.actions if x.name.startswith(clipe)), None)
            for t in o.animation_data.nla_tracks:
                t.mute = True
            if ac:
                o.animation_data.action = ac
                if hasattr(o.animation_data, 'action_slot') and ac.slots:
                    o.animation_data.action_slot = ac.slots[0]
                i, f = ac.frame_range
                q = i + (f - i) * float(fase)
                cena.frame_set(int(q), subframe=q % 1)
                fixa = [(b, b.matrix_basis.copy()) for b in o.pose.bones]  # cada pessoa guarda a própria fase
                o.animation_data_clear()
                for b, m in fixa:
                    b.matrix_basis = m
        if o.type != 'MESH':
            continue
        base = o.data.name.split('.')[0]
        if base in ('perto', 'longe') and base != malha.replace('corpo_', ''):
            bpy.data.objects.remove(o)
            continue
        if base.startswith('corpo_') and base != malha:
            bpy.data.objects.remove(o)
            continue
        if base.startswith('roda_'):
            if base != malha.replace('corpo', 'roda') or nome not in RODAS:
                bpy.data.objects.remove(o)
                continue
            x, z, b, _, *zt = RODAS[nome]
            for sx in (1, -1) if x else (1,):
                for sz in (1, -1):
                    c = o.copy()
                    cena.collection.objects.link(c)
                    c.rotation_mode = 'XYZ'
                    c.rotation_euler = (0, math.pi / 2, 0)
                    c.location = (sx * x, -z if sz > 0 else -zt[0] if zt else z, b + 0.08)
        if abre and base == 'corpo_perto' or abre and base == 'vidros_perto':
            abre_portas(o, os.path.join(os.path.dirname(a), 'carros.txt'), nome)
        larg = max(larg, *(abs(v.co.x) + abs(v.co.y) for v in o.data.vertices))
        alt = max(alt, *(v.co.z for v in o.data.vertices))
        if base.startswith('vidros'):
            o.data.materials[0] = o.data.materials[0].copy()  # só o vidro fica transparente
        for m in o.data.materials:
            bs = m.node_tree.nodes['Principled BSDF']
            bs.inputs['Roughness'].default_value = 0.3 if base.startswith('corpo') else 0.8
            if base.startswith('vidros'):
                bs.inputs['Alpha'].default_value = 0.35
                bs.inputs['Roughness'].default_value = 0.05
            if o.data.color_attributes and len(o.data.uv_layers) > 0 and base.startswith(('corpo', 'roda', 'vidros')):
                nos, liga = m.node_tree.nodes, m.node_tree.links
                c = nos.new('ShaderNodeVertexColor')
                c.layer_name = o.data.color_attributes[0].name
                uv = nos.new('ShaderNodeUVMap')
                uv.uv_map = o.data.uv_layers[-1].name
                sep = nos.new('ShaderNodeSeparateXYZ')
                inv = nos.new('ShaderNodeMath')
                inv.operation = 'SUBTRACT'
                inv.inputs[0].default_value = 1  # o importador inverte o V
                mx = nos.new('ShaderNodeMix')
                mx.data_type = 'RGBA'
                mx.blend_type = 'MULTIPLY'
                mx.inputs[7].default_value = (*TINTAS[n % 7], 1)
                liga.new(uv.outputs[0], sep.inputs[0])
                liga.new(sep.outputs[1], inv.inputs[1])
                liga.new(inv.outputs[0], mx.inputs[0])
                liga.new(c.outputs['Color'], mx.inputs[6])
                liga.new(mx.outputs[2], bs.inputs['Base Color'])
        if base.startswith('roda_'):
            bpy.data.objects.remove(o)
passo = larg * 1.7
linhas = (len(arqs) + colunas - 1) // colunas
for n, o in enumerate(raizes):
    o.rotation_euler.z = math.radians(giro)
    o.location = ((n % colunas) * passo, (n // colunas) * passo * 1.35, 0)
luz = bpy.data.lights.new('sol', 'SUN')
luz.energy = 2.6
luz.angle = 0.1
o = bpy.data.objects.new('sol', luz)
o.rotation_euler = (0.75, 0.3, 0.4)
cena.collection.objects.link(o)
m = bpy.data.worlds.new('c')
cena.world = m
m.use_nodes = True
m.node_tree.nodes['Background'].inputs[0].default_value = (0.42, 0.5, 0.6, 1)
m.node_tree.nodes['Background'].inputs[1].default_value = 0.8
cam = bpy.data.cameras.new('c')
cam.type = 'ORTHO'
c = bpy.data.objects.new('c', cam)
cena.collection.objects.link(c)
cena.camera = c
inc = math.radians(74)
prof = passo * 1.35 * math.cos(inc)
altura = (linhas - 1) * prof + alt + larg * 0.8
cam.ortho_scale = max(passo * colunas, altura)
c.location = ((colunas - 1) * passo / 2, (linhas - 1) * passo * 0.675 - 20 * math.sin(inc), alt * 0.4 + 20 * math.cos(inc))
c.rotation_euler = (inc, 0, 0)
if foco:
    for n, o in enumerate(raizes):
        o.location = (n * 0.42, 0, 0)
    cam.ortho_scale = 0.42 * len(raizes)
    c.location = (0.21 * (len(raizes) - 1), -20, float(foco[0]))
    c.rotation_euler = (math.radians(90), 0, 0)
    passo, colunas, altura = 0.42, len(raizes), 0.42
r = cena.render
r.engine = 'CYCLES'
cena.cycles.samples = 20
cena.cycles.use_denoising = False
r.resolution_x = int(1600 * min(1, passo * colunas / altura))
r.resolution_y = int(1600 * min(1, altura / (passo * colunas)))
r.filepath = saida
cena.view_settings.view_transform = 'Standard'
bpy.ops.render.render(write_still=True)
