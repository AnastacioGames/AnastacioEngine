# Changelog — AnastacioEngine

Registro histórico do que foi feito, alterado ou adicionado no fork. Entradas antigas preservam o contexto
da época e podem conter hipóteses corrigidas em entradas posteriores. Para o estado vigente, consulte
`docs/roadmap.md` e `relatorio-melhorias-anastacioengine.md`.

**Como está organizado.** Este arquivo guarda as entradas recentes (novas entradas vão no topo). O histórico antigo está em [changelog-arquivo.md](changelog-arquivo.md); não leia inteiro, use grep. Quando este arquivo passar de ~60 KB, mova as entradas mais antigas para o fim do arquivo.



## 2026-12-26 — Build Windows mais rápido

- Editor e runtime linkam em paralelo no Ninja: o `POST_BUILD` do editor instala só a raiz e o `creator`, sem ler o
  runtime. Fim do build: ~31 → ~21 s. `ninja RangeEngine` sozinho não atualiza mais o runtime.
- Kernel split do Cycles na CPU (só depuração) fora por padrão: `WITH_CYCLES_CPU_SPLIT_KERNEL`. São 5 arquivos e
  ~1200 s de compilação somada a menos. Bake (Combined, AO) e F12 na CPU idênticos, pixel a pixel.
- Build completo em 16 min (`-j14`). Não testado: opção ligada.
- Bake em HIP (RX 6800M) conferido com o executável novo: 15 casos de textura e ambiente e 24 objetos em lote iguais
  à CPU (maior diferença média 0,0001); botão Bake Scene em Static e AO, com Esc. Indirect e volume não repetidos.

## 2026-12-26 — `ID user decrement error` ao fechar o jogo

- Libertar a cópia de jogo de uma armature descontava um utilizador das actions e sons dos atuadores que a
  cópia nunca tinha somado (400 erros na cena de 400 personagens; agora nenhum).

## 2026-12-25 — Animação de armatures: destino das curvas guardado

- Cada armature guarda o osso e a propriedade de cada curva em vez de resolver o caminho RNA todo frame
  (`animsys_evaluate_action_pose_cached`). `RANGE_ANIM_NOBIND=1` volta ao caminho antigo para comparar.
- `anim_400c` no Linux (VM sem GPU): `Animations` 8,4 → 4,9 ms (três pares alternados).
- Mesma pose nos dois caminhos em cada avaliação (cena com mistura de camadas, troca de action, cópia e
  curva desligada; e os 400 personagens); ASan sem erros. Não testado: jogo real.
- Windows e Web (Chrome): mesma pose do caminho antigo; novo caso `jogo_animacao_cache_pose`. Ganho de tempo não
  medido no Windows.

## 2026-12-25 — Runtime Web no CI

- Job `web` em `linux-build.yml`: compila o runtime wasm32 e roda teclado, toque, filtros, física, áudio,
  imagem e save num Chrome headless (`tools/web/ci-linux.sh`, também usável à mão).

## 2026-12-25 — Web/Android: Alpha Clip recorta no shader; arquivos do jogo podem ser regravados

- WebGL não tem alpha test: folhas em Alpha Clip gravavam profundidade na placa inteira e tampavam o que era
  desenhado depois (árvores com quadrado preto). Agora o shader gerado descarta alfa <= 0,5, só em `__EMSCRIPTEN__`;
  vale também para Alpha to Coverage e para o pré-passe de profundidade.
- Conferido no Chrome (`criar_cena_arvore_cards.py`, antes e depois) e no celular, RolimaRacer, Pista_1.
- `package-web.py` criava os arquivos do jogo como somente leitura ("Permission denied" ao gravar recordes). Agora
  são graváveis; teste em `test_package_web.py`. Falta conferir a gravação no fim de uma corrida no celular.

## 2026-12-25 — Web/Android: "function signature mismatch" em métodos Python

- `setBoneRotationOffset`, `clearBoneRotationOffset` e `KX_NavMeshObject.rebuild` estavam na tabela com uma
  macro de assinatura diferente da declaração. No desktop passava; no WASM derrubava o jogo.
- Novo `test_python_methods.py` compara a macro da tabela com a da declaração. Provado no celular: a corrida
  do RolimaRacer, que caía na largada, agora larga.

## 2026-12-25 — APK Android: arquivos com ponto e pastas com "_" iam embora calados

- O padrão do aapt descarta `.arquivo` e pastas `_nome` dos assets; o jogo abria com "HTTP 404". O modelo
  Gradle agora define `ignoreAssetsPattern` só para `.git` e `.svn`. Teste em `test_android.py`.

## 2026-12-25 — Runtime Web de ponta a ponta no Linux

- Build Web voltou a compilar (`BKE_material.h`, stubs `uiTemplateIconView` e `uiTemplateDragFile`).
- Corrigida regressão do mesmo dia, só em 32 bits (Web): a verificação de data-blocks curtos descartava
  blocos válidos e o jogo caía com `memory access out of bounds`. Agora usa o tamanho do DNA.
- Verificado no Chrome headless (SwiftShader): teclado, toque, filtros, física, objetos, troca de cenas,
  áudio, imagem e `saveGlobalDict`. Não testado: GPU real, celular e gamepad.

## 2026-12-25 — Ficheiros estragados: materiais, textos e modo de pose

- Lista de materiais mais curta do que o declarado é descartada com aviso.
- Texto sem linhas ou sem cursor recebe valores vazios, para o script falhar com erro em vez de fechar o jogo.
- Objeto em modo de pose sem pose já não derruba a conversão da cena.

## 2026-12-25 — Ficheiros estragados: ligações, camadas em falta e opções da cena

- Objetos ligados de outro ficheiro voltam a carregar (a verificação de data-blocks curtos saltava-os).
- Malha sem camada de geometria fica vazia com aviso; cena sem opções de ferramentas recebe opções vazias.
- Remover duas vezes um atalho (`KeyMapItem`) já não lê memória libertada.

## 2026-12-25 — Ficheiro estragado: mais validações

- DNA com nomes que não são identificadores C é recusado.
- Cabeçalho global ou data-block mais curto que o tipo é ignorado.
- Malha: camadas curtas, camada a apontar para outro array ou polígonos fora de ordem esvaziam a malha.

## 2026-12-25 — Ficheiro estragado: restantes crashes

- DNA: structs cujos campos não cabem no tamanho declarado são recusadas; blocos curtos demais são saltados.
- Lista de camadas (`CustomData`) inválida é descartada.
- BVH cozinhada passa a ter soma de verificação. **Muda o formato:** jogos já cozinhados refazem a BVH ao
  carregar até serem cozinhados outra vez.
- O "bloqueio" visto no teste não era defeito: o ficheiro estragado perdeu o script que fechava o jogo.

## 2026-12-25 — Ficheiro estragado: malha e texto inválidos já não derrubam o jogo

- `readfile.c`: malha com contagens ou índices que não batem com os dados é esvaziada, com aviso.
- Linha de texto cujo bloco se perdeu passa a linha vazia.
- Build com AddressSanitizer: os três ficheiros que davam crash abrem; as 34 demos abrem sem aviso.

## 2026-12-25 — `.range` corrompido: erro em vez de crash na leitura do DNA

- A tabela de estruturas do arquivo (SDNA) era lida sem limites: contagens, textos, índices e tamanhos agora
  são conferidos, e o caminho de erro não libera memória não alocada. `read_struct` ignora bloco com
  estrutura desconhecida.
- Campanha de 394 arquivos cortados/corrompidos com AddressSanitizer: de 25 falhas para 3 (dados de malha e
  blocos danificados). Arquivos cortados já davam erro. Os 34 `.range` de demos e tutoriais abrem.

## 2026-12-25 — `.cooked` estragado derrubava o jogo

- A contagem de pontos de um casco convexo não era conferida contra o tamanho do arquivo: um `.cooked`
  corrompido pedia gigabytes e o jogo morria. Agora o resto do cache é ignorado.

## 2026-12-25 - Sombra em Area Lamp

- Area Lamp passa a projetar sombra com **Use Shadow** ligado (desligado por padrão, inclusive em arquivos antigos: usa o bit próprio `LA_AREA_SHADOW`, não o `LA_SHAD_RAY`).
- Um mapa de sombra em perspectiva de 140 graus a partir do centro do emissor. Limitações: o que fica mais para o lado que isso não faz sombra, e a suavidade vem do filtro, não do tamanho da lâmpada.
- Com o bias padrão da cena de teste (0,1) e filtro PCF aparece auto-sombra granulada; **Slope Bias** 1 resolve.
- Testado no runtime Linux (Mesa llvmpipe): material comum com PCF e VSM, objeto escalado e Principled. Não testado: Windows, GPU real, Web, viewport do editor e painéis.
- **Show Shadow Box** na Area Lamp aparecia no painel e não desenhava nada; agora mostra o volume de 140 graus na 3D View.
- Testado depois no Windows, em GPU real: sombra em material comum e Principled, `is*Enabled`, `setTexture3D`, save `.rasec` e a caixa na 3D View (casos `jogo_area_sombra`, `jogo_filtros_estado`, `jogo_save_rasec` e `editor_area_caixa_sombra`). Falta Web.

## 2026-12-25 - Filtro 2D: textura 3D e consultas de estado

- `KX_2DFilter.setTexture3D(index, bindCode, samplerName="")` liga uma textura `GL_TEXTURE_3D` (criada com `bgl`) a um filtro.
- `filterManager.isFXAAEnabled()`, `isTAAEnabled()`, `isBloomEnabled()`, `isLightScatterEnabled()`, `isSSREnabled()`, `isSSAOEnabled()` e `isColorGradingEnabled()`, com os nomes da Range 1.67.

## 2026-12-25 - Filtros em runtime e save de jogo `.rasec`

- `changeSSRValues`, `changeSSAOValues` e `changeLightScatterValues` com argumentos omitidos gravavam valores não inicializados no filtro. Agora o que é omitido (ou -1) mantém o valor atual.
- Light scattering ligado por script numa cena que carregou sem o efeito não recebia a posição do sol (ficava fixa em 0,5 x 0).
- `saveGlobalDict` num jogo `.rasec` gravava `jogo.rasec.save`; agora grava `jogo.save`, como no `.range`. O load ainda lê o nome antigo quando o novo não existe.
- Os dois últimos itens foram comparados com as notas da Range 1.67 (que não tem código publicado); ver [comparacao-range-167.md](comparacao-range-167.md).
- Testado no runtime Linux (Mesa llvmpipe): sol do light scatter e argumentos omitidos do light scatter reproduzidos sem a correção e ausentes com ela; save e load `.rasec` conferidos. Em SSR e SSAO a falha não apareceu nas imagens; com a correção, a chamada parcial dá a mesma imagem da completa, dentro do ruído. Não testado: Windows, GPU real e Web.

## 2026-12-25 - Vídeo: busca em pausa no fim do arquivo

- `VideoFFmpeg.seek()` pausado no fim (ou além do último quadro, como em arquivo com áudio mais longo) mantinha a imagem
  antiga: o quadro pedido não existe. Agora mostra o último quadro, e `time` informa o tempo dele. `play()` depois disso
  continua recomeçando do início.
- `seek(k / fps)` podia mostrar o quadro anterior por arredondamento (123 / 30 dava 122,99999): há tolerância de 0,001 quadro.
- Testado com clipes de quadros numerados: H.264, HEVC, VP9, 29,97 FPS, 25 FPS sem B-frames, áudio de 6,5 e 40 s; HEVC e
  H.264 em 4K pela placa e pela CPU. Não testado: Linux, Web e Android.
