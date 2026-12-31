# -*- coding: utf-8 -*-
"""FASE 5/6: religa TODOS os AnimSequences ao Skeleton canonico da pasta (corrige 314 anims presas a skeletons temporarios)."""
import unreal, os, json, time, re, collections
U = r'C:\Users\Usuario\Desktop\Source Age Of Aether\Unreal\AgeOfAether'
OUT = os.path.join(U, 'Tools', 'BlenderPipeline', 'Output')
EV = os.path.join(U, 'PROJECT_MEMORY', 'EVIDENCIAS', 'VISAUDIT')
TMP = '/Game/AgeOfAether/ReimportSkelFix'
EAL = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools(); REG = unreal.AssetRegistryHelpers.get_asset_registry()
started = time.time()
# index FBX por stem
fbx_index = collections.defaultdict(list)
for dp, dn, fn in os.walk(OUT):
    for x in fn:
        if x.lower().endswith('.fbx'): fbx_index[os.path.splitext(x)[0]].append(os.path.join(dp, x))
def find_fbx(asset_name, folder, pkg):
    if folder.endswith('Monster06'):
        m = re.search(r'(Act\d+)$', asset_name)
        if m:
            p = os.path.join(OUT, 'Consolidacao', 'fbx', 'Monster06_' + m.group(1) + '.fbx')
            if os.path.isfile(p): return p
    if folder.endswith('FlameStrike'):
        p = os.path.join(OUT, 'Consolidacao', 'fbx', 'Vfx_FlameStrike_Act00.fbx')
        if os.path.isfile(p): return p
    cands = fbx_index.get(asset_name, [])
    if not cands: return None
    # prefer same category dirs
    if 'PlayerHero' in folder:
        pref = [c for c in cands if 'PlayerClass' in c]
        if pref: return pref[0]
    return cands[0]
msgs = []
# canonical skeleton por pasta a partir dos SkeletalMeshes
meshes_by_folder = collections.defaultdict(set)
anims = []
for ad in REG.get_assets_by_path('/Game/AgeOfAether', recursive=True):
    cls = str(ad.asset_class_path.asset_name); pkg = str(ad.package_name)
    if cls == 'SkeletalMesh':
        m = unreal.load_asset(pkg)
        if not m: continue
        sk = m.get_editor_property('skeleton')
        if sk: meshes_by_folder[pkg.rsplit('/',1)[0]].add(str(sk.get_path_name()))
    elif cls == 'AnimSequence':
        anims.append((pkg, str(ad.asset_name)))
todo = []
for pkg, name in anims:
    folder = pkg.rsplit('/',1)[0]
    canon = meshes_by_folder.get(folder)
    if not canon or len(canon) != 1: continue
    canon_path = next(iter(canon))
    a = unreal.load_asset(pkg)
    if not a: continue
    sk = a.get_editor_property('skeleton')
    cur = str(sk.get_path_name()) if sk else ''
    if cur != canon_path:
        todo.append((pkg, name, folder, canon_path, float(a.get_editor_property('rate_scale'))))
unreal.log('AOA_SKFIX todo=%d' % len(todo))
done = 0; failed = []
for i, (pkg, name, folder, canon_path, old_rate) in enumerate(todo):
    fbx = find_fbx(name, folder, pkg)
    if not fbx:
        failed.append(dict(pkg=pkg, error='fbx_missing')); continue
    try:
        sk = unreal.load_asset(canon_path)
        dest = 'Fix%03d' % i
        o = unreal.FbxImportUI(); o.import_mesh = True; o.import_as_skeletal = True; o.import_animations = True
        o.import_materials = False; o.import_textures = False; o.automated_import_should_detect_type = False
        o.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
        o.skeleton = sk
        t = unreal.AssetImportTask(); t.filename = fbx; t.destination_path = TMP; t.destination_name = dest
        t.replace_existing = True; t.replace_existing_settings = True; t.automated = True; t.save = True; t.options = o
        AT.import_asset_tasks([t])
        tmp_anim = TMP + '/' + dest + '_Anim'
        na = unreal.load_asset(tmp_anim)
        if not na:
            failed.append(dict(pkg=pkg, error='no_anim')); continue
        maxlen = na.get_play_length()
        if EAL.does_asset_exist(pkg):
            EAL.delete_asset(pkg)
        ok = bool(EAL.rename_asset(tmp_anim, pkg))
        if not ok:
            failed.append(dict(pkg=pkg, error='rename_failed')); continue
        na2 = unreal.load_asset(pkg)
        na2.set_editor_property('rate_scale', old_rate)
        EAL.save_asset(pkg, only_if_is_dirty=False)
        done += 1
        for extra in [TMP + '/' + dest, TMP + '/' + dest + '_Skeleton']:
            if EAL.does_asset_exist(extra):
                try: EAL.delete_asset(extra)
                except Exception: pass
        if (i + 1) % 25 == 0:
            unreal.log('AOA_SKFIX progress %d/%d %.0fs' % (i + 1, len(todo), time.time() - started))
    except Exception as e:
        failed.append(dict(pkg=pkg, error=str(e)[:200]))
rep = dict(total_anims=len(anims), mismatched=len(todo), fixed=done, failed=failed[:40], failed_count=len(failed), duration_s=round(time.time() - started, 1))
json.dump(rep, open(os.path.join(EV, 'anim_skeleton_fix_report.json'), 'w', encoding='utf-8'), indent=1, ensure_ascii=False)
unreal.log('AOA_SKFIX DONE ' + json.dumps({k: rep[k] for k in ('total_anims','mismatched','fixed','failed_count','duration_s')}))
