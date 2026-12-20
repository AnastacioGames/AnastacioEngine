# Análise do Clipchamp para o editor de vídeo da AGE

Referência de usabilidade (Microsoft Clipchamp), a partir de capturas de tela. A ideia é aproveitar a organização e a simplicidade, com visual, ícones e conteúdo próprios.

Status: 6 telas analisadas e inventário feito. Nada aqui está aprovado para implementar.

## Tela 1: projeto vazio, aba "Minha mídia"

### O que aparece

| Região | Conteúdo |
|---|---|
| Barra do topo | Nome do projeto (menu), estado da nuvem, conta e configurações |
| Coluna de ícones (esquerda) | Minha mídia, Gravar e criar, Biblioteca de mídia, Modelos, Texto, Transições |
| Painel da aba | Botão grande "Importar mídia" (com menu ao lado), área tracejada para arrastar arquivos, lista dos formatos aceitos; o painel pode ser recolhido |
| Acima do preview | Desfazer/refazer, Tamanho (proporção), cor de fundo, legendas automáticas, Compartilhar e Exportar |
| Preview | Centralizado |
| Transporte | Voltar ao início, -5 s, +5 s, tocar, tempo atual / duração |
| Timeline | Faixa vazia embaixo |

### Por que é simples

- Poucas entradas, sempre no mesmo lugar, com ícone **e** nome.
- Uma ação principal em destaque (Importar mídia).
- A tela vazia ensina o que fazer (arrastar e soltar).
- Exportar fica desativado enquanto não há o que exportar.

### Comparação com a AGE

| Clipchamp | AGE hoje | Ideia |
|---|---|---|
| Coluna de abas | Seções do Video Properties (Projeto, Mídia, Strip, Aparência, Áudio, Desempenho), organizadas por configuração | Avaliar abas organizadas pelo que se quer adicionar: Mídia, Texto, Transições, Modelos |
| Importar mídia | Seção Mídia navega pastas e adiciona pelo botão | Botão grande de importar no topo da seção |
| Arrastar arquivos | A timeline aceita arquivos soltos (código em C); o painel não | Aviso "arraste para a timeline" quando ela estiver vazia |
| Texto | Botão "+ Text" e estilos prontos | Aba com os estilos visíveis como miniaturas |
| Transições | Botão de transição (cross fade) na strip | Aba com várias transições em miniatura |
| Tamanho (proporção) | Largura e altura no projeto | Lista pronta: 16:9, 9:16, 1:1, 4:5 (conferir o que já existe) |
| Transporte sob o preview | Controles na barra da timeline | Botões sob o preview, com tempo atual / duração |
| Exportar no topo | Seção Projeto e menu Add | Manter fora da barra flutuante (decidido); avaliar botão no topo do editor |
| Gravar e criar | Gravação pelo microfone (sem teste) | Ver nas próximas telas |
| Modelos, biblioteca de mídia | Não há | Depende de conteúdo próprio e licenciado |

## Tela 2: "Gravar e criar"

Cartões grandes com desenho: Tela e câmera, Câmera, Tela, Áudio e Conversor de texto em fala.

Na AGE: há gravação de microfone (sem teste) e botões de gravação na barra do topo (conferir se servem para vídeo). Câmera e texto em fala não há.

## Tela 3: "Biblioteca de conteúdo"

- Busca, filtros (Todos, Áudio, Elementos visuais) e categorias em cartões com duas amostras e contagem.
- Categorias: formas, abstratos, luzes, música, anotações, vídeos, adesivos, planos de fundo, imagens, quadros e bordas, efeitos sonoros, sobreposições, GIPHY.
- Ao arrastar para a timeline aparece uma miniatura no mouse e a área de destino tracejada.

Na AGE: não há biblioteca. Formas, anotações, quadros e fundos podem ser gerados por nós; música, sons, adesivos e fotos dependem de conteúdo próprio ou de licença que permita redistribuir.

## Tela 4: texto

- Estilos em grade de miniaturas (texto simples, estilos prontos, títulos). Um clique cria o texto.
- No preview: caixa com alças, giro e uma barrinha com editar, cor, fonte, tamanho e mais.
- Timeline: texto em faixa própria, "+ Adicionar vídeo" na faixa vazia, botões de zoom e de ajustar à janela.

Na AGE: 4 estilos num popup e edição de texto no preview. Faltam miniaturas, barrinha de fonte/cor/tamanho sobre o preview e giro do texto.

## Tela 5: painel da direita (depende do que está selecionado)

Coluna de abas: Texto, Animar, Efeitos, Ajustar cores.

