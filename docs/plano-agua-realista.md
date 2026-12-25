# Plano: água da Anastacio Engine

Revisado em 2026-12-21. Substitui a versão de 2026-10-30 (estudo do water 0.99 do martinsh) e junta a
ela o que foi visto na Range 1.8 (build de 20/12/2026).

Objetivo: um material de água nativo, que funcione com "Add > Water" e sem montar nós nem escrever
shader, com volume submerso ligado sozinho quando a câmera entra nele.

## Regra: reimplementar, sem copiar

- water 0.99: sem licença. Não colar shader, script nem textura. Usar só para comparar o visual.
- Range 1.8: usamos a interface (nomes, padrões, limites, comportamento visível). Nenhum shader deles
  foi extraído, e o nosso é escrito do zero.

## Referência da Range 1.8

Cena de teste rodada no `RangeRuntime` em 2026-12-21 (capturas em `D:\_ref_agua_range`, fora do git).

Visto funcionando: ondas, normais procedurais, cor por profundidade, fundo visto através da água,
reflexo dos objetos, espuma na margem, névoa e tom embaixo d'água, cáusticas discretas, poeira.

Falhas vistas, que não queremos repetir: a superfície some vista de baixo (material com Backface
Culling), contornos tracejados sobre a água em ângulo rasante, operador de criar água não registrado.

Não testado: transição da câmera pela superfície, desempenho, várias águas na mesma cena.

| Grupo | Propriedade (RNA deles) | Padrão |
|---|---|---|
| Superfície | `diffuse_color` (rasa), `water_depth_color` | (0,52 0,84 0,80) / (0,045 0,27 0,23) |
| | `water_depth_height`, `water_light_roughness`, `water_chromatic_aberration` | 1 / 0,5 / 1 |
| Ondas | `water_normal_scale`, `water_normal_strength` | 1 / 1 |
| | `water_wave_speed`, `_width`, `_height`, `_steepness` | 1 / 1 / 0,14 / 0,35 |
| | `water_wave_direction` | (1, 0,55) |
| Espuma | `water_foam_edges`, `water_foam_crests` | ligadas |
| | `water_foam_amount`, `water_foam_noise_scale` | 0,4 / 1 |
| Submerso | `use_underwater`, `water_volume_depth` (no objeto) | desligado / 5 |
| | `water_visibility_distance` | 12 |
| | `water_distortion`, `water_dust`, `water_caustics_strength` | 0 |
| | `water_caustics_scale`, `use_water_custom_fog`, `water_fog_color` | 1 / desligado |

## O que já temos

| Peça | Onde | Serve para |
|---|---|---|
| Cópia da cor da cena após os sólidos | `UpdateGlobalSceneColor`, `glass_screen_refraction` | Refração (só no jogo, no passe Alpha, quando o material pede a cópia; usa espessura fixa e não consulta profundidade) |
| Cópia da profundidade | `UpdateGlobalDepthTexture`, Depth Transparency | Base para cor por profundidade, espuma e rejeição; só é copiada se houver pedido de cor ou Depth Transparency |
| Planar Reflection com corte oblíquo | `KX_PlanarMap` | Reflexo opcional; plano rígido, recusa câmera do lado de baixo |
| Tesselação por material | `tessellation_level` | Hoje só desloca por imagem UV marcada como Tessellation Height; não serve às ondas sem mudança |
| Céu e sol do World | céu Atmospheric | Reflexo do céu e brilho do sol |
| Volume ligado a Empty | Reverb Area, Fog Volumes | Modelo para o volume submerso |

Falta: o material em si, as ondas, a espuma, o volume submerso, o operador e o painel.

## Fases

Cada fase termina com cena em `tools/debug/cenas/`, captura comparada com a referência, aceite visual
e custo medido com Vsync Off (também com `RANGE_WEAK_GPU`).

### 0. Arquitetura (decidida em 2026-12-21)

