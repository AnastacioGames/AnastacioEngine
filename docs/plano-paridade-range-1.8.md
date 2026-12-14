# Plano: recursos da Range 1.8 que faltam na Anastacio

Status: plano de 2026-12-02. Feitos (ver [changelog](changelog.md)): #21, #17, #20, #7 (só presets), #14, #5, #4, #9; Async Conversion NO-GO; Tessellation de material feita no desktop em 2026-12-03 (a pedido do usuário, apesar do NO-GO abaixo).
A seguir (prints da Range 1.8 mostrados pelo usuário): painel Color Grading no Post Processing (exposição, gamma, saturação, temperatura, contraste, gain, vibrance, gradiente, lift e tons de sombra/meio-tom/luz) e aviso "Please Wait / Loading scene..." com barra ao carregar a cena.
Em 2026-12-03: aviso de carregamento feito, aceito e enviado; Fase 0 verificada por leitura (#11 temos, #22/#23 sem como testar aqui); #12 feito (operador Change Script); Terrain Quadtree (9b) NO-GO.
Encerrado em 2026-12-03: #23 testado em background (os temas incluídos e `userpref.blend` de 2.67 a 4.3 salvam e
recarregam sem crash). O #22 (AMD x16) foi verificado depois na RX 6800M: AA 16x dava tela preta e foi corrigido.
Base: [comparacao-range-1.8.md](comparacao-range-1.8.md) (tabela de 24 itens).
Objetivo: cobrir o que a Range 1.8 tem e nós não, **sem copiar código deles** (GPL, projeto diferente) e sem perder o que já é
nosso (Probe Volume, SSGI, HLOD por célula, Smart Components). Cada item é uma ideia nossa para o mesmo resultado para o usuário.

## Regras para todas as fases

- Build e anti-loop: [AGENTS.md](../AGENTS.md). Mexeu em `DNA_*.h` → `ninja -t clean` e rebuild completo (~45-50 min); por isso
  agrupar todo campo de DNA de uma fase num único commit e preferir propriedades de ID/Empty quando der (padrão do Probe Volume).
- Compatibilidade com a Range upstream: campo novo no DNA com **zero = desligado/padrão antigo**.
- Código com API de SO ou GL 4.x precisa de ramo `__EMSCRIPTEN__`/fallback (Web é WebGL2, sem tessellation e sem compute).
- Medição só em cena controlada gerada por script, sem limite de FPS, rodadas de ~10 s; simular PC fraco com `RANGE_WEAK_GPU`.
- Toda tarefa: revisão do Codex no diff antes de fechar; aceite visual com janela só quando o usuário pedir; copiar
  `source/release/scripts` para `build/bin/2.79/scripts` ao testar UI.
- Textos novos de UI entram nas traduções (`range_web/translations_*`) e nos docs (`docs/changelog.md`, `docs/roadmap.md`).
- Commits com caminhos explícitos (nunca `-a`; há trabalho alheio na cópia).

## Fase 0: verificar o que ficou "não verificado" (meio dia, sem código)

| Item | Como verificar |
|---|---|
| #11 Game Layers lock (não afirmar "Falta") | Já existe `VIEW3D_PT_game_layers` com `view3d.game_layers_unpin` ([space_view3d.py:3756](../source/release/scripts/startup/bl_ui/space_view3d.py#L3756)). Ver o que o pin faz e comparar com o "lock" da Range; pode virar **Temos/Parcial**. |
| #12 Python Component | Testar na nossa engine: trocar o caminho do script do componente sem remover; erro de script não pode derrubar o jogo. |
| #17 CCD | Procurar no RNA/UI por opção de CCD por objeto; se só existir o controlador do Bullet, expor na UI (Fase 1). |
| #22/#23 | AMD x16 não testável aqui; tema antigo: salvar tema na nossa engine e ver se não quebra. |

