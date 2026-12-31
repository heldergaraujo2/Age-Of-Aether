# Estado atual do projeto Age of Aether — auditoria e sincronização

- **Data:** 2026-12-31 (horário local da estação de origem).
- **Repositório:** `https://github.com/heldergaraujo2/Age-Of-Aether.git`, branch `main`.
- **Base da publicação anterior:** commit `af17419` (`Primeira publicacao de codigo e documentacao do AgeOfAether`, 2026-12-30).
- **Origem local (não versionada no GitHub):** `Unreal/AgeOfAether`, HEAD local `1af2c2923` (checkpoint antigo, árvore suja com todo o desenvolvimento posterior; o `.git` local não foi copiado). A publicação é feita pela cópia de staging `AgeOfAether_Publicacao` (fast-forward em `main`, sem force/reset/clean).
- **Escopo desta missão:** **investigação, documentação e publicação somente**. Nenhuma funcionalidade foi implementada, nenhum bug foi corrigido e nenhuma velocidade de animação foi alterada.

## 1. Sumário executivo

- O projeto local evoluiu de forma significativa desde `af17419`: **14 arquivos novos e 101 modificados** em `Source/`, mudanças no plugin `Astrarium` (3 arquivos), `Config/DefaultGame.ini` (4 diretórios de cook adicionais), 2 novos JSONs de dados (`item_visuals.json`, `visual_profiles.json`) e novos documentos/scripts.
- **Estado funcional mais recente comprovado por evidências locais (não reexecutado nesta missão):**
  - **PH_02 (corpos modulares PlayerHero):** 122 assets em `/Game/AgeOfAether/Characters/ModularPH_02` (18 aparências, 90 peças, 18 Idles, 7 materiais, 7 texturas); automação **41/41** (35 Success + 6 SuccessWithWarnings, 0 falhas); PIE lobby/mundo, Standalone e pacote **UECP132**.
  - **X201-Fronteiras (mapas de solo):** 23 regiões substitutas em `L_Aether_WorldOpen` (22.164 atores antigos `AETHER_*` removidos; 2.490 atores X201, 52.787 instâncias HISM), Icarus II preservado (834 atores); automação **43/43** (0 falhas); pacote **UECP133** (último build funcional, 2026-12-31 18:22).
  - **U09.3 (animações):** correção da duplicação de PlayRate (que deixava lento) e do hold/root motion; relatório com 89/89 testes à época.
- **Achado principal desta auditoria (animações aparentemente 2× aceleradas):** não há multiplicador duplicado no motor/código; **222 dos 266 clipes brutos `PlayerHero_Act000..Act283` estão com `RateScale = 0,83333` (25/30 fixo) em vez da taxa por ação do Xulek (`25 × PlaySpeed / 30`)**, ficando **1,32×–6,67×** mais rápidos (2×–4× nos clipes de gameplay/lobby mais visíveis). Detalhes completos e medições PIE em [`Docs/AUDITORIA_ANIMACOES.md`](AUDITORIA_ANIMACOES.md).

## 2. Arquitetura e dependências

- **Engine:** Unreal Engine 5.9 (`EngineAssociation: 5.9`), alvo Win64 Development.
- **Módulo:** C++ Runtime `AgeOfAether` (módulo único; 240 arquivos em `Source/` — 3,74 MB); targets `AgeOfAether` (jogo) e `AgeOfAetherEditor` (editor). **Não há target de servidor dedicado Unreal**; GameServer/DataServer/JoinServer/ConnectServer são reconstruídos em subsistemas C++ em processo/loopback.
- **Plugins:**
  - `Astrarium` (front-end "Astrário do Eclipse"; `AstrariumStage` adaptado à cena Vigília das Cinzas/Fosco; gerador Python `make_astrarium.py`).
  - `ArcanaFX` (efeitos).
  - Dependências de engine: `ProceduralMeshComponent`; plugins de editor para geração dos assets do Astrarium (`PythonScriptPlugin`, `EditorScriptingUtilities`).
