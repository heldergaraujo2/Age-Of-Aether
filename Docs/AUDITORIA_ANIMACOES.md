# Auditoria de animações — Age of Aether (Unreal Engine 5.9)

- **Data da auditoria:** 2026-12-31
- **Escopo:** investigação somente-leitura de todas as `Animation Sequences` do projeto local `Unreal/AgeOfAether`, dos scripts de importação/conversão, do código C++ de reprodução e de medições reais em PIE no editor.
- **Regra da missão:** apenas investigar e documentar. **Nenhum `RateScale`, `PlayRate`, asset, código ou configuração de jogo foi alterado.**
- **Anexos (dados completos):**
  - [`Docs/auditoria_animacoes_sequencias.csv`](auditoria_animacoes_sequencias.csv) — 9.000 sequences com taxa atual, taxa de referência Xulek, duração, fator de velocidade, status e uso no jogo.
  - [`Docs/auditoria_animacoes_pie.csv`](auditoria_animacoes_pie.csv) — 26 medições reais em PIE (slope medido, duração efetiva, razão vs `RateScale`).
  - [`Docs/manifestos/USO_ANIMACOES_NO_JOGO.csv`](manifestos/USO_ANIMACOES_NO_JOGO.csv) — vínculos de cada clipe usado no código.
  - [`Docs/manifestos/INCOMPATIVEIS_AUSENTES_FALLBACK.csv`](manifestos/INCOMPATIVEIS_AUSENTES_FALLBACK.csv) — incorretos, ausentes, fallbacks e limitações.
  - Scripts reproduzíveis publicados em [`Tools/Animacao/`](../Tools/Animacao/README.md).

## 1. Resumo executivo / causa raiz

**Não existe multiplicação duplicada de velocidade no Unreal.** O motor aplica `PlayRate (1,0) × Sequence->RateScale` exatamente uma vez, `GlobalAnimRateScale` está em 1,0, não há `TimeDilation`/`CustomTimeDilation` no jogo, não há Tick duplicado e todos os pontos de chamada `PlayAnimation` usam `SetPlayRate(1.0f)` (ou o default 1,0). As 26 medições reais em PIE confirmaram `slope = RateScale` com razão **1,000** em todos os casos.

**A causa real da aceleração (percebida como “2×”, na prática 2,5×–4× nos clipes mais visíveis) é a taxa `RateScale` errada no pacote bruto de animações do jogador `PlayerHero_Act000..Act283`:**

- `Tools/ReuseAudit/import_player_anim_pack.py:39` grava `rate_scale = 25.0 / 30.0 = 0.83333` em **todos os 266 clipes** do pack bruto (`PlayerHero_Act000..Act283`, excluindo os 18 índices já cobertos pelos aliases `Act00..Act17`).
- No cliente de referência Xulek cada ação tem seu próprio `PlaySpeed` (`PlayerObject.cs:1352-1446` e `:1470-1620`), aplicado como `_animTime += delta * PlaySpeed * AnimationSpeed` (`ModelObject.Animation.cs:224`, `AnimationSpeed = 25` em `PlayerObject.cs:373`, `framePos = _animTime % totalFrames` em `:249`). O `RateScale` correto para um FBX exportado a 30 fps é `(25 × PlaySpeed) / 30`.
- Dos 266 clipes brutos, **222 estão errados** (fator **1,32× a 6,67×**; a maioria dos usados em gameplay fica em **2,0×–4,0×**) e 44 usam `PlaySpeed = 1,0` por default e portanto coincidem com `0.83333` (ex.: `Act000` “Set” e `Act218` “PlayerSalute1”).
- Os 18 aliases curados `PlayerHero_Act00..Act17` estão **corretos** (0,20–0,375). Os 16 retargets do Dragon, monstros, NPCs, asa `Wing02`, `FlameStrike`, idles modulares `ModularPH_02` e clipes autorais `AN_Vigilia`/`DragonWings` também estão corretos.
- Onde o pack bruto errado é usado no jogo:
  - **Locomoção desarmada/em área segura** (`AAoaCharacter::GetLocomotionClipFor`, `AoaCharacter.cpp:2998-3014`): `Act000/Act001` (idle), `Act015/Act016` (walk), `Act025` (run) → walk **2,63×**, run **2,94×**, StopMale **3,57×**.
  - **Voo / hover com asas** (`AoaCharacter.cpp:3002-3004`, `WingFlyActIndex=34`, `WingStopFlyActIndex=11` em `:2842`): `Act034` **2,94×**, `Act011` **3,57×**.
  - **Skills/magias** (`AAoaCharacter::PickSkillAnim`, `AoaCharacter.cpp:3016-3054`): `Act146..154`, `160`, `168`, `172`, `183..185`, `62..64` → **1,45× a 4,00×** (ex.: `Act154` PlayerSkillHell = **exatamente 2,00×**; `Act063` = 3,33×; `Act148` = 3,45×; `Act150/160/168/172` = 4,00×).
  - **Lobby / SelectChar** (`AoaSelectCharRules.cpp:400-444`, `AoaSelectCharHeroActor.cpp:624-844`): `DepartFlyClip Act034` **2,94×**, `DepartGroundClip Act025` **2,94×** / `Act027` **2,94×**, showcases de armas `Act046/047` **4,00×**, `Act050/051` **3,33×**, `Act148` **3,45×**, `Act038` **1,67×**.