Achados da exploração do pacote deles (2026-12-02, nomes de propriedades no `RangeEngine.exe` e UI nos scripts):
- #17 CCD: a Range expõe no Game Settings da cena `use_ccd_rigid_body`, `ccd_motion_threshold`, `ccd_swept_sphere_radius`
  (properties_game.py da Range 1.8, linha 396).
  No nosso RNA não achei nenhum dos três, mas o `KX_GameObject` já tem `setCcdMotionThreshold`/`setCcdSweptSphereRadius` em Python
  ([KX_GameObject_Python.cpp:436](../source/source/gameengine/Ketsji/KX_GameObject_Python.cpp#L436)). Falta persistência e UI.
- #2 Tessellation: `use_glsl_tessellation` (cena) e `tessellation_level`/`tessellation_distance` (material).
- #4 `texture_array` e #14 `interior_mapping` existem como nomes no binário; `quadtree` e `hlod` não aparecem como texto
  (HLOD e terreno são operadores Python: `object.lod_generate_hlod`, `object.quadtree_terrain_add`).
- #7 `color_grading` com shader próprio (`color_grading_frag`); #5 `use_grass_shader`, `use_grass_lighting`, `grass_lod_start/end`.
- #11 Game Layers lock: nenhuma string com "lock" + "game layers"; não é propriedade nova no binário, deve ser comportamento
  de UI. Não dá para saber o que faz sem abrir a Range com janela.
- #20 Material Profile e #9 Draw Call Debugger: sem nome no binário (provavelmente enum/rótulo com outro nome).

Entregável: atualizar a tabela de `comparacao-range-1.8.md` e riscar o que já temos.

## Fase 1: pequenos, baixo risco (1-3 dias cada)

1. **Abrir sem entrar no histórico (#21).** `wm_open_mainfile_invoke` descarta o evento ([wm_files.c:1766](../source/source/blender/windowmanager/intern/wm_files.c#L1766)) e abre
   um seletor; o histórico é gravado em `wm_history_file_update` (linha 1011: lista, `recent-files.txt` **e** recentes do sistema)
   se `do_history` (linhas 544 e 1220; salvar também grava). Decidir em qual clique Ctrl significa "não registrar", guardar a
   decisão numa propriedade do operador até o `exec` e preservar Ctrl+O normal. O splash usa `wm.open_mainfile` em Python
   ([wm.py:2547](../source/release/scripts/startup/bl_operators/wm.py#L2547)): precisa de implementação e teste próprios. Testes: arquivo já na lista, cancelamento, erro de
   leitura, salvar depois, recentes do sistema, Windows e Linux (a Range só faz no Windows).
2. **CCD na UI (#17).** Definir primeiro o escopo: global na cena (como a Range) ou por objeto (como já é em Python). Persistir
   as propriedades, aplicá-las na conversão (`BL_BlenderDataConversion`) e ligar ao `CcdPhysicsController`; painel em Physics.
   Teste: bola rápida contra parede fina, com e sem CCD, e objeto configurado por Python depois da conversão.
3. **Material Profile Standard/Simple (#20), protótipo a medir.** Hoje há `MA_FOLIAGE` em `shade_flag`. Pontos de corte reais:
   SSS legado ([gpu_material.c:2873](../source/source/blender/gpu/intern/gpu_material.c#L2873)), sombra colorida (linha 1400), estágio do Probe Volume (linha 393). Materiais
   legados e por nós seguem caminhos distintos (linha 5030): definir antes o contrato visual por tipo de material (o que o Simple
   deixa de fazer) para não mudar o visual sem querer. Medir número de variantes, acertos do cache (`gpu_codegen.c`, 256 entradas
   sem uso) e tamanho do `.cooked` antes/depois; o compilador GLSL já pode eliminar parte do código não usado.
4. **Color Grading (#7): começar por preset/operador sobre o compositor existente.** O `KX_CompositorFilter` já tem brilho/contraste,
   gamma, matiz/saturação, lift/gamma/gain e correção por zonas ([KX_CompositorFilter.cpp:516](../source/source/gameengine/Ketsji/KX_CompositorFilter.cpp#L516), 551, 1043); o tonemap recebe tipo,
   exposição e gamma ([RAS_2DFilter.cpp:874](../source/source/gameengine/Rasterizer/RAS_2DFilter.cpp#L874)). Passos: (a) listar o que falta de verdade (temperatura e vibrance não estão confirmados);
   (b) operador "Add Color Grading" que monta o grafo com 3 presets (quente, frio, dessaturado); (c) só se (b) não bastar, painel no
   World, decidindo antes persistência, ordem dos passes e espaço de cor. Evitar duplicar a matemática em dois shaders.
5. **Interior Mapping (#14) como GLSL Node preset, protótipo a medir.** O GLSL Script dá `Surface` com `position`, `normal` e `view`
   ([node_shader_glsl_script.c:740](../source/source/blender/nodes/shader/nodes/node_shader_glsl_script.c#L740)) e leitura de imagem em UV arbitrário, como o preset `box_impostor.glsl` faz com `s.view`. **Não há tangente
   em `Surface`**: é preciso reconstruir a base a partir de UV/entradas do grafo (UV espelhado, escala, orientação) ou acrescentar
   a tangente ao `Surface`. Teste: fachada de prédio com 3 atlas; se exigir mudança no motor, reclassificar como médio.

## Fase 2: médios (1-2 semanas cada)

6. **Async Conversion por objeto (#16).** Hoje a conversão em thread existe no carregamento; falta a opção por objeto
   ("pode aparecer alguns ms depois"). Flag no objeto (propriedade, sem DNA); `BL_Converter` converte esses objetos depois do
   primeiro quadro. Restrição: objetos com física imediata ficam de fora (avisar no Scene Doctor). Medir tempo de abertura do
   RolimaRacer antes/depois.
7. **Grass por partículas (#5).** Partícula com "Grass": lâminas instanciadas com LOD início/fim, iluminação opcional e
   limite de preview no editor. Reaproveitar o Foliage Shader (vento), o Geometry Instancing e o impostor de caixa. Medir em
   `tools/debug/cenas/criar_cena_depth_prepass.py` (4.524 lâminas) e em iGPU simulada.

## Fase 3: grandes, com decisão de seguir/parar no meio

8. **Draw Call Debugger (#9)** (o mais útil para a nossa frente de performance). Limitar buckets/objetos **não** é limitar draw
   calls: há pré-passe e passe de cor separados ([RAS_BucketManager.cpp:357](../source/source/gameengine/Rasterizer/RAS_BucketManager.cpp#L357)), sombras, instancing e batches (uma chamada pode ser
   muitos objetos; o mesmo objeto aparece em vários passes). Cortar só o passe de cor deixa profundidade e sombra de objetos
   omitidos. Etapas: (a) **inventário** dos eventos reais de desenho (passe, bucket, batch, objetos associados) com o HUD de
   contadores que já existe ([KX_DebugMode.cpp:431](../source/source/gameengine/Ketsji/KX_DebugMode.cpp#L431)); (b) custo por draw com timer queries próprias (resultado assíncrono); (c) só então o
   slider, com semântica definida para pré-passe, sombra, picking, transparência ordenada, múltiplas câmeras e pós-processamento.
   Menu Performance, sem custo quando desligado. Aceite: achar, numa cena de teste, o objeto caro colocado de propósito.
9. **Texture Arrays + Terreno Quadtree (#4, #6)**, nesta ordem:
   a. Texture Array como recurso de material (2D array; WebGL2 suporta), para splat de terreno, um sampler só.
   b. Operador "Add Terrain" que gera a malha em células (reaproveitar a troca por célula do HLOD) com LOD por distância.
   c. Grass e árvores plantados no terreno (liga com a Fase 2).
   Decisão após 9a: se o ganho de CPU/GPU não aparecer em cena com 8+ materiais de chão, parar e deixar só a 9a.
10. **GPU Tessellation (#2)**, protótipo com *go/no-go*. O contexto exige só OpenGL 2.1 ([GHOST_ContextWGL.cpp:957](../source/intern/ghost/intern/GHOST_ContextWGL.cpp#L957)); tessellation
    precisa de GL 4.0 ou da extensão equivalente, verificada **em runtime** (versão/extensão, estágios e primitivas, falha de
    compilação ou link), além do ramo `__EMSCRIPTEN__` (WebGL2 não tem). Só como opção desligada por padrão, por material; ao
    voltar à malha normal, avisar no Scene Doctor/diagnóstico em vez de cair em silêncio. O mesmo vale para Texture Arrays
    (limites, formatos, dimensões e carregamento em desktop 2.1 e WebGL2). Protótipo: um terreno e uma rocha com displacement, medir GPU/ms e silhueta. Se o custo na iGPU for alto ou o
    benefício for pequeno perto do HLOD, parar e documentar.

## Ordem sugerida

Fase 0 → Fase 1 (itens 1, 4, 5, 3, 2 nessa ordem: ganho visível e rápido primeiro) → Fase 3 item 8 (por ser da frente de
performance) → Fase 2 (6, 7) → Fase 3 itens 9 e 10.

## Estimativas

Os prazos acima são hipóteses, não compromissos: Async Conversion por objeto (dependências de cena, lógica, física e acesso
seguro a dados), Grass (o que o sistema de partículas entrega no jogo e como o LOD interage com instancing) e Terreno (célula
de HLOD não vira quadtree só por reaproveitar a troca) precisam de uma investigação curta antes de virar prazo. Separar sempre
"recurso ausente" de "paridade de experiência ainda não demonstrada".

## Riscos

- Itens 4 e 9a podem exigir campo no DNA → rebuild completo; agrupar.
- Variantes novas de shader (itens 3, 9a, 10) aumentam o cache de shaders e o aquecimento na 1ª abertura.
- Sem acesso ao núcleo da Range, não dá para igualar desempenho: o critério é o resultado para o usuário e a medição na nossa cena.
- Web/Android: tudo precisa de ramo de fallback; tessellation e compute ficam de fora no Web.

## Fora deste plano

Fix da AMD x16 (sem hardware aqui), build Linux (já temos) e os recursos que já cobrimos (GI, Depth Pre-Pass, Volumetric,
HLOD, Async Preloading, Point Shadow, Tick Rate, Export to Desktop).

## Relatórios dos agentes (2026-12-02, só leitura)
- **Async Conversion por objeto (#16): GO condicional.** Não é paralelismo: é adiar objetos folha, sem física/constraint, para converter na thread principal em fatias (`StepDeferredObjects`, como `StepMerge`). Medir antes: se a conversão desses objetos for <15% da abertura do RolimaRacer, NO-GO. Esforço 5-8 dias. Cuidar de RemoveScene/LibFree/StopEngine com fila pendente e do `.warmup`.
- **Grass (#5), substituído em 2026-12-05:** a demo usa partículas Hair nativas; vale a [compatibilidade provisória no roadmap](roadmap.md#grama-e-partículas-hair-da-range-18-compatibilidade-provisória). Ideia anterior: não usar partículas simuladas. Malha estática por célula (grid ~16 m) com shader foliage + fade por distância, props `ae_grass_*`, só células ao redor da câmera. Sem instancing (roda em GL 2.1/WebGL2). Protótipo estático ~2-3 dias; com streaming+LOD ~1-1,5 semana. Grama não projeta sombra.
- **Texture Arrays (9a): GO só na 9a, parar após medir.** Falta `GPU_texture_create_2D_array` em gpu_texture.c (guarda `GLEW_VERSION_3_0 || GLEW_EXT_texture_array`); GLSL 1.20 não tem sampler2DArray (verificar versão do gerador); fallback 4 samplers 2D + aviso no Scene Doctor. 3-5 dias. Quadtree (9b) só se 9a ganhar; os operadores `lod_generate_hlod`/`quadtree_terrain_add` do plano NÃO existem no código (conferir). 9c NO-GO.
- **Tessellation (10): NO-GO para produção.** Nenhum uso de GL_PATCHES; pipeline todo em GL_TRIANGLES (batching, sombras, picking); WebGL2/celular não têm. Só protótipo de ~1 semana com detecção `GPU_tessellation_supported()` e fallback, depois do 9a. *Revisto em 2026-12-03:* o usuário pediu a implementação; ver [changelog](changelog.md) para o que ficou de fora.
