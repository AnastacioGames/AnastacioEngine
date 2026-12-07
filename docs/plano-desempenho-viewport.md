# Plano: desempenho da 3D View (medir, otimizar, qualidade adaptativa)

Estado: plano, nada implementado (2026-12-06).

## Problema

A 3D View ganhou muito visual (sombras coloridas, Probe Volume GI, reflexões de plano, SSGI, TAA, DOF, névoa
volumétrica, nuvens, tessellation, partículas da prévia). Em cenas grandes ela fica mais pesada que a da Range 1.8.
Hoje nada mede o custo por etapa na viewport e nada reduz qualidade sozinho.

## Regras

- Não mudar o shading dos meshes na viewport (fidelidade viewport ↔ jogo, ver `docs/code-map-view3d-draw.md`).
  A qualidade adaptativa só reduz efeitos e passadas extras, nunca troca o material do objeto.
- Medir em cena controlada e com testes curtos (~10 s), na unidade D, usando `tools/testes_engine/controle.py`.
- Tudo novo com dica nos 4 idiomas (en, pt_BR, es, ru). Painel novo com box.
- Build pelo skill `build-anastacio`; sem commit `-a`.

## Etapas desenhadas por frame (ponto de partida)

Em `view3d_main_region_draw_objects` (`view3d_draw.c`):

| Etapa | Onde |
|---|---|
| Sombras, CSM, sombra colorida | `gpu_update_lamps_shadows_world` (`view3d_draw_shadows.c`) |
| Probe Volume GI | `view3d_probe_volumes_update` (`view3d_draw_probes.c`) |
| Reflexões de plano | `view3d_reflections_update` (`view3d_draw_reflections.c`) |
| Cena principal (LOD, tessellation, Depth Pre-Pass) | `view3d_draw_objects` |
| Compositor (SSGI, TAA, DOF, motion blur, lente, filtros 2D, névoa, nuvens, chuva, céu) | `GPU_fx_do_composite_pass` |
| Partículas e HUDs da prévia | `view3d_particles.cpp`, overlays |

## Fase 0: comparação com a Range 1.8 (caso do usuário)

Caso real: abrir a **demo da Range 1.8** nas duas (Range 1.8 e AnastacioEngine) e comparar. Na AGE a navegação fica
mais lenta, e a Range 1.8 mostra uma mensagem de "cena sendo carregada" enquanto a AGE não mostra nada.

0. Demo: `D:\Range_1.8_Feature_Demo_v1_2911\Range_1.8_Feature_Demo_v1_2911\Range_1.8_Feature_Demo.range`
   (Range Engine v1.8Pre1; estatísticas na viewport: 786.617 verts, 526.181 faces, 553.373 tris, 263 objetos, 2 lâmpadas,
   784,7 MB). Captura do usuário: ao abrir, a Range 1.8 mostra uma caixa modal **"Please Wait / Loading scene…"** com
   barra de progresso sobre a 3D View (fundo escuro, borda vermelha no topo, centralizada).
1. Usar essa demo como cena de referência nº 1 (mesma máquina, mesma janela, mesmo ponto de vista).
2. Medir nas duas o FPS de navegação (órbita/zoom por script, ~10 s) e o tempo até a primeira imagem estável.
   Ligar `RANGE_SHADER_LOG` na AGE para ver compilação de shaders e envio de texturas durante a navegação.
3. Descobrir o que a Range faz enquanto mostra a mensagem (provável carregamento progressivo de texturas/shaders
   em segundo plano) e se parte da lentidão da AGE é esse mesmo trabalho acontecendo de forma invisível, no meio
   da navegação (compilação de shaders, `view3d_warmup_step`, texturas, derived meshes).
4. Entregável: tabela Range 1.8 × AGE (FPS parado, FPS navegando, tempo de 1ª imagem) e lista do que a AGE desenha a
   mais nessa cena.

### Resultado da Fase 0 na AGE (2026-12-06, só a AGE; a Range 1.8 ainda não foi medida)