- Efeito colateral de sincronização: `AAoaCharacter::GetClipDuration` (`AoaCharacter.cpp:670-675`), `AAoaEnemyActor::GetClipDuration` (`AoaEnemyActor.cpp:286-289`) e `AAoaSelectCharHeroActor::ClipDuration` (`AoaSelectCharHeroActor.cpp:57-62`) usam `PlayLength / RateScale`. Com `RateScale` errado, a duração calculada de one-shots (ataque/skill/hit/death/transições de showcase) fica 1,5×–4× menor que a original, cortando a animação e retornando ao Idle antes do ritmo Xulek.
- **Segundo defeito de mapeamento encontrado (não é velocidade, é clipe errado):** `GetLocomotionClipFor` usa `Neutral = 0` para idle e `Neutral + 1 = 1` para feminino (`AoaCharacter.cpp:3008-3010`). No Xulek o idle é `PlayerStopMale = 1` (PlaySpeed 0,28) e `PlayerStopFemale = 2`; o índice 0 é `Set` (pose de 3 frames, default 1,0). Assim o masculino usa `Act000` (“Set”) em vez de `Act001` (`PlayerStopMale`), e o feminino usa `Act001` (`PlayerStopMale`, 3,57× rápido) em vez de `Act002` (`PlayerStopFemale`).
- O teste `U13Tests.cpp:110` (`AgeOfAether.U11.PacoteCompletoAnimacoesOriginais`) **trava a expectativa errada** `RateScale == 25/30` para `Act000..Act283`; por isso a regressão passou despercebida pelos testes.

## 2. Metodologia e evidências

### 2.1 Inventário do editor (UE 5.9, Python via MCP)

Varredura de `/Game` recursiva pelo `AssetRegistry` no editor:

- **9.000 `AnimSequence`** (nenhum `AnimMontage`/`BlendSpace`/`PoseAsset`/`AnimComposite`).
- Distribuição de FPS de amostragem: **8.456 a 24 fps** (mapas/ambiente), **537 a 30 fps** (personagens/animações), **7 a 12 fps** (`Visual03/Malhas`).
- Distribuição de `RateScale`: **8.670 com 1,0** e **330 diferentes de 1,0**:
  - `PlayerHero`: 284 (18 aliases + 266 pack bruto)
  - `DragonArmor/Retarget`: 16
  - `Monster06`: 7; `Monster02_Hound`: 7; `Monster09_HellSpider`: 7
  - `NPC_Smith`: 3; `NPC_Breeder`: 2; `NPC_ElfMerchant`: 2
  - `Equipment/Wing02`: 1; `VFX/FlameStrike`: 1
- Por categoria: `Mapas_Ambiente` 8.577, `PlayerHero` 284, `IcarusII_Ambiente` 37, `ModularPH_02` 18, `CorposModulares_V1_Legado` 18, `DragonArmor_Retarget` 16, `DragonWings` 8, `Monster06/02/09` 21, `NPC` 7, `Visual03_Malhas` 7, `LibraryAudit_Samples` 4, `DragonArmor` 1, `Wing02` 1, `FlameStrike` 1.
- Status do inventário: *222 `INCORRETO_RATESCALE`*, 44 `OK_RATESCALE_DEFAULT` (raw com PlaySpeed default 1,0), 18 `OK_ALIAS_CURADO`, 16 `OK_RETARGET`, 27 `OK_AUTORADO` (18 ModularPH_02 + 8 DragonWings + 1 AN_Vigilia), 21 `OK_MONSTRO`, 7 `OK_NPC`, 1 `OK_ASA`, 1 `OK_VFX`, 8.643 `AUTORADO_NAO_MEDIDO_EM_PIE` (ambiente/legado/amostras).

Script usado: `Tools/Animacao/auditar_anim_sequences.py` (executado no editor via MCP; resultado bruto usado para gerar o CSV de 9.000 linhas).

### 2.2 Fórmula no Unreal Engine 5.9 (código do motor)

- `Engine/Source/Runtime/Engine/Private/Animation/AnimSequenceBase.cpp:516`:
  `const float PlayRate = Instance.PlayRateMultiplier * RateScale;`
- `AnimSequenceBase.cpp:520`:
  `DeltaTime = PlayRate * Context.GetDeltaTime();` e em `:532` `FAnimationRuntime::AdvanceTime(..., DeltaTime, CurrentTime, GetPlayLength());`
- `Engine/Source/Runtime/Engine/Private/Animation/AnimSingleNodeInstanceProxy.cpp:614`:
  `const float CombinedPlayRate = NewPlayRate*Sequence->RateScale;`
