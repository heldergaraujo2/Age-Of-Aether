# TESTES PH_02 - matriz executada

## 1. Automacao (editor UE 5.9, RHI normal)

Relatorio final (apos fallback/teste novo): `automation_ph02_final2\index.json`.

| Suite | Total | Sucesso | Sucesso c/ aviso | Falha |
| --- | ---: | ---: | ---: | ---: |
| AgeOfAether.SelectChar | 3 | 3 | 0 | 0 |
| AgeOfAether.Equipment | 10 | 8 | 2 | 0 |
| AgeOfAether.Inventory | 21 | 21 | 0 | 0 |
| AgeOfAether.ModularBody | 7 | 3 | 4 | 0 |
| **Total** | **41** | **35** | **6** | **0** |

- `LastValidSetAndMissingPromotion`: recurso final `BK_03` simulado ausente apos confirmar tier 2 mantem `BK_02`/`AN_PH_BK_02_Idle` ativo com 5 pecas e 5 poseables (sem legado/intermediario); promocao ausente `-1` e tier negativo rejeitados mantendo o estado confirmado; `SUMMONER_02` ausente na troca de familia mantem `SUMMONER_01` (ultimo valido da mesma familia); ao liberar o recurso aplica `SUMMONER_02`/`BK_03`; apos 16 trocas de classe continuam exatamente 5 poseables (sem acumulo).

Testes `ModularBody` (novos):
- `Catalog18`: 18 entradas, 7 familias, 90 pecas, 18 Idles, IDs exclusivos, sem `MG_02/DL_02/RF_02`, paths `SK_PH_<ID>_<Region>`, `AN_PH_<ID>_Idle`, `M_PH_<Familia>`, `T_<Familia>_D`, skeleton nativo; 11 transicoes; classe/tier invalidos rejeitados; normalizacao (contagem 2 invalida em MG/DL/RF; 3 = codigo final).
- `RosterAndRevision`: `ComputeVisualRevision` muda por evolucao com mesmos itens; resolucao nos 18 estados; vaga/estagios distintos da mesma classe.
- `AssetsAndExclusions`: carrega no jogo 90 malhas com 51 ossos/raiz `AOA_Armature`/skeleton nativo, 18 Idles 10 s/rate 1 no skeleton nativo, 7 materiais/texturas (SRGB); caminhos proibidos ausentes.
- `DelayedFinalResource`: lote final MG_03 retido (recurso atrasado) mantem MG_03 sem cair para MG_02; referencias antigas MG_02 enviadas ao cache sao ignoradas e nao carregam; liberacao carrega MG_03; classificacao de elmo aberto.
- `WorldIntegrationAndToggle`: classe invalida nao coercao; BK 01/02/03; MG/DL/RF 01->03; contagem 2 invalida mantida/ignorada; 18 aparencias montadas no ator com 5 pecas visiveis e Idle correto; MG/DL/RF e BK com luvas equipadas na promocao e desequipar restaura `SK_PH_<ID>_Gloves`; Dragon parcial/completo; armado/escudo usa Idle nativo com ossos `CharacterMesh:knife_gdf`/`hand_bofdgne01`; asas em `CharacterMesh:Bone05`; elmo aberto (`openHelm=1`); Idle modular so em repouso (move/attack/death usam pose nativa; respawn restaura); toggle legado reversivel.
- `EquipmentMatrix576`: 18 aparencias x 32 mascaras base/Set 102 = 576 estados logicos; somente regioes equipadas ocultam a base modular.

## 2. PIE no editor (lobby)

- Contas de fixture `ph02a`, `ph02b`, `ph02c`, `ph02d` (5 personagens cada): 18 aparencias + `MG_01` com luvas Set 102 + `BK_01` com Set 102 completo (5 pecas) + espada.
- Resultado: todas as 18 aparencias resolveram `set`, `AN_PH_<ID>_Idle`, `pose=modularIdle` desarmada e 5 pecas `SK_PH_<ID>_*` (`ph02_lobby_ph02a..d.json`, coluna `seats`). Capturas de frente, perfil e costas (rotacao 360), formacao, saudacao e retorno em `imagens\PHC_ph02*`.
- Casos especiais: `MGGloves` -> `Gloves=SK_PH_MG_01_Gloves-` e equipe `[0,0,1,0,0]` (luvas Set 102 visiveis); `BKSet` -> 5 regioes modulares ocultas (`-`), 5 pecas Set 102 visiveis, arma em `AoaPreviewBody_0:knife_gdf`.
- `acc3` (MG_01, MG_03 + espada, DL_03): conferido antes dos ajustes finais (`ph02_lobby_acc3.json`, `imagens\PHC_acc3_*`), com Idle modular no desarmado e Idle nativo no armado.

