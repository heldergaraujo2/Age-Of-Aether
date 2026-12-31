# Conteúdo incluído, omitido e dependências

> Atualizado em **2026-12-31** (sincronização sobre `af17419`). A publicação continua sendo **somente de código, documentação e dados textuais**; o projeto completo permanece no PC de origem. Inventários completos: [`Docs/manifestos/MANIFESTO_ASSETS_BINARIOS.csv`](manifestos/MANIFESTO_ASSETS_BINARIOS.csv), [`Docs/manifestos/RESUMO_ASSETS_BINARIOS.csv`](manifestos/RESUMO_ASSETS_BINARIOS.csv), [`Docs/manifestos/MANIFESTO_OMITIDOS_FORA_CONTENT.csv`](manifestos/MANIFESTO_OMITIDOS_FORA_CONTENT.csv) e [`Docs/auditoria_animacoes_sequencias.csv`](auditoria_animacoes_sequencias.csv).

## 1. O que está incluído nesta publicação

| Caminho | Conteúdo |
|---|---|
| `AgeOfAether.uproject` | Descritor do projeto (UE 5.9, módulo `AgeOfAether`, plugins `ProceduralMeshComponent`, `ArcanaFX`, `Astrarium`, `PythonScriptPlugin`, `EditorScriptingUtilities`). |
| `Source/` | Todo o C++ do módulo `AgeOfAether`: **240 arquivos** (`222` da publicação anterior + 14 novos; 95 modificados desde `af17419`), ~3,74 MB; targets, `AgeOfAether.Build.cs` e todos os testes Automation (`Private/Tests/`, incluindo `ModularBodyTests.cpp`, `CharacterMirrorTests.cpp`, `X201MapTests.cpp`). |
| `Config/DefaultEngine.ini`, `DefaultGame.ini`, `DefaultInput.ini` | Configuração do projeto. `DefaultEngine.ini` revisado (seção `AndroidFileServerRuntimeSettings`/token local removida — idêntico a `af17419`). `DefaultGame.ini` inclui os cook dirs de `CorposModulares_V1`, `ModularPH_02`, `Visual03` e `World/X201_Fronteiras`. |
| `Config/AoaGameData/*.json` + `README.md` | **28 JSONs** de dados do jogo (itens, regras, monstros, spawns, skills, árvore master, quests, lojas, NPCs de loja, cash shop, value, event bags, arenas, eventos, gates, moves, summons, chaos mix, enhance, safe zones, runtime, server, manifest, misc, arcana vfx, skill effects, `item_visuals.json`, `visual_profiles.json`) e README sanitizado (menção à credencial de seed substituída por referência ao código). |
| `Plugins/Astrarium/` | `Astrarium.uplugin`, `Source/` (atualizado: `AstrariumStage.cpp/.h` com a cena Vigília/Fosco, 7 arquivos no total), `Content/Python/init_unreal.py` + `make_astrarium.py` (gerador dos assets) e `Resources/Chamber.json` (layout). |
| `Plugins/ArcanaFX/` | `ArcanaFX.uplugin` e `Source/` (7 arquivos C++/`.inl`). |
| `Docs/` | Documentos da publicação anterior (`AUDITORIA_PERSISTENCIA.md`, `ESTADO_ORIGEM.md`, `CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`, `CREDITOS_ASTRARIUM/`), documentos locais de Visual03/jogabilidade (`AUDITORIA_JOGABILIDADE.md`, `REVISAO_JOGABILIDADE.md`, `RELATORIO_INTEGRACAO_CHATGPT.md`, `RELATORIO_VISUAL03.md`, `CORRECOES_VISUAIS_03.md`, `CONFIGURADOR.md`, `INVENTARIO_TECNICO.csv`, `ANOMALIAS_DADOS.csv`, `AGENTE_UECP125_03.txt`), relatórios (`Docs/RELATORIOS/`), **esta sincronização** (`ESTADO_ATUAL_PROJETO.md`, `AUDITORIA_ANIMACOES.md`, `auditoria_animacoes_sequencias.csv` 9.000 linhas, `auditoria_animacoes_pie.csv`) e manifestos (`Docs/manifestos/`). |
| `Tools/Animacao/` | **Subconjunto autorizado** de scripts de conversão/importação/auditoria de animações (16 scripts no total — 14 originais de `Tools/ReuseAudit`/`UnrealImport`/`Validacao03` + 2 de auditoria desta missão — e `README.md`). |
| `README.md`, `.gitignore` | Apresentação, forma de teste, limitações, regras de exclusão e links. |