- **Dados:** `Config/AoaGameData/*.json` (itens, regras, monstros, spawns, skills, árvore master, quests, lojas, cash shop, chaos mix, enhance, arenas, eventos, gates/moves, safe zones, runtime, server, manifest, `item_visuals.json`, `visual_profiles.json`) lidos em runtime por `UAoaGameDataSubsystem`/registries C++.
- **Persistência atual:** arquivos JSON locais em `Saved/AoaSaves/` (contas, personagens, DataServer, JoinServer, quests, inventário expandido, armazém, cash shop etc.); **não há banco de dados SQL** nesta etapa. **Não versionar** `Saved/`.
- **Fluxo de rede (reconstruções C++ em loopback):**
  - `UAoaGameServerSubsystem` (GameServer), `UAoaDataServerSubsystem` (DataServer), `UAoaJoinServerSubsystem` (JoinServer), `UAoaConnectServerSubsystem` (ConnectServer), `UAoaGameClientSubsystem` (cliente TCP).
  - `AAoaGameMode` + `AoaSelectCharRules::ApplyEnterInfoToPlayer` fazem a entrada no mundo e aplicam os dados do personagem ao pawn.
  - Protocolo e pendências de persistência: [`Docs/AUDITORIA_PERSISTENCIA.md`](AUDITORIA_PERSISTENCIA.md) (auditoria de 2026-12-30). O código mudou em 101 arquivos em `Source/` depois dela; os pontos ali descritos **não foram revalidados integralmente nesta missão**.
- **Render/animação:** personagens/jogadores/monstros/NPCs usam `UAnimSequence` em `AnimationSingleNode` com `PlayRate = 1,0` + `RateScale` do asset (ver auditoria de animações); exceção é o mestre Dragon, com `UAoaDragonBlendAnimInstance` próprio (crossfade smoothstep, `Rate = PlayRate × RateScale`). Corpo modular PH_02: 5 `PoseableMeshComponent` copiam a pose do `CharacterMesh` líder (mesmo `PlayerHero_Skeleton`, 51 ossos).
- **Mapas/streaming:** `L_Aether_WorldOpen` (nível principal) com 23 regiões X201 em grade 5×5 (centro Lorencia `(500000, 240000)`) + Icarus II flutuante em `(500000, 240000, 6500)`. Assets em `/Game/AgeOfAether/World/X201_Fronteiras` (1.804 `.uasset`, ~175 MB) e `/Game/AgeOfAether/World/IcarusII` (37 sequences + atores `IC2_*`). `UAoaOriginalMapLibrary`/`AoaHud`/`AoaOriginalWarpSubsystem` atualizados para 23 regiões (`MU = w - 1`), 31/39 warps disponíveis.

## 3. Funcionalidades — completas, parciais e inexistentes

Classificação baseada nas evidências locais (relatórios PH_02, X201, U093, docs de jogabilidade/Visual03 e código). **Itens marcados “não reexecutado” não foram testados nesta missão.**

