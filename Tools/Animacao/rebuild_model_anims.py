# -*- coding: utf-8 -*-
"""U09.3: regenera os FBXs de animacao de monstros/NPCs/VFX do acervo aplicando:
- LockPositions (X/Y do osso raiz travados em acoes de caminhada -> sem root motion/salto no loop);
- quadro extra de fechamento (loops copiam o frame 0; one-shot repetem o ultimo frame para hold),
  reproduzindo o modulo totalFrames / timer do cliente Xulek.
Executar no Blender 5.3: blender --background --factory-startup --python rebuild_model_anims.py
"""
import bpy, os, sys, json, time, traceback
from mathutils import Vector
from pathlib import Path

U = r'C:\Users\Usuario\Desktop\Source Age Of Aether\Unreal\AgeOfAether'
ROOT = r'C:\Users\Usuario\Desktop\Source Age Of Aether'
DATA = os.path.join(ROOT, 'Muserver', 'MuServer + Cliente + Souce', 'SEASON 6', 'ClienteX603_OGOCX', 'Data')
OUT_U09 = os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'WorldU09', 'fbx')
TEX_U09 = os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'WorldU09', 'textures')
OUT_CONS = os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'Consolidacao', 'fbx')
TEX_CONS = os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'Consolidacao', 'textures')
SCRIPTS = os.path.join(U, 'Tools', 'ReuseAudit')
sys.path.insert(0, SCRIPTS)
import importlib.util
spec = importlib.util.spec_from_file_location('bmv2', os.path.join(SCRIPTS, 'bmd_to_blender_v2.py'))
B = importlib.util.module_from_spec(spec); spec.loader.exec_module(B)
import xulek_common as XC

JOBS = [
    dict(name='Monster02', src='Monster/Monster02.bmd', out_dir=OUT_U09, tex_dir=TEX_U09, prefix='Monster02', counts=7, loops={0, 1, 2}, clip_fmt='%s_Act%02d.fbx'),
    dict(name='Monster09', src='Monster/Monster09.bmd', out_dir=OUT_U09, tex_dir=TEX_U09, prefix='Monster09', counts=7, loops={0, 1, 2}, clip_fmt='%s_Act%02d.fbx'),
    dict(name='Monster06', src='Monster/Monster06.bmd', out_dir=OUT_CONS, tex_dir=TEX_CONS, prefix='Monster06', counts=7, loops={0, 1, 2}, clip_fmt='%s_Act%02d.fbx'),
    dict(name='NPC_Smith', src='NPC/Smith01.bmd', out_dir=OUT_U09, tex_dir=TEX_U09, prefix='NPC_Smith', counts=3, loops={0}, clip_fmt='%s_Act%02d.fbx'),
    dict(name='NPC_ElfMerchant', src='NPC/ElfMerchant01.bmd', out_dir=OUT_U09, tex_dir=TEX_U09, prefix='NPC_ElfMerchant', counts=2, loops={0}, clip_fmt='%s_Act%02d.fbx'),
    dict(name='NPC_Breeder', src='NPC/Breeder.bmd', out_dir=OUT_CONS, tex_dir=TEX_CONS, prefix='NPC_Breeder', counts=2, loops={0}, clip_fmt='%s_Act%02d.fbx'),
    dict(name='Wing02', src='Item/Wing02.bmd', out_dir=OUT_CONS, tex_dir=TEX_CONS, prefix='Wing02', counts=1, loops={0}, clip_fmt='%s_Act%02d.fbx'),
    dict(name='Vfx_FlameStrike', src='Effect/FlameStrike.bmd', out_dir=OUT_CONS, tex_dir=TEX_CONS, prefix='Vfx_FlameStrike', counts=1, loops=set(), clip_fmt='%s_Act%02d.fbx'),
]


def bake_action2(arm_obj, bones, names, rest_world, action_idx, clip_name, loop, lock_positions):
    arm_obj.animation_data_create()
    rest_local = {}
    for bi, b in enumerate(bones):
        if b['dummy']:
            continue
        p = b['parent']
        rest_local[bi] = (rest_world[p].inverted() @ rest_world[bi]) if (p >= 0 and not bones[p]['dummy']) else rest_world[bi]
    non_dummy = [bi for bi, b in enumerate(bones) if not b['dummy']]
    nsrc = len(bones[non_dummy[0]]['keys'][action_idx]['positions'])
    nkeys = nsrc + 1
    act = bpy.data.actions.new(clip_name)
    act.use_fake_user = True
    arm_obj.animation_data.action = act
    prev_quats = {}
    for frame in range(nkeys):
        src = frame if frame < nsrc else (0 if loop else nsrc - 1)
        for bi in non_dummy:
            data = bones[bi]['keys'][action_idx]
            pos = data['positions'][src]
            rot = data['rotations'][src]
            if lock_positions and bi == 0:
                p0 = data['positions'][0]
                pos = (p0[0], p0[1], pos[2])
            D = B.local_matrix(pos, rot)
            basis = rest_local[bi].inverted() @ D
            loc, quat, scale = basis.decompose()
            prev = prev_quats.get(bi)
            if prev is not None and quat.dot(prev) < 0.0:
                quat.negate()
            prev_quats[bi] = quat.copy()
            pb = arm_obj.pose.bones[names[bi]]
            pb.rotation_mode = 'QUATERNION'
            pb.location = loc
            pb.rotation_quaternion = quat
            pb.scale = (1.0, 1.0, 1.0)
            pb.keyframe_insert(data_path='location', frame=frame, group=names[bi])
            pb.keyframe_insert(data_path='rotation_quaternion', frame=frame, group=names[bi])
    try:
        act.use_frame_range = True
        act.frame_start = 0
        act.frame_end = nkeys - 1
    except Exception:
        pass
    return nkeys, nsrc


