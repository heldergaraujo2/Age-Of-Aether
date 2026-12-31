# RELATORIO X201-FRONTEIRAS - substituicao dos mapas de solo (Icarus II preservado)

## 0. Resultado

- **Pacote origem:** `C:\Users\Usuario\Downloads\X201-Fronteiras-Unreal (1).zip` (158.098.045 bytes, SHA-256 `a636c92e2b6861fe62d6f933eaa3cdb961b972dc8125c9fae397239c32d16a93`); extracao em `%TEMP%\opencode\X201_EXT` (216,6 MB, 1685 arquivos).
- **Mapas de solo substituidos:** no nivel principal `L_Aether_WorldOpen`, todos os 22.164 atores antigos `AETHER_*` dos mapas de chao foram removidos e substituidos pela montagem X201-Fronteiras (23 regioes, 52.787 instancias HISM, 23 terrenos, oceano de Atlans, PlayerStart em Lorencia).
- **Preservado intacto:** Icarus II (Ventos do Alto), mapa flutuante acima de Lorencia em `(500000, 240000, 6500)`: 834 atores `IC2_*`, animador, NPC Guia do Zenite, assets e 834 arquivos externos preservados; validado em PIE (jogador em `(500000,250400,6597)`, 834 atores IC2, 1 animador, 1 NPC, HUD "Icarus II").
- **Evidencias:** `Evidencias\X201_FRONTEIRAS\20261231-171419\`.
- **Rollback:** secao 7 (backup completo do nivel em `backup_pre\`).

## 1. Importacao e montagem X201

- Copia de trabalho adaptada: `logs\Montar_X201_executado.py` (base `logs\Montar_X201_adaptado.py`), com pasta de destino `/Game/AgeOfAether/World/X201_Fronteiras`, offset global `OX=500000 cm`, `OY=240000 cm` (Lorencia no centro antigo do mundo) e gravacao incremental do nivel.
- Assets importados/salvos: **1.804 `.uasset` / 174.964.835 bytes** em `/Game/AgeOfAether/World/X201_Fronteiras`:
  - `Texturas`: 783 (455 pares cor+normal + dados de solo/indices/movimento);
  - `Malhas`: 601 Static Meshes (`SM_*`) com materiais `MI_TX####` aplicados;
  - `Terreno`: 23 `T_Wxx` (relevo/colisao complexa);
  - `Materiais`: 396 (7 mestres `M_Continente`, `M_X201`, `M_X201_Corte`, `M_X201_Brilho`, `M_X201_Suave`, `M_X201_Corrente`, `M_Oceano` + 388 `MI_TX####`);
  - `BP_Lote` + `X201F_Mar` + `X201F_Inicio`.
- Montagem no nivel: 23 atores `X201F_T_Wxx` (terrenos, always-loaded), **2.465 atores HISM `X201F_<setor>_<malha>[_amb]`** com **52.787 instancias** (confirmado no log `LogPython: X201 - 52787 instancias novas`), `X201F_Mar` (plano oceano Atlans), `X201F_Inicio` (PlayerStart Lorencia). Total de atores X201 carregados em PIE: **2.490**.
- Ajustes tecnicos UE 5.9 documentados:
  - `bounds_scale` e `can_ever_affect_navigation=False` em HISM via Python zeravam as instancias; removidos (mantido `evaluate_world_position_offset=True` para modelos animados).
  - O shader `M_Continente` (Solo/Ondas/Margem) usa WorldPosition absoluto relativo a origem X201; os 3 nos Custom receberam `Pos.xy -> (Pos.xy-float2(500000.,240000.))`, recompilado e salvo (`logs\x201_fix_material_offset.py`, `x201_matpatch_out.json`: 3 nos alterados, saved=true). Sem isso as texturas de piso/agua/lava ficariam deslocadas.
- **Fora do chao antigo:** todos os 22.164 atores `AETHER_*` foram destruidos via `EditorActorSubsystem` e o nivel salvo (`DELETE_SAVED True`, `TERRAIN_SAVED True`, `LEVEL_SAVED True`); `old_aether=0` em PIE e no editor.

## 2. Coordenadas e logica de mapas

- `UAoaOriginalMapLibrary` (`Private/World/AoaOriginalMapLibrary.cpp`, `Public/World/AoaOriginalMapLibrary.h`) atualizado para as **23 regioes X201** em grade 5x5 (25.600 cm cada), centro Lorencia `(500000,240000)`; numero MU classico = indice `w` X201 - 1:
  - 0 Lorencia `(500000,240000)`, 1 Dungeon `(474400,214400)`, 2 Devias `(500000,214400)`, 3 Noria `(474400,240000)`, 4 Lost Tower `(525600,214400)`, 5 World6 `(474400,291200)`, 6 Arena `(500000,265600)`, 7 Atlans `(525600,240000)`, 8 Tarkan `(551200,240000)`, 9 Devil Square `(474400,265600)`, 10 Icarus `(551200,214400)`, 11 Blood Castle `(500000,188800)`, 18 Chaos Castle `(525600,291200)`, 24 Kalima `(525600,265600)`, 30 Valley of Loren `(448800,240000)`, 31 Land of Trials `(448800,265600)`, 33 Aida `(448800,214400)`, 34 Crywolf `(474400,188800)`, 37 Kanturu Ruinas `(551200,265600)`, 38 Kanturu Reliquias `(500000,291200)`, 39 Kanturu Camara `(551200,188800)`, 54 World55 `(448800,188800)`, 55 World56 `(525600,188800)`.
  - Conversao MU tile->mundo preservada: `(132,132)` Lorencia -> `(500400,239600)`; tile `(128,128)` -> centro da regiao; Y para sul compativo com X201 local.
