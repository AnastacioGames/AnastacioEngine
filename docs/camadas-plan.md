# Plano: vistas em camadas

Abrir em folhas o que o motor monta escondido, no editor e no jogo. Base: a **Layers View** do UI Tree
(`range_ui_tree.py`, `_draw_layers_view`), com separação Diagonal, Horizontal ou Vertical.

Estado em 2026-12-14: fases 0, 0b, 1, 2, 3 e 4 feitas e aceitas; fase 5 (5a e 5c) feita e aceita; 5b e 5d em aberto.

## Regras para os cinco

- Cada vista tem liga/desliga próprio e nasce **desligada**.
- Desligada, custa no máximo um teste por frame: nenhum buffer, cópia ou consulta de GPU.
- Todas usam o mesmo controle: separação, distância entre folhas, tamanho e folha isolada.
- Dentro da vista, cada folha pode ser ocultada (olho) ou isolada.
- Ligar uma vista nunca altera o arquivo do jogo nem a ordem de desenho, salvo edição explícita.
- Textos novos entram nas traduções (en, pt_BR, es, ru).

Onde ligar: um popover **Layers** no header do editor correspondente (UI Tree, 3D View, Logic Tree). No
jogo, uma caixa no overlay de debug.

## Fases

### 0. Extração mínima
Tirar de `range_ui_tree.py` para `range_layers_view.py` só o que a UI já usa: projeção das folhas,
direções, rótulos, arraste e redimensionamento. Seleção, clique em folha inclinada e geometria por região
só são generalizados quando um segundo cliente pedir.

**Aceite:** a Layers View da UI igual à de hoje nas três direções.

### 0b. Tempos do frame no jogo (antigo 5a)
Vem cedo porque testa a maior incógnita: ler o `KX_EngineProfiler`, que hoje só grava em arquivo. Painel com
as etapas já marcadas (`render.shadows`, `render.probes`, `render.sky`, `render.cameras`, `render.filters`,
`render.present`), em CPU e GPU. Tempo de GPU é assíncrono e depende de timer query: sem suporte, mostrar só
CPU e avisar.

**Aceite:** tempos batem com o `range_profile.txt`; desligado, sem diferença mensurável de FPS.

### 1. UI em 3D orbitável (editor)
- Girar a pilha com o mouse (botão do meio sobre a vista).
- Arrastar uma folha para frente ou para trás altera o `layer` dos widgets dela (com Undo).
- Clicar no widget dentro da folha inclinada seleciona o nó.
- Passar o mouse destaca a folha.

**Risco:** a chave de ordem é `(backdrop, layer, tipo)` (`draw_order` em `range_ui_draw.py`): o `layer`
ordena entre tipos, o tipo só desempata na mesma camada e o Backdrop fica sempre no fundo. O arraste
precisa respeitar isso e definir o desempate entre widgets com a mesma chave.
**Aceite:** reordenar pela vista, rodar com P e ver a mesma ordem.

### 2. Cena explodida por sistema (3D View)
Folhas: visual, colisão, occluders, probes, HLOD/impostores e luzes. No editor, desenhadas sobre a 3D View,
deslocadas na vertical ou na horizontal, sem mover objetos de verdade.

**Risco:** cena grande fica pesada no desenho imediato. Começar por caixas e arestas, com limite de objetos e
a opção "só selecionados".
**Aceite:** um occluder ou colisão errados numa cena de teste ficam visíveis na folha.

### 3. Logic Tree em camadas
Folhas Sensors, Controllers e Actuators, com os fios atravessando. Durante o jogo, o sinal acende com o
`debug_intensity` que o Highlight Active já lê.

É uma indicação visual, não um rastreamento: junta os objetos que usam a árvore e deduz os nós do meio
pelos vizinhos.

**Aceite:** com a cena rodando, acende o mesmo que o Highlight Active.

### 4. UI com profundidade no jogo (runtime)
Opção por Screen: **Depth** (intensidade), seguindo o mouse, e **entrada em camadas** na transição. O mesmo
deslocamento vale para desenho, sobreposição, hover, clique, arraste de slider e foco por teclado e controle.
**Giroscópio** é uma etapa separada, depois de conferir o que cada plataforma entrega.

**Risco:** Web e Android (custo de estado GL e sensor). Registrar limites em `platform_limits.py`.
**Aceite:** menu com paralaxe no desktop, botões clicáveis na posição deslocada, depois Web e celular.

### 5. Raio-X do frame (runtime)
Os tempos já saem da fase 0b. Aqui vêm as imagens.

- **5a. Inventário:** definir o que cada miniatura representa. Sombras e probes não são etapas sucessivas da
  cor final, e câmeras, cenas, filtros e overlays se repetem ou se intercalam.
- **5b. Mais marcas:** dividir `render.cameras` (opacos, transparentes, SSGI, névoa, UI).
- **5c. Imagens:** copiar a cor nas etapas escolhidas e mostrar as folhas em perspectiva.
- **5d. Desligar etapa:** só as que podem ser puladas sem quebrar o quadro; nem toda folha terá a opção.

**Riscos:** MSAA exige resolver o buffer antes de copiar; as cópias distorcem o tempo medido (medir com as
imagens desligadas); TAAU desenha cenas em resoluções diferentes.
**Aceite:** as folhas conferem com o quadro final; desligado, sem diferença mensurável de FPS.

## Ordem e tamanho

| Ordem | Fase | Tamanho | C++ |
|---|---|---|---|
| 1 | 0. Extração mínima | pequeno | não |
| 2 | 0b. Tempos do frame | pequeno a médio | sim |
| 3 | 1. UI orbitável | médio | não |
| 4 | 3. Logic Tree | médio | não |
| 5 | 2. Cena explodida | médio a grande | não, a princípio |
| 6 | 4. UI com profundidade | médio | não |
| 7 | 5. Raio-X em imagens | grande | sim |

Cada fase termina com teste, aceite visual e commit próprio antes da seguinte.