| Aba | Conteúdo | AGE hoje |
|---|---|---|
| Texto | Fonte, peso, tamanho, alinhamento, negrito, itálico, cores, avançado | Seção Strip |
| Animar | Nenhum, Esmaecer, Máquina de escrever, Deslizamento (suave e com salto), Escala (suave e com salto), Surgir, Expandir | Só fade |
| Efeitos | Busca e miniaturas: Flash, Pulsação, VHS, Vaporwave, Aberração cromática, Zoom (abrupto, lento, aleatório), Tela verde, desfoque | 9 efeitos: preto e branco, vivo, quente, frio, escuro, claro, espelho, zoom in e out |
| Ajustar cores | Exposição, contraste, saturação, temperatura, transparência, mesclagem, redefinir | Modificadores e opções da strip, espalhados |

## Tela 6: transições (44)

Busca, aviso ilustrado "arraste entre dois clipes" e miniaturas por grupo:

- Esmaecer e desfocar: cruzado, desfocado, queimar, escurecer, clarear, faixa, blocos.
- Apagar: nas quatro direções (rígido e suave), diagonal, persianas, portas, círculo, fechar.
- Zooms e rotações: bloom, colagem, girar, aumentar e diminuir zoom.
- Empurrar: quatro direções.
- Desenho animado: feixes, coração, tinta, traços.
- Falhas: estática, metamorfose, pixelizar.
- 3D: cubo, troca, virar página, revelar.

Na AGE: botão de cross fade; o Sequencer também tem Gamma Cross e Wipe (simples, duplo, íris, relógio) pelo menu Add.

## Inventário: o que falta e como fazer

**Via**: `Py` = só Python; `C` = mexer no motor; `?` = precisa de teste antes de afirmar.
**Tamanho**: P pequeno, M médio, G grande. São estimativas sem protótipo.

### A. Organização da tela

| Falta | Base que já existe | Via | Tam. |
|---|---|---|---|
| Abas pelo que se adiciona (Mídia, Texto, Transições, Elementos, Gravar) | Seções do Video Properties | Py | M |
| Painel que segue a seleção, com abas Texto, Animar, Efeitos, Cores, Áudio | Seções Strip, Aparência, Áudio | Py | M |
| Ícone com nome em coluna vertical | Barra de navegação do Video Properties | Py ou C (conforme o visual) | P |
| Botão Exportar no topo, desativado com timeline vazia | Export Video | Py | P |
| Tela vazia que ensina ("arraste aqui") | Desenho por cima da timeline | Py | P |
| Controles sob o preview (início, -5 s, +5 s, tocar, tempo/duração) | Transporte no cabeçalho | Py | M |
| Preview em tela cheia com um botão | Maximizar área | Py | P |
| Tamanho em lista (16:9, 9:16, 1:1, 4:5) e cor de fundo | Largura e altura; strip Color | Py | P |

### B. Timeline e preview

| Falta | Base que já existe | Via | Tam. |
|---|---|---|---|
| Miniaturas dos quadros dentro da strip | Nenhuma no 2.79 | C | G |
| Forma de onda sempre visível no áudio (conferir o padrão) | Opção Draw Waveform | Py | P |
| Botões de zoom, afastar e ajustar tudo | Operadores de View2D | Py | P |
| Fantasma da mídia e área de destino ao arrastar | Arraste de arquivos já existe | C | M |
| Arrastar do painel Mídia para a timeline | Painel só adiciona por botão | C | M |
| Girar e redimensionar texto pelas alças no preview | Mover texto, recorte no preview | Py (giro pela camada Transform) | M |
| Barrinha de fonte, cor e tamanho sobre o preview | Edição de texto no preview | Py | M |
| Indicação do ponto entre dois clipes para soltar transição | Inserir ao soltar | Py ou C | M |

### C. Texto

| Falta | Base que já existe | Via | Tam. |
|---|---|---|---|
| Galeria de estilos em miniatura (hoje 4 num popup) | `sequencer.text_style` | Py | M |
| Caixa de fundo, botão, contorno e texto em camadas coloridas | Só sombra | Py com strips extras, ou C | M/G |
| Negrito, itálico e peso | Escolha de arquivo de fonte | Py trocando a fonte | P |
| Fontes incluídas no programa (com licença livre) | Fonte padrão | Py | P |

### D. Animações (texto, imagem e vídeo)

| Falta | Via | Tam. |
|---|---|---|
| Esmaecer (já há fade), surgir | Py, keyframes de opacidade | P |
| Deslizamento suave e com salto | Py, keyframes de posição | P |
| Escala suave e com salto, expandir | Py, tamanho da fonte ou Transform | M |
| Máquina de escrever | Py, atualização por quadro (conferir no render) | M |
| Galeria com prévia animada de cada uma | Py para a grade; prévia animada: ? | M |

### E. Efeitos

Temos 9: preto e branco, vivo, quente, frio, escuro, claro, espelho, zoom in e zoom out.

| Falta | Via | Tam. |
|---|---|---|
| Flash, pulsação | Py, keyframes | P |
| Zoom abrupto e zoom aleatório | Py, Transform | P |
| Desfoque | Py, Gaussian Blur | P |
| Brilho (glow) | Py, strip Glow | P |
| Sépia, vintage, alto contraste, tons vaporwave | Py, modificadores de cor | P |
| Vinheta | Py, modificador Mask ou imagem própria | M |
| Aberração cromática | Py com três camadas (?), ou C | M |
| VHS, pixelizar | C provável | M |
| Tela verde (chroma key) | C | M |
| Busca de efeitos | Py | P |