| Área | Situação | Evidência / observação |
|---|---|---|
| Login, criação/lista/seleção de personagens, Astrarium | **Completo (testado em missões anteriores; não reexecutado)** | `UAoaGameServerSubsystem`/`DataServer`/`JoinServer`, `AoaSelectChar*`, `Astrarium`; PH_02 PIE lobby 18 aparências; `AgeOfAether.SelectChar` 3/3 |
| Persistência JSON local + DataServer (personagens, quests, inventário expandido, armazém, cash shop) | **Parcial** | Funciona localmente em JSON; sem SQL; auditoria de persistência aponta riscos/limitações (ver `AUDITORIA_PERSISTENCIA.md`); código alterado depois — não revalidado |
| Corpos modulares PlayerHero (PH_02) | **Completo (41/41 automação + PIE/Standalone/UECP132)** | 18 aparências / 90 peças / 18 Idles 10 s; tecido por região; fallback de último conjunto válido; exclusão intencional de MG_02/DL_02/RF_02; toggle legado |
| Mapas X201 (23 regiões) + Icarus II | **Completo com pendências** | 22.164 atores antigos removidos; 43/43 testes; PIE em 9 regiões + Icarus II; UECP133 testado na entrada de Lorencia; **pendente:** HLOD antigo não reconstruído, sem NavMesh X201, arcos físicos sem lógica de teleporte própria, complementos BMD v12 (24.141 referências) não adicionados, validação visual não cobriu todas as 23 regiões no pacote final |
| Movimento/combate/skills/VFX | **Parcial / com defeito conhecido de animação** | Código e VFX implementados; skills usam clipes raw com `RateScale` errado (ver `AUDITORIA_ANIMACOES.md`); velocidade dinâmica por `AttackSpeed`/`MagicSpeed` do Xulek não implementada; testes de combate/economia existem no código mas não foram reexecutados nesta missão |
| Monstros/IA/drops/spawns | **Parcial (evidências de missões anteriores)** | `AAoaEnemyActor`, `AoaMonsterSpawner`, `AoaLootManager`; taxas de monstros conferidas (PIE `0,10`); spawns de `runtime.json` limitados a `[0,1,2,3,8]` (mapeados para regiões X201) |
| Economia: lojas/NPCs, inventário, inventário expandido, armazém, Cash Shop, trade, refino/Chaos Mix | **Parcial/completo conforme UI e docs anteriores (não reexecutado)** | Vários widgets clássicos criados/ajustados desde `af17419`; `AoaChaosMixSubsystem`, `AoaItemEnhanceSubsystem`, `AoaMerchant*`; testes `Economy`, `Inventory` (21/21 no ciclo PH_02) |
| Progressão/quests/master tree | **Parcial** | `AoaProgressionComponent`, `AoaOriginalQuestSubsystem` (ordens de Marlon, tier de classe persistido em `Quest[7]`); testes de balanceamento existem; não reexecutados |
| Eventos/social/arenas (Blood Castle, Devil Square, Chaos Castle, Crywolf, Kanturu etc.) | **Parcial/inexistente em runtime completo** | Dados/arenas em JSON e subsistemas; relatórios locais registram cobertura parcial; não reexecutado |
| UI/HUD clássica, seleção, HUD X201 | **Parcial/completo (Visual03 + X201)** | `AoaHud`, widgets `AoaClassic*`, `AoaClientUiStyle`, `AoaClassicItemLayer`; capturas em `Docs/RELATORIO_VISUAL03.md` (local); regiões X201 no HUD validadas em PIE |
| Rede cliente-servidor completa (dedicado externo) | **Parcial** | Subsistemas reconstruídos em processo/loopback; protocolo C1/C2/C3/C4; C3/C4 desabilitado sem chaves locais (`Config/AoaGameData/crypto/` omitido); não há servidor Unreal dedicado |
| Animações originais (player/monstros/NPC/asas/VFX) | **Parcial com defeito identificado** | Aliases curados e a maioria das categorias corretas; 222 clipes raw errados (2×–4×); ausência de 18 índices raw cobertos por alias; ver auditoria |

## 4. Destaque da auditoria de animações

Resumo (detalhes em [`Docs/AUDITORIA_ANIMACOES.md`](AUDITORIA_ANIMACOES.md)):

- 9.000 `AnimSequence` inventariadas; 330 com `RateScale != 1,0`; 222 clipes raw `PlayerHero_Act000..Act283` com `RateScale` divergente da referência Xulek; 44 defaults corretos; 18 aliases curados corretos; demais categorias (retargets Dragon, monstros, NPCs, asa, VFX, idles modulares, clipes autorais) corretos.
- PIE: 26/26 clipes mediram `slope == RateScale` (razão 1,000), descartando multiplicação duplicada. `GlobalAnimRateScale = 1,0`, `PlayRate = 1,0`, sem `TimeDilation` no jogo.
- Causa raiz: `import_player_anim_pack.py:39` grava `25/30` fixo no pack bruto; `U13Tests.cpp:110` valida esse valor errado.
- Ação recomendada: corrigir `RateScale` por ação (tabela em CSV), corrigir mapeamento de idle (`Act001`/`Act002`) e atualizar testes — **não implementado nesta missão**.