- Em aberto: com a decodificação atrasada, `time` informa o quadro pedido, não o que está na tela (já era assim).

## 2026-12-24 — Undo com contexto copiado usava a cena já liberada (AddressSanitizer)

- `bpy.ops.ed.undo`/`redo` com override que traz `scene` (o usual `bpy.context.copy()`) passava a cena
  antiga aos handlers `undo_post`/`redo_post`: leitura de memória liberada.
- Primeira rodada da lista do CI com AddressSanitizer: 81 de 84, os 3 erros eram este; passam corrigidos.

## 2026-12-24 — Vértice após `mesh.destruct()` e filtros com valores enormes

- Vértices, polígonos e as listas deles obtidos antes de `mesh.destruct()` liam memória liberada; agora
  levantam exceção. Vale também para os métodos (`v.getXYZ()`).
- `changeSSAOValues`, `changeLightScatterValues` e `changeSSRValues`: um milhão de amostras/passos travava
  o desenho (não era `NaN`, como anotado antes); o valor passa a ser limitado (256/256/512) e `NaN` dá
  `ValueError`. Testes em `jogo_api_argumentos`.

## 2026-12-24 — `actuator.navmesh = None` derrubava o jogo

- O atuador de steering desreferenciava um ponteiro nulo ao limpar a navmesh. Achado pelo fuzz da API;
  coberto em `jogo_api_argumentos`.

## 2026-12-24 — Testes no CI do Linux: mais 22 casos

- O print do editor lê o front buffer, que sob Xvfb com Mesa por software vem todo preto; o `controle.py`
  refaz então a captura a partir do servidor X. `editor_previa_dof` e `editor_previa_motion_blur` deixam de
  depender da cena padrão.
- O job `game-tests` instala `ffmpeg`, usa OpenAL mudo (`ALSOFT_DRIVERS=null`; a captura real de microfone
  não é exercitada) e tem limite de 60 min. A lista passou de 62 para 84 casos.

## 2026-12-24 — Export de jogo no Linux de ponta a ponta

- Testado com pacote montado por `package-runtime.sh` sob Xvfb/llvmpipe: Export to Desktop (cook, `tar.xz`,
  execução do arquivo extraído) e Save As Runtime. `jogo_exportado` passa num pacote.
- Corrigido: o Save As Runtime pelo menu não copiava `lib/`, apontava para um player inexistente
  (`RangeRuntime`) e propunha o próprio `.range` como saída; o launcher define `LC_CTYPE=C.UTF-8` em locale
  C/POSIX (pasta com acentos impedia o Python de arrancar); binários de teste deixam de ir no jogo.
- O `Launcher` Linux publicado ainda é o antigo: precisa ser recompilado e publicado.

## 2026-12-24 — Referência Python: exemplos nas entradas mais usadas

- Exemplos curtos em `bge.logic`, `KX_GameObject`, `KX_Scene.addObject` e no personagem
  (`walkDirection`, `jump`); documentados os argumentos opcionais de `saveGlobalDict`/`loadGlobalDict`.
- Os 18 exemplos correram em modo headless no Linux; ficaram por confirmar o clique do rato e a entrega
  de `obj.sendMessage`. Sphinx não foi construído.

## 2026-12-24 — Pré-voo Web com ecrã de erros e novos avisos do Scene Doctor

- Pré-voo Web: quando há problemas (após exportar, no botão de teste ou num relatório JSON importado), a
  janela "Export to Web" mostra um por ecrã, com o registo do compilador ou o traceback, "Copy log" e
  "Test again". 162 testes do perfil Web passam no Linux; falta um pacote Web real e Windows.
- Scene Doctor: avisos de GPU Skinning (com correção reversível), Tessellation que some sem erro e AO
  assado dentro de um Light Probe Volume. Teste `editor_scene_doctor_avisos` no CI; falta ver o painel
  na janela e revisar as traduções es/ru.

## 2026-12-24 — Jogo congelava sem GPU (llvmpipe) por causa do filtro anisotrópico

- Sem GPU (VM, contêiner, CI), um único desenho podia nunca terminar: as threads do llvmpipe ficavam a 100% no
  filtro anisotrópico do Mesa 23.2.1. Travava `jogo_character` e `jogo_fisica` no CI, por volta do frame 180-210.
- Com renderizador `llvmpipe` a anisotropia máxima agora é 1 (vale para o padrão 8x do player, `-n` e a API).
- Reproduzido num contêiner Ubuntu 22.04 com o Mesa do CI; com a correção, os 61 casos de `ci_linux.txt` passam.
  Não reproduz no Mesa 25.2. Sem teste no Windows (o trecho só muda com llvmpipe).

## 2026-12-24 — Dois crashes da API Python com argumentos errados

- `obj.replacePhysicsShape(obj)` (a própria forma) usava memória já liberada e abortava o jogo.
- `material.getTextureBindcode()` com slot negativo, fora do intervalo ou vazio derrubava o jogo; agora `ValueError`.
- Achados chamando cada método de lógica, cena, objeto, câmera, luz, malha e material com argumentos errados.
  Teste: `jogo_api_argumentos` (no CI), Linux sob Xvfb. Sem teste no Windows.

## 2026-12-24 — Sem `numpy` o editor carrega inteiro e não cai

- Faltando o `numpy` (Linux usa o Python do sistema), o `import aud` falhava, `bl_operators` e `bl_ui` não
  carregavam e o editor caía ao desenhar o Outliner.
- `aud` carrega sem `numpy`; só `Sound.data()` e `Sound.buffer()` levantam `ImportError` com a explicação. A
  biblioteca de formas do Sequencer avisa no painel.
- Um módulo de `bl_operators`/`bl_ui` que falhe a importar já não desliga os outros (o erro sai no console).
- `outliner_draw.c`: botões de operador não registrado deixam de escrever num ponteiro nulo.
- Teste: caso `editor_sem_numpy` (no CI) e editor com janela em tela virtual, Linux. Sem teste no Windows.

## 2026-12-24 — Dica de "Max Logic Frames" (antes "Sleep Timer") corrigida

- A dica de `scene.game_settings.sleep_timer` dizia que o valor era só do multiplayer e do limitador de FPS e que não
  mudava a velocidade de um jogo local. Ele é o teto de passos fixos por quadro exibido; o nome passa a ser o do botão.
- Medição (Linux, Xvfb, sem GPU, poucos FPS, cubo a 1 u/s, `tic rate` 60): sem Fixed Timestep, limite 1 ou 5, um passo
  por quadro (0,12x e 0,08x do tempo real, conforme o FPS); com Fixed Timestep, limite 1 deu 0,05x (3,2 FPS) e
  limite 5 deu 0,24x (2,8 FPS). Traduções pt, es e ru atualizadas. Sem teste no Windows.
- `bge.logic.rst` (`getMaxLogicFrame`/`setMaxLogicFrame`): tirado o "não afeta a física" e o limite "1..5".

## 2026-12-24 — Testes de jogo e editor no CI do Linux

- `linux-build.yml`: o job `game-tests` passa a rodar em push no `main` e em PR (antes só manual), com os casos de
  `tools/testes_engine/ci_linux.txt` (`rodar.py --lista`), sob Xvfb.
- Correção: sem `numpy` o editor em background caía ao iniciar; `AUD_initPython` passa a devolver NULL quando o módulo não é criado.
- Testes que passam a funcionar no Linux: `editor_abrir_ctrl_sem_historico`, o guia de multiplayer
  (`rodar_guia_multiplayer.sh`) e as cenas dos guias (`ANASTACIO_DOCS_GUIAS`).
- Testes ajustados para máquinas lentas: `jogo_animacao`, `jogo_character` e `jogo_fisica` limitam a um passo de
  lógica por frame (entraram na lista); `jogo_transicao_cena` captura até ver o meio e o fim de cada efeito.
- Teste: Ubuntu 24.04, tela virtual, sem GPU: os 56 casos de então passaram duas vezes seguidas (o
  `editor_abrir_ctrl_sem_historico`, uma); os quatro ajustados passaram uma vez depois. Sem teste no Windows.

## 2026-12-24 - Vídeo 4K: decodificação pela placa de vídeo (D3D11VA, Windows)

- `VideoFFmpeg` decodifica na placa vídeos H.264, HEVC e VP9 de 8 bits (4:2:0) acima de 1080p e até 4K30. O quadro volta à RAM (NV12), é separado em YUV420P e segue pela conversão e pelo PBO de sempre. Acima disso (4K60) continua na CPU: copiar e converter leva ~15 ms por quadro 4K. Há um teto somado para vários vídeos ao mesmo tempo.
- Ao abrir, decodifica um quadro de teste; se a placa não aceitar, usa a CPU. Se falhar durante o jogo, troca para a CPU e continua do mesmo ponto. `ANASTACIO_VIDEO_HW=0` desliga.
- Medido no jogo (RX 6800M, 60 FPS; % de um núcleo): H.264 4K30, 238-297% para 86-97%, RAM em uso de ~1.090 para 719 MB; HEVC 4K30, 255% para 95% (uma rodada). Abertura do vídeo igual (~0,5 s). Num teste fora da engine, a VRAM subiu ~250 MB.
- Testado no runtime: imagem igual à da CPU em H.264 e HEVC (pausa, seek, replay, reinício da cena), loop, fim, fade e stop; falha da placa simulada na abertura e no meio do vídeo. Com outro jogo aberto, duas rodadas mostraram 230 e 234 quadros novos em vez de 240. Não testados: NVIDIA, Intel, iGPU, VP9 4K, vários vídeos 4K juntos e jogo dentro do editor.
- Em aberto: seek em pausa no último quadro de um clipe HEVC de 6 s difere da referência, também no runtime anterior; causa não investigada.

## 2026-12-24 - Vídeo em tela cheia por PBO e busca em pausa corrigida

- `bge.texture.Texture()` pode ser criada sem objeto: cria uma textura própria, lida por `bindId`. `anastacio_video.py` usa isso no filtro de tela cheia, e o quadro vai do cache à GPU por PBO, sem passar pelo Python. Sem `ARB_buffer_storage`, usa o envio antigo da `Texture`.
- Correção: `VideoFFmpeg::seek` em pausa não contava uma nova versão da imagem, e o vídeo em material podia continuar mostrando o quadro anterior (falhava em 6 de 8 buscas; agora 8 de 8 corretas). A `Texture` também não ignora mais o primeiro `refresh` com o relógio em 0 (Autoplay desligado).
- Medido no jogo (Windows, RX 6800M, 60 FPS; % de um núcleo), antes da correção do relógio em 0: 4K30, 12,8-13,9 para 0,04 ms por quadro novo e thread principal de 84% para 66-70%; 1080p30, 2,4 para 0,04 ms e 69% para 66%; 1080p60, 2,2-2,5 para 0,05-0,07 ms e 72% para 59-69%, com quadros repetidos em duas de quatro rodadas (460 e 475 de 480). RAM em 4K de 1.124 para 1.096 MB.
- Testado no runtime: textura igual ao quadro decodificado em H.264 1080p e 4K e VP9 (pausa, seek, replay, reinício da cena). A falha isolada em 4K com três jogos em paralelo, registrada na entrada do vídeo em material, também ocorre no caminho antigo da tela cheia: é atraso por sobrecarga. Não testados: Linux, iGPU, jogo dentro do editor e build Web/Android.

