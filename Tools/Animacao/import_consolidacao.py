# -*- coding: utf-8 -*-
"""Consolidacao FASE 2-6: importa assets convertidos (XYZ) para o projeto Unreal.

Executar em UnrealEditor-Cmd:
  UnrealEditor-Cmd.exe AgeOfAether.uproject -run=pythonscript -script="import_consolidacao.py" -unattended -nop4 -nosplash
Estagios por env AOA_STAGE: player | pieces | monster | npc | wing | vfx | items | all (default all)
Relatorio: PROJECT_MEMORY/EVIDENCIAS/CONSOLIDACAO/import_consolidacao_report.json
"""
import json, os, time, traceback, unreal

ROOT = r'C:\Users\Usuario\Desktop\Source Age Of Aether'
UROOT = os.path.join(ROOT, 'Unreal', 'AgeOfAether')
OUT_PC = os.path.join(UROOT, 'Tools', 'BlenderPipeline', 'Output', 'PlayerClass', 'fbx')
OUT_CONS = os.path.join(UROOT, 'Tools', 'BlenderPipeline', 'Output', 'Consolidacao', 'fbx')
TEX_PC = os.path.join(UROOT, 'Tools', 'BlenderPipeline', 'Output', 'PlayerSet102', 'textures')
TEX_CONS = os.path.join(UROOT, 'Tools', 'BlenderPipeline', 'Output', 'Consolidacao', 'textures')
EV = os.path.join(UROOT, 'PROJECT_MEMORY', 'EVIDENCIAS', 'CONSOLIDACAO')
OUT = os.path.join(EV, 'import_consolidacao_report.json')
STAGE = os.environ.get('AOA_STAGE', 'all').lower()

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
REG = unreal.AssetRegistryHelpers.get_asset_registry()
started = time.time()
report = dict(tool='Consolidacao importer', engine=unreal.SystemLibrary.get_engine_version(),
              timestamp=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()), stage=STAGE,
              stages={}, status='OK')


def log(m):
    unreal.log('AOA_CONS ' + str(m))


def exists(p):
    try:
        return bool(EAL.does_asset_exist(p))
    except Exception:
        return False


def folder_assets(folder):
    try:
        return sorted(str(ad.package_name) for ad in REG.get_assets_by_path(folder, recursive=True))
    except Exception:
        return []


def save(p):
    try:
        EAL.save_asset(p, only_if_is_dirty=False)
    except Exception as e:
        log('save warn %s %s' % (p, e))


def delete_folder(folder):
    deleted = []
    try:
        if EAL.does_directory_exist(folder):
            EAL.delete_directory(folder)
            deleted.append('dir:' + folder)
    except Exception as e:
        log('delete_directory warn %s %s' % (folder, e))
    for p in folder_assets(folder):
        try:
            EAL.delete_asset(p); deleted.append(p)
        except Exception as e:
            log('delete warn %s %s' % (p, e))
    return deleted


def import_asset(src, folder, name, options=None, replace=True):
    rec = dict(src=src, package=folder + '/' + name, status='pending', error='')
    if not os.path.isfile(src):
        rec['status'] = 'missing_src'; return rec
    try:
        t = unreal.AssetImportTask()
        t.filename = src; t.destination_path = folder; t.destination_name = name
        t.replace_existing = bool(replace); t.replace_existing_settings = bool(replace)
        t.automated = True; t.save = True
        if options is not None:
            t.options = options
        AT.import_asset_tasks([t])
        try:
            rec['paths'] = [str(p) for p in t.get_editor_property('imported_object_paths')]
        except Exception:
            rec['paths'] = []
        rec['status'] = 'imported' if (rec['paths'] or exists(rec['package'])) else 'no_asset'
        for p in rec['paths']:
            if exists(p):
                save(p)
        log('IMPORT %s -> %s %s' % (os.path.basename(src), rec['package'], rec['status']))
    except Exception as e:
        rec['status'] = 'error'; rec['error'] = str(e)[:300]
        log('IMPORT EXC %s %s' % (src, e))
    return rec