Verificado por leitura de código, pelo SDNA de um `.range` salvo pela Range e abrindo esse arquivo na
AGE em segundo plano. Nenhum shader de água foi escrito nem rodado ainda.

**Compatibilidade: mesmos nomes, tipos e bits da Range.**

| Onde | Campo | Valor |
|---|---|---|
| `GameSettings.flag` | `use_water` / `use_underwater` / `use_water_custom_fog` | `0x1000` / `0x2000` / `0x4000` (sem define `GEMAT_`; ver ressalva abaixo) |
| `GameSettings.water_foam_flags` | bordas / cristas | 1 / 2 |
| `GameSettings` (float) | `water_wave_speed`, `_width`, `_height`, `_steepness`, `water_normal_scale`, `_strength`, `water_light_roughness`, `water_chromatic_aberration`, `water_depth_height`, `water_wave_direction[2]`, `water_depth_color[3]`, `water_foam_amount`, `water_foam_noise_scale`, `water_visibility_distance`, `water_fog_color[3]`, `water_caustics_strength`, `_scale`, `water_distortion`, `water_dust` | padrões da tabela acima |
| `Object` | `water_volume_depth` | float, 5 |

- Ressalva: a viewport liga Backface Culling com **qualquer** bit de `game.flag` (`gpu_draw.c`,
  `if (mat->game.flag)`). Trocar pelo teste de `GEMAT_BACKCULL` antes de usar os bits novos.
- Os nomes RNA também são os deles, então scripts `bpy` da Range funcionam.
- Padrões aplicados por `DNA_struct_elem_find`, nunca por número de versão: arquivo da Range mantém os
  valores; arquivo antigo da AGE recebe os padrões.
- O material de água da Range é salvo como **Opaque, sem transparência**. A flag `use_water` sozinha
  precisa mandar o material para o passe Alpha na conversão.
- Compatível aqui quer dizer abrir com os ajustes preservados. O visual será parecido, não idêntico.

**Dois problemas que já existem hoje com arquivos da Range 1.8** (o de teste é Range 1.8.1):

1. O remap de versão em `read_global` (`readfile.c`) só cobre a 1.6. Numa 1.8, todo
   `MAIN_VERSION_RANGE_ATLEAST(1, 6, N)` dá verdadeiro e esses blocos da AGE são pulados (há só
   tratamentos pontuais para 1.7+ em `versioning_range.c`).
2. `use_sky_clouds` deles é o bit `0x80` de `World.skytype`, que na AGE é
   `WO_SKY_MOON_PRECOMPUTED`. O arquivo de teste abre com essa opção ligada sem ninguém pedir. A
   correção precisa distinguir arquivo da Range (1.7+, ou presença dos campos deles no SDNA) de arquivo
   da AGE, onde o bit mantém o sentido atual.

**Renderização**

- Define `USE_WATER` no shader, como `USE_FOLIAGE` (`gpu_shader.c`), para as ondas no vértice.
- `use_water` entra na classificação `RAS_ALPHA` e na ordenação (`KX_BlenderMaterial.cpp`,
  `BL_BlenderDataConversion.cpp`).
- O material pede a cópia (`GPU_texture_scene_color_request()`) **e** liga os dois samplers, como
  `node_shader_gpu_scene_color` / `_depth`; pedir sozinho não entrega nada. A cópia só ocorre com o
  bucket Alpha preenchido.
- O passe Alpha não grava profundidade. Para a água isso afeta a ordem com outras transparências e os
  efeitos que leem profundidade depois: decidir na fase 1 se ela faz um passe de profundidade próprio.
- O shader entrega a cor já composta com alfa 1, para o fundo não ser misturado duas vezes.
- Com `use_underwater`, desenhar os dois lados, mesmo com Backface Culling marcado.
- Sem tesselação e sem sombra projetada.

**Ondas** (mesma fórmula no shader e na CPU)

