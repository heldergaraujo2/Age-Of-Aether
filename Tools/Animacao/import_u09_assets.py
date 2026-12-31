# -*- coding: utf-8 -*-
"""U09: importa assets de mundo, monstros (Hound/HellSpider), NPCs (Smith/ElfMerchant), VFX e cria Data Assets.
Executar em UnrealEditor-Cmd com -AllowCommandletRendering.
"""
import json, os, time, traceback, unreal

ROOT = r'C:\Users\Usuario\Desktop\Source Age Of Aether'
UROOT = os.path.join(ROOT, 'Unreal', 'AgeOfAether')
FBX = os.path.join(UROOT, 'Tools', 'BlenderPipeline', 'Output', 'WorldU09', 'fbx')
TEX = os.path.join(UROOT, 'Tools', 'BlenderPipeline', 'Output', 'WorldU09', 'textures')
EV = os.path.join(UROOT, 'PROJECT_MEMORY', 'EVIDENCIAS', 'U09')
OUT = os.path.join(EV, 'import_u09_report.json')

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
REG = unreal.AssetRegistryHelpers.get_asset_registry()
started = time.time()
report = dict(tool='U09 importer', engine=unreal.SystemLibrary.get_engine_version(),
              timestamp=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
              textures=[], materials=[], clips=[], static=[], definitions=[], rates=[], status='OK')


def log(m): unreal.log('AOA_U09 ' + str(m))


def exists(p):
    try: return bool(EAL.does_asset_exist(p))
    except Exception: return False


def save(p):
    try: EAL.save_asset(p, only_if_is_dirty=False)
    except Exception as e: log('save warn %s %s' % (p, e))


def folder_assets(folder):
    try:
        return sorted(str(ad.package_name) for ad in REG.get_assets_by_path(folder, recursive=True))
    except Exception:
        return []


def delete_folder(folder):
    for p in folder_assets(folder):
        try: EAL.delete_asset(p)
        except Exception: pass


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
        try: rec['paths'] = [str(p) for p in t.get_editor_property('imported_object_paths')]
        except Exception: rec['paths'] = []
        rec['status'] = 'imported' if (rec['paths'] or exists(rec['package'])) else 'no_asset'
        for p in rec['paths']:
            if exists(p): save(p)
    except Exception as e:
        rec['status'] = 'error'; rec['error'] = str(e)[:300]
    return rec


def fbx_opts(skeletal=True, anims=True):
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
            o.skeletal_mesh_import_data.combine_meshes = True
            o.skeletal_mesh_import_data.import_morph_targets = False
            o.skeletal_mesh_import_data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
        except Exception: pass
        if anims:
            try:
                o.anim_sequence_import_data.import_bone_tracks = True
                o.anim_sequence_import_data.remove_redundant_keys = False
            except Exception: pass
    else:
        o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        try:
            o.static_mesh_import_data.combine_meshes = True
            o.static_mesh_import_data.auto_generate_collision = False
            o.static_mesh_import_data.generate_lightmap_u_vs = False
        except Exception: pass
    return o


def make_material(name, tex_path, masked=False, emissive=0.10, two_sided=True):
    pkg = '/Game/AgeOfAether/World/Materials/' + name
    info = dict(name=name, package=pkg, texture=tex_path, status='pending', error='')
    try:
        if exists(pkg):
            EAL.delete_asset(pkg)
        mat = AT.create_asset(name, '/Game/AgeOfAether/World/Materials', unreal.Material, unreal.MaterialFactoryNew())
        if not mat: raise RuntimeError('create_asset None')
        tex = unreal.load_asset(tex_path)
        if not tex: raise RuntimeError('texture missing ' + tex_path)
        mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED if masked else unreal.BlendMode.BLEND_OPAQUE)
        mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
        mat.set_editor_property('two_sided', bool(two_sided))
        try: mat.set_editor_property('used_with_skeletal_mesh', True)
        except Exception: pass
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
    except Exception as e:
        info['status'] = 'error'; info['error'] = str(e)[:300]
    report['materials'].append(info)
    return pkg