> O jogo **não compila nem abre** apenas com este repositório: `Content/`, `Plugins/Astrarium/Content/Generated`, binários/recursos do Astrarium e `Config/AoaGameData/crypto|Scripts|VigiliaData` permanecem no PC de origem.

## 2. O que foi omitido (e onde permanece)

| Caminho no projeto local | Tamanho/conteúdo | Motivo / onde fica |
|---|---|---|
| `Content/` | **62.833 arquivos / 4.728.721.465 bytes (~4,4 GiB)**: 62.822 `.uasset` + 11 `.umap` (mapas `L_Aether_WorldOpen`, `L_SelectChar_Astrarium`, arenas; `Characters/PlayerHero` 296, `Characters/ModularPH_02` 122, `World/X201_Fronteiras` 1.804, `World/IcarusII`, `Mapas/Aether*` ~8.500 sequences de ambiente, equipamentos, itens, UI, VFX, materiais, texturas, áudio, `__ExternalActors__`). Detalhe por arquivo em `Docs/manifestos/MANIFESTO_ASSETS_BINARIOS.csv`. | Assets binários/terceiros pesados; não publicáveis como texto. **Permanecem no PC de origem**; obrigatórios para abrir/jogar/compilar com recursos visuais. |
| `Config/AoaGameData/VigiliaData/` | **21 arquivos / 25,08 MB**: `VigiliaCena.bin` (20.967.401 bytes) + 19 texturas + `LEIA-ME.txt` (origem: ZIP `SelectChar-Fosco-UE5.9.zip`). | Binário e texturas de terceiros da cena Vigília das Cinzas do Astrarium; **necessário localmente em runtime** (sem ele, `AstrariumStage` registra "VigiliaCena.bin ausente"). Pode entrar em LFS futuro após conferir licença. |
| `Config/AoaGameData/crypto/` | 4 arquivos `.dat` (chaves C3/C4 do protocolo). | **Segredo local** — nunca publicar. Sem elas o GameServer desabilita C3/C4 (`LoadRuntimeConfig`). |
| `Config/AoaGameData/Scripts/` | 164 arquivos Lua originais do MuServer (terceiros, um com conta de bot embutida). | Terceiros/sensível — não publicados. |
| `Saved/` | **4.413 arquivos / ~28,7 GB**: `Saved/AoaSaves/` (contas/personagens/saves reais e de teste), `Saved/Builds/UECP126..UECP133` (ex.: UECP133 ~1,37 GB; UECP132 ~1,47 GB), `Saved/Logs/`, caches, automações. | Saves/logs/builds — proibido versionar. **Nunca** publicar. |
| `Binaries/` | 15 arquivos / 940,8 MB (DLL/PDB/EXE). | Artefatos de build; regeneráveis. |
| `Intermediate/` | 1.583 arquivos / 5,97 GB. | Artefatos de compilação; regeneráveis. |
| `DerivedDataCache/` | 112 arquivos / 22,9 MB. | Cache; regenerável. |
| `Build/` | 2 arquivos / 2,6 MB. | Scripts/artefatos de empacotamento. |
| `PROJECT_MEMORY/` | 2.575 arquivos / 785,6 MB (memória, evidências, capturas, backups `backup_pre/`, logs). | Documentação interna local; apenas relatórios selecionados foram copiados para `Docs/RELATORIOS/`. |
| `Docs/Visual03/` | **670 arquivos / 979,1 MB**: gravações 1280×720/1920×1080, imagens, logs, `backup_pre/` (contém `AoaSaves`/`Saved/AoaSaves` com saves e backups de código/config). | Não publicado: mídia/logs pesados e **backups com saves** nunca entram no Git. |
| `Tools/BlenderPipeline/` | 16.041 arquivos / 1.023,1 MB (perfis, caches, outputs do pipeline Blender). | Ferramentas locais pesadas; scripts de animação autorizados foram para `Tools/Animacao/`. |
| `Tools/IcarusII/`, `Tools/ClientUI/`, `Tools/FullGameData/` | 46 arquivos / 45,9 MB; 132 arquivos / 11,55 MB; 493 arquivos / 0,94 MB. | Ferramentas/outputs locais; não necessárias para compilar. `FullGameData` depende do MuServer original. |
| `Tools/ReuseAudit/` (demais) | ~246 arquivos / ~1,8 MB (batch de mapas, extract/import por mapa, PIE, relatórios). | Subconjunto de animação/importação publicado em `Tools/Animacao/`; o restante permanece local. |
| `Plugins/Astrarium/Content/Generated/` | 65 arquivos / 10,08 MB (materiais/texturas gerados). | Binários gerados; regeneráveis por `make_astrarium.py`. |
| `Plugins/Astrarium/Resources/` (bin/imagens) | 30 arquivos / 27,36 MB — inclui `Chamber.bin` (19,3 MB) e ~9,4 MB de imagens do pacote Astrarium. | Binários pesados; **`Chamber.bin` é necessário em runtime**; `Chamber.json` textual foi incluído. LFS futuro. |
| `Plugins/*/Binaries`, `Intermediate`, `Content/ArcanaFX` do projeto | DLL/PDB e assets de materiais/efeitos. | Artefatos de build/assets; permanecem locais. |
| `.opencode/`, `opencode.jsonc`, `AGENTS.md` | Configurações/instruções locais de agentes. | Específicas da estação de trabalho. |
| `Docs/Visual03/backup_pre/AoaSaves` e `Saved/AoaSaves` | Saves de backup com contas/personagens. | **Nunca publicar** (contas/saves). |

