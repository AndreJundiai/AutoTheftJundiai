"""Confere a instalação do estúdio: cria uma pessoa pelo MPFB2, gera o rig do Rigify, mexe um braço, passa por GLB e valida com a Khronos.

    testar_estudio.py     código 0 se tudo funcionar. Não toca nos arquivos do jogo.
"""
import os
import subprocess
import tempfile

import numpy as np

import _comum as C


def main(_a):
    import bpy  # antes dos outros: é ele que traz addon_utils e o Rigify
    import addon_utils

    import _extensoes
    print(f'Blender {bpy.app.version_string}')
    C.limpa()
    S = _extensoes.mpfb()
    pasta = tempfile.mkdtemp(prefix='atj-estudio-')
    corpo = S.HumanService.create_human()
    meta = S.HumanService.add_builtin_rig(corpo, 'rigify.human')
    rig = S.RigService.generate_rigify_rig(meta, name='teste')
    assert rig is not None and len(rig.data.bones) > 500, 'o Rigify não gerou o rig'
    print(f'MPFB2: corpo com {len(corpo.data.vertices)} vértices · Rigify: {len(rig.data.bones)} ossos')

    def forma():
        ev = corpo.evaluated_get(bpy.context.evaluated_depsgraph_get())
        a = np.empty(len(ev.data.vertices) * 3)
        ev.data.vertices.foreach_get('co', a)
        return a.reshape(-1, 3).copy()
    antes = forma()
    rig.pose.bones['upper_arm_parent.L']['IK_FK'] = 1.0
    b = rig.pose.bones['upper_arm_fk.L']
    b.rotation_mode = 'XYZ'
    b.rotation_euler = (0, 0, -0.8)
    bpy.context.view_layer.update()
    andou = np.linalg.norm(forma() - antes, axis=1)
    assert andou.max() > 0.2 and np.median(andou) < 0.01, 'o controle do braço não move só o braço'
    print(f'pele: a mão andou {andou.max():.2f} m com o controle do braço; o resto do corpo ficou parado')
    glb = os.path.join(pasta, 'teste.glb')
    bpy.ops.object.select_all(action='DESELECT')
    for o in (corpo, rig):
        o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=glb, use_selection=True, export_def_bones=True, export_animations=False)
    n = len([o for o in bpy.data.objects if o.type == 'MESH'])
    C.limpa()
    bpy.ops.import_scene.gltf(filepath=glb)
    assert n and any(o.type == 'ARMATURE' for o in bpy.data.objects), 'o GLB voltou sem esqueleto'
    print(f'GLB: {os.path.getsize(glb) // 1024} KB, ida e volta ok')
    for m in ('io_scene_fbx', 'io_anim_bvh'):
        assert addon_utils.enable(m) is not None, f'falta o módulo {m}'
    assert hasattr(bpy.ops.wm, 'fbx_import') and hasattr(bpy.ops.wm, 'obj_import')
    print('FBX, OBJ e BVH: ok')
    val = os.path.join(os.environ.get('ATJ_ESTUDIO', ''), 'node')
    if os.path.isdir(os.path.join(val, 'node_modules', 'gltf-validator')):
        js = '''const v=require(process.argv[1]+"/node_modules/gltf-validator"),f=require("fs");let ruim=0;
(async()=>{for(const a of process.argv.slice(2)){const r=await v.validateBytes(new Uint8Array(f.readFileSync(a)));ruim+=r.issues.numErrors;
if(r.issues.numErrors)console.log(a,r.issues.messages.filter(m=>m.severity===0).slice(0,3));}
console.log("glTF (Khronos): "+(process.argv.length-2)+" arquivos, "+ruim+" erros");process.exit(ruim?1:0)})()'''
        arqs = [os.path.join(C.PESSOAS, a) for a in sorted(os.listdir(C.PESSOAS)) if a.endswith('.glb')]
        if subprocess.run(['node', '-e', js, val, glb, *arqs]).returncode:
            raise SystemExit('ERRO: o validador da Khronos reprovou um modelo')
    else:
        print('glTF (Khronos): validador não instalado, pulei')
    print('estúdio: tudo certo')
    return 0


if __name__ == '__main__':
    C.rodar(main)