### F. Cores e composição

| Falta num painel único | Base que já existe | Via | Tam. |
|---|---|---|---|
| Exposição, contraste | Bright/Contrast | Py | P |
| Saturação | Propriedade da strip | Py | P |
| Temperatura | White Balance ou Color Balance | Py | P |
| Transparência e modo de mesclagem | Opacidade e blend | Py | P |
| Botão Redefinir | - | Py | P |
| Controles avançados (curvas, matiz, tonemap) | Modificadores prontos, sem atalho | Py | P |

### G. Transições

Temos: botão de cross fade; Gamma Cross e Wipe (simples, duplo, íris, relógio) no menu Add.

| Falta | Via | Tam. |
|---|---|---|
| Galeria com miniaturas, busca e grupos | Py | M |
| Escurecer, clarear, queimar | Py, Color + Cross | P |
| Apagar em 4 direções e diagonal, suave e rígido; círculo | Py, Wipe | P |
| Persianas, portas, fechar | Py, Wipe combinado ou máscara (?) | M |
| Empurrar em 4 direções | Py, Transform | P |
| Aumentar e diminuir zoom, girar | Py, Transform | P |
| Cross desfocado, bloom | Py, Gaussian Blur e Glow | M |
| Formas desenhadas (coração, tinta, traços, feixes, blocos) | Máscara por imagem própria; como animar: ? | M/G |
| Pixelizar, estática, metamorfose | C provável | M/G |
| 3D (cubo, virar página, revelar) | C ou cena 3D como strip (?) | G |
| Arrastar a transição para entre dois clipes | C para o arraste; clique no ponto em Py | M |

### H. Áudio

| Falta | Base que já existe | Via | Tam. |
|---|---|---|---|
| Painel simples: volume, fade, mudo, velocidade | Volume, pan e pitch na strip | Py | P |
| Separar o áudio do vídeo num clique (conferir) | Strips separadas ao importar | Py | P |
| Baixar a música quando há voz | - | Py com keyframes | M |
| Redução de ruído | - | C | G |

### I. Gravação e criação

| Falta | Base que já existe | Via | Tam. |
|---|---|---|---|
| Cartões Tela, Câmera, Áudio | Microfone (sem teste), botões de gravação no topo | Py | P |
| Gravar a tela do computador | FFmpeg do sistema (?) | ? | M |
| Câmera (webcam) e tela com câmera | - | C ou programa externo | G |
| Texto em fala | Vozes do Windows (?) | Py chamando o sistema | M |
| Legendas automáticas | Importa .srt | Modelo externo de reconhecimento de fala | G |
| Cortar silêncios automaticamente | - | Py analisando o áudio (?) | M |

### J. Biblioteca e modelos

| Falta | Via | Conteúdo |
|---|---|---|
| Painel com busca, filtros e categorias | Py | - |
| Formas, setas, círculos, marcações | Py | Geramos nós (PNG com transparência) |
| Quadros, bordas, fundos, sobreposições | Py | Geramos nós |
| Modelos de vídeo (abertura, encerramento, título) | Py, arquivos .range prontos | Geramos nós |
| Música e efeitos sonoros | Py | Só com licença que permita redistribuir |
| Adesivos e fotos | Py | Idem |
| GIF animado como strip | ? | - |

### K. Projeto e exportação

| Falta | Base que já existe | Via | Tam. |
|---|---|---|---|
| Janela de exportar simples (qualidade 480p, 720p, 1080p) | Export Video | Py | P |
| Barra de progresso clara e botão cancelar (conferir o atual) | Render de animação | Py | M |
| Exportar GIF | - | FFmpeg (?) | M |
| Nome do projeto no topo e salvamento automático visível | Auto save | Py | P |
| Compartilhar na nuvem | - | Fora do escopo (depende de serviço) | - |

## Ordem sugerida

1. **Ganhos rápidos** (tudo Py e P): efeitos novos, painel de cores, tamanhos prontos, botões de zoom, tela vazia que ensina, Exportar no topo.
2. **Painel que segue a seleção** (A).
3. **Galeria de transições** (G, só as de via Py).
4. **Animações** (D).
5. **Estilos de texto e barrinha no preview** (B, C).
6. **Biblioteca própria e modelos** (J).
7. **Depois, o que pede C**: miniaturas nas strips, arraste do painel, tela verde, pixelizar.

## Limites desta análise

- Feita a partir das capturas; não vimos o programa em uso, a exportação nem a aba Modelos.
- As listas de efeitos e transições podem estar incompletas nas capturas.
- Nenhum item foi prototipado.

## O que o usuário mais gosta

É simples de usar e tem vários recursos fáceis de aplicar.