> O inventário detalhado dos 62.833 arquivos de `Content/` (nome, caminho, tipo inferido, grupo, bytes e vínculo) está em `Docs/manifestos/MANIFESTO_ASSETS_BINARIOS.csv`; a lista de pastas omitidas fora de `Content/` está em `Docs/manifestos/MANIFESTO_OMITIDOS_FORA_CONTENT.csv`; incorretos/ausentes/fallbacks de animação estão em `Docs/manifestos/INCOMPATIVEIS_AUSENTES_FALLBACK.csv`.

## 3. Dependências de `Content` que afetam IDs, tabelas, itens ou progressão

- **IDs, definições e regras de dados** ficam em `Config/AoaGameData/*.json` (incluídos) e em registros C++ (`FAoaItemRegistry`/`AoaInventoryComponent.cpp`, `AoaItemRowCodec.h`). Os JSONs novos `item_visuals.json` e `visual_profiles.json` definem vínculos visuais (malhas/materiais/animações por item, classe e ação) usados por `AoaVisualCatalog`; sem os assets locais correspondentes o catálogo cai em vazio/fallback sem quebrar a compilação.
- **Assets que apenas representam visualmente** (não alteram regras): malhas `PlayerHero_*`, `SK_PH_*` (ModularPH_02), `SK_Dragon_*`, `SK_Asas_Dragon`, monstros/NPCs, armas, materiais, UI, VFX Arcana, sons, texturas, mapas X201 e Icarus II.
- **Assets necessários para abrir/jogar** (ausentes aqui): `/Game/AgeOfAether/World/L_Aether_WorldOpen` e `L_SelectChar_Astrarium` (`.umap` + external actors), `/Game/AgeOfAether/World/X201_Fronteiras`, `/Game/AgeOfAether/Characters/**` (PlayerHero, ModularPH_02, DragonArmor, DragonWings, Monster*, NPC_*), `/Game/AgeOfAether/Equipment/**`, `/Game/AgeOfAether/Items/**`, `/Game/AgeOfAether/UI/**`, `/Game/AgeOfAether/VFX/**`, `/Game/AgeOfAether/Audio/**`, `/Game/AgeOfAether/Materials/**`, `/Game/AgeOfAether/Textures/**`, `/Game/AgeOfAether/Mapas/**`, `/Game/AgeOfAether/Visual03/**`, `/Game/ArcanaFX/**`, `/Astrarium/Generated/**`, `Plugins/Astrarium/Resources/Chamber.bin` e `Config/AoaGameData/VigiliaData/**`.
- **Dependências externas para regenerar dados/conteúdo:** `Tools/FullGameData/extract_muserver_data.py`, `build_safe_zones.py`, `build_arcana_vfx_map.py` (no PC de origem) leem o MuServer original (`MuServerX603_OGOCX Season 6`), `Terrain*.att` e ZIPs de referência (`Arcana-VFX-Unreal.zip`, `Aether-Corpos-PlayerHero-UE5.zip`, `X201-Fronteiras-Unreal.zip`, `SelectChar-Fosco-UE5.9.zip`) fora deste repositório. Os scripts em `Tools/Animacao/` dependem de `Source Age Of Aether` local, Blender e MuServer original (ver `Tools/Animacao/README.md`).
- **Vínculos de animação/rate:** todos os 9.000 `AnimSequence` estão em `Docs/auditoria_animacoes_sequencias.csv` (pacote, nome, categoria, skeleton, frames/fps, `rate_scale` atual, `PlaySpeed`/rate de referência Xulek, fator, status e uso no código). A auditoria de animações está em [`Docs/AUDITORIA_ANIMACOES.md`](AUDITORIA_ANIMACOES.md).