def assign_materials(mesh_path, mat_map):
    res = dict(mesh=mesh_path, slots=[], assigned=0, status='pending')
    try:
        mesh = unreal.load_asset(mesh_path)
        if not mesh: res['status'] = 'mesh_missing'; return res
        mats = list(mesh.get_editor_property('materials'))
        keys = sorted(mat_map.keys(), key=len, reverse=True)
        for i, sm in enumerate(mats):
            slot = str(sm.get_editor_property('material_slot_name'))
            low = slot.lower()
            chosen = None
            for k in keys:
                if k in low: chosen = mat_map[k]; break
            mo = unreal.load_asset(chosen) if chosen else None
            res['slots'].append(dict(index=i, slot=slot, material=chosen, ok=bool(mo)))
            if mo:
                sm.set_editor_property('material_interface', mo); mats[i] = sm; res['assigned'] += 1
        mesh.set_editor_property('materials', mats)
        save(mesh_path)
        res['status'] = 'assigned' if res['assigned'] else 'nothing'
        try:
            b = mesh.get_bounds()
            res['bounds'] = dict(origin=[round(b.origin.x, 2), round(b.origin.y, 2), round(b.origin.z, 2)],
                                 extent=[round(b.box_extent.x, 2), round(b.box_extent.y, 2), round(b.box_extent.z, 2)])
        except Exception: pass
    except Exception as e:
        res['status'] = 'error'; res['error'] = str(e)[:300]
    return res


def import_clip_series(fbx_paths, folder, mesh_name, anim_prefix, anim_names, mat_map):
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
                        if unreal.load_asset(dstp) is not None: EAL.delete_asset(dstp)
                    except Exception: pass
                ok = EAL.rename_asset(srcp, dstp)
                e['renamed_to'] = dstp if ok else 'rename_failed'
                if ok: save(dstp)
                if i < n - 1 and ok:
                    tmp = folder + '/' + mesh_name
                    if exists(tmp): EAL.delete_asset(tmp); e['deleted_tmp'] = tmp
            else:
                e['renamed_to'] = 'source_missing'
        except Exception as ex:
            e['renamed_to'] = 'exc:' + str(ex)[:140]
        imports.append(e)
    assign = assign_materials(folder + '/' + mesh_name, mat_map)
    report['clips'].append(dict(folder=folder, mesh=mesh_name, imports=[{k: v for k, v in x.items() if k != 'paths'} for x in imports], assign=assign))
    return assign


def set_soft(obj, prop, asset_path):
    try:
        a = unreal.load_asset(asset_path)
        if a is None:
            log('soft asset missing ' + asset_path); return False
        try:
            obj.set_editor_property(prop, a)
            return True
        except Exception:
            try:
                obj.set_editor_property(prop, unreal.SoftObjectPath(asset_path + '.' + asset_path.split('/')[-1]))
                return True
            except Exception as e2:
                log('soft set fail %s %s' % (prop, e2)); return False
    except Exception as e:
        log('soft exc %s %s' % (prop, e)); return False


def make_loot(entries):
    arr = []
    for (defid, qty, chance) in entries:
        e = unreal.AoaLootTableEntry()
        e.set_editor_property('definition_id', defid)
        e.set_editor_property('min_qty', qty)
        e.set_editor_property('max_qty', qty)
        e.set_editor_property('chance', chance)
        arr.append(e)
    return arr


# ------------------------------------------------------------------ 1) texturas
TEX_STEMS = ['hound_head01', 'hound_head02', 'hound_lower', 'big_spider', 'smith', 'tile_02', 'tile_03', 'fire_03', 'fire_02', 'ob',
             'TileGrass01', 'TileGround01', 'TileMstone', 'Kwave']
# objetos (derivados de Obj_*.report.json)
for fn in os.listdir(FBX):
    if fn.endswith('.report.json'):
        try:
            r = json.load(open(os.path.join(FBX, fn), encoding='utf-8'))
            for t in r.get('textures', []):
                stem = os.path.splitext(t.replace('\\', '/'))[0]
                if stem and stem not in TEX_STEMS and os.path.isfile(os.path.join(TEX, stem + '.png')):
                    TEX_STEMS.append(stem)
        except Exception: pass