Editor invisível (`controle.py`), AMD Radeon RX 6800M, viewport 1489×902, demo com 276 objetos, 5 ciclos de
`redraw_timer(DRAW_WIN_SWAP)`. Scripts de medição ficaram fora do repositório.

| Modo da viewport | ms por desenho |
|---|---|
| Wireframe | 60 |
| Solid | 50 |
| Textured | 133 (≈ 7 FPS) |
| Material (GLSL) | 130 |

- Os primeiros desenhos (frios) custam 135-163 ms, os quentes 132-135 ms: **o custo é por frame, não é carga
  inicial.** O `RANGE_SHADER_LOG` mostrou `shader_ms=0` nos objetos da demo, então compilação de shader **não** explica
  a lentidão.
- Por camada (só ela visível): camada 0 (85 obj) 37 ms; camada 10 (180 obj) 99 ms; camadas 1 e 11 (5-7 obj) ~18 ms.
  Existe um piso de ~18 ms por frame, que pode ser um vsync de 60 Hz na janela invisível (a conferir) ou custo fixo da
  viewport (céu, grade, compositor).
- Solid custa 50 ms e Textured 133 ms com a **mesma geometria**: ~80 ms vêm do caminho de material/textura por objeto.
- No log, os desenhos com custo alto individual: `Plane` (5.340 polys, 9 materiais) ~18 ms, `Terrain` (1.008 polys)
  ~14,5 ms, `bamboo` ~24 ms por desenho. Para tão poucos polígonos, é custo de CPU por objeto (bind de material),
  não de geometria.
- Primeiro desenho de objetos novos (picos): `vintage_radio_transceiver` 1,7 s, `hardknuckle.002` 0,7 s,
  `AK_103.001` 0,3 s (envio de buffers/texturas): é o trabalho que a Range 1.8 esconde atrás de "Loading scene…".

**Range 1.8 (weekly 29/11, mesma demo, mesma máquina, mesma janela 1489×902, editor invisível):**

| Modo | Range 1.8 (ms) | AGE (ms) | AGE ÷ Range |
|---|---|---|---|
| Wireframe | 19 | 60 | 3,2× |
| Solid | 21 | 45-50 | 2,2× |
| Textured | 34 (≈ 29 FPS) | 130 | 3,8× |
| Material | 35 | 130 | 3,7× |

- Girando a vista custa o mesmo que parada nas duas (AGE 127 × 130 ms em Textured; Range 34 × 35 ms). A rotação em si
  não adiciona custo: a AGE é mais lenta **em todo desenho**, inclusive em Wireframe, onde não há material.
  Logo, parte do peso (≥ 40 ms) não vem de material nem de efeito, e sim do laço de desenho por objeto / overlays.
- Na Range a série de desenhos ao abrir (25 s) fica estável em 33-47 ms: o "Loading scene…" não deixa a navegação
  lenta depois, e os objetos não esperam a cena inteira para aparecer.
- Método: `redraw_timer(DRAW_WIN_SWAP)` com a vista parada e com `view_orbit` entre desenhos, scripts na pasta de
  scratchpad (não versionados). O piso de ~17-19 ms em Wireframe nas duas sugere vsync de 60 Hz na janela de teste.

**Onde a AGE gasta tempo na demo (experimentos ligando/desligando, ±5 ms de ruído):**

- **Sistemas de partículas do `Terrain`: ~35 ms de 130 (27%) em Textured**, ~13 ms em Solid e ~20 ms em Wireframe.
  São 4 sistemas de cabelo: Grass (11.204 partículas, tipo Path), Grass2 (820, Path), Bamboo (186 instâncias de
  objeto) e Spring Tree (19 instâncias). Em Wireframe, sem material, ainda custam ~20 ms: o peso é do **desenho das
  partículas/instâncias em si** (laço `glBegin` por caminho em `drawobject.c` e um `draw_object` completo por
  instância), não do shader.