## 2026-12-24 - Vídeo em material: envio à GPU por PBO mapeado

- Quando só uma `Texture` usa o vídeo, a thread do cache converte o quadro, já invertido, direto em PBOs mapeados de forma persistente (`VideoUploadBuffers`), e `Texture::refresh` envia do PBO. São 12 buffers em RAM (`GL_CLIENT_STORAGE_BIT`), até 430 MB no total (cobre 4K); com 5, um engasgo de 300 ms congelava o 4K por ~0,2 s.
- Volta sozinho ao caminho antigo sem `ARB_buffer_storage` (Web e Android incluídos), com filtro, `flip` desligado, leitura de pixels por script, vídeo acima do limite ou sem contexto GL. A tela cheia continua pelo Python e não muda.
- Medido no jogo (Windows, RX 6800M, 60 FPS; % de um núcleo): 4K30, 10,1 para 0,03 ms por quadro novo e thread principal de 83% para 63-66%; 1080p60, 1,6 para 0,04 ms e 75% para 64%; VP9 1080p30, CPU sem ganho mensurável. RAM em 4K de 1.068 para 1.094 MB, VRAM dedicada +65 MB.
- Testado: textura igual byte a byte ao quadro decodificado em 5 formatos (pausa, seek, loop, fim, troca de fonte), leitura de pixels, filtro e duas texturas. Uma verificação em 4K falhou com três jogos em paralelo e não se repetiu com ele sozinho; causa não determinada. Não testados: Linux, iGPU, jogo dentro do editor e build Web/Android.

## 2026-12-24 - Exportação: áudio compatível com FFmpeg 4.4 e aviso de falha

- `writeffmpeg.c` e `FFMPEGWriter.cpp` (audaspace) preenchem `AVFrame.channels`. O FFmpeg 4.4 recusa o quadro só com `channel_layout`, e a exportação saía sem som e sem aviso. O 4.0.2 aceita os dois casos.
- Falha ao codificar áudio agora vira erro no fim da exportação; na gravação de tela, vira aviso.
- Windows: DLLs locais em `lib/win64_vc15/ffmpeg` (fora do git) trocadas de 4.0.2 sem SSE/SSSE3 por 4.4.6 com SIMD, mesmas versões de DLL; headers e `.lib` seguem 4.0.2. CPU do jogo com vídeo 4K30: 322% para 241% de um núcleo.
- Testado com as duas versões: 18 combinações de vídeo e áudio e 7 codecs só de som. Gravação de tela do runtime gera vídeo e trilha AAC completos na 4.4.6 (cena de teste muda). Não testados: aviso de falha na tela, gravação com som audível e Linux.

## 2026-12-24 - Video Player: tela cheia sem copiar o quadro

- `anastacio_video.py` reaproveita um buffer (`video.refresh(buffer, "RGBA")` + `bgl.Buffer` sobre a mesma memória) em vez de ler `video.image`, que alocava uma cópia do quadro inteiro a cada quadro novo. Só o primeiro quadro usa `video.image` (o tamanho do vídeo só é conhecido depois dele).
- Testado no runtime (Windows, H.264 e VP9 1080p30): textura na GPU igual ao quadro decodificado após pausa, seek pausado e replay; fim e loop corretos. Linux não testado.

## 2026-12-24 - Registros que faltavam (20 a 22/12)

- Auto Bias do CSM: a Strength passa a ser o Bias x10 (o padrão 0,1 vale 1) e o bias ficou maior contra acne
  (c7873d36).
- UI Tree: a mensagem separa `ui_tree_data.py` ausente de falha ao carregar; Setup Game Logic só cria as
  propriedades que algum nó usa, além das `ui_*` (f2584ed5).
- Editor de componentes: script não encontrado vira uma linha curta no console, sem traceback (0ae57bad).
- Preferências: escolher um preset de tema atualiza o Global Theme (e88fb70b); menus de preset não repetem o mesmo
  arquivo do sistema e do usuário (0ac38cfa).

## 2026-12-24 - Export Video: grão em 8 bits e limpeza em caso de falha

- A passada do Film Grain gravava sempre em 10 bits; agora segue a Quality escolhida.
- Erro ao montar ou iniciar a passada do grão agora remove a cena temporária, o `.age_tmp.mp4` e os handlers.
- `tools/test_export_video.py` ganhou o caso de 8 bits com grão.
- Mapas de código atualizados (`check_docs.py --fix`), que deixavam o CI "Checks" vermelho.

## 2026-12-23 — Tutoriais de edição de vídeo (V1 e V2) e botão no Video Properties

- Categoria **Video Editing** com "Começando um vídeo" (`video_comecar`) e "Cortar e juntar" (`video_cortar`),
  em pt, en e es, com três clipes próprios em `tutoriais/video_midia/`.
- Video Properties: botão "?" na coluna lateral abre a janela de Tutoriais já nessa categoria.
- Tutoriais: destaque `VIDEO_PROPERTIES` separado do Properties do jogo; `"pasta_midia"` no roteiro; o contorno
  `BAIXO` pega só a área de baixo.
- Correção: o quadro piscante não aparecia sozinho em áreas fora da 3D View e da barra do topo (só ao passar o
  mouse), porque a área do alvo não era redesenhada.
- Correção de build: os itens H.264 10-bit e ProRes de `rna_scene.c` estavam fora de `ffmpeg_codec_items` e
  `makesrna` não compilava.
- Revisão: tutorial com `pasta_midia` só retoma no meio com a cena dele aberta (senão começa de novo) e usa uma
  pasta persistente (`datafiles/tutoriais_pratica`), para o projeto salvo não perder os vídeos; V1 exige o clipe
  pedido em cada passo; o "?" rola a lista até a categoria; o gravador grava `VIDEO_PROPERTIES`;
  `revisar_tutoriais.py` cobre os dois novos.
- Teste: editor compilado no Ubuntu 24.04 (sem Cycles), os dois tutoriais percorridos em tela virtual com mouse
  simulado. Sem teste no Windows.

## 2026-12-22 - Exportação de vídeo: velocidade, 10 bits, grão e progresso

- **Velocidade.** Clipe de teste (Full HD, cenas escuras, Sequencer + grão): Sequencer 4,8 → 7,7 fps e grão 3,7 → 7,2 fps. Mudanças, todas com saída idêntica ao original (PSNR infinito sem grão): `sws_scale` e conversão float→byte em paralelo; conversão de cor OCIO por linhas em paralelo; sRGB→linear por tabela quando o espaço é sRGB simples (`IMB_colormanagement_colorspace_is_plain_srgb_to_linear`); `IMB_float_from_rect` e `scaleupx/scaleupy` em paralelo; ruído branco sem ler size/offset por pixel e um RNG por thread em linhas de cache separadas (falso compartilhamento); leitura antecipada (thread) do próximo arquivo de imagem de cada strip. GPU e codificação por hardware foram medidas e descartadas (ganho pequeno, exigem contexto GL no modo `-b`).
- **Qualidade.** Codec `H264_10BIT` (`yuv420p10le`, BT.709) e `PRORES` no `ffcodecdata.codec`, sem campo novo no DNA. Caminho de 16 bits (resultado float do compositor → sRGB 16 bits → 10 bits) quando há buffer float, visão sRGB simples e sem alfa.
- **Progresso.** `pipeline.c` imprime `[AGE-PROGRESS] frame N/T (P%) | fps | elapsed | remaining` e grava `AGE_PROGRESS_FILE` (`done`, `total`, `percent`, `fps`, `elapsed_s`, `eta_s`, `finished`). No editor, a informação do render mostra quadro/total, %, fps e tempo restante, e a barra cobre a animação inteira (antes enchia e zerava a cada quadro).
- **Export Video do editor.** Novas opções `Quality` (8 ou 10 bits), `Film Grain` e `Grain Amount`; o grão é uma segunda passada sobre o arquivo da primeira, com o som levado junto, sem ferramenta externa. Novo `bpy.app.is_render_running`.
- **Correção de falha.** `BKE_sound_update_scene` chamava `AUD_getSet` e `AUD_destroySet` com `speaker_handles` nulo em cena criada por `bpy.data.scenes.new`; o editor caía ao fim do render. Agora há checagem de nulo.
- Guia: [exportacao-video.md](exportacao-video.md). Pendente: teste em Linux (libx264 10 bits) e aceite visual da barra no editor.

## 2026-12-21 - Video Player: Fade Out com Remove Scene e fade do objeto

- Bug do Discord (Skorge Games): com Remove Scene no sensor Actuator Finished, o Fade Out nunca aparecia, porque a cena era removida no mesmo tick. Agora `finished`, `video_finished` e `on_finished` só saem depois do fade out; `playing` continua verdadeiro até lá, para o brick Play seguir esperando.
- On Material agora também usa Fade In e Fade Out: o alfa de `object.color` sobe e desce (o material precisa de Object Color e de um modo de transparência). Vídeo sem Loop faz o fade out ao terminar.
- `play()` durante o fade de um vídeo terminado volta ao início; `stop()` cancela o `finished` pendente; `pause()` e `video_toggle` durante o fade cancelam o fim (revisão do Codex).
- Testado em jogo visível com `criar_cena_video_fade_fim.py` e `criar_cena_video_fade_objeto.py`. Commits c0676d3a2 e b760a8e34.

## 2026-12-21 - Água: espuma com qualidade e efeito submerso na viewport

- **Espuma.** Nova propriedade `water_foam_quality` (Foam > Quality no painel Water Shader): Low (o desenho antigo, 2 leituras de ruído), Medium (padrão: ruído de três oitavas deformado por um ruído lento, sem grade visível) e High (mais bolhas pequenas na borda da espuma e linha de costa irregular). Oitavas menores que um pixel somem com a distância, então a espuma longe não cintila. A espuma das cristas agora começa mais cedo (as ondas somam quatro senos e raramente passam de 0,7) e a cor é branca de verdade: a luz só tinge um pouco, sem ficar lilás sob céu azul ou sol baixo. Custo medido a 1920×1080 numa cena só de espuma: Low 3,17 ms, Medium 3,29, High 3,59 (passe principal). Campo novo em `GameSettings` usando o padding antigo (`short water_foam_quality, _pad_water`): arquivos antigos abrem em Medium.
- **Viewport.** O efeito de câmera debaixo d'água (névoa, tinta, distorção, cáusticas, poeira) agora também aparece na 3D View, em modo Material, quando a câmera ou a visão do editor entra num volume (`gpu_shader_fx_underwater_frag.glsl`, passe `GPU_SHADER_FX_UNDERWATER`). A superfície é a face de cima da caixa, plana: as ondas só alargam o limite das cristas. Gotas na lente só existem no jogo.
- **Superfície vista de longe.** Cinco camadas de ondulação fina (eram três), com as menores quebrando o brilho do sol em pontos. Cáusticas do fundo com linhas mais finas e 30% mais fracas. Espuma de crista como linha fina e quebrada no topo da onda, mais pequenos trechos logo abaixo, em vez de nuvens grandes.
- **Saída da água.** O efeito ao emergir segue o `distort.glsl` do exemplo water 0.99 (Martins Upitis): película de água em faixas altas que recua e entorta a imagem pela inclinação do ruído, com separação de cor, mais as gotas redondas escorrendo por cima. Dura 25 s (a película some nos primeiros segundos, as gotas secam em ~15 s). Tempo desde a saída e intensidade vão empacotados em `water_data[7].w` (centésimos de segundo × 128 + intensidade em centésimos), sem mudar o tamanho do uniform.
- **Viewport.** O contorno do volume ganhou cor própria e restaura a cor anterior: antes as linhas da lâmpada herdavam o roxo.

