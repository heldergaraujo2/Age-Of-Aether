# Conteúdo incluído, omitido e dependências

## 1. O que está incluído nesta primeira publicação

| Caminho | Conteúdo |
|---|---|
| `AgeOfAether.uproject` | Descritor do projeto (UE 5.9, módulo `AgeOfAether`, plugins ProceduralMeshComponent, ArcanaFX, Astrarium, PythonScriptPlugin, EditorScriptingUtilities). |
| `Source/` | Todo o C++ do módulo `AgeOfAether` (222 arquivos `.h/.cpp/.inl`), targets `AgeOfAether.Target.cs`/`AgeOfAetherEditor.Target.cs`, `AgeOfAether.Build.cs` e todos os testes Automation (`Private/Tests/`). |
| `Config/DefaultEngine.ini`, `DefaultGame.ini`, `DefaultInput.ini` | Configuração do projeto (engine revisada — seção AndroidFileServer/Token removida). |
| `Config/AoaGameData/*.json` + `README.md` | Definições de dados do jogo (itens, regras de item, monstros, spawns, habilidades, árvore master, missões, lojas, cash shop, value, event bags, arenas, eventos, gates, moves, chaos mix, enhance, safe zones, runtime, server, manifest etc. — 25 JSONs). |
| `Plugins/Astrarium/` | `Astrarium.uplugin`, `Source/` (5 arquivos), `Content/Python/init_unreal.py` + `make_astrarium.py` (gerador dos assets) e `Resources/Chamber.json` (layout). |
| `Plugins/ArcanaFX/` | `ArcanaFX.uplugin` e `Source/` (7 arquivos C++/`.inl`). |
| `Docs/` | `AUDITORIA_PERSISTENCIA.md`, `ESTADO_ORIGEM.md`, `CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`, `CREDITOS_ASTRARIUM/` (`LEIA-ME_ASTRARIUM.md`, `FOGO.md`, `CC-BY-4.0.txt`). |
| `README.md`, `.gitignore` | Apresentação, forma de teste, limitações e regras de exclusão. |

> Não há scripts de build extras necessários: o build usa o Unreal Build Tool com `Source/AgeOfAether.Target.cs`, `Source/AgeOfAetherEditor.Target.cs` e `Source/AgeOfAether/AgeOfAether.Build.cs`.

## 2. O que foi omitido (e onde permanece)

| Caminho no projeto local | Tamanho/conteúdo | Motivo / onde fica |
|---|---|---|
| `Content/` | ~79.498 `.uasset/.umap`: mapas (`L_Aether_WorldOpen`, `L_SelectChar_Astrarium`, arenas), personagens/malhas (`Characters/PlayerHero`, `DragonArmor`), equipamentos, itens, UI Black Steel, VFX, materiais, texturas, áudio, mapas importados | Assets gráficos pesados/terceiros; não necessários para o trabalho de persistência. **Permanece no PC de origem**; obrigatório para abrir/jogar/compilar com recursos visuais. |
| `Plugins/Astrarium/Content/Generated/` | 64 arquivos (~10,3 MB): 33 materiais e 28 texturas `.uasset` gerados por `make_astrarium.py` | Binários gerados; regeneráveis no editor. |
| `Plugins/Astrarium/Resources/Chamber.bin` + imagens (`*.png/*.jpg`) | `Chamber.bin` 19,3 MB + ~9,4 MB de texturas de origem do pacote Astrarium | Binários pesados; o layout textual `Chamber.json` foi incluído. `Chamber.bin` é necessário em runtime e deve entrar em sincronização completa futura (Git LFS). |
| `Plugins/ArcanaFX/` (Binaries/Intermediate) e `Content/ArcanaFX/` do projeto | DLL/PDB de build (~67 MB) e assets de materiais/efeitos | Artefatos de build e assets; permanecem no PC de origem. |
| `Config/AoaGameData/crypto/` | `dec1.dat`, `dec2.dat`, `enc1.dat`, `enc2.dat` (chaves C3/C4 do protocolo) | **Chaves/segredos locais** — não publicados. Sem elas o GameServer desabilita C3/C4 (`LoadRuntimeConfig`). Permanecem no PC de origem. |
| `Config/AoaGameData/Scripts/` | ~160 scripts Lua originais do MuServer (terceiros, com possível conta de bot embutida) | Terceiros/sensível — não publicados. Permanecem no PC de origem. |
| `Saved/` | `Saved/AoaSaves/` (contas/saves), `Saved/Logs/`, `Saved/Builds/` (ex.: UECP124 ~1,36 GB), caches, automações | Saves/logs/builds — proibido versionar. |
| `Binaries/`, `Intermediate/`, `DerivedDataCache/`, `Build/` | Compilação/DDC/logs do cooker | Artefatos regeneráveis. |
| `PROJECT_MEMORY/` | Memória do projeto, evidências, capturas, backups (`backup_pre/`, `backup_pre_saves/`), logs, relatórios, auditorias antigas | Documentação interna/local volumosa com logs/screenshots/backups. Apenas `AUDITORIA_PERSISTENCIA.md` foi selecionada (→ `Docs/`). |
| `Tools/` | `BlenderPipeline` (~1.020 MB, 15.996 arquivos, perfis/caches/outputs), `IcarusII` (45,9 MB), `ClientUI` (11,6 MB), `ReuseAudit`, `UnrealImport`, `FullGameData` (scripts de extração/PIE) | Ferramentas locais pesadas; os scripts de extração dependem do MuServer original e do layout local de pastas (não incluídos). Não são necessários para compilar o módulo nem para a persistência. |
| `.opencode/`, `opencode.jsonc`, `AGENTS.md` | Configurações/instruções locais de agentes | Específicas da estação de trabalho. |
| `auditoria`/dados de teste | Fixtures, contas, saves | Não publicados. |