for stem in TEX_STEMS:
    src = os.path.join(TEX, stem + '.png')
    pkg = '/Game/AgeOfAether/World/Textures/T_U09_' + stem
    if exists(pkg):
        report['textures'].append(dict(stem=stem, package=pkg, status='exists'))
    else:
        e = import_asset(src, '/Game/AgeOfAether/World/Textures', 'T_U09_' + stem, None, True)
        e['stem'] = stem; report['textures'].append(e)

# ------------------------------------------------------------------ 2) materiais
MASKED = {'tree_a', 'tree_08', 'signboard', 'doorknob', 'bridge_shadow01'}
mat_map = {}
for stem in TEX_STEMS:
    masked = stem.lower() in MASKED
    mp = make_material('M_U09_' + stem, '/Game/AgeOfAether/World/Textures/T_U09_' + stem, masked=masked,
                       emissive=(0.55 if stem == 'Kwave' else 0.08))
    mat_map[stem.lower()] = mp

# ------------------------------------------------------------------ 3) monstros/NPC/VFX (clips)
for name, folder, mesh, prefix, count, mat_stems in [
    ('Monster02', '/Game/AgeOfAether/Characters/Monster02_Hound', 'Monster02', 'Monster02_', 7, ['hound_head01', 'hound_head02', 'hound_lower']),
    ('Monster09', '/Game/AgeOfAether/Characters/Monster09_HellSpider', 'Monster09', 'Monster09_', 7, ['big_spider']),
    ('NPC_Smith', '/Game/AgeOfAether/Characters/NPC_Smith', 'NPC_Smith', 'NPC_Smith_', 3, ['smith', 'tile_02', 'tile_03', 'fire_03', 'fire_02']),
    ('NPC_ElfMerchant', '/Game/AgeOfAether/Characters/NPC_ElfMerchant', 'NPC_ElfMerchant', 'NPC_ElfMerchant_', 2, ['ob']),
    ('Vfx_ShockwaveGround', '/Game/AgeOfAether/VFX/ShockwaveGround', 'Vfx_ShockwaveGround', 'Vfx_ShockwaveGround_', 1, ['Kwave']),
]:
    delete_folder(folder)
    fbx = [os.path.join(FBX, '%s_Act%02d.fbx' % (name, i)) for i in range(count)]
    names = ['Act%02d' % i for i in range(count)]
    import_clip_series(fbx, folder, mesh, prefix, names, mat_map)
    log('CLIPS %s done' % name)

# ------------------------------------------------------------------ 4) estaticos (terreno/estrada/praca/objetos)
static_jobs = [('SM_U09_Terrain', 'SM_U09_Terrain'), ('SM_U09_Road', 'SM_U09_Road'), ('SM_U09_Plaza', 'SM_U09_Plaza')]
for fn in sorted(os.listdir(FBX)):
    if fn.startswith('Obj_') and fn.endswith('.fbx'):
        nm = fn[:-4]
        static_jobs.append((nm, nm))
MESH_FOLDER = '/Game/AgeOfAether/World/Meshes'
for src_name, dst_name in static_jobs:
    src = os.path.join(FBX, src_name + '.fbx')
    e = import_asset(src, MESH_FOLDER, dst_name, fbx_opts(False, False), True)
    a = assign_materials(MESH_FOLDER + '/' + dst_name, mat_map)
    # colisao: complex-as-simple para terreno/edificacoes/objetos (permite andar sobre o terreno e bloquear por poligono)
    coll = 'pending'
    try:
        mesh = unreal.load_asset(MESH_FOLDER + '/' + dst_name)
        if mesh and dst_name not in ('Obj_Grass02', 'Obj_Fence01', 'Obj_Sign01', 'Obj_Bonfire01'):
            bs = mesh.get_editor_property('body_setup')
            if bs:
                bs.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
                bs.set_editor_property('collision_enabled', unreal.CollisionEnabled.QUERY_AND_PHYSICS)
                save(MESH_FOLDER + '/' + dst_name)
                coll = 'complex_as_simple'
        elif mesh:
            bs = mesh.get_editor_property('body_setup')
            if bs:
                bs.set_editor_property('collision_enabled', unreal.CollisionEnabled.NO_COLLISION)
                save(MESH_FOLDER + '/' + dst_name)
                coll = 'no_collision'
    except Exception as ex:
        coll = 'err:' + str(ex)[:120]
    e['assign'] = a; e['collision'] = coll
    report['static'].append(e)