- `AoaOriginalWarpSubsystem::GetWarpListText` atualizado para listar os mapas mapeados; lista de warps passou a **31/39 disponiveis** (antes apenas mapas 0/1/2/3/8), incluindo Devias, Dungeon, Atlans, Lost Tower, Tarkan, Aida, Icarus, Crywolf, Kanturu, Valley of Loren.
- `AoaHud.cpp`: tabela `GAoaHudRegions` atualizada com os 23 centros X201 (nomes corretos no HUD; testes legados preservados com os nos REV02 antigos mantidos).
- `AoaOriginalSpawnDirector` continua usando `runtime.json -> auto_spawn_maps [0,1,2,3,8]`, agora posicionados nas regioes X201 Lorencia/Dungeon/Devias/Noria/Tarkan; safe zones (`safe_zones.json` por tile MU) continuam validas em Lorencia (validado `safe=true` no spawn).
- `Config/DefaultGame.ini`: adicionado `+DirectoriesToAlwaysCook=(Path="/Game/AgeOfAether/World/X201_Fronteiras")`.

## 3. Validacao PIE (editor, RHI normal)

Relatorios: `pie_validation.json`, `pie_ic2_warp.json`; imagens em `imagens\`.

- **Entrada pelo fluxo real** (conta `teste` -> Astrarium -> `Aventureiro` mapa 0): entrou em `L_Aether_WorldOpen`, spawn `(499700,240800,396.8)` sobre o terreno X201 Lorencia, `safe=true`; 23 terrenos X201 carregados, 2.490 atores X201 em PIE, 834 atores IC2, **0 atores `AETHER_*`**.
- **Regioes X201 visitadas via `teleport` (tile 128,128):** Lorencia, Devias `(500000,214400,218.1)`, Atlans `(525600,240000,1290.0)`, Tarkan `(551200,240000,257.1)`, Lost Tower `(525598,214397,368.1)`, Dungeon `(474400,214400,259.5)`, Aida `(448800,214400,296.4)`, Blood Castle `(500000,188800,585.3)`, Icarus `(551200,214400,375.0)` — todas com HUD exibindo o nome/coordenada X201 corretos e colisao assentando o personagem sobre o terreno (`X201F_T_Wxx`).
- **Icarus II:** `set_actor_location(500000,250400,6640)` assentou em `Z=6597.0` (mesmo ponto validado na missao original), 834 atores IC2, animador ativo, NPC presente, HUD "Icarus II"; screenshot `X201_pie_09_icarus2_intact.png`. O mapa flutuante continua sobre Lorencia sem interferencia do solo X201.
- **Imagens:** `X201_pie_01_lorencia_spawn.png` (Lorencia X201 com casas/cercas/vegetacao e personagem modular), `X201_pie_02_devias.png` (neve), `X201_pie_03_atlans.png` (agua/vegetacao aquatica), `X201_pie_04_tarkan.png` (deserto), `X201_pie_05_losttower.png`, `X201_pie_07_aida.png`, `X201_pie_08_bloodcastle.png`, `X201_pie_09_icarus2_intact.png`.
- **Warps:** com personagem nivel 1 o warp falhou apenas por requisito de nivel/Zen (mensagem esperada); com fixture nivel 400 `warp 4/11/14` falhou apenas por Zen 1000<2000/4000/5000 (regra economica preservada); lista de warp retornou 31/39 disponiveis com mapas X201 mapeados. A logica `BuildEntry`/`MuTileToWorld` foi coberta pelo teste automatizado `AgeOfAether.World.X201MapLibrary`.

## 4. Automacao

- `X201MapTests.cpp` novo teste `AgeOfAether.World.X201MapLibrary`: 23 mapas/centros/nomes, `FindMapAtWorld`, conversoes e roundtrip, Lorencia `(132,132)->(500400,239600)`, Tarkan `(140,120)->(552400,240800)`, mapas inexistentes.
- Resultado das suites executadas apos a troca (relatorios `automation_x201_*`): **43 testes, 0 falhas** (X201MapLibrary 1/1, Foundation HUD 1/1, SelectChar 3/3, Equipment 10/10, Inventory 21/21, ModularBody 7/7).
- Compilacao `AgeOfAetherEditor Win64 Development`: **Succeeded** (`logs\x201_build_1.log`).

## 5. Pacote UECP133 (final com X201)

- `RunUAT BuildCookRun` (Win64 Development, cook+stage+pak) -> **BUILD SUCCESSFUL**, exit 0 (`logs\package_uecp133.log`); Stage 7,15 s; Archive 0,48 s; `AutomationTool exiting with ExitCode=0`.
- Conteudo: `Saved\Builds\UECP133\Windows` com **266 arquivos / 1.368.346.132 bytes** (menor que UECP132 1.474 MB porque a geometria antiga dos mapas de chao deixou de ser referenciada/cookada; assets antigos permanecem no projeto para rollback). `UECP130/131/132` preservados.
- **Copia em `%TEMP%` (X201_PKG133) - entrada no mundo com fixtures (`ph02d` slot 3 `MGGloves`, nivel 400, mapa 0):** `autorizacao consumida; viajando para o mundo slot=3 nome=MGGloves`; `AgeOfAether[Modular]: entrada aplicada nome=MGGloves ... set=MG_01 active=1 idle=AN_PH_MG_01_Idle`; log `logs\X201_pkg133_world_ph02d.log`; screenshot da janela empacotada `imagens\X201_pkg133_world_MGGloves.png` mostrando Lorencia X201 (texturas, predios, cercas, vegetacao, HUD "Lorencia (4997, 2408) - AREA SEGURA") com o personagem modular.
- **Storage-Guard UE:** pre OK exit 0 (`logs\guard_ue_pre_package.json`); pos OK exit 0 (`logs\guard_ue_post_package.json`).
- **Saves:** restaurados os 8 JSON originais de `backup_pre\saves` (SHA-256 identico; `logs\restore_saves_final.txt`); extras de teste removidos; copias temporarias `%TEMP%` (pacote/extraidos/work) removidas.
- **ZIP origem:** SHA-256 conferido apos tudo (`logs\zip_sha256_final.txt`: `a636c92e...16a93`).

## 6. Limitacoes / pendencias

1. **HLOD:** os 25 atores `WorldPartitionHLOD` antigos permanecem no nivel e nao foram reconstruidos para X201; nao foram observados artefatos nas capturas PIE, mas recomenda-se rebuidar/remover HLOD antes de uso em producao distante.
2. **Complementos BMD v12:** `ler_complementos` permanece false; 24.141 referencias pendentes do pacote (BMD v12 nao convertidos) nao foram adicionadas, conforme LEIA-ME do pacote.
3. **Portais fisicos X201:** os 36 arcos sao geometry/meshes fisicos do pacote; nao foi criada logica de teletransporte propria nos arcos (a locomocao entre regioes e continua pelo terreno/arcos; o sistema de warp existente usa a tabela MU/gates do jogo).
4. **NavMesh/NPC:** NPCs e monstros continuam no sistema existente (movimento direto/WorldOpen); nao foi gerado NavMesh para X201.
5. **Validacao visual:** capturas PIE cobriram Lorencia, Devias, Atlans, Tarkan, Lost Tower, Aida, Blood Castle, Icarus e Icarus II; nao foram capturadas todas as 23 regioes no pacote final.
6. **Pacote final:** UECP133 testado em copia `%TEMP%` apenas na entrada do mundo em Lorencia X201 com `MGGloves` (log + screenshot); nao foram testadas no executavel empacotado as 23 regioes nem Icarus II (cobertos no PIE do editor).

## 7. Rollback

- Backup completo pre-missao em `backup_pre\`: `L_Aether_WorldOpen.umap`, `L_Aether_WorldOpen_HLODLayer_*.uasset`, `ExternalActors/` (23.234 arquivos), `ExternalObjects/` (85 arquivos), `code/` (`AoaOriginalMapLibrary.cpp/.h`, `AoaOriginalWarpSubsystem.cpp`, `DefaultGame.ini`, `DefaultEngine.ini`) e `saves/` (8 JSON).
- Para reverter: fechar editor, copiar `backup_pre\L_Aether_WorldOpen.umap` para `Content\AgeOfAether\World\`, restaurar `ExternalActors`/`ExternalObjects` sobre `Content\__ExternalActors__\AgeOfAether\World\L_Aether_WorldOpen` e `Content\__ExternalObjects__\AgeOfAether\World\L_Aether_WorldOpen`, restaurar `backup_pre\code\*` sobre `Unreal\AgeOfAether\` e restaurar `backup_pre\saves\*.json` em `Saved\AoaSaves`; opcionalmente remover `Content\AgeOfAether\World\X201_Fronteiras` e `Source\AgeOfAether\Private\Tests\X201MapTests.cpp`; recompilar editor.
- Observacao: `AoaHud.cpp` tambem foi alterado (tabela `GAoaHudRegions`): para reverter, restaurar o bloco original de 4 nos do aglomerado Aether (Noria 474400,240000; Devias 500000,265600; Dungeon 474400,265600; Tarkan 525600,240000) no lugar dos 23 nos X201.