## 5. Testes e builds — evidências

### 5.1 Testes automatizados registrados (não reexecutados nesta missão)

| Data | Suíte / escopo | Resultado | Evidência local |
|---|---|---:|---|
| 2026-12-31 | PH_02 final (`SelectChar` 3, `Equipment` 10, `Inventory` 21, `ModularBody` 7) | **41 testes, 0 falhas** (35 Success + 6 SuccessWithWarnings) | `Evidencias/PH_02/20261231-133937/automation_ph02_final2/index.json`; `TESTES_PH_02.md` |
| 2026-12-31 | X201 final (`X201MapLibrary`, Foundation HUD, `SelectChar`, `Equipment`, `Inventory`, `ModularBody`) | **43 testes, 0 falhas** | `Evidencias/X201_FRONTEIRAS/20261231-171419/automation_x201_*` |
| 2026-12-26 | U09.3 (correção de animações) | **89/89** | `PROJECT_MEMORY/EVIDENCIAS/U091/RELATORIO_U093.md` |

- Compilações de editor registradas como bem-sucedidas em PH_02 (`logs/build_final_ph02.log`) e X201 (`logs/x201_build_1.log`).
- **Nesta missão (2026-12-31):** nenhum build nem suíte automatizada foi executado; foi executada apenas a campanha de medição PIE de animações (26 clipes, 19 amostras cada) em `L_Aether_WorldOpen`, com PIE encerrado ao final.

### 5.2 Builds empacotados preservados localmente (`Saved/Builds/`)

| Pacote | Data/hora local | Observação |
|---|---|---|
| **UECP133** | 2026-12-31 18:22 | **Último build funcional**: X201 + PH_02; relatório registra **266 arquivos / 1.368.346.132 bytes** em `Windows`; contagem atual da pasta `Windows` nesta auditoria: **276 arquivos / 1.368.692.499 bytes** (diferença de 10 arquivos/346.367 bytes não detalhada no relatório). Testado em cópia `%TEMP%` na entrada do mundo em Lorencia X201 com `MGGloves` (log + screenshot) |
| UECP132 | 2026-12-31 15:43 | PH_02; relatório: 266 arquivos / 1.474.218.706 bytes; testado em `%TEMP%` lobby e mundo |
| UECP131 | 2026-12-31 14:52 | Intermediário (PH_02) |
| UECP130 | 2026-12-31 12:27 | Vigília (registro em AGENTS/relatórios) |
| UECP128/129 | 2026-12-31 08:04/10:00 | Intermediários |
| UECP127 | 2026-12-30 18:42 | Visual03 |
| UECP126 | 2026-12-30 14:25 | Anterior |

> Todos os pacotes ficam apenas no PC de origem (`Saved/Builds/`), fora do Git.

## 6. Bugs, regressões, desempenho e limitações

