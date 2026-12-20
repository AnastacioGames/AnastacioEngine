# Pedido para o Codex: ícones do editor de vídeo

Copie o texto abaixo da linha e envie ao Codex, junto com a imagem `tools/video_icons/referencia.png`.

---

Refaça com melhor acabamento os ícones do editor de vídeo da AnastacioEngine usando geração de imagem. A imagem `tools/video_icons/referencia.png` mostra os ícones atuais, cada um com o nome ao lado: mantenha a ideia de cada um, melhore o desenho e o visual.

**Estilo (igual em todos)**
- Ícones coloridos e originais, planos com leve volume (degradê suave, luz de cima à esquerda), cantos arredondados, sem texto além das letras indicadas na tabela.
- Silhueta grossa e simples: precisam ser reconhecidos a 16 x 16 pixels, sobre cinza escuro (#303032) e sobre o azul do botão realçado (#4D73AD).
- Mesma paleta: azul #40A0FF, laranja #FF9426, amarelo #FFD438, verde #4DD16B, turquesa #33D1C7, roxo #B878FF, rosa #FF73AD, vermelho #F24D4D, branco #EDEDF2, cinza #9EA3B3.
- Não copie ícones de outros programas nem use logotipos.

**Arquivos**
- Um PNG por ícone, 128 x 128, RGBA com fundo transparente de verdade, desenho ocupando cerca de 90% do quadro, sem sombra para fora.
- Gravar em `source/release/scripts/startup/bl_ui/video_icons_png/`, com exatamente os nomes da tabela. Não alterar outros arquivos nem fazer commit.

**Conferência**
- Antes de começar, copie `tools/video_icons/referencia.png` para `tools/video_icons/antes.png`.
- No fim, rode `python tools/video_icons/folha.py`: ele refaz `referencia.png` já com os PNGs novos. Confira cada um, também reduzido a 16 pixels.

| Arquivo | Para que serve | Ideia do desenho |
|---|---|---|
| `project.png` | seção Projeto de vídeo: resolução, FPS, duração | claquete |
| `media.png` | seção Mídia: imagens, vídeos e sons de uma pasta | foto com sol e montanha |
| `strip.png` | seção do clipe selecionado | dois clipes em faixas e a agulha vermelha |
| `look.png` | seção Aparência (efeitos, cor) | paleta de pintor |
| `sound.png` | seção Áudio do clipe | alto-falante com ondas |
| `performance.png` | seção Desempenho da reprodução | velocímetro |
| `text.png` | seção Texto | letra A cheia |
| `anim.png` | seção Animação de entrada e saída | losango em movimento, com rastros |
| `pin.png` | travar a seção aberta (destravado) | alfinete cinza |
| `pinned.png` | seção travada | alfinete vermelho |
| `general.png` | aba de informações gerais do clipe | letra i num círculo |
| `folder.png` | aba do arquivo de origem; pasta | pasta amarela |
| `position.png` | aba de posição e recorte | setas em cruz |
| `effects.png` | aba de efeitos prontos | brilhos |
| `color.png` | aba de cor | três círculos sobrepostos |
| `modifiers.png` | aba de correções empilhadas | três camadas |
| `transition.png` | transição entre clipes | dois quadros sobrepostos |
| `add.png` | adicionar à linha do tempo ou aos favoritos | mais num círculo verde |
| `remove.png` | tirar dos favoritos | menos num círculo laranja |
| `clear.png` | remover efeitos ou transição | X num círculo vermelho |
| `folder_up.png` | subir um nível de pasta | pasta com seta para cima |
| `preview.png` | mostrar miniaturas de exemplo | olho |
| `reset.png` | voltar os ajustes ao original | seta circular |
| `import.png` | importar lista de cortes | seta entrando numa bandeja |
| `export.png` | exportar o vídeo | filme com seta saindo |
| `mute.png` | som mudo | alto-falante com X |
| `volume.png` | som ligado | alto-falante com uma onda |
| `image.png` | adicionar imagem ou vídeo | foto com sinal de mais |
| `images.png` | adicionar várias imagens | fotos empilhadas |
| `note.png` | adicionar som ou música | notas musicais |
| `title.png` | adicionar texto | letra T |
| `blade.png` | ferramenta de cortar clipes com o mouse | tesoura |
| `marker.png` | adicionar marca na linha do tempo | bandeira |
| `gap.png` | fechar o espaço vazio entre clipes | duas setas se aproximando |
| `subtitles.png` | importar legendas | caixa com linhas de legenda |
| `zoom_in.png` | aproximar a linha do tempo | lupa com mais |
| `zoom_out.png` | afastar a linha do tempo | lupa com menos |
| `fit.png` | mostrar a linha do tempo inteira | seta dupla entre duas barras |
| `cut.png` | dividir o clipe na agulha | clipe partido por uma linha vermelha |
| `duplicate.png` | duplicar o clipe | dois quadrados |
| `delete.png` | apagar o clipe | lixeira |
| `ripple.png` | apagar e fechar o espaço | lixeira com seta empurrando |
| `fade.png` | esmaecer (fade) | rampa triangular |
| `trim_start.png` | começar o clipe na agulha | clipe com marcador no início |
| `trim_end.png` | terminar o clipe na agulha | clipe com marcador no fim |
| `swap_left.png` | trocar de lugar com o clipe anterior | dois clipes e seta para a esquerda |
| `swap_right.png` | trocar de lugar com o próximo clipe | dois clipes e seta para a direita |
| `roll.png` | mover o ponto de corte | dois clipes e a linha do corte |
| `insert.png` | inserir na agulha empurrando o resto | seta para baixo abrindo espaço |
| `overwrite.png` | colocar por cima do que existe | seta para baixo sobre um clipe |
| `smaller.png` | diminuir o texto | A com menos |
| `bigger.png` | aumentar o texto | A com mais |
| `font.png` | escolher a fonte | letra A e letra pequena |
| `hd_start.png` | voltar ao início | barra e triângulo para a esquerda |
| `hd_play.png` | tocar | triângulo verde |
| `hd_pause.png` | pausar | duas barras |
| `hd_range.png` | tocar só o trecho de prévia | cronômetro |
| `hd_lock.png` | travar (seleção ao trecho / quadro sobreposto) | cadeado |
| `hd_sequencer.png` | ver a linha do tempo | clipes em trilhas |
| `hd_preview.png` | ver a imagem | tela com triângulo |
| `hd_split.png` | ver imagem e linha do tempo | tela em cima, trilhas embaixo |
| `hd_snap.png` | encaixe magnético | ímã |
| `hd_buttons.png` | mostrar os botões flutuantes | quatro blocos coloridos |
| `hd_wave.png` | forma de onda de luma | osciloscópio |
| `hd_vector.png` | vetorscópio de cor | círculo com três raios |
| `hd_histogram.png` | histograma | barras |
| `hd_alpha.png` | mostrar cor e transparência | xadrez com bolas |
| `hd_rgb.png` | mostrar só a cor | três bolas sobre fundo escuro |
| `hd_copy.png` | copiar clipes | duas folhas |
| `hd_paste.png` | colar clipes | prancheta |
| `hd_refresh.png` | atualizar o sequencer | seta circular |
| `hd_overlay.png` | mostrar quadro sobreposto | duas imagens, uma vazada |
| `hd_render.png` | renderizar um quadro | câmera |
| `hd_render_anim.png` | renderizar o vídeo | filme com triângulo |