def fbx_opts(skeletal=True, anims=True, skeleton_path=None, combine=True):
    o = unreal.FbxImportUI()
    o.import_mesh = True
    o.import_as_skeletal = bool(skeletal)
    o.import_animations = bool(anims)
    o.import_materials = False
    o.import_textures = False
    o.automated_import_should_detect_type = False
    if skeletal:
        o.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
        try:
            o.skeletal_mesh_import_data.combine_meshes = bool(combine)
            o.skeletal_mesh_import_data.import_morph_targets = False
            o.skeletal_mesh_import_data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
        except Exception as e:
            log('skel opt warn ' + str(e))
        if anims:
            try:
                o.anim_sequence_import_data.import_bone_tracks = True
                o.anim_sequence_import_data.remove_redundant_keys = False
            except Exception as e:
                log('anim opt warn ' + str(e))
        if skeleton_path:
            try:
                sk = unreal.load_asset(skeleton_path)
                if sk:
                    o.skeleton = sk
                    log('skeleton set %s -> %s' % (skeleton_path, sk.get_name()))
                else:
                    log('skeleton NOT FOUND ' + skeleton_path)
            except Exception as e:
                log('skeleton opt warn ' + str(e))
    else:
        o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        try:
            o.static_mesh_import_data.combine_meshes = True
            o.static_mesh_import_data.auto_generate_collision = False
            o.static_mesh_import_data.generate_lightmap_u_vs = False
        except Exception as e:
            log('static opt warn ' + str(e))
    return o


