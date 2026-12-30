# Estado de origem da publicação

- **Data da captura:** 2026-12-30 (horário local da estação de trabalho de origem).
- **Projeto de origem:** `Unreal/AgeOfAether` (`AgeOfAether.uproject`, projeto único ativo no PC; não foi usado pacote de teste nem cópia antiga).
- **Auditoria de referência:** `AUDITORIA_PERSISTENCIA.md` (copiado para `Docs/AUDITORIA_PERSISTENCIA.md`), produzida sobre esta mesma árvore de trabalho.
- **Histórico Git local de origem (APENAS REGISTRO — não foi copiado para esta publicação):**
  - Repositório Git local em `Unreal/AgeOfAether` (exclusivo da frente Unreal, sem remoto).
  - `HEAD` observado: `1af2c292372911f6470c70c93fc208a5b72f7e19` (checkpoint local `UE-CP-061`).
  - Árvore de trabalho **suja** em relação a esse `HEAD`: 1.052 entradas em `git status --short` (todo o desenvolvimento posterior a CP-061 está não commitado: persistência/DataServer/GameServer, Select Char/Astrarium, jogabilidade, dados de jogo, etc.).
  - O `.git` antigo **não** foi copiado; o primeiro commit desta publicação é um commit raiz novo na branch `main`.
- **Correções de persistência:** **não aplicadas** até a data desta publicação. O código incluído é o estado real auditado: `AAoaGameMode::HandleEntryClientEvent`, `UAoaDataServerSubsystem`, `UAoaGameServerSubsystem::PushCharactersToDataServer`, `AoaSelectCharRules::ApplyEnterInfoToPlayer` etc. estão como descritos em `Docs/AUDITORIA_PERSISTENCIA.md` (XP/nível do cliente não persistidos; push `C2 30` do GameServer sobrescrevendo campos do DataServer; persistência em JSON local). Nada foi revertido ou alterado nesse sentido.
- **`PREPARACAO_BANCO_DADOS.md`:** não foi encontrado no projeto local na data da captura; não incluído.

## Revisão/sanitização feita SOMENTE na cópia de publicação

1. **`Config/DefaultEngine.ini`:** removida a seção local `[/Script/AndroidFileServerEditor.AndroidFileServerRuntimeSettings]` (continha `SecurityToken` local e flags de desenvolvimento Android que não são necessárias ao projeto). Restante do arquivo preservado.
2. **`Config/AoaGameData/crypto/`:** não copiado (4 arquivos `.dat` de chaves de criptografia do protocolo C3/C4). Permanece apenas no PC de origem.
3. **`Config/AoaGameData/Scripts/`:** não copiado (scripts Lua originais do MuServer Season 6 — terceiros — usados como referência de regras; um deles continha uma conta de bot embutida). Permanecem apenas no PC de origem.
4. **`Saved/` (inclui `Saved/AoaSaves/`, `Saved/Logs/`, `Saved/Builds/`):** não copiado. Nenhuma conta, personagem, save ou log real/de teste foi versionado.
5. **`Config/AoaGameData/README.md`:** na cópia, a menção explícita à senha da conta de teste semeada por padrão foi substituída por referência ao código (`AoaGameServerSubsystem.cpp`); o restante do documento foi preservado.
6. **Demais exclusões:** ver `Docs/CONTEUDO_OMITIDO_E_DEPENDENCIAS.md`.

## Observação sobre credenciais de seed em código

O código-fonte preservado contém a criação automática de uma **conta de teste padrão** quando o arquivo de contas não existe (`UAoaGameServerSubsystem::SeedAccountsIfMissing` e `UAoaJoinServerSubsystem`) e o lobby faz referência a ela. Trata-se de fixture sintética de desenvolvimento local, não de uma conta real; deve ser removida/substituída antes de qualquer uso em produção. O relatório `Docs/AUDITORIA_PERSISTENCIA.md` não reproduz as credenciais.