def export_clip(arm_obj, mesh_objs, act, out_fbx, nkeys, clip_name):
    bpy.context.scene.render.fps = 30
    arm_obj.animation_data.action = act
    bpy.context.scene.frame_start = 0
    bpy.context.scene.frame_end = max(0, nkeys - 1)
    bpy.context.scene.frame_set(0)
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.context.scene.name = 'AOA_Armature|' + clip_name
    bpy.ops.object.select_all(action='DESELECT')
    arm_obj.select_set(True)
    for o in mesh_objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj
    if os.path.exists(out_fbx):
        os.unlink(out_fbx)
    res = bpy.ops.export_scene.fbx(
        filepath=out_fbx, use_selection=True, object_types={'ARMATURE', 'MESH'},
        add_leaf_bones=False, bake_anim=True, bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False, bake_anim_use_all_bones=True,
        bake_anim_force_startend_keying=True, bake_anim_step=1.0, bake_anim_simplify_factor=0.0,
        path_mode='COPY', embed_textures=False, axis_forward='-Z', axis_up='Y',
        global_scale=1.0, apply_unit_scale=True, apply_scale_options='FBX_SCALE_ALL',
        use_space_transform=True, primary_bone_axis='Y', secondary_bone_axis='X',
        mesh_smooth_type='FACE', use_metadata=False, use_mesh_modifiers=False)
    if 'FINISHED' not in res or not os.path.isfile(out_fbx):
        raise RuntimeError('export failed ' + out_fbx)


def main():
    report = dict(timestamp=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()), jobs=[], status='OK')
    for job in JOBS:
        started = time.time()
        rec = dict(name=job['name'], clips=[], status='pending')
        try:
            src = os.path.join(DATA, job['src'])
            data, ver, dec = XC.load_bmd_bytes(src)
            bmd = B.parse_bmd_v10(data)
            B.reset_scene()
            arm_obj, mesh_objs, mat_cache, clips, warnings, names, rest_world = B.import_bmd(
                data, bmd, job['tex_dir'], job['prefix'], 30.0)
            arm_obj.animation_data_clear()
            for a in list(bpy.data.actions):
                bpy.data.actions.remove(a)
            bones = bmd['bones']
            for ai in range(job['counts']):
                clip_name = '%s_Act%02d' % (job['prefix'], ai)
                act_info = bmd['actions'][ai]
                nkeys, nsrc = bake_action2(arm_obj, bones, names, rest_world, ai, clip_name,
                                            loop=(ai in job['loops']), lock_positions=bool(act_info['lock']))
                act = bpy.data.actions.get(clip_name)
                out_fbx = os.path.join(job['out_dir'], job['clip_fmt'] % (job['prefix'], ai))
                export_clip(arm_obj, mesh_objs, act, out_fbx, nkeys, clip_name)
                rec['clips'].append(dict(action=ai, clip=clip_name, lock=bool(act_info['lock']), loop=(ai in job['loops']),
                                         src_keys=nsrc, keys=nkeys, fbx=out_fbx, bytes=os.path.getsize(out_fbx)))
            rec['status'] = 'OK'; rec['duration_s'] = round(time.time() - started, 2)
            rec['warnings'] = warnings[:3]
            print('AOA_REANIM', job['name'], 'OK', len(rec['clips']), 'clips', rec['duration_s'], 's')
        except Exception as e:
            rec['status'] = 'ERROR'; rec['error'] = str(e)[:300]
            print('AOA_REANIM', job['name'], 'ERROR', str(e)[:200]); traceback.print_exc()
            report['status'] = 'ERROR'
        report['jobs'].append(rec)
    rep = os.path.join(OUT_CONS, 'u093_anim_rebuild_report.json')
    open(rep, 'w', encoding='utf-8').write(json.dumps(report, indent=2, ensure_ascii=False))
    print('AOA_REANIM_DONE', report['status'], rep)


if __name__ == '__main__':
    main()

