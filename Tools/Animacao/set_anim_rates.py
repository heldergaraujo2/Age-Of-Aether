# -*- coding: utf-8 -*-
"""Corrige a velocidade de reproducao (RateScale) dos AnimSequences para o ritmo original do acervo.

Fonte: Xulek PlayerObject (AnimationSpeed=25 x PlaySpeed da tabela InitializeActionSpeeds /
ApplyAttackSpeedToActions), MonsterObject/NPCObject (AnimationSpeed=6 x PlaySpeed do
MonsterActionSpeedDatabase com fator x2), WingObject (ModelObject AnimationSpeed=4).
Nossos FBX foram exportados a 30 fps (1 chave = 1 frame), entao RateScale = chaves_por_segundo / 30.
"""
import json, os, time, unreal
UROOT = r'C:\Users\Usuario\Desktop\Source Age Of Aether\Unreal\AgeOfAether'
EV = os.path.join(UROOT, 'PROJECT_MEMORY', 'EVIDENCIAS', 'CONSOLIDACAO')
EAL = unreal.EditorAssetLibrary

PH = '/Game/AgeOfAether/Characters/PlayerHero/'
PH_RATES = {
    'PlayerHero_Act00': 25 * 0.26 / 30,   # Idle (PlayerStopSword)
    'PlayerHero_Act01': 25 * 0.38 / 30,   # Walk (PlayerWalkSword)
    'PlayerHero_Act02': 25 * 0.25 / 30,   # Attack (PlayerAttackSwordRight1)
    'PlayerHero_Act03': 25 * 0.30 / 30,   # Skill (PlayerAttackSkillSword1)
    'PlayerHero_Act04': 25 * 0.40 / 30,   # Hit (PlayerShock)
    'PlayerHero_Act05': 25 * 0.45 / 30,   # Death (PlayerDie1)
    'PlayerHero_Act06': 25 * 0.34 / 30,   # Run (PlayerRunSword)
    'PlayerHero_Act07': 25 * 0.25 / 30,   # Attack2 (PlayerAttackSwordRight2)
    'PlayerHero_Act08': 25 * 0.25 / 30,   # Attack3 (PlayerAttackSwordLeft1)
    'PlayerHero_Act09': 25 * 0.25 / 30,   # Attack4 (PlayerAttackSwordLeft2)
    'PlayerHero_Act10': 25 * 0.30 / 30,   # Skill2 (PlayerAttackSkillSword2)
    'PlayerHero_Act11': 25 * 0.24 / 30,   # TwoHandIdle (PlayerStopTwoHandSword)
    'PlayerHero_Act12': 25 * 0.38 / 30,   # TwoHandWalk (PlayerWalkTwoHandSword)
    'PlayerHero_Act13': 25 * 0.34 / 30,   # TwoHandRun (PlayerRunTwoHandSword)
    'PlayerHero_Act14': 25 * 0.25 / 30,   # TwoHandAttack (PlayerAttackTwoHandSword1)
    'PlayerHero_Act15': 25 * 0.24 / 30,   # TwoHandSkill (PlayerAttackSkillWheel)
    'PlayerHero_Act16': 25 * 0.25 / 30,   # TwoHandAttack2 (PlayerAttackTwoHandSword2)
    'PlayerHero_Act17': 25 * 0.25 / 30,   # TwoHandAttack3 (PlayerAttackTwoHandSword3)
}
MON = '/Game/AgeOfAether/Characters/Monster06/'
MON_RATES = {
    'Monster06AOA_Armature_Monster06_Act00': 6 * (0.25 * 2) / 30,  # Stop1
    'Monster06AOA_Armature_Monster06_Act01': 6 * (0.20 * 2) / 30,  # Stop2
    'Monster06AOA_Armature_Monster06_Act02': 6 * (0.34 * 2) / 30,  # Walk
    'Monster06AOA_Armature_Monster06_Act03': 6 * (0.33 * 2) / 30,  # Attack1
    'Monster06AOA_Armature_Monster06_Act04': 6 * (0.33 * 2) / 30,  # Attack2
    'Monster06AOA_Armature_Monster06_Act05': 6 * (0.50 * 2) / 30,  # Shock
    'Monster06AOA_Armature_Monster06_Act06': 6 * (0.55 * 2) / 30,  # Die
}
NPC = '/Game/AgeOfAether/Characters/NPC_Breeder/'
NPC_RATES = {
    'NPC_Breeder_Act00': 6 / 30.0,
    'NPC_Breeder_Act01': 6 / 30.0,
}
OTHER = {
    '/Game/AgeOfAether/VFX/FlameStrike/FlameStrike_Act00': 0.5,
    '/Game/AgeOfAether/Equipment/Wing02/Wing02_Act00': 4 / 30.0,
}
report = []
jobs = []
for k, v in PH_RATES.items():
    jobs.append((PH + k, v, 'PlayerHero (Xulek AnimationSpeed 25 * PlaySpeed / 30fps)'))
for k, v in MON_RATES.items():
    jobs.append((MON + k, v, 'Monster06 (Xulek AnimationSpeed 6 * PlaySpeed x2 / 30fps)'))
for k, v in NPC_RATES.items():
    jobs.append((NPC + k, v, 'NPC_Breeder (Xulek AnimationSpeed 6 / 30fps)'))
for k, v in OTHER.items():
    jobs.append((k, v, 'VFX/Wing'))
for pkg, rate, why in jobs:
    rec = dict(package=pkg, target_rate=round(rate, 5), why=why, status='pending')
    try:
        anim = unreal.load_asset(pkg)
        if not anim:
            rec['status'] = 'missing'; report.append(rec); continue
        anim.set_editor_property('rate_scale', float(rate))
        EAL.save_asset(pkg, only_if_is_dirty=False)
        rec['rate_after'] = round(float(anim.get_editor_property('rate_scale')), 5)
        try: rec['play_length_raw'] = round(float(anim.get_play_length()), 4)
        except Exception: pass
        rec['status'] = 'ok'
    except Exception as e:
        rec['status'] = 'error'; rec['error'] = str(e)[:250]
    report.append(rec)
    unreal.log('AOA_RATE %s -> %s (%s) %s' % (pkg.split('/')[-1], rec.get('rate_after'), rec['target_rate'], rec['status']))
os.makedirs(EV, exist_ok=True)
with open(os.path.join(EV, 'anim_rates_report.json'), 'w', encoding='utf-8') as f:
    json.dump(dict(timestamp=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()), items=report), f, indent=2, ensure_ascii=False)