- `SkeletalMeshComponent.cpp:444`: `GlobalAnimRateScale = 1.0f` (default; nenhum código do projeto altera).
- `SkeletalMeshComponent.cpp:1765-1784`: `UpdateAnimation(DeltaTime * GlobalAnimRateScale, ...)`.

Portanto, com `PlayAnimation(Clip, bLoop)` + `SetPlayRate(1.0f)`, a velocidade efetiva em segundos-de-animação por segundo-de-jogo é exatamente `Sequence->RateScale`. A duração efetiva é `PlayLength / RateScale`.

### 2.3 Referência original Xulek

- `Xulek/Client.Main/Objects/Player/PlayerObject.cs:373`: `AnimationSpeed = 25f;`
- `PlayerObject.cs:1352-1446` (`InitializeActionSpeeds`) e `:1470-1620` (`ApplyAttackSpeedToActions`): tabela de `PlaySpeed` por `PlayerAction` (`SetActionSpeed` em `:1328-1333` escreve `actions[(int)action].PlaySpeed`).
- `PlayerObject.cs:2660,2674,3403`: idle masculino/feminino = `PlayerStopMale` (1) / `PlayerStopFemale` (2).
- `Xulek/Client.Main/Objects/ModelObject.Animation.cs:224`: `_animTime += delta * (action.PlaySpeed == 0 ? 1.0f : action.PlaySpeed) * AnimationSpeed;`
- `ModelObject.Animation.cs:249`: `framePos = _animTime % totalFrames;` (e `:230-239` para hold de morte/um-shot).
- `Xulek/Client.Data/BMD/BMDTextureAction.cs:10`: `public float PlaySpeed { get; set; } = 1f;` (default 1,0 para ações não listadas).
- `Xulek/Client.Main/Controllers/AnimationController.cs:421`: duração = `frames / (AnimationSpeed * PlaySpeed)` (mínimo 0,3 s).

Conversão para Unreal: os FBX de animação foram exportados com 1 chave por frame a 30 fps (`build_player_assets.py`/`bmd_to_blender_v2.py`), então `RateScale = (25 × PlaySpeed) / 30`.

**Validação da tabela reconstruída:** os 18 aliases curados (`build_player_assets.py:41-60`) correspondem às ações brutas 4, 17, 39, 60, 141, 231, 26, 40, 41, 42, 61, 5, 18, 28, 43, 65, 44, 45. Calculando `25 × PlaySpeed / 30` com a tabela Xulek, **os 18 valores batem exatamente com o `RateScale` dos assets** (0,21667; 0,31667; 0,20833; 0,25; 0,33333; 0,375; 0,28333; 0,20833; 0,20833; 0,20833; 0,25; 0,20; 0,31667; 0,28333; 0,20833; 0,20; 0,20833; 0,20833). Isso confirma que a tabela é a mesma referência usada no Unreal.

### 2.4 Medições reais em PIE (editor, 2026-12-31)

Procedimento (`Tools/Animacao/medir_playrate_pie.py`):

- PIE iniciado no mapa `/Game/AgeOfAether/World/L_Aether_WorldOpen` (UE 5.9 editor, RHI normal).
- `AoaCharacter` do mundo com tick do ator desativado para não sobrescrever o estado; `CharacterMesh` em `ANIMATION_SINGLE_NODE`; para cada clipe: `SetSkeletalMeshAsset` da malha compatível, `PlayAnimation(seq, true)`, `SetPlayRate(1.0)`.
- Para reduzir aliasing de amostragem com poucos FPS do editor, a dilatação global do mundo foi temporariamente ajustada para **0,1** durante a coleta (o slope é calculado em segundos de jogo; a razão `slope / RateScale` não depende da dilatação). Ao final a dilatação foi restaurada para 1,0 e o PIE encerrado.
- 19 amostras por clipe (~0,28 s de tempo de jogo), lendo `USkeletalMeshComponent.GetPosition()` e `GameplayStatics.GetTimeSeconds()`; `GetPlayRate()` = 1,0 e `GlobalAnimRateScale` = 1,0 em todas as amostras; malha carregada confirmada (`mesh_loaded=true`).
- **Resultado:** 26/26 clipes com `slope medido == RateScale do asset` (razão 1,000; status `MEDIDO_OK`).