## 2026-12-21 - Água: flutuação, gotas na lente, demo de praia e otimização

- `KX_GameObject.getWaterHeight(x, y)`: altura da superfície com as ondas, ou `None` fora da água.
- Material > Water Shader > **Lens Drops** (`water_lens_drops`, padrão 0 = desligado): gotas por 4 s
  depois que a câmera sai da água.
- Demo `tools/debug/cenas/criar_demo_praia.py`.
- CPU: cena sem material de água não faz mais nada por quadro; a linha d'água testa os triângulos no
  espaço local (1,38 → 0,72 ms numa grade de 160x160, com a câmera perto da água); o reflexo planar não
  redesenha a cena com a água escondida ou fora da tela (0,14 → 0,003 ms de CPU na cena de teste).
- GPU (não medido): a onda da crista só é calculada com cristas ligadas, e o segundo laço de luzes só
  roda em pixel com espuma.
- GPU (medido na demo em 1920x1080): passe principal de 3,71 para 2,76 ms. O gradiente dos ripples sai de
  uma leitura de ruído em vez de três, a espuma só calcula ruído onde há borda ou crista e usa a onda já
  calculada para a normal, e a sombra do brilho só é consultada onde há brilho.
- Culling: a caixa do objeto com água cresce pelo alcance das ondas (câmera, sombra, oclusão e reflexo);
  caixa predefinida pelo usuário não muda. Teleporte da câmera não gera gotas.
- Corrigido (revisão do Codex): água inclinada usava o ponto errado da malha; a margem da busca de
  triângulos não era garantida; trocar de uma câmera submersa para outra criaria gotas; a folga do
  reflexo planar passa a seguir a altura das ondas.

## 2026-12-21 - Água: reflexo planar opcional

- Material > Water Shader > Reflection: Sky Only (padrão) ou Planar 256/512/1024, que reflete também os
  objetos (`GameSettings.water_planar_size`, RNA `water_reflection`).
- Correção: a água é salva como material opaco e entrava no batching estático (automático ou manual),
  perdendo a própria matriz. Agora fica sempre fora.
- Testado no Windows (cena com e sem a opção). Sem commit, aguardando aceite visual.

## 2026-12-21 - Água: ondas na malha, linha d'água, cáusticas e poeira

- Corrigido: as ondas não moviam os vértices (o `USE_WATER` era ligado depois de gerar o shader).
- A água grava profundidade; o lado de baixo é decidido pela face desenhada; o volume submerso usa os
  triângulos deslocados da malha.
- Cáusticas procedurais (`water_caustics_strength`/`_scale`) e poeira (`water_dust`), com controles no
  painel Water Shader.

## 2026-12-21 - Água: volume submerso (fase 3)

- Material > Water Shader > Underwater: caixa abaixo do plano (`water_volume_depth`), em arame no editor.
- Câmera dentro da caixa: névoa por distância na cor da água (ou Custom Fog), distorção e linha d'água
  por pixel. A superfície vista de baixo mostra o céu dentro da janela de Snell e reflexão total fora.

## 2026-12-21 - Água: superfície e espuma (fases 1 e 2)

- **Add > Water** e painel **Material > Water Shader**: quatro ondas Gerstner, ondulação procedural, refração
  com cor por profundidade, reflexo do céu, brilho do sol e espuma nas margens e nas cristas. Sem textura nem nós.
- Campos, tipos, bits e nomes Python iguais aos da Range 1.8: um `.range` dela abre com os ajustes de água
  preservados. O shader é nosso; o efeito embaixo d'água ainda não é desenhado (fase 3).
- Correções para arquivos da Range 1.7/1.8, mesmo sem água: o versioning 1.6.N voltava a ser pulado, e
  as nuvens dela ligavam a lua pré-calculada.
- A viewport só faz Backface Culling com a própria opção (antes, qualquer bit de `game.flag`).
- Testado no Windows em GPU AMD com `tools/debug/cenas/criar_cena_agua.py`. Web, Android, GPU fraca,
  câmera ortográfica, split screen e MSAA ainda não testados.

## 2026-12-20 - Volumetric Lighting (Fake Volumetric da Range 1.8)

Seção nova em Render > Post Processing: brilho de volume das lamps (halo analítico nos Point, cone raymarchado com shadow map nos Spot, raios do Sun), passe `FILTERPASS_VOLUMETRIC` (27) no jogo, antes do Tonemap. Valores padrão iguais aos da Range (16 passos, 8 Point, 8 Spot, 2.0/2.0/1.0, Sun a 100). O `.range` da Range abre com o efeito ligado: o bit 8 do `scenefx_flag` dela (agora `short`) vira `volumetric_flag`. Sem propriedade nova por lamp.

- 2026-12-25: calibrado pela Range 1.8 de 20/12, na mesma cena: força 0,25 por lamp e raio fixo 5 no Point (na Range ele não depende de distance, atenuação nem energia).
- 2026-12-25: aparece também na 3D View (perspectiva e ortográfica), com botão próprio de viewport. O GLSL do brilho é um só para jogo e editor: `gpu_shader_volumetric_light_lib.glsl`.
- Arquivos da Range 1.7/1.8 passam a ser lidos como 1.6.101, e o bit de `skytype` que ela usa para nuvens não liga mais a lua pré-calculada.
- Traduções pt/es/ru. Testes `jogo_volumetric_lighting` (brilho comparado com o medido na Range, tolerância 25%) e `editor_volumetric_lighting`. Web e Android não testados.

## 2026-12-21 - Agua: sol, cor, sombras, espuma de contato, flare e slots de textura

- Superficie: reflexo do sol com lobo largo (trilha) e lobo fino (brilhos nas ondulacoes); agua funda mais escura; o corpo da agua escurece onde a luz esta bloqueada (sombras de objetos); espuma de contato em volta de objetos que atravessam a superficie (8 leituras de profundidade, so qualidade Media/Alta).
- Cameras: efeito de adaptacao de exposicao ao sair da agua; menos gotas redondas na lente (secam em 8 s); caustica do fundo sincronizada com a da superficie (jogo e viewport).
- Lens Flare: raio horizontal (anamorfico) e raios em direcao ao sol alimentados pelos pixels muito brilhantes (reflexos do sol nas ondas, lampadas); qualidade Media/Alta.
- Materiais de agua: slot de textura 0 = mapa de normais, slot 1 = imagem de caustica (como na Range 20/12). Sem DNA novo.
- World: aliases RNA `use_sky_clouds`, `cloud_coverage`, `cloud_scale`, `cloud_detail` (nomes da Range) sobre os campos de clima ja existentes; painel Grass Shader em box.
- Custo na GPU, Web, Android e split screen ainda nao medidos/testados. `cloud_density`, `cloud_wind` e Custom Sky Shader dependem de DNA (rebuild unico).

## 2026-12-20 - UI Tree: Screen por cima do HUD bloqueia o clique

- Corrigido: com uma Screen de menu aberta (ex.: Pause) por cima do HUD, o clique ou a tecla avancava o Dialogue Box do HUD de baixo. Agora o menu consome a entrada; o Dialogo da propria Screen continua avancando.
- Novas propriedades de jogo do objeto da UI: `ui_block_hud` (padrao True; False devolve o clique ao HUD) e `ui_freeze_hud` (padrao False; True faz os Dialogos do HUD pararem de digitar enquanto o menu esta aberto). O Setup Game Logic as cria; sem elas valem os padroes.
- O painel da Screen (nao HUD) ganhou Block HUD Input (ligado) e Freeze HUD (desligado), gravados no Bake; valem junto com as propriedades de jogo.
- Testes `jogo_ui_hud_bloqueio.py` e `jogo_ui_hud_congelar.py` em `tools/testes_engine/casos`. Web/Android nao conferidos; etiquetas novas sem traducao. Sugestao vinda do Discord.

## 2026-12-20 - Controle por IA: velocidade, efeitos de audio e texto
- `sequencer.set_speed` e `sequencer.audio_fx_apply` aceitam o nome da strip (e os ajustes), para scripts e IA.
- O lote de video aceita contorno, brilho, sombra, efeitos animados do texto, `pitch` e `pan`; o estado mostra velocidade e efeito de audio. Guia `anastacio-video-{pt,en}.md` (AnastacioDocs) atualizado.

## 2026-12-20 - Efeitos de audio no Video Properties

- A secao Audio ganhou o bloco Effects: eco, caverna, radio, robo, voz fina, voz grossa, invertido, intensidade, grave, agudo e normalizar, com Ouvir, Aplicar e Remover. Aplicar grava um WAV novo em `//sounds` e a strip guarda o original, entao trocar de efeito nao acumula.
- Os icones de linha do tempo, preview e os dois juntos, no cabecalho, voltaram ao desenho chapado, mais legivel no tamanho pequeno.
- Corrigido: a previa do Adjust Sound falhava (`aud.device` nao existe, e `aud.Device`).

## 2026-12-20 - Botoes flutuantes enxutos e velocidade do video

- A timeline mostra Adicionar (video, imagem, som, texto, legendas), Desfazer, Refazer, Blade, Close Gap, Fit All e Mais; sobre a strip, Cortar, Duplicar, Apagar, Apagar e fechar, Velocidade, Fade, Transicao, Efeitos (Style no texto) e Mais, que guarda silenciar, trocar, aparar, mover corte e inserir/sobrescrever.
- Strips de video ganharam `playback_speed` (0,1 a 10): a duracao acompanha e corte, aparar e duplicar continuam valendo. O som, que e outra strip, segue na velocidade normal. Versoes antigas da engine ignoram o campo.

## 2026-12-20 - Icones pequenos separados

- `Small Property Icons` virou duas opcoes, uma do Properties e outra do Video Properties, cada uma no topo da area correspondente em Preferencias > Themes.

## 2026-12-20 - Temas do Mind Map e do Video Properties

- Os dois ganharam entrada propria em Preferencias > Themes (antes usavam as cores dos Logic Bricks e do Properties) e comecam iguais a eles, inclusive em preferencias ja salvas. Um preset de tema antigo nao traz essas duas areas: elas ficam como estavam.

## 2026-12-20 - Video Properties: paineis em box

- O conteudo de todos os paineis do Video Properties (e o EDL Import) fica dentro de um box. O `boxed` de `bl_ui/video_box.py` troca o layout so no editor de video: o painel lateral do Sequencer, que compartilha os desenhos, continua igual.
- Os botoes de formato do projeto (16:9, 9:16, 1:1, 4:5) ganharam icones com a moldura na proporcao de cada um.
- Os campos Width/Height viraram o menu Resolution, como o do jogo, com tamanhos de video (horizontal, vertical, quadrado e feed) e X/Y personalizados.
- Na secao Midia os discos ficam no alto do painel Media; o painel separado Volumes saiu.
- Ordem dos paineis da Midia: Recents, System, Favorites, Media, Library. O botao de subir um nivel usa o icone de pasta acima do Blender, fica entre o caminho e o botao de escolher a pasta, e na raiz do disco fica na raiz.
- Os botoes de adicionar do Video Properties usam o "+" do Blender.
- Os icones coloridos passaram de 128x128 para 32x32 e sao lidos direto do PNG: o sistema de miniaturas ampliava cada um para 256x256 e eles demoravam a aparecer.
- Os icones da coluna foram recortados para ocupar o mesmo espaco, e "Small Property Icons" (Preferencias > Themes) subiu para o topo da coluna de temas, onde fica visivel.

