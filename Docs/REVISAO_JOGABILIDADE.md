# Age of Aether • Revisão de jogabilidade 01

Base revisada em `af174195b2636ed91b0f42db2fa8a43e92a55fa0`. O escopo desta revisão abrange combate, efeitos, monstros, coleta, progressão e a gravação parcial de personagens. O repositório também contém código para UI, NPCs, lojas, missões, portais, eventos, trocas e sistemas de rede. Os recursos gráficos permanecem no projeto Unreal completo.

## Problemas corrigidos no código

| Situação | Comportamento esperado depois da alteração |
|---|---|
| Monstro morre no mapa aberto sem um gerenciador de loot posicionado | O GameMode prepara um gerenciador no WorldOpen e nos mapas de evento e preserva um que já exista. Os inimigos são observados ao nascer, inclusive se morrerem no mesmo frame. |
| Dois jogadores perto do mesmo monstro | O autor do dano letal recebe o crédito de XP, missão, evento e saque, inclusive em dano periódico ou refletido. O HUD do dono mostra a notificação. Sem autor, os testes legados só inferem o jogador quando há um único personagem no mundo. |
| F12 tenta pegar um item alheio antes do próprio | A busca filtra dono, validade e alcance e prioriza um item que caiba na mochila. Se nenhum couber, mantém o aviso de mochila cheia. A coleta e o descarte também conferem a identidade do personagem dono do inventário. |
| Itens coletados se acumulam como atores ocultos | O gerenciador destrói o ator após o prazo de expiração mais 60 segundos. A coleta confere a expiração imediatamente, mesmo entre dois ciclos de limpeza. |
| Comando de ataque ou habilidade troca para outro inimigo mais próximo | Um alvo selecionado, vivo e ao alcance da habilidade tem prioridade. O teste de visibilidade ignora os volumes de clique do saque e continua verificando as paredes. |
| Lentidão some cedo ou perde efeito fora da malha de navegação | Prevalece a maior lentidão ainda ativa. O movimento direto também respeita a redução de velocidade. |
| Monstro reaparece com saque repetitivo ou sobrevive à limpeza do mapa | A semente de sorteio varia por nascimento. Os novos monstros herdam a identificação usada na limpeza. Uma morte abre uma única vaga. O cadáver controla sua remoção mesmo se o spawner já tiver desaparecido. |
| Curva de 400 níveis com o limite legado 50 | Cálculo do custo, ganho e restauração usam o mesmo teto. O total de XP usa 64 bits, inclusive na interface e no save local. Chegar ao nível 400 exige 8.493.380.000 XP acumulados na curva existente. |
| Salvar a lista de personagens apaga campos do DataServer | O envio parcial do GameServer preserva XP, pontos, atributos, vitais, habilidades, efeitos, missões, direção e frutas armazenados no DataServer. A ausência do inventário também preserva os bytes existentes. |

### Compatibilidade entre os servidores

O formato interno `C2 E7` identifica o envio parcial GS → DS. Usa os deslocamentos do pacote de 4.748 bytes e o bit 0 do byte 31 para indicar inventário presente. O receptor exige o registro do serviço e confere tamanho e flags. O caminho anterior `C2 30` continua disponível para gravação completa. Atualize o GameServer e o DataServer juntos. Um emissor antigo que ainda enviar zeros em um pacote completo continua podendo sobrescrever os campos.

**Limite importante.** Preservar os campos que já chegaram ao servidor só resolve uma das causas de perda. O XP de combate nasce no personagem local. O envio autoritativo do ganho ao servidor e a restauração no login continuam pendentes, assim como a sincronização integral de mochila e posição. O item também continua usando a tabela de saque do projeto. Esta revisão não instala banco, servidor dedicado ou replicação.

## Verificações feitas fora do Unreal

- Reproduzido o salto de 50 a 400 com 1 XP no código anterior com `bUseAoA400=true` e `MaxLevel=50`. Conferidas as 399 transições da curva corrigida, os limites numéricos e o modo legado.
- Executadas 14 verificações e 5.000 combinações sintéticas do envio parcial, incluindo pacotes truncados, Zen zero, itens ausentes e gravação completa.
- Exercitados dano letal, autoria, respawn, seleção de alvo, propriedade do saque, expiração, falha ao inserir e repetição de coleta.

Esses ensaios compilaram trechos dos métodos C++ desta revisão com adaptadores locais para tipos e eventos do motor, em memória, com AddressSanitizer e UndefinedBehaviorSanitizer. Não houve compilação pelo UnrealBuildTool, teste de cena, integração TCP ou medição de FPS. Os testes Automation incluídos na branch devem ser executados no projeto completo.

## Aplicação e teste no PC do projeto

1. Feche o editor. Faça uma cópia de segurança do projeto completo e dos saves. Use uma cópia de teste separada. Atualize a cópia de publicação com `git fetch origin`.
2. Na cópia de publicação, gere o patch abaixo. Ele inclui apenas o módulo de jogo. Use `--output` do Git para preservar a codificação no PowerShell.
3. Confira o patch com `git apply --check` na cópia de teste. Se houver divergência, compare os arquivos e preserve as mudanças locais. Aplique o patch somente se a verificação for bem-sucedida.

```powershell
$patch = Join-Path $env:TEMP 'aoa-jogabilidade-01.patch'
git diff --binary --output="$patch" af174195b2636ed91b0f42db2fa8a43e92a55fa0 origin/codex/revisao-jogabilidade-01 -- Source/AgeOfAether
if ($LASTEXITCODE -ne 0) { throw 'Falha ao gerar o patch' }
$teste = Read-Host 'Diretório da cópia de teste que contém AgeOfAether.uproject'
if (!(Test-Path (Join-Path $teste 'AgeOfAether.uproject'))) { throw 'Projeto de teste ausente' }
Push-Location -LiteralPath $teste
try {
    git apply --check "$patch"
    if ($LASTEXITCODE -ne 0) { throw 'Divergência local. Compare os arquivos antes de prosseguir.' }
    git apply "$patch"
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao aplicar o patch' }
} finally { Pop-Location }
```

4. Recompile `AgeOfAetherEditor` para Win64 Development. No Session Frontend, execute as suítes `AgeOfAether.Loot`, `AgeOfAether.U09`, `AgeOfAether.U12`, `AgeOfAether.Progression`, `AgeOfAether.Combat` e `AgeOfAether.Network.CharacterMirror`. Confira em particular LOOT11, LOOT12, LOOT13 e XP64Local.
5. No WorldOpen, ataque com F1, selecione outro inimigo com o mouse e use uma habilidade. Confirme que o alvo é mantido em alcance. Teste com uma parede e depois com um item no chão. Só a parede deve impedir o acerto.
6. Confira o saque por F12 e por clique, teste com mochila cheia, espere o respawn e troque de região antes do fim da animação de morte. Verifique se os monstros do mapa anterior foram removidos.
7. Com contas de teste, repita o cenário de sobrescrita da auditoria. Crie um personagem em outra conta e compare os campos de progresso previamente preenchidos no DataServer. Registre separadamente o XP recém-ganho na sessão, cuja sincronização segue pendente.

Não substitua Content, Config, Saved, plugins, scripts, chaves locais ou o diretório de origem pelo repositório de código.
