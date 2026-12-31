# Age of Aether (AgeOfAether) — código, documentação e auditoria

Publicação **somente de código, documentação e dados textuais** do projeto Unreal local `AgeOfAether` (UE 5.9). A primeira publicação foi o commit `af17419`; a **sincronização de 2026-12-31** atualiza o código/documentação e adiciona a auditoria de animações, o estado atual do projeto e os manifestos de assets binários.

> **Esta cópia NÃO abre nem roda sozinha.** Mapas, personagens, texturas, áudio, materiais, assets gerados, binários, chaves de criptografia, `VigiliaData`, `Chamber.bin` e saves foram omitidos de propósito (detalhes e inventário completo em [`Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`](Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md) e [`Docs/manifestos/`](Docs/manifestos/)). O projeto completo permanece no PC de origem.

## Versão / plataforma

- **Unreal Engine 5.9** (`EngineAssociation: 5.9`), alvo **Win64** (Development).
- Módulo C++ Runtime `AgeOfAether` (single module; **240 arquivos** em `Source/`). Targets: `AgeOfAether` (jogo) e `AgeOfAetherEditor` (editor); **não há target de servidor dedicado**.
- Plugins de projeto incluídos como código-fonte: `Plugins/Astrarium` (front-end "Astrário do Eclipse"/Vigília das Cinzas, adaptado para este projeto) e `Plugins/ArcanaFX`; dependência de engine: `ProceduralMeshComponent`. `PythonScriptPlugin`/`EditorScriptingUtilities` são plugins do editor usados para gerar os assets do Astrarium.
- **Conteúdo recente (evidências locais, não reexecutado nesta missão):** corpos modulares PlayerHero `ModularPH_02` (18 aparências / 90 peças / 18 Idles), mapas de solo `X201-Fronteiras` (23 regiões em `L_Aether_WorldOpen`, Icarus II preservado), UI clássica/Visual03 e ajustes de rede/persistência/combate. Último build funcional local: **UECP133** (2026-12-31); automação registrada: **41/41** (PH_02) e **43/43** (X201), 0 falhas.

## Módulos de rede e persistência (em processo, loopback)

- `UAoaGameServerSubsystem` (`Source/AgeOfAether/Private/Network/AoaGameServerSubsystem.cpp`) — GameServer reconstruído (login/lista/criação/seleção de personagem, loja, cash shop, guildas, etc.); `SaveAccounts()` / `PushCharactersToDataServer()`.
- `UAoaDataServerSubsystem` (`Source/AgeOfAether/Private/Network/AoaDataServerSubsystem.cpp`) — DataServer reconstruído; `ReloadStore()` / `SaveStore()` e handlers de gravação por personagem.
- `UAoaJoinServerSubsystem`, `UAoaConnectServerSubsystem` — JoinServer/ConnectServer reconstruídos.
- `UAoaGameClientSubsystem` (`Source/AgeOfAether/Private/Network/AoaGameClientSubsystem.cpp`) — cliente TCP do GameServer.
- `AAoaGameMode` (`Source/AgeOfAether/Private/Foundation/AoaGameMode.cpp`) e `AoaSelectCharRules::ApplyEnterInfoToPlayer` (`Source/AgeOfAether/Private/SelectChar/AoaSelectCharRules.cpp`) — fluxo de entrada no mundo e aplicação dos dados do personagem no pawn.
- Persistência atual: arquivos JSON em `Saved/AoaSaves/` (não versionados). **Não há banco de dados** nesta etapa.

Estado atual do projeto e pendências: [`Docs/ESTADO_ATUAL_PROJETO.md`](Docs/ESTADO_ATUAL_PROJETO.md). Auditoria de persistência (2026-12-30, anterior às mudanças recentes): [`Docs/AUDITORIA_PERSISTENCIA.md`](Docs/AUDITORIA_PERSISTENCIA.md). Estado da primeira publicação: [`Docs/ESTADO_ORIGEM.md`](Docs/ESTADO_ORIGEM.md).