# ------------------------------------------------------------------ 5) RateScale (ritmo original do acervo)
RATES = {
    '/Game/AgeOfAether/Characters/Monster02_Hound/Monster02_Act00': 0.10, '/Game/AgeOfAether/Characters/Monster02_Hound/Monster02_Act01': 0.08,
    '/Game/AgeOfAether/Characters/Monster02_Hound/Monster02_Act02': 0.136, '/Game/AgeOfAether/Characters/Monster02_Hound/Monster02_Act03': 0.132,
    '/Game/AgeOfAether/Characters/Monster02_Hound/Monster02_Act04': 0.132, '/Game/AgeOfAether/Characters/Monster02_Hound/Monster02_Act05': 0.20,
    '/Game/AgeOfAether/Characters/Monster02_Hound/Monster02_Act06': 0.22,
    '/Game/AgeOfAether/Characters/Monster09_HellSpider/Monster09_Act00': 0.10, '/Game/AgeOfAether/Characters/Monster09_HellSpider/Monster09_Act01': 0.08,
    '/Game/AgeOfAether/Characters/Monster09_HellSpider/Monster09_Act02': 0.28, '/Game/AgeOfAether/Characters/Monster09_HellSpider/Monster09_Act03': 0.132,
    '/Game/AgeOfAether/Characters/Monster09_HellSpider/Monster09_Act04': 0.132, '/Game/AgeOfAether/Characters/Monster09_HellSpider/Monster09_Act05': 0.20,
    '/Game/AgeOfAether/Characters/Monster09_HellSpider/Monster09_Act06': 0.22,
    '/Game/AgeOfAether/Characters/NPC_Smith/NPC_Smith_Act00': 0.20, '/Game/AgeOfAether/Characters/NPC_Smith/NPC_Smith_Act01': 0.20,
    '/Game/AgeOfAether/Characters/NPC_Smith/NPC_Smith_Act02': 0.20,
    '/Game/AgeOfAether/Characters/NPC_ElfMerchant/NPC_ElfMerchant_Act00': 0.20, '/Game/AgeOfAether/Characters/NPC_ElfMerchant/NPC_ElfMerchant_Act01': 0.20,
}
for pkg, rate in RATES.items():
    rec = dict(package=pkg, target=rate, status='pending')
    try:
        a = unreal.load_asset(pkg)
        if a:
            a.set_editor_property('rate_scale', float(rate)); save(pkg)
            rec['rate_after'] = round(float(a.get_editor_property('rate_scale')), 4); rec['status'] = 'ok'
        else:
            rec['status'] = 'missing'
    except Exception as e:
        rec['status'] = 'error'; rec['error'] = str(e)[:150]
    report['rates'].append(rec)

# ------------------------------------------------------------------ 6) Data Assets de monstros
DEF_FOLDER = '/Game/AgeOfAether/World/Monsters'
GROUND_VFX = ('/Game/AgeOfAether/VFX/ShockwaveGround/Vfx_ShockwaveGround.Vfx_ShockwaveGround',
              '/Game/AgeOfAether/VFX/ShockwaveGround/Vfx_ShockwaveGround_Act00.Vfx_ShockwaveGround_Act00')
FLAME_VFX = ('/Game/AgeOfAether/VFX/FlameStrike/FlameStrike.FlameStrike',
             '/Game/AgeOfAether/VFX/FlameStrike/FlameStrike_Act00.FlameStrike_Act00')