## 4. Plano de Git LFS para uma sincronização completa posterior

Não aplicar nesta publicação (continua apenas código/documentação/dados textuais). Quando o responsável decidir publicar o projeto completo:

```gitattributes
# .gitattributes (exemplo - fora desta publicacao)
*.umap filter=lfs diff=lfs merge=lfs -text
*.uasset filter=lfs diff=lfs merge=lfs -text
*.ubulk filter=lfs diff=lfs merge=lfs -text
*.uexp filter=lfs diff=lfs merge=lfs -text
*.png filter=lfs diff=lfs merge=lfs -text
*.jpg filter=lfs diff=lfs merge=lfs -text
*.wav filter=lfs diff=lfs merge=lfs -text
*.fbx filter=lfs diff=lfs merge=lfs -text
*.glb filter=lfs diff=lfs merge=lfs -text
*.bin filter=lfs diff=lfs merge=lfs -text
```

- Rastrear via LFS: `Content/**` (`.uasset/.umap/.ubulk/.uexp`), `Plugins/*/Content/**`, `Plugins/Astrarium/Resources/Chamber.bin` + imagens, `Config/AoaGameData/VigiliaData/**`, `Content/ArcanaFX/**` e binários grandes de ferramentas (ou distribuí-los por release/armazenamento externo, respeitando os limites do GitHub/LFS).
- Continuar **fora** do Git/LFS: `Saved/` (inclui `Saved/AoaSaves/`, `Saved/Builds/`, `Saved/Logs/`), `Binaries/`, `Intermediate/`, `DerivedDataCache/`, `Build/`, `Docs/Visual03/gravacoes|imagens|logs|backup_pre`, caches e segredos (`Config/AoaGameData/crypto/`, Lua de terceiros em `Scripts/`).
- Conferir tamanho/licença de assets de terceiros antes de publicar (`Docs/CREDITOS_ASTRARIUM/`, `Config/AoaGameData/VigiliaData/LEIA-ME.txt`, pacotes X201/PH_02 citados nos relatórios).
- Nunca commitar credenciais, tokens (`SecurityToken` do AndroidFileServer existe apenas no `DefaultEngine.ini` local), certificados, saves, contas ou chaves.