- Dupli de grupo: 20 empties `enemy.NNN` (cada um instancia 4 objetos) custam ~12 ms em Solid (≈0,6 ms por instância).
- Empties (29) ~6 ms e armaduras (9) ~6 ms em Wireframe: o custo é por objeto, mesmo sem geometria pesada.
- Meshes (202) ~17 ms em Wireframe; os 6 maiores (rádio, soldado, etc.) custam 2-6 ms cada.
- Modificadores: Decimate e Armature não pesam (< 2 ms). Tessellation de material (3 materiais) ~6 ms.
- Overlays (grade, chão, mundo, manipulador, linhas de relação) pesam pouco (< 3 ms cada).
- Passada de sombra do Sol (RAY_SHADOW) redesenha os objetos; o `Terrain` aparece com ~14 ms por desenho no log.

Hipótese a confirmar com cronômetro no código: o desenho de partículas Path e das instâncias é CPU imediato por
frame e sem cache/culling/LOD, enquanto a Range 1.8 faz o mesmo trabalho em muito menos tempo.

**Correção 1 (2026-12-06, `drawobject.c`): fios de cabelo/grama em lote.** `draw_new_particle_system` chamava um
`glDrawArrays` por fio (mais de 12 mil por frame no `Terrain`). Agora `draw_particle_path_cache` agrupa os fios que
estão em sequência no buffer do cache e desenha cada grupo com um só `glMultiDrawArrays` (mesmas linhas, mesma cor e
normal). Medido na demo: Grass 26 ms → 1,8 ms e Grass2 12 ms → 1,9 ms; Wireframe 43 → 32 ms; Textured ~130 → ~115 ms.
Restam Bamboo (186 instâncias de objeto) ~12 ms e Spring Tree (19) ~6 ms, que passam por `draw_object` completo por
instância. Aceite visual da grama pendente (a captura automática não mostrou os fios com clareza).

Próximo passo: separar o custo fixo (piso) do custo por objeto, e olhar o que o `Terrain`/`Plane` fazem no bind de
material (Fase 1).

**Medição das instâncias e do Textured (2026-12-06).** Instâncias de partículas (Bamboo 186, Spring Tree 19) custam
só ~8 ms somadas no Textured; não são o gargalo. No Textured, `draw_object` soma ~91 ms em 554 chamadas por frame
(`RANGE_SHADER_LOG` agora imprime `draw_objects_frame` com os totais). Com `RANGE_PROFILE_FINISH=1` (glFinish antes de
cada objeto) a submissão cai para ~53 ms: ~38 ms eram espera pela GPU. Ou seja, o Textured é limitado por GPU
(sombreamento por pixel) e por CPU de submissão ao mesmo tempo. Desligando um recurso por vez (Textured, base 114 ms):
iluminação do ambiente -30 ms, luzes -13, texturas extras -11, sombras -8, tessellation -7; SSGI, TAA, compositor e
partículas GPU não pesam nesta cena. A iluminação do ambiente é o `env_sky`/`env_sky_atmospheric` avaliado por pixel
em `gpu_material.c`; candidato a pré-cálculo (cubemap/SH) ou a degrau do governador da Fase 3.

**Entregue em 2026-12-06 (versão enxuta das fases 2 e 3).** Governador opt-in `Adaptive Quality` (só o degrau de iluminação
do ambiente, só navegando; sem DNA novo além de um bit em `flag2`); carregamento progressivo com aviso "Loading scene..."
(`view3d_draw_warmup.c`, orçamento 60 ms/frame); `RANGE_VIEWPORT_FORCE_CHEAP=1` e `RANGE_LOADING_BUDGET_MS=n` para testar. Não feito:
os demais degraus do governador (SSGI/TAA, sombra colorida, tessellation), amostragem com GL_TIMESTAMP, overlay Viewport Stats e o
cache do céu em cubemap/SH.

## Carregamento a frio e CPU parada (2026-12-07)

- Editor parado gastava ~1,5 núcleo: era o Text Editor (cabeçalho gravando opções no draw), corrigido em e16fd3d2e.
- Compilação paralela na abertura do arquivo (ver changelog de 2026-12-07): demo a frio 64,6 → 41 s.
- Próximos candidatos do levantamento: mostrar o objeto com material simples enquanto o dele compila (hoje ele some até
  ficar pronto); céu/iluminação do ambiente mais baratos navegando; cache de atributos no ccgDM/emDM; instâncias de
  partículas em lote; remover o cubo do céu (sem ganho).
