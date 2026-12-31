# -*- coding: utf-8 -*-
"""Consolidacao FASE 2/3/4 - Blade Knight (set 102) sobre esqueleto/acoes originais player.bmd.

Convencao de rotacao: XYZ (Rz@Ry@Rx) = Xulek MathUtils.AngleQuaternion + Matrix.CreateFromQuaternion.
Saidas (somente sob Tools/BlenderPipeline/Output/PlayerClass/):
  fbx/PlayerHero_ActNN.fbx        armature player.bmd + corpo base (set 01) + 1 acao original
  fbx/PlayerHero_Base*.fbx        armature + peca base (set 01) individual (sem anim)
  fbx/PlayerHero_Equip*.fbx       armature + peca de equipamento (set 102) individual (sem anim)
  previews/*.png                  renders EEVEE de validacao
  build_player_assets_report.json manifesto
"""
import bpy, json, math, os, sys, time, hashlib
from pathlib import Path
from mathutils import Vector, Euler, Matrix

U = r'C:\Users\Usuario\Desktop\Source Age Of Aether\Unreal\AgeOfAether'
SCRIPTS = os.path.join(U, 'Tools', 'ReuseAudit')
sys.path.insert(0, SCRIPTS)
import importlib.util
spec = importlib.util.spec_from_file_location('bmv2', os.path.join(SCRIPTS, 'bmd_to_blender_v2.py'))
B = importlib.util.module_from_spec(spec); spec.loader.exec_module(B)
import xulek_common as XC

DATA = r'C:\Users\Usuario\Desktop\Source Age Of Aether\Muserver\MuServer + Cliente + Souce\SEASON 6\ClienteX603_OGOCX\Data'
PLAYER_BMD = os.path.join(DATA, 'Player', 'player.bmd')
TEX_DIRS = [
    os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'PlayerSet102', 'textures'),
    os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'Consolidacao', 'textures'),
]
OUT_ROOT = os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'PlayerClass')
FBX_DIR = os.path.join(OUT_ROOT, 'fbx')
PREV_DIR = os.path.join(OUT_ROOT, 'previews')
os.makedirs(FBX_DIR, exist_ok=True)
os.makedirs(PREV_DIR, exist_ok=True)
FPS = 30.0

# U13 auditoria corpo: corpo base ORIGINAL da classe = partes Class202 (Xulek UpdateBodyPartClassesAsync: HelmClass/ArmorClass/PantClass/GloveClass/BootClass + classe). NAO usar ArmorMale01 (set 01 e armadura).
BASE_PIECES = [('Armor', 'ArmorClass202'), ('Helm', 'HelmClass202'), ('Glove', 'GloveClass202'), ('Pant', 'PantClass202'), ('Boot', 'BootClass202')]
EQUIP_PIECES = [('Armor', 'ArmorMale102'), ('Helm', 'HelmMale102'), ('Glove', 'GloveMale102'), ('Pant', 'PantMale102'), ('Boot', 'BootMale102')]

# (out_index, label, player.bmd action index, enum name from Xulek PlayerAction)
CLIPS = [
    (0, 'Idle', 4, 'PlayerStopSword'),
    (1, 'Walk', 17, 'PlayerWalkSword'),
    (2, 'Attack', 39, 'PlayerAttackSwordRight1'),
    (3, 'Skill', 60, 'PlayerAttackSkillSword1'),
    (4, 'Hit', 141, 'PlayerShock'),
    (5, 'Death', 231, 'PlayerDie1'),
    (6, 'Run', 26, 'PlayerRunSword'),
    (7, 'Attack2', 40, 'PlayerAttackSwordRight2'),
    (8, 'Attack3', 41, 'PlayerAttackSwordLeft1'),
    (9, 'Attack4', 42, 'PlayerAttackSwordLeft2'),
    (10, 'Skill2', 61, 'PlayerAttackSkillSword2'),
    (11, 'TwoHandIdle', 5, 'PlayerStopTwoHandSword'),
    (12, 'TwoHandWalk', 18, 'PlayerWalkTwoHandSword'),
    (13, 'TwoHandRun', 28, 'PlayerRunTwoHandSword'),
    (14, 'TwoHandAttack', 43, 'PlayerAttackTwoHandSword1'),
    (15, 'TwoHandSkill', 65, 'PlayerAttackSkillWheel'),
    (16, 'TwoHandAttack2', 44, 'PlayerAttackTwoHandSword2'),
    (17, 'TwoHandAttack3', 45, 'PlayerAttackTwoHandSword3'),
]