| Clipe | `RateScale` asset | Slope medido (asset-s / jogo-s) | Duração efetiva medida | Referência Xulek (`PlaySpeed` → rate) | Fator atual vs referência |
|---|---:|---:|---:|---|---:|
| `PlayerHero_Act00` (alias Idle) | 0,21667 | 0,21667 | 1,077 s | 0,26 → 0,21667 | 1,00× |
| `PlayerHero_Act02` (alias Attack) | 0,20833 | 0,20833 | 1,120 s | 0,25 → 0,20833 | 1,00× |
| `PlayerHero_Act05` (alias Death) | 0,37500 | 0,37500 | 2,667 s | 0,45 → 0,37500 | 1,00× |
| `PlayerHero_Act000` (raw Set) | 0,83333 | 0,83333 | 0,120 s | default 1,0 → 0,83333 | 1,00× |
| `PlayerHero_Act001` (raw StopMale) | 0,83333 | 0,83333 | 0,240 s | 0,28 → 0,23333 | **3,57×** |
| `PlayerHero_Act011` (raw StopFly) | 0,83333 | 0,83333 | 0,240 s | 0,28 → 0,23333 | **3,57×** |
| `PlayerHero_Act015` (raw WalkMale) | 0,83333 | 0,83333 | 0,280 s | 0,38 → 0,31667 | **2,63×** |
| `PlayerHero_Act025` (raw Run) | 0,83333 | 0,83333 | 0,280 s | 0,34 → 0,28333 | **2,94×** |
| `PlayerHero_Act034` (raw Fly) | 0,83333 | 0,83333 | 0,240 s | 0,34 → 0,28333 | **2,94×** |
| `PlayerHero_Act046` (raw AttackSpear1) | 0,83333 | 0,83333 | 0,280 s | 0,25 → 0,20833 | **4,00×** |
| `PlayerHero_Act063` (raw AttackSkillSword4) | 0,83333 | 0,83333 | 0,280 s | 0,30 → 0,25000 | **3,33×** |
| `PlayerHero_Act148` (raw SkillWeapon1) | 0,83333 | 0,83333 | 0,240 s | 0,29 → 0,24167 | **3,45×** |
| `PlayerHero_Act218` (raw Salute1) | 0,83333 | 0,83333 | 0,760 s | default 1,0 → 0,83333 | 1,00× |
| `PlayerHero_Act227` (raw PointDance) | 0,83333 | 0,83333 | 4,000 s | default 1,0 → 0,83333 | 1,00× |
| `AN_PH_BK_02_Idle` (ModularPH_02) | 1,00000 | 1,00000 | 10,000 s | autoral 10 s | 1,00× |
| `AN_Vigilia` (Dragon) | 1,00000 | 1,00000 | 5,000 s | autoral 5 s | 1,00× |
| `AN_Dragon_Attack1Original` (retarget) | 0,20833 | 0,20833 | 1,120 s | 0,25 → 0,20833 | 1,00× |
| `AN_Asas_Voo` (DragonWings) | 1,00000 | 1,00000 | 1,400 s | autoral 1,4 s | 1,00× |
| `Monster06...Act00` | 0,10000 | 0,10000 | 6,667 s | 6×(0,25×2)/30 | 1,00× |
| `Monster02_Act00` | 0,10000 | 0,10000 | 2,333 s | 6×(0,25×2)/30 | 1,00× |
| `Monster09_Act00` | 0,10000 | 0,10000 | 2,000 s | 6×(0,25×2)/30 | 1,00× |
| `NPC_Smith_Act00` | 0,20000 | 0,20000 | 1,833 s | 6/30 | 1,00× |
| `NPC_Breeder_Act00` | 0,20000 | 0,20000 | 1,500 s | 6/30 | 1,00× |
| `NPC_ElfMerchant_Act00` | 0,20000 | 0,20000 | 3,333 s | 6/30 | 1,00× |
| `Wing02_Act00` | 0,13333 | 0,13333 | 1,750 s | 4/30 | 1,00× |
| `FlameStrike_Act00` | 0,50000 | 0,50000 | 0,933 s | 0,50 (Xulek FlameStrikeEffect) | 1,00× |

Conclusão das medições: o SingleNode reproduz exatamente o `RateScale` do asset; a aceleração vem do valor errado gravado no asset, não de uma segunda multiplicação em runtime.

## 3. Clipes de gameplay afetados (referência Xulek)