- Espaço do mundo, plano XY, altura em Z; escala e rotação do objeto não deformam a onda.
- Quatro ondas Gerstner a partir de direção, largura (frequência espacial), altura e velocidade.
- Inclinação total limitada para a crista não dobrar sobre si.
- Relógio do jogo, o mesmo nos dois lados.
- Bounds de culling ampliados pela altura e pelo deslocamento horizontal.
- Altura em `(x, y)` por 3 iterações de inversão.

**Volume**

- Limites locais XY da malha, `water_volume_depth` para baixo, na transformação do objeto.
- Com águas sobrepostas, vale a de superfície mais alta. O estado é calculado por câmera.

**Ainda por testar** (primeiras tarefas da fase 1): cor e profundidade no WebGL2 (fallback: cor funda
opaca, sem refração), câmera ortográfica, split screen, MSAA e qual relógio `GPU_TIME` usa.

**Estado em 2026-12-21:** fases 1 e 2 implementadas e rodando no Windows, no `main` (27135ce0, 2026-12-21), aguardando aceite
visual. Falta delas: textura de normal opcional no primeiro slot, bounds de culling ampliados pela onda,
Web/Android, GPU fraca, ortográfica, split screen, MSAA e conferir a viewport do editor.

**Fase 3 (2026-12-21):** implementada e rodando no Windows, no `main` (27135ce0, 2026-12-21), aguardando aceite visual
(`KX_WaterVolume.cpp`, `RAS_Underwater2DFilter.glsl`). Limites conhecidos:

- o efeito vale para a tela inteira, pela câmera ativa: em split screen uma câmera tinge a outra;
- viewport parcial e letterbox não são compensados na reconstrução do filtro;
- o volume segue a malha original do objeto, não a trocada por `replaceMesh`;
- câmera ortográfica vê a superfície por baixo como se fosse por cima;
- ainda não testados: caixa em arame no editor, painel, duas águas, Web/Android e GPU fraca.

**Correção (2026-12-21):** as ondas nunca moviam os vértices (`stages.water` era definido depois de
gerar o shader; só o sombreado ondulava). Junto: a água grava profundidade (uma onda não cobre mais a
frente dela com o próprio verso), "visto de baixo" é decidido pela face desenhada e a CPU usa os
triângulos deslocados para a linha d'água. Limites: o culling usa a caixa sem ondas; a CPU percorre
todos os triângulos quando a câmera está perto da água (malha densa custa caro); o custo ainda não foi
medido.

**Fase 4 (2026-12-21):** cáusticas procedurais (superfície e filtro) e poeira (filtro) feitas. Falta o
Planar Reflection como opção e medir o custo. Em faces verticais as cáusticas saem em riscos.

**Planar Reflection (2026-12-21):** `water_reflection` (Sky Only / Planar 256, 512 ou 1024; padrão Sky
Only) no painel, reaproveitando o `KX_PlanarReflector`. Junto: a água saiu do batching estático, que a
juntava com os sólidos. Custo de CPU em cena pequena: cerca de 0,13 ms por quadro; GPU não medida.
Limites: o espelho é o plano XY local pela **origem** do objeto; só objetos presentes na conversão têm
reflexo (não os de `addObject`); com vários materiais de água no objeto vale o primeiro; a viewport não
mostra. Não testados: duas águas, split screen, Web/Android.

**Fase 5 (2026-12-21):** `getWaterHeight(x, y)` no objeto da água (nome em inglês, como o resto da API,
no lugar de `alturaDaAgua`), gotas na lente (`water_lens_drops`, escritas do zero, sem o LensWaterFX) e
demo `criar_demo_praia.py`. Falta o aceite visual.

**Testes no Windows (2026-12-21):** duas águas (cada volume com sua cor), ortográfica, split screen,
MSAA pedido por `-m 4`, `RANGE_WEAK_GPU=1`, viewport em modo Material e painel. Custo com
`RANGE_PROFILE` na demo em 1920x1080: passe principal da GPU 0,25 ms sem água e 3,71 ms com; planar
+0,4 ms. Ortográfica vista de dentro mostra a linha d'água, mas não a superfície por baixo, e de cima o
brilho do sol pode cobrir a água inteira. Não testados: caixa em arame no editor, Web e Android.
Falta: textura de normal opcional e avisos em `platform_limits.py`.