def sha(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for ch in iter(lambda: f.read(1 << 20), b''):
            h.update(ch)
    return h.hexdigest()


def find_texture(stem):
    for d in TEX_DIRS:
        p = os.path.join(d, stem + '.png')
        if os.path.isfile(p):
            return p
    return None


def make_material(tag, tex_ref, cache):
    stem = Path(tex_ref.replace('\\', '/')).stem if tex_ref else 'notex'
    key = (tag, stem.lower())
    if key in cache:
        return cache[key]
    mat = bpy.data.materials.new('AOA_%s_%s' % (tag, stem))
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get('Principled BSDF')
    if bsdf is None:
        bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
        out = nt.nodes.get('Material Output') or nt.nodes.new('ShaderNodeOutputMaterial')
        nt.links.new(bsdf.outputs[0], out.inputs[0])
    bsdf.inputs['Base Color'].default_value = (0.8, 0.8, 0.8, 1.0)
    bsdf.inputs['Roughness'].default_value = 0.55
    img_path = find_texture(stem)
    if img_path:
        tex = nt.nodes.new('ShaderNodeTexImage')
        img = bpy.data.images.load(img_path, check_existing=True)
        img.colorspace_settings.name = 'sRGB'
        tex.image = img
        nt.links.new(tex.outputs['Color'], bsdf.inputs['Base Color'])
        if 'Alpha' in tex.outputs and 'Alpha' in bsdf.inputs:
            nt.links.new(tex.outputs['Alpha'], bsdf.inputs['Alpha'])
    cache[key] = dict(material=mat, image_path=img_path)
    return cache[key]


def build_piece(prefix, tag, bmd_filename, arm_obj, bones, names, rest_world, name_world, mat_cache, missing):
    fpath = os.path.join(DATA, 'Player', bmd_filename)
    raw = open(fpath, 'rb').read()
    bmd = B.parse_bmd_v10(raw)
    objs = []
    for m in bmd['meshes']:
        verts = []
        for v in m['verts']:
            bi = v[0]
            b = bmd['bones'][bi] if 0 <= bi < len(bmd['bones']) else None
            if b is None:
                raise RuntimeError('%s invalid bone %s' % (bmd_filename, bi))
            cname = b['name']
            W = name_world.get(cname)
            if W is None:
                missing.add(cname)
                continue
            p = W @ Vector((v[1], v[2], v[3]))
            verts.append((p.x, p.y, p.z))
        if not verts:
            continue
        faces = []
        uvs = []
        for tri in m['tris']:
            vi = tri[1]; ui = tri[3]
            faces.append((vi[0], vi[1], vi[2]))
            for k in range(3):
                uvs.append((m['uvs'][ui[k]][0], m['uvs'][ui[k]][1]))
        mesh_name = '%s_%s_M%d' % (prefix, tag, m['index'])
        me = bpy.data.meshes.new(mesh_name)
        me.from_pydata(verts, [], faces)
        me.update()
        uvl = me.uv_layers.new(name='UVMap')
        for li, uv in enumerate(uvs):
            uvl.data[li].uv = uv
        try:
            me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
            me.update()
        except Exception:
            pass
        obj = bpy.data.objects.new(mesh_name, me)
        bpy.context.collection.objects.link(obj)
        mat_info = make_material(tag, m['texture'], mat_cache)
        me.materials.append(mat_info['material'])
        groups = {}
        for vi, v in enumerate(m['verts']):
            cname = bmd['bones'][v[0]]['name']
            if cname not in name_world:
                continue
            if cname not in groups:
                groups[cname] = obj.vertex_groups.new(name=cname)
            groups[cname].add([vi], 1.0, 'REPLACE')
        mod = obj.modifiers.new(name='Armature', type='ARMATURE')
        mod.object = arm_obj
        mod.use_vertex_groups = True
        obj.parent = arm_obj
        objs.append(dict(obj=obj, mesh_index=m['index'], texture=m['texture'], material=mat_info['material'].name,
                         texture_resolved=bool(mat_info['image_path']), vertices=len(verts), polygons=len(faces)))
    return objs


def bake_action(arm_obj, bones, names, rest_world, action_idx, clip_name, loop=True, lock_positions=False):
    """U09.3: reproduz fielmente a semantica de animacao do cliente (Xulek ModelObject.Animation):
    - acoes com LockPositions travam X/Y do osso raiz (elimina root motion que fazia o personagem
      'pular para tras' a cada loop de Walk/Run);
    - acrescenta 1 quadro final: para loops copia o quadro 0 (fecha o ciclo com interpolacao 6->0,
      igual ao modulo totalFrames do Xulek), para one-shot repete o ultimo quadro (hold do timer)."""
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
            b = bones[bi]
            data = b['keys'][action_idx]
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
    return nkeys


def clear_pose(arm_obj):
    if arm_obj.animation_data:
        arm_obj.animation_data_clear()
    for a in list(bpy.data.actions):
        bpy.data.actions.remove(a)
    for pb in arm_obj.pose.bones:
        pb.location = (0, 0, 0)
        pb.rotation_mode = 'QUATERNION'
        pb.rotation_quaternion = (1, 0, 0, 0)
        pb.scale = (1, 1, 1)


def export_fbx(path, arm_obj, mesh_objs, bake_anim, action_name=None, frame_end=0):
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.context.scene.render.fps = int(FPS)
    bpy.ops.object.select_all(action='DESELECT')
    arm_obj.select_set(True)
    for o in mesh_objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj
    if bake_anim and action_name:
        act = bpy.data.actions.get(action_name)
        if act is None:
            raise RuntimeError('action missing ' + action_name)
        arm_obj.animation_data.action = act
        bpy.context.scene.frame_start = 0
        bpy.context.scene.frame_end = max(0, int(frame_end))
        bpy.context.scene.frame_set(0)
        bpy.context.scene.name = 'AOA_Armature|%s' % action_name
    else:
        bpy.context.scene.frame_start = 0
        bpy.context.scene.frame_end = 0
        bpy.context.scene.frame_set(0)
        bpy.context.scene.name = 'AOA_Armature|Static'
    if os.path.exists(path):
        os.remove(path)
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False,
        bake_anim=bool(bake_anim), bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
        bake_anim_use_all_bones=True, bake_anim_force_startend_keying=True, bake_anim_step=1.0,
        bake_anim_simplify_factor=0.0, path_mode='COPY', embed_textures=False, axis_forward='-Z', axis_up='Y',
        global_scale=1.0, apply_unit_scale=True, apply_scale_options='FBX_SCALE_ALL', use_space_transform=True,
        primary_bone_axis='Y', secondary_bone_axis='X', mesh_smooth_type='FACE', use_metadata=False,
        use_mesh_modifiers=False)


