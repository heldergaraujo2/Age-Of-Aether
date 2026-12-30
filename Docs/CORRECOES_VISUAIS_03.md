# Revisão 03 do Age of Aether

A base é o commit `9a416893876199240548d381e4d031a28dd31ce2`. O repositório público contém o código. A versão local UECP125, seus ajustes de integração e o diretório Content precisam ser mantidos no computador de desenvolvimento. Os FBX, PNG e o importador estão no pacote privado Aether-Visual03.zip.

## O que mudou

| Área | Achado e correção |
| --- | --- |
| Comerciante | A posição era o índice do produto, com limite de 64. Agora a página de 8 × 8 reserva largura e altura da definição. A prévia e o botão ocupam o retângulo inteiro. A navegação mantém todas as ofertas válidas. |
| Estoque | O valor ilimitado do catálogo era convertido em 1 ou 99. Agora −1 continua ilimitado após a compra e a revenda. Zero indica indisponibilidade e um valor positivo configurado no catálogo continua limitado. O NPC não exibe contadores de estoque. |
| Asa | A seleção e o personagem carregavam Wing02 para todas as asas comuns. Ambos agora consultam o ID da peça. O item 6149 e a asa legada do conjunto de BK usam o perfil 6149. A linha independente aoa.dragon conserva seu próprio rig. |
| Classe | A malha comum continua a animar o esqueleto. Cada perfil fornece torso, cabeça, mãos, pernas e pés, sincronizados por Leader Pose. O corpo de referência pode ficar invisível e continuar a atualizar os ossos. A criação recebe um retrato da classe escolhida. |
| Movimento | A cidade usa repouso e caminhada sem espada, com arma e escudo nas costas. No exterior a asa ativa elevação visual gradual. A cápsula permanece no chão durante essa flutuação. O voo especial de Dragon respeita a zona segura. |
| Magias | O botão direito usa a ação SkillPrimary existente. O lateral primário e o central também acionam a seleção. Ataques priorizam o inimigo sob o cursor, depois o alvo atual ou o mais próximo. As três regras sem dano heal_self, buff_defense e buff_attack podem usar o próprio jogador como alvo. Mantêm-se os limites de classe, recursos, alcance e recarga. |
| Monstros | Definições geradas em tempo de execução podiam substituir todos os clipes por referências vazias. O ator busca um perfil específico, depois a definição e por último os clipes padrão compatíveis. Evita reiniciar o mesmo ciclo a cada atualização e restaura locomoção após ações curtas. Um monstro que não tenha identidade visual própria ainda pode usar o modelo de treino Monster06. |
| Interface | A janela S atualiza as recargas no lugar. A loja X usa cartões com nome, imagem, duração, preço e detalhe, sem refazer toda a página a cada 0,6 s. Usa iniciais quando faltam imagem e modelo. A seleção e os botões usam espaçamento constante. Outros painéis consultam mudanças de estado antes de reconstruir listas. |

## Perfis locais

O importador privado grava `Config/AoaGameData/visual_profiles.json`. Trata-se de um objeto JSON com chaves literais, incluindo os pontos. Os valores são caminhos completos de objetos Unreal no formato `/Game/Pasta/Nome.Nome`. Reinicie o editor depois de alterar o arquivo. Os caminhos carregados dinamicamente precisam entrar no cook.

| Chaves | Tipo |
| --- | --- |
| `class.FE.Helm`, `class.FE.Armor`, `class.FE.Pant`, `class.FE.Glove`, `class.FE.Boot` | Skeletal Mesh de cada peça. Os códigos de classe são DW, DK, FE, MG, DL, SU e RF. |
| `class.FE.portrait` | Texture2D de criação |
| `wing.6149.mesh` e `wing.6149.idle` | Malha e animação compatível. As sete asas do pacote abrangem 6144 até 6150. |
| `action.15` | AnimSequence do esqueleto PlayerHero. Substitui a procura pelo nome numérico. |
| `skill.mu.332` | AnimSequence opcional da habilidade com esse identificador. O clipe não cria a regra de dano ou efeito. |
| `mu.monster.0.mesh` | Skeletal Mesh por índice do monstro. Use o índice do registro de jogo e confira a associação do modelo. |
| `mu.monster.0.idle`, `.walk`, `.attack`, `.attack2`, `.hit`, `.death`, `.skill` | AnimSequence do mesmo esqueleto. Repita o prefixo completo em cada chave. |
| `cash.6149.icon` | Texture2D para um item da loja X sem prévia 3D disponível. |