## Auditoria de animações (2026-12-31)

- [`Docs/AUDITORIA_ANIMACOES.md`](Docs/AUDITORIA_ANIMACOES.md) — causa raiz das animações aparentemente aceleradas em 2×: **não há multiplicação duplicada**; 222 dos 266 clipes brutos `PlayerHero_Act000..Act283` têm `RateScale = 0,83333` fixo em vez da taxa por ação do Xulek (`25 × PlaySpeed / 30`), ficando 1,32×–6,67× mais rápidos (2×–4× nos clipes de gameplay/lobby). Inclui medições reais em PIE (26 clipes, `slope = RateScale`, razão 1,000), causas em arquivos/linhas, ausências/fallbacks e recomendações **não implementadas**.
- Dados completos: [`Docs/auditoria_animacoes_sequencias.csv`](Docs/auditoria_animacoes_sequencias.csv) (9.000 sequences), [`Docs/auditoria_animacoes_pie.csv`](Docs/auditoria_animacoes_pie.csv), [`Docs/manifestos/USO_ANIMACOES_NO_JOGO.csv`](Docs/manifestos/USO_ANIMACOES_NO_JOGO.csv), [`Docs/manifestos/INCOMPATIVEIS_AUSENTES_FALLBACK.csv`](Docs/manifestos/INCOMPATIVEIS_AUSENTES_FALLBACK.csv).
- Scripts de importação/conversão/auditoria publicados em [`Tools/Animacao/`](Tools/Animacao/README.md).

## Dados do jogo incluídos

- `Config/AoaGameData/*.json` — **28 JSONs** de definições/esquemas do jogo (itens, regras, monstros, habilidades, missões, lojas, cash shop, bônus de evento, árvore master, spawns, runtime, server, manifest, `item_visuals.json`, `visual_profiles.json` etc.) e `Config/AoaGameData/README.md` sanitizado.
- `Config/AoaGameData/crypto/` (chaves C3/C4), `Config/AoaGameData/Scripts/` (Lua de terceiros) e `Config/AoaGameData/VigiliaData/` (binário/texturas da cena Vigília) foram **intencionalmente omitidos**.
- `Config/DefaultEngine.ini` publicado sem a seção local `AndroidFileServerRuntimeSettings` (token local); `Config/DefaultGame.ini` atualizado com os cook dirs de `ModularPH_02`, `Visual03`, `X201_Fronteiras` e `CorposModulares_V1`.

## Manifestos de assets binários e conteúdo omitido

- [`Docs/manifestos/MANIFESTO_ASSETS_BINARIOS.csv`](Docs/manifestos/MANIFESTO_ASSETS_BINARIOS.csv) — inventário dos **62.833 arquivos / ~4,4 GiB** de `Content/` (nome, caminho, tipo inferido, grupo, bytes, vínculo).
- [`Docs/manifestos/RESUMO_ASSETS_BINARIOS.csv`](Docs/manifestos/RESUMO_ASSETS_BINARIOS.csv) — resumo por pasta.
- [`Docs/manifestos/MANIFESTO_OMITIDOS_FORA_CONTENT.csv`](Docs/manifestos/MANIFESTO_OMITIDOS_FORA_CONTENT.csv) — demais pastas omitidas (Saved, Binaries, Intermediate, VigiliaData, Tools pesadas, Docs/Visual03, etc.) com tamanhos e motivos.
- [`Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`](Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md) — conteúdo incluído/omitido, dependências externas e plano de Git LFS.

## Como executar os testes (no PC completo, com Content/plugins locais)

Os testes são Automation Tests em C++ (`Source/AgeOfAether/Private/Tests/`). Exemplo (a partir de uma instalação completa do projeto):

```powershell
& "<UE_5.9>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" `
  "<caminho-completo>\AgeOfAether.uproject" `
  -ExecCmds="Automation RunTests AgeOfAether.SelectChar; Quit" `
  -unattended -nopause -nosplash -log -ReportExportPath="<pasta-de-relatorios>"
