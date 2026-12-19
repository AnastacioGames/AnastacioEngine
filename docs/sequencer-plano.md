# Plano: Video Sequencer prático para pessoas e para IA

2026-12-19. Base: leitura do código no commit `b1aedccc4`, uso com o clipe `do-outro-lado-do-espelho` (54 imagens PNG, 66 textos, 1 música, 9720 frames) e revisão do Codex (leitura estática).

## 1. O que "prático" quer dizer aqui

Um roteiro de tarefas serve de medida. Uma pessoa e uma IA devem conseguir, sem escrever script:

1. Importar 50 imagens e distribuí-las pela música.
2. Ajustar cada corte no ritmo, sem criar buraco nem sobreposição sem querer.
3. Colocar a letra como legenda e posicioná-la olhando o preview.
4. Aplicar fade e transição vendo o resultado.
5. Exportar o vídeo final.

## 2. O que existe hoje

- Regiões: timeline, preview e painel lateral (N).
- Edição já pronta nos operadores: corte, slip, swap, inserir e remover buraco, snap, duplicar, meta strips, mudo/trava, proxies.
- Arraste: transform genérico (`TRANSFORM_OT_seq_slide`). Snap **só com Ctrl** e só para bordas de strips (`transform_snap.c:1466`). Ao soltar sobre outra strip, o fim do transform resolve mudando canal ou deslocando no tempo (`transform_conversions.c:5294`).
- Importação: os operadores de adicionar já aceitam vários arquivos (`sequencer_add.c:554`). Várias imagens viram uma sequência numa strip só. **Soltar** aceita um arquivo por vez (`wm_window.c`) e só em área vazia da timeline.
- Preview: modos de scopes, áreas seguras, backdrop, controles de reprodução e zoom. **Não dá para selecionar nem mover strip** nele.
- Botões dentro das regiões: painel e cabeçalho têm; **timeline e preview não** (sem `ED_KEYMAP_UI`).
- Transformação de strip: deslocamento inteiro em X/Y e crop. **Sem escala nem rotação** (só com o efeito Transform).
- Efeitos: cerca de 26 modos de mistura mais Cross, Wipe, Glow, Transform, Speed, Multicam, Adjustment, Blur, Color e Text. Efeitos têm "Default fade"; há crossfade de áudio. Falta alça simples de entrada/saída numa strip comum, galeria e prévia.
- Timeline: nome e forma de onda. **Sem miniaturas**.
- Texto: fonte, tamanho, posição, quebra, sombra e alinhamento pelo painel. Exporta `.srt`, **não importa**.
- Desempenho: preview a 30 FPS neste clipe, com cache e prefetch de imagem parada. Filmes e strips de cena não têm prefetch.
- IA: o add-on `anastacio_controle_ia` dá acesso genérico a propriedades, operadores (`EXEC_DEFAULT`, região principal), captura da janela e Python (quando liberado). **Não há** representação da timeline, contrato de edição nem pedido de um frame do vídeo.

## 3. Lacunas

### A. Arraste e edição na timeline
- Snap magnético ligado por padrão (Ctrl inverte): bordas, playhead, marcadores, início e fim; linha-guia e limite em pixels.
- Escolha ao soltar sobre outra strip: inserir, sobrescrever ou canal livre, com sombra mostrando onde vai cair.
- Ripple ao apagar e aparar.
- Alças maiores, cursor muda ao passar, arrastar sem selecionar antes, balão com tempo e duração, lâmina.
- Regras definidas para meta strips, efeitos com entradas, strips travadas ou mudas, áudio ligado ao vídeo, seleção múltipla, animação e marcadores; o que é inclusivo ou exclusivo em frames.

### B. Manipulação direta no preview
- Clicar seleciona, arrastar move (texto ou imagem), alças para tamanho, escala e crop, duplo clique edita o texto.
- Guias de centro, terços e área segura com snap.
- Definir o que é "strip clicada" com transparência, blend, efeitos, metas e sobreposição; um retângulo não basta em todos os casos.
- Escala por strip: **primeiro um protótipo usando o efeito Transform** para medir os limites; só depois decidir por campo novo no DNA.

### C. Botões flutuantes
- Timeline: selecionar, lâmina, snap, ripple, adicionar.
- Sobre a strip selecionada: cortar, duplicar, apagar, mudo, fade, trocar arquivo.
- Preview: tocar/parar, resolução, guias, ajustar à tela.
- Ponto de partida: os HUDs da 3D View (`view3d_draw_camera_hud`). Eles não provam que funciona sobre View2D: falta resolver coordenadas da região contra as da timeline, ordem dos handlers e hit-test, DPI, zoom, popovers e a convivência com o transform modal.

### D. Efeitos, transições e prévia
- Fade de entrada e saída arrastando o canto da strip.
- Transição entre duas vizinhas com um botão.
- Movimento lento em imagem parada (zoom e deslocamento) em um clique.
- Galeria com miniatura do frame atual; estilos de legenda; miniaturas na timeline. Todas com limite de memória, cancelamento, invalidação e orçamento por redesenho.

### E. Fluxo de criação
- Importar várias imagens como strips separadas, em sequência ou nos marcadores.
- Soltar vários arquivos; soltar sobre uma strip troca a mídia.
- Marcar batidas tocando a música e encaixar cortes nelas.
- Importar `.srt` (codificação, tempos, FPS fracionário, várias linhas, sobreposição, estilo).
- "Exportar vídeo" com predefinições, progresso, cancelar e destino. Preview e exportação precisam concordar em resolução, cor, alpha, aspecto e sincronia.