| Uso | Clipe raw | `PlaySpeed` Xulek | Rate correto | Rate atual | Fator | Onde é usado |
|---|---|---:|---:|---:|---:|---|
| Idle masculino (deveria ser `Act001`) | `Act001` PlayerStopMale | 0,28 | 0,23333 | 0,83333 | 3,57× | `AoaCharacter.cpp:3008-3010` (feminino usa `Act001`; masculino usa `Act000` “Set”) |
| Idle feminino | `Act002` PlayerStopFemale | 0,28 | 0,23333 | 0,83333 | 3,57× | `AoaCharacter.cpp:3008-3010` (não usado: usa `Act001`) |
| Hover / StopFly | `Act011` PlayerStopFly | 0,28 | 0,23333 | 0,83333 | 3,57× | `AoaCharacter.cpp:3002-3004,2842` |
| Walk área segura/desarmado | `Act015`/`Act016` | 0,38 | 0,31667 | 0,83333 | 2,63× | `AoaCharacter.cpp:3008-3010` |
| Run desarmado/fora da área segura | `Act025` | 0,34 | 0,28333 | 0,83333 | 2,94× | `AoaCharacter.cpp:3008-3010` |
| Run duas espadas (lobby) | `Act027` | 0,34 | 0,28333 | 0,83333 | 2,94× | `AoaSelectCharRules.cpp:443` |
| Voo com asas | `Act034` PlayerFly | 0,34 | 0,28333 | 0,83333 | 2,94× | `AoaCharacter.cpp:3002-3004,2842`; `AoaSelectCharRules.cpp:400` |
| Showcase Fist | `Act038` | 0,60 | 0,50000 | 0,83333 | 1,67× | `AoaSelectCharRules.cpp:425,436` |
| Showcase Spear / Scythe | `Act046`/`Act047` | 0,25 | 0,20833 | 0,83333 | 4,00× | `AoaSelectCharRules.cpp:420,424` |
| Showcase Bow / Crossbow | `Act050`/`Act051` | 0,30 | 0,25000 | 0,83333 | 3,33× | `AoaSelectCharRules.cpp:421-422` |
| Showcase Staff / SkillWeapon1 | `Act148` | 0,29 | 0,24167 | 0,83333 | 3,45× | `AoaSelectCharRules.cpp:423`; `AoaCharacter.cpp:3050` |
| Skills espada 62/63/64 | `Act062/063/064` | 0,27/0,30/0,24 | 0,225/0,25/0,20 | 0,83333 | 3,70×/3,33×/4,17× | `AoaCharacter.cpp:3045-3048` (`60+PickIdx`) |
| Skills mãos/arma 146–149 | `Act146..149` | 0,29 | 0,24167 | 0,83333 | 3,45× | `AoaCharacter.cpp:3036,3050` |
| Skill Elf 150 | `Act150` | 0,25 | 0,20833 | 0,83333 | 4,00× | `:3036-3038` |
| Teleporte 151 | `Act151` | 0,30 | 0,25000 | 0,83333 | 3,33× | `:3037` |
| Flash 152 | `Act152` | 0,40 | 0,33333 | 0,83333 | 2,50× | `:3043,3050` |
| Inferno 153 | `Act153` | 0,60 | 0,50000 | 0,83333 | 1,67× | `:3040,3042` |
| Hell 154 | `Act154` | 0,50 | 0,41667 | 0,83333 | **2,00×** | `:3041-3042` |
| Chain Lightning 160 | `Act160` | 0,25 | 0,20833 | 0,83333 | 4,00× | `:3039` |
| Drain Life 168 | `Act168` | 0,25 | 0,20833 | 0,83333 | 4,00× | `:3040` |
| Summon 172 | `Act172` | 0,25 | 0,20833 | 0,83333 | 4,00× | `:3038` |
| Gigantic Storm 183 | `Act183` | 0,55 | 0,45833 | 0,83333 | 1,82× | `:3044` |
| Flame Strike 184 | `Act184` | 0,69 | 0,57500 | 0,83333 | 1,45× | `:3041` |
| Lightning Shock 185 | `Act185` | 0,35 | 0,29167 | 0,83333 | 2,86× | `:3043` |

> Observação: os fatores são calculados com `attackSpeed = 0` e `magicSpeed = 0` (baseline). No Xulek, `ApplyAttackSpeedToActions` soma `attackSpeed*0,004` / `magicSpeed*0,002` a esses valores; o Unreal não implementa essa variação dinâmica hoje (ver limitações).

### 3.1 Clipes que NÃO estão acelerados

- **Aliases `Act00..Act17`**: curados e corretos (usados em idle/ataque/skill/hit/death com arma, `AoaCharacter.cpp:146-163`; `SelectCharHeroActor` usa `Act02/Act08/Act14` corretos).
- **`Act218` Salute1**: `PlaySpeed` default 1,0 no Xulek (não é listado em `InitializeActionSpeeds`); o rate 0,8333 está correto. O Salute de 19 frames dura 0,76 s tanto no PIE quanto na referência.
- **`Act000` (Set)**: default 1,0; o rate está correto, mas o clipe é a pose “Set” (3 frames) e não deveria ser usado como idle masculino (ver seção 3.2).
- **ModularPH_02 Idles** (18): clipes autorais de 10,0 s / 300 frames / 30 fps com `RateScale = 1,0`; intencional e coberto por `ModularBodyTests.cpp:268`.
- **DragonArmor Retarget** (16): copiam o rate correto dos originais (0,20–0,375).
- **`AN_Vigilia` e `DragonWings` (8)**: clipes autorais com duração em segundos e rate 1,0.
- **Monstros (Monster06/02/09)**: `6 × (PlaySpeed × 2) / 30` (fator ×2 do `MonsterActionSpeedDatabase` confirmado no Xulek e nos scripts `set_anim_rates*.py`); PIE confirmou 0,10.
- **NPCs**: rate 0,20 (6/30), PIE confirmou.
- **`Wing02_Act00`** 4/30 = 0,1333; **`FlameStrike_Act00`** 0,5 — PIE confirmou.
- **`Mapas/Aether*` (8.577)**, `World/IcarusII` (37), `Visual03/Malhas` (7), `LibraryAudit/Samples` (4), `CorposModulares_V1` legado (18): `RateScale` 1,0; animações de ambiente/legado/autoradas. **Não foram medidas em PIE** nesta auditoria (status `AUTORADO_NAO_MEDIDO_EM_PIE`).