## 3. PIE no editor (mundo)

| Cenario | Conta/slot | Resultado | Evidencia |
| --- | --- | --- | --- |
| MG_01 + luvas -> promocao quest 1 -> MG_03 + Idle AN_PH_MG_03_Idle | ph02d / 3 (`MGGloves`, nivel 400, Quest[0]=Completed, tier 0) | PASSOU | `ph02_world_PH02_MGREF.json`, `imagens\PHW_PH02_MGREF_*` |
| Luvas mantidas na promocao; desequipar mostra SK_PH_MG_03_Gloves | idem | PASSOU (`Gloves-` antes, `Gloves+` depois; EquipGlove visivel) | idem |
| Evento repetido tier=1 e retorno ao lobby/reconexao | idem | PASSOU (lobby `set=MG_03 idle=AN_PH_MG_03_Idle`) | idem |
| Move/Attack/Death/Idle no mundo | idem | PASSOU (`idlePlaying` 1/0/0/1; pose modularIdle apenas em Idle) | `ph02_world_PH02_MGREF.json` |
| BK_02 armado/escudo: Idle nativo armado; ataque | equip / 0 (`ArmaEsc`) | PASSOU (safe: `weapon/shield=CharacterMesh:Bone05`; fora: `knife_gdf`/`hand_bofdgne01`) | `ph02_world_PH02_ARMAESC.json`, `PHW_PH02_ARMAESC_*` |
| Asas normais Wing02 em Bone05 + Idle modular em area segura + hover fora | acc5 / 1 (`Asas`) | PASSOU (`wings=CharacterMesh:Bone05`; hover `PlayerHero_Act011`) | `ph02_world_PH02_ASAS.json`, `PHW_PH02_ASAS_*` |
| Dragon completo (5 pecas + asas proprias) | equip / 4 (`Dragao`) | PASSOU (5 regioes modulares ocultas; Dragon ativo; `idlePlaying=0`) | `ph02_world_PH02_DRAGAO.json`, `PHW_PH02_DRAGAO_*` |
| Dragon parcial (Helm/Boots) sem Idle modular concorrente | extras / 1 (`Parcial`) | PASSOU (regioes descobertas visiveis; `clip=PlayerHero_Act000`; `pose=dragonNativeIdle`; `idlePlaying=0`) | `ph02_world_PH02_DRAGAO_PARCIAL.json`, `PHW_PH02_DRAGAO_PARCIAL_*` |

- No primeiro PIE do mundo os modulos apareceram cinza por falta da flag `UsedWithSkeletalMesh` nos 7 materiais `M_PH_*` (aviso no log). Flag ativada/recompilada/salva nos 7 materiais; screenshots e PIE seguintes confirmaram cores/texturas corretas (`PHW_PH02_ARMAESC_*`, `PHW_PH02_MGREF_*`).

## 4. Materiais e texturas

- 7 materiais `M_PH_<Familia>`: BaseColor ligado a `T_<Familia>_D`; Metallic=0,0; Roughness=0,86; Specular=0,12; `UsedWithSkeletalMesh=true`.
- 7 texturas `T_<Familia>_D`: 2048x1024, sRGB=true (verificado no editor via Python).

## 4.1 Desempenho antes/depois (PIE, mesmas condicoes)

