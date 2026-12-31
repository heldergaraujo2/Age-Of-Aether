import sys, time, os, json, math
sys.path.insert(0, r'C:\Users\Usuario\Desktop\Source Age Of Aether\Unreal\AgeOfAether\Tools\ReuseAudit')
import mcp_lib
mcp_lib.init()
TMP = r'C:\Users\Usuario\AppData\Local\Temp\opencode'
OUTF = os.path.join(TMP, 'anim_pie_step.json')
DUMP = json.load(open(os.path.join(TMP,'anim_dump.json'), encoding='utf-8'))
PKG = {a['name']: a['package'] for a in DUMP['assets']}
def ue(code, timeout=45):
    if os.path.exists(OUTF): os.remove(OUTF)
    wrapped = "import unreal, json, traceback\nOUT = r'%s'\nres = {'err': None}\ntry:\n%s\nexcept Exception as e:\n    res['err'] = traceback.format_exc()\nopen(OUT,'w',encoding='utf-8').write(json.dumps(res, ensure_ascii=False, default=str))\n" % (OUTF, "\n".join("    "+l for l in code.splitlines()))
    last=''
    for t in range(4):
        try:
            r = mcp_lib.exec_python(wrapped, timeout=timeout)
            if r.get('isError'): return {'err': 'isError: ' + str(r.get('text'))[:300]}
            break
        except Exception as e:
            last=repr(e)[:200]; time.sleep(0.4)
    else: return {'err':'exec fail '+last}
    for _ in range(500):
        if os.path.exists(OUTF):
            try: return json.load(open(OUTF, encoding='utf-8'))
            except Exception: time.sleep(0.02)
        time.sleep(0.02)
    return {'err':'no output'}
BASE='/Game/AgeOfAether/Characters/'
MESHES={
 'PlayerHero':'/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_BaseArmor.PlayerHero_BaseArmor',
 'Modular':'/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_BaseArmor.PlayerHero_BaseArmor',
 'Dragon':'/Game/AgeOfAether/Characters/DragonArmor/SK_Dragon.SK_Dragon',
 'Asas':'/Game/AgeOfAether/Characters/DragonWings/SK_Asas_Dragon.SK_Asas_Dragon',
 'Mon06':'/Game/AgeOfAether/Characters/Monster06/Monster06.Monster06',
 'Mon02':'/Game/AgeOfAether/Characters/Monster02_Hound/Monster02.Monster02',
 'Mon09':'/Game/AgeOfAether/Characters/Monster09_HellSpider/Monster09.Monster09',
 'NPCSmith':'/Game/AgeOfAether/Characters/NPC_Smith/NPC_Smith.NPC_Smith',
 'NPCBreeder':'/Game/AgeOfAether/Characters/NPC_Breeder/NPC_Breeder.NPC_Breeder',
 'NPCElf':'/Game/AgeOfAether/Characters/NPC_ElfMerchant/NPC_ElfMerchant.NPC_ElfMerchant',
 'Wing02':'/Game/AgeOfAether/Equipment/Wing02/Wing02.Wing02',
 'Flame':'/Game/AgeOfAether/VFX/FlameStrike/FlameStrike.FlameStrike',
}
SPECS=[
 ('PlayerHero_Act00','PlayerHero'),('PlayerHero_Act02','PlayerHero'),('PlayerHero_Act05','PlayerHero'),
 ('PlayerHero_Act000','PlayerHero'),('PlayerHero_Act001','PlayerHero'),('PlayerHero_Act011','PlayerHero'),('PlayerHero_Act015','PlayerHero'),('PlayerHero_Act025','PlayerHero'),('PlayerHero_Act034','PlayerHero'),('PlayerHero_Act046','PlayerHero'),('PlayerHero_Act063','PlayerHero'),('PlayerHero_Act148','PlayerHero'),('PlayerHero_Act218','PlayerHero'),('PlayerHero_Act227','PlayerHero'),
 ('AN_PH_BK_02_Idle','Modular'),('AN_Vigilia','Dragon'),('AN_Dragon_Attack1Original','Dragon'),('AN_Asas_Voo','Asas'),
 ('Monster06AOA_Armature_Monster06_Act00','Mon06'),('Monster02_Act00','Mon02'),('Monster09_Act00','Mon09'),
 ('NPC_Smith_Act00','NPCSmith'),('NPC_Breeder_Act00','NPCBreeder'),('NPC_ElfMerchant_Act00','NPCElf'),
 ('Wing02_Act00','Wing02'),('FlameStrike_Act00','Flame'),
]
# ensure PIE running + character
r = ue("ws = unreal.EditorLevelLibrary.get_pie_worlds(True)\nres['worlds'] = [w.get_path_name() for w in ws]\nres['chars'] = len(unreal.GameplayStatics.get_all_actors_of_class(ws[0], unreal.AoaCharacter)) if ws else 0")
if not r.get('worlds') or not r.get('chars'):
    try: mcp_lib.pie_stop(timeout=20)
    except Exception: pass
    time.sleep(1); mcp_lib.pie_start(timeout=120)
    for i in range(50):
        time.sleep(1)
        r = ue("ws = unreal.EditorLevelLibrary.get_pie_worlds(True)\nres['worlds'] = [w.get_path_name() for w in ws]\nres['chars'] = len(unreal.GameplayStatics.get_all_actors_of_class(ws[0], unreal.AoaCharacter)) if ws else 0")
        if r.get('worlds') and r.get('chars'): break
