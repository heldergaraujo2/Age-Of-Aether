# Configurador do Age of Aether

Edite as tabelas do seu projeto com o Bloco de Notas. O configurador é local, usa Python 3.9 ou mais recente e não precisa de bibliotecas externas.

## Antes da primeira alteração

1. Feche o jogo e o editor. Trabalhe em uma cópia do projeto completo com seus próprios assets.
2. Se você usa a pasta de publicação, aplique as mudanças de código da branch `codex/auditoria-config-itens-02` ao projeto local e inclua `Tools/Configurador` ao lado da pasta `Source`. Preserve `Content`, `Saved`, plugins, chaves, scripts, `DefaultEngine.ini` e os JSON locais. Compile o módulo de jogo e o editor no Unreal. A branch inclui a revisão de jogabilidade anterior.
3. Abra `Tools/Configurador/Abrir.cmd` e escolha **1**. Na base publicada, a exportação gera 94 arquivos TXT em `Saved/Configurador/Edicao`. No seu PC o número pode variar. Cada nova exportação guarda a pasta de edição anterior com data e hora.
4. Edite os TXT em UTF-8. Use a sintaxe JSON, com aspas duplas, ponto decimal, sem comentários e sem vírgula após o último campo. O jogo lê os JSON em `Config/AoaGameData`. Os TXT são cópias de trabalho.
5. Rode **2** para validar. Leia os avisos. Rode **3** para validar novamente e aplicar somente as tabelas alteradas. O configurador compara a versão original para evitar gravar por cima de alterações recentes. Depois de aplicar, exporte novamente antes do próximo ciclo.
6. Reabra o editor e teste. Para desfazer a última aplicação compatível use **4** com o jogo fechado. A opção **5** verifica as principais referências da configuração ativa.

Cada gravação substitui um arquivo por vez. Uma exceção durante a aplicação tenta reverter os arquivos já trocados. Em caso de queda de energia, confira `Saved/Configurador/Backup-*`. Não copie o arquivo de controle `_apos.json` para a pasta Config. O configurador não toca em `Saved/AoaSaves`. Mantenha as exportações, backups e os arquivos de servidor locais fora do Git público.

## Onde editar

| Arquivo em Edicao | O que controla |
| --- | --- |
| Itens/00_Espadas.txt até 15_Livros.txt | Uma lista de itens por seção. Índice livre, nome, tamanho, requisitos, estatísticas e referências visuais. |
| Lojas/000.txt até 024.txt | Um arquivo por loja. O nome do vendedor está no campo name. A ordem de items define os slots do protocolo. |
| Dados/shop_npcs.txt | Associação entre shopId e monsterClass. O NPC precisa existir e estar posicionado no mundo. |
| Chaos/receita_*.txt | Receitas, ingredientes, custo, resultados, níveis e pesos. |
| Regras/chaos_mix.txt | rates, rate_multiplier, vip_tier e consumo de ingredientes ou Zen na falha. |
| Regras/item_enhance.txt | overrides, multiplicador, VIP e tratamento de falha. |
| Dados/item_enhance.txt | Limites de nível, opções e custos de melhoria. |
| Dados/server.txt | Ganho de pontos, taxas por classe e configurações do servidor local. |
| Regras/events.txt, Dados/arenas.txt, Dados/event_bags.txt | Agenda, rotação, arenas e recompensas. |
| Dados/monsters.txt, Dados/spawns.txt, Dados/gates.txt | Definições, grupos de aparecimento e portais. |
| Dados/skills.txt, Dados/skill_effects.txt, Dados/master_skill_tree.txt, Regras/master_tree.txt | Habilidades, efeitos e árvore Master. |
| Regras/warehouse.txt, Regras/expanded_inventory.txt | Opções de baú e expansão que já possuem leitor no jogo. |
| Dados/item_visuals.txt | Surge se o arquivo item_visuals.json já existir, por exemplo após importar os GLB. |

Os demais arquivos de Dados e Regras reproduzem as tabelas e os blocos disponíveis localmente. Ao editar arquivos genéricos, preserve a estrutura e os nomes de campos da base. Não crie campos arbitrários esperando que o jogo passe a executá-los. Fora das tabelas principais, a verificação cobre a sintaxe e a estrutura de topo. Há parâmetros legados sem leitor C++ e sistemas ainda incompletos. Não altere dados de transporte para ajustar uma receita.

## Exemplo completo de uma arma

Os arquivos [Exemplos](../Tools/Configurador/Exemplos) contêm valores de teste. Nenhuma economia do jogo foi recalibrada automaticamente.

