# RELATORIO PH_02 - Implementacao das novas malhas PlayerHero (ModularPH_02)

## 0. Resultado

- **Projeto:** `C:\Users\Usuario\Desktop\Source Age Of Aether\Unreal\AgeOfAether\AgeOfAether.uproject` (UE 5.9, alvo `AgeOfAetherEditor`).
- **Pacote obrigatorio:** `C:\Users\Usuario\Downloads\Aether-Corpos-PlayerHero-UE5.zip` (57.026.764 bytes, SHA-256 `d079f5727dcfbeb4ebf5cbb7a95d8af93ba0c3ec26323654690ed2b576141715`, inalterado).
- **Destino ativo:** `/Game/AgeOfAether/Characters/ModularPH_02` com **122 assets** (90 Skeletal Meshes, 18 Anim Sequences de Idle, 7 materiais `M_PH_<Familia>`, 7 texturas `T_<Familia>_D`), 52.010.485 bytes; snapshot em `logs\snapshot_post_final.json`.
- **Skeleton nativo preservado:** `/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Skeleton` (51 ossos, raiz `AOA_Armature`, refpose inalterada; 296 `.uasset` de `Characters\PlayerHero` com hashes identicos ao pre-import em `logs\playerhero_post_final.sha256`).
- **Evidencias:** `Evidencias\PH_02\20261231-133937\` (`logs`, `imagens`, `automation_*`, `ph02_lobby_*.json`, `ph02_world_*.json`).
- **Rollback:** `RETORNO_PH_02.md` (mesma pasta).

## 1. Importacao e assets

- Prova BK+ELF e conclusao DW/MG/DL/SUMMONER/RF pelo importador FBX classico do pacote em duas fases, sobre `PlayerHero_Skeleton`, sem criar skeleton por classe e sem alterar a ref pose do skeleton original.
- 18 aparências unicas, 90 pecas e 18 Idles de 10,0 s, taxa 1,0, todos vinculados a `PlayerHero_Skeleton`.
- Estrutura de destino: `ModularPH_02/<Familia>/M_PH_<Familia>`, `T_<Familia>_D` e `ModularPH_02/<Familia>/<ID>/SK_PH_<ID>_<Region>` + `AN_PH_<ID>_Idle`.
- Materiais verificados no editor (7 familias): BaseColor = `T_<Familia>_D` (2048x1024, sRGB), Metallic 0,0, Roughness 0,86, Specular 0,12.
- **Correcao aplicada na integracao:** os 7 materiais importados sem `UsedWithSkeletalMesh` causavam fallback cinza no mundo (aviso `Material with missing usage flag`). A flag foi ativada, os materiais recompilados e salvos; os screenshots finais do mundo mostram textura/cores corretas.
- `CorposModulares_V1` antigo preservado intacto (136 arquivos) para reversao.

## 2. Fonte da evolucao e resolvedor unico

- **Origem do dado:** DataServer `FDataCharacter::Quest[7]` (`class_tier`, persistido em `dataserver_characters.json` / `quest_hex`), projetado por `UAoaGameServerSubsystem::GetProjectedClassTier` no tail `F3 00` (lista de personagens) e no byte 34 de `F3 03` (entrada no mundo), carregado por `FAoaSelectCharRosterEntry::ClassTier` / `FAoaSelectCharPreviewData::ClassTier` e aplicado por `AoaSelectCharRules::ApplyEnterInfoToPlayer` -> `AAoaCharacter::ApplyConfirmedClassIdentity`.
- **Escrita da evolucao:** `UAoaOriginalQuestSubsystem::TurnInQuest` (`bChange1` -> 1, `bChange2` -> 2), `NotifyGameServerTier` espelha em GameServer/DataServer e agora reaplica no personagem vivo via `SetConfirmedClassTier` (somente apresentacao; valor bruto do servidor nao e alterado).
- **Resolvedor unico:** `AoaModularBody` (`Public/Character/AoaModularBody.h`, `Private/Character/AoaModularBody.cpp`) compartilhado por lobby, mundo, cache e testes.
  - `NormalizePromotions`: familias de 3 formas (DW/BK/ELF/SUMMONER) aceitam 0,1,2 -> 0,1,2 promocoes (3 = codigo final -> 2); familias de evolucao unica (MG/DL/RF) aceitam 0 -> inicial, 1 ou 3 (codigo final) -> uma promocao; **contagem 2 e invalida** (rejeitada com motivo, mantendo o ultimo estado confirmado).
  - `Resolve`/`AllEntries`: tabela explicita de 18 entradas; `MG_02`, `DL_02`, `RF_02` sao proibidos em `Resolve`, `FindBySetId`, `PieceAssetPath`, `IdleAssetPath`, `IsIdleAllowedFor` e no cache (`EnsureAdditionalPaths`).
  - Classe invalida ou tier fora de faixa e rejeitado sem coercao para DW e sem trocar de familia.

### 18 aparências verificadas (lobby, mundo e testes)

| Familia/Codigo | 0 promocoes | 1 promocao | 2 promocoes |
| --- | --- | --- | --- |
| DW | DW_01 | DW_02 | DW_03 |
| DK -> BK | BK_01 | BK_02 | BK_03 |
| FE -> ELF | ELF_01 | ELF_02 | ELF_03 |
| MG | MG_01 | MG_03 (direto) | - |
| DL | DL_01 | DL_03 (direto) | - |
| SU -> SUMMONER | SUMMONER_01 | SUMMONER_02 | SUMMONER_03 |
| RF | RF_01 | RF_03 (direto) | - |

- **11 transicoes validas:** 8 passos (DW/BK/ELF/SUMMONER 01->02->03) + 3 saltos diretos (MG/DL/RF 01->03). Eventos repetidos sao idempotentes (nao incrementam nem trocam aparencia).
- **3 exclusoes:** `MG_02`, `DL_02`, `RF_02` ausentes da resolucao, do pre-carregamento, do cache ativo, dos Idles, das transicoes e da recuperacao de falhas; testes automatizados e cache rejeitam caminhos antigos.
- **Dados incompletos:** classe invalida, tier negativo/>3, contagem 2 em MG/DL/RF e identidade sem aparencia valida sao rejeitados; `BuildRoster` isola a vaga com falha sem bloquear as demais e sem corpo de outra familia; recurso final atrasado nao exibe intermediario proibido (teste `DelayedFinalResource`).

## 3. Integracao no mundo (`AAoaCharacter`)

- As 5 regioes usam `UPoseableMeshComponent` (`AoaModularHelm/Armor/Gloves/Pants/Boots`) compartilhando `PlayerHero_Skeleton`; o lider unico e o `CharacterMesh` oculto (tick sempre ativo), e as 5 pecas copiam a pose via `CopyPoseFromSkeletalComponent` (sem `ModularPoseDriver` e sem retarget de 76 ossos).
- Base atual sem item; item compativel (Set 102) ou Dragon cobre apenas sua regiao; desequipar restaura `SK_PH_<ID_atual>_<Region>`; evolucao com set equipado destroi/reconstroi o conjunto novo e preserva o equipamento visivel.
- Idle novo (`AN_PH_<ID>_Idle`) toca no `CharacterMesh` somente em repouso terrestre desarmado (sem Dragon). Caminhada, corrida, ataque, habilidades, hit, voo e morte usam os clipes nativos no mesmo lider; armado/escudo usa o Idle armado nativo; Dragon parcial/completo usa `AN_Vigilia` no mestre Dragon e o lider permanece em clipe nativo (sem Idle modular concorrente). Troca de item isolada nao reinicia o Idle (comparacao por nome do clipe).
- Anexos: armas/escudo nos ossos nativos `knife_gdf`/`hand_bofdgne01` fora de area segura e `Bone05` em area segura (contexto original, sem duplicar a transformacao de cidade); asas normais em `Bone05`; Dragon/asas Dragon mantem seus fluxos e rigs proprios.
- Elmo aberto: `IsOpenHelmItemName` + supressao dos ossos nativos de cabelo `Bip01-Ponytail1`/`Bip01-Ponytail11`, mantendo cabeca/rosto do Helm modular (hook `DevSetOpenHelmPreview` testado; nao existe item de elmo aberto no catalogo local - pendencia registrada).
- Evolucao ao vivo: promocao concluida no mundo (fluxo real de quest) atualiza imediatamente as 5 pecas e o Idle do personagem vivo; retorno ao lobby/reconexao preserva o estado confirmado.

## 4. Integracao no lobby (`AAoaSelectCharHeroActor`)

- `ApplySeatVisual`/`ApplyModularBody` usam o mesmo catalogo e carregam as 5 pecas + Idle do ID resolvido; o lider de pose e o `BodyMesh` oculto, e as 5 pecas copiam sua pose (sem driver separado).
- `PlayBodyClip`: Idle desarmado toca `AN_PH_<ID>_Idle` no `BodyMesh`; Showcase/Salute/Depart/Return, armado/escudo e Dragon continuam com os clipes nativos no `BodyMesh` (Idle nunca sobrescreve a entrada no portal/gestos).
- Equipamento por regiao (Set 102 e Dragon) cobre somente a regiao equipada no lobby; `BKSet` (conjunto completo + espada) e `MGGloves` (luvas) validados em PIE; armas em `knife_gdf`/`hand_bofdgne01` e asas em `Bone05` no lider.
- `AstrariumStage::SetRoster` reaplica vagas que falharam isoladamente quando os recursos atrasados terminam (mantendo as demais disponiveis); `AoaSelectCharAssetCache` rejeita caminhos proibidos; `BuildRoster` revisa a montagem quando o lote assincrono termina.
- `DefaultGame.ini`: adicionado `+DirectoriesToAlwaysCook=(Path="/Game/AgeOfAether/Characters/ModularPH_02")` mantendo a linha antiga de `CorposModulares_V1`.

## 5. Build, testes automatizados e PIE

- **Editor:** `AgeOfAetherEditor Win64 Development` compilado com sucesso apos a integracao e apos os ajustes finais (`logs\build_final_ph02.log`).
- **Automacao (RHI normal, sem `-nullrhi`)** em `automation_ph02_final2\index.json`:
  - `AgeOfAether.SelectChar` 3/3, `AgeOfAether.Equipment` 10/10, `AgeOfAether.Inventory` 21/21, `AgeOfAether.ModularBody` 7/7.
  - **Total 41 testes, 0 falhas** (35 Success + 6 SuccessWithWarnings; avisos sao logs esperados de cache proibido/rig legado Visual03 e do teste de fallback).
  - `ModularBody`: `Catalog18`, `RosterAndRevision`, `AssetsAndExclusions`, `DelayedFinalResource`, `WorldIntegrationAndToggle`, `EquipmentMatrix576` (18 x 32 = 576 estados logicos; somente regioes equipadas ocultam a base; retirar restaura o ID atual; MG/DL/RF e BK com luvas/set; Dragon parcial/completo; armas/escudo/asas nos ossos nativos; troca legada reversivel) e `LastValidSetAndMissingPromotion` (fallback de ultimo conjunto valido/promocao ausente, ver 5.1).
- **PIE lobby (18 aparências):** contas de fixture `ph02a..d` (5 personagens cada, 18 aparencias + MG_01 com luvas + BK_01 com Set 102 completo/espada), frente/costas/perfis por rotação 360, formacao, saudacao/retorno e resumos de todas as vagas (`ph02_lobby_ph02*.json`, `imagens\PHC_*`). Todos resolveram o ID/Idle esperados com 5 pecas `SK_PH_<ID>_*`.
- **PIE mundo:**
  - **Caso de referencia MG:** `MGGloves` (classe 3, tier 0, luvas Set 102) inicia `MG_01` + `AN_PH_MG_01_Idle` com luvas cobrindo a regiao; `quest loadserver` carrega DataServer `Quest[0]=3, Quest[7]=0`; fluxo real `prepare/accept/turnin` da quest 1 (Mudanca de Classe 1) confirma `classTier=1`; o ator vivo passa a `MG_03` com Idle `AN_PH_MG_03_Idle`, mantendo as luvas equipadas visiveis (Gloves-); ao desequipar aparece `SK_PH_MG_03_Gloves+`; eventos repetidos de tier 1 sao idempotentes; retorno ao lobby mostra `MG_03` persistido (`ph02_world_PH02_MGREF.json`, `imagens\PHW_PH02_MGREF_*`).
  - **Armas/escudo:** `ArmaEsc` (BK_02) em repouso armado usa Idle nativo (`armedNativeIdle`), arma/escudo em `Bone05` na area segura e em `knife_gdf`/`hand_bofdgne01` fora da area segura; ataque mantem pecas e anexos (`ph02_world_PH02_ARMAESC.json`).
  - **Asas:** `Asas` (BK_01 + Wing02) prende asas em `CharacterMesh:Bone05`; no lobby/area segura usa Idle modular; fora da area segura entra em flutuacao com clipe nativo `PlayerHero_Act011` (`ph02_world_PH02_ASAS.json`).
  - **Dragon completo/parcial:** `Dragao` cobre as 5 regioes modulares e mantem fluxo Dragon/asas proprios; `Parcial` cobre somente Helm/Boots, mantem as demais regioes modulares visiveis, sem Idle modular concorrente (`clip=PlayerHero_Act000`, `pose=dragonNativeIdle`, `idlePlaying=0`; `ph02_world_PH02_DRAGAO*.json`).
  - Transicoes `move/attack/death/idle` verificadas no mundo: Idle modular apenas no repouso; acoes usam pose nativa copiada para as 5 pecas; retorno restaura o Idle modular.

### 5.1 Fallback de ultimo conjunto valido (recurso ausente / promocao ausente)

- **Mundo (`AAoaCharacter::RefreshModularBodyVisuals`):** quando o ID final confirmado (ex.: `BK_03`/`MG_03`/`SUMMONER_02`) ainda nao tem recursos disponiveis, o ator **mantem o ultimo conjunto modular valido da mesma familia** (`ModularSetId` ativo, Idle e 5 pecas), sem exibir intermediario proibido nem o corpo legado sob os modulos; ao carregar o recurso, a proxima atualizacao troca para o conjunto final. Troca de familia nao herda o conjunto anterior (se nao houver conjunto valido da nova familia, aplica o fallback legado isolado). Ao destruir o corpo modular o indice de classe ativa e limpo.
- **Lobby:** `BuildRoster` mantem a montagem visivel das vagas existentes quando um lote de recursos novos esta em atraso (mesmos CharacterIds), atualizando quando o lote conclui; na primeira montagem o comportamento isolado por vaga permanece (recurso atrasado de um nao bloqueia os demais).
- **Promocao ausente/invalida:** `Resolve(class, -1)` rejeitado; `SetConfirmedClassTier`/`ApplyConfirmedClassIdentity` rejeitam valor ausente/negativo/fora da faixa e contagem 2 invalida em MG/DL/RF, mantendo tier/identidade confirmados e o ultimo conjunto valido.
- **Teste automatizado novo:** `AgeOfAether.ModularBody.LastValidSetAndMissingPromotion` — simula `BK_03` ausente apos confirmar tier 2 (mantem `BK_02`/`AN_PH_BK_02_Idle`, `active=1`, 5 pecas, 5 poseables), repete eventos, testa promocao `-1`, troca de familia com `SUMMONER_02` ausente (mantem `SUMMONER_01`), limpa a simulacao e confirma `SUMMONER_02`/`BK_03`, e apos 16 trocas verifica que continuam exatamente 5 poseables (sem acumulo).
- Hook de teste/dev `AoaModularBody::SetSimulatedMissingSetForTest` (vazio em gameplay normal).

### 5.2 Desempenho antes/depois (mesmas condicoes)

Medicao em PIE no editor, duas sessoes equivalentes: **depois** = editor normal (modular) e **antes** = editor com `-AoaLegacyBodyVisual`; conta `ph02a` (5 previas no lobby; 1 personagem `BK_02` no mundo apos carga estabilizada), 8 s de amostragem de `get_frame_count/get_platform_time_seconds`, CPU/WorkingSet do processo via Win32 (`perf\perf_modular.json`, `perf\perf_legacy.json`, `perf\perf_*_world_warm.json`).

| Cenario | Metrica | Antes (legado) | Depois (modular) |
| --- | --- | ---: | ---: |
| Lobby, 5 previas (formacao) | FPS medio / frame medio | 3,0 / 333,4 ms | 3,0 / 333,3 ms |
| Lobby, 5 previas | CPU (% de 1 nucleo) | 16,1% | 14,7% |
| Lobby, 5 previas | WorkingSet do processo | 17.825,9 MB | 17.214,0 MB |
| Lobby, 5 previas | Componentes de malha por heroi | 5 SkeletalMesh | 5 SkeletalMesh + 5 PoseableMesh |
| Mundo (pass1 / pass2) | FPS medio / frame medio | 7,5 / 134,1 ms ; 7,4 / 135,6 ms | 7,6 / 132,1 ms ; 7,4 / 135,9 ms |
| Mundo (pass1) | CPU (% de 1 nucleo) | 243,8% | 247,3% |
| Mundo (pass1) | WorkingSet do processo | 18.013,3 MB | 17.877,4 MB |
| Mundo | Componentes do ator | 30 (11 SkeletalMesh + 1 StaticMesh) | 35 (11 SkeletalMesh + 5 PoseableMesh + 1 StaticMesh) |
| Mundo | Poseables antes / depois / apos 30 swaps | 0 / 0 / 0 | 5 / 5 / 5 |
| Mundo | Total de componentes apos 30 swaps | 30 (antes 30) | 35 (antes 35) |
| Ambos | Linhas de carregamento de assets durante a amostra | 0 | 0 |
| Ambos | Erros durante a amostra | 0 | 0 |

- **Leitura:** na mesma cena o custo de animacao/pose ficou dentro do ruido (mundo ~7,4–7,6 FPS e ~0,33–0,34 s CPU/frame nos dois modos; lobby limitado em 3 FPS pela cena nos dois modos). O modo modular acrescenta exatamente 5 `PoseableMeshComponent` por personagem (5 no lobby, 5 no mundo), sem carregamento sincrono recorrente, sem erros e sem acumulo de componentes apos 30 atualizacoes de equipamento/promocao; memoria do processo ficou equivalente (variacao dentro do ruido de shaders/cena). Uma primeira amostra do mundo em processo recem-aberto ficou em 3 FPS por compilacao inicial de shaders; a segunda amostra apos aquecimento (pass1/pass2) e a simulacao simetrica mostraram os valores acima.
- **Observacao:** os testes de fallback tambem verificam 5 poseables apos falhas/trocas repetidas (sem duplicacao).

### 5.3 Validacao Standalone (`UnrealEditor.exe <uproject> -game`)

- **Lobby (`ph02a`):** login automatico, `cache de aparencia 67/67 ausentes=0`, 5 personagens modulares (`DW_01`, `DW_02`, `DW_03`, `BK_01`, `BK_02`, todos `PlayerHero_Skeleton`, `pecas=5`), screenshot `imagens\PH02_STANDALONE_lobby_ph02a.png`, log `logs\PH02_standalone_lobby.log`.
- **Entrada no mundo (`equip` slot 0 `ArmaEsc`):** `autorizacao consumida; viajando...`, `corpo BK_02 ... idle=AN_PH_BK_02_Idle pecas=5 skeleton=PlayerHero_Skeleton`, `entrada aplicada nome=ArmaEsc ... set=BK_02 active=1 idlePlaying=1 pose=modularIdle`; log `logs\PH02_standalone_world.log`.

### 5.4 Auditoria visual adicional (`imagens_auditoria\`, `audit_BK02.json`, `audit_skill.json`, `audit_Asas.json`)

- **Idle — 2 ciclos completos (20 s):** frames em t=0/5/10/15/20 s de `BK_02` desarmado, todos com `pose=modularIdle`, `idlePlaying=1`, `clip=AN_PH_BK_02_Idle`; folha `SHEET_idle_2cycles.png`.
- **Corrida / combate / habilidade / voo:** `corrida_1/2` (clipe nativo `PlayerHero_Act025`), `combate_1/2` (`PlayerHero_Act02`, ataque), `habilidade_1..3` (Golpe Ardosiano valido `aoa.golpe.ardosiano`: `spawned=2`, `PlayerHero_Act063` + VFX, dano 20), `PHV_Asas_02/03_voo` (asas normais `PlayerHero_Act034` em voo apos `up`, hover `Act011`), folha `SHEET_run_combat_skill.png`.
- **Clipes exigidos `Act02/07/09/14/049/254`:** revisados em frente e costas sobre `BK_02` modular (5 pecas copiando o lider `CharacterMesh`): punhos/maos em `Act02`/`Act07`, cabelo/nuca em `Act09`/`Act14`, ombros/torso em `Act049`/`Act254`; nenhum rasgo/deslocamento grosseiro observado nas poses amostradas (`PHV_BK02_<Act>_frente/costas.png`, folhas `SHEET_raw_Act02_07_09.png`, `SHEET_raw_Act14_049_254.png`).
- **Cobertura restante:** auditoria visual foi por amostragem de quadros (nao frame-a-frame em todos os 18 Idles); Arte final de elmo aberto e profiling GPU dedicado continuam pendentes como registrado abaixo.

## 6. Pacote empacotado, storage e restauracao

- **BuildCookRun UECP132 (final, inclui fallback/teste/ajustes pos-UECP131):** `BUILD SUCCESSFUL`, exit 0 (`logs\package_uecp132.log`); `Saved\Builds\UECP132\Windows` com 266 arquivos / 1.474.218.706 bytes; `UECP130` e `UECP131` preservados. Materiais `M_PH_*` compilados no cook.
- **Copia UECP132 em `%TEMP%`:** lobby `ph02d` carregou 5/5 personagens modulares com `ausentes=0` (screenshot `imagens\PH02_PKG132_lobby_ph02d.png`, `logs\PH02_pkg132_lobby_ph02d.log`); entrada no mundo com `equip` slot 0 (`ArmaEsc`) confirmou `BK_02` + `AN_PH_BK_02_Idle` + `PlayerHero_Skeleton` (`logs\PH02_pkg132_world_equip.log`). A copia temporaria foi removida ao final.
- **Storage-Guard UE:** pre-pacote OK exit 0 (`logs\guard_ue_pre_package_final.json`); pos OK exit 0 (`logs\guard_ue_post_package_final.json`).
- **Saves:** restaurados os 8 JSON originais de `backup_pre\saves` com SHA-256 identico (`logs\restore_saves_final.txt`); artefatos de teste (`char_4.json`/`quest_progress.json`/extras) removidos.
- **ZIP original:** 57.026.764 bytes e SHA-256 esperado conferdos apos os testes (`logs\zip_sha256_final.txt`).

## 7. Limitacoes e pendencias honestas

1. **Elmo aberto:** nao ha item de elmo aberto/diadema no catalogo local; a variante e suportada por hook (`IsOpenHelmItemName` + supressao de `Bip01-Ponytail1/11`) e mantem cabeca/rosto visiveis quando o item for classificado. Requer item arte final para teste visual real.
2. **Pose de empunhadura nos Idles:** os Idles do pacote sao desarmados; em repouso armado/escudo foi preservado o Idle armado nativo do jogo (sem criar clipes ou curvas substitutas).
3. **Dragon parcial:** a excecao aprovada `AN_Vigilia` permanece no mestre Dragon; as regioes modulares descobertas exibem o Idle nativo do jogo (`PlayerHero_Act000`), sem `AN_PH_*_Idle`, evitando Idles modulares concorrentes.
4. **Desempenho:** medido em PIE antes/depois (secao 5.2): FPS/frame/CPU/memoria equivalentes dentro do ruido, +5 `PoseableMeshComponent` por personagem, sem carregamento sincrono recorrente nem acumulo. Nao foi feito profiling dedicado de GPU por passe de render.
5. **Cobertura visual:** as 18 aparências foram conferidas no lobby (frente/costas/perfil); no mundo foram revisados 2 ciclos de Idle, corrida, combate, habilidade (Golpe Ardosiano) e voo (asas), alem dos clipes `Act02/07/09/14/049/254` em frente/costas (`imagens_auditoria\`). A revisao foi por amostragem de quadros, nao quadro-a-quadro nos 18 Idles no mundo; `Act09`/`Act14` foram vistos em `BK_02` (cabelo curto cacheado), sem close-up de cabelo longo em ELF/SUMMONER.
6. **Replicacao:** o projeto local nao replica jogadores remotos; nada foi alterado em rede/servidor/save/autenticacao.
7. **Modulo de questao/teste:** `AAoaGameMode::DevQuestCommand` e um hook de desenvolvimento/teste (sem efeito em gameplay normal); `NotifyGameServerTier` passou a reaplicar o tier confirmado no personagem vivo.

## 8. Arquivos alterados nesta integracao

- `Source/AgeOfAether/Public/Character/AoaModularBody.h` e `Private/Character/AoaModularBody.cpp` (catalogo/layout/regras novidades).
- `Private/Character/AoaCharacter.cpp` (pose nativa + Idle modular + anexos/cabelo + Dragon/armado + validacao de tier/identidade).
- `Private/SelectChar/AoaSelectCharHeroActor.cpp` (lider `BodyMesh`, Idle modular no lobby, anexos, cabelo).
- `Private/SelectChar/AoaSelectCharAssetCache.cpp` (rejeicao de intermediarios proibidos).
- `Private/SelectChar/AoaSelectCharPlayerController.cpp` (recursos atrasados nao bloqueiam as demais vagas).
- `Plugins/Astrarium/Source/Astrarium/Private/AstrariumStage.cpp` (reaplicar vaga isolada quando lote atrasado conclui).
- `Private/World/AoaOriginalQuestSubsystem.cpp` (reaplicar tier confirmado no personagem vivo).
- `Public/Foundation/AoaGameMode.h` e `Private/Foundation/AoaGameMode.cpp` (hook dev `DevQuestCommand`).
- `Private/Tests/ModularBodyTests.cpp` (novos testes PH_02).
- `Config/DefaultGame.ini` (cook de `ModularPH_02`).
- Assets: 122 arquivos em `Content/AgeOfAether/Characters/ModularPH_02/` (novos); 7 materiais `M_PH_*` receberam a flag skeletal mesh.
- Backups pre-missao em `backup_pre\code` e `backup_pre\saves`.
