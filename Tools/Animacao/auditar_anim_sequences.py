import sys, os, json, time
sys.path.insert(0, r'C:\Users\Usuario\Desktop\Source Age Of Aether\Unreal\AgeOfAether\Tools\ReuseAudit')
import mcp_lib
mcp_lib.init()
out = r'C:\Users\Usuario\AppData\Local\Temp\opencode\anim_dump.json'
code = r'''
import unreal, json, traceback
OUT = r'C:\Users\Usuario\AppData\Local\Temp\opencode\anim_dump.json'
res = {'assets': [], 'errors': [], 'class_counts': {}}
try:
    ar = unreal.AssetRegistryHelpers.get_asset_registry()
    assets = ar.get_assets_by_path('/Game', recursive=True)
    wanted = {'AnimSequence','AnimMontage','AnimComposite','BlendSpace','BlendSpace1D','AimOffsetBlendSpace','AimOffsetBlendSpace1D','PoseAsset','AnimStreamable'}
    paths = []
    counts = {}
    for ad in assets:
        cn = str(ad.asset_class_path.asset_name)
        if cn in wanted:
            counts[cn] = counts.get(cn, 0) + 1
            if cn == 'AnimSequence':
                paths.append(str(ad.package_name))
    res['class_counts'] = counts
    res['anim_sequence_count'] = len(paths)
    for i, p in enumerate(paths):
        rec = {'package': p}
        try:
            a = unreal.load_asset(p)
            if not a:
                rec['load'] = False; res['assets'].append(rec); continue
            rec['name'] = a.get_name()
            rec['play_length'] = round(float(a.get_play_length()), 6)
            for k in ['rate_scale','sequence_length','enable_root_motion']:
                try: rec[k] = float(a.get_editor_property(k)) if k != 'enable_root_motion' else bool(a.get_editor_property(k))
                except Exception as e: rec[k] = None
            try:
                rec['additive_type'] = str(a.get_editor_property('additive_anim_type'))
            except Exception: pass
            try:
                sk = a.get_skeleton()
                rec['skeleton'] = sk.get_path_name() if sk else None
            except Exception as e:
                rec['skeleton'] = None
            try:
                dmi = a.get_editor_property('data_model_interface')
                if dmi:
                    fr = dmi.get_frame_rate()
                    try: rec['fps_num'] = int(fr.numerator); rec['fps_den'] = int(fr.denominator)
                    except Exception:
                        try: rec['fps_num'] = int(fr.numerator); rec['fps_den'] = int(fr.denominator)
                        except Exception: rec['frame_rate'] = str(fr)
                    rec['frames'] = int(dmi.get_number_of_frames())
                    rec['keys'] = int(dmi.get_number_of_keys())
                    rec['dm_play_length'] = round(float(dmi.get_play_length()), 6)
            except Exception as e:
                rec['dm_err'] = str(e)[:120]
        except Exception as e:
            rec['err'] = str(e)[:200]; res['errors'].append(p + ':' + str(e)[:120])
        res['assets'].append(rec)
except Exception as e:
    res['fatal'] = str(e); res['tb'] = traceback.format_exc()
open(OUT, 'w', encoding='utf-8').write(json.dumps(res, ensure_ascii=False, default=str))
'''
r = mcp_lib.exec_python(code, timeout=600)
print(str(r.get('text',''))[:300])
for _ in range(240):
    if os.path.exists(out):
        d=json.load(open(out,encoding='utf-8'))
        print('assets', len(d.get('assets',[])), 'classes', d.get('class_counts'), 'errors', len(d.get('errors',[])), 'fatal', d.get('fatal'))
        break
    time.sleep(1)
else:
    print('timeout waiting anim_dump')