print('PIE:', r, flush=True)
print('dil:', ue("w = unreal.EditorLevelLibrary.get_pie_worlds(True)[0]\nunreal.GameplayStatics.set_global_time_dilation(w, 0.1)\nres['d']=float(unreal.GameplayStatics.get_global_time_dilation(w))"), flush=True)
results=[]
for name, mk in SPECS:
    pkg=PKG.get(name); mp=MESHES[mk]
    if not pkg:
        results.append({'name':name,'error':'pkg not found'}); continue
    start=ue("""
w = unreal.EditorLevelLibrary.get_pie_worlds(True)[0]
c = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.AoaCharacter)[0]
c.set_actor_tick_enabled(False)
comps = {x.get_name(): x for x in c.get_components_by_class(unreal.SkeletalMeshComponent)}
comp = comps['CharacterMesh']
mesh = unreal.load_asset(r'%s')
seq = unreal.load_asset(r'%s')
if not seq: res['err']='seq missing'
if seq:
    if mesh:
        comp.set_skeletal_mesh_asset(mesh)
    comp.play_animation(seq, True)
    comp.set_play_rate(1.0)
    res['pos']=float(comp.get_position()); res['t']=float(unreal.GameplayStatics.get_time_seconds(w))
    res['length']=float(seq.get_play_length()); res['rate']=float(seq.get_editor_property('rate_scale'))
    res['frames']=int(seq.get_editor_property('data_model_interface').get_number_of_frames())
    res['play_rate']=float(comp.get_play_rate()); res['global_anim_rate']=float(comp.global_anim_rate_scale)
    res['mesh_loaded']=bool(mesh); res['mesh_now']=comp.get_skinned_asset().get_path_name() if comp.get_skinned_asset() else None
""" % (mp, pkg))
    if start.get('err'):
        results.append({'name':name,'pkg':pkg,'error':start['err']}); print('ERR',name,str(start)[:200],flush=True); continue
    samples=[[start['t'],start['pos']]]
    for i in range(18):
        time.sleep(0.13)
        s=ue("""
w = unreal.EditorLevelLibrary.get_pie_worlds(True)[0]
c = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.AoaCharacter)[0]
comp = {x.get_name(): x for x in c.get_components_by_class(unreal.SkeletalMeshComponent)}['CharacterMesh']
res['pos']=float(comp.get_position()); res['t']=float(unreal.GameplayStatics.get_time_seconds(w))
res['playing']=bool(comp.is_playing())
""")
        if not s.get('err'): samples.append([s['t'],s['pos']])
    L=start['length']; R=start['rate']
    td=0.0; tt=0.0; prev=samples[0]
    for cur in samples[1:]:
        dt=cur[0]-prev[0]
        if dt<=1e-6: continue
        d=cur[1]-prev[1]
        if d < -L/2: d+=L
        elif d > L/2: d-=L
        td+=d; tt+=dt; prev=cur
    slope=td/tt if tt>0 else None
    rec={'name':name,'pkg':pkg,'mesh':start.get('mesh_now'),'mesh_solicitado':mp,'mesh_loaded':start.get('mesh_loaded'),
         'rate_scale':round(R,5),'play_length':round(L,5),'frames':start.get('frames'),'play_rate':start.get('play_rate'),
         'global_anim_rate':start.get('global_anim_rate'),'world_dilation':0.1,'samples':len(samples),
         'game_dt_total':round(tt,4),'slope_asset_per_game_s':round(slope,5) if slope is not None else None,
         'effective_duration_s':round(L/slope,4) if slope and slope>0 else None,
         'effective_playrate_ratio':round(slope/R,3) if slope and R else None}
    results.append(rec); print(json.dumps(rec,ensure_ascii=False),flush=True)
json.dump(results, open(os.path.join(TMP,'anim_pie_results_final.json'),'w',encoding='utf-8'), indent=1, ensure_ascii=False)
try: ue("w = unreal.EditorLevelLibrary.get_pie_worlds(True)[0]\nunreal.GameplayStatics.set_global_time_dilation(w, 1.0)")
except Exception: pass
try: mcp_lib.pie_stop(timeout=30)
except Exception: pass
print('DONE',len(results),flush=True)