def make_material(name, folder, tex_path, masked=False, emissive=0.18, two_sided=True):
    pkg = folder + '/' + name
    info = dict(name=name, package=pkg, texture=tex_path, status='pending', error='')
    try:
        if exists(pkg):
            EAL.delete_asset(pkg)
        mat = AT.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
        if not mat:
            raise RuntimeError('create_asset None')
        tex = unreal.load_asset(tex_path)
        if not tex:
            raise RuntimeError('texture missing ' + tex_path)
        mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED if masked else unreal.BlendMode.BLEND_OPAQUE)
        mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
        mat.set_editor_property('two_sided', bool(two_sided))
        try:
            mat.set_editor_property('used_with_skeletal_mesh', True)
        except Exception:
            pass
        ts = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -420, -80)
        ts.set_editor_property('parameter_name', 'BaseColorTex')
        ts.set_editor_property('texture', tex)
        MEL.connect_material_property(ts, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
        if masked:
            MEL.connect_material_property(ts, 'A', unreal.MaterialProperty.MP_OPACITY_MASK)
        if emissive > 0:
            mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -220, 140)
            mul.set_editor_property('const_b', float(emissive))
            MEL.connect_material_expressions(ts, 'RGB', mul, 'A')
            MEL.connect_material_property(mul, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        MEL.recompile_material(mat)
        save(pkg)
        info['status'] = 'created'
        log('MAT ' + pkg)
    except Exception as e:
        info['status'] = 'error'; info['error'] = str(e)[:300]
        log('MAT EXC %s %s' % (pkg, e))
    return pkg


def assign_materials(mesh_path, mat_map, fallback_order=None):
    res = dict(mesh=mesh_path, slots=[], assigned=0, status='pending')
    try:
        mesh = unreal.load_asset(mesh_path)
        if not mesh:
            res['status'] = 'mesh_missing'; return res
        mats = list(mesh.get_editor_property('materials'))
        for i, sm in enumerate(mats):
            slot_name = str(sm.get_editor_property('material_slot_name'))
            chosen = None
            low = slot_name.lower()
            for key, mp in mat_map.items():
                if key.lower() in low:
                    chosen = mp; break
            if chosen is None and fallback_order and i < len(fallback_order):
                chosen = fallback_order[i]
            mo = unreal.load_asset(chosen) if chosen else None
            res['slots'].append(dict(index=i, slot=slot_name, material=chosen, ok=bool(mo)))
            if mo:
                sm.set_editor_property('material_interface', mo)
                mats[i] = sm
                res['assigned'] += 1
        mesh.set_editor_property('materials', mats)
        save(mesh_path)
        res['status'] = 'assigned' if res['assigned'] else 'nothing'
        try:
            b = mesh.get_bounds()
            res['bounds'] = dict(origin=[round(b.origin.x, 2), round(b.origin.y, 2), round(b.origin.z, 2)],
                                 extent=[round(b.box_extent.x, 2), round(b.box_extent.y, 2), round(b.box_extent.z, 2)])
        except Exception as eb:
            res['bounds_error'] = str(eb)
    except Exception as e:
        res['status'] = 'error'; res['error'] = str(e)[:300]
        log('ASSIGN EXC %s' % traceback.format_exc()[-300:])
    return res


def import_clip_series(fbx_paths, folder, mesh_name, anim_prefix, anim_names, mat_map=None, fallback_order=None):
    """Fresh-import pattern validated in R03-P: each FBX has mesh+skeleton+single take; rename take; delete temp mesh except last."""
    imports = []
    n = len(fbx_paths)
    for i, src in enumerate(fbx_paths):
        e = import_asset(src, folder, mesh_name, fbx_opts(True, True), True)
        srcp = folder + '/' + mesh_name + '_Anim'
        dstp = folder + '/' + anim_prefix + anim_names[i]
        try:
            if exists(srcp):
                if exists(dstp):
                    try:
                        if unreal.load_asset(dstp) is not None:
                            EAL.delete_asset(dstp)
                    except Exception:
                        pass
                ok = EAL.rename_asset(srcp, dstp)
                e['renamed_to'] = dstp if ok else 'rename_failed'
                if ok:
                    save(dstp)
                if i < n - 1 and ok:
                    tmp = folder + '/' + mesh_name
                    if exists(tmp):
                        EAL.delete_asset(tmp)
                        e['deleted_tmp'] = tmp
            else:
                e['renamed_to'] = 'source_missing'
        except Exception as ex:
            e['renamed_to'] = 'exc:' + str(ex)[:140]
            log('ANIM EXC %s' % ex)
        imports.append(e)
    assign = None
    if mat_map is not None:
        assign = assign_materials(folder + '/' + mesh_name, mat_map, fallback_order)
    return imports, assign


def stage_player():
    st = dict(name='player', imports=[], textures=[], materials=[], assign={})
    FOLDER = '/Game/AgeOfAether/Characters/PlayerHero'
    TEX_FOLDER = '/Game/AgeOfAether/Textures/Characters/PlayerHero'
    MAT_FOLDER = '/Game/AgeOfAether/Materials'
    if os.environ.get('AOA_CLEAN', '0') == '1':
        st['deleted'] = delete_folder(FOLDER)
    # textures: set 102 (existing 8) + base set 01 (9 new)
    set102 = ['SWING01043643201311', 'SWING01043643201312', 'SWING01043643201313', 'SWING01043643201314',
              'SWING01043643201315', 'SkinClass301', 'BK09085516201359', 'BK09085516201362']
    base01 = ['hide', 'upper_02_m', 'skin_barbarian_01', 'upper_02b_m', 'head_02', 'gloves_02', 'lower_02_m', 'hide_m', 'boots_02']
    mat_map = {}
    for stem in set102:
        pkg = TEX_FOLDER + '/T_PlayerHero_' + stem
        if not exists(pkg):
            e = import_asset(os.path.join(TEX_PC, stem + '.png'), TEX_FOLDER, 'T_PlayerHero_' + stem, None)
            st['textures'].append(e)
        mat_map[stem.lower()] = MAT_FOLDER + '/M_AOA_Player_' + stem
        if not exists(mat_map[stem.lower()]):
            st['materials'].append(make_material('M_AOA_Player_' + stem, MAT_FOLDER, pkg))
    for stem in base01:
        pkg = TEX_FOLDER + '/T_PlayerHero_Base_' + stem
        e = import_asset(os.path.join(TEX_CONS, stem + '.png'), TEX_FOLDER, 'T_PlayerHero_Base_' + stem, None)
        st['textures'].append(e)
        mat_map[stem.lower()] = MAT_FOLDER + '/M_AOA_Player_Base_' + stem
        st['materials'].append(make_material('M_AOA_Player_Base_' + stem, MAT_FOLDER, pkg))
    # clips
    clip_names = ['Act%02d' % i for i in range(18)]
    fbx = [os.path.join(OUT_PC, 'PlayerHero_%s.fbx' % c) for c in clip_names]
    imports, assign = import_clip_series(fbx, FOLDER, 'PlayerHero', 'PlayerHero_', clip_names, mat_map)
    st['imports'] = imports
    st['assign'] = assign
    st['assets'] = folder_assets(FOLDER)
    return st


def stage_pieces():
    st = dict(name='pieces', imports=[], assign={})
    FOLDER = '/Game/AgeOfAether/Characters/PlayerHero'
    SKEL = FOLDER + '/PlayerHero_Skeleton'
    MAT_FOLDER = '/Game/AgeOfAether/Materials'
    mat_map = {}
    for stem in ['hide', 'upper_02_m', 'skin_barbarian_01', 'upper_02b_m', 'head_02', 'gloves_02', 'lower_02_m', 'hide_m', 'boots_02']:
        mat_map[stem.lower()] = MAT_FOLDER + '/M_AOA_Player_Base_' + stem
    for stem in ['SWING01043643201311', 'SWING01043643201312', 'SWING01043643201313', 'SWING01043643201314',
                 'SWING01043643201315', 'SkinClass301', 'BK09085516201359', 'BK09085516201362']:
        mat_map[stem.lower()] = MAT_FOLDER + '/M_AOA_Player_' + stem
    for tag in ['Helm', 'Armor', 'Glove', 'Pant', 'Boot']:
        for kind in ['Base', 'Equip']:
            name = 'PlayerHero_%s%s' % (kind, tag)
            src = os.path.join(OUT_PC, name + '.fbx')
            e = import_asset(src, FOLDER, name, fbx_opts(True, False, skeleton_path=SKEL), True)
            st['imports'].append(e)
            st['assign'][name] = assign_materials(FOLDER + '/' + name, mat_map)
    st['assets'] = folder_assets(FOLDER)
    return st


def stage_monster():
    st = dict(name='monster', imports=[], assign={})
    FOLDER = '/Game/AgeOfAether/Characters/Monster06'
    MAT_FOLDER = '/Game/AgeOfAether/Materials'
    if os.environ.get('AOA_CLEAN', '0') == '1':
        st['deleted'] = delete_folder(FOLDER)
    mat_map = {
        'armor_lower2': MAT_FOLDER + '/M_AOA_armor_lower2', 'armor_up2': MAT_FOLDER + '/M_AOA_armor_up2',
        'gloves2': MAT_FOLDER + '/M_AOA_gloves2', 'boots2': MAT_FOLDER + '/M_AOA_boots2', 'helmet2': MAT_FOLDER + '/M_AOA_helmet2'}
    fbx = [os.path.join(OUT_CONS, 'Monster06_Act%02d.fbx' % i) for i in range(7)]
    names = ['Act%02d' % i for i in range(7)]
    imports, assign = import_clip_series(fbx, FOLDER, 'Monster06', 'Monster06AOA_Armature_Monster06_', names, mat_map)
    st['imports'] = imports
    st['assign'] = assign
    st['assets'] = folder_assets(FOLDER)
    return st


def stage_npc():
    st = dict(name='npc', imports=[], textures=[], materials=[], assign={})
    FOLDER = '/Game/AgeOfAether/Characters/NPC_Breeder'
    TEX_FOLDER = '/Game/AgeOfAether/Textures/Characters/NPC_Breeder'
    MAT_FOLDER = '/Game/AgeOfAether/Materials'
    if os.environ.get('AOA_CLEAN', '0') == '1':
        st['deleted'] = delete_folder(FOLDER)
    tex_info = [('birdnpc', False), ('dksbody', True), ('dkswing', False), ('foot', False), ('bnpc01', True), ('bnpc02', True)]
    mat_map = {}
    for stem, masked in tex_info:
        pkg = TEX_FOLDER + '/T_NPC_Breeder_' + stem
        st['textures'].append(import_asset(os.path.join(TEX_CONS, stem + '.png'), TEX_FOLDER, 'T_NPC_Breeder_' + stem, None))
        mat_map[stem.lower()] = MAT_FOLDER + '/M_AOA_NPC_Breeder_' + stem
        st['materials'].append(make_material('M_AOA_NPC_Breeder_' + stem, MAT_FOLDER, pkg, masked=masked))
    fbx = [os.path.join(OUT_CONS, 'NPC_Breeder_Act%02d.fbx' % i) for i in range(2)]
    imports, assign = import_clip_series(fbx, FOLDER, 'NPC_Breeder', 'NPC_Breeder_', ['Act00', 'Act01'], mat_map)
    st['imports'] = imports
    st['assign'] = assign
    st['assets'] = folder_assets(FOLDER)
    return st


def stage_wing():
    st = dict(name='wing', imports=[], textures=[], materials=[], assign={})
    FOLDER = '/Game/AgeOfAether/Equipment/Wing02'
    TEX_FOLDER = '/Game/AgeOfAether/Textures/Equipment'
    MAT_FOLDER = '/Game/AgeOfAether/Materials'
    if os.environ.get('AOA_CLEAN', '0') == '1':
        st['deleted'] = delete_folder(FOLDER)
    pkg = TEX_FOLDER + '/T_Wing02_angel_wing'
    st['textures'].append(import_asset(os.path.join(TEX_CONS, 'angel_wing.png'), TEX_FOLDER, 'T_Wing02_angel_wing', None))
    mat_map = {'angel_wing': MAT_FOLDER + '/M_AOA_Wing02_angel_wing'}
    st['materials'].append(make_material('M_AOA_Wing02_angel_wing', MAT_FOLDER, pkg, masked=True))
    imports, assign = import_clip_series([os.path.join(OUT_CONS, 'Wing02_Act00.fbx')], FOLDER, 'Wing02', 'Wing02_', ['Act00'], mat_map)
    st['imports'] = imports
    st['assign'] = assign
    st['assets'] = folder_assets(FOLDER)
    return st


def stage_vfx():
    st = dict(name='vfx', imports=[], textures=[], materials=[], assign={})
    FOLDER = '/Game/AgeOfAether/VFX/FlameStrike'
    TEX_FOLDER = '/Game/AgeOfAether/Textures/VFX'
    MAT_FOLDER = '/Game/AgeOfAether/Materials'
    if os.environ.get('AOA_CLEAN', '0') == '1':
        st['deleted'] = delete_folder(FOLDER)
    mat_map = {}
    for stem in ['firehik02', 'flamestani']:
        pkg = TEX_FOLDER + '/T_FlameStrike_' + stem
        st['textures'].append(import_asset(os.path.join(TEX_CONS, stem + '.png'), TEX_FOLDER, 'T_FlameStrike_' + stem, None))
        mat_map[stem.lower()] = MAT_FOLDER + '/M_AOA_FlameStrike_' + stem
        st['materials'].append(make_material('M_AOA_FlameStrike_' + stem, MAT_FOLDER, pkg, masked=False, emissive=0.8))
    imports, assign = import_clip_series([os.path.join(OUT_CONS, 'Vfx_FlameStrike_Act00.fbx')], FOLDER, 'FlameStrike', 'FlameStrike_', ['Act00'], mat_map)
    st['imports'] = imports
    st['assign'] = assign
    st['assets'] = folder_assets(FOLDER)
    return st


def stage_items():
    st = dict(name='items', imports=[], textures=[], materials=[], assign={})
    FOLDER = '/Game/AgeOfAether/Items'
    TEX_FOLDER = '/Game/AgeOfAether/Textures/Items'
    MAT_FOLDER = '/Game/AgeOfAether/Materials'
    tex_info = [('medicine1', False), ('medicine2', False), ('BlackCrystal', False), ('Statue', False), ('pearl', False)]
    mat_map = {}
    for stem, masked in tex_info:
        pkg = TEX_FOLDER + '/T_Item_' + stem
        st['textures'].append(import_asset(os.path.join(TEX_CONS, stem + '.png'), TEX_FOLDER, 'T_Item_' + stem, None))
        mat_map[stem.lower()] = MAT_FOLDER + '/M_AOA_Item_' + stem
        st['materials'].append(make_material('M_AOA_Item_' + stem, MAT_FOLDER, pkg, masked=masked))
    for name in ['Item_Potion02', 'Item_Crystal', 'Item_AncientStatue', 'Item_Gem01']:
        src = os.path.join(OUT_CONS, name + '.fbx')
        e = import_asset(src, FOLDER, name, fbx_opts(False, False), True)
        st['imports'].append(e)
        st['assign'][name] = assign_materials(FOLDER + '/' + name, mat_map)
    st['assets'] = folder_assets(FOLDER)
    return st


def stage_cleanup():
    st = dict(name='cleanup', deleted={})
    for folder in ['/Game/AgeOfAether/Characters/PlayerHero', '/Game/AgeOfAether/Characters/Monster06',
                   '/Game/AgeOfAether/Characters/NPC_Breeder', '/Game/AgeOfAether/Equipment/Wing02',
                   '/Game/AgeOfAether/VFX/FlameStrike', '/Game/AgeOfAether/Items']:
        st['deleted'][folder] = delete_folder(folder)
    return st


STAGES = [('cleanup', stage_cleanup), ('player', stage_player), ('pieces', stage_pieces), ('monster', stage_monster), ('npc', stage_npc),
          ('wing', stage_wing), ('vfx', stage_vfx), ('items', stage_items)]
for nm, fn in STAGES:
    if STAGE not in ('all', nm):
        continue
    try:
        log('=== STAGE ' + nm + ' ===')
        report['stages'][nm] = fn()
    except Exception as e:
        report['stages'][nm] = dict(name=nm, status='error', error=str(e)[:500])
        log('STAGE EXC %s %s' % (nm, traceback.format_exc()[-500:]))
report['duration_s'] = round(time.time() - started, 2)
os.makedirs(EV, exist_ok=True)
with open(OUT, 'w', encoding='utf-8') as f:
    json.dump(report, f, indent=2, ensure_ascii=False)
log('REPORT ' + OUT + ' stages=' + ','.join(report['stages'].keys()))