Evidencias: `perf\perf_legacy.json`, `perf\perf_modular.json`, `perf\perf_legacy_world_warm.json`, `perf\perf_modular_world_warm.json`.
- Lobby 5 previas: legado 3,0 FPS / 333,4 ms / CPU 16,1% / WS 17.825,9 MB / 5 SkeletalMesh por heroi; modular 3,0 FPS / 333,3 ms / CPU 14,7% / WS 17.214,0 MB / 5 SkeletalMesh + 5 PoseableMesh por heroi.
- Mundo (pass1/pass2): legado 7,5 FPS (134,1 ms, CPU 243,8%, WS 18.013,3 MB) / 7,4 FPS (135,6 ms); modular 7,6 FPS (132,1 ms, CPU 247,3%, WS 17.877,4 MB) / 7,4 FPS (135,9 ms). Componentes do ator: legado 30, modular 35 (11 SkeletalMesh + 5 PoseableMesh + 1 StaticMesh).
- Apos 30 swaps de equipamento/promocao: legado 30/30 componentes; modular 35/35 (poseables 5/5); 0 linhas de carregamento de assets e 0 erros durante a amostra em ambos.

## 4.2 Standalone

- `UnrealEditor.exe <uproject> -game`: lobby `ph02a` 67/67 assets, 5 personagens modulares, screenshot `imagens\PH02_STANDALONE_lobby_ph02a.png`, log `logs\PH02_standalone_lobby.log`; mundo `equip` slot 0 -> `BK_02` + `AN_PH_BK_02_Idle` + `PlayerHero_Skeleton`, log `logs\PH02_standalone_world.log`.

## 4.3 Auditoria visual (`imagens_auditoria\`, `audit_BK02.json`, `audit_skill.json`, `audit_Asas.json`)

- Idle 2 ciclos (t=0/5/10/15/20 s): `SHEET_idle_2cycles.png`.
- Corrida/combate/habilidade/voo: `SHEET_run_combat_skill.png` (skill Golpe Ardosiano valido, dano 20, VFX + `PlayerHero_Act063`; voo com asas `PlayerHero_Act034`).
- Clipes exatos: `PHV_BK02_Act02/07/09/14/049/254_frente/costas.png` em `SHEET_raw_Act02_07_09.png` e `SHEET_raw_Act14_049_254.png`.

## 5. Pacote UECP132 (final)

- `RunUAT BuildCookRun` (Win64 Development, cook+stage+pak) -> **BUILD SUCCESSFUL**, exit 0 (`logs\package_uecp132.log`); `Success - 0 error(s), 0 warning(s)` no cook/UnrealPak.
- Conteudo: `Saved\Builds\UECP132\Windows` com **266 arquivos / 1.474.218.706 bytes**; `AgeOfAether-Windows.pak/.ucas/.utoc` presentes; materiais `M_PH_*` das 7 familias compilados no cook (SM5, com usage SkeletalMesh).
- **Copia em `%TEMP%` (PH02_PKG132) - lobby:** `-AoaAutoLogin=ph02d:ph02d -AoaSelectAutoShot=... -AoaSelectAutoShotSeat=3`: `cache de aparencia 67/67 ausentes=0`; log `corpo modular lobby` para os 5 personagens (`SUMMONER_03`, `RF_01`, `RF_03`, `MG_01`, `BK_01`, todos `skeleton=PlayerHero_Skeleton`, `pecas=5`); screenshot `imagens\PH02_PKG132_lobby_ph02d.png`; log `logs\PH02_pkg132_lobby_ph02d.log`.
- **Copia em `%TEMP%` - entrada no mundo:** `-AoaAutoLogin=equip:equip -AoaSelectAuto -AoaSelectSeat=0 -AoaSelectAutoConfirm=1`: `autorizacao consumida; viajando para o mundo slot=0 nome=ArmaEsc`; `corpo BK_02 (class=1 tier=1) aplicado idle=AN_PH_BK_02_Idle pecas=5 skeleton=PlayerHero_Skeleton`; `entrada aplicada nome=ArmaEsc ... set=BK_02 active=1 idle=AN_PH_BK_02_Idle` (`logs\PH02_pkg132_world_equip.log`). Copia temporaria removida apos o teste; referencia visual do mundo em `imagens\PHW_PH02_*`.
- Storage-Guard UE pre/pós: OK exit 0 (`logs\guard_ue_pre_package_final.json`, `logs\guard_ue_post_package_final.json`).
- Saves: restaurados 8/8 JSON de `backup_pre\saves` com SHA-256 identico (`logs\restore_saves_final.txt`); extras de teste removidos.
- ZIP original conferido apos todos os testes: 57.026.764 bytes, SHA-256 `d079f5727dcfbeb4ebf5cbb7a95d8af93ba0c3ec26323654690ed2b576141715` (`logs\zip_sha256_final.txt`).