### 3.2 Ausentes, mapeamento incorreto e fallbacks

- **`PlayerHero_Act060` e `Act061` (e mais 16 índices) não existem no pack bruto**: `build_player_anim_pack.py` exclui os índices já usados nos aliases `Act00..Act17` (4, 5, 17, 18, 26, 28, 39–45, 60, 61, 65, 141, 231). `AoaVisualCatalog::Action(60/61)` retorna nulo e `PickSkillAnim` cai para a próxima ação ou para `AnimSkill`/`AnimSkill2` (aliases `Act03`/`Act10`, corretos). Efeito prático: skills de espada com `PickIdx=0/1` não usam o clipe raw e caem no alias; `PickIdx=2/3` usam `Act062/063` acelerados.
- **Idle desarmado**: `GetLocomotionClipFor` (`AoaCharacter.cpp:3008-3010`) usa 0/1 em vez de 1/2 (masculino/feminino), como descrito acima.
- **Dragon em voo**: não existe `AN_Dragon_FlyOriginal`; `SyncDragonAnimation` (`AoaCharacter.cpp:2302`) faz fallback para o Run original retargeteado (`OrigIdx = 6`) e StopFly vira `AN_Vigilia` (Idle). Limitação declarada em comentário.
- **ModularPH_02**: `MG_02`, `DL_02` e `RF_02` são ausentes **intencionalmente** (IDs intermediários proibidos por design); `Resolve`/cache/testes rejeitam e mantêm o último conjunto válido da mesma família (`Docs/RELATORIOS/RELATORIO_PH_02.md`).
- **`CorposModulares_V1`**: legado preservado no Content para rollback (`-AoaLegacyBodyVisual`); não participa do modo modular ativo.
- **Rede de segurança de rate errado não existe**: `SetClipDuration`/`TempAnimEndTime` confiam no `RateScale` do asset; não há checagem em runtime contra a tabela original.

## 4. Multiplicadores duplicados, `DeltaSeconds` e atualizações duplicadas

Auditoria estática de todos os `PlayAnimation`, `SetPlayRate`, `RateScale`, `GlobalAnimRateScale`, `TimeDilation`, `CustomTimeDilation`, `AnimationSpeed`, `PlaySpeed` no `Source/`:

- `AoaCharacter.cpp:1322-1334` (`PlayClip`): `PlayAnimation(Clip,bLoop); SetPlayRate(1.0f);` — comentário U09.3 correto.
- `AoaCharacter.cpp:2242-2243` (`UpdateModularBodyPose`, idle modular): `PlayAnimation(ModularIdleAsset,true); SetPlayRate(1.0f);`
- `AoaCharacter.cpp:2522-2523` (asas Dragon): `SetPlayRate(1.0f); PlayAnimation(...)` — ordem não altera o resultado (PlayAnimation não reseta o PlayRate).
- `AoaDragonBlendAnimInstance.cpp:50-78` (`FAoaDragonBlendAnimInstanceProxy::UpdateAnimationNode`): `Rate = PlayRate * CurrentSequence->RateScale` com `PlayRate = 1.f` default no header (`AoaDragonBlendAnimInstance.h:42`); avança `CurrentTime += Dt * Rate`; não usa SingleNode em paralelo (o `DragonMasterVisual` usa essa AnimInstance; não há `PlayAnimation` no mesmo componente). Crossfade anterior usa a mesma fórmula.
- `AoaEnemyActor.cpp:286-303`: `GetClipDuration = PlayLength/RateScale`; `PlayAnimation` + `SetPlayRate(1.0f)`.
- `AoaSelectCharHeroActor.cpp:57-62` (`ClipDuration`), `:624-844`: todos os `PlayAnimation` seguidos de `SetPlayRate(1.0f)` (linhas 634, 656, 667, 841).
- `AoaMerchantActor.cpp:313-314`, `AoaItemPreviewSubsystem.cpp:831-832` (e `:855` sem SetPlayRate, default 1,0), `AoaVfxEffect.cpp:40-41`, `AoaVisualCatalog.cpp:123` (default 1,0), `AoaAetherSkeletalPropActor.cpp:46` (default 1,0).
- `GlobalAnimRateScale`: só aparece no default do motor (`SkeletalMeshComponent.cpp:444`); nenhum `SetGlobalAnimRateScale` no projeto; **PIE confirmou 1,0**.
- `TimeDilation`/`CustomTimeDilation`: nenhuma ocorrência no `Source/`.
- `AnimationSpeed`/`PlaySpeed`: nenhuma ocorrência no `Source/` (só comentários/testes); são conceitos do Xulek já embutidos no `RateScale`.
- **Tick duplicado**: cada ator tem um único componente líder reproduzindo a animação. Em modo modular, os 5 `PoseableMeshComponent` copiam a pose do `CharacterMesh` (`UpdateModularBodyPose`, `CopyPoseFromSkeletalComponent`) e não reproduzem animação própria. O `AoaCharacter` e o `AoaSelectCharHeroActor` têm Tick próprio apenas para lógica de estado/timers; não chamam `PlayAnimation` a cada frame (só em mudança de estado).
- **Conclusão:** nenhum multiplicador duplicado (o bug inverso de U09.2 — `SetPlayRate(RateScale)` causando 0,047/s — foi corrigido em U09.3 e não regrediu; ver `Docs/RELATORIOS/RELATORIO_U093.md`).

