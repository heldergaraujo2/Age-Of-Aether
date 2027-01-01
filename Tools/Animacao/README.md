# Tools/Animacao — scripts autorizados de animação/importação/auditoria

**ANIM-01** · [Instrução completa para o agente local](../../Docs/AGENTE_ANIM01.md). Use o ajustador para as sequências existentes. O importador FBX faz substituições e pertence ao fluxo de geração separado.

Subconjunto **autorizado** de scripts locais publicado para dar transparência e reprodutibilidade ao pipeline de animações do Age of Aether. **Estes scripts não são necessários para compilar o módulo C++** e não funcionam isoladamente neste repositório: eles referenciam caminhos absolutos da estação de origem (`C:\Users\Usuario\Desktop\Source Age Of Aether\...`), o MuServer original (`Muserver/`), o cliente de referência Xulek (`Xulek/`) e/ou Blender/Unreal Editor 5.9 com o projeto completo (`Content/` local). Nenhum asset binário, credencial ou chave está incluído aqui.

## Origem

Cópias de `Unreal/AgeOfAether/Tools/ReuseAudit/`, `Tools/UnrealImport/` e `Tools/Validacao03/` do PC de origem, além de dois scripts de auditoria criados na missão de 2026-12-31.

## Arquivos

| Arquivo | Origem / função |
|---|---|
| `bmd_to_blender_v2.py` | Conversor BMD → Blender/FBX (formato original do acervo; suporte a `LockPositions`, hold/loop). |
| `xulek_common.py` | Utilitários compartilhados (descriptografia/leitura BMD, constantes do acervo). |
| `build_player_assets.py` | Exporta os 18 clipes curados (`CLIPS` → aliases `PlayerHero_Act00..Act17`) e peças base/equipamento do `PlayerHero` a partir de `player.bmd`. |
| `build_player_anim_pack.py` | Exporta as 266 ações restantes de `player.bmd` para `PlayerHero_Act000..Act283` (exclui os índices já cobertos pelos aliases). |
| `playerhero_taxas.csv` | Referência fixa das 284 ações da auditoria 384bee4. |
| `playerhero_rates.py` | Valida a tabela e cria backup com hashes fora de Content. |
| `ajustar_playerhero.py` | Simula, aplica e verifica as taxas das sequências existentes no Unreal Editor. |
| `test_anim01.py` | Testes sem Unreal, usando dados publicados e objetos simulados. |
| `import_player_anim_pack.py` | Usa a taxa por ação nos próximos lotes de geração FBX. Não executar para migrar os assets existentes. |
| `set_anim_rates.py` | Aplica `RateScale` de referência Xulek aos 18 aliases, Monster06, NPC_Breeder, Wing02 e FlameStrike. |
| `set_anim_rates_u093.py` | Reaplica os rates de referência após a reimportação U09.3 (aliases, monstros, NPCs, Wing02, FlameStrike); não corrige o pack bruto `Act000..Act283`. |
| `reimport_u093_anims.py` | Reimporta os FBX U09.3 (hold/loop/fechamento). |
| `rebuild_model_anims.py`, `fix_anim_skeletons.py` | Reconstrução de animações de modelo e correção de skeleton das sequences. |
| `import_u09_assets.py`, `import_consolidacao.py` | Importadores de assets/animações das etapas U09/Consolidação. |
| `verify_import.py` | Verificação de assets importados (`rate_scale`, propriedades). |
| `mapa_animacoes.py` | Mapa/inventário de sequences por ator/pacote (validação Visual03). |
| `auditar_anim_sequences.py` | **Auditoria (2026-12-31):** executa no Python do Unreal Editor (via MCP/execute_python) e grava JSON com todos os `AnimSequence` de `/Game` (nome, pacote, skeleton, `rate_scale`, `play_length`, frames/fps, keys). O JSON bruto foi usado para gerar `Docs/auditoria_animacoes_sequencias.csv`. Requer `Tools/ReuseAudit/mcp_lib.py` local e editor aberto com `-ModelContextProtocolPort=8001`. |
| `medir_playrate_pie.py` | **Auditoria (2026-12-31):** inicia PIE em `L_Aether_WorldOpen`, usa `CharacterMesh` do `AoaCharacter` com tick do ator desativado e dilatação global temporária de 0,1, reproduz cada clipe com `PlayAnimation(seq, true)` + `SetPlayRate(1.0)` e mede o slope de `GetPosition()` por `GetTimeSeconds()`; gera `Docs/auditoria_animacoes_pie.csv` (26 clipes; todos `slope = RateScale`). Requer `mcp_lib.py`/editor MCP locais. |

## Referências

- Diagnóstico e resultados: [`Docs/AUDITORIA_ANIMACOES.md`](../../Docs/AUDITORIA_ANIMACOES.md)
- Dados completos: [`Docs/auditoria_animacoes_sequencias.csv`](../../Docs/auditoria_animacoes_sequencias.csv), [`Docs/auditoria_animacoes_pie.csv`](../../Docs/auditoria_animacoes_pie.csv)
- Relatório histórico U09.3: [`Docs/RELATORIOS/RELATORIO_U093.md`](../../Docs/RELATORIOS/RELATORIO_U093.md)