## 2026-12-20 - Sequencer: efeitos de texto

- Strip de texto ganhou contorno, brilho, sombra ajustavel (deslocamento e suavidade) e tres efeitos animados (fumaca escura, fogo, faiscas douradas), com tres estilos novos. Tudo sai da mascara das letras, em `seqeffects.c`; o mesmo quadro sempre renderiza igual.
- Fumaca, fogo e faiscas tem cor propria (seletor junto do efeito).
- Video Properties: o Export Video saiu do cabecalho e fica no fim da coluna de icones. O tamanho dos icones dos dois Properties virou preferencia (Preferencias > Themes, "Small Property Icons"); o botao -/+ saiu das colunas.
- Texto de projeto antigo abre com os efeitos desligados. Versao anterior da engine ignora os campos novos.
- Limite: letras fora da tela nao geram efeito. Fumaca, fogo, contorno e brilho dividem o trabalho entre os nucleos: em 1080p, com 16 nucleos, o estilo Em chamas leva 74 ms por quadro (24 ms sem efeito).

## 2026-12-20 - Sequencer: desfazer nao troca a pasta da Midia

- Desfazer e refazer voltavam a secao Midia para a pasta anterior (ou vazia), porque navegar nao cria passo de desfazer. Agora a pasta aberta se mantem.
- "O primeiro desfazer nao remove nada" nao e defeito: clicar na timeline depois de adicionar move o cursor e isso e um passo proprio ("Frame Change"). Sem esse clique, um Ctrl+Z remove a strip (conferido com "+" e arraste, imagem e som).

## 2026-12-20 - Sequencer: tela verde, pixelizar e VHS (fim da fase 8)

- Tres modificadores novos de strip (Green Screen, Pixelate, VHS) em `seqmodifier.c`, com botoes liga/desliga em Video Properties > cor, secao Efeitos especiais.
- Arquivo salvo com eles nao deve ser aberto em versao anterior da engine.
- Testado por render (fundo verde recortado, desligar volta ao original, salvar e reabrir) e na janela. Arraste de video para a timeline tambem conferido.

## 2026-12-20 - Sequencer: arrastar da secao Midia para a timeline

- O nome do arquivo na lista da Midia pode ser arrastado para a timeline; a strip nasce no quadro e no canal onde for solto (ou no primeiro canal livre acima). O botao + continua igual.
- Funcao nova `UILayout.template_drag_file`, operador `sequencer.media_drop` e `add_media` com quadro e canal.
- Testado em janela com arraste real de imagem e de audio.

## 2026-12-20 - Sequencer: fita de miniaturas nas strips

- Com a strip alta (36 px ou mais), as miniaturas de imagem e video se repetem ao longo dela e o nome fica numa faixa embaixo. Com a strip baixa continua uma so, antes do nome.
- No video, cada miniatura e o quadro daquele ponto (respeita o aparado), lido um por redesenho. `sequencer_thumbs.c`, `sequencer_draw.c`.
- Testado em janela (imagens, video com contador, strip aparada, os dois layouts). Custo de desenho igual com as miniaturas ligadas e desligadas, depois de carregadas.

## 2026-12-20 - Sequencer: biblioteca propria (fase 7)

- Painel "Library" na secao Midia: formas, setas, marcacoes, quadros, fundos e aberturas, com busca, categorias,
  miniaturas e cor propria. Modulo `bl_operators/sequencer_shapes.py`.
- Cada item vira um PNG do tamanho do video em `//age_biblioteca/` (o projeto precisa estar salvo) e entra como
  imagem comum: zoom, posicao, animacoes e transicoes valem. Sem musica, fotos ou adesivos (licenca).
- Testado numa copia de um projeto real: os 35 itens entram na timeline; render conferido com seta colorida,
  zoom e animacao, cantos e encerramento. Painel conferido em janela. Falta aceite e revisao de es/ru.

## 2026-12-20 - Sequencer: testes das fases 1 a 6 e duas correcoes

- Legenda que subia de canal (para nao ficar escondida por transicao, animacao ou zoom) agora volta ao canal
  de origem quando o efeito e tirado; legenda movida a mao fica onde esta (`texts_home`).
- Duplicar uma strip em transicao copiava o registro dela, e a copia recusava mudancas; a transicao fica so no
  original (`_drop_copies`).
- Testado numa copia de um projeto real: transicoes e animacoes em imagem, video e texto, corte, aparar, meta,
  salvar e reabrir, exportacao conferida contra quadros do preview, desfazer/refazer, duplicar e, com cliques,
  estilo, fonte, cor e tamanho na barra de texto.

## 2026-12-19 - Properties: icones grandes ou pequenos

- O Properties de jogo usa os icones grandes do Video Properties, na coluna lateral e na fileira de cima (cabecalho mais alto, `area.c`).
- Botao de lupa no fim da coluna alterna entre grande e pequeno (`SpaceProperties.use_small_icons`), por painel e salvo no arquivo.

## 2026-12-19 - Video: conjunto de icones coloridos

- Icones proprios e coloridos na coluna de secoes, nas abas, nos botoes dos paineis e nos botoes flutuantes da timeline e do preview. Desenhados em `bl_ui/video_icons.py`.
- Um PNG em `bl_ui/video_icons_png/<nome>.png` substitui o desenho do mesmo nome. Pedido para refaze-los com geracao de imagem: `docs/prompt-icones-video-codex.md` (referencia em `tools/video_icons/`).
- Cabecalho do Sequencer com icones proprios (`hd_*`); o tipo de editor e os mesmos icones nos outros editores nao mudaram. Os seletores de visualizacao usam copias dos enums (`ae_seq_*` no WindowManager) para aceitar o icone colorido.

## 2026-12-19 - Video: estilos de texto e barrinha no preview

- Secao Texto: galeria **Estilos de texto** com miniaturas (9 estilos: os 4 de posicao e legenda amarela, manchete, neon, legenda suave e impacto). Cada estilo define tamanho, posicao, cor e sombra.
- Preview: com um texto ativo, botoes A-, A+, Cor, Fonte e Estilo junto do texto (somem com "Botoes flutuantes" desligado).
- Nenhuma fonte nova foi incluida: usa-se o seletor de fontes do sistema.
- Corrigido: a previa da secao Midia desenhava o icone de audio maior que a caixa.
- Testado em segundo plano (estilos, copiar para todos, maquina de escrever, miniaturas) e em janela (barrinha, A-/A+, galeria). Nao testado: clique real nos botoes e as janelas de Cor/Fonte/Estilo.
- Codigo: `bl_operators/sequencer_text.py`.

## 2026-12-19 - Video: icones maiores e coluna Video no menu de editores

- Video Properties: a coluna de secoes ficou mais larga, com botoes e icones maiores (so nesse editor).
- Menu de tipos de editor: nova coluna **Video** (Video Sequencer, Video Properties, Movie Clip Editor). Compilado; falta o aceite visual.

## 2026-12-19 - Video: animacoes de entrada e saida

- Video Properties ganhou a secao **Animacao** (imagem, video, texto e cor): Entrada e Saida com Esmaecer, Surgir, Deslizar, Deslizar com salto, Escala, Escala com salto, Expandir e Maquina de escrever (so texto), duracao em quadros e direcao.
- Movimento: um efeito Transform "AGE anim" por cima da strip (ou do zoom). Maquina de escrever: textos "AGE anim" em sequencia num canal acima; a strip original fica muda. A receita fica na strip (`age_anim`) e e refeita ao aparar, mover, cortar, mudar o zoom, editar o texto ou duplicar.
- Operador para scripts: `sequencer.animation_set(strip, side, type, frames, direction)`.
- Limites: maquina de escrever so com uma linha e nao combina com outra animacao; entrada nao combina com transicao que traz a strip, nem saida com transicao que a leva; o efeito ocupa um canal.
- Testado em segundo plano (31 casos com quadros renderizados) e em janela (escolher, desfazer, refazer). Nao testado: video, fonte propria, projeto real, duplicar pelo botao flutuante.

## 2026-12-19 - Video: galeria de transicoes

- Aparencia > Transicao: 18 tipos com miniatura (esmaecer, pelo preto/branco, desfocado, varrer, circulo, relogio, empurrar, zoom, girar), duracao e "Remover transicao".
- As que nao sao o esmaecer simples usam strips auxiliares "AGE trans ..." so no trecho de sobreposicao (1 a 4 canais). Sao refeitas depois de zoom, tamanho ou corte.
- A troca automatica de secao ignora as cenas temporarias das miniaturas (antes, gerar miniaturas mudava a secao).
- Codigo: `bl_operators/sequencer_transition.py` (o operador `sequencer.transition_add` saiu de `sequencer_float.py`).

## 2026-12-19 - Video Properties segue a strip selecionada

- A coluna lateral mostra so as secoes que servem para o tipo da strip ativa; secao nova "Texto".
- Ao selecionar outra strip o painel abre a secao adequada. Alfinete para travar; a secao Midia nunca troca sozinha.
- Audio: mudo, volume, fade de entrada e saida, pitch e pan juntos. Arquivo e opcoes avancadas num painel fechado.
- Codigo novo: `bl_operators/sequencer_panel.py`.

## 2026-12-19 - Video: manter a proporcao das imagens

- Opcao "Manter proporcao" na galeria de efeitos (imagem e video): encaixa no quadro sem esticar, com zoom lento, tamanho, posicao, corte, aparar e duplicar preservados.
- Os botoes 16:9, 9:16, 1:1 e 4:5 ligam a opcao nas midias que ficariam distorcidas (fora de meta strips).
- A camada e a mesma do zoom (Transform). Na strip fica so a escolha (`age_fit`); zoom, tamanho e posicao continuam lidos da camada, entao projetos antigos abrem iguais.
- Corrigido o botao flutuante "Zoom -", que nao fazia nada (`view2d.zoom_out` nao tem exec).

## 2026-12-19 - Video: ajuste de cores, efeitos novos e tamanhos prontos

- Painel "Ajustar cores" (Aparência > Cor): exposição, contraste, saturação, temperatura, transparência, mesclagem e redefinir; separado dos efeitos da galeria.
- Efeitos Sépia, Vintage, Alto contraste e Vaporwave.
- Tamanhos 16:9, 9:16, 1:1 e 4:5 no Projeto; Export Video no topo do Video Properties.
- Timeline: botões Zoom -, Zoom + e Ver tudo; aviso para arrastar mídia quando está vazia.

## 2026-12-19 - Sequencer: realce nos botões flutuantes

- O botão sob o mouse na barra flutuante da timeline muda de cor.

## 2026-12-19 - EDL Import no Video Properties e revisão do add-on

- Painel passou do painel N do Sequencer para a seção Projeto do Video Properties (recolhido).
- Corrigido: importar sem "Refresh Reels" ou sem os arquivos dos rolos dava erro de Python; caminhos `//` não eram achados; dissolve durava a strip inteira; wipe e mudança de velocidade (M2) falhavam; EDL fora de UTF-8 ou com linha inválida dava erro.

## 2026-12-19 - Sequencer: Export Video fora da barra flutuante

- Usado só no fim do projeto; continua na seção Projeto do Video Properties e no menu Add.

## 2026-12-19 - Seção Mídia: Volumes, System, Favorites e Recents

