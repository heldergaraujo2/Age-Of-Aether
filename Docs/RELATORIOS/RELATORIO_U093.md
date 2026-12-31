# RELATORIO U09.3 - Correcao definitiva das animacoes (velocidade original + sem cortes/root motion)

- **Data:** 2026-12-26
- **Origem:** feedback do proprietario apos U09.2: "as animacoes ainda cortam porem agora estao extremamente lentas!".
- **Build final:** `AgeOfAetherEditor Win64 Development` exit 0 (`build_u093_a.log`).
- **Automation final:** **89/89 Success, 0 falhas** (`automation_u093_a/index.json`).
- **Guards finais `u093-final`:** legado OK exit 0 (current 16.278.774.961 B, delta 238.781 B, livre 1.777.340.960.768 B); UE OK exit 0 (consumed 40.230.371.859 B, livre 1.777.344.815.104 B).

## Diagnostico (duas causas distintas)
1. **Lentidao extrema (regressao U09.2):** o `UAnimSingleNodeInstanceProxy` da UE calcula `CombinedPlayRate = PlayRate * Sequence->RateScale`. O U09.2 chamou `SetPlayRate(Clip->RateScale)` apos `PlayAnimation`, multiplicando o `RateScale` **duas vezes** (`0.2167² = 0.047`): Idle virava ~4,26 s em vez de ~1,08 s. Confirmado em PIE (slope 0.0469/s).
2. **Cortes/salto agressivo ao reiniciar (causa original):**
   - Acoes de caminhada (`PlayerWalkSword` 17, `PlayerRunSword` 26, `Monster02/09/06 act 2`, `NPC_Smith act 2`) tem `LockPositions=True` no BMD: o cliente Xulek trava X/Y do osso raiz (Bip01) no primeiro key e mantem apenas Z animado. Nosso exportador ignorava esse flag: Bip01 se deslocava **-242,9 unidades** ao longo do ciclo e voltava ao inicio a cada loop -> o personagem/monstro "pulava para tras"/cortava a cada ~0,7-1,7 s.
   - O cliente Xulek avanca `framePos = _animTime % NumAnimationKeys` e interpola o ultimo key de volta ao key 0 (intervalo de fechamento). No FBX/UE o clipe terminava no ultimo key e saltava direto para o key 0 (sem o intervalo 6->0), gerando corte no loop.
   - Acoes one-shot (ataque/skill/hit/morte) tambem nao tinham o intervalo de hold final usado pelo timer do Xulek (`frames/fps`).

## Correcoes aplicadas
- **Runtime (`PlayRate`):** removida a duplicacao; `SetPlayRate(1.0f)` em `AAoaCharacter::PlayClip`/`WingVisual`, `AAoaEnemyActor::PlayClip`, `AAoaMerchantActor` (idle NPC) e `AAoaVfxEffect` — o `RateScale` do asset volta a ser aplicado uma unica vez pela engine. Comentarios registram o contrato `CombinedPlayRate = PlayRate * RateScale`.
- **Exportador (`build_player_assets.py` e `rebuild_model_anims.py`):**
  - `LockPositions`: para osso raiz (indice 0), X/Y fixados no primeiro key; Z continua animado (mesma regra de `ModelObject.Animation.cs`).
  - Quadro extra de fechamento: loops (`Idle/Walk/Run/TwoHandIdle/TwoHandWalk/TwoHandRun`; monstros act 0/1/2) recebem key final = copia do key 0; one-shot (Attack/Skill/Hit/Death/etc.) recebem key final = copia do ultimo key (hold). Com 30 fps e `RateScale = (AnimationSpeed*PlaySpeed)/30`, a duracao resultante e `N_keys/(AnimationSpeed*PlaySpeed)`, identica ao cliente Xulek.
- **Clipes regerados (48):** PlayerHero 18 (`PlayerHero_Act00..17`), Monster02 7, Monster09 7, Monster06 7, NPC_Smith 3, NPC_ElfMerchant 2, NPC_Breeder 2, Wing02 1, Vfx_FlameStrike 1. Relatorios: `Output/PlayerClass/build_player_assets_report.json`, `Output/Consolidacao/fbx/u093_anim_rebuild_report.json`, `EVIDENCIAS/U091/blender_u093_*.log`.
- **Reimport UE (`reimport_u093_anims.py`):** cada FBX importado em pasta temporaria propria (`/Game/AgeOfAether/ReimportAnims/Imp_*`), AnimSequence renomeado para o pacote de destino substituindo o antigo sem tocar em meshes/materiais existentes; 48/48 clipes substituidos (`reimport_u093_anims_report.json`; Monster06 concluido em passo dedicado `rename_monster06_report.json`). Os 48 skeletons temporarios (~500 KB) permanecem em `Content/AgeOfAether/ReimportAnims` referenciados pelos AnimSequences.
- **RateScale reaplicado (`set_anim_rates_u093.py`):** 48/48 OK (`anim_rates_u093_report.json`). Duracoes efetivas: PlayerHero Idle **1.077 s** (7 keys a 6,5/s), Walk **0.737 s**, Run **0.824 s**, Attack **1.120 s**, Skill **1.067 s**, Hit **1.400 s**, Death **2.667 s**; Monster02 idle **2.333 s**, walk **1.715 s**; Monster06 Stop1 **6.667 s** etc.
- **Testes atualizados para o contrato Xulek exato:** CONS05 (`PlayerHero_Act00/02/05` duracoes 1.077/1.12/2.667 s) e R03F_AnimationFollowsMovementAndEvents (janela do ataque 1.12 s em vez de 0.633 s).

## Verificacao PIE (`u093_final_spawn.png` + medicoes)
- Player Idle `PlayerHero_Act00`: `PlayRate=1.000`, `RateScale=0.2167`; posicao avancou 0.1445 s em 0.667 s de jogo -> **0.2166/s = RateScale**; ciclo completo ~1.077 s.
- Player Run `PlayerHero_Act06`: `PlayRate=1.000`, `RateScale=0.2833`; avanco 0.0944 s em 0.333 s -> **0.2835/s**; transicao Idle -> Move (Act06) -> Idle (Act00) normal.
- Hound `Monster02_Act02`: `PlayRate=1.000`, avanco 0.0907 s em 0.667 s -> **0.136/s = RateScale**; alternancia Act02/Act00 conforme patrulha; sem reset a 5 Hz e sem lentidao 4x.
- Root motion: Bip01 X/Y travados nas acoes com `LockPositions` (regra exportada); loop fechado com key 0 -> sem salto de 242,9 unidades.
- Captura final no spawn: `EVIDENCIAS/U091/captures/u093_final_spawn.png` (HUD original, camera isometrica, Lorencia).
- Editor proprio PID 19224 (porta 8001) permanece aberto em `L_Aether_Lorencia` com PIE ativo no spawn para verificacao visual; PID 17780/porta 8000 intocado.

## Pendencias / observacoes
- Os clipes-fonte BMD tem poucos keys (6-20); a interpolacao UE entre keys e linear e agora o loop/hold e exatamente o do cliente Xulek. A suavidade maxima e limitada pela densidade de keys original do acervo.
- Fase 4/Fase 6 de U09.1 nao foram reexecutadas nesta rodada (mudanca restrita a animacoes/Assets + tests); a regressao foi coberta por Automation 89/89 e medicoes PIE de animacao.
- `P-UE-24`, `P-UE-25b`, `P-UE-26`, `P-UE-27` permanecem; U10 nao iniciado.