def render_preview(path, arm_obj, mesh_objs, frame=0, action_name=None, res=512):
    sc = bpy.context.scene
    for eng in ('BLENDER_EEVEE', 'BLENDER_WORKBENCH'):
        try:
            sc.render.engine = eng
            break
        except Exception:
            pass
    sc.render.resolution_x = res
    sc.render.resolution_y = res
    if sc.world is None:
        sc.world = bpy.data.worlds.new('W')
    sc.world.use_nodes = True
    bg = sc.world.node_tree.nodes.get('Background')
    if bg:
        bg.inputs[0].default_value = (0.06, 0.07, 0.09, 1.0)
    if action_name:
        act = bpy.data.actions.get(action_name)
        if act:
            arm_obj.animation_data.action = act
    sc.frame_set(frame)
    bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get()
    pts = []
    for o in mesh_objs:
        ev = o.evaluated_get(dg)
        for c in ev.bound_box:
            pts.append(ev.matrix_world @ Vector(c))
    mn = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    mx = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    center = (mn + mx) * 0.5
    radius = max((mx - mn).length * 0.5, 1.0)
    camd = bpy.data.cameras.new('Cam')
    cam = bpy.data.objects.new('Cam', camd)
    sc.collection.objects.link(cam)
    camd.lens = 50
    dirv = Vector((1.0, -1.8, 0.45)).normalized()
    cam.location = center + dirv * radius * 3.0
    cam.rotation_euler = (center - cam.location).to_track_quat('-Z', 'Y').to_euler()
    sc.camera = cam
    sun = bpy.data.objects.new('Sun', bpy.data.lights.new('Sun', 'SUN'))
    sun.data.energy = 3.5
    sun.rotation_euler = (math.radians(50), 0, math.radians(35))
    sc.collection.objects.link(sun)
    fill = bpy.data.objects.new('Fill', bpy.data.lights.new('Fill', 'POINT'))
    fill.data.energy = 300 * max(1.0, radius / 100.0)
    fill.location = center + Vector((-radius * 1.5, -radius * 1.5, radius * 1.2))
    sc.collection.objects.link(fill)
    sc.render.filepath = path
    sc.render.image_settings.file_format = 'PNG'
    bpy.ops.render.render(write_still=True)
    for o in (cam, sun, fill):
        bpy.data.objects.remove(o, do_unlink=True)
    return dict(path=path, bytes=os.path.getsize(path), bbox_min=[round(x, 2) for x in mn], bbox_max=[round(x, 2) for x in mx])