- As listas de lugares do navegador de arquivos na seção Mídia; favoritos e recentes próprios ficam em `media_places.json` na pasta de configuração, e os do navegador aparecem junto.

## 2026-12-19 - Video Properties: seção Mídia

- Lista imagens, vídeos e áudios de uma pasta com miniatura e põe na timeline pelo botão; arrastar continua no modo Mídia do navegador.

## 2026-12-19 - Sequencer: voltar do modo Mídia para o Asset Browser

- O cabeçalho do modo Mídia ganhou o botão do Asset Browser; antes só o seletor de editor voltava.

## 2026-12-19 - Sequencer: recorte direto no preview

Imagem ou vídeo ativo ganha quatro alças no meio das bordas. Arrastar recorta só aquele lado, liga o Offset e compensa a posição, para o resto não sair do lugar; botão direito ou Esc desfaz. Sem Offset e com tamanho diferente do vídeo, a engine avisa em vez de mexer. A caixa do preview passou a considerar o recorte. Testado por pixel renderizado e com arraste real.

## 2026-12-19 - Sequencer: barra que quebra, guias de terços, editar texto e inserir ao soltar

Os botões flutuantes passam para novas linhas em área estreita. View Settings ganhou "Rule of Thirds"; duplo clique num texto no preview abre a caixa de edição; Video Properties > Projeto ganhou "Insert on Drop" (o que vem depois é empurrado; com strip travada, entra em canal livre e avisa).
Testes: roteiro completo de um vídeo (30 passos, exportar MP4, salvar e reabrir), 99 combinações de strip e aba na janela em russo, e o projeto novo aberto no 0.7.4 (a área Video Properties abre como Properties).

## 2026-12-19 - Sequencer e Video Properties: tradução (pt_BR, es, ru)

Catálogo novo `range_web/translations_sequencer.py`: menus, botões flutuantes, galeria de efeitos, avisos, barra de status, navegador de mídia e textos nativos do Sequencer que faltavam. Os textos que estavam escritos em português no código passaram para inglês (o português continua igual pela tradução); mensagens montadas em código agora usam `iface_`. Conferido na engine nos três idiomas e, na janela, em português. es/ru precisam de revisão nativa.

## 2026-12-19 - Video Properties: editor próprio de vídeo (fases 1 a 4)

- A aba Vídeo saiu do Properties e virou o editor **Video Properties** (menu de editores, coluna Animation). O Properties volta a mostrar só o que é de jogo.
- Por baixo é a mesma área do Properties com a marca `SB_VIDEO_EDITOR`; numa versão sem o editor (0.7.4 ou Range) ela deve abrir como Properties comum (não testado).
- Seção **Strip**, com as abas Geral, Arquivo e Posição, reaproveitando o desenho dos painéis que ficavam no painel N (`bl_ui/properties_video.py`).
- Fase 3: seções **Aparência** (abas Efeitos, Cor, Modificadores), **Áudio** e **Desempenho** (proxy e timecode). A galeria de efeitos passou a redesenhar também o Video Properties.
- Fase 4: o painel N do Sequencer ficou só com a visualização (Scene Preview/Render, View Settings, Safe Areas, Grease Pencil) e os painéis de add-ons, como o EDL. Os controles de vídeo e da strip agora estão só no Video Properties.

## 2026-12-19 - Properties: aba Vídeo (fase 1)

Novo contexto `BCONTEXT_VIDEO` (20, no fim da lista) com barra lateral própria e a seção Projeto (resolução, FPS, início, fim, lista de cortes, exportar). Aparece quando a cena tem strips ou a tela tem um Sequencer. O painel N não mudou. Testado na janela; falta abrir numa versão 0.7.4 um arquivo salvo com a aba ativa. Plano: [sequencer-menu-video-plano.md](sequencer-menu-video-plano.md).

## 2026-12-19 - Navegador de arquivos: miniaturas aproveitam a largura

Os blocos crescem até preencher a linha; em pastas filtradas só com mídia ficam baixos (5:8) e a imagem cabe por largura e altura. Testado na janela.

## 2026-12-19 - Sequencer: miniaturas de efeito sem faixas

`template_icon_view` ganhou `image_aspect` (altura/largura): a galeria de efeitos usa blocos no formato do vídeo. Testado na janela.

## 2026-12-19 - Sequencer: cache de imagem parada com NLA

- NLA na cena só desliga o cache das strips que ela anima (antes, de todas). Cena com NLA alheia renderiza na mesma velocidade e com os mesmos pixels de uma sem animação (0,15 s por quadro em 1080p).
- Corrigido: animação apontando a strip por `sequences["nome"]` (e não `sequences_all`) reaproveitava a imagem antiga.

## 2026-12-19 - Sequencer: redimensionar imagem no preview

- A alça do canto muda o tamanho de imagem e vídeo (encaixa em 100%; Ctrl solta). Usa o mesmo efeito Transform do zoom lento, então tamanho e posição continuam valendo com zoom, corte e transição.

## 2026-12-19 - Controle por IA: folha de quadros do vídeo

- `seq_folha` (até 36 quadros numa imagem, 12 por padrão) para a IA conferir a montagem de uma vez. O guia de vídeo ganhou a folha e a lista de cortes.

## 2026-12-19 - Sequencer: soltar vários arquivos na timeline

- Arrastar vários arquivos de fora para a timeline põe cada um numa strip, em sequência (ordem natural dos nomes), a partir do ponto solto; o áudio fica no começo do grupo. Antes só o primeiro entrava.
- `wm_window.c` cria um item de arraste por arquivo; `sequencer.files_drop` (C) chama `sequencer.add_dropped` (Python). Testado com arraste real do Windows (3 imagens e 1 áudio soltos na timeline).

## 2026-12-19 - Sequencer: exportação mais rápida

- O render de animação limpava o cache inteiro duas vezes por quadro, e cada imagem parada era reescalada a cada quadro (0,11 s em 1080p). Agora só o que depende do quadro é descartado.
- Trecho de 1080p com imagem parada e legenda: 0,176 para 0,08 s por quadro; 63 quadros com fade, transição, zoom e texto idênticos aos de antes.
- Não medido: o clipe inteiro depois da mudança; projetos feitos só de vídeo não devem ganhar.

## 2026-12-19 - Sequencer: lista de cortes e aparar com música

- **Importar lista de cortes** (painel Vídeo): um `.txt` com `tempo | imagem | nota` monta a faixa de imagens, repetindo arquivos; o `cortes_v1.txt` do clipe monta os 54 planos.
- Com música no trecho, aparar ou apagar e fechar deixa as legendas no tempo da música e puxa só as imagens (antes o buraco ficava).

## 2026-12-19 - Sequencer: roteiro no clipe e correções

- Transição e zoom lento deixavam a legenda escondida atrás da imagem; as legendas do trecho agora sobem de canal.
- Novo botão **Mover corte para cá**: leva o corte entre duas imagens até o cursor sem mexer no resto (10 cortes do clipe sem buraco, legendas no mesmo tempo).
- Efeito Transform (zoom lento) passa a usar todos os núcleos: play do zoom em 1080p de 8 para 25 FPS, imagem idêntica.
- Faltas vistas no roteiro: o lote de imagens não repete arquivo (o clipe usa 26 imagens em 54 planos); "Terminar no cursor" deixa o buraco quando há legenda sobre o trecho.

## 2026-12-19 - Sequencer: estilos de texto e alças maiores

- Strips de texto ganham o botão **Estilo** (legenda, título, legenda no alto, crédito) e "Usar este estilo em todos os textos" (travadas ficam de fora).
- Alças das pontas passam de 7 para 12 px no mínimo. Em strips estreitas continuam limitadas a um terço da largura.

## 2026-12-19 - Sequencer: miniaturas na timeline

- Strips de imagem e vídeo mostram uma miniatura no começo (liga/desliga em View > Show Thumbnails). Novo `sequencer_thumbs.c`.
- Usa o mesmo cache em disco do navegador de arquivos; um arquivo novo por redesenho, nenhum durante o play ou o arraste. A primeira geração roda na thread da interface.
- O vídeo mostra um quadro do arquivo, não o quadro do começo da strip. Se o arquivo mudar no disco, a miniatura atualiza ao reabrir o editor.

## 2026-12-19 - Sequencer: mover texto e imagem no preview

- Clicar no preview seleciona o texto ou a imagem; arrastar move, com encaixe no centro (Ctrl desliga) e botão direito para cancelar. A strip ativa ganha um contorno.
- Arrastar o quadrado no canto do texto muda o tamanho da fonte.
- A caixa de texto é aproximada; crop, espelhamento e strips de outros tipos por cima não são considerados. Imagem de tamanho diferente do vídeo só se move com Offset já ligado.
- Navegador Mídia: canal e cursor corretos quando o som é mais longo que o vídeo, e "Todas as imagens" usa a mesma lista de formatos do lote.

## 2026-12-19 - Sequencer: navegador Mídia no lugar do Asset Browser

Nas telas com Sequencer, o File Browser vira navegador de mídia (imagens, vídeos e áudio com miniatura),
com abas por tipo, "pôr na timeline" no cursor, "todas as imagens da pasta" e arraste nativo
(`sequencer_media.py`, `space_filebrowser.py`). O Asset Browser ganha um botão "Mídia" nessas telas.
O primeiro vídeo de uma timeline vazia leva a cena ao FPS dele, como o arraste já fazia.

## 2026-12-19 - Sequencer: lâmina, aparar no cursor, inserir e sobrescrever

- Botão **Lâmina** (clique na strip; gruda no cursor e nos marcadores; Esc ou botão direito sai).
- Segunda linha na barra da strip: trocar com a vizinha, começar/terminar no cursor (fecha o buraco), inserir e sobrescrever no cursor, e um balão com tempo e duração.
- Corrigido: **Cortar** numa imagem com zoom lento deixava a metade direita preta. O zoom agora vale para as duas metades, mas reinicia em cada uma.
- Apagar/aparar e fechar mantém o buraco quando puxar uma strip a faria colidir com outra (a engine a trocaria de canal).
- Testado em segundo plano (posições, pixels, desfazer/refazer) e com cliques na janela.

## 2026-12-19 - Sequencer: galeria de efeitos, zoom lento e painel Vídeo

- Botão "Efeitos" e painel lateral com miniaturas feitas do quadro da própria strip (imagem e vídeo): preto e branco, vivo, quente, frio, escuro, claro, espelhar, zoom lento.
- Zoom lento usa o efeito Transform (`AGE zoom <strip>`), com a strip original muda; fade, transição, arraste, mudo e duplicar acompanham.
- Painel "Vídeo" na lateral: resolução, FPS, início, fim e exportar.

## 2026-12-19 — Sequencer: correções da revisão do Codex

- Lote da IA: valores de propriedade são validados antes de mexer (antes, um erro tardio deixava o lote pela metade); som novo exige o canal livre dali em diante; a revisão cobre todas as propriedades editáveis; meta aberta é recusada; apagar não remove animação própria.
- Fade: curva manual (Bezier ou com modificador) não é mais tratada como fade.
- Transição recusa strip com blend que seria trocado; avisa quando o filme não tem material antes do corte.
- Exportar garante lados pares em qualquer porcentagem. Imagens e legendas recusam meta aberta.

## 2026-12-19 — Sequencer: várias imagens, legendas .srt e exportar vídeo