def make_definition(name, mesh, anims, scale, radius, halfh, level, hp, atk, dfn, speed, arange, percept, leash, cd, windup,
                    patrol, wait, aggressive, xp, seed, respawn, loot, vfx):
    pkg = DEF_FOLDER + '/' + name
    rec = dict(name=name, package=pkg, status='pending')
    try:
        if exists(pkg): EAL.delete_asset(pkg)
        da = AT.create_asset(name, DEF_FOLDER, unreal.AoaMonsterDefinition, unreal.DataAssetFactory())
        if not da: raise RuntimeError('create_asset None')
        da.set_editor_property('monster_id', name)
        try: da.set_editor_property('display_name', name)
        except Exception: pass
        set_soft(da, 'mesh', mesh)
        set_soft(da, 'anim_idle', anims[0]); set_soft(da, 'anim_walk', anims[1])
        set_soft(da, 'anim_attack1', anims[2]); set_soft(da, 'anim_attack2', anims[3])
        set_soft(da, 'anim_hit', anims[4]); set_soft(da, 'anim_death', anims[5])
        set_soft(da, 'vfx_mesh', vfx[0]); set_soft(da, 'vfx_anim', vfx[1])
        props = dict(mesh_scale=scale, capsule_radius=radius, capsule_half_height=halfh, level=level, max_hp=hp, attack=atk,
                     defense=dfn, max_mana=30, move_speed=speed, attack_range_cm=arange, perception_range_cm=percept,
                     leash_range_cm=leash, attack_cooldown_seconds=cd, attack_windup_seconds=windup,
                     patrol_radius_cm=patrol, patrol_wait_seconds=wait, b_aggressive=aggressive, xp=xp, loot_seed=seed,
                     respawn_seconds=respawn, vfx_scale=(0.9 if vfx is FLAME_VFX else 1.2))
        for k, v in props.items():
            try: da.set_editor_property(k, v)
            except Exception as ex: log('prop fail %s %s' % (k, ex))
        try:
            da.set_editor_property('loot_table', make_loot(loot))
        except Exception as ex:
            log('loot_table fail %s' % ex)
        save(pkg)
        rec['status'] = 'created'
    except Exception as e:
        rec['status'] = 'error'; rec['error'] = str(e)[:300]; log('DEF EXC %s %s' % (name, traceback.format_exc()[-500:]))
    report['definitions'].append(rec)


make_definition('DA_Hound', '/Game/AgeOfAether/Characters/Monster02_Hound/Monster02.Monster02',
                ['/Game/AgeOfAether/Characters/Monster02_Hound/Monster02_Act%02d.Monster02_Act%02d' % (i, i) for i in (0, 2, 3, 4, 5, 6)],
                0.85, 55.0, 95.0, 1, 45, 9, 1, 320.0, 160.0, 900.0, 1500.0, 1.5, 0.4, 420.0, 1.2, True, 20, 2021, 8.0,
                [('aoa.frag.ardosia', 1, 1.0), ('aoa.frasco.resina', 1, 0.45)], GROUND_VFX)
make_definition('DA_HellSpider', '/Game/AgeOfAether/Characters/Monster09_HellSpider/Monster09.Monster09',
                ['/Game/AgeOfAether/Characters/Monster09_HellSpider/Monster09_Act%02d.Monster09_Act%02d' % (i, i) for i in (0, 2, 3, 4, 5, 6)],
                1.1, 75.0, 100.0, 2, 70, 12, 3, 280.0, 180.0, 1000.0, 1700.0, 1.8, 0.45, 480.0, 1.6, True, 30, 909, 10.0,
                [('aoa.frag.ardosia', 2, 0.9), ('aoa.reliquia.monstro', 1, 0.4)], GROUND_VFX)
make_definition('DA_Giant', '/Game/AgeOfAether/Characters/Monster06/Monster06.Monster06',
                ['/Game/AgeOfAether/Characters/Monster06/Monster06AOA_Armature_Monster06_Act%02d.Monster06AOA_Armature_Monster06_Act%02d' % (i, i) for i in (0, 2, 3, 4, 5, 6)],
                1.0, 50.0, 95.0, 2, 90, 14, 4, 220.0, 190.0, 950.0, 1800.0, 2.2, 0.5, 450.0, 1.8, True, 40, 1337, 12.0,
                [('aoa.reliquia.monstro', 1, 1.0), ('aoa.espada.aco', 1, 0.4), ('aoa.frasco.resina', 1, 0.5)], FLAME_VFX)

report['duration_s'] = round(time.time() - started, 2)
os.makedirs(EV, exist_ok=True)
with open(OUT, 'w', encoding='utf-8') as f:
    json.dump(report, f, indent=2, ensure_ascii=False)
log('REPORT ' + OUT + ' clips=%d static=%d mats=%d defs=%d' % (
    len(report['clips']), len(report['static']), len(report['materials']), len(report['definitions'])))