A pasta privada usa as peças Class01, Class02, Class03 e Class04 do cliente fornecido em DK, DW, FE e MG. DL, SU e RF usam provisoriamente Class202, Class203 e Class201. São variantes disponíveis no acervo convertido. A identidade visual definitiva dessas três classes ainda precisa ser conferida no projeto completo. Verifique todos os ossos ponderados e suas transformações. O teste de nomes comuns em C++ rejeita rigs muito diferentes e não garante o alinhamento de cada vértice.

## Conferência de animações

Execute `python Tools/Validacao03/mapa_animacoes.py` na raiz do projeto completo. O CSV em `Saved/Visual03/MapaAnimacoes.csv` separa os 18 nomes remapeados das 284 posições numéricas consultáveis no projeto. Também lista outros arquivos com padrões de animação e perfis explícitos. Uma linha presente indica somente que o arquivo existe.

| Situação | Candidatos usados |
| --- | --- |
| Neutro em repouso | PlayerHero_Act000 ou 001 para FE e SU |
| Andar ereto | 015 ou 016 para FE e SU |
| Correr sem arma | 025 |
| Asa em repouso ou movimento | 011 e 034, configuráveis por wing_hover em runtime.json |
| Espada | Os clipes remapeados Act00, Act01 e Act06 correspondem no projeto a 4, 17 e 26 |
| Ataque, impacto e morte | Act02, Act04 e Act05 correspondem a 39, 141 e 231 |
| Magia | Perfil por ID, depois os candidatos de PickSkillAnim por tipo e classe |
| Monster06 | 00 repouso, 02 andar, 03 e 04 atacar, 05 impacto, 06 morte |

A numeração segue convenções do projeto e inclui candidatos que exigem inspeção visual. Se faltar uma ação compatível, o personagem pode voltar ao clipe legado de espada. Em especial, Act01 e Act001 são arquivos diferentes. Substitua os clipes faltantes por sequências verificadas no acervo local. A armadura especial SK_Dragon usa seu próprio conjunto de animações retargetadas. O valor legado zero em hover_z_cm passa a usar 38 cm. Para desativar use enabled=false em wing_hover.

A [orientação da Webzen](https://muonline.webzen.com/pt/gameinfo/guide/detail/28) descreve a escolha de habilidades. Uma [referência técnica independente](https://deepwiki.com/bernatvadell/muonline/3.5-animation-system) descreve a postura na área segura. A [documentação independente sobre monstros](https://github.com/rijuma/openmu-client/blob/main/docs/monster-data.md) explica variações por modelo. Essas fontes não confirmam a numeração dos arquivos locais.

## Testes

- `python Tools/Validacao03/test_grade.py` compila o posicionador C++ real e verifica limites e sobreposição. As 25 lojas listam 625 referências. Foram verificadas 624 ofertas com dimensões conhecidas. A referência 6822 de Hanzo não consta em items.json e permanece de fora, como no carregador do jogo. Confirme o cadastro antes de incluí-la.
- O mesmo teste verifica mais 100 mil retângulos aleatórios. A grade base de Hanzo exigiu duas páginas antes dos extras locais. Cinco testes do configurador passaram. Um ensaio isolado de combate, coleta e respawn passou sem o motor.
- Adicionado `AgeOfAether.Economy.UnlimitedTrade` para quatro ciclos de compra e revenda no Unreal. As verificações de ofertas limitadas por configuração continuam separadas.
- A validação de FBX no Blender reabriu 42 arquivos com rig, pesos e UV e mediu deslocamento de vértices nas sete asas. A lógica do importador foi testada com objetos simulados. Faltam execução no Unreal, Automation, PIE, cook e teste do executável. O roteiro está em AGENTE_UECP125_03.txt.