### F. Base e robustez
- **Corrida no prefetch (corrigida na fase 0).** A thread lia a strip enquanto o play continua e só é esperada quando uma strip é liberada. Se uma propriedade mudar nesse intervalo, a thread pode guardar no cache a imagem antiga depois da invalidação, e o preview mostra o valor velho até a próxima invalidação. Também há leitura de campos que a outra thread está alterando. Visto no código, não reproduzido.
- **Cache de imagem parada é desligado em toda a cena se ela tiver Action ou NLA**, de qualquer objeto (`seq_still_cacheable`). O cache por frame continua, mas o ganho principal some. Precisa olhar as dependências da própria strip (caminhos RNA, drivers, NLA) e, na dúvida, não reaproveitar.
- Drivers não entram nesse teste. Na exportação um driver saiu correto; no preview não foi testado.
- Não há testes dos caminhos de cache, edição e composição do Sequencer (existe só um teste de FFmpeg que cria strips de filme).
- Tempo de exportação nunca foi medido com codificador e áudio.

### G. Uso por IA
- Ações com parâmetros explícitos, sem exigir seleção nem região ativa. A UI e a IA usam a mesma lógica.
- **Identidade:** o nome da strip muda e se repete entre metas. Usar identificador estável ou caminho sem ambiguidade, apelidos para strips criadas no mesmo lote, e um número de revisão da timeline para recusar pedido feito sobre estado antigo.
- **Lote:** validar antes não garante sucesso. Precisa desfazer em falha no meio, tratar operador `CANCELLED` e mídia ausente, e dizer o que acontece com o undo desligado (`nucleo_editor.py:364`). Só prometer "um desfazer" depois de testado.
- **Simulação:** mesma validação, relata mudanças e conflitos, sem mexer em seleção, frame, cache ou arquivos.
- **Frame composto:** cena, frame, tamanho, proxies, cor, e se é o preview ou o render final; restaurar o contexto mesmo em erro; recusar durante render; não disputar com o prefetch.
- **Protocolo:** versão do esquema, erro por operação, limites de lote e imagem, progresso e cancelamento. Exportar grava arquivo e demora: permissão própria.
- Comandos: `seq_estado`, `seq_quadro`, `seq_folha`, `seq_lote`, `seq_diagnostico`, `seq_exportar`. O servidor MCP fica fora deste repositório e precisa dos mesmos comandos.

## 4. Fases

Tamanho: P pequeno, M médio, G grande. Cada fase termina com build, teste automático, aceite visual, changelog e commit próprio.

| Fase | Entrega | Tam. | Aceite |
|---|---|---|---|
| 0. Prefetch seguro (**feito**, 2026-12-19) | thread sobre cópia da strip e descarte por geração do cache | M | editar arquivo, crop, transform e tempo durante o play e conferir os pixels |
| 1. Snap e fade (**feito**, aguarda aceite) | snap magnético com linha-guia; alças de fade | M | 10 cortes encaixados sem Ctrl; fade aplicado sem abrir painel |
| 2. Cache por dependência (**feito**: animação só afeta a strip que ela muda) | cache por strip, comparação de imagens e medição | G | 30 FPS mantidos com animação na cena; pixels iguais aos de sem cache |
| 3. API mínima para IA (**feito**; `seq_folha` e `seq_exportar` também) | estado, frame composto, poucas operações seguras | M | IA lê a timeline, muda um corte e confere pelo frame |
| 4. Arraste completo (**feito em botões**, aguarda aceite; alças maiores feitas; falta escolha ao soltar) | inserir/sobrescrever, ripple, lâmina, balão | G | reordenar 10 cortes sem buraco nem sobreposição |
| 5. Botões flutuantes (**feito**, em Python; aguarda aceite) | handlers nas regiões e barras | G | tarefas das fases 1 e 4 sem menus nem atalhos |
| 6. Transições e zoom lento (**feito**; aguarda aceite) | botão de transição, zoom lento com o efeito Transform | M | 5 transições com desempenho medido |
| 7. Preview direta (**mover feito**, aguarda aceite; escalar **feito** com o efeito Transform, sem campo novo no DNA) | protótipo, decisão sobre DNA, selecionar/mover/escalar | G | posicionar a legenda só pelo preview |
| 8. Galeria e miniaturas na timeline (**feitas**, aguardam aceite; estilos de legenda feitos) | prévia de efeitos, miniaturas, estilos | G | escolher efeito vendo o resultado, sem travar a UI |
| 9. Fluxo completo (**parte feita**: lote de imagens, `.srt`, exportar; soltar vários arquivos **feito**, aguarda aceite) | lote de mídia, soltar vários, batidas, `.srt`, exportar | G | roteiro 1 a 5 inteiro no clipe |

A API da IA cresce junto: cada fase a partir da 3 entrega também suas operações em lote.

## 5. Riscos

- Campo novo no DNA: versões antigas abrem o arquivo, mas **renderizam diferente** e podem não preservar o campo ao salvar. Identidade precisa dar o mesmo resultado pixel a pixel, e a ordem com crop, deslocamento, pivô, proxy e efeitos tem de ser definida.
- Soltar vários arquivos mexe no `windowmanager`, usado pelo editor todo.
- Mais threads sobre código sem travas. Miniaturas e galeria começam na thread principal, com orçamento.
- Botões sobre a timeline podem engolir cliques de selecionar ou mover o playhead.
- Nenhuma fase pode mudar o resultado renderizado de um projeto existente.

## 6. Decisões

1. Escala por strip: campo no DNA ou efeito Transform por baixo (decidir na fase 7, com o protótipo).
2. Ripple ligado ou desligado por padrão (sugestão: desligado).
3. Seleção e arraste com o botão esquerdo no Sequencer, mesmo que o resto do editor use outro.