- O que resta a frio (~1,1 s por objeto no primeiro desenho) é compilação do próprio driver AMD; não dá para adiantar
  pelo OpenGL.
- Item 2 (objeto em Solid enquanto compila) feito em f931519a7.
- **Item 3 (céu/ambiente mais baratos navegando) descartado** depois do cache de atributos. Demo, só a 3D View na janela
  (`DRAW_WIN_SWAP`, 20 quadros): Textured 35 ms, Solid 28 ms, sem objetos (só céu e overlays) 5,6 ms; caminho barato da
  qualidade adaptativa 58,1 × 58,5 ms na janela inteira (sem ganho). O custo é por objeto, de CPU, e quase igual em Solid.
- Janela inteira ~58 ms: Properties ~15 ms e Text Editor ~4 ms quando redesenham; ao navegar só a 3D View redesenha.
- Repartição da 3D View (Textured, `RANGE_SHADER_LOG`): 542 `draw_object` em 23,8 ms, dos quais **8,2 ms religando material**
  (`GPU_object_material_bind`: shader, texturas, uniforms, lâmpadas e sonda a cada objeto, mesmo quando o material é o do
  objeto anterior); 197 bambus instanciados pelo Terrain 4,8 ms (lista de duplis só 0,26 ms); inimigos (grupos) ~3 ms;
  partículas ao todo ~7 ms. Próximo alvo: não religar o material igual ao anterior (só os uniforms do objeto).
- Bind 8,8 → 4,4 ms (727580d7a) e 4,4 → 3,4 ms sem o bind duplo do desenho GLSL. O quadro da 3D View está em ~26 ms de
  CPU e, com vsync de 60 Hz, aparece como 33 ms: ganhos menores que ~10 ms não mudam o FPS visto.
- Properties: 15 ms vinham de painéis fora da região; com o corte, aba Render 16,9 → 2,9 ms.
- Restam: armadura dos grupos `enemy` (2,6 ms, ossos em modo imediato) e bind dos 197 bambus (1,2 ms).
- Custo por objeto (sem troca de buffer): Textured ~26, Solid ~27, Wireframe ~24, sem objetos 5 ms. Escondendo: armaduras
  −6,7 ms, textos (29) −3,7, malhas (201) −5, terreno −2. Próximos: ossos de cada armadura em lote (um array por armadura em
  vez de ~6 chamadas imediatas por osso; o estilo próprio custa ~5,3 ms a mais que o simples) e textos (curvas preenchidas).
- Feito: ossos octaédricos no modo objeto em lote por armadura (faces + contorno, 2 chamadas): quadro sem troca 26,3 → 21,6 ms.
  `RANGE_NO_BONE_BATCH=1` volta ao desenho por osso. Próximo: textos (29, ~3,7 ms).
- Feito: textos e curvas planas preenchidas com as faces num VBO guardado na displist (uma chamada por trecho de material,
  em vez de uma por letra, 3037 letras na demo). Medido no mesmo dia (a máquina estava mais lenta que na medida dos ossos):
  ~28 → ~22 ms. `RANGE_NO_TEXT_BATCH=1` volta ao desenho por letra.
- Custo por grupo medido de novo (quadro ~21 ms): grama 4,5, malhas (201) 5,5, piso sem objetos 5, inimigos 2,7, bambus
  2,5, armaduras 2,2, textos 1. A grama não piorou: os 1,8 ms antigos eram num quadro limitado pela GPU.
- Feito: fios de cabelo/grama num VBO por sistema de partículas: ~21 → ~16,5 ms. `RANGE_NO_PATH_VBO=1` desliga.
  Próximos: malhas (201) e piso.
- Malhas (cena inteira, `RANGE_SHADER_LOG`): 542 `draw_object` em ~9 ms (~17 µs cada); religar material 2,6 ms
  (uniforms 1,3, texturas 0,6), desenho GLSL ~1 ms com buffers já guardados. Custo espalhado; o que resta é não religar
  o material igual entre objetos diferentes (~1,5 a 2 ms, risco de estado GL trocado por overlays no meio). Não feito.