- **Animações (confirmado nesta auditoria):** `RateScale` errado em 222 clipes raw do player (2×–4× acelerados); idle desarmado usando `Act000`/`Act001` em vez de `Act001`/`Act002`; 18 ações raw ausentes por serem cobertas pelos aliases (`Act060/061` causam fallback em skills de espada); `U13Tests` valida a taxa errada; sem velocidade dinâmica por `AttackSpeed`/`MagicSpeed`.
- **X201:** HLOD antigo não reconstruído; sem NavMesh X201; arcos físicos sem lógica de teleporte; complementos BMD v12 (24.141 referências) não adicionados; 9 regiões validadas em PIE e apenas Lorencia no pacote final.
- **Desempenho (medido em PH_02, PIE editor):** lobby 5 prévias ~3,0 FPS (333 ms) nos modos legado e modular; mundo ~7,4–7,6 FPS (132–136 ms); CPU/WorkingSet equivalentes; modo modular adiciona 5 `PoseableMeshComponent` por personagem (5 no lobby, 5 no mundo; 35 componentes totais no mundo após 30 swaps, sem acúmulo nem carregamento síncrono). **O editor é limitado pela cena/peso do WorldOpen**; não foi feito profiling GPU dedicado nem medição no executável empacotado.
- **Persistência:** relatório `AUDITORIA_PERSISTENCIA.md` (2026-12-30) descreve problemas/limitações (ex.: persistência JSON local, push `C2 30`, XP/nível no cliente). O código atual tem 101 arquivos alterados em `Source/` desde então; **não foi refeita auditoria completa de persistência nesta missão**.
- **Rede/segurança:** `Config/AoaGameData/crypto/` e `Scripts/` locais não publicados; C3/C4 desabilitado sem `crypto`; Lua de terceiros não publicado. Token `SecurityToken` do `AndroidFileServerRuntimeSettings` permanece apenas no `DefaultEngine.ini` local; a publicação mantém a versão sanitizada (idêntica a `af17419`).
- **Editor/DDC:** caches, binários e builds não versionados; projeto não abre/compila a partir do repositório sem `Content/` e recursos locais.

## 7. Sistemas provisórios / fallbacks

- **PH_02:** fallback de último conjunto modular válido da mesma família quando recurso final atrasa/ausenta; promoção inválida rejeitada; sem intermediário proibido; modo legado reversível (`-AoaLegacyBodyVisual`).
- **Dragon:** voo usa fallback do Run original retargeteado; StopFly usa `AN_Vigilia`; armadura parcial/full mantém fluxo próprio.
- **Astrarium:** cena Vigília depende de `Config/AoaGameData/VigiliaData/VigiliaCena.bin` + 19 texturas (omitidos da publicação; necessário localmente) e de `Plugins/Astrarium/Resources/Chamber.bin` (omitido; necessário em runtime; `Chamber.json` publicado). Sem esses binários, o AstrariumStage registra erro ("VigiliaCena.bin ausente", "Chamber.bin ausente").
- **Animações:** `Act060/Act061` → fallback para `AnimSkill`/`AnimSkill2`; skills sem `visual_profiles.json` explícito usam a tabela de `TryActs`; `AN_PH_*` idles somente em repouso terrestre desarmado (armado/Dragon usam clipes nativos).
- **X201:** warps restritos aos 23 mapas mapeados (31/39 disponíveis); mapas não mapeados retornam "mapa N nao existe no mundo Unreal atual"; spawn automático continua em `[0,1,2,3,8]`.
- **Servidor:** C3/C4 desabilitado sem chaves locais; `DataServer`/`JoinServer`/`GameServer` simulados em processo; stores em JSON.

## 8. Alterações desde a publicação anterior (`af17419`)

Comparação local `Unreal/AgeOfAether` → `AgeOfAether_Publicacao` (HEAD `af17419`):

- **`Source/`:** 240 arquivos (3,74 MB); **14 novos** e **101 modificados**; nenhum removido.
  - Novos: `Private/Character/AoaModularBody.cpp`, `Private/Character/AoaVisualCatalog.cpp/.h`, `Private/Combat/AoaCombatVisibility.h`, `Private/Network/AoaCharacterMirror.h`, `Private/Tests/CharacterMirrorTests.cpp`, `Private/Tests/ModularBodyTests.cpp`, `Private/Tests/X201MapTests.cpp`, `Private/UI/AoaClassicItemLayer.cpp/.h`, `Private/UI/AoaMerchantGrid.h`, `Private/UI/AoaPanelRevision.h`, `Private/World/AoaMixTransaction.h`, `Public/Character/AoaModularBody.h`.
  - Áreas modificadas: Character (AoaCharacter/modular/visual catalog/SelectChar), Combat (AoaAttribute/AoaCombat/AoaEnemy/AoaSkillEffect), Data, Economy, Foundation (GameMode/HUD), Items (Inventory/ItemPreview/ItemTypes), Loot, Network (DataServer/GameClient/GameServer), Persistence/Save, Progression, SelectChar (AssetCache/HeroActor/PlayerController/Rules/Widget), UI clássica (CashShop/ChaosMix/ExpandedInventory/Gens/Inventory/Jewels/MasterTree/Merchant/NpcTalk/QuestChain/Shop/Trade/Warehouse/Warp/ClientCharacter/Lobby/QuestSkills/Style/MerchantWidget), World (ChaosMix/ItemEnhance/MonsterSpawner/OriginalMapLibrary/OriginalQuest/Warp), testes (Balance/Consolidacao/Economy/Loot/U091/U09/U12) e headers correspondentes.