1. Abra [Itens.txt](../Tools/Configurador/Exemplos/Itens.txt) e copie **o objeto entre chaves** para o fim da lista de `Itens/00_Espadas.txt`. Separe o objeto anterior com vírgula. O índice 499 está livre na publicação auditada. Se estiver ocupado no seu projeto, use um índice livre de 0 a 511 e atualize todas as referências.
2. O ID é calculado por `seção × 512 + index`. Na seção 0, índice 499 vira ID 499. Na seção 7 o mesmo índice vira 4083. Para um set, cadastre cada peça nas seções 7 a 11 e confira os slots e requisitos. Não reutilize um ID que já esteja em um save. O configurador bloqueia a remoção de IDs existentes.
3. O registro de itens usa `attack`, `defenseBonus`, `hpBonus`, `manaBonus` para substituir valores calculados. `maxStack` de 1 a 255 só vale para itens não equipáveis. A lista `classes` sozinha não garante bloqueio em todos os fluxos. Para uma peça real, copie os demais campos de uma peça compatível e revise as permissões no servidor.
4. Abra [Loja.txt](../Tools/Configurador/Exemplos/Loja.txt). Copie o objeto para dentro de `items` em `Lojas/000.txt`. O programa calcula section, type e as contagens. `price` maior que zero substitui o preço de compra antes do imposto. Omita para cálculo automático. `sellPrice` zero impede a venda de volta e `stock` zero encerra a oferta. Omita ambos para manter os padrões. Use preço de revenda abaixo do menor custo de compra em todas as lojas para evitar lucro circular.
5. Para desativar o conjunto promocional Dragon por 1 Zen, adicione `"includeDragon": false` na raiz das lojas 0, 8 e 9, fora da lista items. A oferta anterior continua ativa por padrão. O estoque explícito do GameServer é compartilhado por loja e slot enquanto o mundo estiver carregado. O comerciante local mantém sua própria contagem. Nenhum desses estoques é permanente. Em uma loja local use uma variante por ID.
6. Copie [receita_aurora.txt](../Tools/Configurador/Exemplos/receita_aurora.txt) para a pasta Chaos. Cada receita nova recebe um ID único, sem espaços. Agrupe unidades do mesmo ingrediente em quantity. Para esse exemplo, mantenha espaço para uma arma de 1 × 3. A interface exibe até seis linhas de ingredientes ao mesmo tempo e a caixa precisa comportar as peças.
7. Use [Taxas.txt](../Tools/Configurador/Exemplos/Taxas.txt) como referência. Copie só as chaves de `rates` para o objeto `rates` de `Regras/chaos_mix.txt`. Faça o mesmo com `overrides` em `Regras/item_enhance.txt`. Preserve os demais campos. Valide e aplique.

A chance de sucesso da receita começa em fallbackRate. Uma taxa de servidor válida para rateKey e VIP tem precedência. Em seguida entram os ajustes de rates, com prioridade para o ID da receita sobre rateKey. O multiplicador é aplicado por último e a taxa final fica entre 0 e 100. Em caso de sucesso sai **um** dos resultados, com probabilidade proporcional a weight. Com 60% de sucesso e pesos 80 e 20, cada tentativa tem 48% de chance da arma +3, 12% da arma +5 e 40% de falha. Em caso de falha por falta de espaço na entrega, o rascunho de consumo é descartado.

## Melhorias e classes

- `SoulSuccessRate` é a taxa da Soul. `AddLuckSuccessRate1` é o bônus de Luck nessa operação. `PlusItemLevelMixRate1` a `PlusItemLevelMixRate6` correspondem a +10 até +15, na ordem. `AddLuckSuccessRate2` é o bônus para a mistura de melhoria. Bless e Soul seguem seus limites próprios. Confira os tetos em Dados/item_enhance.txt.
- Em Dados/server.txt, abra `game_server → common → sections → GameServerInfo`. Edite `DWLevelUpPoint`, `DKLevelUpPoint`, `FELevelUpPoint`, `MGLevelUpPoint`, `DLLevelUpPoint`, `SULevelUpPoint` e `RFLevelUpPoint`. Use os mesmos tipos da tabela. Para todos ganharem cinco, defina as sete chaves como `"5"`. O orçamento é retroativo e vale (nível − 1) × pontos por nível. Reduzir abaixo do total já distribuído pode impedir o carregamento de um save local. Mantenha backup.
- Em `game_server → character → sections → GameServerInfo`, ajuste `DKDamageRatePvM` para monstros ou `DKDamageRatePvP` para jogadores, substituindo DK pelo código da classe. O valor 100 mantém o dano, 85 diminui em 15% e 0 desativa o dano direto dessa via. O limite é 1000. A escala entra antes de crítico e defesa. Efeitos periódicos e habilidades customizadas precisam de conferência separada.

## Modelos 3D

Em cada item, `mesh` recebe o caminho de objeto Unreal obtido no Content Browser, no formato `/Game/Pasta/SM_Espada.SM_Espada`. Não use caminho de disco. `appearanceMesh` é o modelo usado para equipar, que pode exigir outro esqueleto e encaixe. `icon` é a textura de reserva. O campo mesh do item prevalece sobre a tabela item_visuals. Use malha real no chão e na prévia, com uma imagem de reserva para os itens sem modelo. O material de interface esperado é `/Game/AgeOfAether/UI/Materials/M_AOA_UI_ItemPreview.M_AOA_UI_ItemPreview`. Confirme sua presença e inclua os assets referenciados por strings no cook.

O importador privado tem instruções próprias. Execute-o antes da exportação de TXT para não invalidar a versão em edição. Reinicie o editor depois de mudar o registro de itens. A prévia usa o cache do projeto e uma captura dinâmica durante o foco do mouse.

## Linha de comando

A partir da raiz do projeto, use um destes comandos por vez.

```powershell
py -3 Tools/Configurador/gerenciar.py exportar
py -3 Tools/Configurador/gerenciar.py validar
py -3 Tools/Configurador/gerenciar.py aplicar
py -3 Tools/Configurador/gerenciar.py restaurar
py -3 Tools/Configurador/gerenciar.py auditar
py -3 -B Tools/Configurador/test_gerenciar.py
py -3 -B Tools/Configurador/inventario.py
```

Os testes automatizados usam cópias temporárias da configuração publicada. O último comando regenera os dois relatórios CSV na pasta Docs.
