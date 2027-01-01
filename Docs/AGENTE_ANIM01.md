# ANIM-01 | Missão de integração no PC do Age of Aether

**Execute esta etapa no projeto Unreal completo.** A meta é corrigir o ritmo básico do PlayerHero no mundo e no Astrarium, preservar os personagens e validar a mudança em jogo. Esta instrução substitui a recomendação de apenas investigar que acompanhou a publicação anterior. Não publique nada no GitHub nesta missão.

## 1. Identifique as cópias

- Repositório de publicação em `https://github.com/heldergaraujo2/Age-Of-Aether.git`, branch `main`. Base anterior à correção em `384bee435c3dc343bab70dbb99edc5892a4415d6`.
- A cópia de publicação costuma ficar em `%USERPROFILE%\Desktop\AgeOfAether_Publicacao`. O projeto real costuma ficar em `%USERPROFILE%\Desktop\Source Age Of Aether\Unreal\AgeOfAether`. Confirme pelo arquivo `AgeOfAether.uproject`, pela pasta Content e pelos módulos. Respeite as regras locais e use a instalação correspondente do UE 5.9 Win64.
- Atualize a referência de main na cópia de publicação. Se houver trabalho local nessa cópia, use um worktree separado no commit recebido. Confira o hash, a origem e o diff entre a base e a revisão ANIM-01. Não use checkout sobre o projeto real, force push, reset destrutivo ou git clean.
- Encerre o PIE e o editor preservando o trabalho aberto. Registre o estado inicial e faça backup externo dos arquivos de código e ferramentas que serão alterados, com hashes e lista de caminhos novos. Preserve os saves existentes e use contas descartáveis. Não substitua pastas inteiras, configs locais, chaves, dados de contas, mapas, Content ou plugins.

## 2. Integre somente a lista desta fase

Os caminhos abaixo partem da raiz que contém o .uproject. Os arquivos já contêm a implementação. Use o diff específico desta fase para transportar as mudanças de C++ e Python. Para arquivos que já existam localmente, compare a base publicada, a versão do PC e a revisão nova. Use `git apply --check` antes de aplicar um patch. Mescle mudanças independentes e preserve modificações locais. Não substitua o arquivo inteiro quando houver divergência. Isole e informe conflitos não resolvidos sem perder o restante do trabalho.

| Arquivo na revisão | Destino e finalidade |
|---|---|
| `Source/AgeOfAether/Private/Character/AoaCharacter.cpp` | Mesmo caminho. Repouso 001/002, caminhada 015/016 e corrida 025. |
| `Source/AgeOfAether/Private/Character/AoaVisualCatalog.h` | Mesmo caminho. Seleção de idle compartilhada e declaração do resolvedor de nomes. |
| `Source/AgeOfAether/Private/Character/AoaVisualCatalog.cpp` | Mesmo caminho. Resolve os 18 aliases após consultar os overrides. |
| `Source/AgeOfAether/Private/SelectChar/AoaSelectCharHeroActor.cpp` | Mesmo caminho. Repouso nativo do lobby sem trocar a prioridade de PH_02. |
| `Source/AgeOfAether/Private/Tests/U13Tests.cpp` | Mesmo caminho. Teste atualizado das taxas específicas por ação e dos aliases. |
| `Tools/Animacao/playerhero_taxas.csv` | Mesmo caminho. Tabela versionada com 284 ações, incluindo os controles. |
| `Tools/Animacao/playerhero_rates.py` | Mesmo caminho. Leitura, validações e backup offline. |
| `Tools/Animacao/ajustar_playerhero.py` | Mesmo caminho. Migração dos assets existentes, executada no editor. |
| `Tools/Animacao/import_player_anim_pack.py` | Integrar o diff ao importador que realmente gera os FBX importados, em geral `Tools/ReuseAudit/import_player_anim_pack.py`. Manter a cópia de Tools/Animacao atualizada. |
| `Tools/Animacao/mapa_animacoes.py` | Atualizar também a ferramenta local equivalente, se houver. Corrige os nomes dos estados neutros. |
| `Tools/Animacao/test_anim01.py` | Executar primeiro na cópia de publicação. Depende do CSV da auditoria, do gerador build_player_assets.py e do código-fonte publicado. |

**Importador futuro.** Localize quem chama o importador no PC e preserve seus parâmetros e diretórios particulares. Se o script ativo ficar em Tools/ReuseAudit ou outro local, coloque também `playerhero_rates.py` e `playerhero_taxas.csv` ao lado dele. O importador procura esses dois arquivos no próprio diretório e identifica a raiz dois níveis acima. Valide isso na cópia do PC. Não execute o importador FBX durante a migração. Ele substitui assets durante uma geração completa.

**Conteúdo do jogo.** Não há novos modelos nem texturas para importar. Os 284 pacotes de animação já estão sob `Content/AgeOfAether/Characters/PlayerHero`. Os cinco arquivos C++ precisam ser compilados e o ajustador precisa ser aplicado nos assets. Copiar apenas o código deixa as taxas antigas nos pacotes. O CSV e os scripts são ferramentas de editor, sem dependência de Python no jogo empacotado.

## 3. Pré-teste e backup

Na raiz da cópia de publicação da revisão ANIM-01, execute com Python 3.10 ou posterior, de preferência com a versão do Unreal.

```powershell
python -B Tools/Animacao/test_anim01.py
```