- Piso: dos ~5 ms sem objetos, só ~2,3 ms são da região 3D (overlays ~1, dos quais HUD da câmera ~0,5; céu e
  compositor ~1,4); o resto era a janela do teste (cabeçalhos e áreas trocadas por console). Sem alvo que valha.
  Medidas: `artifacts/testes/mede_malhas.py`, `mede_piso.py`, `mede_piso2.py`.

## Fase 1: medir

Objetivo: saber o que custa, por etapa, em CPU e GPU.

1. Cronômetro por etapa (CPU) em volta de cada chamada acima, e queries de tempo de GPU (`GL_TIME_ELAPSED`,
   lidas 2 frames depois, como o `KX_EngineProfiler`).
2. Overlay opcional "Viewport Stats" no popover Overlay: ms por etapa, FPS médio de ~2 s, etapa mais cara em destaque.
3. Log por `RANGE_VIEWPORT_PROFILE=<arquivo>` (média e picos), no mesmo formato do `RANGE_PROFILE`.
4. Cena de teste controlada (ver "Cenas de teste") e script em `tools/testes_engine/casos/` que liga cada efeito
   isoladamente e grava o custo marginal.
5. Entregável: tabela "efeito → ms" em `docs/engine-profiling.md` (seção da viewport).

Regras da medição (revisão do Codex):
- CPU e GPU correm em paralelo: medir **separado** CPU, GPU e intervalo entre apresentações. Não exigir soma = frame.
- Total da região mais categoria "restante" (setup de matrizes, compositor init, TAA begin/end, overlays, HUDs,
  warm-up de shaders), subdividida conforme os resultados.
- Escopos exclusivos: partículas rodam **dentro** de `view3d_draw_objects` (não contar duas vezes); sombras e reflexões
  chamam o desenho de objetos em passadas offscreen, então a instrumentação marca a finalidade da chamada.
- `update_lods` roda antes de `view3d_draw_objects`. Não afirmar Depth Pre-Pass da viewport sem confirmar no código.
- Queries de GPU: preferir `GL_TIMESTAMP` em anel (como o `KX_EngineProfiler`), nunca `GL_TIME_ELAPSED` aninhado; ler só
  amostras já disponíveis (sem bloquear), descartar pendentes, e fallback sem GPU timing se não houver suporte.
- Medir durante navegação/carga controlada (órbita por script), não com a viewport parada, que redesenha sob demanda.
- Custo por efeito é **marginal na configuração testada** (ligado × desligado), com resolução, câmera e warm-up
  registrados; efeitos interagem e dividem alvos comuns.
- Reaproveitar a instrumentação de `view3d_draw_warmup.c` (perfil de troca de camada).

Critério de pronto: total medido por domínio (CPU, GPU, apresentação) consistente entre rodadas (variação < 10%) e etapa
mais cara identificada de forma repetível.

## Fase 2: otimizar o que a medição apontar

Candidatos (ordem de prioridade só depois da Fase 1):

- **Reflexão e sombra em resolução reduzida** quando a viewport é pequena ou durante a navegação.
- **Navegação leve:** enquanto gira, move ou dá zoom, adiar TAA/SSGI acumulado e partículas, e refinar ao parar.
- **Culling:** não desenhar objetos fora da vista nas passadas extras (reflexão, sombra de cascata distante).
- **Redesenho sob demanda:** conferir que a viewport não redesenha sem motivo (timers de TAA, motion blur, partículas).
- **Carregamento visível e progressivo:** se a Fase 0 mostrar trabalho invisível no meio da navegação (shaders,
  texturas, warm-up), fazer como a Range 1.8: mensagem "Carregando cena…" com progresso na viewport e dar prioridade
  ao que está na vista, em vez de travar a navegação sem aviso. Já existe job de warm-up com barra no header Info
  (`RANGE_NO_SHADER_WARMUP`); estender para um aviso na própria viewport.