- **`Plugins/`:** `Astrarium` — `Source/Astrarium/{Private/AstrariumStage.cpp,Public/AstrariumStage.h}` e `Content/Python/make_astrarium.py` modificados (cena Vigília, materiais/recursos).
- **`Config/`:**
  - `DefaultGame.ini`: `+DirectoriesToAlwaysCook` para `/Game/Aether/CorposModulares_V1`, `/Game/AgeOfAether/Characters/ModularPH_02`, `/Game/AgeOfAether/Visual03`, `/Game/AgeOfAether/World/X201_Fronteiras`.
  - Novos JSONs: `AoaGameData/item_visuals.json`, `AoaGameData/visual_profiles.json`.
  - `DefaultEngine.ini`, `DefaultInput.ini`, `AoaGameData/README.md` publicados na forma sanitizada (sem token AndroidFileServer; menção a credencial de seed substituída por referência ao código — idênticos a `af17419`).
  - **Não publicados:** `Config/AoaGameData/crypto/`, `Scripts/`, `VigiliaData/`.
- **`Docs/`:** adicionados docs locais (`AUDITORIA_JOGABILIDADE.md`, `REVISAO_JOGABILIDADE.md`, `RELATORIO_INTEGRACAO_CHATGPT.md`, `RELATORIO_VISUAL03.md`, `CORRECOES_VISUAIS_03.md`, `CONFIGURADOR.md`, `INVENTARIO_TECNICO.csv`, `ANOMALIAS_DADOS.csv`, `AGENTE_UECP125_03.txt`), relatórios (`Docs/RELATORIOS/RELATORIO_PH_02.md`, `TESTES_PH_02.md`, `RELATORIO_X201_FRONTEIRAS.md`, `RELATORIO_U093.md`), esta auditoria (`AUDITORIA_ANIMACOES.md`, `ESTADO_ATUAL_PROJETO.md`, `auditoria_animacoes_sequencias.csv`, `auditoria_animacoes_pie.csv`) e manifestos (`Docs/manifestos/*`).
- **`Tools/`:** subconjunto autorizado publicado em `Tools/Animacao/` (16 scripts — 14 originais de conversão/importação/verificação + 2 de auditoria desta missão — e `README.md`); demais ferramentas locais permanecem no PC de origem.
- **Conteúdo binário:** não versionado (ver seção 9).

## 9. Conteúdo omitido e segurança

