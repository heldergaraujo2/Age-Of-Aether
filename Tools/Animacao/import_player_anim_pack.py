import unreal, os, json, time
import runpy
from pathlib import Path
# ANIM-01. Importador FBX para o pipeline de geração. Para assets existentes,
# use ajustar_playerhero.py, que só edita a propriedade de reprodução.
_script = Path(__file__).resolve()
_rates = runpy.run_path(str(_script.with_name("playerhero_rates.py")))
_table = _rates["read_table"]()
U = str(_script.parents[2])
PACK = os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'PlayerClass', 'fbx_pack')
EV = os.path.join(U, 'PROJECT_MEMORY', 'EVIDENCIAS', 'U091')
TMP = '/Game/AgeOfAether/ReimportAnimsP'
DST = '/Game/AgeOfAether/Characters/PlayerHero'
EAL = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools()
def exists(p):
    try: return bool(EAL.does_asset_exist(p))
    except Exception: return False
def save(p):
    if not EAL.save_asset(p, only_if_is_dirty=False):
        raise RuntimeError("Falha ao salvar " + p)
def opts():
    o = unreal.FbxImportUI(); o.import_mesh = True; o.import_as_skeletal = True; o.import_animations = True
    o.import_materials = False; o.import_textures = False; o.automated_import_should_detect_type = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    return o
started = time.time(); items = []
clips = json.load(open(os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'PlayerClass', 'anim_pack_report.json'), encoding='utf-8'))['clips']
# Valide o lote antes de modificar destinos. Um ID bruto não pode apontar a um alias.
for entry in clips:
    _rates["rate_for_import"](_table, int(entry['index']), entry['name'])
for i, c in enumerate(clips):
    name = c['name']; uniq = 'PH_' + name.replace('PlayerHero_', '')
    dst = DST + '/' + name
    rec = dict(index=c['index'], name=name, status='pending')
    try:
        t = unreal.AssetImportTask(); t.filename = c['fbx']; t.destination_path = TMP; t.destination_name = uniq
        t.replace_existing = True; t.replace_existing_settings = True; t.automated = True; t.save = True; t.options = opts()
        AT.import_asset_tasks([t])
        tmp_anim = TMP + '/' + uniq + '_Anim'
        candidate = unreal.load_asset(tmp_anim)
        if not isinstance(candidate, unreal.AnimSequence):
            raise RuntimeError("Importação sem sequência " + tmp_anim)
        rate = _rates["rate_for_import"](_table, int(c['index']), name)
        model = candidate.get_editor_property('data_model_interface')
        fr = model.get_frame_rate()
        if fr.denominator <= 0 or fr.numerator != 30 * fr.denominator:
            raise RuntimeError("FBX fora de 30 FPS: " + name)
        candidate.set_editor_property('rate_scale', rate)
        save(tmp_anim)
        if exists(dst):
            if not EAL.delete_asset(dst):
                raise RuntimeError('Falha ao substituir ' + dst)
        ok = bool(EAL.rename_asset(tmp_anim, dst))
        if ok:
            a = unreal.load_asset(dst)
            if not a or not _rates["close"](float(a.get_editor_property('rate_scale')), rate):
                raise RuntimeError("RateScale divergente para " + name)
            save(dst)
            rec.update(status='ok', play_length=round(float(a.get_play_length()), 4), rate_scale=rate)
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