- `sequencer.add_images`: várias imagens viram strips em sequência, em ordem numérica, por duração ou trocando nos marcadores.
- `sequencer.import_subtitles`: cada entrada do `.srt` (UTF-8 ou cp1252) vira uma strip de texto; sobrepostas vão para outro canal.
- `sequencer.export_video`: MP4 H.264/AAC pelo render do Sequencer; as configurações da cena voltam depois. Lado ímpar perde 1 px.
- Os três estão na barra flutuante e no menu Add.

## 2026-12-19 — Sequencer: botões flutuantes, apagar fechando o buraco e transição

- Barra fixa na timeline (imagem, som, texto, marcar batida, fechar buraco) e barra sobre a strip ativa (cortar, duplicar, apagar, apagar e fechar, mudo, fade, transição). Botão "Botões" no cabeçalho esconde.
- `sequencer.ripple_delete`: apaga e puxa as seguintes; a música não conta, e nada anda se outra strip ainda cobre o trecho ou há uma travada depois.
- `sequencer.transition_add`: a strip sobe um canal, começa antes e entra com fade sobre a anterior.
- Cada botão cria o próprio passo de desfazer (testado desfazendo cinco passos).

## 2026-12-19 — Sequencer: funções para IA (estado, quadro e edição em lote)

- Controle por IA: `seq_estado` (timeline e revisão), `seq_quadro` (frame composto pelo caminho do render final) e `seq_editar` (lote com simulação).
- O lote é validado antes de mexer: strip travada, arquivo ausente, sobreposição no mesmo canal ou revisão antiga recusam tudo. Um desfazer reverte o lote.
- Mover ou aparar pelo lote leva o fade junto.
- Ferramentas no servidor MCP (repositório AnastacioDocs); o add-on da engine é cópia de `tools/criador`.

## 2026-12-19 — Sequencer: fade arrastando o canto da strip

- Alças amarelas nos cantos de cima: arrastar cria o fade de entrada ou de saída, com a rampa desenhada na strip; ESC desfaz. No menu Strip, "Fade In and Out".
- Operador `sequencer.fade_set(strip, fade_in, fade_out)` para scripts e IA. São keyframes comuns em `blend_alpha` (volume no áudio). Recusa strip travada ou com animação própria.
- O cache de imagem parada agora olha só a animação da própria strip: antes qualquer animação na cena o desligava. Fade em modo que não seja Replace não impede o cache.
- Limite conhecido: aparar a strip depois não move os keyframes do fade; refazer o fade.

## 2026-12-19 — Sequencer: snap magnético no arraste

- O arraste de strips e alças encaixa sozinho em bordas de outras strips, playhead, marcadores e início/fim da cena (10 px), com linha-guia amarela. Ctrl inverte; botão de ímã no cabeçalho (`SpaceSequenceEditor.use_snap`).
- Antes o snap só existia segurando Ctrl. Trocar só de canal não puxa a strip no tempo.
- Testado no editor arrastando com o mouse: ligado, com Ctrl, desligado e desligado com Ctrl.

## 2026-12-19 — Sequencer: prefetch não lê mais a strip em edição

- Editar uma strip durante o play podia deixar no preview a imagem antiga: a thread lia a strip enquanto ela mudava e guardava o resultado depois da invalidação.
- A thread agora trabalha numa cópia da strip feita na thread principal, e o cache tem um número de geração: o que foi preparado antes de uma invalidação é descartado.
- Multiview e proxy em arquivo próprio ficam sem prefetch.
- Teste no editor: sete strips editadas no início do prefetch, mais uma apagada, duas rodadas, nenhum pixel antigo.

## 2026-12-19 — Sequencer: preview a 30 FPS, debug por etapa e prefetch

Play de um vídeo clipe 1080p (54 strips de imagem PNG) subiu de ~11 para 30 FPS. A imagem parada era guardada sem escala e reescalada (34 ms) a cada frame; agora o resultado escalado fica no cache. Com "Show FPS" ligado, o preview mostra durante o play o tempo de cada etapa; strips de imagem ganham uma linha de cache (verde pronta, laranja não). Uma thread prepara até 3 strips de imagem dos próximos 2 s, e os cortes deixaram de travar (frames 4900–5300: média 33,3 ms, p95 34,7, nenhum acima de 45).

Também corrigido, para todos os caches de imagem e vídeo (`MEM_CacheLimiter.h`, `moviecache.c`): com o cache cheio, o item recém-guardado era o próximo descartado, e o limitador não tinha trava entre threads. Sem prefetch para filmes e Scene strips. Linux, Web e Android não compilados.

## 2026-12-19 — Compila no GCC 14/15 e no ld novo (Ubuntu 25.10 e 26.04), sem contornos

Corrigido no código o que o CI só passava com `-fpermissive` e libs X11 no fim do link: `normalize`/`getNormalized` de `intern/elbeem/intern/ntl_vector3dim.h` e `intern/smoke/intern/VEC3.h` (são funções livres, não métodos); assinatura dos listeners em `space_userpref.c`; `float *` de matriz em `drawobject.c`; tipos trocados de `datatoc_forkawesome_icon_font_ttf(_size)` em `ED_datafiles.h`; `intern/ghost/CMakeLists.txt` põe as libs X11 como dependência de `bf_intern_ghost` (o ld novo, com `--as-needed`, descartava a libX11 posta antes). `ffmpeg-novo-build.yml` agora roda sem contornos: verde nas duas distros, com H.264, MPEG-4, VP9 e MJPEG tocando. Windows compila (link final pendente por processo aberto).

## 2026-12-19 — Build completo e Video Player com FFmpeg 7.1 e 8.0 (CI)

Workflow manual `ffmpeg-novo-build.yml`: build completo (editor + player, sem Cycles/OIIO/OCIO) no Ubuntu 25.10 (FFmpeg 7.1) e 26.04 (8.0), com o FFmpeg do sistema, e teste do Video Player (`video_texture_test.py`): H.264, MPEG-4, VP9 e MJPEG tocam RGB nas duas. Achou e corrigiu mais um trecho: o plugin FFmpeg do audaspace (`FFMPEGReader/Writer.cpp`, `ch_layout`, `AV_INPUT_BUFFER_MIN_SIZE`). Para o build passar o CI usa contornos que NÃO estão no código: `-fpermissive` (o GCC 14/15 recusa código antigo em `intern/elbeem`, `intern/smoke`, `space_userpref.c`, `drawobject.c`, `creator.c`) e `-lX11 -lXi -lXinerama -lXxf86vm -lXfixes -lXrender -lXext` no fim do link (o ld novo descarta as libs X postas antes do `libbf_intern_ghost.a`). Consertar isso no código fica para outra manutenção. O pacote oficial continua com o FFmpeg 4.4 do container 22.04. Não testado: gravar vídeo (Render Animation) com o FFmpeg novo.

## 2026-12-19 — FFmpeg 7 e 8 compilam (CI)

Workflow manual `ffmpeg-novo-test.yml` compila só os 6 arquivos que usam o FFmpeg (Video Player, `anim_movie`, `writeffmpeg`, `indexer`, `util` do imbuf, `bpy_app_ffmpeg`) no Ubuntu 25.10 (FFmpeg 7.1) e 26.04 (8.0). Achou que `writeffmpeg.c` (gravação de vídeo do Render Animation) quebrava o build inteiro por usar `channels`, `channel_layout`, `top_field_first`, `AV_CODEC_CAP_AUTO_THREADS` e `FF_MIN_BUFFER_SIZE`; portado com atalhos em `ffmpeg_compat.h` (`FFMPEG_CTX_CHANNELS` etc.), sem mudar o comportamento no FFmpeg 4.4. Verde nas duas distros; o Windows compila. Não testado: tocar vídeo e gravar com o FFmpeg novo (exigiria build completo). `install-python311.sh` não pede mais `lzma`/`lzma-dev` (sumiram do apt novo).

## 2026-12-18 — API Python: girar e clarear o HDRI do World durante o jogo

`KX_WorldInfo` ganhou `environmentRotation` (radianos, em Z) e `environmentStrength` (1 = normal), leitura e escrita. São uniforms lidos a cada frame, sem recompilar shader; só valem para Image com coordenada Equirectangular. Documentado em `bge.types.KX_WorldInfo.rst`. Teste: `jogo_world_rotacao_api`.

## 2026-12-18 — Blur do World também volta a viewport para Scene World

O Blur (`lod_bias`) do slot de imagem do World agora faz o mesmo que Rotation/Strength: devolve as 3D Views a "Scene World" (`rna_World_blur_update`). Antes a prévia sobrepunha o valor editado. Teste: `editor_ambiente_rotacao_world`.

## 2026-12-18 — Linux liga o FFmpeg; HDRI do World gira na viewport

- **Video Player no Linux** (Fumangy no Ubuntu 26.04, musikai no Mint 22.3): os pacotes saíam com `WITH_CODEC_FFMPEG=OFF`,
  então `texture.VideoFFmpeg` não existia (`module 'VideoTexture' has no attribute 'VideoFFmpeg'`). Presets `linux-runtime` e
  `linux-editor` agora ligam o FFmpeg (o port 4.x/6.x já existia); `container-build-22.04.sh` confere que `lib/` leva
  libavcodec/libavformat/libswscale. `anastacio_video.py` avisa com clareza quando o build não tem FFmpeg. NÃO testado
  no Linux ainda.
- **Rotação do HDRI**: com a prévia da 3D View em outro HDRI, a viewport usava a rotação da própria view e ignorava o World; girar
  Rotation/Strength na aba World (ou escolher imagem ali) agora volta as views para "Scene World". Teste novo `jogo_world_rotacao`.

## 2026-12-17 — Cook grava o contorno dos alpha cards

- Com "Trim Alpha Cards" ligado, o Cook grava no `.cooked` o contorno de cada desenho de card (chave: arquivo da imagem, retângulo UV, grade do atlas). Na carga seguinte o alfa não é lido nem o contorno recalculado; imagem alterada muda a chave. Players antigos param de ler antes desses registros.
- Malha sem quad elegível (ex.: já recortada por `tools/trim_alpha_cards.py`) sai antes de virar BMesh.
- Testado no Windows: 90 cards, 1 contorno gravado e usado nos 90; cena já recortada carrega sem recorte. Imagem alterada e Web/Android não testados.

## 2026-12-17 — Web: partículas GPU invisíveis (profundidade lida como zero)

- Textura de profundidade sem compare era criada com `MAG_FILTER` linear: no WebGL2 ela fica incompleta, lê 0 e o soft particles apagava todo sprite. Na Web passa a `NEAREST` (`gpu_texture.c`); sombras (compare) e desktop sem mudança.
- Testado no Chrome com a cena de partículas. `GPU_texture_filter_mode` ainda pode religar o linear (chamadas no compositing do editor).

## 2026-12-17 — Recorte no play desligado por padrão

- `game_settings.use_trim_alpha_cards` agora começa desligado (bit `SCE_TRIM_ALPHA_CARDS`); as entradas abaixo que dizem o contrário estão superadas.
- Cache do recorte por thread (`LibLoad` assíncrono); soft body e malhas com grupos de vértices ficam de fora.
- Aberto para quem ligar a opção: a colisão usa a malha recortada, UV animada/textura trocada pode sumir, índices de vértices mudam.

## 2026-12-17 — Opção de cena "Trim Alpha Cards" para o recorte no play