```

Suítes disponíveis incluem `AgeOfAether.SelectChar`, `AgeOfAether.Foundation`, `AgeOfAether.Equipment`, `AgeOfAether.Inventory`, `AgeOfAether.Combat`, `AgeOfAether.Economy`, `AgeOfAether.Loot`, `AgeOfAether.ModularBody`, `AgeOfAether.World`, `AgeOfAether.U09`–`U13` etc. (ver `Source/AgeOfAether/Private/Tests/`). Nesta cópia sem Content/binários os testes **não** podem ser executados diretamente. Relatórios locais de referência: [`Docs/RELATORIOS/`](Docs/RELATORIOS/).

## Limitações desta cópia

- Sem `Content/` (mapas `L_Aether_WorldOpen`, `L_SelectChar_Astrarium`, X201, Icarus II, personagens, UI, VFX, áudio, texturas), sem `Plugins/Astrarium/Content/Generated`, sem `Plugins/Astrarium/Resources/Chamber.bin` e imagens, sem `Config/AoaGameData/VigiliaData`, sem `Binaries`/`Intermediate`/`Saved`/`DerivedDataCache`/`Saved/Builds`.
- Não abre no editor nem compila de forma independente enquanto os assets/recursos locais não forem fornecidos (planejar **Git LFS** para uma sincronização completa futura — ver `Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`).
- Saves locais (`Saved/AoaSaves/`) com contas/personagens reais ou de teste **nunca** devem ser versionados. `Docs/Visual03/backup_pre/` (saves) não é publicado.
- Código C++ preservado fielmente ao estado local auditado (240 arquivos; 14 novos e 101 modificados desde `af17419`); as únicas alterações de configuração na publicação são a remoção da seção com token local em `Config/DefaultEngine.ini` e a sanitização da menção a credencial de seed em `Config/AoaGameData/README.md`.

## Documentos

- [`Docs/ESTADO_ATUAL_PROJETO.md`](Docs/ESTADO_ATUAL_PROJETO.md) — arquitetura, funcionalidades completas/parciais/inexistentes, bugs, testes/builds, mudanças desde `af17419`, conteúdo omitido e instruções futuras.
- [`Docs/AUDITORIA_ANIMACOES.md`](Docs/AUDITORIA_ANIMACOES.md) — auditoria completa das animações (causa raiz, PIE, evidências, recomendações).
- [`Docs/AUDITORIA_PERSISTENCIA.md`](Docs/AUDITORIA_PERSISTENCIA.md) — auditoria de persistência (2026-12-30).
- [`Docs/ESTADO_ORIGEM.md`](Docs/ESTADO_ORIGEM.md) — commit/estado local de origem, estado das correções de persistência e sanitizações da primeira publicação.
- [`Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`](Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md) — o que ficou de fora, dependências externas e plano de Git LFS.
- [`Docs/RELATORIOS/`](Docs/RELATORIOS/) — relatórios locais de PH_02, X201-Fronteiras e U09.3.
- [`Docs/RELATORIO_VISUAL03.md`](Docs/RELATORIO_VISUAL03.md), [`Docs/AUDITORIA_JOGABILIDADE.md`](Docs/AUDITORIA_JOGABILIDADE.md), [`Docs/REVISAO_JOGABILIDADE.md`](Docs/REVISAO_JOGABILIDADE.md), [`Docs/RELATORIO_INTEGRACAO_CHATGPT.md`](Docs/RELATORIO_INTEGRACAO_CHATGPT.md), [`Docs/CONFIGURADOR.md`](Docs/CONFIGURADOR.md) — documentos locais de UI/Visual03/jogabilidade.
- [`Docs/CREDITOS_ASTRARIUM/`](Docs/CREDITOS_ASTRARIUM/) — créditos/licenças dos assets do pacote Astrarium (Babylon.js Assets, CC-BY-4.0) — preservar em distribuição.
- `PREPARACAO_BANCO_DADOS.md` não foi encontrado no projeto local; não incluído.