- **Cache com invalidação conservadora:** primeiro mapear o que já é reutilizado (sombra colorida tem `dirty`, probes
  têm cache de atlas). Sombras dependem de geometria, deformação, visibilidade, transparência e luz; cascatas e
  reflexões dependem também da câmera e do plano. A regra "luz, objeto ou câmera mudou" sozinha não basta.
- **Tessellation e Depth Pre-Pass:** custo por distância, já existe `GPU_material_set_tessellation_camera`.

Cada item vira commit próprio, com antes/depois medido pela Fase 1.

## Fase 3: qualidade adaptativa

Módulo novo `view3d_draw_quality.c` (governador), chamado no começo de `view3d_main_region_draw_objects`.

1. **Entrada:** tempo de CPU+GPU da região (Fase 1) amostrado **só durante interação** (navegação, edição), nunca do
   intervalo entre redraws, para uma pausa do usuário não parecer frame lento. Sem redesenho, o estado fica congelado.
   Janela de ~30 amostras, descartando o 1º frame após troca de cena. Estado **por viewport**. É melhor esforço: se a
   meta for inalcançável (gargalo de CPU ou geometria), para no piso e avisa.
2. **Degraus** (do menos visível ao mais), cada um reversível e **só entra depois de provado barato e isolado**:
   1. TAA e acúmulo temporal do SSGI mais curtos (parâmetros, sem recriar alvos).
   2. DOF, névoa volumétrica, nuvens e chuva em qualidade baixa (passos de raio, amostras: uniforms).
   3. Sombra colorida desligada e menos cascatas (conferir os caminhos dos shaders).
   4. Tessellation e partículas da prévia reduzidas por distância/quantidade.
   5. Reflexão de plano em resolução menor (exige realocar a textura; avaliar custo da troca e restauração).
   Fora do governador inicial, cada um virando estudo próprio com protótipo:
   - Probe Volume: lê atlas já calculado; não há resolução de tela nem taxa para reduzir. Não é degrau.
   - Resolução interna da viewport (75%/50%): exige alvos reduzidos, upscale, profundidade, seleção, overlays, MSAA e
     históricos temporais.
   - Resolução do mapa de sombras: pode realocar buffers compartilhados.
3. **Histerese:** desce 1 degrau após ~1 s abaixo da meta; sobe 1 degrau só após ~5 s com folga de 30%.
   Nunca sobe e desce no mesmo ciclo.
4. **Ajustes do usuário:** `Adaptive Quality` no popover Overlay (padrão ligado), meta 30/60 FPS, e piso mínimo
   ("não baixar de este degrau"). Não grava nada na cena `.range`; fica no `View3D`/preferências.
5. **Aviso:** indicador discreto "Qualidade reduzida (nível N)" no canto da viewport, com dica do que foi reduzido.
6. **Offscreen sempre em qualidade total:** render OpenGL, thumbnails, capturas e as passadas internas de sombra e
   reflexão. Propagar a qualidade efetiva por chamada (preservar/restaurar), sem alterar estado global compartilhado.
   Testar captura, múltiplas viewports e recursos compartilhados.
7. **Pausa** enquanto o carregamento ou a compilação de shaders (warm-up) estiver rodando, para não confundir
   travada pontual com cena pesada.

Critério de pronto: numa cena pesada o FPS sobe até a meta sem oscilar, e ao simplificar a cena a qualidade volta.

## Resultados do cubemap, custo por componente e céu adaptativo (2026-12-06)

Demo da Range 1.8 (`D:\Range_1.8_Feature_Demo\Range_1.8_Feature_Demo_v1_2911`), Textured, depois do carregamento. A base
oscilou de 95 a 121 ms durante a rodada; cada linha compara com a base medida logo antes e depois.

| Componente desligado/reduzido | Ganho (ms) |
|---|---|
| Céu atmosférico | ~24 |
| Sky Quality Very Low / Low | ~20 / ~17 (Auto equivale a High) |
| Iluminação de ambiente | ~14 |
| Luzes | ~12 |
| Texturas extras | ~11 |
| Sombras | ~6 |
| Cubemap do céu (`Cached Sky Lighting`) | 0 (nenhum ganho) |
| SSGI, TAA, compositor, partículas, color management, Show World | dentro do ruído |