- Novo bit `SCE_NO_TRIM_ALPHA_CARDS` em `GameData.lodflag` (invertido: arquivos antigos ficam com o recorte ligado) e
  propriedade RNA `game_settings.use_trim_alpha_cards`, na caixa de LOD da aba Scene (Range), com tradução pt/es/ru.
- `BL_ConvertMesh` só chama `BL_TrimAlphaCards` quando a opção está ligada; `ANASTACIO_TRIM_CARDS=0` continua valendo.
- Teste (Linux, llvmpipe, cena de cards antiga): ligada 175 ms/quadro com `alpha cards trimmed 90/90`; desligada
  328 ms, sem recorte. A opção salva no arquivo e vai junto no jogo exportado.

## 2026-12-17 — Recorte automático de cards com alfa ao carregar a cena (jogos prontos ganham só com o play)

- `BL_TrimAlphaCards` (Converter), chamado em `BL_ConvertMesh`: cada face de 4 lados cujo material tira o alfa só de
  uma imagem vira o polígono convexo do contorno (`RAS_SpriteOutline`, até 8 cantos), sem tocar no arquivo. Só quando
  é exato: material sem nós/shader próprio, Alpha Blend/Clip/Sort/Coverage ou Z Transparency, alfa do material 0,
  um slot de imagem com Alpha em Mix fator 1, UV sem offset/escala; face plana em paralelogramo e UV paralelogramo
  dentro de 0..1; objeto sem modificadores e malha sem shape keys. UV e cores dos cantos novos interpoladas na face
  antiga (`BM_loop_interp_from_face`). Cache por imagem e retângulo de texels; o log `[Load] convert` mostra
  "alpha cards trimmed N/M Xms". `ANASTACIO_TRIM_CARDS=0` desliga.
- Impostor Multi-Angle: `KX_LodManager` avisa a grade do atlas (`BL_TrimAlphaCardsSetAtlas`) e o contorno sai da
  união das células, igual ao bake.
- Medido em Linux/llvmpipe (build local), arquivos antigos sem recorte: cards de folha (`criar_cena_arvore_cards.py`)
  165/173 ms contra 310/327 ms (−47%), 36 px diferentes, 2 ms de carga; impostor de 8 vistas (400 árvores, sombra)
  182/203 ms contra 271/305 ms (−33%), 72 px diferentes (o mesmo do bake), 11 ms de carga.
- Não faz: trocar Alpha Blend por Clip (a sombra do impostor antigo continua sólida; refazer o bake); recortar
  colisão separada; objetos com modificadores. Não compilado no Windows/MSVC nem na Web.

## 2026-12-17 — Recorte de cards e de partículas: correções da revisão

- `tools/trim_alpha_cards.py`: os vértices novos interpolam pesos de grupos, shape keys, UVs e cores; a solda final só junta vértices iguais em tudo.
- `RAS_SpriteAlphaUnion`: a união do flipbook segue as células fracionárias do shader quando a textura não divide exato pela grade; grade mais fina que a textura usa o quad inteiro.
- Testado: interpolação conferida num card (contorno e grade) e build no Windows. Flipbook não divisível não testado em cena.

## 2026-12-17 — Partículas GPU: sprite recortado no contorno (menos overdraw) e emissores no Mesa

- `RAS_ParticleBuffer::RebuildShape`: cada partícula é desenhada como leque (`GL_TRIANGLE_FAN`) com a forma do
  sprite em vez do quad: look padrão e Dissolve com textura usam o contorno justo da textura (união dos quadros do
  flipbook, `RAS_SpriteOutline.cpp`, mesmo algoritmo do impostor, qualquer alfa > 0 conta); sem textura, e os looks
  Smoke, Sparkle e Rainbow Trail, usam um octógono em volta do disco (−17% de área, mesmos pixels). Fire, Tornado,
  Wind, Aurora, Reflector e shaders do usuário seguem com o quad. Refeito ao trocar textura, flipbook ou look.
  Automático: jogos prontos ganham sem refazer nada. `ANASTACIO_PARTICLE_TRIM=0` desenha o quad (medição).
- **Bug:** no Mesa (Linux Intel/AMD/llvmpipe) o programa de transform feedback não linkava ("vertex shader does not
  write to gl_Position") e todo emissor era desligado. O shader de update agora escreve `gl_Position`.
- Medido em Linux/llvmpipe (build local, `criar_cena_recorte_particulas.py`, 3 x 600 sprites grandes, 2 rodadas):
  textura 597/556 ms contra 845/851 ms (−32%), imagem igual (diferença máxima 1/255); redondo 620/615 contra
  686/623 ms (ruído alto); Smoke sem ganho medido (sprites pequenos na tela). Não compilado no Windows/MSVC nem na
  Web; validar na GPU real.

## 2026-12-17 — Estudo descartado: cards de folha opacos com malha na silhueta exata

- Teste (código não mantido): marching squares do alfa numa grade por card, faces coplanares unidas, material
  Opaque. Cena `criar_cena_arvore_cards.py`, Linux/llvmpipe, 2 rodadas: original 306/330 ms; contorno justo com
  Clip 150/140 ms (576 triângulos por árvore); exata 16x16 opaca 181/182 ms (5.650 tri); exata 32x32 opaca
  238/243 ms (12.803 tri); exata 32x32 com Clip 260/248 ms.
- Pior que o contorno em tempo e em imagem: borda clara onde a textura não tem cor fora da folha (precisaria
  dilatar a cor), folhas finas viram blocos em 16x16. Corta o mesmo overdraw que o contorno já cortava de ganho
  real; o resto vira custo de vértice. Fica o contorno justo com Alpha Clip.

## 2026-12-17 — `tools/trim_alpha_cards.py`: contorno justo nos cards (padrão)

- `--shape outline` (padrão): cada card com UV retangular vira um n-gon convexo de até `--corners 8` cantos em
  volta dos texels com alfa ≥ limiar (mesmo algoritmo do impostor, `outline_polygon` ganhou `threshold`). Uma face
  por card, qualquer que seja o desenho. UV não retangular ou com repetição cai na grade; `--shape grid` mantém a
  grade de antes.
- Medido em Linux/llvmpipe com `criar_cena_arvore_cards.py` (90 cards): original 274/269 ms; grade 8x8 181/181 ms
  (42% da área, 630 faces); contorno 141/139 ms (30% da área, 90 faces): −48% contra o original, −23% contra a
  grade. 59 px diferentes do original (de 921.600).

## 2026-12-17 — Impostor de LOD: recorte com contorno justo (padrão)

- `anastacio_impostor_trim.outline_polygon`: envoltória convexa dos texels não vazios (união das vistas, com
  margem), reduzida a 8 cantos estendendo as arestas vizinhas (remove a aresta que menos acrescenta área) e
  cortada no limite da imagem. Contém todo texel visível; vira um n-gon só. Python puro, testado fora do editor.
- `Scene.lod_impostor_trim_grid` vira "Trim Shape": `OUTLINE` (padrão) ou grade 4/8/16 como antes. Traduções
  pt_BR/es/ru atualizadas. Cena de teste aceita o modo (`1` contorno, `4/8/16` grade, `0` inteiro).
- Medido em Linux/llvmpipe, 400 árvores, sol com sombra, 3 rodadas: quad inteiro 294/305/268 ms; grade 8x8 232/233/229
  ms (56% da área); contorno 194/204/200 ms (49% da área, 1 face): −32% contra o inteiro, −13% contra a grade.
  72 px diferentes do inteiro (sombra). Árvore côncava (copa em "Y") pode preferir a grade.

## 2026-12-17 — Impostor de LOD: sombra com o contorno da copa (material em Alpha Clip)

- **Bug:** a sombra do impostor era o quad inteiro (retângulo sólido). O material saía do bake com Z Transparency e
  Blend Mode Opaque, que o jogo promove para Alpha Blend; material Alpha Blend sem Colored Shadow vai para o balde
  de sombra sólida (`RAS_BucketManager`), desenhado sem a textura. Com o recorte, a sombra virava blocos das faces.
- **Correção:** o bake (`properties_game_object.py`) põe o material do impostor em Alpha Clip, que vai para o balde
  de sombra alpha (shader do material, descarta por alpha). Bônus: sem a ordenação por objeto do Alpha Blend.
  Impostores já existentes só mudam ao refazer o bake (ou trocando o Blend Mode para Alpha Clip à mão).
- Medido em Linux/llvmpipe, `criar_cena_impostor_recorte.py` com `SOMBRA=1` (sol 2048 px), 400 árvores:
  sombra com a forma da copa; recortado x quad inteiro 241/231 ms x 292/292 ms (−19%); 70 px diferentes entre os dois.
  Borda do impostor fica dura (Clip). Validar visual na GPU real.

## 2026-12-17 — Impostor de LOD: recorte automático das áreas vazias do quad

- `Bake Impostor Texture` (`OBJECT_OT_bake_lod_impostor`) ganha **Trim Empty Areas** (ligado por padrão) e a grade
  (4x4, 8x8 ou 16x16; `Scene.lod_impostor_trim`, `Scene.lod_impostor_trim_grid`). O quad vira só as células onde
  alguma vista do atlas tem alfa; as vizinhas da mesma linha viram um quad só. A máscara é a união de todas as
  vistas, porque o jogo troca a célula no mesmo quad. A margem de `cell/128` texels protege dos mipmaps.
- Lógica pura em `bl_operators/anastacio_impostor_trim.py`; o runtime não muda: as UVs continuam 0..1 por vista e
  `KX_ImpostorAtlasDeformer` já remapeia qualquer número de vértices.
- Medido no Linux (Mesa llvmpipe, 1280x720, `tools/debug/cenas/criar_cena_impostor_recorte.py`, 400 árvores, 8
  vistas): o quad ficou com 56% da área e 8 faces; frame de 216–218 ms para 179–185 ms (−17%), imagem igual (0
  pixels diferentes). Em GPU real o ganho tende a ser menor; falta confirmar no Windows.
- Ferramentas da mesma investigação: `tools/trim_alpha_cards.py` (recorta cards de folhagem já existentes) e
  `tools/debug/cenas/criar_cena_arvore_cards.py` (−35% de frame no mesmo ambiente).

## 2026-12-17 — Editor de nós: abas de organização em um segundo grupo

- `space_node.c`: na barra flutuante, Group, Presets e Layout ficam em uma segunda cápsula depois do Output.
- O botão ≡ abre um menu com duas caixas: Floating Bar e Organization Tabs (`show_node_tabs_organization`).

## 2026-12-17 — Editor de nós: barra de cima mais limpa e abas em ordem de fluxo

- `space_node.py`: botão das abas e filtros de entrada/saída logo depois dos menus; botões de copiar/colar saem
  da barra (Ctrl+C/Ctrl+V continuam).
- `nodeitems_builtins.py`: categorias em ordem entrada → processamento → saída, depois Group, Presets e Layout.

## 2026-12-17 — Editor de nós: ícones que faltavam nas abas e fundo sem grade

- `interface_panel.c`: ícones para Matte, Distort, Pattern, Textures, Shader e Fragment na barra de abas.
- A grade de fundo chegou a ser removida (`fc57efe15`) e voltou em seguida, a pedido: ficou estranho sem ela.

## 2026-12-17 — Editor de nós: sem Grease Pencil e GLSL Library dentro de Script

- `space_node.py`: painéis e abas de Grease Pencil deixam de ser registrados no editor de nós.
- `nodeitems_builtins.py`: a categoria GLSL Library foi unida à Script (node GLSL Script no topo, biblioteca abaixo).
