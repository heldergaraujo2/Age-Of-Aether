# -*- coding: utf-8 -*-
"""U09.3: reaplica RateScale (ritmo original Xulek) nos AnimSequences reimportados.
Com o quadro extra de fechamento/hold, PlayLength = nkeys/30 e RateScale = (AnimationSpeed*PlaySpeed)/30
resulta em duracao = nkeys / (AnimationSpeed*PlaySpeed), identica ao cliente Xulek."""
import json, os, time, unreal
UROOT = r'C:\Users\Usuario\Desktop\Source Age Of Aether\Unreal\AgeOfAether'
EV = os.path.join(UROOT, 'PROJECT_MEMORY', 'EVIDENCIAS', 'U091')
EAL = unreal.EditorAssetLibrary
jobs = []
PH = '/Game/AgeOfAether/Characters/PlayerHero/'
PH_RATES = {
    'PlayerHero_Act00': 25*0.26/30, 'PlayerHero_Act01': 25*0.38/30, 'PlayerHero_Act02': 25*0.25/30,
    'PlayerHero_Act03': 25*0.30/30, 'PlayerHero_Act04': 25*0.40/30, 'PlayerHero_Act05': 25*0.45/30,
    'PlayerHero_Act06': 25*0.34/30, 'PlayerHero_Act07': 25*0.25/30, 'PlayerHero_Act08': 25*0.25/30,
    'PlayerHero_Act09': 25*0.25/30, 'PlayerHero_Act10': 25*0.30/30, 'PlayerHero_Act11': 25*0.24/30,
    'PlayerHero_Act12': 25*0.38/30, 'PlayerHero_Act13': 25*0.34/30, 'PlayerHero_Act14': 25*0.25/30,
    'PlayerHero_Act15': 25*0.24/30, 'PlayerHero_Act16': 25*0.25/30, 'PlayerHero_Act17': 25*0.25/30,
}
for k, v in PH_RATES.items(): jobs.append((PH + k, v))
MON = '/Game/AgeOfAether/Characters/Monster06/'
for k, v in {
    'Monster06AOA_Armature_Monster06_Act00': 6*(0.25*2)/30, 'Monster06AOA_Armature_Monster06_Act01': 6*(0.20*2)/30,
    'Monster06AOA_Armature_Monster06_Act02': 6*(0.34*2)/30, 'Monster06AOA_Armature_Monster06_Act03': 6*(0.33*2)/30,
    'Monster06AOA_Armature_Monster06_Act04': 6*(0.33*2)/30, 'Monster06AOA_Armature_Monster06_Act05': 6*(0.50*2)/30,
    'Monster06AOA_Armature_Monster06_Act06': 6*(0.55*2)/30,
}.items(): jobs.append((MON + k, v))
for base, rates in [
    ('/Game/AgeOfAether/Characters/Monster02_Hound/Monster02_Act', [0.10, 0.08, 0.136, 0.132, 0.132, 0.20, 0.22]),
    ('/Game/AgeOfAether/Characters/Monster09_HellSpider/Monster09_Act', [0.10, 0.08, 0.28, 0.132, 0.132, 0.20, 0.22]),
    ('/Game/AgeOfAether/Characters/NPC_Smith/NPC_Smith_Act', [0.20, 0.20, 0.20]),
    ('/Game/AgeOfAether/Characters/NPC_ElfMerchant/NPC_ElfMerchant_Act', [0.20, 0.20]),
    ('/Game/AgeOfAether/Characters/NPC_Breeder/NPC_Breeder_Act', [6/30.0, 6/30.0]),
]:
    for i, r in enumerate(rates): jobs.append((base + '%02d' % i, r))
jobs.append(('/Game/AgeOfAether/Equipment/Wing02/Wing02_Act00', 4/30.0))
jobs.append(('/Game/AgeOfAether/VFX/FlameStrike/FlameStrike_Act00', 0.5))
report = []
for pkg, rate in jobs:
    rec = dict(package=pkg, target_rate=round(rate, 5), status='pending')
    try:
        anim = unreal.load_asset(pkg)
        if not anim:
            rec['status'] = 'missing'; report.append(rec); continue
        anim.set_editor_property('rate_scale', float(rate))
        EAL.save_asset(pkg, only_if_is_dirty=False)
        rec['rate_after'] = round(float(anim.get_editor_property('rate_scale')), 5)
        rec['play_length'] = round(float(anim.get_play_length()), 4)
        rec['duration'] = round(rec['play_length'] / rec['rate_after'], 3)
        rec['status'] = 'ok'
    except Exception as e:
        rec['status'] = 'error'; rec['error'] = str(e)[:200]
    report.append(rec)
    unreal.log('AOA_RATE %s rate=%.5f len=%.4f dur=%.3f %s' % (pkg.split('/')[-1], rec.get('rate_after', 0), rec.get('play_length', 0), rec.get('duration', 0), rec['status']))
os.makedirs(EV, exist_ok=True)
open(os.path.join(EV, 'anim_rates_u093_report.json'), 'w', encoding='utf-8').write(json.dumps(dict(timestamp=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()), items=report), indent=2, ensure_ascii=False))
unreal.log('AOA_RATE SUMMARY total=%d ok=%d' % (len(report), sum(1 for r in report if r['status'] == 'ok')))