- **Cubemap do céu** (`view3d_draw_worldcube.c`, opção `use_world_cube`, desligada): captura válida e sonda ligada nos
  materiais, mas sem ganho; imagem final igual. O custo do céu está no raymarch por pixel (fundo e objetos), não na amostragem
  do ambiente. Fica como opção; não ligar por padrão.
- **Céu adaptativo**: com `Adaptive Quality` e navegando, o raymarch em High usa 6 passos (`unfenvcheap`) além da amostra
  única de ambiente. Navegando: ~109-115 para ~95 ms. Falta: fundo do céu vindo de cubo (estudo próprio, perde nitidez do
  sol/horizonte), menos luzes/sombras enquanto navega.
- **Contagem da demo:** 275 objetos (554 chamadas por frame na viewport), só 2 com níveis de LoD e Occlusion Culling ligado no
  jogo. Se a Range 1.8 tira a diferença de custo por LoD/HLOD ou culling na viewport, ainda não foi confirmado: ver a
  pergunta aberta abaixo.

## Range 1.8 × AGE na mesma janela (2026-12-06)

Mesma demo (`D:\Range_1.8_Feature_Demo\...`), Textured, parado, região 1614×902, depois do carregamento, editor invisível.

| | Range 1.8 weekly 29/11 | AGE |
|---|---|---|
| Textured parado | 47,8 ms | 108 a 115 ms (2,3×) |
| Ocultando os 70 objetos com "lod" no nome | 39,9 ms (−17%) | 94,4 ms (−13%) |
| Occlusion Culling do jogo ligado/desligado | 47,8 / 49,5 ms (sem efeito) | n/a |

- A queda ao ocultar objetos é proporcional nas duas: **a Range não pula objetos distantes ou ocultos na viewport** (sem
  LoD/HLOD/culling no desenho do editor). A diferença é custo por objeto e por pixel: o material/iluminação da AGE é mais pesado.
- Rodando a mesma demo, os 34 ms medidos antes eram de outra janela; para comparar sempre usar a mesma região.

## Cenas de teste

- Cena sintética: N luzes com sombra, plano refletivo, Probe Volume, SSGI e TAA ligados, escalando N.
- Cena real pesada, a escolher com o usuário (RolimaRacer ou outra).
- Simulador de PC fraco (`RANGE_WEAK_GPU`, ver `docs/weak-pc-simulator.md`) para checar o adaptativo sem hardware
  lento. Verificar se o simulador alcança a viewport; se não, estender.

## Riscos

- Queries de tempo de GPU custam; ficam desligadas sem o overlay ou o log.
- Mudar qualidade em tempo real pode recriar buffers e travar: preferir parâmetros de uniform a recriação de alvos.
- O adaptativo pode mascarar regressões de desempenho: o log da Fase 1 sempre mede com ele desligado.
- Aviso Web/celular: nada disso se aplica ao editor Web sem checar `platform_limits.py`.

## Perguntas abertas

- Cena pesada de referência e máquina-alvo.
- Meta de FPS padrão (30 ou 60).
- O indicador de qualidade reduzida deve aparecer sempre ou só ao passar o mouse?
- (Respondida em 2026-12-06) A viewport da Range 1.8 não usa LoD/HLOD nem culling: ver "Range 1.8 × AGE na mesma janela".

## Ordem de entrega

1. Fase 0: demo da Range 1.8 nas duas, tabela comparativa e causa do "carregando" (aceite do usuário).
2. Fase 1 mínima: total da região, escopos exclusivos e validação das queries de GPU; depois cena reproduzível e
   custos marginais. Overlay completo e log em formato próprio vêm depois.
3. Fase 2, item por item, só no que a medição mostrar, incluindo o aviso de carregamento da viewport.
4. Fase 3 como protótipo **opt-in** com 1-2 degraus baratos; ligar por padrão só após validação visual e de navegação.
5. Docs, traduções, `docs/roadmap.md` e `docs/changelog.md` ao concluir cada fase.

Revisado pelo Codex em 2026-12-06 (análise estática, sem execução).