Os testes negativos simulam erros deliberados. Confira o código de saída e o resultado final do unittest. Na raiz **do projeto real**, ainda com o editor fechado, execute o backup. Escolha um diretório novo a cada rodada. Guarde o caminho absoluto impresso.

```powershell
$destino = Join-Path $env:USERPROFILE ("AgeOfAether_Backups\ANIM01_" + (Get-Date -Format yyyyMMdd_HHmmss))
python -B Tools/Animacao/playerhero_rates.py --project . --backup "$destino"
if ($LASTEXITCODE -ne 0) { throw "Backup de animações incompleto" }
```

O backup inclui os 284 pacotes e seus arquivos auxiliares presentes. Confirme SHA256.txt. Compile AgeOfAetherEditor Win64 Development com a toolchain do projeto, sem depender de Live Coding. Corrija somente problemas de integração da fase. Registre falhas externas separadamente.

## 4. Aplique a migração no Unreal Editor

Abra o projeto real em sessão limpa, sem PIE, com Python Editor Script Plugin e Editor Scripting Utilities. Use o console Python do editor ou a automação local equivalente. O exemplo pressupõe o ajustador em Tools/Animacao.

```python
import runpy, unreal
from pathlib import Path
root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
anim01 = runpy.run_path(str(root / 'Tools/Animacao/ajustar_playerhero.py'))['run']
plano = anim01('plan')
```

Verifique o JSON em `Saved/AuditoriaAnim01/`. O primeiro plano na base intacta deve indicar 222 pendentes e 62 controles. Se parte da correção já estiver aplicada, pending + correct deve somar 222. Os 62 controles são 44 clipes brutos corretos e 18 aliases de dois dígitos. Divergência de caminho, esqueleto, duração, quadros, FPS ou taxa inesperada impede a gravação. Identifique a diferença e preserve personalizações. Não force as verificações a passar.

Com plano íntegro, substitua o caminho abaixo pelo diretório real do backup que contém SHA256.txt e execute no mesmo console.

```python
resultado = anim01('apply', r'CAMINHO_ABSOLUTO_DO_BACKUP')
```

Somente a propriedade rate_scale dos alvos pendentes deve mudar. O modo apply verifica os hashes e os pacotes pendentes antes da primeira gravação. As gravações individuais não são atômicas. Em caso de interrupção, examine writes e in_progress no último JSON, preserve o diagnóstico e confira os pacotes em disco antes de prosseguir.

Feche e reabra o editor. Execute novamente as três primeiras linhas de preparação e a definição de anim01, depois execute:

```python
conferencia = anim01('verify')
repeticao = anim01('apply', r'CAMINHO_ABSOLUTO_DO_BACKUP')
assert conferencia['before'] == {'correct': 222, 'control': 62}
assert repeticao['writes'] == []
```

Confira por hash que os 62 controles não foram gravados. Verifique também as alterações fora do escopo. Preserve PlayRate 1, o tempo global e as velocidades de corrida e voo. A referência da [auditoria](AUDITORIA_ANIMACOES.md) usa AttackSpeed e MagicSpeed zero. A velocidade dinâmica por atributos fica para outra fase.

## 5. Aceitação

1. Execute `AgeOfAether.U11.PacoteCompletoAnimacoesOriginais`, os testes de corpo modular, seleção e combate, e a suíte AgeOfAether completa quando disponível. Identifique falhas já existentes na base.
2. Use o PIE normal com tick dos atores ativo e dilatação 1. Confira as sete classes, criação e seleção, entrada no mundo, repouso armado e desarmado, caminhada ereta na cidade, corrida, travessia das áreas seguras com e sem asas, voo, ataque, magia com botão direito, reação e morte. Preserve as exceções PH_02 e Dragon. As ações 060 e 061 devem resolver para Act03 e Act10, salvo configuração explícita compatível.
3. Meça pelo menos três ciclos das ações em loop e repita ações individuais. Registre estado, clipe realmente exibido, duração, FPS e taxas. Compare, por exemplo, Act015 com 0,737 s, Act034 com 0,706 s e Act154 com 1,440 s na referência básica. Considere o intervalo de amostragem. Não use o ensaio anterior com tick desligado como única validação.
4. Confira o instante do comando, o contato da arma ou magia, a perda de HP, mana e recarga. O combate atual pode aplicar dano antes da apresentação. Registre qualquer defasagem e mantenha as regras de dano intactas. Verifique monstros, vendedores, asas e efeitos em seus atores reais, sem regravar suas taxas.
5. Teste em Standalone e gere um pacote Win64 em pasta nova sem sobrescrever UECP133. Reproduza no executável caminhada, transição com asa, magia e lobby. Se faltar alguma dependência, conclua as verificações independentes e registre o bloqueio exato.

## 6. Reversão e entrega

Se houver regressão, feche o editor sem salvar alterações alheias, valide os hashes do backup e restaure seletivamente os pacotes modificados e seus auxiliares. Use o backup de código para reverter somente as mudanças da etapa e recompile. Não restaure pastas globais nem descarte trabalho concorrente.

Escreva `Docs/RELATORIO_ANIM01_LOCAL.md` no PC com hash de origem, caminhos integrados, contagens antes/depois, testes, evidências, falhas, tempo de animação e caminho do pacote. Diferencie testes simulados de execução real no Unreal. Preserve os relatórios históricos. Sem commit ou push adicional. Retorne ao usuário apenas o resumo final com pendências.