- **`Content/`:** **62.833 arquivos, 4.728.721.465 bytes (~4,4 GiB)** — inventário completo em `Docs/manifestos/MANIFESTO_ASSETS_BINARIOS.csv` (nome, caminho, tipo inferido, grupo, bytes, vínculo) e resumo em `Docs/manifestos/RESUMO_ASSETS_BINARIOS.csv`.
- **`Config/AoaGameData/VigiliaData/`:** 21 arquivos, 25,08 MB (VigiliaCena.bin + 19 texturas + LEIA-ME) — terceiro/binário; omitido, necessário localmente para a cena Vigília.
- **`Config/AoaGameData/crypto/`:** 4 arquivos de chaves C3/C4 — segredo; omitido.
- **`Config/AoaGameData/Scripts/`:** 164 scripts Lua de terceiros — omitido.
- **`Saved/`:** 4.413 arquivos / ~28,7 GB (saves, builds, logs, caches); **nunca** versionar. Inclui saves reais/teste.
- **`Binaries/`** (15 arquivos, 940,8 MB), **`Intermediate/`** (1.583 arquivos, 5,97 GB), **`DerivedDataCache/`** (112 arquivos, 22,9 MB), **`Build/`** (2 arquivos) — regeneráveis.
- **`PROJECT_MEMORY/`** (2.575 arquivos, 785,6 MB) — memória local/evidências/backups; apenas relatórios selecionados foram copiados.
- **`Docs/Visual03/`** (670 arquivos, 979 MB; gravações, imagens, logs e `backup_pre/` com saves) — **não publicado**; backups com saves nunca vão para o Git.
- **`Tools/` não publicados:** `BlenderPipeline` (16.041 arquivos, 1.023 MB), `IcarusII` (45,9 MB), `ClientUI` (11,55 MB), `FullGameData` (0,94 MB), demais scripts de `ReuseAudit`.
- **Plugins:** `Plugins/Astrarium/Content/Generated` (65 arquivos, 10,08 MB — regenerável) e `Plugins/Astrarium/Resources` (30 arquivos, 27,36 MB — binários/imagens) omitidos; `Chamber.json` publicado.
- **`.opencode/`, `opencode.jsonc`, `AGENTS.md`:** configurações locais de agentes; não publicados.
- **Sanitizações:** `Config/DefaultEngine.ini` sem a seção `AndroidFileServerRuntimeSettings` (token local); `Config/AoaGameData/README.md` sem a credencial da conta de seed; varredura de segredos na árvore publicada sem ocorrências. Expandido em `Docs/manifestos/MANIFESTO_OMITIDOS_FORA_CONTENT.csv` e [`Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`](CONTEUDO_OMITIDO_E_DEPENDENCIAS.md).
- **Git:** publicação somente fast-forward na branch `main`; as branches `codex/*` existentes no remoto não foram alteradas; sem `force push`, `git reset --hard` ou `git clean`.

## 10. Instruções futuras e pendências

1. **Corrigir animações (missão própria, requer autorização):** aplicar a tabela de `rate_scale_referencia` aos 222 clipes raw divergentes, corrigir o idle `Act001/Act002`, atualizar `U13Tests` e recompilar/revalidar em PIE/automação (ver seção 8 de `AUDITORIA_ANIMACOES.md`).
2. **Revalidar persistência** após as mudanças recentes: confrontar o código atual com `AUDITORIA_PERSISTENCIA.md`; considerar banco de dados e plano de migração.
3. **X201:** reconstruir HLOD, avaliar NavMesh/portais físicos, converter complementos BMD v12 pendentes e ampliar validação visual no pacote final (outras regiões e Icarus II no executável empacotado).
4. **Build/testes:** reexecutar a matriz completa de automação (com RHI normal, sem `-nullrhi`) e gerar novo pacote funcional após correções; comparar com UECP133.
5. **Sincronização completa de assets (futuro):** avaliar Git LFS para `Content/**`, `Config/AoaGameData/VigiliaData/`, `Plugins/Astrarium/Resources/Chamber.bin` e imagens (ver plano em `CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`), sempre mantendo `Saved/`, `Binaries/`, `Intermediate/`, `DerivedDataCache/`, `crypto/` e `Scripts/` fora do Git.
6. **Ao abrir o projeto local:** usar `Unreal/AgeOfAether/AgeOfAether.uproject` com UE 5.9; nunca rodar reset/clean; fechar `AgeOfAether.exe`/`UnrealEditor.exe` antes de compilar; builds em `Saved/Builds/` e evidências em `Evidencias/`/`PROJECT_MEMORY/` são locais.
7. **Ao publicar novamente:** copiar apenas código/docs/dados sanitizados; limpar credenciais; não commitar `Docs/Visual03/backup_pre` (saves) nem `VigiliaData`; manter o padrão LF dos arquivos texto da publicação.
