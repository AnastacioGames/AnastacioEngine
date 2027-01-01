# Roadmap

Somente itens abertos, pendentes de validação ou explicitamente adiados ficam neste arquivo. Recursos
concluídos estão resumidos em [`../relatorio-melhorias-anastacioengine.md`](../relatorio-melhorias-anastacioengine.md)
e detalhados no [`changelog.md`](changelog.md) (histórico antigo em [`changelog-arquivo.md`](changelog-arquivo.md)).
Ao concluir um item, apague-o daqui e registre no changelog.

## Sumário

- [Investigação da exportação de vídeo e Film Grain](plano-exportacao-video-grain.md) — plano para revisão antes de implementar.

- [Web: microtravadas 0.7.x](#web-microtravadas-07x)
- [Editor de vídeo](#editor-de-vídeo)
- [Grama e partículas Hair da Range 1.8](#grama-e-partículas-hair-da-range-18-compatibilidade-provisória)
- [IA para criadores de jogos (MCP)](#ia-para-criadores-de-jogos-mcp)
- [Nodes GLSL por arquivo](#nodes-glsl-por-arquivo)
- [Mind Map](#mind-map)
- [Microfone](#microfone)
- [Luz e bake depois da 0.7.4](#luz-e-bake-depois-da-074)
- [Track Tool](#track-tool-pistas-e-vias)
- [Probe Volume GI](#probe-volume-gi-luz-indireta-por-grade-de-sondas)
- [Água realista](#água-realista)
- [TAA e upscaling](#taa-e-upscaling)
- [Efeitos pré-calculados](#efeitos-pré-calculados)
- [Scene Doctor](#scene-doctor-colisao-simplificada-fase-1)
- [Segunda revisão da frente 8](#segunda-revisão-da-frente-8)
- [Revisão de KX_Scene](#revisão-de-kx_scene)
- [Revisão de KX_GameObject](#revisão-de-kx_gameobject)
- [Revisão de SceneGraph e loop](#revisão-de-scenegraph-e-loop)
- [Atlas de materiais](#atlas-de-materiais)
- [Prioridade atual](#prioridade-atual)
  - [Estabilidade e criadores](#estabilidade-e-criadores-plano-de-2026-12-24)
  - [Carregamento mais rápido ("Cozinhar")](#carregamento-mais-rápido-cozinhar)
  - [Multiplayer nativo](#multiplayer-nativo)
  - [Web (WebGL/WebAssembly)](#web-webglwebassembly)
  - [VR no celular (Web, estilo Cardboard)](#vr-no-celular-web-estilo-cardboard)
  - [Idioma (English, Português, Español, Русский)](#idioma-english-português-español-русский)
  - [Linux x86_64](#linux-x86_64)
  - [Cutscene nativo](#cutscene-nativo)
  - [World Status](#world-status)
  - [World Sound (gerenciador de áudio nativo)](#world-sound-gerenciador-de-áudio-nativo)
  - [Animation Events](#animation-events)
  - [Vehicle System / Vehicle Lab](#vehicle-system--vehicle-lab)
  - [Destruição e explosões](#destruição-e-explosões)
  - [Deformação por impacto](#deformação-por-impacto)
  - [Câmera: foco, rastreio e Camera FX](#câmera-foco-rastreio-e-camera-fx)
  - [Logic Bricks → Python Component](#logic-bricks--python-component)
  - [Logic Tree (lógica por nós)](#logic-tree-lógica-por-nós)
  - [Android / iOS](#android--ios)
  - [Outros](#outros)
- [Performance](#performance)
- [Iluminação e gráficos](#iluminação-e-gráficos)
- [Validações manuais pendentes](#validações-manuais-pendentes)
- [Fora do escopo atual](#fora-do-escopo-atual)

## Web: microtravadas 0.7.x

Correção feita em 14/12 e publicada na 0.7.4 (ver [changelog](changelog.md)), falta o aceite. Relato do musikai (Discord, 11 e
12/12/2026), com `025_enemy_circle_respawn_blf.range` e um Ping Pong, que não temos aqui.

- Falta: aceite no navegador do usuário e resposta do musikai (Hz do monitor, navegador, `.range`).

## Editor de vídeo

Video Properties e Sequencer ([plano](sequencer-plano-clipchamp.md), [exportação](exportacao-video.md)), posteriores à 0.7.4.

- Aceito pelo usuário em 2027-01-01. Falta a primeira versão publicada (0.8.0).
- Exportação: rodar `tools/test_export_video_linux.sh` no Linux (libx264 10 bits), rodar no Windows o caso de 8 bits
  com grão e conferir a barra de progresso no editor.
- Tutoriais: V1 e V2 só testados no Linux com tela virtual (falta Windows e aceite); V3 a V7 por fazer
  ([plano](plano-tutoriais.md)).

## Grama e partículas Hair da Range 1.8 (compatibilidade provisória)

Implementado de 2026-12-06 a 08 (ver changelog): campos com os nomes da Range, Hair com render Object no jogo, Grass
Shader com LOD, flores, textura `IMAGE_ARRAY` e desenho em lote na 3D View. A demo da Range 1.8 roda a 60 FPS. Continua
provisório: foi feito pelo comportamento do programa, sem o código-fonte da Range 1.8.

- Falta: conferir Web e Android (sem aviso em `platform_limits.py`), "Object Color Channel" por camada do `IMAGE_ARRAY` e
  rever nomes e padrões quando o código da Range 1.8 sair.

## IA para criadores de jogos (MCP)

Ferramentas no repo `anastacio-docs`: MCP `anastacio-api` (referência da API), MCP `anastacio-criador` (editor,
jogo e Video Sequencer) e o skill `criar-jogo-anastacio`. O skill `api-anastacio` deste repo usa o primeiro.
O modo B (conectar no editor já aberto) é o addon **Controle por IA** (`source/release/scripts/addons/anastacio_controle_ia`).

- Falta o aceite visual do modo B ([plano](https://github.com/AnastacioGames/anastacio-docs/blob/main/docs/plano-ia-criador.md)).
- Assistente de IA dentro do editor: descartado por ora.
- `tools/testes_engine/controle.py` continua ferramenta interna dos agentes da engine; não é o MCP do criador.

## Nodes GLSL por arquivo

- Plano do formato concluído e aprovado com janela em 2026-11-11 ([shader-nodes.md](shader-nodes.md)): cabeçalho
  `@input/@param/@output`, GLSL Library, params `image`/`meshmap`, `in_<nome>(uv)`, `@shading`, `@surface`,
  reload do .glsl, `res()`, Node Groups e presets de material em .json, bake dos meshmaps (painel GLSL Mesh Maps,
  curvatura por quinas; teste em `tools/debug/cenas/medir_meshmap_bake.py`). Runtime e Web conferidos.
- Limites que ficaram (nenhum impede o uso):
  - curvatura/espessura/posição ainda em Python (1-4 s por mapa de 256 px numa Suzanne); AO e normal
    já usam o bake do Blender Internal (~0,2 s) e todos usam a malha com modificadores (2026-11-11);
  - imagens de Node Groups/presets .json guardadas só pelo nome (renomear quebra a ligação);
  - bits de componente em `info.w` da spec não implementados (ninguém usa).
- `in_<nome>(uv)` em subgrafo qualquer (hoje só Image Texture ligado direto): futuro.

## Mind Map

Etapas 1-9 de [plano-mind-map.md](plano-mind-map.md) aceitas com janela em 2026-11-12 (vínculos, tarefas, busca, área de transferência, grupo, PNG), com barra de botões por etapa e Open Link que mostra o alvo (439fa61ee). Falta só abrir um `.mm` real do FreeMind e abrir no FreeMind um arquivo exportado.

## Microfone

No `main`; plano em [plano-microfone-ui.md](plano-microfone-ui.md). Desktop aprovado com microfone físico; Web testada em Chrome com microfone simulado. APK e Chrome do celular
aprovados no Find X3 Pro em 2026-11-12 (permissão, gravar, tocar, efeitos).

## Retrorreflexão (placas e tecido refletivo)

`Material.retroreflection` testada no Windows (changelog de 2026-12-10). Falta conferir Web e Android. Sem fazer:
luz do ambiente.

## Luz e bake depois da 0.7.4

- **Volumetric Lighting:** no jogo e na 3D View (Windows), na Web (Chrome) e no Android (Find X3 Pro, 59-60 FPS).
- **Sombra em Area Lamp:** testada no Windows e no Linux. Falta a Web.
- **Bake em HIP (AMD):** experimental, fora da próxima versão ([releases](releases.md)). Falta testar em outras placas.

## Track Tool (pistas e vias)

- [Plano](plano-track-tool.md): F0-F5 implementadas (09718960: gerador por faixas, inclinação, terreno,
  decoração, prédios e `Range.track` em C++ com testes em `tools/debug/track_tool/`). Aceite com janela em
  2026-11-12 (Add > Track, Generate, inclinação pelo Bank and Points; o Tilt da curva é ignorado). Falta a F6
  (cruzamentos e bifurcações).
- [Light Probe Volumes na pista](plano-track-probes.md): P1-P3 feitas; Pista_4 a 60 fps na RX 6800M. Em andamento:
  luz guardada em `<cena>.probes` (23 de 119 volumes), teste de PC fraco e aceite visual. O export já leva o
  `.probes` no pacote, e o botão Bake Probes captura todos os volumes de uma vez (2026-11-11). Faltam o bake da
  Pista_4 inteira e o aceite com janela.

## Probe Volume GI (luz indireta por grade de sondas)

- [Plano](plano-probe-volume-gi.md): F1a-F4 implementadas (2026-11-03, até ccf26bd9). Faltam aceite visual com
  janela, iGPU real, Chebyshev no High, interruptor em Python e site. A luz vai no pacote como `.probes`, ao lado
  do jogo, em vez de ir no `.cooked`. Granulado do SSAO medido em 2026-11-11 com
  `tools/debug/cenas/medir_ssao_granulado.py`: grão de 0,14-0,16% e piscar de 0-0,3% (menos de 1 nível de cor
  em 8 bits). Achado menor: no chão liso o SSAO escurece cerca de 1,5% em faixas largas, visíveis só com a
  diferença ampliada.

## Água realista

Água nativa ([plano](plano-agua-realista.md)): fases 1 a 5 e Planar Reflection no `main`, depois da 0.7.4
(testadas no Windows e, desde 2026-12-27, na Web pelo Chrome e no Android; ver changelog de 2026-12-21 e 2026-12-27).

- Aceite do usuário em 2027-01-01. Falta: custo de GPU (passe principal 2,76 ms a 1080p na demo), avisos em
  `platform_limits.py` (na Web, os shaders levam ~17-24 s no Chrome com D3D11), medir no PC o ganho da
  Quality Simple (no Android, Adreno 660: ~24 → ~41 FPS), conferir o Auto em iPhone/iPad e testar GPU fraca, câmera ortográfica,
  split screen e MSAA.
- Reimplementar, sem copiar código ou texturas da Range.

## TAA e upscaling

- [Plano](plano-taa.md). Etapa 1 (TAA com jitter e reprojeção da câmera) implementada em 2026-11-01.
  Etapa 2 (movimento por objeto) implementada em 2026-11-11 para objetos rígidos e opacos, medida em cena
  controlada (`tools/debug/medir_taa_movimento.py`); falta o aceite visual com janela e um jogo real
  (RolimaRacer com câmera atrás do carro). Ainda sem vetor: GPU skinning, instancing, partículas e
  deformadores; ligar o TAA pelo Python numa cena que começou sem ele não cria o alvo. Etapa 3: upscaling.

## Efeitos pré-calculados

- Lua: superfície opcional implementada; pendentes avaliação visual, A/B em iGPU e persistência dos
  recursos no cooking. Estrelas/constelações e lens flare são as próximas etapas, ainda não implementadas.
  Escopo e limites em [efeitos-precalculados.md](efeitos-precalculados.md).

## Scene Doctor: colisao simplificada (fase 1)
- 2026-12-10, cena controlada: contatos de caixa, esfera, cilindro e cápsula a até 0,013 da malha (raio 1);
  75 formas e 300 bolas, física 1,79 → 1,21 ms. Falta medir num jogo real.

- Regra Python implementada e validada em background: formas primitivas com encaixe >=85%, fix/revert
  e exclusoes conservadoras. Detalhes no relatorio de melhorias.
- Pendente: conferir contatos/folgas e medir custo de fisica em um jogo com objetos elegiveis.
  As 30 cenas do RolimaRacer auditadas nao tiveram sugestoes; o arquivo permaneceu intacto.
- Proxy de colisao e mudancas no `.cooked` continuam fora desta fase.

- Aviso de arquivo antigo (Scene Doctor): pendente testar o aviso da cápsula legada, o aviso de arquivo mais
  novo e o diálogo numa janela visível; atualizar `CURRENT_RANGE_VERSION` a cada versão nova (o teste
  `teste_scene_doctor_legado.py` avisa se esquecer).

## Segunda revisão da frente 8

- EXP-03 resolvido (2026-12-13): a opção "Overwrite 'lib' folder" era inerte e foi removida da interface do export; `WriteRuntime` mantém o parâmetro por compatibilidade.

## Revisão de KX_Scene

- [Revisão e correções](revisao-kx-scene.md): SCN-01 a 07 corrigidos em 2026-12-03; culling de atividade
  após `LibLoad` conferido no player, assim como a navmesh dinâmica; o Steering Actuator após o merge e a
  validade de objetos após callbacks de animação também foram corrigidos.

## Revisão de KX_GameObject

- Réplicas herdam callbacks de colisão e parâmetros de veículo; chão das partículas removido e `LibFree`
  com LOD corrigidos (2026-12-03);
  [análise e correções do núcleo](revisao-kx-gameobject.md).
- Helper comum de parsing corrigido e 25 usos conferidos; [revisão](revisao-parser-python.md).
  Editor/player compilados e validados; regressões passaram.
- Sincronização imediata de `worldTransform`/`localTransform` e proxy de partículas retido corrigidos em
  2026-12-03 ([análise e correções dos bindings](revisao-kx-gameobject-python.md)).

## Revisão de SceneGraph e loop

- [Relatório](revisao-scenegraph-loop.md): SG-01 a 06, CLK-01 a 05, ANI-01 e INP-01 a 03 corrigidos
  (2026-10-26 e 27). Falta a conferência com janela: joystick com controle real (INP-01/02/03),
  `setTimeScale` no RolimaRacer e o render da recuperação de passos atrasados numa cena parada (ANI-01),
  com skinning, ImageRender e interação com corpos dinâmicos.

## Atlas de materiais

- [Ferramenta nativa e plano](material-atlas-plan.md): primeira versão para um mesh com materiais PBR opacos. Pendente: usuário validar no jogo real, Escape físico/fechamento da janela, Linux e integração GI com denoise/light volume. GPU OpenCL, Undo/Redo automático na conclusão modal, restauração persistente, cancelamento via API/rollback, Web no navegador e bakes de GI nas duas ordens passaram em cena controlada. Próximas peças, após revisão: materiais legados, vários objetos, transparência e grafos mais amplos; combinação direta sem bake permanece futura.

## Transições de cena prontas

Passo 1 feito (`logic.transitionScene`, doze efeitos, testado no Windows e na Web; changelog 2026-12-04). Falta:
testar no celular e no jogo embutido no editor; galeria com miniaturas;
cutscene; mais efeitos do gl-transitions (conferir a licença de cada arquivo) com galeria.

## Prioridade atual

- Shape keys: valor salvo sem ação corrigido e testado no Windows em 2026-12-13. Falta testar objeto com pai armadura
  e key controlada por driver.
- Da validação de 2026-12-13 no Windows, falta a olho: console do Standalone Player ([checklist](checklist-testes-windows.md),
  seção 2) e painel do Save As Runtime.
- **Windows: conferir com janela** o que entrou via Linux (FFmpeg 5+/OpenColorIO 2.x/ImGui): export de vídeo,
  video texture, views do Color Management (Filmic etc.), menu ImGui no jogo (fonte e `imgui.ini` ao lado do
  executável) e bake de lightmap. Build e `ctest` 15/15 no Windows já passaram (2026-10-23 e 2026-10-24).
- Migração Windows: editor `AnastacioEngine.exe` e player `AnastacioRuntime.exe` compilados.
  Cooking, standalone pelo editor e export nativo passaram em cena controlada; usuário
  confirmou que o jogo funciona após a migração. Pendente: console,
  Steam/LAN, associações HKCU/HKLM e Windows sem Visual Studio; [plano](executable-rename-plan.md).
  Linux e artefatos Web/Android mantêm nomes anteriores.

### Estabilidade e criadores (plano de 2026-12-24)

Ordem combinada:

1. **Testes automáticos no CI do Linux:** o job `game-tests` roda os casos de `tools/testes_engine/ci_linux.txt`.
   Falta triar os que ficaram de fora e passar para a lista o que for consertado:
   - `jogo_interior_impostor`: com um Sol na cena, o cartão do impostor desaparece (variante `pbr_sol`);
     confirmar com GPU.
   - `jogo_particulas_setup`, `editor_previa_particulas*`: sob llvmpipe o jogo não desenha partículas;
     `_edicao` não reflete a edição da curva.
   - `editor_previa_baked_lighting`: vista Material preta com Baked Lighting. A confirmar também com GPU: com
     o céu atmosférico padrão e Environment Lighting, a vista Material não mostra os objetos.
   - `jogo_exportado`: precisa do pacote de release (Python incluído).
   - `jogo_transicao_cena`: falha em máquina carregada (amostra do crossfade); confirmar no CI.
2. **Mensagens de erro em vez de crash:** o caso do `numpy` está resolvido; o fuzz da API Python terminou.
3. **Criadores:** falta testar à mão o ecrã de erros do pré-voo Web (pacote real,
   Windows) e os avisos novos do Scene Doctor no painel.
4. **Plataformas:** export Linux verificado sob Xvfb; falta publicar o `Launcher` recompilado, validar em máquina
   limpa com GPU e reduzir o `lib/` do jogo (435 MB). Falta refazer o pacote Linux com `web/`.
5. **Performance:** só o lado da CPU.

### Carregamento mais rápido ("Cozinhar")

- RangeArmor: preparo de `.cooked` na exportação, opção de exportar sem cache, staging e launcher
  Windows atualizado passaram em cena controlada e pacote extraído. Pendente: jogo real,
  Linux/outra GPU e migração dos runtimes dos projetos antigos; [plano](rangearmor-update-plan.md).
  Cópia da instalação real, Cook e execução pelo player copiado passaram em caminho com
  espaço/acento. Destino não ASCII em `ANASTACIO_COOK` corrigido (lido em UTF-16 no Windows, 2026-10-21).
  Painel Rust recompilado com tratamento de exit code; 26 testes e abertura/fechamento
  passaram. Exportação pela GUI e diagnóstico de falha passaram em cena controlada;
  export comprimido pela GUI também passou, com execução do ZIP extraído e uso do cache.
  Usuário confirmou execução do jogo; falta validar LibLoad, benefício do cache no jogo
  real e outras plataformas/GPU. Pacotes locais sem símbolos de debug foram extraídos e
  executados; permanece validação em Windows limpo antes de publicar.

Plano: arquivo `.cooked` preparado para o jogo ao lado do `.range`, com fallback para o cru. Etapas 1 (medição
`[Load]`) e 2 (cache de shader GLSL, merge do LibLoad só com materiais novos) feitas em 2026-10-03; comparação
visual automática sem diferenças atribuíveis ao cache. Biblioteca GLSL enxuta por shader (só as funções
usadas) também feita: compilação ~4× mais rápida, imagens idênticas. Falta o usuário conferir jogos reais.

Aberto:

- Fast Shader Loading (valores como uniform) é opção no painel Render, desligada por padrão: carrega muito
  mais rápido, mas custa ~45% do FPS em cena pesada. Ideia aberta: uniform só para materiais repetidos (mesma
  estrutura) e constante para os únicos.
- Etapa 4 parcial (2026-10-03, sem formato novo): normais/tangentes e BVH de física compartilhadas entre malhas
  de conteúdo igual (800 esferas: conversão 2,9 s → 0,8 s). Malhas únicas ainda calculam tudo; guardar pronto
  exigiria o `.cooked`.
- `.cooked` começou (2026-10-07): pontos do Convex Hull gravados ao jogar o `.blend` e copiados pelo Export
  Game (física 1,6 s → 0,04 s no teste de 12 objetos). Binário dos shaders de material também (310 → 3 ms);
  com o botão Cook o LibLoad do teste foi de 2,4 s → 0,47 s. Buffers de malha (2026-10-08): malhas com
  10 mil loops ou mais guardam de que loop vem cada vértice e os índices; LibLoad do teste 850 → 295 ms.
  Tangentes cozidas também (2026-10-08): malha do teste 32 → 4 ms. Sem mínimo de loops: 200 malhas de 112 loops 45 → 21 ms. Normais e BVH de física cozidas: 200 malhas de 8 064 loops 1 820 → 259 ms. Falta conferir num jogo real. Jogo exportado guarda os shaders num cache do
  usuário e aquece todos na primeira abertura em cada GPU/driver, com tela de texto (sem barra de progresso).
- Texturas (2026-10-03): PNG decodificados em paralelo, 80 imagens 2048² 2,2 s → 0,7 s. O resto é upload
  serial na GPU. [Preparar texturas DDS](plano-texturas-dds.md), no main: derivados fora do `.cooked`,
  upload BC1/BC3 e fallback RGBA8 passaram no player em cena controlada. Build final do editor/player,
  regressao completa incluindo PREMUL e conferencia visual da textura alpha pelo usuario passaram.
  Pendente: visual no jogo real, load/VRAM no RolimaRacer/iGPU e execucao Linux.
  Cena de 24 texturas 2048² (2026-12-10): DDS contra PNG, primeiro quadro 3,68 → 3,31 s, RAM 1 697 → 757 MB,
  VRAM 702 → 346 MB.
  Marco 4 no main (2026-10-22): DXT POT carrega so os blocos, sem RGBA na CPU; pixels decodificados
  sob demanda (Python, pintura, VideoTexture, fallback sem S3TC). Falta medir load/RAM/VRAM contra PNG.
- Preparar Audio (2026-10-22, no main): OGG Vorbis q5/q4 por encoder externo (FFmpeg com libvorbis),
  streaming dos longos. Export runtime/RangeArmor monta copias de todos os `.range` da pasta (LibLoad
  incluso) com DDS e audio. Falta ouvir no jogo, LibLoad em gameplay e medir pacote real do RolimaRacer.
- Tela de loading do LibLoad (2026-10-03): `asynchronous=True` agora tem progresso real (conversão por
  objeto, depois texturas e shaders um a um) e o merge se espalha em frames de ~8 ms. Falta o usuário testar
  num jogo real; a abertura/link do arquivo ainda é síncrona. Luz nova recompila a cena uma vez só depois
  de todas as bibliotecas da fila (20 arquivos com lâmpada: 9,8 s → 5,6 s); sobra o custo de compilar ~15 ms por
  shader com muitas luzes. `Range.logic.setLibLoadFrameBudget(30)` na tela de loading: 5,3 s → 3,6 s. Ideia aberta:
  com lâmpada, cada material novo compila duas vezes; esconder os objetos até a recompilação final cortaria ~metade.
  Compilação paralela no driver testada e descartada (despacho já custa ~4 ms por shader).
- Cena com tela de loading (2026-10-03): `addScene(nome, 0, asynchronous=True)` compila os shaders aos poucos e só
  então põe a cena na lista; aplicado no `BrainCore` do RolimaRacer. Falta o usuário testar no jogo.
- Último caso (decisão do usuário): etapa 3, `.cooked` v1 (`.range` enxuto + texturas DDS), interruptor e
  status na UI. Só se o `[Load]` ainda mostrar ganho a buscar.

Cache de shader em disco (`glProgramBinary`): o teste de 2026-10-03 (200 esferas) foi descartado, porque o cache
do driver NVIDIA era mais rápido naquele caso. Voltou em 2026-10-07 junto com o `.cooked` e está em uso: binários
no `.cooked`, no cache do usuário do jogo exportado e no cache do editor. Desde 2026-12-04 o cache do usuário
apaga arquivos sem uso há 60 dias e se limita a 2 GB.

### Multiplayer nativo

Núcleo (`source/source/gameengine/Network/`, frentes A–J), integração na engine (`KX_NetworkManager`,
`Range.network`, `--server` headless, predição, RPC, troca de cena) e runtime Web com WebSocket estão na main e
validados no Linux e no Windows. Plano em [`multiplayer-plan.md`](multiplayer-plan.md), contrato em
[`multiplayer-protocol.md`](multiplayer-protocol.md), registro técnico em
[`NOTES-engine.md`](../source/source/gameengine/Network/NOTES-engine.md).

Aberto:

- Guia multiplayer do site — incluir a criação do personagem do host local. O exemplo usa apenas
  `on_player_join`, disparado para os clientes que entram. [Teste no Linux](linux-build.md#guia-multiplayer-no-linux).

- **Complemento Steam** (Windows implementado, SDK 1.55, `Range.network.steam`;
  [guia](steam-complement-development.md),
  [plano](steam-multiplayer-plan.md)). Pendentes: dois jogadores em redes distintas com relay confirmado,
  convites aberto/fechado, corrida real com carros e saída/reentrada, AppID comercial, revisão de
  distribuição, Linux, conquistas e avaliação visual no RolimaRacer. Web segue com WebSocket; não há cross-play Steam.
- `scene-change` não tem cenário no `run_net_test_win.sh` (só no Linux).
- IPv6: o build é `ENET_IPV4_ONLY`; dual-stack compila e funciona entre dispositivos, mas `::1` falha nesta
  máquina Windows por configuração local de rede (Hyper-V/WSL), não por código.
- Predição de veículo fora da v1 (só interpolação); replay completo do Bullet fica para pós-v1.

### Web (WebGL/WebAssembly)

Estado: runtime Web com render, entrada (teclado, mouse, gamepad, toque), save (IDBFS), áudio, troca de cenas
e Python; validador, pré-voo e empacotamento prontos. Planos: [web-profile-validation-plan.md](web-profile-validation-plan.md),
[web-deploy.md](web-deploy.md), [web-remaining-execution-plan.md](web-remaining-execution-plan.md).

Aberto:

- **Pacote Linux com `web/`:** o runtime passa de ponta a ponta no Chrome headless; falta refazer o pacote
  de release Linux com `web/` (o atual usa `SKIP_WEB=1`).
- **Pré-voo M1:** falta testar o ecrã de erros com um pacote Web real e no Windows.
- **M4 (picos de frame no celular) adiado** em 2026-09-23: reabrir só se um jogo com filtros 2D medir mal.
- **Reverb Area:** validar ouvindo no jogo real; no Web o EFX não existe no backend SDL (sem diferença audível,
  confirmado em 2026-10-07). Falta desenhar no viewport a zona de efeito total.
- **Áudio 3D/efeitos OpenAL** e `Sound.data()`/`buffer()` (sem numpy): só se algum jogo precisar.
- **Filtros 2D:** refinamento visual e custo de múltiplos passes ficam para depois; opcionais na Internet.

### VR no celular (Web, estilo Cardboard)

Estado: pose da cabeça pelo `deviceorientation`, head tracking
na câmera, distorção de lente no Side-by-Side e botão "Entrar em VR". OpenXR (headset) adiado até haver hardware.

### Idioma (English, Português, Español, Русский)

Editor compilado com i18n e painel Web traduzido no Windows (ver changelog de 2026-09-20). Pendente:

- Conferir na janela real do Windows: Preferências > System > **International Fonts**, escolher **Language** e ligar
  **Interface**; ver fonte, acentos e o menu (Default, English, Português, Español, Русский; cirílico depende da fonte Roboto). Decidir se o padrão de fábrica deve vir
  com a tradução ligada (hoje segue o 2.79: desligada).
- Auditoria: `RangeEngine -b --python tools/tests/web_profile/i18n_audit.py -- <idioma> [saida.txt]` lista textos sem
  tradução. Restam lacunas do catálogo do Blender 2.79 (pt_BR ~455, es ~511, ru ~1 124). Textos fixos dos layouts Python
  (`layout.label(text=...)` etc.): scan estático em `i18n_scan_labels.py` e traduções em `translations_labels.py`
  (2026-09-24; restam só nomes próprios, códigos e palavras iguais nas duas línguas). Textos em C fora do RNA
  (`IFACE_`/`TIP_`/`N_`): scan em `i18n_scan_c.py` e traduções em `translations_c.py` (2026-09-24; em pt/es restam
  códigos e nomes; no ru, 90 lacunas do catálogo russo do Blender). O russo (e o es) de `translations_ui.py`, `translations_labels.py` e `translations_c.py` precisa de revisão nativa.
- Complemento dos catálogos `.po` ausente do MO instalado: 436 entradas pt_BR e 493 es foram carregadas por
  `translations_catalog.py` (2026-09-24). Na auditoria de fonte, as lacunas passaram de 1 279 para 1 030 (pt_BR) e
  de 1 336 para 1 089 (es); o restante inclui identificadores, ícones e termos técnicos/iguais ao inglês.
- Mensagens das regras Web traduzidas (2026-09-23, `translations_rules.py`; es/ru pedem revisão nativa). Textos em
  português dos operadores da Range (flowmenu: editor externo e assistente de componente; veículo; partículas)
  passaram ao inglês com tradução (2026-09-24, bloco `MESSAGES` de `translations_labels.py`), inclusive o addon opcional
  `addon_editor_shot_tool.py` (a cópia antiga em `tools/ProjetoCutscene` ficou como estava). As mensagens `self.report` do flowmenu e do veículo já passam por `tip_()`.
- Linux: `linux-editor` recompilado com `WITH_INTERNATIONAL=ON` e `engine_i18n.py` com 36 ok (2026-09-26); os
  `blender.mo` (pt_BR, pt, es, ru) saem em `bin/2.79/datafiles/locale/` e o `package-runtime.sh` copia o `bin`
  inteiro. Seletor de idioma conferido na janela pelo usuario (2026-09-26).
- Roteiros manuais citam os botões pelo nome em português; em inglês são Validate Web, Export Web, Open in browser.

### Linux x86_64

`RangeRuntime` e `RangeEngine` compilam e rodam em Linux nativo; pacote compilado em container Ubuntu 22.04
(glibc 2.35) com as `.so` em `lib/`. Ver [linux-build.md](linux-build.md). Pendente:

- **KTX2 / Basis Universal no Linux (2026-11-05) — testar na outra máquina:** só compilado e testado no Windows e na Web.
  (1) Recompilar `RangeEngine` e `RangeRuntime` (o `extern/basis_universal` entra com encoder; fora do MSVC usa
  `-w -fno-strict-aliasing` e SSE desligado). (2) Rodar `RangeEngine -b --factory-startup --python
  tools/debug/cenas/criar_cena_dds.py -- /tmp/dds` e ver `DDS_SCENE_CREATED`. (3) No editor, Game > Performance >
  Prepare Textures numa cena com textura de cor e normal map e exportar a Web com **Prepared textures = KTX2**: deve
  criar `//textures_ktx2/`. (4) Rodar o jogo no `AnastacioRuntime`: o log deve mostrar `KTX2: GPU formats BC1/BC3 BC5`
  e o relevo da normal map igual ao Windows. (5) Opcional: `tools/debug/cenas/criar_cena_web_carga.py` (exporta
  KTX2 e DDS, ~6 min) e abrir os dois pacotes no Chrome do Linux.
- **Export RangeArmor no Linux (musikai/Fumangy, 2026-10-20) — fazer ao abrir no Linux**: corrigido no
  código, falta validar lá. (1) Gerar o pacote com `tools/linux/package-runtime.sh` e conferir que
  `2.79/python/bin/python3.11` está dentro e roda fora da máquina de build (sem `/opt/anastacio-python311`).
  (2) Recompilar o painel no container (`stage_rangearmor_linux.sh`) e criar um New Project: `EngineLinux64`
  deve vir `./engine/Linux64/AnastacioRuntime`. (3) Exportar pelo botão de um clique do editor um `.range`
  qualquer, inclusive com config.json antigo (`python3.10`/`RangeRuntime`). Depois publicar como 0.5.4.
- **Confirmações de usuários do Discord:** Fumangy no Ubuntu 26.04 (dependências, desde 0.4.5); Kitsuy com
  `.mp3`/`.ogg` e `colormanagement` (0.4.6), clone limpo + presets e `setHalfAnimations(1)` no build próprio;
  mandar ao Kitsuy o build com as correções de 2026-09-28.
- **Zip Windows 0.4.4 refeito com `/`:** falta abrir os `.exe` da cópia extraída e subir o asset
  (`gh release upload --clobber`). Não usar `Compress-Archive` do PowerShell 5.1.
- **API float/int/bool do Kitsuy** (`m_float1..9` etc., 2026-09-29): não integrada. Perguntar o caso de uso e,
  se valer, propor propriedades tipadas com nome ou um vetor `own.data`.
- **Cycles OpenCL no Linux com GPU AMD:** sem máquina para testar (WSL não serve). Roteiro: Preferences > System >
  Cycles Compute Device = OpenCL, Render Device = GPU Compute, renderizar a cena padrão e bake de AO comparando com
  a CPU. Cubins CUDA sm_75/86/89/120 no release, só sm_120 testado em hardware. OSL desligado.
- **FFmpeg 5+/OpenColorIO 2.x (2026-10-13):** compila no Ubuntu 24.04 e no Windows; os presets Linux ligam o FFmpeg desde 2026-12-18, mas nenhum release publicado tem ainda (até a 0.7.4 o Video Player não roda no Linux); falta o CI/Linux compilar e testar com `tools/linux/video_texture_test.py`.

### Cutscene nativo

Fases 0–2 e 4–5 implementadas; validação manual (Play → Stop → Play e standalone) aceita em 2026-09-20.
Aberto: Fase 3 (ícones PNG próprios, sem substituir os `ZOOMIN`/`ZOOMOUT`). Ver
[plano](cutscene-native-integration-plan.md) e [roteiro](cutscene-native-example.md).
Evento Camera Path (2026-09-30): falta relinkar `RangeEngine` e o usuário testar no jogo. Export/import JSON cobre
os 18 tipos de evento (schema 2) e o Wait Trigger é liberado por mensagem ou `scene.release_cutscene_trigger()`
(branch `cutscene/events`, 2026-10-04, testes headless no Linux passaram; falta o usuário testar no Windows/jogo
real). Pendente: liberar por propriedade (decisão em aberto, ver [notas](notes-cutscene-events.md)).
Diálogo na tela (Text Object, Speaker, Wait for Advance), voz e corte nativo de câmera feitos em 2026-11-01
(ver changelog); `tools/create_cutscene_story_example.py` testado no player Windows em 2026-11-29 (sem ouvir a voz). Próximos:
transição suave entre câmeras (hoje só corte seco) e animação de NPC por evento. Pular (Tab/Start), Fade e
Letterbox também feitos em 2026-11-01; vistos no Windows em 2026-11-29 (Tab testado; Start do controle não).

### Gravação de movimento (Rec Play)

Plano escrito em 2026-11-06: botão próprio com ícone de gravação, captura ao vivo do personagem, saída em
keyframes e em take próprio, gravação em camadas. Painel Motion Recording (só configuração) na aba Render em
2026-11-06. Fases 1, 2 (captura e Action) e 2.5 (Takes, Max Duration, contador) feitas em 2026-11-06; 2.6 (Play Take no Cutscene), 3 (filhos e NLA) 4 (WASD e contagem), 5 (camadas, Watch, Rerecord), 6 (Movie) e 7 (Take em DNA, reprodução exata; pose por osso só reservada) também; próxima: Fase 8. Ver [plano](gravacao-de-movimento-plan.md).
Blocos 1 e 2 do [roteiro](rec-play-roteiro-teste.md) aceitos com janela em 2026-11-12 (com Play on Start e o fix do arraste rápido); blocos 3 e 4 aceitos em 2026-11-13 (Stop/Skip agora desligam a animação do Take, 1cd768d2e); blocos 5-7 conferidos por script em 2026-11-29 (`tools/debug/rec_blocos567.py`), sem aceite com janela. Falta também conferir à mão F10/Esc durante a gravação, personagem físico e objeto parentado a osso, e capturar a pose por osso. Animação com Sample Rate baixo corrigida no mesmo dia (registrada em todo passo).

### World Status

Causa raiz achada e corrigida em 2026-09-20 (o World do `startup.blend` não passava por `BKE_world_init`); as oito
propriedades aparecem em `scene.world.properties` num File > New. Painel Global Properties aceito pelo usuário na janela
do editor (2026-09-20). Nomes passados para inglês em 2026-09-25 (`horario_sol` virou `sun_hour`); File > New
conferido por script e print em 2026-11-29. Ver changelog, seções "World Status".

### World Sound (gerenciador de áudio nativo)

Etapas 1 e 2 feitas em 2026-10-12 (aba no editor, `KX_AudioManager`, `Range.audio`; ver changelog e relatório).
Pendente:

- **Ouvir no jogo real**: só a parte sem som foi testada (registro, API, troca de cena, em `--server`). Falta o
  usuário conferir a aba na janela e ouvir crossfade, avanço da playlist, pausa/retomada e o eco das Reverb
  Areas em Music/Ambient (som 2D com efeito OpenAL nunca foi ouvido aqui). Cena:
  `tools/debug/cenas/criar_cena_world_sound.py`.
- **Etapa 3 (comando por mensagem)** feita em 2026-10-24; falta ouvir `play`/`next`/`stop` por mensagem com janela.
- Escopo fechado pelo usuário em 2026-10-12: só os módulos Music e Ambient. Efeitos e fala continuam nos
  próprios objetos (Speaker / Sound actuator); não haverá módulos Efeitos nem Voz.
- Depois: salvar volumes do jogador, música atravessando a carga de outro `.range`, conferir se o export
  Web/Android leva os áudios externos.

### Animation Events

Revisados em 2026-09-25 (crashes, threads, sensor, painel; ver changelog). Testes headless do editor e do runtime
passaram. Falta o usuário validar o painel na janela do editor e um jogo real com Animation Events (callback Python
e sensor Animation Event).

### Vehicle System / Vehicle Lab

[Ragdoll — plano de evolução](ragdoll-modernization-plan.md) (2026-10-14):
módulos confirmados e dois scripts do RolimaRacer corrigidos; 100 ciclos por cada um
dos quatro rigs reais passaram no player (20/20/22/23 corpos), além de regressão de
menu, Active inicial e falha de alvo. Usuário validou os scripts no jogo; rodada
`194141` teve três inputs, dois impactos, cinco retornos, sem erros ou SPIKE próximo.
Novo addon de [autoria](ragdoll-authoring.md) com prévia por osso, caixas, geração
transacional e Undo/Redo passou no editor; usuário validou a prévia em rig próprio.
Collections por armature organizam corpos e empties, com persistência e Undo/Redo
verificados; painel acessível pela armature em Object Mode ou por um objeto gerado.
Addon legado removido do fonte/instalação a pedido do usuário; scripts do jogo preservados.
Novo [componente comum](ragdoll-runtime.md) passou em cinco rigs simultâneos, 100 ciclos
por modo FREE/ANCHOR, Active inicial, NPC permanente, retorno automático, herança
angular/linear, bloqueio/veto de retorno e Undo/Redo da preparação completa. Demo com
cinco humanoides/50 corpos passou 370 frames. Presets Duro/Equilibrado/Leve, massa e
juntas por osso implementados. Pendentes: avaliação visual dos presets/personagem real,
migração do adaptador RolimaRacer, colisões configuráveis, cápsulas/Character, volume
de retorno em cenários complexos, blend/animação de levantar, instâncias por grupo e
exportadores/Web. Não houve C++ novo; adicionar somente por limitação demonstrada.
Baseline: duas rodadas com picos dominados por `endframe.swap`. Instrumentação opt-in dos
scripts validada em jogo real: rodada `20261014-192125`, três inputs e três impactos,
seis retornos sem erros; nenhum SPIKE nas janelas das quedas. Ativação do componente
0,436–0,538 ms (20 corpos), retorno do controlador até 1,076 ms; pausas longas entre
quedas dominadas por swap. Esse baseline é do componente legado corrigido; não é
benchmark do novo núcleo. Refinamentos e validações restantes estão indicados acima.
Ver [eventos](engine-profiling.md#eventos-de-ragdoll-do-rolimaracer).

[Plano revisado de veículos](vehicle-system-plan-2.md) (2026-10-22): integração
proposta com Smart Components e reaproveitamento do controlador avançado do
RolimaRacer. Pendentes: V0 baseline em cena e contrato de configuração/entrada;
V1 modernizar o componente básico; V2 extrair assists arcade por etapas;
V3 presets/documentação; V4 adaptador e validação no jogo real. As antigas fases
A/B/C já estão no código e saem do inventário de recursos ausentes; validações
específicas de dirigibilidade continuam necessárias. Primeiro lote V1: campos
tipados, diagnóstico e gizmos no básico; demo/template alinhados, 25 checagens
de editor e smoke no player (força legada e torque/câmbio) PASS. V2: assists arcade (drift, boost, estabilização)
testados em cena controlada em 2026-12-04; faltam ajuste e dirigibilidade pelo usuário, comparação no jogo real e
custo por componente. V0 ganhou
inventário dos cinco veículos salvos do RolimaRacer, sem alterar o jogo. Pendentes
na V1: preparação com Undo/Redo e avaliação com janela; V0–V4 não estão fechadas.
Início V2: controlador arcade com LUT de direção do RolimaRacer, comandos externos
e botão próprio; editor e player força/torque PASS; jogo original preservado.

### Destruição e explosões

Plano aprovado em 2026-09-29; F0 (DNA, RNA e painéis), F1 (Generate Fragments), F2 (quebra por colisão e `shatter()` no runtime), F3 (`scene.explode()`, pavio, impacto, cadeia, Effect e `detonate()`), F4 (Max Debris, `onBreak`/`onExplode`, impulso por massa nos pedaços) e F5 (demo em `source/release/demos/Destruction/`, API no `.rst`) prontas; quebra da parede e explosão dos barris vistas no player em 2026-11-29; falta o usuário jogar a demo e ajustar a sensação: objetos
pré-fraturados (Cell Fracture) e explosivos, com os painéis Destruction e Explosive na aba Physics e
`scene.explode()`, em fases F0–F5. Protótipo Python validado por teste automático no runtime
0.4.5 (fora do git, em `tools/ADD na engine anastacioEngine/`).

Em 2026-10-12 o painel Explosive ganhou Particle Explosion (5 tamanhos, estilos Fire/Electric/Concrete/Water, cores e
quantidades), Ground Mark (decal no chão) e Mark Nearby Objects, todos com binding Python em `KX_GameObject` (ver
changelog). Light Flash (clarão de luz) feito em 2026-10-21; falta o usuário conferir no editor (lâmpada some ao parar o jogo) e na demo.

### Deformação por impacto

Implementada em 2026-10-02 (painel Deformation, `KX_DentDeformer`, `dent()`/`resetDent()`; ver changelog). Impacto e
colisão testados no player com `tools/create_dent_test.py` em 2026-11-29; o `dent()` por Python foi visto na malha,
sem medir a colisão depois. Falta ajustar a sensação numa cena real (lataria de carro). Possível v2: máscara de
amassado na cor de vértice para o material misturar tinta arranhada.

### Câmera: foco, rastreio e Camera FX

Implementado em 2026-09-29 (fases 1 a 5 do plano original); referência em [camera-fx.md](camera-fx.md).
Validado no `RangeRuntime` com `tools/create_camera_fx_scene.py` (foco por propriedade, Drone, shake, fallback
após remover o alvo, efeitos desligados em jogo). Filtros vistos por print em 2026-11-29 (DOF, vinheta, fisheye, Drone, alvo removido). Pendente: custo medido
(`tc_filters2d`) no Rolima Racer; troca dos scripts do jogo fica para quando o usuário decidir.

### Logic Bricks → Python Component

Botão **To Python** no Logic Editor (`bl_operators/logic_to_python.py`), fases F1–F12 feitas (modos Component,
Module e Script; todos os bricks cobertos, exceto o controller Python, Add Object de camada ativa e Sound
empacotado). Cenas `tools/create_logic_convert_scene*.py`. Pendente:

- Usuário testar no editor com um objeto real lotado de bricks e num jogo real; bricks sem cobertura em jogo:
  Vibration, Screenshot, Load Config. Rótulos do brick Property vistos em português em 2026-11-29.
- Limites conhecidos: nos modos Module/Script outro controller Python que leia o objeto no mesmo quadro vê a
  mudança um quadro antes; Near/Radar medem até o centro (a engine usa esfera/cone físico) e só enxergam Actor
  com física.

### Logic Tree (lógica por nós)

[Plano v1](logic-tree-plan.md). F0 a F7 implementadas e testadas em background/runtime (2026-10-23);
complemento aos Logic Bricks, compila para bricks nativos. Cores, Active e painel N conferidos por print em
2026-11-29. Pendente: aceite do usuário com janela (teste dos 15 s "Espaço → pular"). Futuro na seção 20 do plano
(pinos de dado, Convert to Nodes para Expression/Xor/Xnor/Python Script).

### Android / iOS

Android v1 concluído (2026-09-24): APK/AAB com WebView embutindo o pacote Web, export pelo editor, release
assinado, controles por toque e sensores, validados em aparelho físico. Publicação na Play Console adiada por
decisão do usuário. Plano em [android-export-plan.md](android-export-plan.md) e
[android-touch-controls-plan.md](android-touch-controls-plan.md). Rota nativa (NDK) abandonada; iOS fora do escopo.

- **Alternância manual de controles para menus (2026-10-14):** layout `race` + alternância aprovados no APK do Find X3 Pro
  em 2026-11-12 (menu, retorno, rotação; demo `demos/ToqueCelular`). Aprovado no itch.io real (página em rascunho,
  PC e celular, opção mobile + paisagem) em 2026-11-12; falta o RolimaRacer real.
- **Web: reiniciar/trocar de jogo** (corrigido 2026-12-03, conferido no PC, no Chrome do celular e no APK com `tools/web/test-restart.py`): falta conferir num jogo real.
- ~~**Web: sons do World Sound no pacote**~~ — feito 2026-11-13 (`4e6dc03e`): slots iam com caminho absoluto (silêncio
  no celular); agora `//relativo` ou cópia `ws_<hash>` ao lado do .range. Manifesto lista `scripts/modules`
  (export de cena com UI Tree era bloqueado por WEB-PKG-003). Chuva aprovada no Chrome do Find X3 Pro. Fica de fora:
  World vindo de biblioteca vinculada.
- **Próximos testes no celular:** RolimaRacer + sessão longa; aparelho sem half float (precisa de outro celular).

### Personagem automático (Fuse → armature base)

Plano em [personagem-auto-rig-plan.md](personagem-auto-rig-plan.md) (2026-11-01): ligar malhas do Fuse numa armature
base do Mixamo sem passar pelo site, com materiais, LOD, ragdoll e grupo num botão. Pipeline completo; no RolimaRacer
os pilotos são carregados por LibLoad (`scripts/pilotos.py`) e há 9 novos no menu. Falta o aceite com janela e o
jogador da carreira/cutscene sem ragdoll; passo a passo para pilotos novos no plano. Os 18 retratos foram
regenerados com estúdio isolado/Lanczos e os dois menus validados em background (UV e aspecto corrigidos);
falta o aceite visual dos retratos pelo usuário.

### Pistas em arquivos separados (depois)

Ideia de 2026-11-01, deixada para depois dos pilotos. Hoje as pistas do RolimaRacer são cenas dentro do
`RolimaRacer.range` (165 MB), abertas por `addScene` assíncrono + `preloadScene`; `PISTA_PATH`/`set_track_path`
existem no `_prepareData` mas não são usados e a pasta `Track/` está vazia.
- Ganho: arquivo principal menor, cada pista editada sozinha, memória só da pista ativa (menos do que parece:
  o `addScene` já converte só a cena usada).
- Por que não é como os pilotos: o LibLoad mistura objetos na cena atual (perde céu/luz/névoa/física da cena
  da pista); dependências cruzadas (carros, `GroupAll_Pilotos`, partículas, overlays, props comuns); o `.cooked`
  é um por arquivo; LibLoad assíncrono já derrubou o jogo com armatures, e o síncrono travaria a tela de loading.
- Caminho sugerido: medir com UMA pista de teste (tempo de carga e memória contra o jeito atual). Se compensar,
  a engine ganha um "addScene de arquivo" (abre a cena de outro `.range` como cena própria, com o `.cooked` dela
  e progresso no loading), em vez de LibLoad puro.

### Outros

- **UI Tree, Block HUD Input / Freeze HUD (2026-12-20):** falta conferir Web/Android.
- **Associação de arquivos**: abrir `.blend` e `.range` direto com os executáveis adequados (instalação/registro
  no Windows, duplo clique).
  Registro/remoção (`-r`/`-u`) e comandos do Registro validados em 2026-09-24; falta somente validar o duplo clique no Explorer.
- **Export to Desktop (2026-11-16)**: primeira página vista em português por print em 2026-11-29; falta o aceite visual da janela com o usuário (temas e idiomas), exportar e
  abrir no Linux (bancada) e conferir o `Launcher` nos pacotes publicados sem o asset `RangeArmor-*`
  (0.7.3 e 0.7.4; no Linux ele precisa estar em `2.79/scripts/export_desktop/launcher/`).
- **Criptografia real dos arquivos do jogo**: o `.rasec` é só ofuscação com chave fixa. Estudar o SPINDLE
  (`SpindleEncryption.h`, caminho opcional do player) para uma chave por jogo; tarefa separada.
- **Auditoria de `source/blender`** ([relatório](relatorio-varredura-bugs-silenciosos.md)): os 26 itens têm
  correção ou descarte.
- **Auditoria do Cycles** ([relatório](relatorio-varredura-cycles.md)): CYC-001 a CYC-012 corrigidos; faltam as
  validações funcionais listadas no relatório (I/O injetado, corpus IES, cópias acima de 2 GiB em OpenCL).
- **Release**: antes da próxima distribuição, declarar se o fork sai como GPLv2-or-later ou GPLv3 e incluir o
  arquivo de licença correspondente na raiz/pacote.
- **Metaball no jogo (futuro, sem pressa)**: hoje o conversor (`BL_BlenderDataConversion.cpp`) ignora
  `OB_MBALL` e a metaball some no Play; a saída é Alt+C → Mesh. Proposta: converter a superfície em malha
  estática ao dar Play, como curva/texto (custo só no carregamento). Versão dinâmica (re-tessellar a cada
  frame) descartada por ora: pesada na CPU; só com caso de uso concreto, de preferência na GPU.
- **Compositing no jogo**: lotes aceitos com janela (2026-10-27). Texture nodes só como bake; Glare Kernel,
  Defocus pesado e Denoise ficam fora.
- **Faixa de efeitos/presets no Node Editor**: feita em todas as árvores (Compositing, Shader, Logic, UI),
  com abas e miniaturas; aprovada e enviada 2026-10-27. Falta: prévia ao vivo ao passar o mouse na
  miniatura, controles de 1-2 sliders por efeito e "Salvar como preset" (biblioteca do usuário).

## Performance

- **Game Trace ([game-trace.md](game-trace.md))** — fases 1 a 4 feitas (scripts/runtime no relatório e no
  launcher em 2026-10-24); culpado provável por frame lento no relatório (2026-11-01, falta conferir num trace real). Falta usar num jogo real com som (o `--server` não toca).
- **Depth Pre-Pass (opt-in, 2026-12-01):** feito e medido numa cena de grama (opaco -25% GPU, Alpha Clip -20% com exclusão); ver
  [changelog](changelog.md). Falta medir em jogo real (GPU skinning, Static Batch, TAA, A2C), shader mínimo de alfa para Clip e modo automático.
- **Static Batch:** Auto Static Batch medido em 2026-10-30 no benchmark da Thunder: igual ao manual e empatado
  com a Thunder ([batching estático e culling](batching-estatico-e-culling.md)). Ligado por padrão em cena nova desde 2026-10-30; aceito com janela em 2026-10-30.
- **Travadas do RolimaRacer (2026-10-10):** `Speed_FX` com Preload/Keep falta aplicar no `.range` do jogo. Abertos:
  picos longos no swap sem causa identificada; conferir de novo com 10 pilotos pelo menu (Game Trace, módulos
  `frames`, `shaders` e `profile`).
- **Trabalho repetido por frame:** contadores, detector (`61d35afc`) e `tools/check_trabalho_repetido.py` feitos.
  Falta rodar o detector nos jogos reais, parado e em movimento, com o usuário jogando (Game Trace, módulo `work`).
  Plano em [auditoria-trabalho-repetido.md](auditoria-trabalho-repetido.md); suspeitos e decisões em
  [auditoria-suspeitos.md](auditoria-suspeitos.md). Correções do nível 0 só compiladas, falta conferir em jogo.
- **Itens da auditoria ainda sem medição no jogo real** (detalhes em [auditoria-suspeitos.md](auditoria-suspeitos.md)
  e [resultados GL/RA](auditoria-claude-resultados.md)):
  - KX14: em cena controlada (2026-12-10), mudar `Text-Res` no jogo dá a mesma imagem de um texto criado já com o valor
    (texto centrado, 2 linhas; valor inválido mantém o anterior) e 400 textos com a propriedade rodam ao mesmo FPS que
    sem ela (~951). Falta o áudio 3D do `KX_Speaker` (Doppler, pausa).
  - RA3 ([plano](ra3-transparencia-plan.md)): aceito visualmente. Cena controlada (2026-12-10): malha com 22.500 quads
    `ALPHA_SORT` custa 0,34 ms por quadro sem mudar de direção contra 5,9 ms girando; com um material, mover câmera e
    objetos dá a mesma imagem de uma cena criada no destino. O **Auto Static Batch** errava a ordem entre objetos transparentes; materiais `Alpha Blend` e `Alpha Sort` saíram do
    lote automático (mesma cena: 5411 pixels de diferença → 0 nos dois; custo com 1500 objetos transparentes: 1,7 → 4,1 ms,
    3 → 865 draw calls). Sombra e Planar Reflection conferidos (2026-12-10). Falta o jogo real.
  - RA2 e Damage/GP8: falta benchmark/visual no jogo e avaliar cache das inversas por draw.
  - KX11/RA9: em cena controlada (2026-12-10), mover e escalar Point, Spot, Sun com CSM e Area durante o jogo dá a
    mesma imagem de uma cena criada no destino; `spotsize` também, com **Constant Value > Lamp** desligado no material
    (ligado, o padrão, fixa o valor no shader). 12 Spots com sombra: ~1,6 ms parados e ~1,8 ms em movimento; Static Split
    no Sun com cascatas: 4,1 → 2,0 ms com 400 objetos, empate com 3000, mesma imagem. Falta o jogo real e visual.
  - KX10 (Auto Shadow): em cena controlada (2026-12-10), Spot e malha com armature atualizam a sombra como esperado
    e 16 Point com 1600 objetos parados vão de ~583 para ~813 FPS; mudanças de objetos, luz, cone e distância dão a mesma
    imagem da sombra refeita todo quadro. Camadas conferidas (Layer e Layer Shadow em Spot, Layer Shadow em Point,
    trocando a camada da lâmpada e adicionando objetos no jogo): mesma imagem. Visual aceito pelo usuário em cena de
    teste (2026-12-10). Falta o ganho no jogo real.
  - KX9: corrigido; estéreo, rastreio e tremor conferidos no player (2026-12-10), com correção do rastreio/tremor em
    estéreo. Falta visual. CV3, CV4 e KX8 conferidos no player (2026-12-10).
  - Environment Map **Realtime** (reflexo clássico) conferido (2026-12-10): Cube e Plane refletem e acompanham o
    movimento. A textura precisa de uma imagem 3:2 com faces em potência de 2 (ex.: 768x512), como no Blender
    original; com imagem quadrada o modo Cube sai preto e o console avisa "Incorrect envmap size".
  - GL2/GL3 (replicação): os 10 cenários locais de multiplayer passam (2026-12-10), com relevância (grade do GL3).
    Falta rede real entre máquinas e medir o ganho.
  - Adiados com motivo: PH1, PY7, LP3 (estéreo), LP9/LP10, GP3, GP7, SP6/SP7/SP9/SP10/SP11/SP14/SP15.
  - RA4: cena de instancing fecha após `endGame()` no `--server` e com janela (2026-11-29).
- **Uploads repetidos de estado no PBR (2026-10-08):** cache de probes ausentes (+20% FPS com 1600 objetos PBR) e
  da camada de objeto. Falta validar o visual no jogo com probes e veículo; sombras e luzes/IES seguem sem cache.
  Procedimento em [engine-profiling.md](engine-profiling.md).
- **Contadores de render para o usuário final:** `Range.logic.getRenderStats()` e o overlay ImGui já existem;
  decidir se vira um HUD próprio de FPS + contadores, ligável no painel Render. Painel ImGui do profiler e
  `Range.logic.getEngineProfile()` só se fizer falta.
- Avaliar folhagem e LOD na cena real; impostor e bake de atlas já existem.
- **Navmesh dinâmica:** passos 1–7 feitos e aceitos em 2026-09-28. Restam: o aviso de Create Obstacle sem navmesh
  dinâmica foi visto na tela em 2026-11-29; DetourCrowd fica para depois; segmentos de borda da Obstacle Simulation seguem
  os do build inicial.

### Vídeo no jogo (opcional)

Tela cheia sem cópia extra, FFmpeg 4.4.6, envio por PBO (material e tela cheia) e decodificação pela placa até 4K30 já feitos (ver [changelog](changelog.md), 24/12/2026).

- **Validar a decodificação pela placa (D3D11VA)** em Intel e outras integradas. Na NVIDIA,
  conferir visualmente a fluidez e a reprodução do terceiro vídeo 4K após o limite de duas sessões.
- **Validar o PBO** em Linux, placa integrada, jogo dentro do editor e build Web/Android (estes dois usam o caminho antigo).

## Iluminação e gráficos

- **Fog - Volumetric:** 10 itens em [plano-volumetric.md](plano-volumetric.md); itens 1-3 (vento/manhã, raios de
  sol, Fog Volumes) aguardando aceite visual; item 4 (Python/Logic) com o Codex.
  Em 2026-11-29 vistos por print: base, raios de sol, Fog Volumes, fumaça, névoa que abre, `fog_glow` e fogo
  (o fogo sozinho é fraco; com lâmpadas perto, a luz na fumaça encobre a cor).
- **Luz indireta (GI) baked** ([plano técnico](baked-lighting-plan.md)): lightmap Cycles + OIDN + light volume,
  painel com AO, `Static Lighting + Shadows` e GTAO feitos; AO e modo estático aceitos em cena simples. Falta:
  avaliação visual em cena maior e materiais variados, confirmar no jogo o fim do aviso OpenCL
  `kernel_lamp_emission`, validar no Linux e no Web. UV por xatlas já integrada (n-gon côncavo corrigido 2026-11-11, `tools/debug/cenas/medir_lightmap_uv.py`). Se o `LNK1104` do executável
  voltar, capturar o processo pelo Restart Manager antes de repetir o link.
- **SSGI nativo experimental** ([plano](ssgi-native-plan.md)): cor rebatida vista por print na cena de teste em 2026-11-29; pendentes avaliação visual no jogo/Play, MSAA,
  core profile completo, VRAM total, temporal/Hi-Z e suporte além de Principled opaco direto.
- **Compatibilidade UPBGE 0.2.5b:** feita (9450a3b0): Mouse Logic Bricks, `World.skytype` e
  `Lamp.shadow_filter` migrados quando `upbgeversionfile != 0`. Conferido em 2026-10-26 com
  `tools/arquivo_upbge.blend` (sol abre como PCF Bail).
- **Sombra em Principled/PBR** (opcional): comparar lado a lado com material legado sob as mesmas luzes e ver o
  efeito de `ProcessLighting(true)` em todo material com nodes numa cena maior.
- **Sombra de CSM no Principled:** feita em 2026-10-26 (primeiro sol com cascata por draw, sem VSM nem sombra
  colorida no slot CSM); sombras vistas por print em 2026-11-29, falta aceite visual com janela. PCSS já funciona nos dois caminhos (2026-10-25). Menu Hard/Soft/Realistic e PCSS
  virando sombra dura em Low/Very Low feitos em 2026-10-26.
- **Principled BSDF: energia e verniz** ([doc](bsdf-energia.md)): no main (4dd6d10b). Falta aceite visual com
  janela (verniz dos carros do RolimaRacer). Opcional: leitura só de reflexo para o verniz (−0,15 ms em 1080p).
- **Nós de material Game × Cycles × BI** ([matriz](node-material-support.md)): fases 1–6 feitas e validadas.
  Sem suporte: Point Density e Script.
- **Material rápido (receitas de nós):** conferido no player por print em 2026-11-29, PBR e legado
  (`tools/create_material_recipes_test.py`); falta o usuário conferir os painéis no editor. Próximos: mistura pela altura e Texture Array (só se 8+ camadas).
- **Nós de shader com estágios de vertex e geometry** ([shader-nodes.md](shader-nodes.md)): aceitos visualmente em
  2026-10-13. Falta: validar com o caso real do Naut; viewport desenhando quads com geometry stage; build Web;
  cor do cabeçalho do nó por estágio; presets Wind Leaves/Triplanar/Hologram; Show Generated Code;
  custo/`max_vertices` no painel; opção de sombra própria; conferir o nó
  GLSL Script vermelho (o tooltip de erro ainda não foi visto). Billboard/Strands/Explode, direção do Fur Shells e
  uniforms do script conferidos por print em 2026-11-29.
- **Bloom e SSR pelo World node graph:** conferidos por print no jogo em 2026-11-29.

## Validações manuais pendentes

- Nenhuma no momento.

## Fora do escopo atual

- Paralelização ampla do loop principal e remoção do GIL de Python.
- Atualização completa do Bullet apenas para obter solver multithread.
- Edição de cena durante o jogo com persistência automática.
- Reimplementação de recursos herdados listados no relatório de melhorias.
