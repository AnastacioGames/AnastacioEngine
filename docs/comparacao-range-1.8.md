# Comparação: Range Engine 1.8 (weekly 29/11/2026) x Anastacio Engine

Feita em 2026-12-02 a partir do post do weekly build e dos scripts Python abertos do pacote
(`2.79\scripts\startup\bl_ui` e `bl_operators`). O núcleo da Range é binário, então não se sabe como cada recurso
funciona por dentro. "Falta" significa que não foi achado no nosso código; um nome diferente pode ter escapado.
O código deles é GPL e o nosso é outro projeto: serve para comparar a experiência de uso, não para copiar.

## Tabela

| # | Recurso da 1.8 | Na Range | Na Anastacio | Situação |
|---|---|---|---|---|
| 1 | Global Illumination | Bake offline com o Blender Render (Light Probe Group), 6 lóbulos num atlas | Probe Volume em tempo real, Bake Probes (`.probes`) e SSGI | Temos, com outra abordagem |
| 2 | GPU Tessellation | Checkbox na cena, nível e distância por material | Não achado | Falta |
| 3 | Depth Pre-Pass | Checkbox `use_depth_prepass` | Opt-in, Clip e A2C ficam fora (−25% numa cena de grama) | Temos |
| 4 | Texture Arrays | Terreno com várias texturas num recurso só | `image_array(N)` no GLSL Script, com fallback (sem ganho de desempenho medido) | Temos |
| 5 | Grass Shader | Editado no Particle Editor, com LOD e iluminação | Foliage Shader no material, sem grass por partículas | Parcial |
| 6 | Terrain Quadtree (beta) | Operador `quadtree_terrain_add` (cria plano com simplificação no editor) | Não faremos agora: sem ganho que justifique (2026-12-03) | Falta (NO-GO) |
| 7 | Color Grading | Painel: exposição, saturação, temperatura, contraste, lift/gain, cores de sombra, meio-tom e luz | Tonemap por filtro 2D e filtro de compositor no jogo | Presets Warm/Cool/Desaturated no compositor; sem temperatura/vibrance | Parcial+ |
| 8 | Volumetric Light | Passos, intensidade de ponto, spot e sol | Fog Volumetric com partículas de fumaça e fogo | Temos |
| 9 | Draw Call Debugger | Inspeciona os draw calls um a um | Draw Call Debugger no HUD (custo por draw e slider), além do Performance Report e Game Trace | Temos |
| 10 | HLOD | Gerar e atualizar na UI, 2 níveis | `anastacio_hlod.py` com troca por célula em C++ | Temos |
| 11 | Game Layers lock | Trava as camadas do jogo no editor | Pin das camadas do jogo no header e painel (`game_layers_unpin`), vence as camadas visíveis | Temos |
| 12 | Python Component menos chato | Trocar o script sem remover o componente | Botão Change Component Script mantém propriedades de mesmo nome e tipo | Temos |
| 13 | Range Armor integrado | Export simplificado e splash | Export to Desktop (substituiu o RangeArmor) | Temos |
| 14 | Interior Mapping | Shader de interiores falsos | Não achado | Preset `interior_mapping.glsl` (fachada plana alinhada aos eixos) | Temos (limitado) |
| 15 | Async Scene Preloading | Cena carrega em threads | `addScene(asynchronous=True)` e LibLoad com progresso e tela de loading | Temos |
| 16 | Async Conversion | Opção por objeto | Conversão em thread no carregamento; opção por objeto não achada | Parcial |
| 17 | CCD | Opção na UI (`use_ccd_rigid_body`, limiar, esfera) | `setCcdMotionThreshold`/`setCcdSweptSphereRadius` por objeto em Python; sem controle persistente na UI | CCD por objeto em Physics (`ae_ccd_*`), aplicado na conversão | Temos (por objeto) |
| 18 | Point Shadow | Sombra omnidirecional | Cubo de 6 passes, com aviso de custo na UI | Temos |
| 19 | Novo render loop e Tick Rate | Física e lógica independentes do render | `tick_rate` no DNA e na UI | Temos |
| 20 | Material Profile (Standard/Simple) | Shader leve para vegetação | Não achado | `use_simple_profile` em Material > Game (sem medição de GPU) | Temos (não medido) |
| 21 | Abrir projeto sem entrar no histórico (Ctrl) | Só Windows | Não achado | Ctrl ao abrir não grava no histórico (Windows e Linux) | Temos |
| 22 | Fix x16 preto na AMD | Corrigido | AA 16x dava tela preta na RX 6800M (máximo 8); o jogo agora limita ao máximo da placa (2026-12-03) | Temos |
| 23 | Fix crash do tema antigo | Corrigido | Salvar tema testado em background (2026-12-03), sem crash | Temos |
| 24 | Build Linux completo | Corrigido | Linux compila e roda, pacote Universal | Temos |

**Resumo:** 19 temos, 3 parciais, 2 faltam (atualizado em 2026-12-03) (11 e 17 reclassificados após revisão do Codex em 2026-12-02).

## O que só a Anastacio tem (pelo post)

SSGI, Probe Volume em tempo real, Smart Components, Logic Tree, Scene Doctor e HLOD por célula.

## Esforço dos que faltam (estimativa)

- **Pequenos:** Ctrl para abrir sem histórico (#21, exige propagar o modificador até a leitura) e CCD na UI (#17). Material Profile Simple (#20), Color Grading (#7) e Interior Mapping (#14) são protótipos de escopo a medir, não itens pequenos garantidos.
- **Médios:** Grass por partículas (#5), Async Conversion por objeto (#16).
- **Grandes:** GPU Tessellation (#2), Texture Arrays com Terrain Quadtree (#4 e #6), Interior Mapping (#14), Draw Call Debugger (#9).

## Pendências desta comparação

- Verificar com a 1.8 aberta sem janela os itens "Não verificado" (#12, #17, #22, #23).
- A demo `Range_1.8_Feature_Demo_v1_2911.range` ainda não foi aberta.
- Projeto de origem: build `RangeEngine1.8_stable_windows_weekly_build_29_11` e demo `Range_1.8_Feature_Demo_v1_2911`
  (fora do repositório, em `D:\`).
