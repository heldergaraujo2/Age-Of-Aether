# AETHER  /  O chamado do eclipse

## Abrir a versão 2

Extraia o ZIP e abra **Previa/Astrario.html** no Chrome ou Edge com WebGL 2. O arquivo contém cenário, animações, personagens e texturas. Funciona offline.

1. Clique no corpo, na placa com o nome ou no selo de um dos cinco guerreiros.
2. A câmera se aproxima enquanto o pedestal avança. O guerreiro faz uma saudação, ergue a arma, apresenta o escudo e abre as asas. Depois assume uma pose de guarda.
3. Arraste para girar. Use a lupa ou a roda do mouse para ver a armadura. Escolha outro selo ou clique em **Ver todos** para voltar.
4. **Conectar** dispara a preparação do salto, o giro, a batida de asas e a travessia do portal. A prévia termina com o nome e o destino do herói. No Unreal, o evento OnEnterWorld entrega o personagem escolhido ao seu código.

No HTML, o contador no canto superior direito permite testar de uma a cinco vagas ocupadas. O botão **Selecionar** aproxima o herói destacado. A tecla H oculta ou restaura a interface. As teclas 1 a 5 escolhem a vaga, Enter confirma, Z amplia e Esc volta à formação. Na Unreal também há Backspace e os botões de voltar e confirmar do controle.

### Personagens de demonstração

| Vaga | Nome | Arma | Destino |
| --- | --- | --- | --- |
| I | Vaelorn | Espada do Sol | Lorencia |
| II | Iskhar | Machado de Gelo | Devias |
| III | Nyxar | Lâmina do Véu | Lost Tower |
| IV | Erynd | Lança da Aurora | Noria |
| V | Auron | Montante Real | Icarus |

O elenco usa cinco variações da armadura e das asas Dragon fornecidas no projeto. Criei cinco armas e cinco escudos com silhuetas próprias. Os nomes, níveis e destinos servem para demonstração. Para mostrar as classes, equipamentos e animações reais da conta, use PreviewClass por vaga.

### Arquivos editáveis

- **Editavel/Astrario.blend** abre no Blender 4.3 ou posterior. A cena conserva os cinco pares de esqueletos, as armas, a câmera e o palco. Use a barra de espaço para reproduzir a sequência da primeira vaga. Para conferir o fogo, use a visualização renderizada em Cycles ou F12. Há marcadores de formação, apresentação, conexão e portal.
- **Editavel/Astrario.glb** contém a cena animada com os pedestais livres para os seus personagens. O GLB mostra um quadro do fogo. O HTML, o Blender e o plugin da Unreal animam as texturas. O GLB é uma via alternativa de importação da geometria, sem HUD, personagens ou lógica da conta.
- **AetherEclipse** contém projeto e plugin em código-fonte. A geometria vem do arquivo Chamber.bin. Editar o GLB ou o Blender não altera esse binário automaticamente.

## Projeto UE5 para Windows

1. Extraia o pacote em uma pasta gravável. Use uma instalação da Unreal Engine 5 com compilador C++ para jogos. O código foi preparado para a API da UE 5.5/5.6. Ajustes podem ser necessários em outras versões.
2. Clique com o botão direito em `AetherEclipse.uproject` e associe a versão instalada pelo menu **Switch Unreal Engine version**. Gere os arquivos do projeto e compile **AetherEclipseEditor**, configuração **Development Editor**, **Win64**. O atalho opcional `Compilar.cmd` aceita a pasta da instalação da UE como argumento.
3. Abra o projeto. O plugin usa Python **apenas no editor** para importar texturas e criar materiais em `/Astrarium/Generated`. O script de inicialização tenta fazer isso quando o registro de assets termina de carregar. Aguarde **ASTRARIO PRONTO** no Output Log e o fim da compilação dos shaders.
4. Se a mensagem não aparecer, confira os plugins **Python Editor Script Plugin**, **Editor Scripting Utilities** e **Procedural Mesh Component**. Reinicie e execute pelo menu de scripts Python do editor o arquivo `Plugins/Astrarium/Content/Python/make_astrarium.py`. O instalador preserva assets já existentes. Confira o primeiro erro do Output Log se a geração for interrompida.
5. Use **Play** em **New Editor Window** ou **Standalone**. O mapa Entry inicia vazio. A sala e o HUD são criados em tempo de execução. O editor em repouso não mostra a montagem.

O pacote traz código-fonte, texturas e dados de malha. A instalação gera os arquivos nativos na sua versão da engine. A compilação, a execução em PIE e o empacotamento ainda precisam de validação numa instalação do Unreal Editor.

## Integrar ao seu game

Use uma cópia do projeto para a primeira integração. Copie somente `AetherEclipse/Plugins/Astrarium` para a pasta `Plugins` do projeto C++ de destino. Habilite o plugin e os três componentes do passo 4. Recompile o alvo Editor. No projeto do jogo, aplique o GameMode **AstrariumGameMode** somente ao mapa de seleção em **World Settings**. Mantenha o GameMode de combate nos demais mapas. Use um mapa vazio, sem luzes ou pós-processamento externos.

Para configurar os eventos em Blueprint, crie uma subclasse de **AstrariumStage** e coloque uma instância na origem da sala. O HUD procura uma instância existente antes de criar a demonstração. Desative **Use Demo When Empty**. No BeginPlay do Blueprint, vincule os eventos e carregue a lista local do jogador autenticado. Se a lista chegar durante BeginPlay, consulte **Selected Seat** após a montagem ou envie os dados depois que **Ready** ficar verdadeiro.

