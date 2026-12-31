import unreal, os, json, time
U = r'C:\Users\Usuario\Desktop\Source Age Of Aether\Unreal\AgeOfAether'
PACK = os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'PlayerClass', 'fbx_pack')
EV = os.path.join(U, 'PROJECT_MEMORY', 'EVIDENCIAS', 'U091')
TMP = '/Game/AgeOfAether/ReimportAnimsP'
DST = '/Game/AgeOfAether/Characters/PlayerHero'
EAL = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools()
def exists(p):
    try: return bool(EAL.does_asset_exist(p))
    except Exception: return False
def save(p):
    try: EAL.save_asset(p, only_if_is_dirty=False)
    except Exception: pass
def opts():
    o = unreal.FbxImportUI(); o.import_mesh = True; o.import_as_skeletal = True; o.import_animations = True
    o.import_materials = False; o.import_textures = False; o.automated_import_should_detect_type = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    return o
started = time.time(); items = []
clips = json.load(open(os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'PlayerClass', 'anim_pack_report.json'), encoding='utf-8'))['clips']
for i, c in enumerate(clips):
    name = c['name']; uniq = 'PH_' + name.replace('PlayerHero_', '')
    dst = DST + '/' + name
    rec = dict(index=c['index'], name=name, status='pending')
    try:
        t = unreal.AssetImportTask(); t.filename = c['fbx']; t.destination_path = TMP; t.destination_name = uniq
        t.replace_existing = True; t.replace_existing_settings = True; t.automated = True; t.save = True; t.options = opts()
        AT.import_asset_tasks([t])
        tmp_anim = TMP + '/' + uniq + '_Anim'
        unreal.load_asset(tmp_anim)
        if exists(dst):
            try: EAL.delete_asset(dst)
            except Exception: pass
        ok = bool(EAL.rename_asset(tmp_anim, dst))
        if ok:
            save(dst)
            a = unreal.load_asset(dst)
            if a:
                a.set_editor_property('rate_scale', 25.0 / 30.0)
                save(dst)
            rec['status'] = 'ok'; rec['play_length'] = round(float(a.get_play_length()), 4) if a else 0
        else:
            rec['status'] = 'rename_failed'
        tm = TMP + '/' + uniq
        if exists(tm):
            try: EAL.delete_asset(tm)
            except Exception: pass
    except Exception as e:
        rec['status'] = 'error'; rec['error'] = str(e)[:200]
    items.append(rec)
    if (i + 1) % 30 == 0:
        unreal.log('AOA_PACKIMP %d/%d %.0fs' % (i + 1, len(clips), time.time() - started))
os.makedirs(EV, exist_ok=True)
json.dump(dict(total=len(clips), ok=sum(1 for r in items if r['status'] == 'ok'), duration_s=round(time.time() - started, 1), items=items), open(os.path.join(EV, 'anim_pack_import_report.json'), 'w', encoding='utf-8'), indent=1)
unreal.log('AOA_PACKIMP DONE ok=%d/%d %.0fs' % (sum(1 for r in items if r['status'] == 'ok'), len(items), time.time() - started))
