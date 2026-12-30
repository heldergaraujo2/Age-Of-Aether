# Age of Aether (AgeOfAether) — cópia de código e documentação

Primeira publicação **somente de código e documentação** do projeto Unreal local `AgeOfAether`, preparada para permitir o desenvolvimento da persistência de contas, personagens e inventário a partir do C++ real.

> **Esta cópia NÃO abre nem roda sozinha.** Mapas, personagens, texturas, áudio, materiais, assets gerados, binários, chaves de criptografia e saves foram omitidos de propósito (detalhes em [`Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`](Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md)). O projeto completo permanece no PC de origem.

## Versão / plataforma

- **Unreal Engine 5.9** (`EngineAssociation: 5.9`), alvo **Win64** (Development).
- Módulo C++ Runtime `AgeOfAether` (single module). Targets: `AgeOfAether` (jogo) e `AgeOfAetherEditor` (editor); **não há target de servidor dedicado**.
- Plugins de projeto incluídos como código-fonte: `Plugins/Astrarium` (front-end "Astrário do Eclipse", adaptado para este projeto) e `Plugins/ArcanaFX`; dependência de engine: `ProceduralMeshComponent`. `PythonScriptPlugin`/`EditorScriptingUtilities` são plugins do editor usados para gerar os assets do Astrarium.

## Módulos de rede e persistência (em processo, loopback)

- `UAoaGameServerSubsystem` (`Source/AgeOfAether/Private/Network/AoaGameServerSubsystem.cpp`) — GameServer reconstruído (login/lista/criação/seleção de personagem, loja, cash shop, guildas, etc.); `SaveAccounts()` / `PushCharactersToDataServer()`.
- `UAoaDataServerSubsystem` (`Source/AgeOfAether/Private/Network/AoaDataServerSubsystem.cpp`) — DataServer reconstruído; `ReloadStore()` / `SaveStore()` e handlers de gravação por personagem.
- `UAoaJoinServerSubsystem`, `UAoaConnectServerSubsystem` — JoinServer/ConnectServer reconstruídos.
- `UAoaGameClientSubsystem` (`Source/AgeOfAether/Private/Network/AoaGameClientSubsystem.cpp`) — cliente TCP do GameServer.
- `AAoaGameMode` (`Source/AgeOfAether/Private/Foundation/AoaGameMode.cpp`) e `AoaSelectCharRules::ApplyEnterInfoToPlayer` (`Source/AgeOfAether/Private/SelectChar/AoaSelectCharRules.cpp`) — fluxo de entrada no mundo e aplicação dos dados do personagem no pawn.
- Persistência atual: arquivos JSON em `Saved/AoaSaves/` (não versionados). **Não há banco de dados** nesta etapa.

Estado atual da persistência e mapa de dados: [`Docs/AUDITORIA_PERSISTENCIA.md`](Docs/AUDITORIA_PERSISTENCIA.md). Estado local de origem e se as correções já foram aplicadas: [`Docs/ESTADO_ORIGEM.md`](Docs/ESTADO_ORIGEM.md). **As correções de persistência ainda não foram aplicadas** — este repositório preserva o estado real auditado.

## Dados do jogo incluídos

- `Config/AoaGameData/*.json` — definições/esquemas de dados do jogo (itens, monstros, habilidades, missões, lojas, cash shop, bônus de evento, árvore master, spawns, runtime etc.) e `Config/AoaGameData/README.md`.
- `Config/AoaGameData/crypto/` (chaves de criptografia C3/C4 do protocolo) e `Config/AoaGameData/Scripts/` (scripts Lua originais do MuServer, terceiros) foram **intencionalmente omitidos**.
- `Config/DefaultEngine.ini` foi revisado: a seção local `AndroidFileServerRuntimeSettings` (com token local) foi removida.

## Como executar os testes (no PC completo, com Content/plugins locais)

Os testes são Automation Tests em C++ (`Source/AgeOfAether/Private/Tests/`). Exemplo (a partir de uma instalação completa do projeto):

```powershell
& "<UE_5.9>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" `
  "<caminho-completo>\AgeOfAether.uproject" `
  -ExecCmds="Automation RunTests AgeOfAether.SelectChar; Quit" `
  -unattended -nopause -nosplash -log -ReportExportPath="<pasta-de-relatorios>"
```

Suítes disponíveis incluem `AgeOfAether.SelectChar`, `AgeOfAether.Foundation`, `AgeOfAether.Equipment`, `AgeOfAether.Inventory`, `AgeOfAether.Combat`, `AgeOfAether.Economy`, `AgeOfAether.Loot`, `AgeOfAether.U09`, `AgeOfAether.U091`, `AgeOfAether.U10`–`U13` etc. (ver `Source/AgeOfAether/Private/Tests/`). Nesta cópia sem Content/binários os testes **não** podem ser executados diretamente.

## Limitações desta cópia

- Sem `Content/` (mapas `L_Aether_WorldOpen`, `L_SelectChar_Astrarium`, personagens, UI, VFX, áudio, texturas), sem `Plugins/Astrarium/Content/Generated`, sem `Plugins/Astrarium/Resources/Chamber.bin` e imagens, sem `Binaries`/`Intermediate`/`Saved`/`DerivedDataCache`/`Saved/Builds`.
- Não abre no editor nem compila de forma independente enquanto os assets/recursos locais não forem fornecidos (planejar **Git LFS** para uma sincronização completa futura — ver `Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`).
- Saves locais (`Saved/AoaSaves/`) com contas/personagens reais ou de teste **nunca** devem ser versionados.
- Código C++ preservado fielmente ao estado local auditado; a única alteração em configuração foi a remoção da seção com token local em `Config/DefaultEngine.ini` e a menção a credencial de seed no `Config/AoaGameData/README.md`.

## Documentos

- [`Docs/AUDITORIA_PERSISTENCIA.md`](Docs/AUDITORIA_PERSISTENCIA.md) — auditoria completa de persistência (fluxo, IDs, tabelas, testes executados, recomendação).
- [`Docs/ESTADO_ORIGEM.md`](Docs/ESTADO_ORIGEM.md) — commit/estado local de origem, estado das correções de persistência e sanitizações.
- [`Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`](Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md) — o que ficou de fora, dependências externas e plano de Git LFS.
- [`Docs/CREDITOS_ASTRARIUM/`](Docs/CREDITOS_ASTRARIUM/) — créditos/licenças dos assets do pacote Astrarium (Babylon.js Assets, CC-BY-4.0) — preservar em distribuição.
- `PREPARACAO_BANCO_DADOS.md` não foi encontrado no projeto local na data da publicação; não incluído.