| API do palco | Integração |
| --- | --- |
| Set Roster | Envie até cinco estruturas **Aether Seat** na ordem das vagas. CharacterId vazio representa vaga livre. Uma nova lista cancela a transição atual e seleciona o primeiro ocupado. |
| CharacterId, DisplayName, Archetype, Level, Region | ID estável da conta e textos exibidos na seleção. O índice é baseado em zero. |
| PreviewClass | Classe do Actor visual por vaga, com a malha, as armas, as asas e o Anim Blueprint do jogador. Use orientação +X com pés na origem. Ajuste ModelOffset se necessário. Se a classe estiver vazia, o plugin usa o conjunto Dragon daquela posição. |
| OnPreviewPhase | Recebe índice, ator visual e fase. Associe Idle ao repouso, Showcase à saudação e à abertura das asas, e Depart ao preparo e ao voo. O ator é nulo para o modelo integrado, que já vem animado. |
| OnSelected | Atualize a ficha do personagem escolhido. |
| OnCreateCharacter | Abra o criador quando uma vaga estiver livre. Após a confirmação do servidor, envie a nova lista por SetRoster. |
| OnEnterWorld | Recebe índice e ID no fim da travessia. Vincule ao código de acesso do seu jogo. O exemplo sem conexão retorna à formação. |
| ReturnToRoster, SelectSeat, Confirm, RotatePreview, SetInspection | Use estas funções em seu UMG ou Enhanced Input. Desative EnableInputPolling e ShowOverlay se usar controles próprios. |

### Sincronização com o jogo

O palco controla a posição, o giro, a escala e a câmera. Em PreviewClass, use clipes locais sem root motion para evitar deslocamento duplo. O clipe de saudação dura 2,8 segundos e termina em guarda. Se o jogador confirmar cedo, a partida aguarda o término da saudação. Na fase Depart, inicie o preparo no instante zero. Tire os pés do chão em 0,43 s, complete o giro por volta de 1,40 s e voe até cruzar o plano do portal em aproximadamente 2,54 s. A transição termina em 3,44 s. A viagem para o mapa real deve esperar a autorização do servidor.

O exemplo não autentica a conta e não envia dados pela rede. Mantenha seu fluxo de login. Para trocar a câmera pelo seu PlayerController, desligue OwnCamera e assuma o controle da transição. A lista real pode conter espaços vazios, identificados por CharacterId em branco. Desative UseDemoWhenEmpty ao receber dados da conta.
 
**Empacotamento** — Inclua `/Astrarium/Generated` em **Additional Asset Directories to Cook** e o mapa do lobby em **Maps to Cook**. O projeto de demonstração já traz essas entradas no DefaultGame.ini. O módulo declara `Resources/Chamber.bin` como dependência UFS. Confira um pacote Development em outra pasta, com as texturas e materiais gerados. Preserve os caminhos e o arquivo binário ao copiar o plugin.

## Modelo e procedência

O manifesto `Origem-BMD.json` liga cada modelo ao blob Git do repositório fornecido e aos nomes das texturas. Foram convertidos sete BMD v10 de Object1 do X201, com 95 colocações no cenário. Os dois anjos laterais vêm de StoneStatue03. StoneStatue01, StoneStatue02 e SteelStatue01 formam a estrutura de pedra e os suportes. StoneMuWall01, Stone03 e Candle01 compõem as muralhas, os fragmentos e os castiçais. Os materiais receberam novas respostas de luz. O astrolábio, o eclipse, os selos, as torres, as órbitas e o desenho do palco foram criados para esta seleção.

O fogo dos braseiros usa duas texturas animadas de 64 quadros do acervo Babylon.js Assets. As seis camadas, três por braseiro, têm velocidades, ângulos e tempos iniciais próprios. A máscara de opacidade define as cores da borda e do centro. Os controles TileX e TileY selecionam o quadro no material aditivo da UE. Mantenha os créditos em Creditos/FOGO.md e a licença que acompanha o efeito.

## Validação e limites

- O vídeo foi renderizado com os shaders da prévia e um percurso de câmera programado. Os materiais, a interpolação do fogo, a iluminação e a fonte do HUD podem mudar no Unreal.
- Foram verificados os 95 posicionamentos de sete BMD, os índices, pesos, matrizes de animação, intervalos de dados e encaixes das armas. O arquivo binário usa 430 poses de 30 Hz. As matrizes são interpoladas na reprodução.
- A lógica de seleção, zoom, retorno e entrada foi testada em JavaScript com DOM simulado. A renderização gráfica foi testada em OpenGL ES. Ainda falta o teste em um navegador de desktop real.
- A cena Blender foi reaberta e renderizada em três pontos da linha do tempo. As texturas estão incorporadas.
- O máximo teórico da demonstração com todos os efeitos é de 435.938 triângulos antes da ocultação. Os cinco heróis são locais ao lobby. O exemplo C++ deforma a armadura de demonstração na CPU. Para produção, prefira as Skeletal Mesh e os níveis de detalhe dos atores reais do seu jogo. Faça o perfil no hardware de destino.
- Preserve Chamber.bin, Chamber.json e StageData.inl como conjunto. Esta versão mantém os nomes de módulo e plugin da anterior. Abra em uma pasta separada e use uma versão do plugin por projeto.