**Custo depois da otimização:** passe principal da GPU em 2,76 ms na mesma demo (era 3,71). Sobram o
ponto de repouso da onda (~0,35 ms) e o que resta dos ripples.

**Pendências e próximas melhorias** (revisão do Codex):

- O volume submerso e as gotas valem para a tela inteira, pela última câmera desenhada (split screen).
- `getWaterHeight` segue a fórmula da onda, não os triângulos, e ignora buracos e contorno irregular.
- Medir na GPU antes de tentar: filtro submerso em meia resolução.
- Só se houver muitas águas ou objetos: lista de objetos com volume e grade espacial dos triângulos.

### 1. Superfície

- DNA, RNA, versioning e painel "Water Shader" em Material > Game, com os padrões da tabela.
- Operador Add > Water: grade, material pronto, sem física e sem sombra projetada.
- Ondas Gerstner no vértice (até 4), seguindo o contrato da fase 0.
- Normais procedurais em 2 a 4 camadas, com textura opcional no primeiro slot.
- Fresnel, refração com profundidade linearizada (rejeitando o que está na frente) e aberração
  cromática, cor rasa para funda, brilho do sol, reflexo do céu (inclusive onde não há profundidade).
- Aceite: de cima e rasante sem contornos, serrilhado comparado com MSAA ligado e desligado; objeto na
  frente não vaza na refração; câmera ortográfica, viewport e split screen conferidos.

### 2. Espuma

- Bordas pela diferença de profundidade; cristas pela altura da onda; ruído procedural.
- Aceite: margem e pilares com espuma contínua, sem halo em objetos distantes atrás da água.

### 3. Volume submerso

- Caixa abaixo do plano (`water_volume_depth`), desenhada em arame no editor, seguindo a transformação
  do objeto.
- Câmera dentro da caixa liga um filtro interno: névoa por distância, tom e distorção. Fora dela o
  filtro não roda.
- Superfície visível de baixo, com reflexão total além do ângulo crítico.
- Transição quando a câmera cruza a superfície, usando a altura da onda na posição dela. Um filtro
  liga/desliga não basta para a linha d'água no meio da tela: decidir por pixel ou aceitar o corte.
- Aceite: subir e descer várias vezes; duas águas na cena; split screen com uma câmera dentro e outra
  fora.

### 4. Acabamento

- Planar Reflection como opção (meia resolução), cáusticas procedurais, poeira. Antes de oferecer o
  planar, testar fendas nas cristas, câmera cruzando o plano, várias águas e o custo do passe extra.
- Aceite: cada opção desligada custa zero.

### 5. Extras

- Python: `alturaDaAgua(x, y)` com a mesma fórmula das ondas, para flutuação.
- Gotas e lâmina na lente ao sair da água, a partir do LensWaterFX do Rolimã (fase 1 do plano antigo;
  conferir o estado dele antes de levar para a engine).
- Demo de praia com pôr do sol.

## Riscos e limites

- Espuma e distância óptica precisam de escala estável em ângulo rasante.
- A cópia da cena é feita depois dos sólidos: outros objetos transparentes não aparecem na refração.
- Refração em tela não mostra o que está fora da tela.
- Water usa Alpha Blend: ordem com outras transparências precisa ser testada.
- O CPU (volume e flutuação) e o shader precisam da mesma fórmula de onda e do mesmo relógio.
- Web e Android: ramo `__EMSCRIPTEN__`, sem tesselação, avisos em `platform_limits.py`.
- Em 2026-12-21 há trabalho não commitado (luz volumétrica) em `KX_RenderPipeline.cpp`,
  `KX_2DFilterManager`, `RAS_2DFilter*`, `DNA_scene_types.h` e `readfile.c`. A fase 3 mexe nos mesmos
  arquivos: esperar ele entrar ou combinar antes.
