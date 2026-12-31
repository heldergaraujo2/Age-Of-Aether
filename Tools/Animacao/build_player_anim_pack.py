# -*- coding: utf-8 -*-
"""U11/U13: exporta TODO o pacote de animacoes ORIGINAIS restante de player.bmd (266 acoes) como FBX."""
import bpy, json, os, sys, time, importlib.util
U = r'C:\Users\Usuario\Desktop\Source Age Of Aether\Unreal\AgeOfAether'
SCRIPTS = os.path.join(U, 'Tools', 'ReuseAudit'); sys.path.insert(0, SCRIPTS)
import build_player_assets as BPA
OUT = os.path.join(BPA.OUT_ROOT, 'fbx_pack'); os.makedirs(OUT, exist_ok=True)
USED = set(c[2] for c in BPA.CLIPS)
started = time.time()
d, ver, dec = BPA.XC.load_bmd_bytes(BPA.PLAYER_BMD)
pbmd = BPA.B.parse_bmd_v10(d)
bones = pbmd['bones']; names = BPA.B.unique_names(bones); rest_world = BPA.B.build_rest_world(bones, 0, 0)
name_world = {names[bi]: rest_world[bi] for bi, b in enumerate(bones) if not b['dummy']}
BPA.B.reset_scene()
arm = BPA.B.create_armature(bones, names, rest_world); arm.name = 'AOA_Armature'
mat_cache = {}; missing = set(); base_objs = []
for tag, fn in BPA.BASE_PIECES:
    objs = BPA.build_piece('PlayerHero_Base', tag, fn + '.bmd', arm, bones, names, rest_world, name_world, mat_cache, missing)
    for o in objs: base_objs.append(o['obj'])
out = []; count = pbmd['action_count']; skipped = []
for idx in range(count):
    if idx in USED: continue
    clip = 'PlayerHero_Act%03d' % idx
    try:
        BPA.clear_pose(arm)
        lock = bool(pbmd['actions'][idx]['lock'])
        nkeys = BPA.bake_action(arm, bones, names, rest_world, idx, clip, loop=False, lock_positions=lock)
        fbx = os.path.join(OUT, clip + '.fbx')
        BPA.export_fbx(fbx, arm, base_objs, True, clip, nkeys - 1)
        out.append(dict(index=idx, name=clip, keys=nkeys, lock=lock, fbx=fbx, bytes=os.path.getsize(fbx)))
    except Exception as e:
        skipped.append(dict(index=idx, error=str(e)[:160]))
rep = dict(timestamp=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()), total_actions=count, used_existing=sorted(USED), exported=len(out), skipped=skipped, duration_s=round(time.time() - started, 1), clips=out)
json.dump(rep, open(os.path.join(BPA.OUT_ROOT, 'anim_pack_report.json'), 'w', encoding='utf-8'), indent=1)
print('AOA_PACK_DONE ' + json.dumps(dict(exported=len(out), skipped=len(skipped), total=count, duration=rep['duration_s'])))