## 5. Sincronização animação × ataque × dano × habilidade

- **One-shots e timers**: `AAoaCharacter::GetClipDuration` (`AoaCharacter.cpp:670-675`) retorna `PlayLength / max(0,01, RateScale)`. Esse valor alimenta `TempAnimEndTime` em `PlayAnimState` (`:1363-1365`), `UseSkill` (`:3461-3474`), hit/death e o retorno automático a Idle/Move (`:642-653`). Com o rate errado do pack bruto, skills/habilidades que usam `Act062..185` calculam duração 1,5×–4× menor e retornam ao Idle antes do fim visual original; o mesmo vale para `AoaSelectCharHeroActor::ClipDuration` nos showcases/Depart (transições para Idle 1,5×–4× mais cedo).
- **Ataque básico com arma**: usa aliases `Act02/07/08/09/14/16/17` com rate correto; duração e retorno ao Idle estão coerentes com o Xulek baseline. O ataque com arma em segurança/desarmado pode usar os raw acts acima (walk/run/fly) e ficar dessincronizado do movimento visual.
- **Monstros/NPCs**: `AoaEnemyActor::GetClipDuration` usa o mesmo rate correto dos assets (0,08–0,22), sem desvio; PIE confirmou `slope = rate`.
- **Velocidade de ataque/magia por stat (Xulek `ApplyAttackSpeedToActions`)**: não há aplicação dinâmica no Unreal (nenhum `SetPlayRate` variável), portanto o ritmo das animações de ataque/skill não acompanha `AttackSpeed`/`MagicSpeed` do personagem. Limitação funcional (não é causa da aceleração).
- **Hit/Shock/Die**: aliases `Act04` (Shock 0,40) e `Act05` (Die1 0,45) corretos; `Act154`/`Act153`/etc. raw errados quando usados por skills.

## 6. Scripts de importação/conversão (rastro)

- `Tools/ReuseAudit/build_player_assets.py:41-60`: define os 18 aliases com o índice bruto correto (`Idle` = ação 4 `PlayerStopSword`, `Walk` = 17, `Attack` = 39, `Skill` = 60, `Hit` = 141, `Death` = 231, `Run` = 26, etc.); exporta FBX a 30 fps (1 chave/frame).
- `Tools/ReuseAudit/import_player_anim_pack.py:39`: **ponto de defeito** — para os 266 clipes restantes (`PlayerHero_Act000..Act283`), importa o FBX e grava `rate_scale = 25.0 / 30.0` fixo, sem consultar `PlaySpeed` da ação.
- `Tools/ReuseAudit/build_player_anim_pack.py`: exporta as 266 ações não usadas nos aliases (por isso `Act060`/`Act061` etc. não existem no pack bruto).
- `Tools/ReuseAudit/set_anim_rates.py` e `set_anim_rates_u093.py`: aplicam a tabela `25 × PlaySpeed / 30` **somente aos 18 aliases**, monstros, NPCs, Wing02 e FlameStrike; não tocam no pack bruto `Act000..Act283`. (U09.3 reaplicou os rates nos reimportados; `RELATORIO_U093.md`.)
- `Tools/ReuseAudit/reimport_u093_anims.py`, `rebuild_model_anims.py`, `bmd_to_blender_v2.py`, `fix_anim_skeletons.py`, `xulek_common.py`: pipeline de conversão/reimportação (preserva hold/fechamento de loop e `LockPositions`); não alteram o rate do pack bruto.
- `Source/AgeOfAether/Private/Tests/ConsolidacaoTests.cpp:317-357`: valida os rates dos aliases e as durações (Idle 1,077 s, Attack 1,12 s, Death 2,667 s) — correto.
- `Source/AgeOfAether/Private/Tests/U13Tests.cpp:99-111`: **teste falso-positivo** — exige `RateScale ≈ 25/30` nos itens `Act000..Act283` amostrados (0, 1, 15, 38, 46, 62, 63, 64, 66, 71, 142, 160, 184, 186, 283), oficializando o erro.
- `Source/AgeOfAether/Private/Tests/ModularBodyTests.cpp:268`: valida `RateScale == 1,0` dos idles modulares (correto).

## 7. Limitações desta auditoria