## 3. Dependências de `Content` que afetam IDs, tabelas, itens ou progressão

- **IDs, definições e regras de dados** não ficam em assets binários: estão em `Config/AoaGameData/*.json` (incluídos) e em registros C++ (`FAoaItemRegistry`/`AoaInventoryComponent.cpp` para itens internos `aoa.*`; `AoaAssignSyntheticMuIds` para IDs sintéticos Mu 61000+; `AoaItemRowCodec.h` para o registro de 16 bytes). Esses são suficientes para o trabalho de persistência.
- **Assets que apenas representam visualmente** (não alteram IDs/regras): malhas `PlayerHero_*`, `SK_Dragon_*`, `SK_Asas_Dragon`, armas, materiais, UI, VFX Arcana, sons, texturas, mapas.
- **Assets necessários para abrir/jogar** (ausentes aqui): `/Game/AgeOfAether/World/L_Aether_WorldOpen` e `L_SelectChar_Astrarium` (`.umap`), `/Game/AgeOfAether/Characters/**`, `/Game/AgeOfAether/Equipment/**`, `/Game/AgeOfAether/Items/**`, `/Game/AgeOfAether/UI/**`, `/Game/AgeOfAether/VFX/**`, `/Game/AgeOfAether/Audio/**`, `/Game/AgeOfAether/Materials/**`, `/Game/AgeOfAether/Textures/**`, `/Game/ArcanaFX/**`, `/Astrarium/Generated/**` e `Plugins/Astrarium/Resources/Chamber.bin`. `Config/DefaultGame.ini` referencia esses diretórios de cook/staging.
- **Dependências externas para regenerar dados:** `Tools/FullGameData/extract_muserver_data.py`, `build_safe_zones.py`, `build_arcana_vfx_map.py` (no PC de origem) leem o MuServer original `MuServerX603_OGOCX Season 6`, `Terrain*.att` e o ZIP `Arcana-VFX-Unreal.zip` fora deste repositório.

## 4. Plano de Git LFS para uma sincronização completa posterior

Não aplicar nesta primeira publicação (apenas código/documentação). Quando o responsável decidir publicar o projeto completo:

```gitattributes
# .gitattributes (exemplo — fora desta publicação)
*.umap filter=lfs diff=lfs merge=lfs -text
*.uasset filter=lfs diff=lfs merge=lfs -text
*.ubulk filter=lfs diff=lfs merge=lfs -text
*.uexp filter=lfs diff=lfs merge=lfs -text
*.png filter=lfs diff=lfs merge=lfs -text
*.jpg filter=lfs diff=lfs merge=lfs -text
*.wav filter=lfs diff=lfs merge=lfs -text
*.fbx filter=lfs diff=lfs merge=lfs -text
*.glb filter=lfs diff=lfs merge=lfs -text
```

- Rastrear via LFS: `Content/**` (`.uasset/.umap/.ubulk`), `Plugins/*/Content/**`, `Plugins/Astrarium/Resources/Chamber.bin`, `Plugins/Astrarium/Resources/*.png|*.jpg`, `Content/ArcanaFX/**` e qualquer binário grande de ferramenta (ou distribuí-los por release/armazenamento externo, se o limite de LFS do GitHub for restritivo).
- Continuar **fora** do Git/LFS: `Saved/`, `Saved/AoaSaves/`, `Binaries/`, `Intermediate/`, `DerivedDataCache/`, `Saved/Builds/`, logs, caches e segredos (`Config/AoaGameData/crypto/`, Lua de terceiros).
- Sempre conferir tamanho/licença de assets de terceiros antes de publicar (`Docs/CREDITOS_ASTRARIUM/`).
