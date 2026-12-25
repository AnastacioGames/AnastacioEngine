# Plano de investigação — exportação de vídeo e Film Grain

Data: 2026-12-22. Estado: **proposta para revisão conjunta; nenhuma mudança de código aprovada ou implementada**. Objetivo: reduzir o tempo de exportação do Sequencer, mirando uma taxa próxima de tempo real quando o projeto e o hardware permitirem, sem prometer 30 fps antes de medir o pipeline inteiro.

## Caso observado

O videoclipe de teste tem 9.720 quadros, 1920 × 1080, 30 fps. A montagem foi renderizada em H.264 em duas partes. Em uma segunda passagem, um script reabre o vídeo como `CompositorNodeMovieClip`, executa nós Texture (NOISE) e Mix (OVERLAY, fator 0,15) no compositor de render e codifica novamente. Essa segunda passagem é externa ao fluxo de exportação normal do Sequencer: foi criada para aplicar o preset de nós. O processo segue em execução; não interromper nem modificar seus arquivos durante a investigação.

Os tempos de parede registrados mostram que a primeira metade do Film Grain levou aproximadamente 2 h 03 min para 4.860 quadros, cerca de 0,66 fps considerando a etapa inteira. As linhas `Time:` por quadro do Blender **não explicam sozinhas** todo o tempo de parede. A causa do intervalo restante ainda não foi medida e pode incluir leitura, seek, conversão, inicialização, sincronização, codificação ou concorrência; não atribuir a um desses itens sem instrumentação.

Medições exploratórias feitas durante a exportação, sujeitas à concorrência e sem repetição estatística:

- FFmpeg decodificou 10 s do H.264 de origem para descarte em 0,559 s de parede (aprox. 17,9 vezes tempo real). Isso mede só decodificação sequencial nesse trecho, não a leitura pelo nó Movie Clip da AGE.
- No compositor da AGE, um teste de 12 quadros consecutivos em 1080p levou 2,577 s só com Movie Clip ligado ao Composite (aprox. 4,7 fps) e 3,328 s com Texture Noise + Overlay (aprox. 3,6 fps), sem gravação de vídeo no laço. Houve um quadro de aquecimento em cada condição. A diferença observada foi ~63 ms/quadro, mas a amostra é pequena e o teste não reproduz as horas de exportação.
- Em 2026-12-19, uma otimização anterior do cache do Sequencer mediu 0,176 → 0,08 s/quadro em uma cena 1080p de imagem parada e legenda, e o preview de outro clipe chegou a 30 fps. São cargas distintas; não representam a exportação atual completa.

## Por que o jogo é rápido e a exportação não necessariamente é

Há pelo menos dois grãos diferentes na engine. O Film Grain de pós-processamento de cena do jogo usa shader no passe de lente; o preset de nós usado neste clipe é Texture Noise + Overlay, que o compositor do jogo também traduz para GLSL. O render offline do teste usa o compositor de render, com leitura de Movie Clip e execução dos nós. Eles compartilham intenção visual, mas não se deve presumir que geram os mesmos pixels, distribuição de ruído ou intensidade. Preview em tempo real também não mede codificação, áudio, transferência GPU → CPU nem gravação em disco.

Pontos de navegação: `source/release/scripts/startup/bl_operators/node_effects.py` (preset); `source/source/gameengine/Ketsji/KX_CompositorFilter.cpp` (tradução de Noise e Overlay); `source/source/blender/gpu/shaders/gpu_shader_camera_lens_lib.glsl` (grão de cena); `docs/code-map-gpu-compositing.md` (compositor GPU da viewport e relação com Sequencer); `source/source/blender/editors/space_sequencer/sequencer_draw.c` (preview); histórico de cache e exportação em `docs/changelog.md`, entradas de 19/12/2026.

## Etapas para decisão

