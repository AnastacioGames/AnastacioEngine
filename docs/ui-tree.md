# UI Tree — guia de uso

Menus e HUD 2D do jogo montados no Node Editor. Funciona no desktop, na Web e no Android.
Plano e histórico técnico: [ui-tree-plan.md](ui-tree-plan.md).

## Começo rápido (template)

1. Node Editor → tipo **UI Tree** → **New**.
2. Painel **UI Tree** (N ou aba na prateleira T): **+ Menu** e/ou **+ HUD**.
   - Menu: telas `Menu` (Jogar, Opções, Sair) e `Opcoes` (Som, Volume, Voltar).
   - HUD: barra e texto de vida (canto de cima) e velocímetro (canto de baixo).
3. **Setup Game Logic**: liga na câmera da cena o Always (pulso) + Python Module
   `range_ui_runtime.main` e cria as propriedades `ui_screen`, `ui_hud`, `som`, `volume`,
   `vida` e `velocidade`. Rodar de novo não duplica nada.
4. Aperte **P**. O Bake é automático ao jogar e ao salvar.

Jogar esconde o menu e liga o HUD; Som e Volume mandam no volume geral do jogo.

## Peças

- **Screen**: Frame marcado como tela (Add → Widgets → Screen). Tem Fade, sons padrão de
  hover/clique, Scale Mode (Stretch ou Keep Aspect) e imagem de fundo só para o editor
  (Capture Camera). **HUD Screen** fica sempre por baixo do menu; com **Camera** preenchida,
  desenha só no viewport daquela câmera (split screen).
- **Widgets**: Button, Toggle, Slider, Panel, Image; HUD: Progress Bar, Label (`{vida:.0f}`),
  Gauge, Minimap, Microphone Meter e Tuner (nota e cents do microfone). Cada widget pode ler
  as propriedades de outro objeto (campo Object). Label e Button aceitam **Translation Key**
  (`locale/translations.csv`), e o Button aceita **Image** com tinta por estado.
- **Minimap** (HUD): imagem do mapa vista de cima cobrindo World Min..Max (X/Y do mundo;
  **Fit to Scene** mede pelos objetos selecionados ou por todas as malhas). Object = jogador
  (seta); marcadores (pontos) = objetos com a propriedade Marker Property (padrão `minimap`)
  ou com o Marker Prefix no nome. Zoom Radius 0 = mapa inteiro parado; maior que 0 segue o
  jogador, e Rotate with Player gira o mapa com ele. Camera Tilt (0-60°) inclina a vista: 0 = de cima;
  maior = de trás do jogador, em perspectiva (estilo GPS 3D), sem redesenhar a cena. Shape: Circle e Square (sempre de lados
  iguais, no meio do widget), Rectangle e Ellipse (ocupam o widget). Border Style: None
  (recorte limpo), Solid (anel de cor, Border/Border Color) ou Soft (degradê de alpha,
  Edge Softness). Marcadores fora da área ficam presos na borda. Não redesenha a cena: só um quad com textura.
  Fora da imagem vale a cor da borda da textura (clamp).
- **Add > Minimap** (3D View, com o jogador selecionado): cria tudo de uma vez — UI Tree
  (ou usa a existente), HUD Screen, nó Minimap seguindo o objeto, foto do mapa e lógica da
  UI com o HUD ligado. Estilos: Radar (círculo que gira), Whole Map (quadrado parado) e
  GPS 3D (retângulo inclinado). Rivais/itens: propriedade de jogo `minimap`.
- **Show on Minimap** (aba Object, painel Minimap): liga o marcador do objeto ativo, sem digitar
  propriedade. **Own Color** dá a cor dele, guardada em `minimap_color` como `#rrggbb`; um script
  pode trocar esse valor durante o jogo. Sem ela vale a cor Markers do nó. O jogador usa a cor Player.
- **Bake Map Image** (painel do nó): foto ortográfica de cima das malhas visíveis, sem o
  jogador e os marcadores, fundo transparente, salva como `<arquivo>_minimap.png` ao lado do
  .range; acerta World Min/Max. Salve o .range antes (senão vai para pasta temporária).
- Só HUD, sem menu: Setup Game Logic já deixa `ui_hud` ligado.
- **Eventos do Button**: On Enter, On Exit, On Over, On Press, On Release, On Click.
  Toggle e Slider têm On Change.
- **Ações**: Print, Send Message, Go To Screen, Change Scene, Quit Game, Play Sound,
  Set/Add/Toggle Property, Run Python (`modulo.funcao(ui)`).
- **Estados**: Enabled If / Selected If (propriedade bool).
- **Âncora**: em Keep Aspect, cada widget segue um dos 9 pontos (painel UI Tree).

## Ordem de desenho (Layer)

Cada widget tem um número **Layer** (painel UI Tree, caixa **Widget**). Número maior fica na frente; negativo vai
para trás. Com o mesmo número vale a ordem automática: painéis, imagens, outros widgets, caixas de diálogo,
controles e botões. Tudo começa em 0, então telas antigas não mudam. Widgets com Layer diferente de 0 mostram o
número na prévia.

**Layers View** (mesmo painel) abre no canto do editor a tela separada em folhas em perspectiva, atualizada em
tempo real; a folha de baixo à direita é a da frente e o widget selecionado fica contornado. Arraste pelo título para
mover e puxe o triângulo do canto superior esquerdo (ou use **View Size**) para mudar o tamanho.

**Layer List** mostra no próprio painel N os widgets da tela, da frente para o fundo, para selecionar e trocar o
número.

- Entre botões e controles sobrepostos, só o da frente recebe o mouse.
- Painel, imagem e texto na frente de um botão cobrem o desenho, mas **não** bloqueiam o clique.
- A Image marcada como **Backdrop** fica sempre atrás.

## Controle pelo jogo

- Propriedade `ui_screen` do dono do script: nome da tela; `""` esconde o menu.
- Propriedade `ui_hud` (bool): mostra/esconde o HUD.
- Com uma Screen de menu aberta por cima do HUD, o clique e as teclas não chegam aos Diálogos do HUD. Na Screen, **Block HUD Input** (padrão ligado) controla isso e **Freeze HUD** faz os Diálogos do HUD pararem de digitar. No objeto, `ui_block_hud` (padrão True) e `ui_freeze_hud` (padrão False) fazem o mesmo.
- Propriedade `ui_nav` (bool, padrão True): False desliga a navegação por setas/controle
  (menu só de mouse, aberto enquanto se dirige). `ui_back` (bool, padrão True): False
  desliga o Esc/Voltar que abre a primeira tela.
- Python: `range_ui_runtime.show("Menu")`, `hide()`, `set_hud(True)`, `get()`.
- Teclado/controle: setas ou analógico mudam o foco, Enter/Espaço/A apertam,
  esquerda/direita mexem o Slider.
- Logic Bricks: atuador Property em `ui_screen`; Send Message + sensor Message.
