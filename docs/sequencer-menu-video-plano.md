# Plano: menu de Vídeo separado, no formato do Properties

2026-12-19. Base: leitura do código no commit `171d4d545`. Fases 1 a 3 feitas; 4 feita (aguardando aceite com um vídeo curto do começo ao fim).

**Mudança de rumo (mesmo dia, a pedido):** em vez de uma aba dentro do Properties, é um editor separado, **Video Properties**, no menu de editores. O texto abaixo que fala em "aba no Properties" vale para o desenho interno desse editor; o Properties fica só para jogo.

## Problema

Os controles do vídeo ficam no painel lateral (N) do Sequencer: estreito, por cima da timeline, com tudo empilhado em painéis fechados (Vídeo, Edit Strip, Strip Input, Filter, Proxy, EDL, Efeitos) e os modificadores em outra aba.

## Proposta

Uma aba **Vídeo** dentro do editor Properties, com o mesmo desenho que ele já tem:

- em cima, o ícone Vídeo ao lado de Render, Cena, World...;
- do lado, ícones das seções do vídeo (no lugar de Objeto, Material etc. enquanto a aba Vídeo está aberta);
- dentro de cada seção, abas como as de "System | Graphics".

Na sua tela de vídeo, uma área Properties fica nessa aba, no tamanho e no lugar que você quiser.

```
┌ [Render][Camadas][Cena][World] ... [VÍDEO] ───────────┐
│ ▣ │  [ Geral | Arquivo | Posição ]                    │
│ ✦ │  > Edit Strip                                     │
│ ♪ │  > Strip Input                                    │
│ ⚙ │  ...                                              │
└───┴───────────────────────────────────────────────────┘
```

### Seções

| Ícone do lado | Abas internas | O que entra (painel de hoje) |
|---|---|---|
| Projeto | — | Vídeo (resolução, FPS, início, fim), lista de cortes, Exportar |
| Strip | Geral, Arquivo, Posição | Edit Strip, Strip Input, Effect Strip (inclui texto), Scene, Mask |
| Aparência | Efeitos, Cor, Modificadores | Efeitos (galeria e zoom), Filter, Modifiers |
| Áudio | — | Sound |
| Desempenho | — | Proxy/Timecode |

"Custom Properties" fica em Strip > Geral. A seção escolhida não muda sozinha ao selecionar outra strip; o conteúdo se adapta, e quando não se aplica aparece um aviso curto ("Selecione um áudio").

### O que continua no painel N

Só o que é da **visualização** daquele Sequencer: View Settings, Safe Areas, Scene Preview/Render e Grease Pencil. O resto sai do N depois que você aprovar a aba nova.

## Por que dentro do Properties

| Opção | A favor | Contra |
|---|---|---|
| **Aba no Properties (recomendada)** | barra de cima, barra do lado, rolagem e abas já prontas; nenhum tipo novo de editor | muda código C do Properties |
| Editor novo "Vídeo" | totalmente independente | muito mais código; a Range original não conhece o tipo ao abrir o arquivo |
| Barra lateral dentro do Sequencer | não precisa de outra área | continua dentro do Sequencer, que é a queixa; exige converter telas salvas |

## Como fazer

1. **C:** novo contexto `BCONTEXT_VIDEO` no fim da lista, sem mudar os valores já salvos (`DNA_space_types.h`, `rna_space.c`, `buttons_context.c`, `space_buttons.c`). Aparece quando a cena tem sequência ou a tela atual tem um Sequencer, para não atrapalhar quem só faz jogo.
2. **Python, barra lateral:** `space_properties.py` põe Vídeo nas duas listas de ícones de cima (cabeçalho e barra lateral) e desenha as seções do vídeo quando o contexto é Vídeo. A seção e a aba interna são propriedades do WindowManager, como `ae_render_panel_category`.
3. **Python, painéis:** separar o desenho de cada painel de `space_sequencer.py` e dos painéis novos (`sequencer_flow.py`, `sequencer_effects.py`) para ser usado nos dois lugares durante a transição. As condições de exibição (`poll`) também são refeitas, porque hoje consultam o tipo de visualização do Sequencer.

## Riscos

- **Botões que esperam estar no Sequencer.** Muitos operadores leem só a cena, outros exigem uma área Sequencer. Cada botão movido precisa ser conferido, inclusive sem nenhum Sequencer aberto. O painel Sound usa uma opção da própria visualização (`waveform_draw_type`) e precisa de ajuste. O progresso do Rebuild Proxy passa a ser preso à área do Properties.
- **Arquivo salvo com a aba aberta e aberto em versão antiga ou na Range:** pelo código, o Properties cai em outra aba. Falta testar com o 0.7.4.
- **Atualização da tela:** a galeria de efeitos hoje redesenha só o Sequencer, e mudar a resolução não redesenha a aba nova. Os dois precisam de ajuste.
- **Telas antigas:** a barra lateral é uma região de verdade, adicionada ao abrir telas salvas antigas. Testar arquivos com e sem ela.
- **Painéis de add-ons** feitos para o Sequencer continuam no painel N.
- **Sua tela de vídeo:** ela precisa ganhar uma área Properties. Não altero o seu `startup.blend` sem você pedir.

## Fases

Cada fase termina com build, teste na janela, seu aceite, changelog e commit.

| Fase | Entrega | Tam. | Aceite |
|---|---|---|---|
| 1. Esqueleto | aba Vídeo, barra lateral e a seção Projeto | M | abrir a aba, mudar a resolução, exportar; abrir o arquivo no 0.7.4 |
| 2. Strip | abas Geral, Arquivo e Posição | M | ajustar um corte e um texto sem usar o N |
| 3. Aparência, Áudio, Desempenho | resto dos painéis | M | aplicar efeito e modificador, ver a miniatura atualizar |
| 4. Limpeza | N só com visualização; acabamento (ordem, painéis abertos por padrão) | P | fazer um vídeo curto do começo ao fim só com a aba |

## Decisões para você

1. ~~Aba no Properties?~~ Decidido: editor separado.
2. Depois de aprovada, tirar do N os painéis repetidos (recomendado) ou manter nos dois lugares?
3. Nomes das seções e dos painéis todos em português? Hoje estão misturados.