def main():
    started = time.time()
    d, ver, dec = XC.load_bmd_bytes(PLAYER_BMD)
    pbmd = B.parse_bmd_v10(d)
    bones = pbmd['bones']
    names = B.unique_names(bones)
    rest_world = B.build_rest_world(bones, 0, 0)
    real_bones = [b for b in bones if not b['dummy']]
    name_world = {names[bi]: rest_world[bi] for bi, b in enumerate(bones) if not b['dummy']}
    print('PLAYER_BMD bones real=%d actions=%d meshes=%d order=%s' % (len(real_bones), pbmd['action_count'], pbmd['mesh_count'], B.ROTATION_ORDER))
    B.reset_scene()
    arm_obj = B.create_armature(bones, names, rest_world)
    arm_obj.name = 'AOA_Armature'
    mat_cache = {}
    missing = set()
    base_objs = []
    base_info = []
    for tag, fn in BASE_PIECES:
        objs = build_piece('PlayerHero_Base', tag, fn + '.bmd', arm_obj, bones, names, rest_world, name_world, mat_cache, missing)
        for o in objs:
            base_objs.append(o['obj'])
            base_info.append(dict(set='base01', piece=fn, tag=tag, mesh=o['mesh_index'], texture=o['texture'], material=o['material'],
                                  texture_resolved=o['texture_resolved'], vertices=o['vertices'], polygons=o['polygons']))
    equip_objs = []
    equip_info = []
    for tag, fn in EQUIP_PIECES:
        objs = build_piece('PlayerHero_Equip', tag, fn + '.bmd', arm_obj, bones, names, rest_world, name_world, mat_cache, missing)
        for o in objs:
            equip_objs.append(o['obj'])
            equip_info.append(dict(set='equip102', piece=fn, tag=tag, mesh=o['mesh_index'], texture=o['texture'], material=o['material'],
                                   texture_resolved=o['texture_resolved'], vertices=o['vertices'], polygons=o['polygons']))
    print('MISSING_BONES', sorted(missing))
    if missing:
        raise RuntimeError('missing bones in player.bmd: %s' % sorted(missing))
    print('BASE verts=%d polys=%d | EQUIP verts=%d polys=%d' % (
        sum(len(o.data.vertices) for o in base_objs), sum(len(o.data.polygons) for o in base_objs),
        sum(len(o.data.vertices) for o in equip_objs), sum(len(o.data.polygons) for o in equip_objs)))

    exports = []
    # 1) animation clips: armature + base body combined + single action
    all_meshes = base_objs + equip_objs
    LOOP_LABELS = {'Idle', 'Walk', 'Run', 'TwoHandIdle', 'TwoHandWalk', 'TwoHandRun'}
    for out_idx, label, action_idx, enum_name in CLIPS:
        clip_name = 'PlayerHero_Act%02d' % out_idx
        clear_pose(arm_obj)
        lock_positions = bool(pbmd['actions'][action_idx]['lock'])
        nkeys = bake_action(arm_obj, bones, names, rest_world, action_idx, clip_name,
                            loop=(label in LOOP_LABELS), lock_positions=lock_positions)
        out_fbx = os.path.join(FBX_DIR, clip_name + '.fbx')
        export_fbx(out_fbx, arm_obj, base_objs, True, clip_name, nkeys - 1)
        exports.append(dict(kind='clip', index=out_idx, label=label, source_action=action_idx, enum=enum_name, keys=nkeys,
                            fbx=out_fbx, bytes=os.path.getsize(out_fbx), sha256=sha(out_fbx)))
        print('EXPORTED clip', out_idx, label, action_idx, enum_name, nkeys, os.path.getsize(out_fbx))

    # 2) preview renders (Idle + selected poses) with full base+equip
    previews = []
    clear_pose(arm_obj)
    # bake Idle for preview
    nk = bake_action(arm_obj, bones, names, rest_world, 4, 'PreviewIdle')
    previews.append(dict(name='PlayerHero_class_idle', **render_preview(os.path.join(PREV_DIR, 'PlayerHero_class_idle.png'), arm_obj, all_meshes, 0, 'PreviewIdle')))
    for label, action_idx, frame_frac in [('run', 26, 0.5), ('attack', 39, 0.5), ('skill', 60, 0.5), ('death', 231, 0.6)]:
        clear_pose(arm_obj)
        nk = bake_action(arm_obj, bones, names, rest_world, action_idx, 'Preview_' + label)
        fr = int(round((nk - 1) * frame_frac))
        previews.append(dict(name='PlayerHero_class_' + label, **render_preview(os.path.join(PREV_DIR, 'PlayerHero_class_%s.png' % label), arm_obj, all_meshes, fr, 'Preview_' + label)))
        print('PREVIEW', label, 'frame', fr, 'keys', nk)

    # 3) individual piece FBXs (no animation)
    piece_exports = []
    for tag, fn in BASE_PIECES:
        clear_pose(arm_obj)
        objs = [o for o in base_objs if o.name.startswith('PlayerHero_Base_%s_' % tag)]
        out_fbx = os.path.join(FBX_DIR, 'PlayerHero_Base%s.fbx' % tag)
        export_fbx(out_fbx, arm_obj, objs, False)
        piece_exports.append(dict(kind='base_piece', tag=tag, piece=fn, meshes=len(objs), fbx=out_fbx, bytes=os.path.getsize(out_fbx), sha256=sha(out_fbx)))
        print('EXPORTED base piece', tag, len(objs), os.path.getsize(out_fbx))
    for tag, fn in EQUIP_PIECES:
        clear_pose(arm_obj)
        objs = [o for o in equip_objs if o.name.startswith('PlayerHero_Equip_%s_' % tag)]
        out_fbx = os.path.join(FBX_DIR, 'PlayerHero_Equip%s.fbx' % tag)
        export_fbx(out_fbx, arm_obj, objs, False)
        piece_exports.append(dict(kind='equip_piece', tag=tag, piece=fn, meshes=len(objs), fbx=out_fbx, bytes=os.path.getsize(out_fbx), sha256=sha(out_fbx)))
        print('EXPORTED equip piece', tag, len(objs), os.path.getsize(out_fbx))

    report = dict(
        tool='build_player_assets (Classe BladeKnight 202: corpo base Class202 + armadura equip set 102 + player.bmd skeleton/actions)',
        timestamp=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
        duration_s=round(time.time() - started, 2),
        rotation_order=B.ROTATION_ORDER,
        source=dict(player_bmd=PLAYER_BMD, player_bmd_sha256=sha(PLAYER_BMD), version=ver, decrypted=dec,
                    bones_real=len(real_bones), source_actions=pbmd['action_count']),
        bones_names=[names[bi] for bi, b in enumerate(bones) if not b['dummy']],
        base_pieces=base_info, equip_pieces=equip_info,
        clips=exports, pieces=piece_exports, previews=previews, status='OK')
    rep = os.path.join(OUT_ROOT, 'build_player_assets_report.json')
    open(rep, 'w', encoding='utf-8').write(json.dumps(report, indent=2, ensure_ascii=False))
    print('AETH_PLAYER_ASSETS_OK ' + rep)


if __name__ == '__main__':
    try:
        main()
    except Exception as e:
        import traceback
        traceback.print_exc()
        sys.exit(1)