- **Não foram medidos em PIE** todos os 9.000 assets; a medição cobriu 26 clipes representativos de todas as categorias. Os 8.577 clipes de `Mapas/Aether*` (24/30 fps, rate 1,0), 37 de Icarus II, 7 de `Visual03/Malhas` (12 fps) e 18 de `CorposModulares_V1` foram apenas inventariados (status `AUTORADO_NAO_MEDIDO_EM_PIE`).
- **Não foi alterado nenhum asset/código** nesta missão (investigação read-only). A correção deve ser feita em missão própria após aprovação.
- O `RateScale` de referência do pack bruto foi reconstruído a partir do Xulek ativo (`PlayerObject.cs`), com `attackSpeed = magicSpeed = 0`; os valores dinâmicos por stat do Xulek variam com o personagem e não foram modelados.
- O PIE de medição usou dilatação global temporária de 0,1 para reduzir aliasing; o slope foi calculado em segundos de jogo e restaurado ao final (dilatação 1,0, PIE encerrado).
- Os caminhos de `Mapas/Aether*` e `Visual03` não tiveram validação visual de movimento nesta auditoria.

## 8. Recomendações (não implementadas)

1. **Corrigir `RateScale` dos 222 clipes brutos divergentes** (`PlayerHero_Act000..Act283`) para `25 × PlaySpeed / 30` conforme a tabela Xulek baseline (valores por ação em `auditoria_animacoes_sequencias.csv`, coluna `rate_scale_referencia`), via script idempotente de reaplicação — sem tocar nos 18 aliases corretos nem nos 44 clipes default 1,0.
2. **Corrigir o mapeamento de idle** em `GetLocomotionClipFor`: masculino `PlayerStopMale` (1) e feminino `PlayerStopFemale` (2), com rate 0,2333; revisar também a escolha de `Act000` “Set” em qualquer fallback de Dragon/parcial.
3. **Atualizar `U13Tests.cpp`** para validar o rate por ação da tabela Xulek (em vez de `25/30` fixo) e incluir testes dos índices usados em gameplay (`1, 11, 15, 16, 25, 27, 34, 46..51, 62..64, 146..154, 160, 168, 172, 183..185`).
4. **Recompilar/reempacotar e revalidar em PIE** após a correção: slopes esperados iguais a `rate_scale_referencia`; durações dos one-shots (GetClipDuration) voltam à referência; repetir a matriz de automação (SelectChar, Equipment, Inventory, ModularBody, U11/U13, Consolidação).
5. **Avaliar a implementação de velocidade dinâmica** (`ApplyAttackSpeedToActions` do Xulek) se o gameplay for depender de `AttackSpeed`/`MagicSpeed` para animação; hoje os rates são baseline fixos.
6. **Registrar em teste automatizado** que `PlayAnimation` + `SetPlayRate(1.0)` não deve ser trocado por `SetPlayRate(RateScale)` (regressão U09.2) e que `GlobalAnimRateScale`/`TimeDilation` de gameplay permanecem 1,0.

## 9. Arquivos e referências

- Código Unreal: `Source/AgeOfAether/Private/Character/AoaCharacter.cpp` (`PlayClip` 1322-1334; `GetClipDuration` 670-675; `UpdateModularBodyPose` 2224-2250; `SyncDragonAnimation` 2290-2320; `GetLocomotionClipFor` 2998-3014; `PickSkillAnim` 3016-3054), `Private/SelectChar/AoaSelectCharHeroActor.cpp` (57-62, 624-844), `Private/SelectChar/AoaSelectCharRules.cpp` (399-444), `Private/Combat/AoaEnemyActor.cpp` (286-303), `Private/Animation/AoaDragonBlendAnimInstance.cpp` (50-78) e `.h` (42), `Private/Tests/U13Tests.cpp` (99-111), `Private/Tests/ConsolidacaoTests.cpp` (317-357), `Private/Tests/ModularBodyTests.cpp` (268).
- Scripts: `Tools/Animacao/*` (cópias autorizadas de `Tools/ReuseAudit/*` e verificadores), com destaque para `import_player_anim_pack.py`, `build_player_assets.py`, `set_anim_rates*.py`, `auditar_anim_sequences.py`, `medir_playrate_pie.py`.
- Referência Xulek: `Xulek/Client.Main/Objects/Player/PlayerObject.cs`, `Xulek/Client.Main/Objects/ModelObject.Animation.cs`, `Xulek/Client.Data/BMD/BMDTextureAction.cs`, `Xulek/Client.Main/Content/MonsterActionSpeedDatabase.cs`, `Xulek/Client.Main/Controllers/AnimationController.cs`.
- Motor: `Engine/Source/Runtime/Engine/Private/Animation/AnimSequenceBase.cpp:516-532`, `AnimSingleNodeInstanceProxy.cpp:614`, `Private/Components/SkeletalMeshComponent.cpp:444,1765-1784,4282-4414`.
- Relatórios correlatos: [`Docs/RELATORIOS/RELATORIO_U093.md`](RELATORIOS/RELATORIO_U093.md), [`Docs/RELATORIOS/RELATORIO_PH_02.md`](RELATORIOS/RELATORIO_PH_02.md), [`Docs/RELATORIOS/RELATORIO_X201_FRONTEIRAS.md`](RELATORIOS/RELATORIO_X201_FRONTEIRAS.md).
