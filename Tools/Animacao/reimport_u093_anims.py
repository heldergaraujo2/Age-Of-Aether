# -*- coding: utf-8 -*-
"""U09.3: reimporta os AnimSequences corrigidos (LockPositions + quadro de fechamento/hold).
Cada FBX e importado em pasta temporaria propria (Interchange so gera AnimSequence em pasta sem
skeleton existente); o AnimSequence e movido para o pacote de destino substituindo o antigo, sem
tocar no mesh/materiais existentes. Executar em commandlet -AllowCommandletRendering."""
import unreal, os, json, time

U = r'C:\Users\Usuario\Desktop\Source Age Of Aether\Unreal\AgeOfAether'
OUT_PC = os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'PlayerClass', 'fbx')
OUT_U09 = os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'WorldU09', 'fbx')
OUT_CONS = os.path.join(U, 'Tools', 'BlenderPipeline', 'Output', 'Consolidacao', 'fbx')
EV = os.path.join(U, 'PROJECT_MEMORY', 'EVIDENCIAS', 'U091')
OUT = os.path.join(EV, 'reimport_u093_anims_report.json')
TMP = '/Game/AgeOfAether/ReimportAnims'
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
report = dict(timestamp=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()), stages=[], status='OK')
started = time.time()


def log(m): unreal.log('AOA_REIMP ' + str(m))


def exists(p):
    try: return bool(EAL.does_asset_exist(p))
    except Exception: return False


def save(p):
    try: EAL.save_asset(p, only_if_is_dirty=False)
    except Exception as e: log('save warn %s %s' % (p, e))


def fbx_opts():
    o = unreal.FbxImportUI()
    o.import_mesh = True; o.import_as_skeletal = True; o.import_animations = True
    o.import_materials = False; o.import_textures = False; o.automated_import_should_detect_type = False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    return o


def import_fresh(src, dest_name):
    rec = dict(src=src, temp=dest_name, status='pending', error='')
    try:
        t = unreal.AssetImportTask()
        t.filename = src; t.destination_path = TMP; t.destination_name = dest_name
        t.replace_existing = True; t.replace_existing_settings = True; t.automated = True; t.save = True
        t.options = fbx_opts()
        AT.import_asset_tasks([t])
        rec['paths'] = [str(p) for p in t.get_editor_property('imported_object_paths')]
        rec['anim_exists'] = exists(TMP + '/' + dest_name + '_Anim')
        rec['status'] = 'imported' if rec['anim_exists'] else 'no_anim'
    except Exception as e:
        rec['status'] = 'error'; rec['error'] = str(e)[:250]
    return rec


STAGES = []
STAGES.append(dict(name='PlayerHero', folder='/Game/AgeOfAether/Characters/PlayerHero', prefix='PlayerHero_',
                   names=['Act%02d' % i for i in range(18)],
                   fbx=[os.path.join(OUT_PC, 'PlayerHero_Act%02d.fbx' % i) for i in range(18)]))
for nm, folder, prefix, count, base in [
    ('Monster02', '/Game/AgeOfAether/Characters/Monster02_Hound', 'Monster02_', 7, OUT_U09),
    ('Monster09', '/Game/AgeOfAether/Characters/Monster09_HellSpider', 'Monster09_', 7, OUT_U09),
    ('NPC_Smith', '/Game/AgeOfAether/Characters/NPC_Smith', 'NPC_Smith_', 3, OUT_U09),
    ('NPC_ElfMerchant', '/Game/AgeOfAether/Characters/NPC_ElfMerchant', 'NPC_ElfMerchant_', 2, OUT_U09),
    ('Monster06', '/Game/AgeOfAether/Characters/Monster06', 'Monster06AOA_Armature_Monster06_', 7, OUT_CONS),
    ('NPC_Breeder', '/Game/AgeOfAether/Characters/NPC_Breeder', 'NPC_Breeder_', 2, OUT_CONS),
    ('Wing02', '/Game/AgeOfAether/Equipment/Wing02', 'Wing02_', 1, OUT_CONS),
    ('FlameStrike', '/Game/AgeOfAether/VFX/FlameStrike', 'FlameStrike_', 1, OUT_CONS),
]:
    src_fmt = ('Monster02_Act%02d.fbx' if nm == 'Monster02' else 'Monster09_Act%02d.fbx' if nm == 'Monster09' else
               'NPC_Smith_Act%02d.fbx' if nm == 'NPC_Smith' else 'NPC_ElfMerchant_Act%02d.fbx' if nm == 'NPC_ElfMerchant' else
               'Monster06_Act%02d.fbx' if nm == 'Monster06' else 'NPC_Breeder_Act%02d.fbx' if nm == 'NPC_Breeder' else
               'Wing02_Act%02d.fbx' if nm == 'Wing02' else 'Vfx_FlameStrike_Act%02d.fbx')
    STAGES.append(dict(name=nm, folder=folder, prefix=prefix, names=['Act%02d' % i for i in range(count)],
                       fbx=[os.path.join(base, src_fmt % i) for i in range(count)]))

for st in STAGES:
    t0 = time.time(); rec = dict(name=st['name'], folder=st['folder'], clips=[], status='OK')
    for i, (src, nm) in enumerate(zip(st['fbx'], st['names'])):
        dst = st['folder'] + '/' + st['prefix'] + nm
        uniq = 'Imp_%s_%s' % (st['name'], nm)
        imp = import_fresh(src, uniq)
        clip = dict(index=i, src=os.path.basename(src), dst=dst, temp=uniq, import_rec=imp, renamed=False, error='')
        try:
            if imp['status'] == 'imported':
                tmp_anim = TMP + '/' + uniq + '_Anim'
                unreal.load_asset(tmp_anim)
                if exists(dst):
                    try: EAL.delete_asset(dst)
                    except Exception as e: clip['del_warn'] = str(e)[:100]
                ok = EAL.rename_asset(tmp_anim, dst)
                clip['renamed'] = bool(ok)
                if ok: save(dst)
                else:
                    clip['error'] = 'rename_failed'; rec['status'] = 'PARTIAL'
                # descarta mesh temporario; mantem skeleton temporario referenciado pelo AnimSequence
                tmp_mesh = TMP + '/' + uniq
                if exists(tmp_mesh):
                    try: EAL.delete_asset(tmp_mesh)
                    except Exception as e: clip['delmesh_warn'] = str(e)[:100]
            else:
                rec['status'] = 'PARTIAL'; clip['error'] = imp.get('status', 'import_fail')
        except Exception as e:
            clip['error'] = str(e)[:250]; rec['status'] = 'PARTIAL'
        rec['clips'].append(clip)
    rec['duration_s'] = round(time.time() - t0, 1)
    report['stages'].append(rec)
    log('%s %s %d/%d renamed %.1fs' % (st['name'], rec['status'], sum(1 for c in rec['clips'] if c['renamed']), len(rec['clips']), rec['duration_s']))

if any(s['status'] != 'OK' for s in report['stages']): report['status'] = 'PARTIAL'
report['duration_s'] = round(time.time() - started, 1)
os.makedirs(EV, exist_ok=True)
open(OUT, 'w', encoding='utf-8').write(json.dumps(report, indent=2, ensure_ascii=False))
log('SUMMARY ' + json.dumps([(s['name'], s['status'], sum(1 for c in s['clips'] if c['renamed']), len(s['clips'])) for s in report['stages']]))