1. **Benchmark reproduzível.** Usar uma cópia curta e representativa do clipe (imagem estática, transição, texto, fumaça e grão; outro trecho com vídeo), sem interferir na exportação em andamento. Medir 1080p/30, intervalos curto e longo, disco, CPU/GPU, aquecimento, pelo menos três repetições e média/p95. Registrar hardware, versão, codec, resolução e logs. Cronometrar separadamente: busca/decodificação pelo Movie Clip, avaliação do grafo, construção de buffers, cópia e conversão de pixels, encode/mux e tempo de parede. Comparar custo total de execução contínua e quadros individuais. Preservar áudio e não assumir que o tempo impresso por frame mede o pipeline todo.
2. **Isolar o gargalo.** Comparar em condições iguais: Sequencer sem efeito; Movie Clip → Composite; Noise + Overlay sem codificar; Noise + Overlay com encode; e gravação de vídeo sem nós. Repetir com fonte de imagens sem compressão e H.264; verificar comportamento em pontos diferentes da linha do tempo e identificar seeks/redecodificação com instrumentação. Critério: explicar a maior parcela da diferença entre tempo de parede e tempo por quadro antes de escolher a otimização.
3. **Primeira prova autocontida.** Se o custo predominante for o grão/compositor, testar num protótipo isolado um passe GPU para Noise + Overlay reutilizando o tradutor de nós ou o compositor GPU existente, sem modificar o fluxo de exportação nem DNA. Separadamente avaliar o Film Grain de cena apenas como alternativa visual, pois não é o mesmo preset. Se a leitura/decodificação predominar, investigar primeiro leitura sequencial/cache; se codificação predominar, testar opções já disponíveis. Escolher a peça com base nas medições e apresentar o resultado antes de avançar.
4. **Comparação visual e funcional.** Comparar referência CPU e GPU em quadros consecutivos, imagens claras/escuras e transições; examinar distribuição, intensidade, mudanças por quadro, cor/alpha, gerenciamento de cor e legendas. O ruído pode não ser idêntico pixel a pixel: definir tolerâncias quantitativas e revisar visualmente no clipe real. Testar também o caminho em que GPU/contexto não estiver disponível, erros, recursos e compatibilidade de arquivos antigos.
5. **Integração opcional.** Só após revisão da prova, planejar a conexão do passe com a saída completa do Sequencer, preservando ordem de composição, efeitos, transições, sincronização, áudio e exportação headless. Definir ciclo de vida do contexto OpenGL, buffers/FBO, upload e leitura de volta, threads e limpeza, evitando reler/recomprimir o vídeo intermediário sempre que possível. Manter fallback CPU e comportamento antigo para efeitos não suportados.
6. **Validação e decisão final.** Construir com vcvars64 e VSLANG=1033 conforme AGENTS.md; executar testes funcionais, comparar quadros/áudio/duração, medir FPS fim a fim incluindo encode e comparar com a base no mesmo hardware. Validar Windows primeiro; registrar limitações Linux/Web e render headless. Só afirmar tempo real se o pipeline completo atingir 30 fps sustentados no teste representativo, com qualidade aceitável.

## Questões para discutir com Claude

- A prova inicial deve mirar o preset Noise + Overlay ou o grão de cena, que tem comportamento visual diferente?
- Qual contexto OpenGL pode ser mantido com segurança durante exportação sem janela e nas plataformas suportadas?
- Há evidência no código de seeks redundantes no Movie Clip ou de cópias repetidas que justifique uma etapa anterior à GPU?
- Onde inserir o efeito no Sequencer para respeitar ordem de legendas, alpha e color management, sem mudar projetos existentes?
- Que tolerâncias de equivalência e quais trechos de teste representam adequadamente o videoclipe?
- A codificação por hardware ou um fluxo de frames encadeado é suportado neste build, e a transferência de dados elimina ou preserva o ganho?

Não alterar a engine até revisar este plano e concordar com a primeira peça. A exportação corrente não é evidência de que o grão seja o único gargalo.
