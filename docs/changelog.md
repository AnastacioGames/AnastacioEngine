# Changelog — AnastacioEngine

Registro histórico do que foi feito, alterado ou adicionado no fork. Entradas antigas preservam o contexto
da época e podem conter hipóteses corrigidas em entradas posteriores. Para o estado vigente, consulte
`docs/roadmap.md` e `relatorio-melhorias-anastacioengine.md`.

**Como está organizado.** Este arquivo guarda as entradas recentes (novas entradas vão no topo). O histórico antigo está em [changelog-arquivo.md](changelog-arquivo.md); não leia inteiro, use grep. Quando este arquivo passar de ~60 KB, mova as entradas mais antigas para o fim do arquivo.



## 2026-12-26 — `ID user decrement error` ao fechar o jogo

- Libertar a cópia de jogo de uma armature descontava um utilizador das actions e sons dos atuadores que a
  cópia nunca tinha somado (400 erros na cena de 400 personagens; agora nenhum).

## 2026-12-25 — Animação de armatures: destino das curvas guardado

- Cada armature guarda o osso e a propriedade de cada curva em vez de resolver o caminho RNA todo frame
  (`animsys_evaluate_action_pose_cached`). `RANGE_ANIM_NOBIND=1` volta ao caminho antigo para comparar.
- `anim_400c` no Linux (VM sem GPU): `Animations` 8,4 → 4,9 ms (três pares alternados).
- Mesma pose nos dois caminhos em cada avaliação (cena com mistura de camadas, troca de action, cópia e
  curva desligada; e os 400 personagens); ASan sem erros. Não testado: jogo real, Windows e Web.

## 2026-12-25 — Runtime Web no CI

- Job `web` em `linux-build.yml`: compila o runtime wasm32 e roda teclado, toque, filtros, física, áudio,
  imagem e save num Chrome headless (`tools/web/ci-linux.sh`, também usável à mão).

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

## 2026-12-15 — Instancing com Alpha Blend: instâncias ordenadas de trás para frente

- Ideia vinda da revisão da UPBGE weekly-build-114 (EEVEE-Game ordena instâncias transparentes uma a uma).
- Defeito: no passe principal o `ALPHA_INSTANCING_BUCKET` era desenhado com `RenderBasicBuckets`, sem ordenar;
  as instâncias de um material Alpha com Geometry Instancing se misturavam na ordem do buffer, não pela profundidade.
  Só o passe de sombra/profundidade ordenava. Duplis, Add Object e grupos não eram afetados (cada réplica tem o próprio slot).
- Correção (`RAS_BucketManager.cpp`, nos dois modos de render): `RenderSortedBuckets`, que liga `m_sort` e faz
  `RunInstancingNode` ordenar o buffer. A ordenação continua pela origem do objeto, não pelo centro da caixa.
- Teste: `tools/debug/cenas/criar_cena_instancing_alpha.py` (3 planos Alpha com Object Color, criados em duas ordens).
  Antes as imagens diferiam; agora são idênticas pixel a pixel. Conferência no jogo real e FPS com muitas instâncias pendentes.
- LOD no Static Batch checado na mesma revisão: já estava certo (objetos com LOD ficam fora do batch).
- **Limitação conhecida:** o grupo de instancing Alpha é desenhado inteiro, numa chamada só, antes dos Alpha comuns,
  que são ordenados depois. Um Alpha comum mais distante sai por cima de uma instância mais próxima
  (`criar_cena_instancing_alpha_misto.py`: a sobreposição dá a mesma cor nas duas posições). Corrigir exigiria
  intercalar o grupo na fila ordenada (posição única) ou dividi-lo por faixas de profundidade; fica para quando um jogo precisar.
- Auditoria do jitter do TAA nos efeitos em tela (SSAO, SSR, SSGI, névoa): sem defeito. Os filtros usam as mesmas matrizes
  jitteradas do depth. Medido com `medir_taa_efeitos_jitter.py` (câmera parada, piso rasante): o TAA reduz a cintilação dos
  efeitos em 15 a 22%. O SSGI só age em material PBR. O motion blur de câmera usa matrizes sem jitter (erro de até meio pixel).

## 2026-12-15 — Prévia de ambiente: fundo nítido e botão Quality

- O Blur padrão do popover Lighting passou de 0,5 para **0** (antes somava 4 níveis de mipmap e deixava o fundo,
  de 1774 px, borrado). `env_blur_ofs` agora é o próprio valor do slider; o Blur gravado em vistas antigas muda.
- Botão **Quality** (High / Medium / Low) no popover: soma 0, 1 ou 2 níveis de mipmap ao fundo
  (`View3D.env_quality`, usa um byte do `env_pad`; 0 = High). Só a viewport; Use in Game não copia a qualidade.
- Teste: `editor_ambiente_qualidade`. Web/Android não testados.

## 2026-12-14 — 3D View: prévia de ambiente (HDRI) no shading Material

- Popover **Viewport Shading > Lighting**: Scene World ou 8 HDRIs (CC0, Poly Haven, os do Blender), **Scene Lights**
  (desligado por padrão), Rotation, Strength, World Opacity e Blur; esferas fosca e cromada no canto.
- Só muda a viewport: os HDRIs são Worlds de um Main privado (`gpu_env_preview.c`), com variantes próprias de
  GPUMaterial. World ganhou `env_rotation`/`env_gain` (0 = como antes), base para o futuro "Usar no jogo".
- Mais 10 fundos de jogo (deserto, neve, espaço, fundo do mar, vulcão, neon, fantasia, toon, cidade à noite, cidade
  com montanhas), gerados com ferramenta de imagens, em `.jpg` com a emenda suavizada
  (`tools/debug/preparar_fundos_jogo.py`; os originais ficam em `studiolights/jogo/`, fora do instalador).
- **Custom Image**: campo de arquivo no popover (panorama 2:1, PNG/JPG/EXR/HDR) vira o 19º ambiente; o caminho vale
  só na sessão (sem DNA novo) e **Use in Game** grava a imagem empacotada no World. Trocar a imagem limpa os caches
  por ponteiro (SH9 e variantes de material). Teste: `editor_ambiente_propria`.
- Aba **World > Sky > Environment Image** (painel fechado por padrão): as mesmas miniaturas aplicam o ambiente direto no World, mais **Load Image**, remover, Rotation, Strength e Blur. Operadores: `world.environment_apply`, `world.environment_from_file`, `world.environment_remove`. Teste: `editor_ambiente_aba_world`.
- Botão **Use in Game** no popover (`world.use_environment_preview`): grava o ambiente escolhido no World da cena
  (imagem empacotada, fundo + reflexo + luz ambiente, céu Atmospheric e nós desligados) com a rotação, a força e o
  blur da prévia. World ganhou `environment_rotation` e `environment_strength`; aviso de Web/Android no popover.
- Testes: `editor_previa_ambiente`, `jogo_world_hdri`. Web/Android não testados.

## 2026-12-14 — Quick Material: Matcap

- Oito matcaps próprias (geradas por `tools/debug/gerar_matcaps.py`) e **Use My Image...**, nos lados Classic e PBR;
  a imagem vai empacotada no arquivo. Classic usa a coordenada **Normal** do slot (o nó Geometry muda de espaço
  em cena com nós PBR).

## 2026-12-14 — 3D View: barras flutuantes (câmera, luz e empty) com visual novo

- Barra única arredondada, com sombra e contorno, no lugar das caixas soltas, e selo colorido atrás do ícone de
  cada botão (`UI_block_draw_bar_background`, `UI_block_icon_chips_draw`).

## 2026-12-14 — Quick Material: amostras nos materiais em camadas

- **Blend by Mask** e **Wet Patches** aparecem como amostra e nome, como os materiais prontos.

## 2026-12-14 — UI Tree: peças do HUD na faixa de presets

- A aba **HUD** da faixa mostra, além do HUD pronto, as sete peças (Progress Bar, Label, Gauge, Minimap, Dialogue
  Box, Microphone Meter, Tuner) com miniatura; o clique põe a peça na tela HUD (cria se não houver)
  (`node.range_ui_tree_hud_widget`).

## 2026-12-14 — Presets de shader e materiais prontos refeitos

- **Presets de shader** (Node Editor): funcionam com o Extended Material (nó Output antigo) e com o PBR; o Alpha é
  ligado sozinho nos dois. Clicar em outro preset troca o anterior (ligações feitas pelo usuário nessas entradas são
  substituídas). Toon, Toon Outline, Hologram e Water Waves passaram a GLSL sem a iluminação do material. Dissolve
  anima sozinho (entrada **Speed**; 0 deixa o Amount sob controle do jogo). Grupos antigos continuam no arquivo.
- **Ready-made Material** (Quick Material): grade com amostras no painel; reflexo de estúdio em plástico, metal, ouro,
  borracha, madeira e vidro; veios de madeira; brilho com gradiente; novo **Reflective (signs, vests)** com
  retrorreflexão.
- Miniaturas renderizadas no runtime pelos próprios efeitos: `tools/debug/gerar_miniaturas_shader.py`.
- Testado no Windows; falta Web/Android.

## 2026-12-14 — Logic Tree: miniaturas 3D das receitas; selos das barras suavizados

- As seis receitas e os presets de interface (menu e HUD) trocaram os desenhos chapados por cenas 3D com a mesma câmera, luz e paleta
  (`tools/debug/gerar_miniaturas_logica.py`).
- Os selos das abas e da barra flutuante têm cantos suavizados (`UI_draw_roundbox_smooth`).

## 2026-12-14 — Node Editor: selos coloridos nas abas de tipo do cabeçalho

- Shader, Compositing, Logic e UI com o ícone num selo da cor da categoria, como na barra flutuante; na aba
  selecionada o selo fica escuro (`UI_region_enum_chips_draw`).
- Aba **HUD** da barra flutuante (UI Tree) ganhou ícone e cor.

## 2026-12-14 — Logic Tree: gravador com linha do tempo (fase 3 do `fios-vivos-plan.md`)

- Botão Timeline no cabeçalho: depois do jogo (P), uma barra no rodapé repete os últimos 60 s. Tocar em câmera
  lenta (0,25×), arrastar o cursor e disparo anterior/próximo do nó ativo; fios, rastro e vista em camadas seguem o
  cursor.
- Motor: buffer circular de 32768 intervalos (aceso de/até) em `wm_event_system.c`; RNA `debug_history` nos bricks
  e `WindowManager.logic_debug_time`. Portas seguidas (porta → porta) passam a acender também ao vivo.

## 2026-12-14 — Node Editor: visual da barra flutuante de abas

- Barra em cápsula com sombra; cada ícone num selo da cor da categoria (Triggers azul, Logic âmbar, Actions verde,
  Recipes roxo). Vale para Logic Tree, UI Tree, Shader e Compositing (`node_draw_tabs_bar`).

## 2026-12-14 — Logic Tree: rastro nos fios (fase 2 do `fios-vivos-plan.md`)

- Fio usado há pouco guarda um brilho que some em 4 s; contas de luz mais juntas quanto mais disparos recentes
  (até 6). Botão Trail no cabeçalho, junto do Highlight Active. Só Python.

## 2026-12-14 — Logic Tree: contagem de disparos (fase 1 do `fios-vivos-plan.md`)

- Selo `×N` em cada nó com as vezes que disparou no último jogo (tecla P); nós e fios que nunca dispararam ficam
  apagados. Botão Fire Count no cabeçalho; RNA `debug_count` nos bricks (-1 sem jogo registrado).
- Brick apagado, outro arquivo e desfazer descartam a contagem. A coleta passa a valer desde o primeiro quadro.

## 2026-12-14 — Vistas em camadas: peso medido e cena explodida otimizada

- Cena explodida: a geometria de cada objeto fica em display lists e só o objeto alterado é refeito. Custo por
  redesenho: 100 cubos +22 → +13 ms, 600 cubos +130 → +15 ms, 100 Suzannes +888 → +4 ms. A primeira montagem
  continua lenta em cena densa.
- Jogo (1280x720): Frame X-ray ligado +0,4 ms de GPU; UI com profundidade 0,55 ms por tela, igual a sem ela.
- Layers View do UI Tree e da Logic Tree: diferença dentro do ruído do redesenho.

## 2026-12-14 — Raio-X do frame (fase 5 do `camadas-plan.md`)

- Caixa **Frame X-ray** no overlay de debug (Profile), desligada por padrão: folhas com sólidos e céu, câmeras,
  filtros e scripts e quadro final (`Ketsji/KX_FrameXray.cpp`). Vertical ou horizontal; clique isola.
- Só desktop e só a primeira cena nas três primeiras folhas. Com várias câmeras ou estéreo por olho aparece a
  última; o motion blur entra depois da folha final. Sem as partes 5b (mais marcas) e 5d (desligar etapa).
- Testado em janela invisível com e sem MSAA 4x, sem erro de GL. Falta TAAU, várias cenas e FPS desligado.

## 2026-12-14 — UI com profundidade no jogo (fase 4 do `camadas-plan.md`)

- Por Screen, no UI Tree: **Depth** (as camadas acompanham o mouse) e **Layered Entrance**. Desligados por padrão;
  o Backdrop não se move. Desenho, hover, clique e slider usam a mesma posição (`Screen.place`).
- Testado em janela invisível (paralaxe, hover, clique e entrada). Falta: slider, HUD, split screen, controle,
  Web e Android. Giroscópio é etapa separada.

## 2026-12-14 — 3D View: cena explodida por sistema (fase 2 do `camadas-plan.md`)

- Botão no cabeçalho da 3D View (desligado por padrão): folhas Collision, Occluders, Probes, LOD/Impostors e
  Lamps acima ou ao lado da cena, sem mover objetos (`startup/range_scene_layers.py`).
- Colisão desenhada como o jogo monta: esfera na origem com o raio do objeto; caixa, cilindro, cone e cápsula
  no centro da malha.
- Limites: convex hull mostra as arestas da malha; ignora Collider Object; malha acima de 3000 arestas vira
  caixa; até 600 objetos. Sem medição de desempenho em cena grande; menu não testado por clique.

## 2026-12-14 — Layers View do UI Tree em 3D (fase 1 do `camadas-plan.md`)

- Separação **3D**: botão do meio sobre a vista gira a pilha; X volta à frente.
- Arrastar uma folha muda o `layer` dos widgets dela (a folha acompanha o mouse; Esc cancela, Ctrl+Z desfaz);
  clicar no widget dentro da folha seleciona o nó; passar o mouse destaca a folha. Backdrop não se move.
- Desenho refeito: fora da tela com supersampling, folhas arredondadas com sombra e cor própria.
- Testado em janela invisível. Falta conferir com P se a ordem no jogo é a da vista.

## 2026-12-14 — Vistas em camadas: primeiras três fases (`camadas-plan.md`)

- Layers View do UI Tree com separação Diagonal, Horizontal ou Vertical; geometria e arraste extraídos para
  `range_layers_view.py`.
- Logic Tree ganha a Layers View (Sensors, Controllers, Actuators e os fios), desligada por padrão.
- Overlay de debug, seção Profile: caixa **Frame times** com CPU e GPU por estágio, sem gravar arquivo.
- Testado em janela invisível. Falta: realce da Logic Tree com o jogo rodando, FPS com o painel desligado,
  Web e Android.

## 2026-12-14 — Web: consultas de estado GL travavam o Firefox

- Cada quadro fazia 62 `getParameter` (buffer de índices do VAO pela emulação GL do Emscripten, framebuffer e
  draw buffers pelos nossos `EM_JS`). No Firefox cada um espera o processo da GPU: cerca de 7,5 ms por quadro.
- `blenderplayer/web_gl_state_cache.js` (`--pre-js`) acompanha esses estados e responde sem consultar o navegador.
- Medido com o Ping Pong do musikai no Firefox 165 Hz sem janela: p99 do quadro de 12,4 para 2,4 ms; imagem igual no
  Edge. Falta Firefox no Linux, cenas com sombra colorida, filtros 2D e probes, e a resposta do musikai.

## 2026-12-14 — Web: microtravadas e ritmo por taxa de tela (relato do musikai, 0.7.x)

- Desde `04c238491` a Web não espera dentro do quadro, mas o filtro de desenho de `UpdateSleepTime` continuava
  exigindo 1/60 s: quadro um pouco adiantado não era desenhado. Na Web o filtro só vale se o jogo pedir taxa de
  desenho ou animação abaixo da lógica.
- `LA_Launcher.cpp` escolhe o ritmo pela taxa medida do `requestAnimationFrame`: 60/59,94 Hz, um passo por quadro
  (`SetBrowserPacing`, passo travado); 120/180/240 Hz, pula os intermediários; 75/90/144/165 Hz, desenha todo
  quadro com lógica em passo fixo e interpolação. Nessas telas a GPU desenha mais que antes.
- Testado no Edge sem janela com `requestAnimationFrame` emulado (±1 ms), cubo girando: desenho regular em 59,94,
  60, 75 e 144 Hz; em 120 Hz, 6 intervalos irregulares em 480. Lógica a 60/s em todas. Falta navegador com tela real,
  celular e os jogos do relato.

## 2026-12-14: Layer e Layers View na UI Tree

- Sugestão de Skorge Games. Campo `Layer` em todo widget (`range_ui_draw.draw_order`, a mesma chave no jogo, na
  prévia do Node Editor e no HUD da 3D View). `Screen.items` passa a ser a lista única de desenho; botões e
  controles sobrepostos entregam o mouse só ao da frente. Bake antigo sem `layer` vale 0.
- **Layers View**: folhas em perspectiva no canto do Node Editor, em tempo real, arrastável e redimensionável; **Layer List** no painel N.

## 2026-12-13: crash ao sair de cena com texto bitmap replicado

- `RemoveScene` apagava as malhas antes dos objetos; a réplica com texto bitmap liberava a própria malha já apagada
  (`std::terminate` ao fechar o `level_selector` e o `start_menu` do YoFrankie). `UnregisterMesh` agora ignora
  malha que não está mais na cena.

## 2026-12-13: nó Mapping de arquivos antigos mantém os valores

- Arquivos com o nó Mapping antigo perdiam Location, Rotation e Scale ao abrir (voltavam ao padrão) e o addon do Cycles
  falhava com `no attribute 'rotation'`. `versioning_range.c` agora copia os valores para as entradas do nó.
- Não convertidos: Min/Max e troca de eixos (só aviso no console) e animação das antigas propriedades do nó.
- Arquivo já salvo sem a conversão não recupera os valores; é preciso o arquivo antigo.

## 2026-12-13: bibliotecas perdidas religadas e relatório de compatibilidade

- Biblioteca linkada cujo caminho não existe (`C:\...`, `G:\...`) é procurada pelo nome na pasta do arquivo principal
  (até 4 níveis, 20 mil entradas). Empate, busca incompleta ou biblioteca empacotada: não religa. O caminho novo é
  gravado ao salvar; o antigo fica em `Library.relocated_from`.
- Ao abrir, o cartão lista arquivos não encontrados, itens substituídos por vazios e o que foi religado, também em
  arquivo da versão atual. O Scene Doctor mostra os detalhes e o que foi convertido de BGE/UPBGE.
- O cartão mostra só nomes de arquivo, agrupados (faltando em vermelho, religados em verde), e encurta as listas
  em janela baixa.
- Novo `ID.is_missing` no Python.
- Testado no Windows com o Shuvit (UPBGE): 4 de 6 bibliotecas recuperadas. Falta Linux, Web e Android.

## 2026-12-13 - Controle por IA: começar liberado, Python livre, desfazer e cópia de segurança

- Preferências do addon: **Já começar liberado** e **Permitir Python livre** (as duas desligadas por padrão). A
  variável `ANASTACIO_CRIADOR_PY=1` continua valendo. No MCP, `editor_py` aceita a opção do editor aberto pelo usuário.
- Botão **Desfazer IA** na barra superior: um clique por ação. Não apaga arquivos que a IA tenha gravado; em Edit
  Mode vale o histórico do modo. O passo é gravado sempre por uma área neutra (no Editor de Texto ele se perdia).
- Projeto salvo ganha cópia em `<projeto>.backups/` antes da primeira alteração e antes de Python (se a última tiver
  mais de 60 s). Se a cópia falhar, a alteração é recusada.
- A IA não aciona os botões `wm.anastacio_*` sem Python liberado.
- Fonte em `AnastacioDocs/tools/criador`; testado com `teste_editor.py`, `teste_mcp.py` e `teste_lote.py`.

## 2026-12-13 - Standalone Player imprime direto no console, como na Range (Windows)

- O player só desvia `stdout`/`stderr` para `%TEMP%\range_runtime.log.txt` quando ninguém pode lê-los: duplo clique, saída
  em `NUL` ou console escondido por lançador de jogo exportado. Pelo editor, terminal, arquivo ou pipe, imprime direto.
- O player não esconde mais um console dividido com o editor ou o terminal.
- `RANGE_LOG_FILE=1` força o arquivo (usado pelas ferramentas que o leem); o editor define `ANASTACIO_CONSOLE=1`.
- Removidos `anastacio_player_log.py` e seu teste, que copiavam o log para o console.

## 2026-12-13 - Shape key com valor salvo e sem action

- Um objeto com shape key de valor salvo e sem action aparecia na forma Basis, porque só armaduras e objetos com action entram em `m_animatedlist`.
- `KX_GameObject::AddMeshUser` roda `Update()` uma vez em cada deformer novo com shape key (sem pai armadura): vale na carga da cena, no `addObject` e no `replaceMesh`.
- `criar_cena_shape_keys.py`: cubo `Fixo` (amarelo, key 0.5 sem action) e `veredito.fixo_altura_1_25`.
- Testado no Windows: carga da cena, `addObject` e `replaceMesh`, todos com altura 1.25. Não testados: pai armadura e key com driver.

## 2026-12-13 - Validação no Windows da branch de manutenção; correções de dois testes

- Build no Windows passou. `check_windows.py`: os seis passos passam (o `testes` falhava por CRLF).
- `anastacio_player_log.py`: converte CRLF em LF antes de escrever no console do editor.
- `criar_cena_shape_keys.py` media com `getVertex`, que lê a malha original e não a cópia do deformer (altura sempre 1.0). Agora mede pelos screenshots. CV5: key animado deforma e ação com valor constante mostra a altura certa. CV6: key sem driver confirmado; key com driver não testado.
- Cena de física, veículo e destruição: `veredito` todo `true`, atributos do clarão `ok`; o clarão foi visto pelo usuário (discreto).
- `libload_controle` termina no Windows com limite maior que os 300 frames do teste (127-243 em `--server`, 775 com janela).
- Export: `jogo_exportado` OK.

## 2026-12-13 - Export: remove a opção inerte "Overwrite 'lib' folder" (EXP-03)

- `game_engine_save_as_runtime.py`: a opção não fazia nada (`CopyPythonLibs` não era chamada). Removidos o botão e a função morta. `WriteRuntime` mantém o parâmetro `overwrite_lib`, sem efeito, para não quebrar chamadores posicionais (testes). Não há texto novo de interface; não testado no Windows.

## 2026-12-13 - Cena de teste de shape keys (CV5/CV6)

- Novo `tools/debug/cenas/criar_cena_shape_keys.py` e item no `docs/checklist-testes-windows.md`. No Linux headless a malha não é desenhada o bastante para ler a deformação (altura 1.0 sempre), então CV5 e CV6 seguem sem validação no runtime até rodar no Windows.

## 2026-12-13 — check_windows.py: passo do player pula fora do Windows

- O passo "player: saida no console do editor" só faz sentido no Windows (fora dele o player usa o stdout do editor e não há log para ler). No Linux ele dava FALHOU e o script saía com código 1; agora dá PULOU, a menos que se passe `--forcar`. Resto da bateria no build Linux novo: 5 passos PASSOU. `check_trabalho_repetido.py`: os mesmos 6 suspeitos já registrados.

## 2026-12-13 — Regressões e verificadores no build Linux novo (bf9529c)

- Build do artefato `linux-build-bin` do branch, rodado no Linux (Xvfb). Sem regressão encontrada.
- Cenas: `criar_cena_replica_heranca` e `criar_cena_matriz_imediata` com `passed=True`; `revisao_gameobject_python` em modo `verify` com todas as chaves `True`; casos de LibLoad, colisão e animação rodaram sem erro. As cenas `revisao_gameobject`, `revisao_kx_scene`, colisão e animação só gravam dados (sem veredito automático); os valores foram lidos à mão.
- `libload_controle` (carregamento assíncrono) não termina em 300 frames no Xvfb, igual no 0.7.3 antigo: limite do ambiente headless, não regressão. Conferir no Windows.
- `check_api_runtime.py`: 22 OK, nenhuma divergência. `check_ui_icons.py`: 0 usos inválidos. `check_traducoes_editor.py`: 0 textos sem tradução em pt_BR, es e ru_RU (os textos "em inglês" dos add-ons são identificadores).

## 2026-12-13 — Docs: EXP_PropValue e SCA_IActuator

- As páginas `EXP_PropValue` e `SCA_IActuator` já existiam, mas as classes não existem como tipo Python (a herança pula as duas). As páginas ficam, porque 30 outras as usam como base, e agora dizem isso e que `isinstance` não funciona com elas.

## 2026-12-13 — linux-build: artefato do build para testar a branch

Na execução manual (`workflow_dispatch`) o `linux-build.yml` agora empacota `build-linux-editor/bin` e o envia como artefato `linux-build-bin` (7 dias). O `linux-release.yml` não serve para testar a branch, porque faz checkout da tag da release. Push e pull request não geram o artefato.

## 2026-12-13 — Cena de teste de física, veículo e destruição

Novo gerador `tools/debug/cenas/criar_cena_fisica_destruicao.py`: chão, torre de caixas, bomba com pavio e um veículo nativo com 4 rodas (Empties filhos do chassi, `is_vehicle`). O script do jogo grava `result_fisica_destruicao.json` com um `veredito`. No runtime Linux 0.7.3 deu tudo `true` (veículo andou mais de 5 m, bomba explodiu e empurrou a torre, atributos de destruição leem e gravam) e `useLightFlash`, `flashStrength` e `flashDuration` deram `ausente`, como esperado antes do build novo. A suíte `criar_cena_revisao_fisica.py` também foi rodada no Linux e se comportou como projetado (corpo removido gera `ReferenceError`, a junta segura o corpo e sem ela ele cai). Armadilhas aprendidas: corpo rígido sem `use_collision_bounds` vira esfera de raio 1 (o chassi fica boiando e as rodas não tocam o chão), e a engine recusa roda com colisão.

## 2026-12-13 — KX_GameObject: atributos do clarão de explosão (C++ não compilado)

`useLightFlash`, `flashStrength` e `flashDuration` estavam na tabela `destruction_attributes` mas faltavam em `KX_GameObject::Attributes[]`, então não existiam em Python. Três linhas `EXP_PYATTRIBUTE_RW_DESTRUCTION` em `KX_GameObject_Python.cpp`, páginas e catálogo do autocompletar atualizados. Os nomes de erro de velocidade angular já tinham sido corrigidos antes (`f904c6a`). **Ainda não compilado**: precisa de build no Windows. Lote de C++ pendente de compilação: este item e o `primitive` do `KX_MeshBuilderSlot`; os testes estão em `docs/checklist-testes-windows.md`.

## 2026-12-13 — KX_MeshBuilderSlot.primitive devolve o número (C++ não compilado)

`KX_MeshBuilderSlot.primitive` usava `PyBool_FromLong`, então devolvia False para triângulos e True para pontos e linhas, em vez de 0, 1 ou 2. Trocado por `PyLong_FromLong` em `KX_MeshBuilder.cpp`. A página e o catálogo do autocompletar agora dizem inteiro. O comentário `\file` de `KX_PythonJoystick.h` passou a usar o nome atual. **Mudança de C++ de uma linha, ainda não compilada**: precisa de build no Windows e de um teste `slot.primitive` num slot de pontos.

## 2026-12-13 — KX_Speaker: atributos de reverb e filtro um por um

Os atributos `reverb_*` e `filter_gain*` estavam agrupados num só bloco `.. attribute::`. O gerador do catálogo do autocompletar só lê o primeiro nome do bloco, então 16 membros do `KX_Speaker` ficavam sem descrição. Cada um virou um bloco próprio, `GetActiveEffect` e `GetActiveEffectFilter` ganharam descrição, e o catálogo foi regenerado (só `KX_Speaker` mudou). Conferido contra o runtime Linux: toda a documentação das 17 páginas novas bate com os membros reais.

## 2026-12-13 — Referência Python: páginas das 17 classes que faltavam

- Novas páginas em `source/doc/python_api/rst/bge_types/`, escritas a partir do C++: `KX_Speaker`, `KX_ParticleSystem`, `KX_MeshBuilder`, `KX_MeshBuilderSlot`, `KX_InputSystem`, `KX_InputTable`, `KX_AnimationEvent`, `KX_AnimationEventManager`, `EXP_ListWrapper`, `KX_ChangeColorActuator`, `KX_LightningActuator`, `KX_VoiceActuator`, `KX_VideoActuator`, `SCA_WaitActuator`, `KX_MicrophoneSensor`, `KX_MovementSensor` e `KX_VRHeadSensor`. O link de `bge.logic.inputSystem` para `KX_InputSystem` passa a apontar para uma página que existe.
- `tools/check_api_docs.py`: reconhece `EXP_BaseListValue`/`EXP_BaseListWrapper` como `EXP_ListValue`/`EXP_ListWrapper`, lê a classe `Texture` de `bge.texture.rst` e aceita vários nomes sob o mesmo `.. attribute::`. Resultado: nenhuma classe com tabela C++ sem página.
- Sphinx rodado numa cópia da pasta `rst`: as páginas de `bge.types` geram HTML sem avisos novos (restam 6 avisos antigos de `KX_ObjectActuator`, por nomes `min`/`max` repetidos).
- `text_autocomplete_api.json` regenerado de novo (as 17 classes ganharam tipos e descrições).
- `KX_MeshBuilderSlot.primitive` devolve um booleano em vez do número do tipo (achado no C++, não corrigido; a página descreve o comportamento atual).

## 2026-12-13 — Catálogo do autocompletar regenerado

- `text_autocomplete_api.json` regenerado com `tools/autocomplete/gerar_api_autocomplete.py` (runtime Linux 0.7.3 + `.rst`): os membros de várias classes (`KX_GameObject`, `KX_Camera`, `KX_PythonMouse` etc.) ganharam tipo e descrição, e entraram `getDrawCalls`, `setDrawDebugger`, `transitionScene` e `setDepthPrepass`.
- `ImageFFmpeg` e `VideoFFmpeg` foram mantidos do JSON anterior, porque o runtime Linux não os expõe. Ao regenerar no Windows, o gerador os inclui sozinho.

## 2026-12-13 - Referência Python: nomes de classe atuais e `obj.net`

- Sete páginas `.rst` renomeadas para os nomes que o runtime usa: `KX_AddObjectActuator`, `KX_DynamicActuator`,
  `KX_EndObjectActuator`, `KX_ReplaceMeshActuator`, `KX_PythonKeyboard`, `KX_PythonMouse` e `KX_PythonJoystick`
  (os links em `bge.logic.rst` foram atualizados).
- Com o nome certo o `check_api_docs.py` passou a ver o que faltava: `KX_PythonMouse.deltaPosition` e `reCenter`,
  `KX_PythonJoystick.inputs`. Documentados. Na página do joystick, as entradas de vibração estavam fora da classe (recuo errado).
- Sobras do nome antigo trocadas também no catálogo do autocompletar (`text_autocomplete_api.json`) e em `stubs/bge/logic.pyi`;
  eram só textos de descrição de `logic.joysticks`, `logic.keyboard` e `logic.mouse`. O comentário `\file` de `KX_PythonJoystick.h` ainda cita o nome antigo (C++ não tocado).
- `KX_GameObject.net` documentado (`id`, `replicated`, `owner`, `isOwner`, `call`, `predict`).

## 2026-12-13 - Checklist de testes para o Windows

- `tools/check_windows.py` roda os testes automáticos em sequência (leitor de log, docs × API, cascata, traduções no editor,
  API no runtime e, só no Windows, o Standalone real com o leitor de log). Os passos sem Windows passam no Linux 0.7.3.
- `docs/checklist-testes-windows.md` traz o comando, a parte manual do Standalone e o teste do C++ ainda não compilado.

## 2026-12-13 - Standalone Player: saída no console do editor (Windows)

- Causa: no Windows o player manda `stdout`/`stderr` para `range_runtime.log.txt` (pasta temporária) e esconde o console
  (`GPG_Ghost.cpp`). `print()` e as mensagens do motor não chegavam a console nenhum; o Embedded Player imprime no console do editor.
- `wm.blenderplayer_start` passou a usar `bl_operators/anastacio_player_log.py`: enquanto o player roda, as linhas novas
  do log são copiadas para o console do sistema do editor (Window > Toggle System Console), com cabeçalho e rodapé. Só no
  Windows; em Linux e macOS o player já divide o stdout do editor. O log em arquivo continua existindo.
- Testes: `tools/tests/test_player_log.py` (player falso, Linux) e o operador real no editor Linux com o ramo do Windows forçado.
  **Não testado no Windows com o player de verdade.** Não mexe em C++.

## 2026-12-13 - Referência Python testada no runtime Linux

- Novo `tools/check_api_runtime.py`: 22 de 22 limites de `KX_Camera` batem; corrigidos na doc `focusManualDistance`, `trackScreenOffset`
  e os erros de velocidade e `strikeLightning`.
- C++: a mensagem de erro de `angularVelocity` citava a velocidade linear; trocadas duas strings em `KX_GameObject_Python.cpp`.
  Não compilado.

## 2026-12-13 - Traduções testadas no editor Linux

- Novo `tools/check_traducoes_editor.py`. No editor Linux 0.7.3 com os módulos da branch: 0 textos sem tradução nas
  tabelas novas (782 pt_BR, 823 es, 913 ru); 20, 16 e 10 estão sombreados por um catálogo anterior.
- Nos addons ativados, 224 de 273 textos saem traduzidos em pt_BR; os outros são identificadores internos, mais `Macros` e `Node Wrangler`.
- Sem janela: não foi conferido o aspecto dos painéis, só o texto que o editor devolve.

## 2026-12-13 - Referência Python conferida no runtime Linux

- Runtime Linux 0.7.3 rodado no ambiente de nuvem; nomes reais comparados com os `.rst`: tudo que está documentado existe.
- Confirmado no binário que `useLightFlash`, `flashStrength` e `flashDuration` não são acessíveis; `KX_GameObject.net` falta na doc.
- Sete páginas `.rst` usam nomes antigos de classe. Ver [auditoria-api-docs.md](auditoria-api-docs.md).

## 2026-12-13 - Referência Python: classes menores

- Documentadas as demais classes com `.rst` (`KX_WorldInfo`, `KX_2DFilter`, `KX_2DFilterManager`, `KX_FontObject`,
  `KX_VehicleWrapper`, `BL_ArmatureObject`, atuadores, sensores e outras).
- `tools/check_api_docs.py` passou a ignorar itens comentados no C++. Restam as 25 classes sem `.rst`.

## 2026-12-13 - Referência Python: KX_GameObject

- `bge.types.KX_GameObject.rst`: 78 itens (destruição/deformação, soft body, veículo, takes, animações).
- Achado: `useLightFlash`, `flashStrength` e `flashDuration` estão na tabela de destruição mas não em `Attributes[]`
  (inacessíveis em Python); não corrigido, precisa de build. Ver [auditoria-api-docs.md](auditoria-api-docs.md).

## 2026-12-13 - Referência Python: KX_Camera e KX_Scene

- `bge.types.KX_Camera.rst`: 48 itens (foco, rastreio, Camera FX, tremor), com limites e padrões lidos do C++.
- `bge.types.KX_Scene.rst`: 16 itens (cutscene, qualidade, takes, `worldSun`, `visible`, `convertObject`).
- `tools/check_api_docs.py` não aponta mais nada nas duas classes. Falta revisar `visible` e `thread_logic_1` no motor.

## 2026-12-13 - Manutenção: referência Python × C++

- Novo `tools/check_api_docs.py` e relatório [auditoria-api-docs.md](auditoria-api-docs.md).
- Nenhum nome documentado falta no C++. Faltam na referência 242 itens que existem no C++ (25 classes).
- Só relatório e script; nenhuma descrição foi escrita sem conferir o código.

## 2026-12-13 - Manutenção: varredura de erros Python

- pyflakes nos módulos `range_web`, addons Range/Anastacio e `startup/` (214 arquivos): um bug real, `setting.type` no
  lugar de `settings.type` em `properties_grease_pencil_common.py` (NameError no painel de pincel com easing diferente
  de LINEAR e BACK). Corrigido. O resto é ruído de anotações estilo 2.8 e variáveis locais sem uso.

## 2026-12-13 - Traduções: MeasureIt, Node Wrangler e importadores/exportadores

- `range_web/translations_addons.py`: 413 textos em pt_BR, es e ru (MeasureIt, Node Wrangler, FBX, OBJ, X3D, SVG,
  Images as Planes, After Effects, Nuke .chan, EDL). No FBX e no OBJ só faltava russo.
- Ficam de fora nomes internos de propriedade (`glface`, `ox`...), propriedades internas do Lazy Connect e códigos
  (PNG, XYZ, OpenGL). Nó de frame = moldura/marco/рамка.
- `i18n_scan_static.py` aceita nomes de addons depois do JSON para varrer só esses addons.

## 2026-12-13 - Manutenção: ícones, trabalho repetido e índices de código

- `check_ui_icons.py`: 0 ícones inválidos.
- `check_trabalho_repetido.py`: 6 suspeitos, todos esperados (ver `docs/auditoria-trabalho-repetido.md`).
- `docs/local-knowledge/index-*.md` regenerados com `build_code_index.py`.

## 2026-12-13 - Traduções: lacunas da UI própria da engine

- Scan estático novo (`tools/tests/web_profile/i18n_scan_static.py`, roda sem o editor) sobre `startup/` e os addons
  Range/Anastacio, conferindo `translations.py` e os `.po`. Achou ~510 textos sem pt_BR, ~530 sem es e ~570 sem ru.
- Catálogo novo `translations_gaps.py` (registrado em `translations.py`): EasyEmit (Range Particle Emitter), Object
  Pencil, processadores de input, Game Library, componentes, microfone/afinador, export (ícone, versão, nome),
  impostor, grama, ragdoll, tutoriais, controle por IA (es/ru dos textos escritos em português) e ~45 entradas do
  catálogo do Blender que faltavam em russo.
- Depois: restam 76–100 por idioma, só nomes, códigos e identificadores (`PNG`, `GitHub`, `drawClonesOptimize`).
  Addons de terceiros (~3 600 textos) ficaram fora. es/ru pedem revisão nativa; não conferido no editor.

## 2026-12-12: partículas GPU voltam a obedecer `particles.enabled`

`KX_GameObject::UpdateParticles` aplicava a propriedade `GPU_Particles_Enabled` (criada pelo editor, ligada por padrão) a cada quadro. Isso desfazia `particles.enabled = False` dos scripts e a opção "Enabled" desmarcada do emissor. Agora a propriedade só age quando o valor dela muda.

Efeito em jogos existentes: emissor com "Enabled" desmarcado passa a começar desligado; o script precisa ligá-lo.

## 2026-12-12: fonte TTF/OTF nos nós Label e Button da UI Tree

- Campo **Font** nos dois nós (vazio = fonte da engine), na prévia do editor e no jogo. O jogo lê o arquivo do disco:
  usar caminho relativo (`//`) e levar o TTF junto. O coletor Web inclui essas fontes no pacote.
- Arquivo ausente ou inválido cai na fonte da engine. O BLF aceita no máximo 16 fontes carregadas.
- Testado no runtime (Windows). Falta avaliar a prévia no editor e o export Web/Android.

## 2026-12-11 - Scene Doctor: aviso ao abrir arquivo antigo (todos os elementos)

- Ao abrir um arquivo anterior à versão atual (UPBGE, Blender Game ou Range original), a engine mostra um diálogo
  centralizado, com ícones, listando valores antigos. **OK** aplica as trocas; **Esc** mantém o arquivo; cada
  troca pode ser revertida no Scene Doctor. Arquivo atual não é incomodado.
- Regras com troca automática: bias de sombra da luz Sun (1.0 → 0.1) e Auto Static Batch desligado com 2 ou mais
  objetos estáticos sem lógica. Só informam (não mudam): cápsula com altura legada e Fixed Timestep desligado.
  World e materiais ficam de fora (escolhas visuais, não dados antigos).
- `bpy.data.range_version` e `bpy.data.upbge_version` (`rna_main.c`); `dialog_centered` em `wm_operators.c`.
  `CURRENT_RANGE_VERSION` no script deve acompanhar `BKE_blender_version.h`.
- Conferido no editor invisível com `arquivo_upbge.blend` e `bsdf_sun.range`. Não exercitado: regra da cápsula e
  diálogo em janela visível com mouse.

## 2026-12-11 - Scene Doctor: arquivo antigo, extras

- Aviso de arquivo **mais novo** que o motor (ou da Range original): o diálogo avisa que salvar pode perder campos.
- **Revert All** no painel Applied fixes do Scene Doctor.
- Notas novas, só informativas e só em arquivo antigo: World com céu procedural antigo e 3 ou mais materiais com
  rugosidade e metálico BSDF em 0.
- Textos traduzidos (PT, ES, RU) em `translations_recent.py`.
- `tools/testes_engine/teste_scene_doctor_legado.py`: confere `CURRENT_RANGE_VERSION` com `BKE_blender_version.h` e
  roda as regras em background nos arquivos de `artifacts/testes/legado/` (10 de 10). O aviso de arquivo mais novo
  não foi exercitado (não há arquivo de teste).

## 2026-12-11 - Névoa simples: cor ao vivo e Auto Color

- A cor da névoa era gravada como constante no shader dos materiais com `MA_CONSTANT_MIST` (padrão), e mudá-la
  durante o jogo não tinha efeito. Agora é sempre um uniform dinâmico (`gpu_material.c`).
- **World > Mist > Auto Color** (ligado por padrão, bit `WO_MIST_FIXED_COLOR` desligado): no jogo a névoa segue a
  cor do horizonte. Definir `world.mistColor` por script desliga; Python: `world.mistColorAuto`.

## 2026-12-11 - Outliner: linha fechada agrupa os ícones por tipo

Linhas fechadas (coleções) desenhavam um ícone por filho e passavam por cima das colunas de restrição. Agora há um ícone por tipo, com contagem, e nada é desenhado sobre as colunas. Clicar no ícone ativa o objeto ativo do grupo ou, se não houver, o primeiro (`outliner_draw.c`, `outliner_select.c`).

## 2026-12-10 - Driver Scripted em shape key de malha com armature travava o jogo

- A deformação das malhas roda em threads do pool de animação; o driver Python do shape key pede o GIL numa delas,
  enquanto a thread principal o segurava em `BLI_task_pool_work_and_wait` (impasse, dependente do agendamento).
  `anim_run_in_chunks` (`KX_Scene.cpp`) solta o GIL durante a espera.
- Conferido no player (CV6, driver ligado a um osso): antes parava em 3 de 3 execuções no desktop invisível, depois
  completa em 3 de 3; CV5, CV3/CV4, KX6 e KX7 passam. `jogo_animacao` falha com e sem a
  correção (no desktop invisível a action termina antes da checagem de meio de curso).

## 2026-12-10 - Retroreflection: largura própria, mudança em jogo e correção no Classic

- **Corrigido:** no Classic, material constante com Specular Intensity 0 e Metallic 0 perdia o efeito no jogo.
- **Corrigido:** no Classic, a conservação de energia (`MA_ENERGY_CONSERV`) trocava a cor difusa pelo brilho em vez
  de somar. Materiais retrorrefletivos não passam por ela.
- **Retroreflection Width** (`retroreflection_angle`, graus; padrão 25): ângulo entre lâmpada e olho em que o brilho
  cai à metade. O retorno agora é um lóbulo próprio: o pico é igual à força em qualquer largura e não depende da
  roughness (a força muda de escala em relação à versão anterior).
- Até força 1 o retorno vai tomando o lugar do especular normal (sem salto ao sair do 0); a conservação de
  energia some junto.
- Principled: entrada **Retroreflection Mask** (0 a 1) no nó, para uma textura dizer onde reflete.
- Força e largura são uniforms vivos; no jogo, `KX_BlenderMaterial.retroreflection` e `.retroreflectionAngle`. No
  Classic o material precisa começar acima de zero para poder mudar no jogo.
- Retifica a entrada abaixo: no Principled a lâmpada Area também retrorreflete (como pontual).
- Limite: no Classic, um material retrorrefletivo iluminado por lâmpada Area perde a conservação de energia também
  nela, embora ela não retrorreflita.
- Exemplos: `tools/debug/cenas/criar_cena_colete.py` (colete de dia e à noite, texturas em PNG) e
  `criar_cena_retrorreflexao.py`, agora com Metallic 0: material novo nasce 0,5, e o retorno toma o lugar desse
  reflexo. Para a faixa estourar em branco o colete usa força 18.
- `criar_cena_colete_nos.py`: o mesmo colete com um material Principled só, cor e Retroreflection Mask por textura
  (força 7; com 18 o grão da faixa some no branco).

## 2026-12-10 - Material: Retroreflection (placas, adesivos, tecido refletivo)

- `Material.retroreflection` (0 = desligado, > 0 = força), no painel Specular e, em material por nós, em Game
  Settings. Modelo MRM (Portsmouth et al. 2026): o especular usa a visão refletida na normal, então o pico fica
  quando a luz está junto da câmera; sai na cor do material. Sem segunda avaliação do especular.
- Vale no Classic e no Principled, só para luz direta (ambiente e lâmpada Area ficam como antes). O valor entra no
  shader na compilação: mudar durante o jogo não atualiza.
- Exemplo: `tools/debug/cenas/criar_cena_retrorreflexao.py`. Testado no Windows; falta Web/Android.

## 2026-12-10 - Céu atmosférico mais barato: foto do céu e desenho depois dos objetos

- **Cached Light não era criado** com Environment Lighting desligado no World, embora os materiais por nós usem a
  luz do céu assim mesmo (`env_sky_atmospheric` por pixel). `KX_WorldInfo::UpdateSkyCube` não exige mais a opção.
  Com a foto, os lados sombreados da grama ficam um pouco mais escuros que no cálculo por pixel.
- **Fundo desenhado depois dos opacos** (`KX_RenderPipeline`, antes dos transparentes e das nuvens): o shader do céu
  roda só onde sobrou profundidade 1.0. Continua antes dos objetos em wireframe, com cor sólida e quando a cena tem
  callback `pre_draw`.
- Medido no player (`demos/grama_trilha.range`, 2560×1415, Vsync off, Depth Pre-Pass): foto do céu ~138 → ~167 FPS;
  céu depois dos objetos ~170 → ~210 FPS, `render.sky` 1,55 → 0,07 ms. Com o tempo parado, as duas ordens dão imagens
  idênticas.

## 2026-12-10 - Câmera em estéreo: rastreio e tremor voltam a funcionar

- Em estéreo o jogo desenha com uma câmera temporária por olho (`KX_RenderPipeline::GetCameraRenderData`) que só
  copiava a transformação do objeto e o head tracking: **Tracking** (Look At/Drone) e **Camera Shake** (incluindo o
  terremoto do World) não apareciam. `KX_Camera::CopyRenderState` copia também o rastreio e o tremor.
- Conferido no player: movimento e lente com Anaglyph, Side-by-Side e Above-Below dão a mesma imagem de uma cena
  criada no destino (KX9); rastreio e tremor passam a atuar em Side-by-Side.

## 2026-12-10 — `Range.render.setDepthPrepass()` passa a ter efeito

- **Causa**: `KX_Scene::RenderBuckets` reescrevia o valor da opção da cena a cada desenho, apagando o que o Python pedia.
- **Correção**: a chamada guarda uma escolha por cena em execução (`SetDepthPrepassOverride`), que vale sobre a opção
  `use_depth_prepass` e sobre o ligamento automático. Cenas adicionadas depois seguem a própria opção.
- **Verificado** no player (`grama_trilha.range`, 2560×1440): alternando a chamada na mesma execução, o FPS sobe ao ligar e
  desce ao desligar.

## 2026-12-10 — Auditoria: conferências em cena controlada

- RA3: transparentes com sombra e no Planar Reflection dão a mesma imagem com e sem Auto Static Batch e a de uma
  cena criada no destino. CV3, CV4 e KX8 (Static Shadow, hora do dia, sol com pai rotacionado) passam por imagem.
- Custo medido da exclusão de transparentes do lote: 300 objetos 0,8 → 1,4 ms; 1500 objetos 1,7 → 4,1 ms.
- Sem mudança na engine.

## 2026-12-10 — Auto Shadow Update: sombra de Spot com ângulo antigo

- Mudar `spotsize` no jogo deixava a luz com Auto Shadow Update com a sombra do ângulo anterior:
  `RAS_OpenGLLight::Update` montava a projeção da sombra antes de aplicar o novo ângulo.
- Conferido no player (Spot e Point): imagem igual à da sombra refeita todo quadro ao girar, escalar, mover,
  esconder, remover e adicionar objetos, mover/apagar a luz e mudar cone e distância.

## 2026-12-10 — Unlimited Frame Rate (desenho sem o limite do FPS da lógica)

- Nova opção da cena em **Steps & Timing**: **Unlimited Frame Rate** (`use_unlimited_frame_rate`, `lodflag`
  `SCE_UNLIMITED_FPS`; `-g unlimited_fps = 1` no player). Lógica e física ficam em passos fixos no **Logic FPS**
  e os quadros intermediários são interpolados. O Vsync continua limitando.
- **Use Frame Rate** passou a se chamar **Fixed Physics Steps** (só muda a física) e foi para o mesmo painel;
  **FPS** virou **Logic FPS**. Identificadores Python mantidos.
- Quadros entre passos repetem o último ImGui e as linhas de debug; teclas do motor (F9, debug) esperam o passo.
- `grama_trilha.range`, 1280×720, Vsync Off, player invisível: 60 FPS sem a opção, 371 FPS com ela; 60 passos/s
  e tempo de jogo/real 1,000.
- Limites: ossos e shape keys animam no Logic FPS (a interpolação cobre posição, rotação e escala dos objetos);
  o cursor personalizado também; `pre_draw` roda por quadro desenhado. Web não testada.

## 2026-12-10 — Video Player: Fade In e Fade Out separados

- A cutscene tem **Fade In** e **Fade Out** (segundos; 0 desliga cada um). A propriedade salva `Fade` passou a ser
  o Fade In; `Fade Out` negativo ou ausente repete o In. Em componente antigo, **Split Fade In/Out** cria o campo
  novo preservando o valor.

## 2026-12-10 — Driver de expressão em shape key derrubava o player

- Shape key com driver **Scripted Expression** fechava o jogo (access violation), inclusive exportado: o player
  não roda `BPY_python_start()`, que cria os textos internos usados por `BPY_driver_exec`. Também ficava um erro
  de `import bpy` pendente, que anulava a expressão. Corrigido em `bpy_driver.c`.
- Conferido no player: CV5 (shape key constante), CV6 (driver Average e Scripted, com `math`), KX6 (filho preso a
  osso) e KX7 (Slow Parent com rotação e escala).
- Limitação mantida: driver de shape key só é avaliado quando a malha tem armature.
- Testes: `editor_abrir_ctrl_sem_historico` ajusta os cliques pela escala da tela;
  `jogo_interior_assar` deixou de exigir `use_shading_nodes`.

## 2026-12-10 — Colisão em cápsula do tamanho da malha

- Cápsula centrada colidia um raio mais curta em cada ponta: o `btCapsuleShape` do repositório recebe a altura
  total, e o conversor passava a distância entre os centros (desde 6a46711eb).
- Character com **Legacy Capsule Height** (ligada nos arquivos antigos) ficava um raio acima do chão. O Range 1.8
  original colide na malha; a flag deixou de alterar a altura.
- Conferido no player: dez formas (escala, origem nos pés, dinâmica, mais baixa que o diâmetro), Character com e
  sem a flag em três raios (iguais ao Range 1.8) e postura CRAWL.
- A caixa saiu do painel de física; a propriedade continua na API Python.

## 2026-12-10 — Logic Bricks: um estilo só, com opções no menu View

Os botões Modern/Classic saíram: os bricks são sempre os cartões do Modern, com o aviso de propriedade e o
botão Create. No menu **View**, **Brick Menu** (menu ≡ ou os botões antigos do cabeçalho) e **Round Ports and
Colored Wires** (portas redondas e fios coloridos ou os ícones de elo antigos), ligadas por padrão
(`SpaceLogic.use_brick_menu`, `use_colored_links`). Ficou um botão de cor de fundo (`logic_body`);
`brick_style` e `logic_body_classic` foram removidos. Arquivo salvo em Classic abre no padrão novo.

## 2026-12-10 — Logic Bricks Classic: grupo Dynamics recolhível

O Motion (Simple Motion, objeto dinâmico) no Classic passou a ter o mesmo grupo recolhível **Dynamics** do
Modern, no lugar do rótulo "Dynamic Object Settings:".

## 2026-12-10 — Logic Bricks: cor de dentro dos bricks e busca no painel lateral

Duas cores de tema novas, `logic_body` (Modern) e `logic_body_classic` (Classic), com um botão para cada no
cabeçalho do Logic Editor; ficam salvas nas preferências do usuário. Preferências antigas recebem o tom que o
tema já desenhava. A busca de bricks saiu do cabeçalho e passou para o topo do painel lateral (tecla N).

## 2026-12-10 — Logic Bricks Classic: bricks sem cor salva nascem coloridos

No Classic, o brick sem cor própria (cinza 43 padrão) era desenhado quase preto. Agora usa a cor de tema do
tipo (sensor, controller, actuator) em tom suave; a cor escolhida pelo usuário continua valendo e
nada é gravado no arquivo (`logic_classic_box`).

## 2026-12-10 — Logic Bricks Modern: traduções

- Textos novos do estilo Modern, da busca e do grupo Dynamics em pt_BR, es e ru (`translations_recent.py`); es/ru pedem revisão de falante nativo.

## 2026-12-10 — Logic Bricks Modern: campos agrupados

- Sensores: a linha comum (pulsos e Skip, Level/Tap, Dt/Invert) segue a mesma ordem do Classic.
- Motion (Simple Motion, objeto dinâmico): Force, Torque, velocidades e Damping ficam no grupo recolhível **Dynamics**, fechado por padrão; fechado com algum valor, mostra "Dynamics (in use)". Em objeto linkado fica sempre aberto.
- O estado fica no atuador (`show_dynamics`, bit 4096 de `bObjectActuator.flag`); o Classic não muda.

## 2026-12-10: mais 13 tópicos na aba Ajuda e botão "Saber mais" nos "i"

- Tópicos novos em PT/EN/ES (`scripts/ajuda/topicos.json`): Load Mode e Cook, componentes, Logic Bricks, destruição, navmesh, multiplayer, idiomas, Rec Play, céu e clima, luz e sombras, câmera, desempenho e exportação.
- A janelinha do "i" de 35 painéis ganhou **Saber mais** (campo `topico` em `paineis.json`), que abre o tópico. O texto curto continua nela.
- Testado no editor (`controle.py`): tópicos desenhados e clique no botão.
- Prints dos painéis do próprio editor nos tópicos (`scripts/ajuda/img/painel_*.png`).
- Outliner: os botões de RAM/X das linhas de cena e de arquivo externo (Game Library) ficam na borda direita, na coluna do "+".
- Os tópicos da Ajuda ganharam botões **Fazer o tutorial** (bloco `{"tutorial": "pasta"}` em `topicos.json`) para os assuntos que têm tutorial; clicar começa o tutorial.

## 2026-12-10: aba Ajuda na janela de Tutoriais e "i" no Outliner

- A janela de Tutoriais ganhou as abas **Tutoriais** e **Ajuda** (índice à esquerda, textos PT/EN/ES em `scripts/ajuda/topicos.json`; desenho em `range_help_pagina.py`).
- Com o Help ligado, as linhas **External Files** e **Game Library** do Outliner mostram um "i" que abre o tópico.
- Testado no editor (`controle.py`): os dois "i", as abas e o idioma.

## 2026-12-10: busca de bricks no Logic Editor (branch ui/logic-bricks-moderno)

- Campo de busca no header (`SpaceLogic.brick_search`): desenha só os bricks cujo nome, tipo (traduzido ou em inglês), grupo ou campo principal contém o texto; filtra enquanto se digita e vale no Modern e no Classic. O filtro State continua valendo e a ordem de execução não muda. Fios para um brick filtrado deixam de ser desenhados.
- Grupos recolhidos abrem durante a busca (a seta do grupo fica desativada) e voltam recolhidos ao limpar.
- Mudou DNA (`SpaceLogic`): recompilar o núcleo wasm do editor web.
- Testado no editor (`controle.py`): nome, tipo, grupo, campo principal, sem resultado, grupo recolhido, estado oculto, digitação e botão X.

## 2026-12-09: LibLoad sem prefetch de shader que não será usado

- No LibLoad, o prefetch (`GPU_material_prefetch`, que gera o GLSL e manda o programa ao driver para compilar em paralelo) rodava em todo material, até nos que `ReloadMaterial` depois reaproveitava prontos para a cena (`GPU_material_from_blender` acha o GPUMaterial na lista). No RolimaRacer, cada veículo tinha um material assim: ~6 ms de prefetch, 0 ms de construção.
- `GPU_material_is_built` usa a mesma busca de `GPU_material_from_blender` (cena, opensubdiv, values_live). `BL_BlenderShader::Prefetch` pula o material já construído, exceto quando o `ReloadMaterial` vai liberar e construir de novo (o shader já tem `m_gpuMat`, como no recompile por luzes novas).
- RolimaRacer: shaders por veículo 10,5 → 4,6 ms, LibLoad por veículo 21,7 → 15 ms, tela de carga ~5,07 → ~4,78 s. Revisão do Codex sem bugs; no merge async, se algo liberar o material entre o envio e a construção, só se perde a compilação em paralelo.

## 2026-12-09: LibLoad sem decodificar de novo os mesmos sons

- Speakers com "Cache" decodificavam o som inteiro para a RAM a cada conversão (~5 ms por som). Cada veículo do RolimaRacer traz 4 Speakers com os mesmos sons empacotados, e 20 dos 24 ms da conversão de um veículo iam nisso.
- `KX_Speaker::SharedCachedSound` guarda o som decodificado por chave: conteúdo empacotado (tamanho e hash de 64 bits), 3D do Speaker e Mono do som. Speakers com o mesmo som dividem o buffer (cada reprodução tem o próprio leitor). Sons em arquivo no disco seguem o caminho antigo, porque o arquivo pode mudar durante o jogo. A tabela tem trava (a conversão async roda em outra thread) e é esvaziada em `~BL_Converter`.
- RolimaRacer: conversão por veículo 24 → 4,5 ms, LibLoad por veículo 40 → 20 ms, tela de carga 5,4 → 4,9 s. Os 80 Speakers da corrida conferidos com amostras e duração certas.
- Revisão do Codex: 2 pontos aceitos (a chave ignorava a opção Mono do som; hash de 32 bits podia colidir).

## 2026-12-09: Game Library (moldes carregados uma vez e usados em qualquer cena)

- Load Mode novo **Game Library** (`OB_TASK_LIBRARY`, `game_load_mode = 'LIBRARY'`): na abertura do jogo, `BL_Converter::ConvertGameLibrary` converte esses objetos (com filhos, de qualquer cena) numa cena oculta e persistente (`..GameLibrary..`, fora de `CurrentScenes`, sem shaders). Ela vive até o fim do jogo (`FreeGameLibrary` depois de `StopEngine`). A cena de origem não converte o objeto de novo (`BL_InGameLibrary` em `BL_ObjectConverted`).
- `addObject`, o atuador Add Object (inclusive o modo por nome) e as instâncias de grupo (`DupliGroupRecurse`) procuram o molde na cena atual, depois na biblioteca, depois nas outras cenas rodando. Funciona depois de `scene.replace`. `convertObject`/`setObjectConvert` recusam objetos da biblioteca; `freeUnconvertedData` não libera a malha deles.
- Arquivo externo inteiro: `Library.use_game_library` (bit `LIB_GAME_LIBRARY` em `id.flag`) e `wm.link_to_libload(game_library=True)`. Cena inteira: `Scene.use_game_library` (mesmo bit); câmeras ficam fora, e objeto também ligado a cena normal fica com ela (`BL_GatherSceneLibraryObjects`).
- UI: Ctrl+L › Objects to Game Library (`object.game_library_link`); quarto botão no painel Load Object with Scene; seção **Game Library** no Outliner (All Scenes, `TSE_ID_BASE` nr 5) com "+", X e botão RAM em External Files e em Scenes (`scene.game_library_toggle`); a coluna do fantasma mostra RAM (sem clique) para objetos da biblioteca. Ícone novo `MEMORY` (pente de RAM) na vaga `BLANK(57)`, nos `.dat` e nos atlas Blender 5/UPBGE.
- Avisos: lâmpada na biblioteca (nova lâmpada recompila os shaders da cena) e cena inicial marcada (começa vazia).
- Testado no runtime (Fase1 → Fase2 com moldes interno, externo, filho e grupo) e no Play do editor (1 partida; a 2ª partida seguida pela ferramenta de teste derruba o editor também sem Game Library, não investigado). Revisão do Codex em duas rodadas (7 problemas corrigidos); a parte da cena inteira ficou sem Codex (limite de chamadas). v1 não descarrega nada.

## 2026-12-09: Logic Bricks Modern avisa propriedade que não existe (branch ui/logic-bricks-moderno)

- No Modern, quando um campo de propriedade aponta para um nome que o objeto não tem, aparece uma linha de aviso com o botão **Create**, que cria a propriedade no objeto dono do brick (Float; texto no Target e booleano no Log Toggle do Keyboard). Não vale para propriedades do World. `logic_missing_property` em `logic_window.c`.

## 2026-12-09: Logic Bricks Modern com menu "⋯" e resumo no modo recolhido (branch ui/logic-bricks-moderno)

- No Modern, o cabeçalho de cada brick fica com tipo, nome, Active e um botão de menu: Move Up/Down, Pinned (sensor e atuador), Priority (controlador), cor (sensor) e Remove. O Classic não mudou. "Then" continua no cabeçalho do atuador.
- Brick recolhido mostra o campo principal ao lado do nome: tecla (Keyboard), propriedade ou assunto (Property, Message), expressão ou script (Expression, Python), som (Sound). Os demais tipos ficam só com tipo e nome.

## 2026-12-09: Logic Bricks no estilo Modern (branch ui/logic-bricks-moderno)

- Chave **Modern / Classic** no header do Logic Editor (`SpaceLogic.brick_style`, bit `SLOGIC_STYLE_CLASSIC`; Modern é o padrão).
- Modern: cada brick vira um cartão arredondado com sombra suave; o cabeçalho é tingido pela cor do tipo (ou pela cor que o usuário deu ao brick); portas de ligação redondas no lugar dos ícones de corrente; fios com gradiente entre as cores das pontas; campo com problema usa a cor Warning. Desenho em `widget_logic_card`, `widget_link` e `ui_draw_link_bezier_gradient` (`interface_widgets.c`), ligado por `UI_BLOCK_LOGIC_MODERN` e `uiBut.logic_role`.
- Tema: 6 cores novas em Themes › Logic Editor (Sensor, Controller, Actuator, Wire, Wire Active, Warning), campos novos no fim de `ThemeSpace`; prefs antigas recebem o padrão por cor (alpha 0) em `versioning_userdef.c`. O cartão deriva do fundo do tema, então temas claros e escuros funcionam. Highlight Active passa a usar Wire Active. Fundo padrão de temas novos: `#2e323b`.
- Classic conferido pixel a pixel igual ao anterior. Revisão do Codex: 2 pontos aceitos (versioning por cor; não trocar o fundo de prefs existentes).
- Mudou DNA (`ThemeSpace`, `SpaceLogic` flag): recompilar o núcleo wasm do editor web.

## 2026-12-09: cena nova herda o motor da cena ativa

- `Add Scene > New` (`scene_new_exec` em `screen_ops.c`) criava toda cena com Blender Render, e quem trabalha no jogo tinha de trocar para a engine em cada cena nova. Agora a cena nova copia `r.engine` da cena ativa. As configurações de jogo (`gm`) continuam com os valores padrão. `bpy.data.scenes.new`, as cópias de cena e os arquivos carregados não mudam. Testado no editor: cena de jogo → nova de jogo; Blender Render → nova Blender Render. Relato do Discord.

## 2026-12-09: addObject em massa sem custo crescente com física

- A cópia criava os controladores gráfico e de física antes de receber a posição final: o corpo Bullet lia o nó ainda na origem, e todas as cópias entravam no broadphase (`btDbvt`) no mesmo ponto, testadas contra todas as anteriores (O(n) por cópia). Agora `AddReplicaObject` e `DupliGroupRecurse` passam a posição/orientação final ao nó raiz antes dos controladores (`KX_ReplicaRootPlacement`). Filhos, escala e o resto da sequência não mudam.
- Cena controlada, 1000 cópias espalhadas num quadro: corpo rígido 224 → 17 ms, estático 48 → 18 ms, sem física igual (~11 ms); custo por lote de 200 agora constante. Posição, rotação e queda iguais à versão anterior; cópia com escala 2 e filho compound conferida.
- `NewRemoveObject` percorria todos os objetos da cena a cada remoção procurando emissores de partículas que usassem o objeto como chão; agora só quando ele é um chão (`KX_GameObject::IsCollisionGround`, marcado em `SetCollisionGroundObject`). Remover 1000 cópias numa cena de 6000 objetos: quadro 54 → 38 ms. Ainda sobram as remoções lineares das listas da cena (objetos, render, pais), que pediriam remoção em lote.
- RolimaRacer: largada com 20 carros, corrida pelo menu e grid iguais.

## 2026-12-09: cópia de trabalho do esqueleto fora de G.main

- `BL_ArmatureObject` guardava sua cópia do objeto e da armature com `BKE_object_copy`/`BKE_armature_copy` em `G.main`: ~1 ms de `new_id` por cópia (~5000 objetos no RolimaRacer) e, no LibLoad assíncrono, a thread de conversão mexia nas listas de `G.main` junto com a thread principal.
- Agora a cópia usa `LIB_ID_CREATE_NO_MAIN | LIB_ID_CREATE_NO_USER_REFCOUNT`, fica local (sem `lib`) e é liberada com `BKE_id_free`. A cópia do `AnimData` ainda soma usuários nas actions e strips NLA; a liberação os devolve com `BKE_animdata_free(id, true)` (apontado pelo Codex).
- RolimaRacer: addObject do grupo de um piloto ~3,0 → ~2,1 ms. Largada com 20 carros, pose no grid e `playAction` conferidos.

## 2026-12-09: addObject de esqueleto com constraints sem passar por G.main

- `BL_ArmatureConstraint::CopyBlenderTargets` criava o objeto falso de cada alvo externo de constraint (IK, ragdoll) com `BKE_object_add_only_object(G.main, ...)`: cada um rodava `new_id` (nome único) sobre todos os objetos do jogo, ~1 ms com ~5000 objetos, ~22 ms num rig Mixamo. Ao destruir, `BKE_object_free` só liberava o conteúdo e o struct continuava listado em `G.main`, que crescia a cada cópia.
- Agora o alvo falso é criado com `LIB_ID_CREATE_NO_MAIN` (só a matriz e a pose dele são lidas) e liberado inteiro (`BKE_object_free` + `MEM_freeN`). A réplica sempre cria os próprios alvos, também quando o alvo foi desligado (`UnlinkObject`): antes ela herdaria os ponteiros do original e os dois os liberariam.
- RolimaRacer: addObject de cada piloto ~31 → ~4 ms; `G.main` começa com ~470 objetos a menos; tela de load 6,4 → 5,4 s; até a pista pronta 12,8 → 11,9 s. Pose dos pilotos igual na foto do grid; pilotos adicionados e removidos na corrida sem erro.

## 2026-12-09: prévia da UI Tree desenha a imagem atrás dos botões

- A prévia do Node Editor (`_draw_previews` em `range_ui_tree.py`) desenhava os nós na ordem de criação: um Image adicionado depois dos botões os cobria. Agora segue a ordem do jogo e da prévia do HUD na 3D View (Panel, depois Image/Minimap, depois o resto). No jogo nada muda. Relato do Discord.

## 2026-12-09: vibração do controle iniciada só quando um controle abre

- `DEV_Joystick::Init()` iniciava o subsistema haptic da SDL a cada início de jogo (e a cada Play no editor): ~0,42 s no Windows mesmo sem controle. Agora o haptic inicia (com a mesma proteção SEH) na primeira vez que um controle é aberto; uma falha só vale até o próximo início. O primeiro controle conectado no meio do jogo pode custar essa inicialização uma vez.
- RolimaRacer: inicialização dos controles 0,84 → 0,43 s; abertura 6,1 → 5,7 s.
- Medido de passagem, sem mudança: o tempo antes do `main` (~1 s) é o antivírus (McAfee) verificando o executável a cada abertura; uma cópia idêntica dele abre em 0,09 s depois da primeira verificação. Projeto salvo comprimido custa ~1,4 s a mais para ler (só no projeto: o export salva sem compressão).

## 2026-12-09: arquivo cozido cobre personagens e abre sem ler tudo

- Malhas com ossos entram no `.cooked`: os dados de osso de cada vértice são recalculados dos grupos de vértices ao carregar (não são gravados).
- Malhas com normais personalizadas (personagens do Mixamo/autorig) ficavam fora de todo cache (`BL_LoopDataHash` devolvia 0). Agora as normais personalizadas e as de vértice entram no hash; malhas sem elas mantêm o hash antigo, então os registros já cozidos continuam valendo.
- `.cooked` e cache de shaders do usuário: a abertura lê só onde está cada registro, e cada shader, malha ou BVH é lido do arquivo quando pedido. Antes os dois eram lidos inteiros a cada início (420 MB + 100 MB no RolimaRacer).
- RolimaRacer, cozido com a lista `.warmup` de pilotos e veículos: conversão de cada piloto ~75 → ~38 ms, Pista_1 263 → 150 ms; tela de load 9,9 → 9,2 s; total até a corrida 18,2–18,5 → 17,7–17,9 s. Pilotos certos na foto da corrida.

## 2026-12-09: addObject de molde de outra cena

- Objeto adicionado a partir de um molde guardado em outra cena ativa (biblioteca de pilotos/veículos) passa a ser desenhado com os materiais da cena de destino (`BL_Converter::LocalMesh`): as malhas convertidas são copiadas (`BL_CopyConvertedMesh`) e os materiais compartilhados recarregados. Antes os pilotos ficavam azul-piscina e, nos LODs, em pose T.
- Ações do molde são achadas nas outras cenas ativas (`BL_Action::Play`); objetos ocultos no render (caixas de ragdoll) de outra cena não convertem malha.
- addObject entre cenas ~111 → ~33 ms. No RolimaRacer a biblioteca continua desligada por padrão (`ROLIMA_BIBLIOTECA=1`).

## 2026-12-09: DDS sem alfa continua comprimido com "Use Alpha" desligado

- Imagem DDS com Use Alpha desligado era sempre decodificada na CPU (`IB_ignore_alpha` tirava o caminho que mantém os blocos). Agora fica comprimida quando nenhum texel de nenhum nível de mipmap tem alfa (BC5 sempre); com alfa, segue a decodificação completa como antes.
- RolimaRacer: texturas de cada piloto 37 → 4 ms no LibLoad; 20 pilotos 2,9 → 2,2 s. Imagem dos pilotos igual na corrida.
- O log de carga (`getLoadLog`) separa o tempo das texturas em "image prefetch" e "init".
- Limitação antiga, não mudada: DXT com alfa e Use Alpha desligado ainda envia o alfa original à GPU (os blocos são preservados no fallback).

## 2026-12-08: Cached Light clareava o jogo; qualidade própria

O cubo de luz do céu era desenhado como o céu visível (disco e halo do sol). Agora é desenhado como o cálculo por pixel (`GPU_set_sky_env` / `unfskyenv`, sem sol, lua e estrelas, 6 passos) e só existe no céu Atmospheric. Nova opção `World.sky_cube_quality` (Low 32 px a 2 Hz, Medium 64 px a 4 Hz, High 128 px a 10 Hz), em uma caixa separada do Sky Quality. Em cena de teste o chão ficou idêntico com o cache ligado e desligado.

## 2026-12-08: flores na grama (Hair com Grass)

A grama da Range 1.8 tem flores vermelhas; a da AGE era só verde. Agora cerca de 5% das touceiras ganham pequenas flores na ponta das folhas, sem mudar a posição das folhas. A regra é própria (a da Range não é conhecida), então os lugares das flores não coincidem.

## 2026-12-08: sombras sumiam com "Shadow Culling" desligado

- Com a opção em 0 (como vem a demo Range 1.8), o passo de sombra limpava o mapa e não desenhava nada: nenhuma luz
  fazia sombra. Agora, desligado desenha todos os objetos da camada, sem o teste de frustum.
- Demo conferida nas 12 fotos fixas: bambuzal e construções com sombra; mesma imagem com a opção em 0 ou 1.
  Custo do passo de sombra: cerca de 0,9 ms com 0 e 0,65 ms com 1.

## 2026-12-08: aviso na primeira abertura do jogo enquanto os shaders compilam

- A tela "Preparando os shaders..." passou a aparecer também no aquecimento sem reinício (standalone e Play do editor);
  antes a janela ficava parada sem aviso. Conferido no Play do editor com a demo Range 1.8 (cerca de 30 s).

## 2026-12-08: imagens decodificadas em paralelo ao abrir um arquivo no editor

- A 3D View passa a usar `BKE_image_prefetch`, como o jogo (`RANGE_NO_IMAGE_PREFETCH=1` desliga). Demo Range 1.8 a frio:
  cena pronta de cerca de 34 s para 32 s (duas rodadas de cada), tela final idêntica.

## 2026-12-08: carregamento progressivo da 3D View religado, sem o preenchimento em Solid

- Voltou a ser o padrão (`RANGE_NO_PROGRESSIVE_LOAD=1` desliga); o desenho em Solid dos objetos em espera ficou
  opcional (`RANGE_LOADING_FALLBACK=1`). Demo Range 1.8 a frio no editor (RX 6800M): cena pronta de cerca de 54 s para
  34 s, com a janela respondendo e barra de progresso (Range: cerca de 43 s). Uma rodada.

## 2026-12-08: materiais compilavam o catálogo de estrelas

- Com céu atmosférico, todo material levava `world_stars_real` junto (o `env_sky` chega por uniform e o compilador não
  descarta). O ambiente dos materiais agora usa `sky_atmospheric_nostars`. Na RX 6800M, um shader caiu de 9,1 s para
  1,3 s e a primeira abertura a frio da demo Range 1.8 de cerca de 6 min para cerca de 40 s; fotos iguais. Sem teste
  na Web nem no Play do editor.

## 2026-12-08: Color Grading e Vignette da Range 1.8

- **Color Grading** salvo pela Range é convertido ao abrir e desenhado com curvas medidas nela (`grade_version` 2). Na
  configuração da demo, a diferença média numa cartela fica perto de 1/255. Cores saturadas em AGX e cores por zona
  com intensidade alta ainda diferem.
- **Vignette de cena** nova em Render > Post Processing (Size e Radius), que segue as bordas da tela; a da câmera não
  mudou. No jogo, igual à Range pixel a pixel numa cartela. Sem teste na 3D View nem na Web.

## 2026-12-08: GI da Range 1.8 (bake de probes) nos materiais clássicos

- O bake `_range_probe_bake` dos Empties é lido, com `probe_exposure` e `probe_sky_occlusion`, e ilumina os materiais
  clássicos, inclusive com instancing. `changeGlobalIlluminationValues` liga e desliga.
- Na demo, o efeito é mais fraco que na Range: a AGE já é mais clara sem GI. Formato e limites em `plano-gi-range18.md`.

## 2026-12-08: o botão "PBR as Scene Default" saiu; o material decide

- **Sem modo de cena.** A saída ligada (Classic ou PBR) ou o seletor do material decide. Color Management, World com nós e sombra de lâmpada valem sempre.
- **Arquivos antigos são convertidos ao abrir** (versão 1.6.121): com o botão ligado, os materiais ficam marcados como PBR; desligado, Color Management volta ao padrão e os nós do World ficam desligados, como eram ignorados.
- **Limites:** material compartilhado entre uma cena que era PBR e uma Classic fica PBR nas duas; World ou material compartilhado entre bibliotecas diferentes pode mudar. Objeto sem material numa cena que era PBR passa a Classic.
- `use_shading_nodes` fica como legado para scripts: ligar marca os materiais da cena como PBR.

## 2026-12-08: botão "PBR Shading Nodes" virou "PBR as Scene Default"

- Só nome, dica, avisos e traduções: cada material já escolhe Classic ou PBR, e o botão vale como padrão da cena.

## 2026-12-08: Probe Volume GI por pixel na Web e no Android

- **Grid por pixel com 16 unidades** (unidade 8). Material com muitas texturas segue com um SH9 por objeto.
- **Textura 3D ligada na Web**; o glew-es deixa `glTexImage3D` nulo, então `gpu_texture.c` chama o do Emscripten.
- Testado no Chrome e em Adreno 660 numa cena simples; numa cena pesada no Adreno 660 o FPS não mudou (14,1).
- **Limite de textura 3D:** atlas maior que `GL_MAX_3D_TEXTURE_SIZE` (a WebGL2 só garante 256) não é criado, e a luz volta a ser por objeto.

## 2026-12-07: Classic e PBR juntos na 3D View e seletor por material

- **A engine olha o material** (`GPU_material_blender_uses_pbr`): só uma saída ligada (Classic ou PBR) decide o shading daquele material, em cena Classic ou PBR; com as duas, ou sem nós, valem a cena e `ae_pbr`. Muda a aparência de arquivos antigos em que a saída não combinava com a cena (antes saíam pretos ou brancos).
- **Seletor `Classic | PBR`** na aba Material: os dois lados ficam na mesma árvore, cada um no seu Frame; trocar não apaga nós, e "Rebuild from ..." refaz um lado a partir do outro.
- **Duas saídas na árvore** (`node_shader_tree.c`, `KX_BlenderMaterial.cpp`): só compila o que alimenta o lado em uso.
- Em cena PBR, material **sem nós** continua desenhado como difuso PBR. Web e Android não testados.
- **Transparência na conversão:** o Alpha do material (com Transparency ligado) vira Mix com Transparent no PBR, mesmo sem mapa de alpha. O brilho sobre a parte transparente fica mais fraco que no Classic.
- **SSGI e Probe Volume GI em cena Classic:** funcionam nos materiais PBR sem ligar o PBR da cena. No SSGI, parede Classic não emite nem recebe rebote; nas Probes, ela entra na captura. Testado no jogo e na 3D View.
- **Lâmpadas na 3D View** (`gpu_draw.c`): em cena Classic, objeto com material PBR passa a usar as lâmpadas da cena, como no jogo, em vez das luzes do editor.
- **Material Atlas em cena Classic:** o bake não exige mais o PBR da cena; exige os materiais do objeto em PBR.
- **Rebuild** mantém os nós que o usuário colocou dentro do Frame gerado (árvores geradas antes desta mudança seguem como antes).
- **3D View:** slot Classic desenhado no modo básico, em objeto que também tem PBR, volta às luzes do editor.
- **Lightmap em cena mista** (`anastacio_lightmap.py`): material Classic com nós agora devolve a própria cor no rebote (aproximada, sem texturas).

## 2026-12-07: Pinned Game Layers com vários layers

- **Clique no pin** (`ui_template_layer_layout_ex`): cada layer liga e desliga sozinho; antes, sem Shift, só ficava o clicado.
- **Luzes e sons dos layers fixados** (`BL_ConvertBlenderObjects`): os layers fixados viram `scene->lay` durante o jogo, pois luzes, speakers e shaders leem esse campo. O `LA_BlenderLauncher` restaura os do editor ao sair.

## 2026-12-07: luz ambiente escura no começo do jogo e carregamento progressivo desligado

- **Céu em cubo sem mipmaps** (`KX_WorldInfo::UpdateSkyCube`, `view3d_draw_worldcube.c`): `GPU_texture_generate_mipmap` só age em textura ligada. A luz ambiente lê o último mip, que ficava preto na primeira captura (sombra 29,29,29 em vez de 51,66,77 até a captura seguinte). Agora a textura é ligada antes de gerar. Cena de teste: valor constante do quadro 3 ao 345.
- **Céu em cubo capturava a visão da câmera** (mesmos dois arquivos): o shader do World lê as matrizes fixas do OpenGL, que a captura não trocava, então a luz ambiente mudava ao girar a câmera, em saltos de 0,25 s. Cada face agora carrega as próprias matrizes. Com isso apareceu que as faces +Y e −Y estavam trocadas na tabela de orientações; corrigidas. Medido: 1 quadro e 90 quadros após o giro dão imagens iguais, e o reflexo bate com o de `RANGE_NO_WORLD_CUBE=1`.
- **Objetos mais escuros no P que na 3D View** (`env_sky_cube_sample` em `gpu_shader_material.glsl`; o cubo do céu é ligado com raio -1): a leitura do cubo borrava o céu e pegava o chão escuro abaixo do horizonte. Agora segue a regra de `env_atmo_sample` (raio achatado pela rugosidade e luz que volta do chão). Fica perto da 3D View, um pouco mais claro nas faces viradas para o horizonte.
- **Opção no World** (`use_sky_cube`, bit `WO_SKY_NO_CUBE` em `skytype`): caixa **Cached Light** ao lado de Quality no céu atmosférico, ligada por padrão. Desligada, o jogo calcula a luz do céu por pixel, como a 3D View.
- **Carregamento progressivo da 3D View desligado por enquanto**: os objetos apareciam em Solid antes das texturas. `RANGE_PROGRESSIVE_LOAD=1` religa.

## 2026-12-07: PBR por material em cena Classic

- Caixa **Use PBR in this Material** (propriedade `ae_pbr`, sem mudança de DNA): o material marcado compila com os nós PBR
  numa cena Classic, no editor e no jogo; os outros continuam Classic. A mudança vale na hora.
- O editor de nós mostra os nós PBR para o material marcado, o botão Material da 3D View mostra a bolinha amarela e o
  Convert Material > PBR marca o material em vez de ligar o PBR na cena inteira.
- Só com o PBR na cena toda: SSGI, Probe Volume, nós de World e Exposure/Filmic. Web e Android não testados.
- Teste: `tools/debug/cenas/criar_cena_pbr_misto.py` e `testar_pbr_por_material.py`.

## 2026-12-07: fios de cabelo e grama desenhados de um buffer na 3D View

- A grama da demo (`Grass`, 11.204 fios de 5 pontos) custava ~5 ms por quadro: os fios já saíam em lote
  (`glMultiDrawArrays`), mas com os pontos copiados da memória a cada quadro. Os 1,8 ms medidos em 2026-12-06 eram com o
  quadro em ~115 ms, limitado pela GPU, que escondia esse custo.
- `draw_particle_path_vbo` (`drawobject.c`) copia os caminhos (`co`, `vel` como normal, `col`) uma vez para um VBO em
  `ParticleDrawData.path_vbo` (pais e filhos) e desenha de lá. `psys_free_path_vbo` (`particle.c`) solta a cópia sempre que
  os caches de caminho são liberados ou reescritos (inclusive o `editupdate` dos filhos). No modo caminho o `pdd` deixa de
  ser liberado a cada quadro.
- Demo, quadro sem troca de buffer: ~21 → ~16,5 ms. Imagem idêntica na demo e com a grama enquadrada depois de mudar o
  comprimento e os passos dos fios. `RANGE_NO_PATH_VBO=1` desliga.

## 2026-12-07: textos e curvas planas desenhados de um buffer na 3D View

- `drawDispListsolid` (`drawobject.c`): cada letra de um texto (um `DL_INDEX3`) era um `glDrawElements` de memória do
  cliente por quadro; a demo da Range 1.8 tem 29 textos e 3037 letras. Agora as faces de todos os `DL_INDEX3` da lista vão
  uma vez para um VBO (posição + normal) e um buffer de índices, e saem com uma chamada por trecho de mesmo material, na
  ordem da lista.
- O cache fica no campo runtime `DispList.draw_cache` do primeiro elemento (`BKE_displist.h`): é liberado com a lista em
  `BKE_displist_elem_free` (`GPU_buffer_free`, seguro fora da thread principal), nunca copiado em `BKE_displist_copy` e
  refeito se a lista mudar de contagem. Seleção (`G_PICKSEL`) e listas com normal por vértice seguem o caminho antigo.
- Demo, quadro sem troca de buffer, medido no mesmo dia: ~28 → ~22 ms. Imagem idêntica (0 pixels) na demo e num texto
  trocado depois do primeiro desenho com duas cores alternadas, em Solid e Textured. `RANGE_NO_TEXT_BATCH=1` desliga.

## 2026-12-07: ossos da armadura desenhados em lote na 3D View

- Modo objeto, sólido, ossos octaédricos (`drawarmature.c`): as faces sombreadas e o contorno suave de cada osso iam em
  ~6 chamadas imediatas com troca de estado por osso. Agora vão para dois arrays no espaço do objeto (cor por vértice já
  calculada como `bone_shade_normal`) e saem com uma chamada cada em `bone_batch_end`, ao fim do laço da armadura.
- Mesma geometria, cor e estado; o contorno das duas `GL_LINE_LOOP` vira `GL_LINES` com os mesmos segmentos. O lote guarda a
  orientação de faces da armadura (custom shapes a devolvem para CCW) e não muda a cor corrente das custom shapes.
- Demo Range 1.8, quadro sem troca de buffer: 26,3 → 21,6 ms. Imagem com a armadura de 49 ossos isolada em X-Ray: 202 pixels
  de borda de linha diferentes (o contorno agora sai depois de todas as faces). Pose/edição/seleção seguem o caminho antigo.
- `RANGE_NO_BONE_BATCH=1` desliga. Teste: `artifacts/testes/compara_ossos.py RANGE_NO_BONE_BATCH SOLID`.

## 2026-12-07: buffer de atributos GLSL não é mais refeito entre a passada opaca e a alpha

- Um objeto com material opaco e material alpha era desenhado duas vezes por quadro; em cada passada os slots que ela
  pulava ficavam fora do layout, a chave do cache (`attrib_key`) trocava e o buffer era refeito duas vezes por quadro,
  esperando a GPU (preparação do desenho GLSL 7,7 → 0,8 ms por quadro). `GPU_object_material_attribs` agora dá os
  atributos de todos os slots, menos os que viram `VSM_STORE` na sombra de variância da tessellation. O quadro (~26 ms
  sem troca de buffer) não mudou: a espera passou para outro ponto. Prints com e sem: 0 pixels diferentes.
- `RANGE_SHADER_LOG` ganhou `mesh_glsl_parts` (preparação, desenho, refills do buffer) e `RANGE_PROFILE_OBJECT_MS=n`
  (lista todo objeto acima de n ms; padrão 10).
- **Custo por objeto da 3D View** (demo da Range 1.8, sem troca de buffer): Textured ~26, Solid ~27, Wireframe ~24 ms,
  sem objetos 5 ms: o peso é por objeto e não de material. Escondendo grupos: armaduras −6,7 ms (o desenho de ossos
  "estilo Blender 5" custa ~5,3 ms a mais que o simples: ~1000 ossos por quadro nos 20 inimigos, cada um em modo
  imediato; o contorno suave é ~2,5 ms), 29 textos −3,7 ms, 201 malhas −5 ms, terreno −2 ms. Revisado pelo Codex.

## 2026-12-07: primeira entrada no jogo sem reiniciar para preparar shaders

- **Causa da carga dupla**: sem cache de shaders do usuário (primeira vez do arquivo naquela GPU/driver, ou cópia nova em
  outra pasta), o runtime convertia a cena com todos os objetos, desenhava um quadro, gravava o cache e reiniciava o jogo
  (`RESTART_GAME`), que relia o arquivo e convertia tudo de novo (~11 s a mais na demo da Range 1.8).
- **Agora** (`LA_Launcher::InitEngine`): sem arquivo `.warmup` para a cena inicial, ela é convertida como no jogo normal
  (com a tela "Carregando a cena..."), as outras cenas passam pelo aquecimento e são removidas, e o cache é gravado depois
  do primeiro quadro (`CcdCookedData::FinishWarmUp`); o jogo segue. Objetos carregados sob demanda compilam quando
  convertidos (na demo, 5 materiais de 50-100 ms) e entram no cache ao fechar. Com `.warmup`, com o botão Cook e com
  `RANGE_WARMUP_RESTART=1` fica o reinício de antes. Gravar logo no primeiro quadro também evita o marcador `.warming`
  órfão quando o jogo é fechado à força.
- **Medido** (demo da Range 1.8, cópia nova, RX 6800M, `medir.py`): cena 0,6 s depois da janela, como na segunda entrada
  (antes 11,4 s depois da janela). Revisado pelo Codex (Cook e falha ao gravar o cache).

## 2026-12-07: Properties desenha só o que aparece; material ligado uma vez por desenho GLSL

- **Properties** (`UI_block_draw`, `interface.c`): painéis e botões fora da região (aba longa rolada ou cortada) deixavam de
  aparecer mas passavam pelo desenho inteiro. Agora painel fora da região (margem de 3 unidades, por causa do cabeçalho) e
  botão fora dela (margem de 1 unidade) são pulados; menus, popups e radial não. `RANGE_NO_UI_CULL=1` desliga. Demo da Range
  1.8, região 260×437: aba Render 16,9 → 2,9 ms, Texture 13,8 → 3,3, Object 6,2 → 1,9, Scene 5,1 → 2,3, Material 4,6 → 2,8.
  Prints com e sem (topo e rolado): 0 pixels diferentes.
- **Material ligado duas vezes** (`cdDM_drawMappedFacesGLSL`, `ccgDM_drawMappedFacesGLSL`): a primeira volta ligava cada
  material só para saber os atributos e a segunda ligava de novo para desenhar (objeto com 9 materiais: 17 binds). Nova
  `GPU_object_material_attribs` dá o mesmo retorno e os mesmos atributos sem ligar nada. `RANGE_NO_MATERIAL_ATTRIBS_QUERY=1`
  desliga. Bind por quadro 4,5 → 3,4 ms; quadro sem troca de buffer ~26,7 → ~26,2 ms; com troca fica em ~33 ms nos dois
  (vsync). Prints com e sem: 0 pixels diferentes.
- Medido e não mexido: nos grupos `enemy` a armadura é 2,6 dos 3 ms (desenho de ossos em modo imediato); nos 197 bambus o
  bind é 1,2 de 2,8 ms. O log `dupli` ganhou `begin_ms` e `bind_ms`. Revisado pelo Codex sem apontamentos.

## 2026-12-07: Text Editor parado deixa de gastar CPU

- O cabeçalho (`space_text.py`, `TEXT_HT_header.draw`) gravava `show_line_numbers`, `show_word_wrap` e `show_syntax_highlight` em todo desenho; cada gravação redesenha a área e o editor redesenhava sem parar. Agora grava só quando alguma está desligada. Medido na demo da Range 1.8 parada: 1,71 → 0,06 núcleo (editor vazio com Text Editor: 0,94 → 0,08). Velocidade de desenho e carga da 3D View não mudam.

## 2026-12-07: material religado mais barato na 3D View

- **Medição** (demo da Range 1.8, só a 3D View, Textured): 542 `draw_object` por quadro, 8,8 ms religando material
  (`GPU_object_material_bind`). Quase tudo em `GPU_material_bind`: percorrer a lista inteira de inputs do passe três vezes
  (~2,9 ms), reenviar todos os uniforms (3,4 ms), trocar textura (1,2 ms). `RANGE_SHADER_LOG` passa a imprimir `bind_parts`
  e `dupli <objeto> drawn= list_ms= draw_ms=`.
- **Listas compactas no passe** (`GPUPass.texinputs/uniforminputs`, `gpu_codegen.c`): montadas uma vez com os inputs; bind,
  uniforms e unbind percorrem só elas.
- **Cache de uniforms do passe**: `GPU_pass_update_uniforms` usa o cache por location do `GPUShader`
  (`GPU_shader_uniform_vector_cached`); só ela escreve nessas locations. `RANGE_NO_PASS_UNIFORM_CACHE=1` desliga.
- **Imagem já na GPU sem GL** (`GPU_image_bindcode_fast`, `GPU_texture_from_blender`): imagem de arquivo comum já enviada
  devolve o bindcode sem acquire do ImBuf, sem bind/unbind e sem mexer na matriz de textura (só o shader básico a usa);
  marca o uso (`BKE_image_tag_time`) para `GPU_free_images_old`. Filmes, sequências, render e tiles seguem o caminho
  completo. `RANGE_NO_IMAGE_BIND_FAST=1` desliga.
- **Resultado**: religar material 8,8 → 4,4 ms; quadro da 3D View 36,2 → 33,6 ms (média de 8). Prints com e sem: 0 pixels
  diferentes. Revisado pelo Codex (marcar o uso da imagem). Não testado no runtime (mesmo código de bind).

## 2026-12-07: relevo da tessellation igual ao da Range 1.8

- Tess. Height: cinza médio não desloca (`altura - 0.5`) e a altura é em unidades da cena, sem seguir a escala do objeto (substitui a decisão de 2026-12-03). Aceite visual pendente.

## 2026-12-07: carregamento progressivo da 3D View com compilação paralela e objetos em Solid

- **Carregamento progressivo**: ao abrir arquivo/cena, os objetos desenhados pela primeira vez dividem um orçamento por quadro
  (60 ms); os que passam dele entram no quadro seguinte e a viewport mostra "Please Wait / Loading scene..." com barra, no estilo
  da Range 1.8. Avança sozinho por notificador (`ED_region_tag_redraw` é ignorado durante o desenho). `RANGE_NO_PROGRESSIVE_LOAD=1`
  desliga. `RANGE_SHADER_LOG` imprime `draw_objects_frame` e `loading frame=...`; `RANGE_PROFILE_FINISH=1` separa submissão de
  espera pela GPU.
- Durante o carregamento, o timer de tempo real da viewport (sombreamento ao vivo, clima) fica pausado e volta ao terminar.
- **Compilação paralela ao abrir o arquivo** (`view3d_loading_prefetch_step`, `view3d_draw_warmup.c`): os materiais dos objetos
  visíveis vão ao driver com `GL_ARB_parallel_shader_compile`, por orçamento de tempo por quadro, e os objetos esperam o envio
  terminar para nenhum compilar sozinho. Sobras ficam pendentes até a próxima carga (apagar programa que o AMD ainda compila
  trava). O aquecimento das camadas escondidas espera a carga. A função `view3d_layer_prefetch_materials`, que ninguém chamava,
  saiu. AMD RX 6800M, demo da Range 1.8 com cache frio (`RANGE_SHADER_SALT`): espera por shaders 39,8 → 2,1 s, cena completa
  64,6 → 41 s (Range 1.8 ~51 s); com cache, 12,2 s igual. O resto da carga a frio é o driver AMD compilando no primeiro desenho
  de cada objeto (~1,1 s cada), igual com e sem. `RANGE_NO_PARALLEL_SHADERS=1` volta ao modo antigo. Revisado pelo Codex.
- **Objeto esperando o shader aparece em Solid** (`draw_object_loading_fallback`, `view3d_draw.c`): em vez de sumir, a malha é
  desenhada com `ob->dt` trocado para Solid só naquele desenho (cor do material, sem textura). Só malhas já avaliadas, sem
  partículas nem duplis, com orçamento próprio por quadro. Transparentes ficam em Solid também nas passadas afterdraw
  (`View3DAfter.loading_solid`); sem isso o bambu e as plantas compilavam GLSL um por um no 1º quadro (+6,8 s). Demo a frio:
  cena completa 42,7 s com e sem; ~1 ms por quadro para ~190 objetos em Solid. `RANGE_NO_LOADING_FALLBACK=1` desliga.
  Revisado pelo Codex.

## 2026-12-06: demo da Range 1.8 a 60 FPS no jogo (pré-passe das folhas Clip, céu em cubo, LOD da grama)

- **Causa**: o pré-passe de profundidade pulava os materiais Alpha Clip; cada camada de folha de bambu escondida pagava a
  iluminação inteira (~7 ms por frame na demo).
- **Pré-passe com recorte** (`GPU_material_cutout_prepass`, nó `depth_prepass_cutout`, `gpu_codegen.c`): em Clip simples (sem
  nós, código próprio, rampas, Fresnel, Shadows Only, Object Color) o shader do pré-passe sai logo depois das texturas e o
  Alpha Test recorta a folha. Na passada de cor (`RAS_BucketManager`, `RAS_CUTOUT_PREPASS`) essas folhas vão com `GL_EQUAL` e
  sem Alpha Test (`GPU_cutout_after_prepass_set`), mantendo o early-Z. Outros Clip seguem como antes.
- **Pré-passe automático** com folhagem densa de Hair de objeto (`KX_Scene::SetAutoDepthPrepass`).
- **Céu em cubo no jogo** (`KX_WorldInfo::UpdateSkyCube`): fora de sondas o material liga o cubo do céu em vez de fazer
  raymarch por pixel; `env_sky_atmospheric` usa 6 passos nas amostras de luz e só calcula a refração quando o material pode ser
  transparente.
- **LOD da grama** (`KX_LodManager` com níveis montados na carga).
- **Corrigido**: `do_material_tex` tinha ficado partido ao meio pelo commit do IMAGE_ARRAY.
- **Verificado**: demo base de 23,9 ms para 16,66 ms (60 FPS, vsync) no runtime; visual aceito. A 3D View não muda.

## 2026-12-06: textura IMAGE_ARRAY da Range 1.8 (chão do Terrain da demo)

- **Problema**: o chão do Terrain da demo da Range 1.8 saía branco na AGE; a textura é do tipo `IMAGE_ARRAY` (17), que a AGE
  não tinha.
- **DNA** (`DNA_texture_types.h`): `TexArrayLayer` e os campos `array_*` de `Tex` com o layout da Range; leitura, escrita,
  link entre arquivos (linked), cópia e `library_query` cobrem as imagens das camadas e a textura de origem (`array_source`).
- **Material** (`gpu_material.c`, `mtex_array_blend`): a primeira imagem ligada é a base; cada imagem seguinte entra por
  `mix` com a máscara (stencil, canal vermelho, UV sem repetir). Camadas desligadas continuam contando na ordem das máscaras.
  Com `TEX_NORMALMAP` o resultado vira normal (`mtex_normal_from_color`). Até 16 imagens; a demo usa 15.
- **Correção durante o teste**: o uniform de `lodbias` era reaproveitado entre amostras, mas `GPU_link` o libera ao usar
  (heap corruption c0000374 segundos após carregar). Agora cada amostra cria o seu.
- **Verificado**: demo no runtime com o chão de terra, pedra e folhas como na Range. Falta: "Object Color Channel" por camada
  (não suportado) e a grama (Hair de caminho).

## 2026-12-06: partículas Hair do tipo objeto no jogo (bambu e árvore da demo da Range 1.8)

- **Orientação** (`object_dupli.c`): `instance_orientation` gira o modelo no próprio espaço depois do alinhamento ao fio
  (matriz da instância × rotação). As 205 matrizes da demo (186 bambus, 19 árvores) ficam idênticas às da Range 1.8
  (comparadas por `dupli_list_create`, diferença 0). Vale também para a 3D View.
- **Jogo** (`BL_InstanceHairObjectParticles`, em `BL_BlenderDataConversion.cpp`): ao carregar a cena, depois dos grupos e antes do
  batch estático, cada fio de Hair com Render Object vira uma réplica do modelo, com as mesmas matrizes da 3D View. As réplicas são
  só visuais (sem física), como as instâncias da Range. O modelo com Load Mode On Demand (caso da demo) é convertido só para isso
  e fica escondido e sem física; Editor Only fica de fora. O log mostra `[Load] object "Terrain": 186 hair instances of "bamboo"`.
- **Medido** na demo, dentro do bambuzal: 57 FPS (limite 60). Grama (Hair de caminho) e chão `IMAGE_ARRAY` ainda faltam.

## 2026-12-06: campos de grama e orientação de instância da Range 1.8 nas partículas

- **Problema**: a demo da Range 1.8 aberta e salva pela AGE perdia `grass_shader`, LOD da grama e `instance_orientation`
  (bambu e árvore da demo deitavam ao reabrir na Range). A AGE não tinha esses campos.
- **DNA** (`DNA_particle_types.h`): mesmos nomes e layout lidos do SDNA de um arquivo da Range 1.8: `pad1` virou
  `grass_preview_limit`, `pad2` virou `grass_shader`, `pad3` virou `grass_unlit`; depois de `grass_shader` entram
  `instance_orientation[3]`, `_pad_orientation`, `grass_lod_start`, `grass_lod_end`. `ParticleSettings` passa de 896 para 920 bytes,
  igual à Range.
- **RNA** (`rna_particle.c`): `use_grass_shader`, `use_grass_lighting` (inverso de `grass_unlit`), `grass_lod_start`,
  `grass_lod_end`, `grass_preview_limit`, `instance_orientation`, com textos e limites copiados da Range.
- **Interface** (`properties_particle.py`): painel Display também no Game, com os campos no topo como na Range.
- **Verificado**: a AGE lê da demo original os mesmos valores que a Range; cópia salva pela AGE relida pela Range mantém todos.
- **Ainda sem efeito no jogo**: a AGE não desenha Hair no jogo (grama, bambu, árvore) nem tem textura `IMAGE_ARRAY` (chão do
  Terrain). Addon Range_Particle_Emitter atualizado para a versão da 1.8 e ligado por padrão; a demo não o usa.

## 2026-12-06: 3D View mais leve na navegação; qualidade adaptativa

- **Fios de partículas em lote** (`drawobject.c`): `glMultiDrawArrays` no lugar de um `glDrawArrays` por fio (mais de 12 mil por
  frame no Terrain da demo da Range 1.8). Grass 26 para 1,8 ms; Textured da demo ~130 para ~115 ms.
- **Qualidade adaptativa** (`View3D > Display > Adaptive Quality`, desligada por padrão): com a viewport lenta (> 45 ms por frame)
  e só enquanto navega, a iluminação do ambiente usa uma amostra de céu em vez de três (uniform `unfenvcheap`,
  `GPU_set_env_cheap`). Textured da demo: 102 para 88 ms. Qualidade total volta ao parar. Offscreen nunca usa.
- **Medição**: `RANGE_SHADER_LOG` imprime `draw_objects_frame` (totais por frame) e `loading frame=...`;
  `RANGE_PROFILE_FINISH=1` separa submissão de espera pela GPU. Resultado e próximos passos em
  [plano-desempenho-viewport.md](plano-desempenho-viewport.md).
- **Céu em cubemap na viewport** (`View3D > Display > Cached Sky Lighting`, desligada por padrão; `view3d_draw_worldcube.c`):
  captura o céu do World num cubo de 128 px (recaptura quando World/sol/cena mudam ou a cada 5 s) e o liga pela sonda de cubo
  existente; `env_sky`/`env_sky_atmospheric` pulam as amostras por pixel. Funciona (captura válida, sonda ligada), mas **sem ganho
  na demo** (~110 ms com e sem): o céu por pixel dos objetos não era o gargalo. `RANGE_NO_WORLD_CUBE=1` desliga.
- **Custo por componente** (demo, Textured, ms ganhos ao desligar): céu atmosférico ~24; Sky Quality Very Low ~20 / Low ~17;
  iluminação de ambiente ~14; luzes ~12; texturas extras ~11; sombras ~6; SSGI, TAA, compositor, partículas e color management
  dentro do ruído. O custo está no céu desenhado por pixel (fundo e objetos), não na amostragem de ambiente.
- **Qualidade adaptativa também no céu de fundo**: enquanto navega, o raymarch do céu em High usa 6 passos em vez de 16
  (uniform `unfenvcheap`). Demo, navegando: ~109-115 para ~95 ms (−14 a −20 ms). Parado, igual.

## 2026-12-06: Export to Android com cartões e prévia; PT/EN/ES nas janelas Web e Android

- **Android** (`range_export_android.py`): os cinco passos agora usam os cartões com ícone do Export to Web
  (App, Build, Assinatura, Ferramentas, Instalar). O passo App ganhou a prévia do app no celular (ícone, nome e
  versão); o Build separa tipo, destino e controles de toque; o Instalar mostra um resumo ao lado de Gerar APK e
  Instalar no celular.
- **Idioma**: as janelas Web e Android ganharam os botões PT / EN / ES ao lado do X, os mesmos do Export to
  Desktop (a escolha é a dos Tutoriais e vale para as três). `range_export_web._()` traduz pelo catálogo de
  `range_web/translations.py` no idioma escolhido, sem depender do idioma do editor. Mensagens de regras e de erro do
  build seguem o idioma do editor.
- **Acabamento**: retângulos arredondados e o visto (✓) com contorno suavizado, sem serrilhado nas esferas dos passos.
- Textos novos em `translations_recent.py` (Export to Web, Export to Android, Appearance, None).

## 2026-12-06: Export to Web no estilo do Export to Desktop

- Passos concluídos ficam verdes com o visto. Depois de Save and export a janela mostra **Pronto** (pasta do pacote,
  Abrir pasta, Testar o jogo, Exportar de novo) ou **Erro** (mensagem, resumo da validação, Copiar log, Tentar de novo).
- O export Web trava o editor até terminar, então não há barra de etapas como no Android.

## 2026-12-06: Export to Android no estilo do Export to Desktop

- Passos concluídos ficam verdes com o visto; o Build vira três telas dentro da janela: **Gerando** (barra e etapas
  Pacote Web, Projeto Android, Gradle e APK), **Erro** (mensagem, Copiar log, Tentar de novo) e **Pronto**
  (caminho e tamanho do APK, Abrir pasta, Instalar no celular, Gerar de novo).
- Textos novos em `translations_recent.py`. O idioma segue o do editor (o seletor PT/EN/ES do Desktop não vale aqui).

## 2026-12-06: passos da janela Export to Web redesenhados

- Cada passo em cartões com ícone; Controles com prévia do celular e dos controles escolhidos e ícone de microfone;
  Jogo com prévia da tela de carregamento; Exportar com resumo; Testar com três cartões.
  A transparência é misturada na mão (o alfa do bgl é ignorado nesse contexto).

## 2026-12-06: janela Export to Android

- Janela passo a passo (`startup/range_export_android.py`) no mesmo esquema da do Web: App, Build, Assinatura,
  Ferramentas e Instalar; File > Export Game To Android...
- Painel Android dividido em Export Window e Classic Menu (caixas recolhíveis, `WindowManager.range_android_sections`).
- `range_web/android_catalog.py` + `test_android_catalog.py` garantem que painel e janela mostrem as mesmas opções.

## 2026-12-06: abas do Export com ícones coloridos

- `WEB_TAB`, `DESKTOP_TAB` e `ANDROID_TAB` (slots 301-303 do `UI_icons.h`) só nos três botões do topo do Export;
  gerados por `tools/icons/make_export_tab_icons.py` (.dat 16/32 e atlas Blender 5 e UPBGE). Os originais seguem brancos.
- Game fica no topo e as abas Desktop/Web/Android logo abaixo; botão Export to Web... com a altura do Export to Desktop.

## 2026-12-05: janela Export to Web

- Janela passo a passo (`startup/range_export_web.py`), no visual do Export to Desktop; o painel Web continua.
- Painel Web dividido em dois: **Export Window** (botão da janela) e **Classic Menu**, cujas caixas abrem e fecham
  por uma setinha (`WindowManager.range_web_sections`).
- `range_web/export_catalog.py` lista opções e botões dos dois menus; `test_export_catalog.py` falha se um deles
  deixar de mostrar algum item.
- Traduções que faltavam no painel (Microphone e o estado do automático).

## 2026-12-05: cores nas abas de Propriedades

- Componentes (`ICON_FILE_SCRIPT_TAB`, novo) em degradê limão e verde (ícones padrão e Blender 5; UPBGE inalterado),
  Som do mundo em vermelho e Veículo em laranja. O verde vale só para a aba lateral: `ICON_FILE_SCRIPT`
  voltou ao Python branco e transparente nos demais lugares (slot 300 virou `FILE_SCRIPT_TAB`).

## 2026-12-05: editor visual dos controles de toque (Export Web)

- Novo layout **Custom** em Touch Controls e botão **Edit touch controls**: editor no navegador (arrastar, ações,
  tamanhos, presets, prévia por aparelho, avisos), que salva `touch_layout.json` ao lado do `.range`.
- `package-web.py --touch-file` valida o arquivo (formato versionado) e o embute na página e no `manifest.json`;
  WEB-INPUT-001 e o painel do Input System usam a lista exportada.
- Servidor do editor separado, só em loopback, com token, conferência de Host/Origin e jogo da prévia em outra origem.
- Testes: `tools/tests/web_profile/test_touch_editor.py`.

## 2026-12-05: teste do jogo Web no celular pela rede local

- Painel Web: **Test on phone (Wi-Fi)** serve o pacote na LAN e mostra o endereço. Detalhes em
  [web-deploy.md](web-deploy.md). Ideia vinda do addon do madnux (código próprio).
- O servidor lê o arquivo inteiro antes de enviar: no Windows, um download em andamento fazia o export
  falhar com "Acesso negado".
- Corrigido: o runtime trocava o título da aba pelo nome do `.range`; o título da página agora prevalece.
- Testado com Android real no Wi-Fi (carregou e rodou) e reexport durante um download.

## 2026-12-05: export Web com ZIP para itch.io e tela de carregamento personalizável

- Painel Web: Create ZIP (itch.io), Page title, Loading image e Play button color; no empacotador,
  `--zip-out`, `--splash` e `--accent`. Detalhes em [web-deploy.md](web-deploy.md). Ideia vinda do
  Range Web Exporter do madnux (código próprio).
- Corrigido: a página exportada pelo editor tinha o título "pkg"; o `--zip` punha tudo numa subpasta e levava
  `serve.py`, que guarda um caminho da máquina de quem exportou.
- Testado no Windows: testes do empacotador, export pelo editor com pré-voo sem problemas e captura da tela de
  carregamento no Edge sem janela. Não enviado ao itch.io nem testado no APK.

## 2026-12-05: janela PBR granulada no APK Android

- No APK (WebView, Adreno 660), a janela do Bake Room PBR tremia: `dFdx(surface(uv).position)` saía com
  ruído. Novos `surface_dpdx()`/`surface_dpdy()` no `@surface` derivam a posição antes da matriz;
  `interior_room.glsl` passou a usá-los.
- Janelas PBR já assadas guardam a cópia antiga do shader no `.range`: assar de novo.

## 2026-12-05: cutscene com transição de câmera e animação de NPC

- Camera Shot e Restore Gameplay Camera ganham Transition, em segundos (0 = corte seco, como nos arquivos antigos).
- Ação Object Animation: toca uma Action num objeto ou armature, com Blend In, Layer e Loop.
- Compilado no Windows. A interrupção de uma transição (Restore ou corte seco no meio) foi testada só em Python,
  com câmeras simuladas.

## 2026-12-05: Depth Pre-Pass sem shading e opção de 64 px no impostor

- No pre-pass, o shader de material retorna antes de iluminar (`unfdepthonly`), exceto quando pode descartar ou
  mover a profundidade. A opção Depth Pre-Pass passou para o painel de shading da aba Render.
- Bake de impostor aceita 64 px.
- Compilado no Windows; sem nova medição.

## 2026-12-05: sombra colorida na Web

- Corrigida a tela cinza: com Colored Shadows o runtime Web parava no primeiro quadro (`null function`; o GLEW
  deixa `glBlendEquation`, `glBlendEquationSeparate` e `glDrawBuffer` vazios).
- Corrigida a cor que não aparecia: o WebGL descartava os vidros por "feedback loop". Durante o passe de cor, o
  mapa que está sendo desenhado sai das unidades de textura (só Emscripten).
- Testado no Chrome com o vitral (Sun, Spot, CSM e clássico), igual ao Windows. Android não testado.

## 2026-12-05: transição Custom

- Item Custom no atuador Scene: o efeito vem de um texto do `.range` com `vec4 transition(vec2 uv)`; botão `+`
  cria um modelo. Em Python, `logic.transitionScene(cena, effect="nome_do_texto")`.
- Sem texto ou com erro de compilação a cena troca sem efeito; a prévia imprime o erro no console.

## 2026-12-04: prévia das transições no editor

- Botão Preview no atuador Scene (`logic.scene_transition_preview`): desenha o efeito sobre a 3D View com duas
  imagens de exemplo, duas vezes; Esc ou clique para.
- Os shaders passaram para `release/scripts/modules/anastacio_transitions.glsl`, lido pelo jogo (embutido por
  datatoc) e pela prévia.

## 2026-12-04: Transition no atuador Scene

- Atuador Scene, modo Set Scene: campos Transition (None e os doze efeitos), Duration e Color (só no Fade).
- `bSceneActuator` usa o antigo `pad` como efeito, então arquivos antigos ficam em None.
- Cascata: conversor, `logic_to_python.py` (gera `logic.transitionScene`) e nó da Logic Tree (automático).
- Traduções (pt_BR, es, ru) no fim de `translations_recent.py`.

## 2026-12-04: transição de cena com efeito de tela (passo 1)

- `logic.transitionScene(nome, effect='FADE'|'CROSSFADE', duration=1.0, color=(0,0,0))` troca a cena atual com
  efeito sobre a tela inteira, HUD incluído.
- `KX_SceneTransition` pertence ao motor (um filtro 2D morreria com a cena): copia o último quadro da cena antiga,
  enfileira o `replace` normal no frame seguinte e mistura a cópia com a cena nova.
- Os efeitos usam a interface do gl-transitions (`vec4 transition(vec2 uv)`, `progress`, `ratio`).
- Mais dez efeitos, escritos aqui: WIPE, SLIDE, CIRCLE, BLINDS, PIXELIZE, DISSOLVE, SWIRL, CLOCK, ZOOM, GLITCH.
- Testado no Windows (`jogo_transicao_cena`). Web (`web-runtime-release`) compilada e os doze efeitos testados no Chrome (WebGL2, sem janela). Celular não testado.

## 2026-12-04: limpeza automática do cache de shaders do usuário

- A limpeza de 2026-10-29 só agia dentro do arquivo do jogo aberto: caches de jogos movidos ou cópias de teste
  ficavam para sempre (9,35 GB em 1651 arquivos na máquina de desenvolvimento).
- `CcdCookedData`: na primeira abertura de cache de cada processo do player, apaga `.shaders` (e sobras `.tmp` e
  `.warming`) sem modificação há 60 dias; se o restante passar de 2 GB, apaga os mais antigos até caber.
- Preserva o cache do jogo atual e o `editor.shaders` (que tem limite próprio). Um cache apagado é refeito pelo
  aquecimento na próxima abertura daquele jogo.
- Testado no Windows com `LOCALAPPDATA` apontando para uma pasta falsa. Linux não testado.

## 2026-12-04 — Coordenada de textura "Interior" (interior mapping)

- Traduções (pt_BR, es, ru) da coordenada Interior, do Bake Room e dos avisos do impostor, em `range_web/translations_interior.py`; es/ru pedem revisão nativa.
- Correção: material de nós (PBR) com instancing não recebia a luz das lâmpadas, o que escurecia também os impostores PBR. Num desenho instanciado, as lâmpadas são escolhidas pela camada da primeira instância (como no batching).
- *Textura → Mapping → Coordinates → Interior*: uma foto de cômodo em perspectiva frontal vira um quarto falso por tile de UV
  (3D View e jogo). Controles: Room Depth, Back Wall Size, Dark Rooms, Random Mirror e atlas de fotos; Scale N = N cômodos.
- Base da sala por derivadas de posição e UV (sem tangentes); mipmap pela reprojeção dos pixels vizinhos.
- `MTex` ganhou `interior_*` (mudança de DNA: build limpo). `TEXCO_INTERIOR` reaproveita o bit do antigo Sticky;
  arquivos antigos são convertidos para UV em `versioning_range.c`.
- Testes: `jogo_interior_coordenada.py` (de frente repete a foto; plano girado e esticado; grade contra traçado de raio) e
  `editor_interior_coordenada.py`. Web testada em 2026-12-05 (Chrome): coordenada, impostor clássico e PBR sem luz iguais ao Windows. Android não testado.
- Web: material PBR iluminado com 5 ou mais imagens não linkava (16 texturas por shader). Com menos de 32 unidades, o laço de luz agora só declara os mapas de sombra colorida e o atlas IES quando o arquivo os usa (`NO_SHADOW_COLOR`, `NO_LAMP_IES`): passam a caber 9 imagens (8 com IES). Com sombra colorida continua em 4. Uma lâmpada IES que só chegue por `LibLoad` depois dos materiais compilados não aplica o perfil neles. PC não muda. Testado no Chrome.
- Camadas de móveis e cortinas: outro slot Interior com *Layer Depth* > 0 vira um cartão com alpha nessa fração da
  profundidade (imagem = vista de frente da seção do cômodo; piso na borda de baixo). Segue o slot do cômodo anterior
  (UV, grade, profundidade, luzes, espelho); ordem na lista: da mais funda à mais próxima. Atlas próprio (mesma
  contagem = mesmo sorteio do cômodo).
- Impostor de Caixa com janelas Interior: o *Bake Box Impostor* detecta o material com Interior e o card traça o mesmo
  cômodo (paralaxe, até 2 camadas, atlas, luz apagada, espelho com o mesmo sorteio) com `box_impostor_interior.glsl` +
  `anastacio_impostor_interior.py`. Só no modo Box, um material Interior por objeto, janelas alinhadas à face (UV girada
  ou torta fica de fora, com aviso). Camadas misturam em Mix 1.0.
  Nós GLSL: até 6 imagens (era 4) e `img_<nome>_grad(uv, dx, dy)`. Teste `jogo_interior_impostor.py`.
- *Object → Game → Interior Room → Bake Room* (`anastacio_interior_bake.py`): seleciona o cômodo 3D e assa a foto em
  perspectiva e os cartões *Furniture*/*Curtain* (propriedade `interior_bake_layer`). A janela é criada
  pronta ao lado do cômodo (assar com ela selecionada a atualiza).
  *Material*: *Classic* (slots Interior), *PBR* (nó `interior_room.glsl` → Emission; liga *PBR Shading Nodes*) ou o da
  cena. O cômodo é visto de frente (+Y). Teste `jogo_interior_assar.py`: cômodo real x janela, 0 pixels fora nos 2 modos.
  O Impostor de Caixa reconhece a janela PBR: lê o nó `interior_room.glsl` (imagens, valores e UV, direta ou por um
  Mapping sem rotação); com outra coisa ligada na UV a janela não entra. Com janelas, o card ilumina só a parede
  (sombreamento do primeiro material sem janela); o cômodo fica com a luz da foto, como no prédio (PBR, ou clássico com
  janela *Shadeless*). A cor da parede avança sobre as janelas no atlas, sem franja clara.
- Limites: slots Interior não fazem normal map; fotos do atlas se misturam nos mipmaps distantes.

## 2026-12-04: impostores (Flat e Box) com material PBR

- O bake saía vazio com material PBR (o Blender Internal não desenha esses nós). `anastacio_impostor_pbr.py`
  troca o material por um clássico sem luz só durante o bake (cor base, textura, recorte por alpha).
- Com PBR Shading Nodes ligado e origem PBR, o quad já nasce com material PBR (metallic, roughness e specular
  da origem). O re-bake reaproveita o material em vez de criar outro.
- Box Impostor em cena PBR: o card saía branco; agora nasce com Principled (cor e normal do atlas).
- Testado no jogo: cubo (Flat e Box) e Suzanne no modo Volume com sol, iguais ao objeto real.
- Limite: no Box Impostor, normal map feito só por nós PBR ainda não é assado.

## 2026-12-04: controlador arcade de veículos ganha drift, boost e estabilização

- `AnastacioVehicleArcade`: roll influence por velocidade, drift com mini-turbo, boost, downforce, estabilização no ar,
  correção de deslize e assistência de giro. Tudo desligado por padrão.
- API nova: `set_boost()`, `set_commands(..., boost=)`, `reset_assists()`; propriedades `arcade_drifting` e `arcade_boost`.
- Testado no editor em background e no player `--server` (força e torque). Sem avaliação de dirigibilidade.

## 2026-12-04: imgui.ini só ao lado do executável

- O jogo deixava um segundo `imgui.ini` na pasta de trabalho. Testado no player Windows.

## 2026-12-04: sombra Variance acompanha a tessellation na 3D View

- Substitui o limite anotado em 2026-12-03 (sombra Variance lisa na viewport).
- Testado na 3D View (Material e Textured, lâmpada Sun, RX 6800M), inclusive slot misto e Edit Mode (liso); cubo sem
  tessellation com 0 pixels de diferença. Não testado: Spot, CSM, material transparente e modificadores.
- Seguem sem relevo: curvas, texto, metaball e superfícies.

## 2026-12-04: relevo da tessellation acompanha dent, soft body, destruição e edição de vértices

- `dent()`, soft body, decalques/arrasto da destruição e edição de posição por `KX_VertexProxy` passam a atualizar a
  direção do deslocamento. `setNormal` não muda o relevo: a direção vem da geometria.
- Testado no player desktop: `resetDent()` volta com 0 pixels de diferença; `KX_MeshBuilder.finish()` sem regressão;
  plano girado por `setXYZ` com 3 pixels de diferença; soft body conferido só visualmente.
- Não testado: quinas duras no dent e decalques/arrasto. Na edição por vértice o recálculo é por material e pode abrir
  fresta na fronteira entre dois materiais.
- Web: a tessellation não existe no navegador; material tessellado é ignorado sem erro (0 pixels de diferença).
  Reinício na Web passou no Chrome headless do PC.

## 2026-12-03: Material Atlas mostra as opções que impedem o Bake

- O painel lista cada opção diferente (ex.: Backface Culling), quais materiais têm cada valor e botões para igualar.
- Testado em segundo plano; visual ainda não conferido.

## 2026-12-03: tessellation em face Flat não mostra mais as facetas na luz

- A iluminação usa a normal suave em cada canto que fica a menos de ~37° da face; quinas duras (cubo) continuam.
- Vale também para arestas marcadas como duras ou normais personalizadas abaixo desse ângulo: com tessellation elas
  podem ficar suavizadas. Perto do limite, duas faces vizinhas podem mostrar uma emenda de luz.
- Testado no player desktop (RX 6800M): só a esfera Flat mudou; cubo Flat e malhas Smooth, 0 pixels de diferença.
  Conferido na 3D View (Material e Textured); o player Web compila (não executado no navegador).

## 2026-12-03: tessellation de material na 3D View

- Modos Material e Textured mostram o relevo e a sombra comum acompanha. Edit Mode fica liso.
- Novo ajuste `SpaceView3D.show_tessellation` (painel Shading, ligado por padrão).
- cdDM e Subsurf alimentam `atttessdir`; draws trocam triângulos por patches. O editor passa a compilar sempre
  os estágios de tessellation.
- A viewport informa a própria câmera para o nível por distância (antes ficava na origem e, depois do `P`, na câmera
  do jogo). Testado: depois de dois `P` a imagem volta idêntica.
- Limites: sombra Variance fica lisa na viewport; curvas/texto/metaball/superfícies com material tessellado ficam sem
  relevo e, no editor, com iluminação simples; render OpenGL offscreen não atualiza a câmera; Subsurf em Edit Mode
  "on cage" com material tessellado mostra faces ocultas.

## 2026-12-03: material GPU Skinning em objeto sem armature volta a aparecer

- A malha sem dados de osso ligava os atributos num deslocamento indefinido do buffer e ficava invisível. Agora os
  atributos ficam desligados e o shader lê o padrão (peso total num osso identidade). Testado no player desktop.

## 2026-12-03: altura da tessellation segue a escala; reinício restaura o ajuste

- A altura do relevo passa a ser em unidades do objeto: objeto ou instância com escala 0,5 tem metade do relevo
  (antes a altura era fixa no espaço da câmera). Em escala não uniforme vale a espessura ao longo da normal.
- `setGLSLMaterialSetting("tessellation", False)` não persiste mais depois de `restartGame()`/`startGame()`.
- Testado no player desktop (diferença de pixels); O player Web compila (não executado no navegador).

## 2026-12-03: tessellation acompanha deformação e malhas de runtime

- Skinning e shape keys em CPU recalculam a direção do deslocamento (`BL_MeshDeformer::ComputeTessDirs`); antes o
  relevo ficava na direção da pose de repouso.
- `KX_Mesh.transform()` transforma essa direção (inversa transposta).
- `KX_MeshBuilder` cria o atributo em slots de triângulos com material tessellado e calcula a direção suave por
  posição no `finish()`; arestas duras não abrem mais.
- Instancing com escala não uniforme usa a inversa transposta no vertex shader.
- Testado no player desktop (RX 6800M) por comparação de pixels. Soft body, dent, destruição e edição por
  `KX_VertexProxy` continuam com a direção antiga.

## 2026-12-03: tessellation com normal recalculada e sombra Variance

- A normal passa a seguir o relevo: o estágio de avaliação inclina a normal de iluminação pelo gradiente da altura
  (diferenças centrais em UV, levadas ao plano do triângulo) e reortogonaliza as tangentes, mantendo o normal map.
  O passo é o mesmo em todos os patches (`0.25 / nível` em UV, mínimo 1 texel). A geometria não muda.
- Sombra Variance (VSM): material tessellado opaco sai do shader de override (`RAS_MaterialBucket::BindNode`) e o
  próprio fragment shader grava os momentos (`unftessvsm`); a sombra segue o relevo.
- Testado em cena de dois cubos (com e sem normal map, sombra simples e VSM) e no demo da Range 1.8, RX 6800M.
- Limites: normal map gerado da mesma altura soma o relevo duas vezes; em malha curva ou com UV distorcida o relevo
  pode mostrar facetas por triângulo; costuras de UV podem mudar o tom; a variação da direção de deslocamento dentro do
  triângulo é ignorada na normal; material com alpha blend mantém a sombra VSM da malha original. Não testados:
  instancing, batching, skinning, CSM com VSM, custo de GPU e outras placas.
- Substitui os dois primeiros limites da entrada de compatibilidade abaixo.

## 2026-12-03: compatibilidade com chamadas Python da Range 1.8

- O demo de recursos da Range 1.8 parava em três chamadas dos botões (tecla E). Agora existem:
  `render.setDepthPrepass(ligado)` (todas as cenas em execução); `filterManager.changeGlobalIlluminationValues(ligado, lod, precision)`
  liga/desliga o SSGI da cena (`lod` e `precision` ignorados; sem Native SSGI só avisa);
  `render.setGLSLMaterialSetting("tessellation", x)` liga/desliga a tessellation dos materiais (abaixo).
- Tessellation de material (GL 4.0, player e jogo com `P`; a viewport não): painel Material > Game > Tessellation e
  influência "Tess. Height" na textura; campos `Material.game_settings.tessellation_level/distance` e
  `use_map_tessellation_height` (os mesmos da Range 1.8). Deslocamento pela normal suave do vértice (sem frestas em
  arestas duras); nível por distância à câmera principal em todos os passes; sombra simples/PCF e Depth Prepass
  seguem o relevo. Testado numa cena de cubo com sombra e no demo (`MACliff`), RX 6800M.
- Limites: sombra Variance (VSM) usa a malha original; a iluminação não recalcula a normal (use normal map);
  costuras de UV podem abrir; não combina com vertex/geometry nodes, pelos nem outline; física usa a malha original;
  sem Web/Android (aviso no painel e no relatório). Não testados: custo de GPU, outras placas, rochas LOD e terreno
  do demo em separado, skinning, instancing e batching com tessellation.

## 2026-12-03: Web reinicia e troca de jogo sem congelar

- `restartGame()`, `startGame()` e o atuador Game congelavam o pacote Web (e o APK): o laço do navegador era
  cancelado e o `do ... while` do player nunca continuava. Agora o próprio quadro encerra o jogo e carrega o
  próximo; o `globalDict` sobrevive. Arquivo fora do pacote avisa a página (`onRangeQuit`).
- Encerrar o jogo na Web quebrava em `glClearDepth` (não existe em GLES): usa `glClearDepthf`.
- O runtime Web da `main` não linkava: faltavam dois stubs do file browser (Asset Browser, e3aad37d7).
- Testes (Chrome headless): `tools/web/verify-restart.cjs` com as cenas de `tools/create_web_restart_scene.py`;
  30 reinícios seguidos com cena com luz, física e som, memória estável em 40 MB. Player Windows: mesma
  sequência em 8 execuções (uma anterior teve uma carga extra de A, não reproduzida).
- Não testado: celular/APK, jogo real, troca com loop principal em Python.

## 2026-12-03 - AA 16x não dá mais tela preta em placas AMD

- `GPU_renderbuffer_create` limita as amostras a `GL_MAX_SAMPLES`. Pedir 16 numa placa que vai até 8 deixava o buffer sem memória e o jogo preto (item #22 da comparação com a Range 1.8).
- Teste: `tools/debug/cenas/criar_cena_amd_x16.py` (AA 4/8/16 x HDR none/half/full, filtro anisotrópico 16x, player invisível). RX 6800M: antes os três casos de 16x pretos; depois os nove com imagem, 16x igual a 8x, também após recriar os buffers com `setRenderScale`.
- Não testado: outras GPUs, Web.

## 2026-12-03: réplicas herdam callbacks de colisão e parâmetros de veículo (OBJ-04/05)

- A cópia criada por `addObject` ou dupligroup recebe sua própria lista `collisionCallbacks`, já registrada
  na física: antes a lista era compartilhada e não disparava na réplica. Mexer na lista de uma cópia não
  afeta o original.
- Torque, RPM, relações e tipo de câmbio e o nome do volante passam para a réplica (o veículo físico não é
  copiado). `getVehicleSteeringWheel()` procura primeiro entre os filhos do próprio objeto.

## 2026-12-03: objetos destruídos durante um Animation Event

- Um callback de Animation Event que destruía objetos na hora (`endObject()` seguido de
  `scene.stop_cutscene()`) derrubava o jogo quando havia outros eventos na fila no mesmo frame. Dentro
  desses callbacks a remoção agora espera o fim do próximo passo de lógica, como no `endObject()`.

## 2026-12-03: Steering Actuator depois de `LibLoad`

- O Steering Actuator de um objeto carregado por `LibLoad` continuava usando a simulação de obstáculos da
  cena temporária, já destruída: não desviava dos obstáculos e lia memória liberada. Agora usa a simulação
  da cena de destino, e os obstáculos e paredes de navmesh carregados entram nela.
- Navmesh dinâmica conferida após `LibLoad`/`LibFree` no player, sem necessidade de correção.

## 2026-12-03: chão das partículas removido e `LibFree` com LOD (OBJ-06/07)

- Remover o objeto usado como chão das partículas não deixa mais o emissor lendo um objeto destruído; o
  chão fica na última altura e `particles.collisionHeight` volta a aceitar o valor do script.
- `LibFree` remove o `lodManager` de objetos cujos níveis usam malhas ou materiais da biblioteca liberada,
  mesmo quando o nível não é o exibido. Antes o manager continuava apontando para malhas destruídas.

## 2026-12-03: `worldTransform` e `localTransform` atualizam na hora

- Depois de atribuir a matriz inteira, `worldPosition`, `worldOrientation` e `worldScale` do objeto e dos
  filhos já mostram o novo valor no mesmo frame, como nos setters separados. Antes mostravam o antigo.

## 2026-12-03: proxy de partículas depois da remoção do objeto

- `obj.particles` guardado por um script não acessa mais memória liberada depois que o objeto sai da cena:
  atributos e `burst()` lançam `SystemError`.
- Uma view guardada de `obj.cullingBox.min`/`max` também lança erro depois da remoção do objeto.
- `obj.cullingBox` não deixa mais uma referência extra no objeto a cada leitura.
- Detalhes em [revisao-kx-gameobject-python.md](revisao-kx-gameobject-python.md).

## 2026-12-03: textos da barra em português e merge do LibLoad conferido

- "  Record  " (com os espaços do layout) ganhou tradução; "Cook" e "Play" da 3D View, desenhados em C,
  passam pela tradução. "Play" usa o contexto "Game" para virar "Jogar" sem mudar o "Play" de animação.
  Conferido por print em pt_BR e inglês; es e ru sem conferência. "Standalone" e "Rec Play" ficam como nomes.
- SCN-06: culling de atividade após `LibLoad` conferido no player (`criar_cena_merge_atividade.py`).
- Roadmap: SG/CLK constavam como abertos, mas foram corrigidos em outubro.

## 2026-12-03: correções da revisão de KX_Scene e teste de tema antigo

- Callbacks (`EXP_RunPythonCallBackList`) rodam sobre uma cópia da lista: limpar ou trocar a lista dentro de um
  callback não derruba mais o jogo. Vale também para os callbacks de colisão e outros que usam o mesmo executor.
- `scene.explode(ignore=...)` repassa a exceção da sequência em vez de fechar o processo.
- `scene.gravity` não é mais anulada quando não há terremoto; trocada durante o efeito, vira o novo repouso.
- Renomear um template inativo atualiza a busca de `addObject`.
- Referências liberadas nos callbacks de desenho/remoção e na edição de propriedade pelo ImGui; o merge de cenas
  leva os registros de culling de atividade, obstáculos e navmesh dinâmica (esses três só compilados).
- `LibLoad` libera o buffer quando `scene` é inválida e lê `load_scripts` como inteiro com sinal; erros de
  `lookAt` citam `lookAt`.
- Paridade Range 1.8, #23: temas e `userpref.blend` de 2.67 a 4.3 salvam e recarregam sem crash (em background).

## 2026-12-03 — Traduções dos textos de outubro a dezembro e textos fixos em português

`range_web/translations_recent.py` (pt_BR, es, ru) cobre o que as auditorias `i18n_audit`/`i18n_scan_*` acharam
desde 01/10; sobram nomes próprios, atalhos e tamanhos. `anastacio_sound_record.py` e mensagens soltas
(motion record, Logic to Python, Logic Tree, UI Tree) passaram do português fixo para o inglês com `tip_()`.
Mapas de código realinhados. es/ru pedem revisão nativa. Falta conferir com janela.

## 2026-12-03 — Avisos de Web/Android no editor

- Ao ligar SSGI, Ambient Occlusion, TAA, DOF, nuvens volumétricas, Light Probe Volume ou a tela de carregamento, o painel mostra uma linha dizendo o que muda na Web e no Android.
- O relatório de exportação Web lista os mesmos itens (`WEB-LIMIT-001`), mais `bgl_PreviousTexture` nos textos. Tabela única em `range_web/platform_limits.py`: recurso novo que não roda nessas plataformas entra lá.
- Auditados depois: vídeo (Video Player, `VideoFFmpeg`: não toca, o build Web não tem FFmpeg), Steam (indisponível) e Planar Reflection (captura em 8 bits; só no relatório) entraram na tabela. O compositor do jogo não tem ramo Web no código: sem aviso, e sem teste visual.

## 2026-12-03 — Tela "Please Wait / Loading scene..." no início do jogo

- O player standalone mostra "Please Wait" com barra de progresso enquanto converte a cena inicial (objetos, texturas, shaders), no lugar da janela vazia. Textos em en, pt, es e ru.
- Ligada por padrão; desliga em Render > System > Loading Screen (`ae_loading_screen`) ou com `-g loading_screen = 0`.
- Não aparece no player embutido do editor, no Web, em `--server` nem no cozimento/aquecimento de shaders.
- Limite: a janela não processa eventos durante a conversão (como antes).

## 2026-12-03 — Trocar o script de um Python Component

- Operador `logic.python_component_change_script` (botão no painel de componentes e no FlowMenu) aponta o componente para outro `modulo.Classe` sem removê-lo; propriedades de mesmo nome e tipo mantêm o valor. Se o script não carregar, os nomes antigos voltam. O `on_attach` do script novo não sobrescreve os valores mantidos (campos Object/Scene vazios ele ainda preenche).
- Correções: `python_component_reload` com índice inválido não acessa mais ponteiro nulo; classe sem `args` deixa de manter os campos antigos. Testado em background (troca, módulo/classe inexistente, erro de sintaxe, classe sem `args`) e o botão no painel; undo não testado.

## 2026-12-02 — Color Grading no Post Processing

- A caixa "Tonemap" passou a se chamar "Color Grading": Saturation, Temperature, Contrast, Gain, Grading Gamma, Vibrance, Lift e tints de sombra, meio-tom e luz, aplicados depois da curva de tonemap (viewport e jogo). Novo tipo "None": só o grading.
- Valores neutros mantêm a imagem igual; arquivos antigos recebem os neutros ao abrir.
- Teste: `casos/jogo_color_grading_painel.py`.

## 2026-12-02 — Céu atmosférico nos objetos, highlight em roughness 0 e DDS BC5U

- Luz ambiente do céu atmosférico: abaixo do horizonte não bate mais no "chão" (linha dura e parte de baixo escura em materiais foscos); amostra o horizonte e escurece até o nadir. Reflexos quase espelho mantêm o horizonte nítido. O céu visível não muda. Vale também para arquivos existentes.
- Phong, CookTorr e Blinn: o highlight da lâmpada some quando o roughness é ~0 (transição até 0,05), em vez de virar um ponto branco.
- DDS `BC5U` (dados em dois canais, ex. AO/rough/metal) passa a carregar como ATI2, sem a flag de normal map.

## 2026-12-02 — Auto Static Batch: fechar a cena não trava mais

- Fechar a cena (ou trocar de cena) com milhares de objetos em lote levava minutos: cada objeto destruído saía do lote deslocando os vértices dos que sobravam (custo quadrático, 97% do tempo em `RAS_BatchDisplayArray::Split`). O lote agora é desfeito de uma vez antes de destruir os objetos; o `LibFree` faz o mesmo com os lotes automáticos. Execução completa do teste (carga + 10 s + fechamento): 2 mil árvores de ~26 s para ~14 s; 10 mil de mais de 300 s para ~15 s.
- O array de vértices fundido do lote não era liberado (vazamento a cada cena destruída).
- Contadores `short` do lote viraram `int` (estouravam acima de 32.767 objetos) e os laços de lista do `KX_BatchGroup` em Python não usam mais `unsigned short`.
- Continua como antes: destruir ou mover muitos objetos em lote um a um durante o jogo tem o mesmo custo quadrático.

## 2026-12-02 — Custo por objeto em cenas grandes

- Interpolação de render: o estado anterior fica no próprio `KX_GameObject` (com carimbo), sem `unordered_map` realocado por objeto; objeto parado sai antes de qualquer cópia.
- Force fields: lista em cache na cena, refeita quando a lista de objetos muda. Trocar `forcefield`/`PFIELD_GAME` de um objeto já na cena durante o jogo não é detectado.
- Protótipo de tessellation: o nome da propriedade não aloca mais uma `std::string` por objeto por câmera.
- 10 mil árvores com instancing (`tools/debug/cenas/criar_cena_floresta.py`, perfil com `tools/debug/amostrar_pilha.py`): folga do frame de ~1,2 para ~6 ms. Sem instancing (20 mil draws) o frame ficou igual, ~29 ms.

## 2026-12-02 — Draw Call Debugger

- Caixa "Draw Call Debugger" no HUD (FPS Counter / Profile): janela com slider "Draw up to", o último draw sob o limite e os 5 mais caros na GPU (objeto, material, tipo, triângulos, cena/câmera).
- Python: `logic.setDrawDebugger(enabled, limit=-1)` e `logic.getDrawCalls()`.
- Só o passe principal texturizado (sombras, reflexos e render-to-texture intactos). O depth pre-pass fica desligado enquanto o debugger está ligado. Texto conta como um draw; sem tempos no Web ou sem `ARB_timer_query`.
- Teste: `casos/jogo_draw_debugger.py`.

## 2026-12-02 — Tessellation: shaders TCS/TES do protótipo (etapas 2-3)

- Novos `gpu_shader_tess_proto.{vert,tesc,tese,frag}.glsl` (GLSL 400; TCS com `tess_level`, TES com interpolação + deslocamento senoidal `tess_amp` + `tess_mvp`). Ainda não registrados no CMake do gpu; não entram no Web.
- NO-GO para produção: só protótipo.

## 2026-12-02 — Tessellation: detecção (protótipo, etapa 1)

- `GPU_tessellation_supported()` (GL 4.0 / `ARB_tessellation_shader`; falso no Web) e `getRenderStats()['tessellationSupported']`. Caso `jogo_tessellation_suporte` (RX 6800M: 1).
- Ainda sem shader de tessellation; continua NO-GO para produção, só protótipo.

## 2026-12-02 — Async Conversion por objeto: NO-GO (medição no RolimaRacer)

- Log `[Load]` ao carregar com `addScene` síncrono: Pista_4 converte em 252 ms (objetos 57 ms, malhas 67 ms), Pista_Prologo (1560 objetos) em 288 ms (objetos 88 ms), Pista_5 em 318 ms. Já as texturas somam 574 ms (Pista_4) a 1235 ms (Prólogo) e os shaders 118 a 1014 ms.
- A conversão inteira é ~15-20% da abertura e a parte adiável (objetos folha) é só uma fração dela (≤90 ms), muito abaixo do corte de 15%. Texturas e shaders é que pesam; o carregamento assíncrono existente já cobre essa parte.
- Decisão: Async Conversion por objeto (#16) fica fora do plano.

## 2026-12-02 — Medição do Texture Array (9a)

- Caso `jogo_texture_array_medir`: plano de 40 m com mistura de 4 materiais de chão, 4 imagens separadas × `image_array(4)` e `image_array(8)`. Imagem final idêntica nos dois modos.
- Tempo (vsync 60 fps, GPU folgada): MainRender 0,13 ms (array 4), 0,14 ms (array 8) e 0,15 ms (4 separadas). Ganho de desempenho não mensurável nesta cena; o ganho real é passar do limite de 4 imagens por nó GLSL (array 8 custa o mesmo que 4).
- Consequência para o 9b: o array não justifica quadtree por desempenho sozinho; vale como remoção do limite de samplers.

## 2026-12-02 — Texture Array no GLSL Script (9a, etapa 2)

`// @param nome: image_array(N)` no cabeçalho de um nó GLSL: uma Image com N tiles empilhados na vertical (camada 0 = tile de baixo) vira `sampler2DArray`, lida por `img_<nome>(uv, camada)`. Sem suporte a arrays (ou imagem que não divide) cai em um sampler 2D com a mesma tira (bordas dos tiles podem vazar um pouco com filtro). Novo tipo `GPU_TEX2DARRAY`, `GPU_image_array()` e `GPU_texture_array_from_image()`; sem mudança de DNA. `triplanar_<nome>` não existe para arrays. A cor é lida crua, como `img_<nome>`. Caso `jogo_texture_array.py` (4 faixas lidas das 4 camadas, conferidas no print). Falta a medição com 8+ materiais de chão para decidir o 9b.

## 2026-12-02 — Texture Array: base na camada de GPU (9a, etapa 1)

`GPU_texture_create_2D_array` (RGBA8, mipmap opcional, repeat), `GPU_texture_array_support()` (GL 3.0, EXT_texture_array ou WebGL2) e `GPU_max_texture_array_layers()`. Retorna NULL sem suporte, para o fallback de samplers 2D separados. Compila, mas ainda não tem consumidor (nó/material/shader) nem medição: o GLSL 1.20 do gerador não tem `sampler2DArray`.

## 2026-12-02 — Grass: correção de visibilidade e LOD por célula

- Correção: as células saíam com `hide_render`, que no jogo as deixa invisíveis; a grama nunca era desenhada e o teste passava só com o chão. Agora o teste esconde o chão e exige células desenhadas.
- "Fade Distance" só zera o vento da grama além da distância (não a tira do desenho).
- `lod_distance` (padrão 0 = sem LOD): níveis de LOD nativos por célula (malha cheia, 1 de 3 lâminas, invisível além de Fade Distance). A histerese por nível é 0 de propósito: ela é % da distância do nível e empurrava a troca de 102 m para 112 m (achado com revisão do Codex). Caso `jogo_grass_lod.py`: 16 draws sem LOD, 12 com.

## 2026-12-02 — Grass estático (object.grass_build)

Operador de editor que espalha grama sobre a malha ativa em células (padrão 16 m), uma malha fundida por célula, com o material de foliage em modo grama e "Stop Beyond Distance". Sem instancing (GL 2.1/WebGL2). Limitações: usa a malha base (sem modificadores) e triangula faces côncavas em leque. Caso: `jogo_grass.py`.

## 2026-12-02 — Draw calls por passe
- GPU por passe: `KX_Scene::RenderBuckets` marca estágios `pass.main/shadow/renderer/collision/other` no profiler (`RANGE_PROFILE`), só com o profiler ligado. Compila e não regride `jogo_draw_passes`; a leitura no log ainda não foi confirmada (o jogo do controle não gravou o arquivo).

- `RAS_Rasterizer::SetCurrentPass/GetLastPassDrawCalls`: cada draw call vai para o passe (principal, sombra, refletor, colisão, outros) definido em `RAS_BucketManager::Renderbuckets`. HUD (FPS Counter e Debug Mode) e `getRenderStats()` (`drawCallsMain/Shadow/Renderer/Collision/Other`). Teste: `jogo_draw_passes`. Primeiro passo do Draw Call Debugger.

## 2026-12-02 — CCD por objeto na UI (Physics > Continuous Collision)

- Propriedades `ae_ccd_motion_threshold` e `ae_ccd_swept_radius` no objeto (ID properties, sem DNA), caixa no painel Physics dos corpos Dynamic/Rigid Body. 0 = desligado.
- `BL_CreatePhysicsObjectNew` aplica os valores via `setCcdMotionThreshold`/`setCcdSweptSphereRadius` ao converter.
- Teste `jogo_ccd`: bola a 150 m/s contra parede de 2 cm atravessa sem CCD e quica com CCD. Escopo por objeto (a Range usa global); sem teste de CCD aplicado em objeto instanciado/duplicado em runtime.

## 2026-12-02 — Material Profile Simple (Material > Game > Simple Profile)

- `use_simple_profile` (`MA_SIMPLE_PROFILE`, bit 256 de `shade_flag`; mudança só de macro no DNA). Contrato do Simple: sem PCSS e sem
  sol em cascata no loop do Principled, sem Probe Volume por pixel (fica o SH9 por objeto) e sem SSS legado. Colored shadow não mudou.
- Teste `casos/jogo_perfil_simples.py`: esfera com SSS forte, Standard x Simple desenham diferente e o jogo roda. Ganho de GPU/ms, nº de
  variantes e tamanho do `.cooked` NÃO medidos.

## 2026-12-02 — Interior Mapping como nó GLSL (preset)

- `presets/glsl_nodes/interior_mapping.glsl` (categoria Images, `@surface`): janelas de fachada mostram quartos por raio, sem
  geometria nem UV. Grade de quartos nos eixos do objeto (`room_w`, `room_h`, `room_depth`, deslocamento), eixo da normal dominante
  = profundidade, Z (ou Y) = para cima; atlas 2x2 (fundo, parede lateral, piso, teto); por quarto sorteia espelhar e apagar
  (`variation`, `dark_rooms`). Não precisou de tangente nem de mudança no motor (era o risco do plano).
- Teste: `casos/jogo_interior_mapping.py` (plano de fachada, atlas com 4 cores, jogo em segundo plano, 2 câmeras): as 4 faces aparecem
  e a imagem lê como cubo de quarto. Limites: fachada plana alinhada aos eixos do objeto; sem mistura com mascara de vidro pronta.

## 2026-12-02 — Color Grading: 3 presets na faixa de efeitos do compositor

- `node_effects.py`: Grade Warm, Grade Cool e Grade Desaturated (aba Color). Cada um monta Color Balance (Lift/Gamma/Gain) +
  Hue/Saturation + Brightness/Contrast num Frame antes do Composite; só nós que o compositor do jogo já lê (sem matemática nova).
  Sem miniatura (cai no botão de texto); temperatura/vibrance não existem como nó.
- Teste: `casos/editor_color_grading.py` (3 presets criados e ligados ao Composite). Visual no jogo não conferido.

## 2026-12-02 — Ctrl ao abrir um arquivo não grava no histórico de recentes

- Com Ctrl apertado em Open, Open Recent ou no splash, `wm_open_mainfile_exec` liga uma flag de uso único e `WM_file_read`
  pula `wm_history_file_update` (lista, `recent-files.txt` e recentes do sistema). Windows e Linux. Salvar não muda.
- Teste com cliques reais no controle (`casos/editor_abrir_ctrl_sem_historico.py`): com Ctrl a lista fica `[b, c]`; sem Ctrl vira
  `[c, b]`. `controle.abrir` ganhou `recentes=`. Splash e seletor de arquivo (Ctrl+O) não testados com clique.

## 2026-12-02 — Pasta de configuração própria no Windows (não mistura com a Range)

- Quem usa Anastacio Engine e Range (inclusive a 1.8) via as duas lerem e gravarem o mesmo `%APPDATA%\RangeEngine\Blender.79`
  (`userpref.blend`, `startup.blend`, recentes, addons ligados). `GHOST_SystemPathsWin32.cpp::getUserDir` agora usa
  `%APPDATA%\AnastacioEngine\Blender\<versão>`.
- Migração: se a pasta nova não existe e a antiga existe, a antiga é copiada uma vez (`SHFileOperationW`, silencioso; cópia
  incompleta é removida para tentar de novo). A antiga não é alterada. `BLENDER_USER_CONFIG` continua tendo prioridade.
- `range_ui_runtime._saved_microphone` usa `bpy.utils.user_resource('CONFIG')` em vez do caminho fixo.
- Testado sem janela (`-b`): pasta criada com os 13 itens, `Read prefs` aponta para a nova, antiga intacta. Sem teste com janela.
  `getSystemDir` (ProgramData) não mudou.
- Linux (mesmo dia): `GHOST_SystemPathsUnix.cpp` usa `$XDG_CONFIG_HOME` ou `~/.config` + `anastacio-engine/<versão>` e copia
  `range/<versão>` uma vez (cópia em `<nova>.migrando` + `rename`, links simbólicos ignorados, antiga intacta). Testado no WSL
  (g++ 15, `-fsyntax-only` no arquivo real + harness com as mesmas funções: copia, não sobrescreve, instalação nova não cria
  pasta). Sem teste do editor Linux completo.

## 2026-12-01 — Depth Pre-Pass opt-in (Scene > LoD > Depth Pre-Pass)

- Opção `use_depth_prepass` (`SCE_DEPTH_PREPASS`, bit 4 de `gm.lodflag`), desligada por padrão. Em `RAS_BucketManager::Renderbuckets`
  (`RAS_TEXTURED`) os buckets sólidos (normal e instancing) são desenhados antes do passe de cor só com profundidade
  (color mask off, mesmo shader do material, o passe de cor segue com LEQUAL); fragmentos escondidos não rodam o shader
  de iluminação. Sombras, `RAS_RENDERER` (reflexo/probes) e alpha suave não mudam; snapshots de depth/cor ficam depois do passe de cor.
- Materiais Clip e Alpha-to-Coverage (novo `RAS_CUTOUT`, `IsCutout()`) ficam fora: o `discard` impede o early-Z e o
  shader rodaria inteiro duas vezes.
- Medido em `tools/debug/cenas/criar_cena_depth_prepass.py` (grama, 4.524 lâminas em 12 camadas, 1080p, Sun com CSM,
  GPU `render.cameras`): opaco 11,5 → 8,4–8,9 ms (-25%); Alpha Clip 26,0–26,3 → 20,7–21,6 ms (-20%, só 2 janelas por
  rodada). Sem a exclusão o Alpha Clip ia de 26 para 43,4 ms (+63%). Só nesta cena; falta jogo real, GPU skinning, instancing
  real, Static Batch, geometry shaders, TAA e A2C.
- Revisão do Codex: sem bug bloqueante. Notas: o pre-pass também roda em câmeras de textura (`ImageRender`, `RAS_TEXTURED`) quando
  a opção está ligada; `SetColorMask(true...)` ao final assume a máscara cheia (ninguém mais a altera). Próximos: shader mínimo
  de alfa para Clip, `invariant gl_Position`/EQUAL, modo automático.

## 2026-11-29 — Fogo volumétrico mais vivo e sem branco perto de lâmpadas

- `gpu_shader_vfog_lib.glsl`: emissão da pluma de fogo 0,07 → 0,25 (núcleo amarelo, bordas laranja); lâmpadas
  iluminam a pluma até 90% menos conforme `fog_fire`; o corpo da chama esconde o fundo na proporção do brilho, para
  chão claro não somar em branco. Qualidade Low sem mudança; explosões volumétricas não testadas.

## 2026-11-29 — Névoa volumétrica, CSM, SSGI e Export to Desktop conferidos

- Sem mudança na engine. Prints no player (névoa volumétrica, sombra de CSM no Principled, SSGI) e no editor em
  português (brick Property, primeira página do Export to Desktop).

## 2026-11-29 — Camera FX, cutscene, destruição e GPU-001 conferidos

- Sem mudança de código. No player: filtros do Camera FX, cutscene de diálogo (avançar e Tab voltam à CamJogo),
  demo de destruição (parede quebra, barris explodem) e ColorRamp com as cores certas (fecha GPU-001).
- Registrado em `node-material-support.md`: no jogo, `Generated` é a posição local crua (herdado).

## 2026-11-29 — Teste de deformação por impacto volta a rodar; mais verificações

- `tools/create_dent_test.py`: o script embutido não compilava (`\n` virava quebra de linha dentro da string). No
  player: `plateA=0.2105 plateB=0.5 dentPy=True dents=1`, amassados conferidos por print (a
  colisão após o `dent()` por Python não é medida).
- Conferidos por print, sem mudança de código: receitas de material em PBR e legado (o Glass PBR refrata o que
  está atrás); World Status presente num File > New; aba World Sound; Logic Tree (cores por tipo, Active, painel N).

## 2026-11-29 — Zoom in por script não derruba o editor; verificações de nós e painéis

- `view2d.zoom_in` chamado por Python (sem o clique) lia dados nulos e fechava o editor (herdado do 2.79).
- Cenas de teste do Fur Shells (alpha passa a recortar) e do Billboard (cartão no plano XZ) corrigidas.
- Conferidos por print: Billboard, Strands, Explode, direção do Fur Shells, uniforms do GLSL Script, Bloom e SSR por
  nós do World, aviso do Create Obstacle; RA4 fecha após `endGame()` com janela.
- Selos do cabeçalho dos nós (motor e erro) com mais folga: aproximado, perdiam letras.

## 2026-11-29 — Rec Play: animação registrada em todo passo

- O Sample Rate vale só para posição, rotação e escala; as camadas de animação são registradas em todo passo.
- O último passo entra no Take mesmo fora da taxa: com 1-2 Hz ele deixa de acabar antes do fim da gravação.
- `rec_blocos567.py`: o Watch repete a variação inteira do osso a 1 e 2 Hz (loop de 0,5 s e animação longa).

## 2026-11-29 — Rec Play: teste da repetição corrigido e blocos 5 a 7 por script

- `editor_rec_play.py`: o script da repetição passa para a câmera; no ator ele não rodava (lógica suspensa no Take)
  e o teste acusava erro falso.
- `rec_blocos567.py` (novo): objeto preso a osso bate com o jogo (um passo de defasagem, erro até 0,002); remover
  Take é recusado com a UI ao vivo; painel Rec Studio só no Rec Studio.
- Achado, não corrigido: as camadas de animação só são amostradas no Sample Rate. A 1-2 Hz um loop de 0,5 s quase
  não anima no Watch, e uma animação longa para antes do fim da gravação (na última amostra).

## 2026-11-29 — Aviso de caminho longo no jogo (Windows)

- Com a pasta do executável do motor acima de 170 caracteres (num jogo exportado, pasta do jogo acima de 152),
  o Python embutido derrubava o player na abertura. Agora aparece um aviso pedindo um caminho mais curto e o
  player sai; em `--server` não abre caixa. Testado: 152 abre, 153 avisa. Vale para jogos exportados de novo.

## 2026-11-29 — Painel Explosive sem rótulos cortados

- `Qty` no lugar de `Amount` nas três camadas, rótulo de Explosion Style com mais espaço e duração/velocidade
  empilhadas. Conferido por prints em pt_BR e ru; aprovado.
- Light Flash conferido também no Play do editor (2 vezes): a cena do editor volta igual e sem luz sobrando.

## 2026-11-29 — Erro em modal() depois de reabrir arquivo lia operador liberado

- `bpy_class_call` (`bpy_rna.c`): exceção ou retorno inválido num `modal()` que chamou `open_mainfile` lia
  `op->reports` do operador já liberado. Agora a instância invalidada é detectada e o erro vai para os reports da
  janela. Aviso temporário confirmou o caso em 9 de 9; depois da correção as 9 rodadas passaram.

## 2026-11-29 — Pendências da revisão visual: Logic Tree, traduções e crash ao reabrir arquivo

- Logic Tree: campos de texto, enum e ponteiro no nó (inclusive em More) põem rótulo longo em cima do campo
  (antes "Evalu..", "Prope..").
- Particle Explosion: nomes das camadas (Fire/Smoke/Sparks e os outros estilos) e as durações em pt_BR, es e ru.
- Crash com `wm.open_mainfile(load_ui=False)` chamado de dentro de um operador modal (reproduzido pelo
  `controle.py`): o handler era liberado e ainda usado em `wm_handler_operator_call`. Corrigido no C,
  compilado; recarga com e sem UI passou 2x cada no editor invisível.
- Conferido sem mudança de código: Light Flash, Animation Events (4 casos), Camera FX Speed e Directional Blur
  (com Protect Focus, a faixa na distância do foco fica nítida e recorta o borrão), Rec Play (gravação, undo e
  repetição). Limite achado: jogo exportado não abre com a pasta do jogo perto de 160 caracteres (139 abre).

## 2026-11-29 — Chuva + nuvens volumétricas: grade no raio e Speed

- No Play, o clarão do raio virava uma grade de quadrados/listras no céu: a chuva era desenhada antes das
  nuvens e entrava no histórico delas (3/4 dos blocos 8x8 são reaproveitados). Agora as nuvens vêm antes da
  chuva, a mesma ordem do preview do editor (relato do Skorge).
- Speed das Volumetric Clouds não fazia nada (jogo e preview): o campo agora anda em +X, 1 = 20 m/s.
- Cena: `tools/debug/cenas/criar_cena_chuva_raio_nuvens.py`.

## 2026-11-28 — Correções da revisão visual (render, Network, Export)

- Nó Bump em material clássico sem world space shading deixava a superfície preta (receita Wet Patches).
- Principled: N e CN renormalizados antes da luz direta (brilho e verniz sumiam em malha pouco densa).
- `setWeather('vfog'/'vfog_density')` agora atualiza as World Properties e não é desfeito no quadro seguinte.
- Painel Network passou para a aba Scene; opções de plataforma só na janela Export to Desktop, que ganhou PT/EN/ES.

## 2026-11-28 — Correções visuais de UI (Logic Tree, Export to Desktop, traduções)

- Logic Tree: nós mais largos, X/Y/Z empilhados, nomes "Local ..." no lugar de "L", receitas sem sobreposição, painel N sem cortes e mensagens com base em inglês.
- Export to Desktop: erro longo quebrado dentro da janela; cópia da engine e dos dados com prefixo de caminho longo, sem `__pycache__`.
- Traduções: Motion Recording em pt/es; "Flat"/"Bend" corrigidos nos `.po` pt (o `.mo` precisa ser regerado); texto curto em Dynamic Resolution.

## 2026-11-28 — Tutoriais 41 a 49: correções da vistoria passo a passo

- Fotografado cada passo no editor invisível (ações por script). Corrigidos: seta para cima pulava keyframes (agora Shift+seta, 48); Material abre na subaba Setup (passo novo, 44); botão errado para repetir o Always (49); nomes na tela em Collision Bounds (41) e no seletor de som (46); dica do Value (42).
- Sem aceite com janela. Mouse e teclado reais só nas teclas do 48.

## 2026-11-28 — Joystick no Python: valores iniciais da vibração

- `strengthLeft`, `strengthRight` e `duration` de `Range.logic.joysticks[i]` não eram inicializados; agora começam em 0,4, 0,4 e 500 ms.
- Testado no Find X3 Pro (APK): valores lidos e `startVibration()` sem ajuste acionou o motor por 500 ms.

## 2026-11-28 — Vibração do celular na Web e no APK

- O atuador Vibration e o `startVibration()` do joystick 0 passam a vibrar o celular (`navigator.vibrate`). O atuador funciona sem controle nem layout de toque; no Python, `joysticks[0]` só existe com controle ou gamepad virtual. O APK declara `VIBRATE`.
- Limites: sem controle de força, exige um toque antes, iPhone não suporta; com o aparelho no modo Silencioso o WebView não pede a vibração ao Android. PC sem mudança.
- Testado no Find X3 Pro (APK, atuador Vibration): motor acionado e aceito pelo usuário. O caminho Python e o navegador fora do APK não foram confirmados no aparelho.

## 2026-11-28 — Add Object: Linear Velocity volta a ser velocidade

- `KX_AddObjectActuator::InstantAddObject` aplicava o campo "Linear Velocity" com `ApplyForce` (um quadro de força); agora usa `SetLinearVelocity`, respeitando o Local. Vale também para `instantAddObject()` no Python.
- Conferido no runtime: objeto criado sai com a velocidade do actuator. Jogos que compensavam com valores muito altos precisam reduzir o número.

## 2026-11-28 — Tutoriais 43 a 49: fundamentos

- `modelar_fase`, `material_basico`, `luz_basica`, `som_evento`, `criar_objetos`, `animar_porta`, `primeiro_script` (pt/en/es). Cenas: `criar_inicio_fundamentos.py` e `criar_inicio_cubo_limpo.py`.
- Revisor limpo. No runtime: bolas criadas e removidas, porta abre e fecha, script gira o cubo; o som não foi ouvido. Sem teste com cliques nem aceite com janela.
- Defeito achado, não corrigido: o actuator Add Object aplica "Linear Velocity" como força de um quadro (`KX_AddObjectActuator.cpp`, `ApplyForce`).

## 2026-11-28 — Tutoriais 41 e 42: fim da trilha Meu primeiro jogo completo

- `jogo_buraco` (20 passos): sensor invisível com Collision Bounds sob o chão e Scene Restart. `jogo_vitoria` (12 passos): Property pontos = 3 e Set Scene para a cena `Vitoria`. Cenas: `criar_inicio_jogo_final.py`.
- Revisor limpo; no runtime cair reinicia, três moedas abrem a vitória e Enter volta. Sem teste com cliques nem aceite com janela.

## 2026-11-28 — Impostor plano preso a osso inclina junto

- `KX_GameObject::UpdateLod`: Billboard filho de osso passa a seguir a inclinação/cambalhota (rolagem na tela) e o rumo do osso escolhe a célula do atlas. O código anterior procurava a relação de osso no objeto, mas ela fica no nó parent-inverse, então nunca executava.
- A rotação no mundo é forçada a atualizar (`SetModified`): com o local igual ao anterior, o quad ficava preso na pose antiga.
- Testado no runtime invisível (8 poses de armature e osso: quad encara a câmera e a rolagem é igual à do osso). Célula do atlas e visual não conferidos.

## 2026-11-28 — Speaker: `use_reverb_area` no jogo

- `KX_Speaker.use_reverb_area` (Python, leitura e escrita, padrão True): False tira o speaker do eco das áreas de reverb. Não é a propriedade de mesmo nome do Object no bpy, que marca um Empty como área de reverb.

## 2026-11-28 — Física: bolas atravessando plataforma que gira sem parar (relato do musikai)

- `SG_Node::RelativeRotate` multiplicava a rotação em float indefinidamente (Motion actuator, `applyRotation`); a matriz deixava de ser ortonormal e o Bullet perdia os contatos. Agora é reortonormalizada (Gram-Schmidt) quando já é quase uma rotação pura; escala/shear/espelhamento ficam como estão.
- Reproduzido no runtime invisível: com passo de 0,1° por tick, 24 bolas apoiadas caíam a partir de ~20 min equivalentes; corrigido, ficam apoiadas com 10 h equivalentes. Build Web não recompilado nem testado.
- Não cobre scripts que acumulam por conta própria (`ob.localOrientation = ob.localOrientation * m`).

## 2026-11-28 — Tutorial 40: câmera que segue (trilha Meu primeiro jogo completo)

- `tutoriais/jogo_camera` (First Game, pt/en/es, 14 passos): Always + And + actuator Camera (Cube, Height 10, Min 12, Max 16, Axis +Y). Cena: `criar_inicio_jogo_camera.py` (resultado do T3).
- Revisor limpo; percorrido com cliques reais no editor invisível e a cena montada assim segue o cubo no runtime. Falta aceite com janela.
- Tutorial 39 aceito com janela.

## 2026-11-28 — Tutorial 39: ajustes do teste com cliques reais

- Percorrido no editor invisível só com mouse e teclado: blocos novos nasciam fora da vista e o quadro do passo da Property do Collision apontava o campo do actuator dos pontos.
- Cena com os blocos antigos recolhidos; passos novos (Home em Logic Bricks, recolher o Keyboard), arrasto com o botão do meio no Linear Velocity e sem alvo na Property do Collision. Agora 17 passos.

## 2026-11-28 — Tutorial 39: pular (trilha Meu primeiro jogo completo)

- `tutoriais/jogo_pular` (First Game, pt/en/es, 15 passos): Keyboard Space + Collision `chao` num And, Motion Linear Velocity Z 8. Cena: `criar_inicio_jogo_pular.py` (resultado do T2 com Jump Speed 0 no componente).
- Revisor limpo; no runtime (janela invisível) pula, não repete no ar e volta a pular depois de andar. Falta aceite com janela.
- Tutoriais 37 e 38 aceitos com janela.

## 2026-11-28 — Tutorial 38: pontos na tela (trilha Meu primeiro jogo completo)

- `tutoriais/jogo_pontos` (First Game, pt/en/es, 26 passos): Message da moeda, Property Add no jogador e Label da UI Tree lendo `{pontos:.0f}` do Cube. Cena: `criar_inicio_jogo_moedas.py --moeda`.
- Revisor limpo; no runtime (janela invisível) o contador vai de 0 a 3 e aparece na tela. Falta aceite com janela.

## 2026-11-28 — Tutorial 3: aumentar o chão pelo Edit Mode

- `basico_primeiro_jogo`, passo 3: ensina Tab, S, 5, Enter, Tab e a checagem usa as dimensões do chão (antes só a escala do objeto, e quem usava o Edit Mode ficava preso). Aceito com janela.

## 2026-11-28 — Tutorial 37: pegar moedas (trilha Meu primeiro jogo completo)

- `tutoriais/jogo_moedas` (categoria First Game, pt/en/es, 24 passos): moeda Sensor + Collision (propriedade `jogador`) + Edit Object End Object, duplicada com Shift+D. Cena gerada por `tools/tutoriais/criar_inicio_jogo_moedas.py`.
- Revisor automático limpo; coleta das três moedas conferida no runtime em janela invisível. Falta aceite com janela.

## 2026-11-28 — Tutoriais: passos que se cumpriam sozinhos

- `occlusion_culling`, `exportar_web`, `sombra_realista` (cena inicial sem seleção) e `som_world_sound` (passo agora pede clicar em Effects): o passo não se conclui mais antes do aluno agir.
- `revisar_tutoriais.py`: a falha do `probe_volume_luz` era da solução (override com `object` antigo), não da engine.

## 2026-11-24 — Web: ritmo da lógica estável (relato do musikai, 0.7.x)

- `LA_Launcher.cpp`: o limitador de quadros do rAF só pula quadros quando o monitor é claramente mais rápido que o jogo (rAF médio < 75% do passo); perto da taxa do jogo, todo quadro roda. O `next` mantém a fase em vez de reancorar a cada atraso.
- `KX_KetsjiEngine.cpp`: no Emscripten o acumulador do Fixed Timestep tolera 2 ms (`floor((acc+ε)/passo)`), evitando 0/1/2 passos por quadro com jitter do rAF.
- Testado: `build-web-release` compila e o pacote roda no Edge headless (SwiftShader, sem ritmo representativo). Falta validar com janela real e `steps=` no log. Hipótese ainda não confirmada no navegador do musikai.

## 2026-11-22 — Controle por IA: pedido de liberação

- A IA pode pedir para editar (`pedir_liberacao`): aparece um aviso com Permitir/Negar no cabeçalho do editor. Só o clique do usuário libera; negar segura novos pedidos por 30 s; expira em 60 s.

## 2026-11-22 — Complemento "Controle por IA" (parte B do MCP do criador)

- **Novo addon** `source/release/scripts/addons/anastacio_controle_ia/` (desligado por padrão; o usuário ativa em
  Preferências > Add-ons). Liga um servidor TCP local (127.0.0.1) neste editor, e o MCP `anastacio-criador`
  conecta nele sem abrir outro editor.
- **Começa em "só observar":** a IA lê cena, objeto, operadores, propriedades e tela; operar, definir, clicar,
  salvar, `py` e fechar são recusados até o usuário clicar em "Liberar edição". Barra superior mostra
  "IA: observando / pode editar" com botões Liberar/Travar e Desligar. Código Python livre continua só por
  `ANASTACIO_CRIADOR_PY=1` no ambiente do editor (não há botão).
- **Sessão** (porta, token, pid) em `%LOCALAPPDATA%\AnastacioEngine\criador\sessao_editor.json` (Linux:
  `~/.local/state/anastacio-engine/criador/`). Dois editores: o segundo recusa ligar; arquivo de um editor morto é
  ignorado pelo pid. Recarregar outro arquivo religa o laço com o mesmo token.
- Fonte única em `anastacio-docs/tools/criador/` (`nucleo_editor.py`, `caminhos.py`, `sessao.py`); este diretório leva
  uma cópia: `python tools/criador/sincronizar_addon.py <raiz da engine> [--verificar]`.
- Não mexe em C++. Testado com `AnastacioEngine.exe` real: sessão criada, observar bloqueia `op` e `evento`, liberar
  permite, `wm.open_mainfile` mantém a conexão, desligar fecha o socket sem derrubar o editor, modo antigo
  (`--python`) segue igual. Aceite visual feito em 2026-11-22.
- **Revisão (/code-review) aplicada:** cliente que some ou para de ler não derruba o laço (timeout de envio, limite de linha);
  `ligar()` não deixa estado ligado se falhar; `tela` em modo observar não troca o layout; `fechar` num editor do usuário só
  desliga o controle; operadores que executam código e caminhos fora dos dados do projeto exigem `ANASTACIO_CRIADOR_PY=1`.
  Depois: a conexão mais nova assume a vaga (uma conexão travada não prende mais o servidor) e a sessão guarda o nome do
  executável, então um PID reaproveitado por outro programa é ignorado. Teste com a engine real em
  `anastacio-docs/tools/criador/teste_editor.py`.
- **Scripts pelo MCP:** novos comandos `script_gravar` (cria/atualiza um texto pelo nome, sem executar; não sobrescreve sem
  autorização) e `script_ligar` (sensor Always + controlador Python). Os operadores `text.*` ficam bloqueados: o primeiro uso
  real mostrou que `text.insert` escrevia no texto ativo do editor, que era um script do usuário.
  `copia_para_jogo`: o MCP roda no jogo uma cópia da cena aberta (com o que não foi salvo); a IA pode regravar sem
  pedir os scripts que ela mesma criou na sessão.

## 2026-11-22 — Skill `api-anastacio` e API Python fatiada para IA

- **Skill** `.claude/skills/api-anastacio/SKILL.md`: manda a IA consultar a referência da API Python por
  páginas pequenas (MCP `anastacio-api`, versão publicada ou `anastacio-docs`) em vez de escrever nomes de
  memória ou carregar o arquivo único de ~450 KB.
- **No repo `anastacio-docs`** (branch `ccr-7536d00d-qdc44d`): `tools/gerar_api_ia.py` (índice, páginas por
  classe, `busca.json`, guia), `tools/anastacio_api_mcp.py` (servidor MCP) e `inventario/sem_descricao.md`
  (130 de 2196 itens sem frase de descrição).
- Não mexe em código C++; nada a compilar. O MCP foi verificado num Claude Code real em 2026-11-22 (as cinco
  ferramentas respondem, também com `--fonte` apontando para a doc publicada). Os dois skills foram verificados em sessão nova
  (`claude -p`, sem MCP): `criar-jogo-anastacio` dispara no pedido do cubo e `api-anastacio` cai para a doc publicada.
  O site publicado (`api-ia/`) depende do deploy do `anastacio-docs` (PR #2 já no `main`).

## 2026-11-20 — Convert to Mesh não tira mais o objeto do jogo

- **Bug:** texto (FONT) ou curva/Bézier convertidos com Object > Convert to Mesh apareciam na 3D View
  mas não no Play. `curvetomesh()` (`editors/object/object_add.c`) sobrescrevia o `gameflag` com
  `OB_PROP | OB_COLLISION` e apagava `OB_TASK_CONVERT` (Load Mode "With Scene"); o objeto virava
  "On Demand" e o `KX_Scene` não o criava. Achado no logo 3D da Anastacio Games (letras convertidas).
- **Correção:** os bits de modo de carga (`OB_TASK_CONVERT | OB_TASK_EDITOR_ONLY`) são preservados; o
  resto dos padrões de jogo da malha continua igual. Revisão do Codex: mball→mesh e mesh→curve não
  zeram o flag; Keep Original duplica e passa pela mesma função.
- **Testes:** pelo controle (`tools/testes_engine`), jogo rodando: texto convertido, Bézier com bevel,
  círculo Bézier com extrude e Bézier com Keep Original ficam "With Scene" e são criados no jogo;
  curva marcada On Demand continua On Demand.
- **Arquivos já salvos** com o objeto afetado não são migrados (indistinguível de On Demand de
  propósito): trocar Load Mode para With Scene no painel Game do objeto ou no Outliner.

## 2026-11-18 — Reflexo realtime (Plane) ao vivo na 3D View

- Environment Map Realtime + Plane agora aparece na 3D View sem Play, no modo Material/Texture GLSL
  (`editors/space_view3d/view3d_draw_reflections.c`). Antes do desenho principal, a cena é desenhada
  espelhada pelo plano Z do Viewpoint Object (ou do próprio objeto) numa GPUOffScreen do tamanho da
  imagem, com near oblíquo (igual ao `KX_PlanarMap`), Clipping e Ignore Layers do mapa, viewpoint
  escondido; o X vai espelhado no winmat para manter o winding e volta no blit
  (`GPU_offscreen_blit_to_texture`) para a textura da imagem. O shader do material não muda.
- No modo câmera usa o quadro da câmera (o material mapeia pela borda da câmera), senão a região.
- Até 4 espelhos por redesenho; pula durante pincelada de pintura. Testado por captura contra o jogo
  na cena do Kitsuy (câmera alta) e aceito com janela. Revisão do Codex: textura readquirida após o
  desenho (imagens animadas são liberadas) e limite contando só os desenhados.
- Próximos da prévia na 3D View: nó Planar Reflection, Environment Map Cube, probes, Probe Volume GI.

## 2026-11-18 — Reflexo realtime: sem borda clara em Alpha Clip

- **Bug (Discord, Kitsuy, `alpha_effect_bug.range`):** folhagem com Alpha Clip refletida por Environment Map realtime ganhava contorno cinza-claro só no reflexo. A folha grava o alpha da textura (0,5-1) no alvo RGBA e o plano usava esse alpha como fator do blend com a cor do material (branca). Vinha da Range original (a 1.6 mostra pior).
- **Correção:** `gpu_material.c` ignora o alpha (`talpha = 0`) de `TEX_ENVMAP` com `env->stype == ENV_REALT`; envmap carregado de arquivo mantém o alpha. MAP_ALPHA, nós e textura do World não mudaram.
- Testado por capturas (MIX, Sky Color, Sky Texture) e aceito com janela. Textura em Multiply sumindo é normal: Alpha do material 0 × alpha da textura = 0.

## 2026-11-18 — Text Editor: digitação mais leve, guias de recuo, espaços visíveis, busca do fim e tutorial

- **Erros ao vivo numa thread:** `text_autocomplete.diagnosticos()` responde `WAIT` e roda ast+pyflakes (70-200 ms) em `threading.Thread`; o C (`text_hints.c`, `DiagCache.waiting`) mantém os sublinhados antigos e pergunta de novo no timer. A pausa antes de checar caiu de 0,8 para 0,5 s.
- **Cache dos imports:** `_Contexto` só relê os imports quando as linhas com `import` mudam (antes cortava comentário de todas as linhas a cada tecla; lista e assinatura).
- **Indentation Guides** (`use_indent_guides`, bit `ST_NO_INDENT_GUIDES`, ligado por padrão) e **Show Whitespace** (`show_whitespace`, `ST_SHOW_WHITESPACE`: pontos nos espaços, seta no tab), em `text_hints_draw_indent`; linhas vazias seguem o menor recuo em volta. Opções na barra lateral.
- **Find Next do fim:** sem Wrap, se nada é achado depois do cursor a busca continua do começo ("Search continued from the top"); pedido do Discord (Kitsuy).
- **Tutorial 36** `editor_texto_codigo` (categoria Text Editor, 11 passos, revisor OK) + capa.
- Testes: `editor_guias_recuo`, `editor_busca_do_fim`; `editor_autocompletar`, `editor_dicas_codigo`, `editor_complementos_codigo`, `editor_externo_sem_arquivo` seguem OK.

## 2026-11-18 — Text Editor: Jedi, stubs, outline, snippets, auto-close, ocorrências e PEP 8

- **Jedi 0.19.2 + parso 0.8.4** (MIT, em `scripts/modules`, com LICENSE; sem django-stubs e sem typeshed de terceiros). Quando o provedor próprio não sabe o tipo, ou é chamada de função, o Jedi responde membros, detalhe e assinatura.
  - Usa os stubs de `scripts/stubs` e o projeto do `.blend`. O site-packages fica fora, porque um `bge` falso de lá quebrava a inferência.
  - `dynamic_params_for_other_modules` desligado, porque a 1ª consulta levava 7 s.
  - Aquecimento numa thread. A trava espera até 0,5 s e, se passar disso, fica só o provedor próprio. Medido no editor: import 0,23 s, consulta ~0,5 s.
- **Stubs `.pyi`** (`tools/autocomplete/gerar_stubs.py` → `scripts/stubs`): bge, mathutils, aud, bgl, blf, gerados do catálogo. Incluem `EXP_ListValue` genérico, operadores de Vector/Matrix e `inputs` de teclado/mouse. Botão "Install VS Code Stubs" na aba Editor. Ao abrir no VS Code, copia para `typings/` da pasta do projeto, com a marca `ANASTACIO_STUBS.txt`. Não sobrescreve um `typings/bge` alheio e nunca apaga nada lá.
- **Outline** (painel na barra lateral, primeiro da lista): funções e classes do texto, com salto para a linha. O item atual fica destacado.
- **Snippets** (Edit > Snippets e menu do clique direito): 14 modelos, entre eles componente, controlador e loop de objetos. Trocam a seleção, seguem a indentação e o uso de tab e põem o cursor no `$0`.
- **Auto-close de `()[]{}''""`** (`use_auto_close`):
  - pula o fechador já digitado;
  - Backspace apaga o par vazio;
  - não age dentro de string ou comentário, nem antes de identificador.
- **Ocorrências** (`use_highlight_occurrences`): realça as outras ocorrências da palavra sob o cursor, ignorando palavras-chave, strings e comentários.
- **Format Code (PEP 8)** com Shift+Alt+F, em Format e no clique direito:
  - autopep8 2.3.1 + pycodestyle 2.12.1 (MIT), com linha de até 120 colunas;
  - um undo só, e o cursor volta à linha;
  - com erro de sintaxe não formata e avisa.
- **Correção na ponte C↔Python:** `PyC_IsInterpreterActive` usava `PyThreadState_GetDict()`. No Python 3.11 isso responde pela thread que está com a GIL, e não necessariamente pela que chama. Com a thread do Jedi viva e um operador que libera a GIL, o editor acessava o dicionário do contexto sem a GIL e travava de vez em quando. Agora usa `PyGILState_Check()`.
- **Open in External Editor em texto só no .range.** Salva sozinho em `<pasta do .range>/<nome>.py` e abre o editor; se o .range não está salvo, se o nome já existe ou se a gravação falha, abre a janela de salvar e depois o editor. Confere o arquivo no disco e trata nomes reservados do Windows.
- `import Range` não ganha mais o aviso "imported but unused": a engine usa o módulo só de ele estar importado.
- Dobra de código (folding) ficou de fora: o editor 2.79 não tem linhas ocultas, e seria preciso mexer no desenho, no cursor e no wrap.
- Teste: `tools/testes_engine/casos/editor_complementos_codigo.py`. Revisado pelo Codex (índice de formato com tab, formato ainda não gerado, snippet com seleção, typings sem rmtree, GIL).

## 2026-11-18 — Text Editor: erros ao vivo, assinatura e detalhe do item

- **Erros enquanto digita** (textos Python). Depois de uma pausa de 0,8 s, o texto é checado sem executar nada:
  - `ast.parse` + `compile` pegam erros de sintaxe e de compilação (`return` fora de função) e avisos (`\d` inválido);
  - o **Pyflakes 3.2.0** (MIT, em `scripts/modules/pyflakes`, com LICENSE) pega nomes indefinidos, imports e variáveis sem uso. Nomes de `from bge.logic import *` vêm do catálogo; estrela de módulo desconhecido não gera aviso.
  - Desenho: ondulado vermelho (erro) ou amarelo (aviso), marca na coluna dos números e a mensagem depois do fim da linha (erros sempre, avisos só na linha do cursor).
  - Opção "Check Code While Typing" (`use_live_diagnostics`, flag invertida `ST_NO_LIVE_DIAGNOSTICS`).
- **Caixa de assinatura.** Ao digitar `(` ou `,` mostra a assinatura com o parâmetro atual em destaque, a descrição da função e a do parâmetro. Acompanha vírgulas e `nome=`, fecha ao sair da chamada ou com Esc; Ctrl+Shift+Space abre. Funciona com a API do jogo, builtins, stdlib e funções/métodos do próprio texto (com docstring).
- **Detalhe do item da lista.** Ao lado da lista do autocompletar, a assinatura/tipo e a descrição do item selecionado.
- **Catálogo** agora guarda descrição e parâmetros (`[k, tipo, elem, sig, doc, {param: desc}]`, versão 2), tirados dos `.rst` e das docstrings do runtime (mathutils inclusive).
- **Como funciona.** `text_hints.c` guarda o resultado por texto (hash do conteúdo). Qualquer mudança vista no desenho conta como edição (digitar, colar, undo, substituir, recarregar), e um timer de notifier redesenha o editor até a pausa terminar. A análise roda em Python (`text_autocomplete.diagnosticos/assinatura/detalhe`) no desenho da região. Acima de 2.500 linhas só a sintaxe é checada, e checagens lentas aumentam a pausa (até 3 s).
- Teste: `tools/testes_engine/casos/editor_dicas_codigo.py`. Revisado pelo Codex (timer só para quando nada está pendente e confere se é o nosso, coluna do Pyflakes em bytes UTF-8, edições fora da digitação).

## 2026-11-18 — Text Editor: autocompletar de código

- **Lista ao vivo.** Abre sozinha depois de um ponto ou de 3 letras em textos Python e nunca insere nada sozinha: Tab, Enter ou clique aceitam; Esc fecha. Digitar e Backspace passam pelo editor normal e a lista é refeita; espaço ou símbolo fecham.
  - Enter numa palavra já completa faz nova linha.
  - A confirmação troca a palavra inteira, corrigindo a caixa (`getcu` → `getCurrentController`), num único undo.
  - Opção "Autocomplete While Typing" (`SpaceTextEditor.use_live_autocomplete`, flag invertida `ST_NO_LIVE_AUTOCOMPLETE`, ligada por padrão) na aba Editor. Ctrl+Space continua funcionando.
- **Provedor** `text_autocomplete.py`:
  - Segue imports (`bge`, `from bge import logic`, alias `Range`/`range`/`GameLogic`) e atribuições simples (`own = cont.owner`, `for ob in scene.objects`, `self.object`/`self.x` em componentes). Também cobre parâmetro `cont`, chamadas, índices, palavras do texto, builtins e palavras-chave.
  - Não sugere em comentário nem em string, inclusive string tripla.
  - Não executa o script e só faz introspecção de módulos stdlib da lista ou embutidos.
- **Catálogo.** Os nomes vêm do runtime: `tools/autocomplete/gerar_api_autocomplete.py` roda o `AnastacioRuntime --server` com `despejar_api.py` e cruza com os tipos dos `.rst`. O resultado vai para `text_autocomplete_api.json`, com 162 classes. Rodar de novo quando a API do jogo mudar.
- **Correções do código antigo:**
  - O modal engolia as teclas.
  - O clique na lista usava a posição do mouse fixa em `{0,0}`.
  - A caixa da lista não acompanhava UTF-8 nem a borda de baixo.
  - As palavras do documento entravam com inserção quadrática.
- **Ponto de atenção.** Neste WM, um modal que devolve `RUNNING_MODAL|PASS_THROUGH` bloqueia as regiões. Por isso:
  - para deixar a tecla passar e continuar aberto, devolve só `PASS_THROUGH`;
  - para fechar e deixar passar, `CANCELLED|PASS_THROUGH`;
  - a lista fecha quando há tecla ou clique em outra área, seleção ou cursor mudados por fora.
- Teste com teclas reais em `tools/testes_engine/casos/editor_autocompletar.py`. Pedido de fumangy e Skorge no Discord.

## 2026-11-18 — Nuvens atrás de objetos semitransparentes

- As nuvens (Clouds, Sky Layers, Volumetric Clouds e disco do sol) eram um filtro 2D no fim do quadro que só testava a profundidade; vidro e outros objetos com alpha blend não gravam profundidade, então as nuvens eram pintadas por cima deles. Agora, quando há algo transparente (ou partículas GPU) na cena, o passe roda entre os opacos e os transparentes (`RAS_BucketManager::BeforeAlphaHook` → `RAS_2DFilterManager::RenderCloudsBeforeAlpha`), e a cadeia de filtros o pula. A refração do Glass também vê as nuvens. Só na primeira cena, com uma câmera de tela cheia; overlay, split screen e cenas sem transparência seguem o caminho antigo, sem custo extra. O histórico das nuvens volumétricas é invalidado ao trocar de caminho. Sugestão do musikai no Discord; cena de teste em `D:\AnastacioTestes\nuvens_vidro`.

## 2026-11-18 — Text Editor: abrir no editor externo

- Novo `text_external_editor.py`: o operador `text.open_external` (botão ao lado do Run Script) abre o script no VS Code, na linha do cursor (`code -g`). Se o texto foi editado na engine, ele salva antes; se houver conflito com o disco, ele avisa. O caminho do editor fica na aba Editor do Text Editor e é salvo na pasta de config do usuário (`anastacio_external_editor.txt`). Vazio = VS Code no PATH ou o programa padrão do sistema; aceita `{file}` e `{line}`. Pedido do Ghost DEV no Discord.

## 2026-11-18 — Text Editor: recarrega sozinho scripts salvos fora (VS Code)

- Novo `text_auto_reload.py` (startup): a cada 0,5 s, recarrega o Text ligado a um arquivo quando o arquivo muda no disco, desde que o Text não tenha sido editado na engine (comparação por hash; editado → fica a barra Resolve Conflict). A opção `Scene.range_text_auto_reload` ("Auto Reload from Disk", ligada por padrão) fica na aba Editor do Text Editor. Nova API `Text.reload()` em C (`rna_text_api.c`), que funciona sem um Text Editor no contexto, mantém o cursor e atualiza o mtime. Pedido do Ghost DEV no Discord.

## 2026-11-18 — Personagem v2: cabeça sem corte e sem impostor

- O impostor da cabeça não ficou bom. A etapa `cabeca` agora só acerta os pesos: 100 % Head acima do plano do queixo e pescoço em degradê com teto radial. A cabeça fica no corpo em todos os níveis (LOD 4000/1500 tris com a cabeça). Cabelo e cílios mantêm o material do Fuse, com recorte por alfa. `fechar` aceita piloto sem `Cabeca`. Detalhes em `docs/personagem-v2-plan.md`.

## 2026-11-18 — LOD: `lodLevelMax` e pilotos v2 com o impostor do corpo

- `KX_GameObject.lodLevelMax` (Python, -1 = sem limite): o `UpdateLod` não passa desse nível. Uso: o componente Ragdoll do RolimaRacer limita as peças do piloto (`lod_max_ragdoll`) enquanto ele cai, para não mostrar o cartão sentado no ar. A réplica herda o valor.
- Pipeline Personagem v2: etapa 11 `corpo` (impostor do corpo sentado como último LOD) e `match_lod_hysteresis`. A histerese do LOD é uma % do intervalo até o nível anterior: partes do mesmo piloto com intervalos diferentes trocavam em momentos diferentes (corpo sem cabeça entre 19 e 19,5 m). Agora cada nível tem a sua % para a folga ser 0,5 m em todas.

## 2026-11-17 — Impostor de Caixa: card justo ao objeto

- O card gira em volta do **centro do objeto**, não da origem: o material soma o centro (espaço do objeto) ao offset do Billboard. Origem num canto (casa) deixava o quadrado com o dobro do tamanho.
- Raio do card = vértice mais distante do centro (modo Volume) ou canto da caixa (modo Box), com 4% de folga. Antes: `half × √3 + |centro|`, com `half` do maior lado nos 3 eixos.
- Um triângulo de área zero (pontos colineares) estica a caixa de culling da malha do card até a esfera em volta do centro, para o impostor não sumir na borda da tela.
- Tentado e descartado: opção "Vertical" (Lock Axis, retângulo justo para casas); fica achatado visto de cima e corta o telhado.
- Objetos largos e baixos continuam com o quadrado grande (cobre a esfera, de qualquer lado). Medido (desktop, 60 fps travados): 400 cards da casa em 1 draw instanciado custam ~0,045 ms de MainRender e ~0,012 ms de GPU; 64 casas reais × impostor: 0,182 × 0,156 ms. O shader descarta cedo o pixel cujo raio não cruza a caixa.
- Falta ver no jogo: casa alinhada no card e culling na borda da tela.
- Modo Volume: objeto oco (casa sem piso) tinha a parede cortada na linha do horizonte olhando para cima (a vista de baixo via o forro e descartava a parede de perfil). Na vista vertical, ponto na frente da 1a superficie nao reprova mais; X/Y decidem. Aceito pelo usuario; refazer o bake para pegar o shader novo.

## 2026-11-17 — Impostores: painel explica qual usar; Impostor de Caixa em cabeça presa a osso

- Painel LOD: "Billboard (impostor)" vira "Flat Impostor (Billboard)"; dicas novas (RNA `use_billboard` e `object.bake_box_impostor`) dizem quando usar cada um: plano = mais barato, árvores vistas de lado; caixa = volume, luz, qualquer ângulo, objetos presos a ossos. Traduzido em PT/ES/RU.
- Testado: Suzanne presa a osso com pose girada e osso girado no jogo — impostor de caixa igual ao real, sem código novo (o card usa os eixos do objeto).

## 2026-11-17 — Impostor de Caixa: GPU Instancing do card

- Com Geometry Instancing, `LOC_TO_VIEW` e a inversa (uniforms por objeto que o desenho instanciado não envia) são montadas da view e da matriz da instância (`GPU_material_builtin`); vale para todo nó e para o GLSL `@surface`.
- Billboard funciona com instancing (vértice levado ao espaço da instância e offset de volta ao mundo).
- `gpu_shader_vertex.glsl`: inversa da instância afim feita à mão; o ramo `GPU_ATI` usava a própria matriz como inversa (nós com Inverse Object Matrix errados em placas AMD).
- O bake liga Geometry Instancing no material do card. 1600 cópias: MainRender 1,73 → 0,27 ms.

## 2026-11-17 — Impostor de Caixa: LOD e medição

- O card agora tem a origem, rotação e escala do objeto (centro do cubo nos params `center_x/y/z` do nó), então serve de malha de LOD do próprio objeto.
- Painel/operador: "Use as LOD" (ligado) + distância: o card vai para a camada 20 e vira um nível de LOD (mesh + material; o giro é o nó Billboard, não a CPU). Re-bake reaproveita o nível.
- Medição (1600 Suzannes de 7872 faces): CPU de render 0,97 ms real × 3,2 ms impostor nesta máquina, porque o real entra no Auto Static Batch e o card não (detalhes em docs/plano-imposter-caixa.md).

## 2026-11-17 — Impostor de Caixa: luz e sombra no ponto do acerto

- `gpu_codegen.c`: a posição de vista dos nós no fragment vira o global `gpu_fragpos` (= `varposition`); o nó GLSL `@surface` ganha `surface_set_position(p)` para mudá-la. O impostor chama com o acerto: a face de costas para o sol não acende mais pela metade.
- Viewport: no passe de sombra (profundidade, sol/spot/cascatas e point), objetos cujo material move vértices (Billboard, vento) desenham com o próprio shader GLSL, como o balde de sombra alfa do jogo; o card do impostor deixa de projetar um quadrado e de se sombrear.
- Limites: material com Shadow Casting Alpha < 0,75 continua com o pontilhado; material que só recorta (discard sem mover vértices) projeta o polígono inteiro na viewport. No modo Volume sobra uma linha clara fina na aresta vista quase de lado.

## 2026-11-17 — Impostor de Caixa: normal map do material

- Modo Box: o bake liga sozinho a imagem do normal map do material clássico no nó (`detail`, `detail_scale`, `detail_strength`, `detail_orient`); o nó lê o arquivo em resolução cheia no ponto de entrada, no espaço tangente da face, com a orientação do UV de cada face detectada (troca/espelho). O bake pode ficar em 64 px.
- Modo Volume: `bake_normals` renderiza 6 vistas numa cena temporária (passe Normal do BI, que vem negado) e troca as normais do atlas.
- Painel: "Include Normal Map" (ligado) quando o material tem normal map.
- Limites: offset da textura, escala X≠Y e UV em ilhas espalhadas desalinham o detalhe.

## 2026-11-17 — Impostor de Caixa: painel no LOD e material igual ao original

- Bloco "Box Impostor" no painel Levels of Detail (aba Game do objeto): resolução, modo (Auto/Box/Volume), Steps e o botão Bake Box Impostor.
- O material do card copia do material do objeto o Shading/Specular (metallic, roughness, emit, ambient, shadeless...); antes ficava com os padrões e saía mais escuro que o original.
- Re-bake do mesmo objeto quebrava (`Mesh.clear_geometry` não existe no 2.79): agora troca a malha do card.

## 2026-11-17 — Impostor de Caixa: luz da cena

- Nodes GLSL: `// @output_normal` (com `@surface`) dá a saída Normal via `surface_set_normal(n)`.
- `box_impostor.glsl` passa a normal assada; o bake liga Color + Normal num nó Material → o impostor
  recebe sol e luzes como o objeto real.

## 2026-11-17 — Impostor de Caixa: profundidade do acerto

- Nodes GLSL `@surface`: `surface_depth(p)` (profundidade de janela, respeita `gl_DepthRange`).
- `box_impostor.glsl` escreve `gl_FragDepth` do acerto nos modos Box e Volume; objetos que atravessam
  o card cortam a forma assada, não o plano do card.

## 2026-11-17 — Impostor de Caixa, etapa 3b: modo Box

- `box_impostor.glsl`: `box_mode` + `box_x/y/z`; acerto direto na bbox real, 1 leitura de cor por pixel.
- Bake mede quanto o objeto preenche a bbox (`_box_fill`) e liga o modo Box sozinho (>= 0.95).
- Cena de teste: `montar_caixa()` em `tools/debug/cenas/criar_cena_box_impostor.py`.

## 2026-11-17 — Impostor de Caixa, etapa 3: nó do parallax

- Nó GLSL `presets/glsl_nodes/box_impostor.glsl` (Library > Impostor): marcha o raio do olho pela caixa
  nas 3 vistas voltadas para a câmera, refino binário, cor das vistas que viram o ponto; sem acerto,
  `discard`. Params `extent` (meia aresta da caixa) e `steps` (1-32, padrão 32).
- `object.bake_box_impostor` cria o material do card (nó + Billboard esférico no Vertex Offset), dilata a
  profundidade 1 texel e espalha a cor nos texels transparentes.
- Nodes GLSL: `img_<nome>_lod(uv, lod)` (textureLod). Auto Static Batch: material com Billboard fica fora.
- Limitação: a profundidade escrita é a do plano do card.

## 2026-11-17 — Impostor de Caixa, Etapa 2: `object.bake_box_impostor`

- `startup/bl_operators/anastacio_box_impostor.py`: assa 6 vistas ortográficas do objeto ativo num cubo
  em metros (local × escala, a convenção de `surface(uv).position`) e grava dois atlas 3x2 empacotados no
  `.range`: `<obj>_imp_color` (albedo RGBA por Blender Internal com os materiais em Shadeless, view
  transform Default) e `<obj>_imp_data` (Non-Color: normal em metros nos eixos do objeto em RGB,
  profundidade a partir da face / tamanho do cubo em A, 1 sem acerto). Normal e profundidade por raycast
  (BVH da malha com modificadores, normal suave interpolada), sem passes do compositor. Cria
  `<obj>_box_impostor`: quad XZ (convenção do nó Billboard) com raio `half·√3`, na posição do centro do
  cubo e na rotação do objeto; guarda `box_impostor_half`. Eixos U/V de cada vista no topo do arquivo.
- Teste: `tools/debug/cenas/criar_cena_box_impostor.py` (Suzanne suave + Subsurf, girada 30°, escala
  (1,1,1.5), metade vermelha/azul por X) no editor invisível: 128 px por vista em 1,1 s, as 6 vistas na
  orientação esperada, recorte da cor e da profundidade iguais exceto 1,6% (bordas com antialiasing),
  profundidade 0,012..0,788, câmera temporária removida.
- Visto à parte, não corrigido: `Image.save_render()` numa imagem gerada e empacotada fecha o editor.

## 2026-11-17 — Nó GLSL `@surface`: `surface(uv).view` (Impostor de Caixa, Etapa 1)

- Plano novo em [plano-imposter-caixa.md](plano-imposter-caixa.md): impostor com 6 vistas assadas
  (cor, normal, profundidade) e parallax num nó GLSL, revisado pelo Codex.
- `node_shader_glsl_script.c`: `Surface` ganha `view`, a direção câmera → pixel nos eixos do objeto
  (mesma convenção em metros de `position`), calculada no wrapper a partir de `GPU_LOC_TO_VIEW_MATRIX`,
  sem builtin novo. Perspectiva: câmera = `-(c_i·t)/s_i`; ortográfica (`gl_ProjectionMatrix[3][3] != 0`):
  `-c_i.z/s_i`. Usa a posição já deslocada pelo Vertex Offset (Billboard). Supõe eixos sem cisalhamento.
- Teste: `tools/debug/cenas/criar_cena_surface_view.py` no editor invisível (`controle.py`), modo
  Material pela câmera. Perspectiva: degradê esperado (centro (0.5,0.5,0) com o plano girado 90° em X,
  mais vermelho à direita, mais verde em cima). Ortográfica: cor uniforme. Runtime e Web não testados.

## 2026-11-16 — Export to Desktop substitui o painel RangeArmor

- O painel RangeArmor (programa Rust à parte) só guardava caminhos e chamava os scripts Python; o nome sugeria
  "blindagem", mas a proteção (`.rasec`) é da própria engine. Exigia baixar outro pacote, salvar o arquivo
  protegido à mão e preencher três abas na ordem certa.
- Janela nova **Export to Desktop** (`startup/range_export_desktop.py`, `wm.export_to_desktop`), no visual da
  janela de Tutoriais: (Projeto) → Jogo → Plataformas → Exportando → Pronto. Cria a pasta `<Nome>/data/` quando o
  arquivo não está num projeto, salva, gera o `.rasec` e o `config.json`, copia a engine (de novo quando a
  instalada mudou) e roda `build_release.py` num processo à parte lido por thread (editor não trava). Etapas
  pelas linhas `@step` da saída; Cancelar, Copiar log, Abrir pasta e Testar o jogo.
- Scripts, ícones, Resource Hacker e o launcher do jogo foram de `tools/rangearmor/release/` para
  `source/release/scripts/export_desktop/` (vão no pacote da engine; `Launcher.exe` continua fora do git e o
  `stage_release_windows.py` o põe no pacote). Instalação antiga em `<bin>/rangearmor/release/` segue aceita.
  Recompilação automática do launcher com cargo saiu.
- `build_release.py` põe o ícone do jogo (`.ico`, Resource Hacker) nos `.exe` da entrega; o editor gera o `.ico`
  (256/48/32/16 px) a partir de um PNG. Cópia da engine tenta renomear de novo por até 30 s: no Windows o
  antivírus segura os `.exe` recém-copiados e o renome dava "Acesso negado".
- Aba Export Game: abas Desktop / Web / Android / Network abrindo em Desktop; bloco único **Game** (nome, versão,
  ícone; `Scene.range_game_info`) usado pelo Desktop e, nos campos vazios, pelo Android; arquivos antigos leem
  `rangearmor_export.product_name/version`. Painéis Web e Android abrem expandidos. Opção "Make .zip to share".
- Menu File: "Export to Desktop..." no lugar de "Export Game With RANGEARMOR" e "Save .Range Protected File"
  (`wm.save_as_mainfile_protected` continua para scripts). "Export Game (1 Click)" virou "Export Now".
- Tutorial `exportar_desktop` refeito para a janela (revisor: só o passo de plataformas pula sozinho, como antes).

## 2026-11-15 — Tutoriais: áreas vazias ou piscando no Linux com o cartão ligado

- Diagnóstico: o desenho do cartão (`_desenhar` em `startup/range_tutorials.py`) terminava com
  `glDisable(GL_SCISSOR_TEST)`. Cada região limpa a tela com `glClear` dentro do recorte; sem ele, o
  `glClear` seguinte apagava a janela inteira e só a área redesenhada aparecia (o resto vinha vazio da cópia
  do triple buffer), mesmo depois de fechar o cartão.
- No Windows não aparecia porque `wm_window_swap_buffers` religa o recorte a cada troca de buffer (só em `WIN32`).
- Correção: o cartão guarda o recorte (ligado e caixa) antes de desenhar e devolve igual no fim; o contorno de
  nó também devolve o recorte em vez de desligar.

## 2026-11-14 — Versão 0.7.2 em preparo

- Versão no executável (`BKE_blender_version.h`), About e scripts de release (Windows, Linux, RangeArmor).
- Notas em [release-notes-0.7.2.md](release-notes-0.7.2.md); seção 0.7.2 em [releases.md](releases.md).

## 2026-11-14 — Aquecimento de shaders inclui arquivos de LibLoad (`<jogo>.warmup`)

- Diagnóstico (RolimaRacer, veículos texturizados): carregar 20 veículos por LibLoad levava 24 s na 1ª vez;
  texturas 0,8 s, shaders 22,6 s. O Cook e o aquecimento do jogo exportado só viam as cenas do arquivo principal.
- `BL_Converter::WarmUpLibraries()` / `FreeWarmUpLibraries()`; chamado em `LA_Launcher` no laço do Cook/aquecimento:
  cada cena convertida recebe os arquivos da lista `<jogo>.warmup` (`Cena[, Cena2]: caminho`, `//` relativo,
  `*`/`?` por pasta, `#` comentário), compila com as luzes dela e libera tudo com a cena.
- Medido em cena controlada (`D:\ProjetoRolimaRacer\Tools\veiculos\medir_carga_veiculos.py`), 20 veículos, só
  com o `.cooked`: LibLoad 24 s → 1,8 s, 0 shaders novos. Arquivo com luz própria (aspirador_po: Hemi + 2 Point)
  muda o shader de todos os materiais da cena: na lista, só se a corrida também tiver essa luz.

## 2026-11-14 — Botão Help: "i" nos painéis com explicação e tutorial

- Help no menu About (caixinha), abaixo de Tutorials: liga um "i" no cabeçalho dos painéis com explicação (`startup/range_help.py`).
- O "i" abre uma janela com o que é o painel e o botão do tutorial dele, no idioma escolhido nos tutoriais.
- Explicações em `scripts/ajuda/paineis.json` (60 painéis, pt/en/es; botões PT EN ES na janela trocam o idioma dos tutoriais e do menu); o estado fica em `range_help.txt` na configuração.

## 2026-11-14 — Tutoriais: cartão de concluído, idioma no cartão e check verde

- Ao terminar, o cartão fica verde com "100% concluído", o encerramento do roteiro e os botões Restart e Close (antes sumia na hora).
- Botões PT EN ES no cartão: idioma só dos tutoriais, guardado em `range_tutorials_idioma.txt` na pasta de configuração.
- Check verde (círculo com check branco) no cartão e no menu de tutoriais concluídos (`tutoriais/concluido.png`). Aprovado com janela.

## 2026-11-14 — Tutoriais 34 e 35 (Character com postura, nó GLSL)

- `personagem_postura`: preset Character (Posture) no Logic Editor, com cena inicial de cubo sem lógica (`tools/tutoriais/criar_inicio_cubo_limpo.py`).
- `glsl_node`: GLSL Library › Checker Tint ligado ao Extended Material.
- Testados no editor oculto (controle.py): todos os passos avançam. NLA e Multiplayer ficaram fora do catálogo.

## 2026-11-14 — Tutoriais 18 a 20 (casas, destruição, LOD automático)

| Pasta | Categoria | Passos | Conteúdo |
|---|---|---|---|
| `casas_brasileiras` | Buildings | 7 | Brazilian House (Seed, Style, Detail LOD0 + LOD1), Brazilian Street Block |
| `destruicao_bomba` | Physics | 8 | Physics › Damage, Destruction + Generate Fragments, bomba Rigid Body com Explosive e Particle Explosion, P |
| `lod_automatico` | Optimization | 5 | Monkey + Subdivision, Performance › Optimize Scene › Generate LODs, painel de LOD, P |

- Em pt, en e es, com nomes de botões e teclas em inglês.
- Checagens: chave `range_buildings` (estilo:seed), `lod_levels`, objeto `Rua_*`; `ae_physics_panel_category`,
  `game.use_destruction`/`destruction.fragments`, `game.use_explosive`/`explosive.use_particle_explosion`;
  modificador SUBSURF. Simulados com dados falsos; falta o aceite com a janela.

## 2026-11-14 — Tutoriais 15 a 17 (Rec Play, Track Tool, carro e Vehicle Lab)

| Pasta | Categoria | Passos | Conteúdo |
|---|---|---|---|
| `rec_play_gravar` | Animation | 8 | Render › System, Record "Cube", Max Duration 10, Rec Play, Watch, Add to Cutscene, P |
| `track_pista` | Track | 7 | Add › Curve › Track, aba Track (N), Road, Live, mover um ponto da curva, Generate All |
| `veiculo_carro` | Vehicle | 17 | Chão, chassi Rigid Body, Vehicle Enabled, 4 rodas No Collision, Add Wheel, Steering, AWD, Add Vehicle Component, Debug Mode › Vehicle Lab |

- Já nascem em pt, en e es, com os nomes de botões e teclas em inglês.
- Checagens: `ae_rec_actor`, `ae_rec_max_duration`, `ae_rec_takes`, evento `PLAY_TAKE` da cutscene;
  `range_track.enabled`, a chave `range_track_part` (ROAD/TERRAIN) dos objetos gerados, `live_enabled` do
  módulo do Track e os pontos Bezier fora da posição inicial; `game.is_vehicle`, `vehicle_wheels`
  (objeto, `has_steering`, `has_drive`), o componente `VehiclePlayerComponent` e `show_debug_mode`.
- Simulados passo a passo com dados falsos (cada checagem falsa antes da ação e verdadeira depois). Falta o
  aceite com a janela da engine.

## 2026-11-14 — Tutoriais em português, inglês e espanhol

- Os 17 roteiros de `source/release/scripts/tutoriais/` ganharam `es` em todos os textos, e `en` em `abertura` e
  `encerramento` (e no `ui_tree_menu`, que era só português). Nomes de botões, abas, menus e teclas ficam no
  original em inglês nos três idiomas ("clique em Next", "Space", "aba Data").
- `range_tutorials.py`: os botões do cartão passam a Close, Back, Next, Skip e Finish (antes Fechar, Voltar,
  Próximo, Pular, Concluir). O prefixo da dica (Dica/Tip/Consejo) e o "feito!" seguem o idioma da interface.
  O idioma `es` já era aceito por `_txt` (as duas primeiras letras de `language`).

## 2026-11-14 — Tutoriais 11 a 14 (Cutscene, Minimap, Material Atlas, Performance)

| Pasta | Categoria | Passos | Conteúdo |
|---|---|---|---|
| `cutscene_abertura` | Cutscene | 9 | Aba Cutscene, + sequência, Play on Start, evento Fade (From Black), evento Letterbox (Show Bars, Time 1), P |
| `minimap_radar` | Node Editor/UI Tree | 8 | Salvar, jogador, Add › Minimap › Radar, outro objeto com a propriedade `minimap`, nó Minimap (Shape Square), P |
| `material_atlas_paleta` | Optimization | 8 | Aba Material, segundo material, cor em Surface, Assign numa face, Setup › info do Material Atlas, Palette Atlas |
| `performance_medir` | Optimization | 6 | Performance › Scene Doctor, Simulate Weak PC 8x, Measure, Open Last Report, Weak PC Off |

- Checagens: `scene.cutscene_settings` (sequências e eventos), nós `RangeUIMinimap` das UI Trees
  (`object_name`, `shape`), `material_slots`/`diffuse_color`/`material_index` e a chave `_anastacio_atlas_source`
  da malha, `bl_operators.anastacio_scene_doctor._last_scene` e `WindowManager.range_weak_gpu`.
- O popover Performance da barra de cima é uma região temporária: os itens dele usam `"menu"` no alvo.
- Conferidos fora da engine: expressões compilam e as quatro sequências foram simuladas. Falta o aceite com janela.

## 2026-11-14 — Tutoriais 7 a 10 (Smart Wizard, Text Box, World Sound, Logic Tree)

Quatro roteiros novos em `source/release/scripts/tutoriais/`, pt e en, continuando a numeração dos básicos:

| Pasta | Categoria | Passos | Conteúdo |
|---|---|---|---|
| `smart_wizard_girador` | Components | 9 | Aba Game › Component Manager, receita Girador, Use Recipe, campo Velocidade, Create Smart Component, Velocidade e Balancar no componente, P |
| `texto_caixa_dialogo` | Text | 9 | Add › Text, frase longa, aba Data › Game Text › Text Box (Width, Height), Setup Dialogue, Letters per Second, At the End › Keep, P |
| `som_world_sound` | Sound | 7 | Aba World Sound, módulo Music, Add Sounds, Volume, módulo Effects com os sons da engine, filtro Music, P |
| `logica_arvore_andar` | Logic Tree | 10 | Node Editor › Logic, + New Logic Tree, Add › Triggers › Key, seta para cima, Add › Actions › Motion, Loc Y, ligação Pulse → Do, P |

- Checagens por `expr`: `WindowManager.smart_wizard` e `game.components[].properties` (o nome do campo é a chave de
  `args`); `data.body`, `text_boxes[0]` e as propriedades `td_speed`/`td_end` do diálogo; `world.sound_modules` e
  `world_sound_filter`; `Object.logic_tree`, seus nós (`RangeLogicKey`, `RangeLogicMotion`) e links.
- "Pause na UI Tree" ficou de fora: é o botão II do template + HUD (Screen Menu), já mostrado no tutorial do HUD.
- Conferidos fora da engine: expressões compilam e as quatro sequências foram simuladas com objetos falsos (cada
  passo só fica verdadeiro depois do anterior). Falta o aceite com janela.

## 2026-11-14 — Tutoriais básicos (Basics, Logic Bricks, Export)

Seis roteiros novos em `source/release/scripts/tutoriais/`, pt e en, numerados no título para aparecerem na
ordem de estudo:

| Pasta | Categoria | Passos | Conteúdo |
|---|---|---|---|
| `basico_interface` | Basics | 7 | Outliner, aba Object, seleção na 3D View, vistas 1/7/0 do teclado numérico, trocar a área para Logic Editor |
| `basico_transformar` | Basics | 6 | G Z 2, R Z 45, S 2, Add › Mesh › Cube, X › Delete |
| `basico_primeiro_jogo` | Basics | 7 | Chão (Add › Mesh › Plane, S 5), cubo no alto, aba Physics, Rigid Body, vista da câmera, P |
| `logica_andar` | Logic Bricks | 10 | Keyboard (seta para cima), And, Motion Loc Y 0.1, as duas ligações e P |
| `exportar_desktop` | Export | 6 | Aba Export Game › Export, Platforms, Product Name, salvar em data/, Export Game (1 Click) |
| `exportar_web` | Export | 6 | Aba Export Game › Web, Touch Controls, Validate Web, Export Web, Open in browser |

- Checagens por `expr`: objeto ativo e selecionado, transformações, `view_rotation`/`view_perspective` da 3D View,
  aba do Properties, Logic Bricks do objeto ativo e suas ligações, campos de `rangearmor_export` e `range_web`, e
  o último relatório do Validate Web (`bl_ui.properties_web._last_report`). Passos que só dependem de P ou de um
  export terminar avançam pelo botão Próximo.
- Alvos: abas do Properties por `prop:context=...`, categorias da aba Export Game por
  `prop:ae_export_panel_category=...`, menus Add › Mesh e Add Sensor/Controller/Actuator com o item marcado.
- A cena padrão (`startup.blend`) já tem Cube, Camera e Plane: o passo do chão confere o Plane **ativo** (o novo),
  não a existência de um Plane.
- Conferidos fora da engine: todas as expressões compilam, e as sequências de Logic Bricks e de transformação
  foram simuladas (cada passo só fica verdadeiro depois do anterior). Falta o aceite com janela.

## 2026-11-14 — Tutorial dos nós de HUD da UI Tree

- Novo roteiro `source/release/scripts/tutoriais/ui_tree_hud/roteiro.json` (categoria **Node Editor/UI Tree**,
  16 passos, pt e en). Parte de uma UI Tree nova com o template **+ HUD** e apresenta cada nó: Progress Bar (troca
  a cor Fill), Label (Format com `{vida:.0f}`), Gauge (Anchor), Button A (Set Property em On Press/On Release) e
  Dialogue Box (propriedade `dialogo`). Depois cria um Label pelo menu Add › HUD, põe dentro do quadro HUD com
  `Pontos {pontos}`, liga o Setup Game Logic e testa com P.
- Alvos: nós por nome (`Progress Bar`, `Label`, `Gauge`, `Dialogue Box`, `Label.002`) e Button pelo texto (`A`);
  propriedades do painel por `prop:fill_color` e `prop:text_format`.
- Checagens por `expr` sobre a UI Tree aberta (nó ativo e selecionado, cor, Format, número de Labels dentro do
  quadro HUD). Conferidas fora da engine com a árvore do template simulada: cada passo só fica verdadeiro depois
  do anterior. Falta o aceite com janela.

## 2026-11-14 — Tutorial da barra do Mind Map

- Novo roteiro `source/release/scripts/tutoriais/mind_map_barra/roteiro.json` (categoria **Mind Map**, 11 passos,
  textos em pt e en): troca a área de baixo para Mind Map, cria o mapa com New e passa por cada grupo da barra
  (Idea: Rename, Add Child, Add Sibling; Look: cor; Marks: tarefa e nota; Link: Link e Open Link; Find: Quick Guide).
- Quadro piscando em cada botão por `op:MINDMAP_OT_*` na região `WINDOW` do `MINDMAP_EDITOR` (a barra é um
  `uiBlock` da região principal, então `UI_highlight_button_draw` a encontra).
- Checagens por `expr` sobre o texto `.mm` do mapa aberto (`<node`, `COLOR=`, `ANASTACIO_TASK=`, `TYPE="NOTE"`,
  `ANASTACIO_LINK=`; ideia sem nome `TEXT=""` não conta). Conferidas fora da engine com uma sequência de mapas:
  cada passo só fica verdadeiro depois do anterior. Open Link e Quick Guide avançam pelo botão Próximo.
- Sem cena inicial: funciona em qualquer arquivo. Falta o aceite com janela.

## 2026-11-14 — Tutoriais 30 a 33 e presets de shader ligados sozinhos

- `camera_foco`: câmera › aba da câmera › Focus & Tracking (Object = Cube, Look At) › Camera Effects ›
  Depth of Field › P. `sombra_realista`: sol › aba da luz › setinha de Buffer & Quality › Look Realistic.
  `shader_preset`: Node Editor › Shader › Use Nodes › faixa › Toon + Rim. `decimate_hq`: Monkey › Modifiers ›
  Decimate › Ratio 0.3 › comparar High Quality (já vem marcado).
- **Presets de shader (`node.shader_preset_add`)**: a saída Color do preset agora liga sozinha na entrada de cor
  do shader que chega à saída do material ("Base Color"/"Color"), também no material antigo (Output +
  Extended Material) e nos presets sem Alpha (Toon + Rim, Triplanar...). Antes ficavam soltos e o P não
  mostrava nada. Só liga entrada livre e não mexe quando a saída vem de um Mix Shader.
- Revisão do Codex: aceito usar a saída de material **ativa** (e não a primeira) no Color, no recorte por Alpha
  e no Vertex Offset.

## 2026-11-14 — Tutoriais 27 a 29: Occlusion Culling, Video Player e microfone

- `occlusion_culling`: aba Scene › Physics › Culling (Occlusion Culling já vem ligado) › Automatic Occluders › P.
- `video_player`: cubo › aba Object › Game › Add Video Player › pasta ao lado de File › P (vídeo no material).
- `microfone_pular`: sensor Microphone + And + Motion (Z 0.05), ligados arrastando, no molde do tutorial 4.
- Game Trace fica fora (launcher externo); Static Batch fora (já vem ligado).

## 2026-11-14 — Tutoriais 24 a 26: Compositing, Light Probe Volume e SSGI

- `compositing_efeitos`: Node Editor › Compositing › Use Nodes › botão da faixa de efeitos (ao lado de
  Auto Arrange) › Vignette › P.
- `probe_volume_luz`: Add › Light Probe Volume › aba de dados do Empty › salvar › Bake Probes (confere o
  `<cena>.probes` ao lado do projeto) › P.
- `ssgi_luz`: aba Render › Graphics › Use in Game › Enable (PBR, quando pede) › Check Scene › P.
- Testados com cliques reais no editor invisível; o Bake rodou e gravou o `.probes`.

## 2026-11-14 — Tutoriais 21 a 23: céu, Screencast e chuva com névoa

- `ceu_entardecer` (World): aba World › Sky › Hour 18 (horizonte laranja e primeiras estrelas; 19 já é noite)
  › Stars › Atmosphere › Clouds - Procedural › P.
- `screencast_gravar` (Video): Rec › P › botão vermelho Recording (à direita do título) › Play Last.
- `chuva_nevoa` (World): World › Atmosphere › Rain › Fog - Volumetric › P. Lightning ficou fora: fica no fim
  da seção Rain aberta, longe demais para um passo.
- Testados com cliques reais no editor invisível. Revisão do Codex: aceito proteger as checagens com World
  vazio; recusados o quadro na setinha do Rec (o botão do popover não tem nome) e gravação já ativa no início.

## 2026-11-14 — Brazilian House/Street Block viram addon (desligado por padrão)

- `anastacio_buildings.py` saiu de `startup/bl_operators/` para `addons/` ("Anastacio Brazilian Buildings",
  categoria Add Mesh). Ligado em Preferences › Add-ons, volta Add › Mesh › Brazilian House / Street Block.
- O Track Tool usa `range_buildings` direto e não depende do addon.
- Tutoriais: campo `"requer"` no roteiro (operador C de um addon); `casas_brasileiras` só aparece com o
  addon ligado. O addon atualiza o menu About › Tutorials ao ligar e desligar.

## 2026-11-13 — Animações depois da lógica (delta transform com script)

- `8ca171412`: relato do musikai (`delta_anim.blend`): action em `delta_location` não movia a raquete quando um
  script gravava `worldPosition` todo quadro; na UPBGE 0.2.5 e na Range 1.6 move. Causa: `KX_SimulationPipeline`
  aplicava as animações antes de `LogicBeginFrame`, e o script apagava o resultado do `KX_IpoController`. O bloco
  de animações (com deformadores) passou para depois de `LogicEndFrame` + `UpdateParents` dos actuators, seguido de
  `UpdateParents` para kinematic e bone parents antes da física (ponto do Codex, aceito).
- Efeitos: a action começa no mesmo passo em que o actuator dispara (antes, um passo depois); Animation Events
  chegam à lógica um passo depois; o script lê objeto animado e filho de osso do mesmo passo (antes misturava).
- Teste com câmera e capturas: antes parada (x 229→229), UPBGE 229→160, Range 1.6 229→132, corrigido 228→132.
  Antes × depois: skinning CPU e GPU iguais (só um passo de fase), filho de osso OK, eventos sem perda/duplicação,
  12/12 casos `jogo_`. `revisao_animacao_player.py` passou 9 de 11; uma falha foi 57 linhas no caso `normal` (o
  script de teste roda um passo após `endGame()` no catch-up das travadas de 90 ms), a outra não teve o caso
  registrado; não comparado com o binário antigo.

## 2026-11-13 — Export Web: sons do World Sound e módulos de scripts/modules

- `4e6dc03e`: os slots do World Sound (World > Sound) iam para o pacote com caminho absoluto do Windows, que não
  existe no FS virtual: no celular, "[aud] file could not be decoded" e silêncio na chuva. `collect_bpy.world_sound_remap`
  troca na cópia do jogo por `//relativo` (arquivo no projeto) ou copia como `ws_<sha24>.ext` ao lado do .range
  (fora do projeto, ex.: efeitos de `datafiles/sounds/effects`); o original é restaurado. Worlds de biblioteca
  ficam como estão. Vale para o APK (usa o mesmo export).
- `make-runtime-manifest.py` passa a listar os módulos de `release/scripts/modules` (o build Web leva a pasta no
  `.data`); antes o export de cenas com UI Tree era bloqueado (WEB-PKG-003 `range_ui_runtime`).
- Teste: export em background + Chrome do Find X3 Pro por 75 s sem aviso, chuva tocando (aprovado pelo usuário).
  Codex: World de biblioteca, colisão com a cópia e maiúsculas no Windows, aceitos.

## 2026-11-13 — Rec Play: blocos 3 e 4 aceitos com janela

- Bloco 3 (pular/parar cutscene): `scene.stop_cutscene()` soltava a pose mas a ação do Take (Run) seguia tocando até o fim. `KX_Scene::EndCutsceneTakes` agora para as camadas dos clips já iniciados, a camada do Take antigo e o NLA (`Rec_`), no Stop e no Skip (1cd768d2e). Aceito com janela (teclas K/L por script).
- Observação do teste: o WASD do Rec Studio só existe durante a gravação; no P o ator só responde se tiver lógica própria.
- Bloco 4 (Generate Keyframes desligado/ligado): Watch toca corpo + ação; com a opção ligada aparece a Action `Rec_<ator>`. Aceito.

## 2026-11-12 — Testes no celular (Find X3 Pro) e correções da página Web

- **Aprovados no aparelho:** microfone no APK e no Chrome; layout de toque `race` com troca de controles no menu
  e rotação (APK, Chrome e itch.io real em PC e celular); céu Sky Quality Very Low e UI Tree no toque; APK com
  primeira abertura em modo avião, bloqueio de tela e volta do segundo plano.
- **Demo ToqueCelular** (a1463fcda): `source/release/demos/ToqueCelular` (carro visto de cima, painel com cada
  entrada do controle, menu de pausa no Start), gerada por `tools/debug/cenas/criar_cena_toque_race.py`, já com
  Touch controls = Racing.
- **Sair do jogo na Web** (eab493a64): o áudio seguia tocando com a tela preta e o "Entrar em VR" reaparecia.
  Agora fecha o áudio, esconde o VR e mostra o botão Recarregar pagina.
- **Contexto WebGL perdido** (8c1943cd3): o jogo morria em silêncio (rosto triste no canvas). O runtime não
  recria a GPU, então a página avisa, suspende o áudio (fechar fazia o runtime lançar "AudioContext is closed")
  e oferece recarregar. Forçado por `WEBGL_lose_context` no Chrome do celular.
- **ESC na Web** (0be36a858, `LA_Launcher.cpp`): a tecla de saída cancelava o laço do Emscripten sem avisar a
  página, e a tela congelava no último quadro (visto dentro de iframe). Na Web o ESC não encerra mais (o
  navegador o usa para sair da tela cheia); outra tecla de saída escolhida pelo jogo segue valendo, e qualquer
  saída do laço que não seja restart/troca de jogo mostra "Jogo encerrado". Restart/troca seguem congelando na
  Web (roadmap). Editor, runtime e runtime Web compilados; revisado pelo Codex.
- Ferramentas de teste usadas: DevTools do Chrome do celular por `adb forward localabstract:chrome_devtools_remote`
  (console, toques, perda de contexto) e página local que imita o iframe do itch.io (outra origem).

## 2026-11-12 — Aceites com janela: Mind Map, Palette Atlas, Minimap, Track Tool, Rec Play

- **Mind Map** (439fa61ee): barra de botões embaixo do mapa, por etapa do trabalho (Map com New, Idea, Look, Marks, Link, Find), entre os painéis T e N; ícones nos menus, no menu do botão direito e nos painéis. Open Link agora torna o objeto ativo e centraliza as 3D Views nele, troca a cena de verdade e abre o texto numa janela com Text Editor (`WM_WINDOW_TEXT` em `WM_window_open_temp`) quando o layout não tem um. Botões de cor, forma e ícone abrem a lista (`WM_menu_invoke`). Etapas 7-9 aceitas; falta só o FreeMind.
- **Palette Atlas**: Palette, Bake misto, jogo e Restore aceitos com janela.
- **Minimap**: Add > Minimap, painel Show on Minimap com cor e jogo aceitos com janela.
- **Track Tool**: F0-F5 aceitas com janela; a inclinação fica no painel Bank and Points (Auto ou Manual por ponto), o Tilt da curva é ignorado de propósito.
- **Cutscene: Play on Start** (c7f3fd185): caixa por sequência (bit em `CutsceneSequence.flag`, sem mudar a struct); a primeira marcada começa com a cena, como `scene.play_cutscene(i)`. Add to Cutscene liga a caixa se nenhuma estiver marcada. Testado no runtime `--server` com e sem a caixa. Abas Scenery e Characters do Rec Studio com ícones WORLD e POSE_HLT.
- **Arraste com miniatura** (f830ce8eb): `WM_event_drag_image` guarda cópia própria do ImBuf e `WM_drag_free` a libera. Antes, arrastar rápido no Rec Studio fechava a engine: a lista de arquivos liberava o preview enquanto `wm_drags_draw` ainda o desenhava (falha herdada do Blender).
- **Rec Play**: blocos 1 e 2 do roteiro aceitos com janela. Só objetos marcados como ator (botão com o nome no painel do Rec Studio) entram no Take.

## 2026-11-12 — GPU Skinning: limite de ossos pelo aparelho (celular)

- No celular (WebGL2, Adreno 660, 256 vetores de uniform no vertex shader) os shaders de sombra e de fundo preto do GPU Skinning não linkavam: `mat4 boneMatrices[64]` sozinho já ocupa 256 vetores.
- `GPU_max_skinning_bones()` (gpu_extensions.c) calcula o limite na inicialização: (vetores − 64) / 8, até 64 (8 = duas paletas de mat4, atual e anterior do TAA). Desktop continua 64; celular com 256 vetores fica com 24. Na Web consulta `GL_MAX_VERTEX_UNIFORM_VECTORS`; no desktop usa componentes / 4 (evita GL_INVALID_ENUM em contexto antigo).
- `MAX_BONES` dos shaders, o upload da paleta e o `BL_SkinDeformer` usam esse valor; rig acima do limite (ou limite 0) cai para skinning na CPU, com aviso.
- Rig acima do limite conferido: cena `tools/debug/cenas/criar_cena_skin_50_ossos.py` (coluna de 50 ossos entortada). Chrome do PC desenha por GPU; Chrome do celular avisa "budget of 24 on this GPU; falling back to CPU skinning" e a coluna sai com a mesma forma. Aviso de paleta identidade do material agora cita também esse caso.
- Testado: `medir_taa_movimento.py --cinza` PASS no desktop (igual ao exe anterior); cena taa_skin e cena TAAU no Chrome do celular sem erro de shader. TAAU Balanced no celular a 67% com histórico em half float.

## 2026-11-11 — TAAU na Web conferido

- Runtime Web release recompilado com o modo Upscaling; cena `taau_modo.range` empacotada em Off e Balanced (`package-web.py`), Chrome headless (ANGLE D3D11) a 960x540: sem erro de shader, `render.getRenderScale()` 0,67 em Balanced.
- Retângulo do carro: Balanced x Off na Web diferença média 1,61, nitidez igual (9,98 x 9,98); sem cair para o FSR 1. O caminho do TAAU usa só off screens e desenho (sem cópia de textura), por isso não precisou de ramo `__EMSCRIPTEN__`. Na Web o velocity por objeto continua desligado (só a câmera).

## 2026-11-11 — TAAU: transparências medidas, máscara reativa adiada

- Cena `tools/debug/cenas/criar_cena_taau_transparente.py` (cubo vermelho Alpha Blend ~7 px/quadro) e medidor `tools/debug/medir_taau_transparente.py` (pixels de tinta fraca = rastro do histórico).
- 960x540, média de 6 prints, rastro (px): alpha 0,5 — sem TAA 0, TAA 595, TAAU 790 (cubo ~50 mil px); alpha 0,2 — 652 / 616 / 848; partícula aditiva pequena sobre fundo preto — 0 / 70 / 214 (cubo ~3,6 mil px, é a borda suavizada). Sem rastro visível em nenhum caso: o corte do histórico pela caixa de variância já segura.
- Máscara reativa (transparentes marcarem o pixel para o TAA usar menos histórico) fica adiada; refazer a medição se aparecer rastro em fumaça ou textura com UV animada.

## 2026-11-11 — TAAU: RCAS na apresentação

- A imagem do TAAU (já no tamanho da janela) vai para a tela pelo RCAS do FSR 1, com a mesma força (`RANGE_FSR_SHARP`); `RANGE_TAAU_RCAS=0` desliga para A/B. Sem EASU: a ampliação já foi feita pelo TAA.
- Medido (taau_modo.range, Balanced, diferença média para o nativo da mesma cena): parado 3,18→3,17, andando 2,60→2,51. O HUD composto também passa pelo RCAS, como no FSR 1.

## 2026-11-11 — TAAU: modo Upscaling na cena (Off/Quality/Balanced/Performance)

- Scene > Post-process > TAA > **Upscaling**: Off, Quality (77 %), Balanced (67 %), Performance (50 %). Gravado no arquivo (`SCENEFXSettings.taa_upscale`; arquivos antigos = Off).
- Vale só com o TAA ligado: `filterManager.taaEnabled = False` volta à resolução cheia. Em jogo: `filterManager.taaUpscale = 0..3`.
- A primeira cena decide a escala; com Dynamic Resolution ligada ela escolhe a escala (o painel avisa). `RANGE_TAAU` continua como sobreposição para testes.
- Estéreo ou HUD com filtro 2D próprio caem para FSR 1 (dica no campo).
- Medido (`artifacts/testes/taau`, carro parado, referência nativa da mesma cena): modo Balanced 3,07, igual ao caminho por `RANGE_TAAU` (3,08).

## 2026-11-11 — TAAU com cena de overlay (HUD) no tamanho da janela

- Quando a 1ª cena faz TAAU e há cenas de overlay sem filtros 2D ativos, o pipeline copia a imagem ampliada para
  um buffer do tamanho da janela (com o MSAA da cena, resolvido no fim; `RAS_ICanvas::NewWindowSizeOffScreen`)
  e desenha os overlays ali, com área/viewport das câmeras recalculadas no tamanho da janela. Texto e linhas
  finas do HUD saem como na resolução cheia.
- Overlay com filtro 2D ativo: o quadro todo volta ao FSR 1. Um filtro que liga no meio do quadro (clouds/flare
  do World, Camera FX) é pulado nesse quadro (`PostRenderScene(..., skipFilters)`).
- `GetSceneViewport` usa a razão render/janela (e não a escala) para `camera.setViewport` em pixels.
- Medido (`tools/debug/cenas/criar_cena_taau_hud.py` + `medir_taau.py --hud`): moldura amarela de 1 px do HUD com
  398 px amarelo puro no TAAU contra 392 no nativo e 10 no TAA + FSR 1.
- Revisão do Codex: filtro ativado durante o quadro (aceito, pulado); projeção de câmera com viewport em pixels
  calculada na área reduzida (parcial: mesma proporção a menos de arredondamento).

## 2026-11-11 — TAAU: efeitos depois dele em resolução cheia (sem exigir TAA como último passe)

- Correção da entrada abaixo: lá o TAAU **não ativava** (um passe desligado depois do TAA quebrava a condição
  "TAA é o último"); os números medidos eram de TAA reduzido + FSR 1.
- Agora os passes depois do TAA (lens flare, camera lens, filtros próprios, compositor) rodam no tamanho da
  janela num ping-pong próprio (`m_taauOfs`/`m_taauOfs2`); `RAS_ICanvas::SetFullResolutionOverride` faz
  `GetRenderWidth/Height` devolverem o tamanho da janela enquanto isso. FXAA é pulado (o TAAU já suaviza).
  Profundidade, `bgl_DataTextures` e `bgl_PreviousTexture` continuam na resolução reduzida: leia-as por
  coordenada normalizada (`texture(uv)`), não por `texelFetch` com pixel da janela (os efeitos da engine já leem
  assim).
- Filtro de reconstrução medido em pixels da janela (antes, em texels reduzidos: imagem macia).
- `RANGE_TAAU_PASSIVE=1`: escala reduzida com TAA comum + FSR 1, para comparar.
- Medido (`tools/debug/medir_taau.py`, 67%, diferença para o nativo com TAA no retângulo do carro; parado /
  andando): FSR 1 3,74 / 3,90; TAA + FSR 1 3,32 / 2,71; TAAU 3,07 / 2,32. GPU a 1080p: passe TAAU 1,45 ms
  (TAA nativo 1,28 ms), mas sem o FSR 1 no fim (1,0 ms) e com a cena a 45% dos pixels.
- Teste: filtro próprio depois do TAAU desenha linhas de 1 px da janela, e elas saem com 1 px.

## 2026-11-11 — Upscaling temporal (TAAU): prova de conceito com escala fixa

- `RANGE_TAAU=<escala>` (1 = 67%) renderiza a cena reduzida; com TAA ligado e como último passe, o próprio
  passe TAA (`RAS_TAA2DFilter.glsl`, `UpscaleMain`) desenha no tamanho da janela num offscreen próprio
  (`RAS_2DFilterManager::EnsureTaauOffScreen`), com histórico também no tamanho da janela; o pipeline entrega
  essa imagem a `RAS_Rasterizer::DrawOffScreen` no lugar da reduzida (o FSR 1 fica de fora pelo tamanho).
- Cada pixel da janela junta os 3x3 texels jitterados em volta, com peso pela distância (ideia do FSR 2, MIT);
  o peso do quadro atual cai quando a amostra está longe. Jitter Halton com `ceil(8/escala²)` fases (máx. 64).
- Só uma cena desenhada uma vez (sem overlay nem estéreo por olho). Sem TAA, `RANGE_TAAU` só reduz (FSR 1).
- Medido (`tools/debug/medir_taau.py`, carro listrado, 960x540, 67%, diferença para o nativo com TAA no
  retângulo do carro): FSR 1 3,66 parado / 4,19 andando; TAAU 2,90 / 2,91, sem rastro. GPU a 1080p (RX 6800M):
  passe TAAU 0,56 ms contra 1,16 ms do TAA nativo.
- Revisão do Codex aplicada: fases do jitter trocadas só no fim do quadro, cópia reduzida mantida para
  `bgl_PreviousTexture`, texel mais próximo limitado à imagem.

## 2026-11-11 — Build HLOD: Method "Sloppy" (meshoptimizer)

- `meshopt_simplifySloppy` pela nova `source/intern/ae_meshopt` (só no editor, por ctypes). Ignora topologia e
  funde partes próximas; material, UV e cor por vértice vêm do triângulo original mais próximo.
- 2,2x mais rápido que o Decimate e mais próximo da forma na cena de teste
  (`tools/debug/cenas/medir_hlod_sloppy.py`). Decimate continua padrão.

## 2026-11-11 — meshoptimizer: ordem dos triângulos para o cache de vértices

- `source/extern/meshoptimizer` (MIT, v0.22 sem modificação) e `BL_OptimizeDrawOrder`
  (`BL_BlenderDataConversion.cpp`): `meshopt_optimizeVertexCache` só nos índices de desenho
  (`m_primitiveIndices`) de arrays de triângulos com ≥256 tris cuja ordem não aparece (sem Alpha/Add/
  Alpha Sort, Depth Transp, wire ou nó Wireframe: `BL_DrawOrderMatters`). Lista de triângulos
  (`getPolygon`, física) e vértices intactos; nunca no rebuild por quadro do `BL_ModifierDeformer`.
- Roda no caminho cru antes de gravar o `.cooked`: com cache o custo é zero. Chave da malha versão 5, com
  o critério por slot e `RANGE_MESHOPT_OFF` (A/B). `RANGE_MESHOPT_LOG=1` mostra ACMR e tempo.
- Cena controlada (`tools/debug/cenas/criar_cena_meshopt.py` + `tools/debug/medir_meshopt.py`, 64 x 82 mil
  tris, RX 6800M): GPU `render.cameras` 5,83 → 5,29 ms (ordem do Blender, ACMR 0,94 → 0,65) e
  9,79 → 5,34 ms (faces embaralhadas, ACMR 3,0 → 0,66). Custo sem `.cooked`: 18-25 ms por malha de
  82 mil tris. `getPolygon`/`getVertex`/`rayCast` idênticos ligado/desligado, com e sem `.cooked`;
  material Alpha Blend não é reordenado. Revisão do Codex: transparente sem ZSort e chave por slot.



## 2026-11-11 — Nodes GLSL: recarregar o .glsl ao salvar

- `startup/glsl_node_reload.py`: a cada 1 s confere o mtime dos arquivos da GLSL Library usados por Texts;
  arquivo mudado e Text intacto (hash) → atualiza o Text e refaz os nós. Revisão do Codex: mtime só
  gravado depois de ler, comparação por diferença, Texts antigos protegidos e Texts linkados ignorados.

## 2026-11-11 — Nodes GLSL: @shading

- `// @shading` + `void node(inout Shade c)`: entradas e saídas Albedo, Normal, Roughness, Metallic,
  Emission e Alpha; Normal solto recebe a normal da superfície. Preset Wet Surface (categoria Shading).
- Revisão do Codex: no modo sem world space a normal solta precisava do sinal do Blender Internal
  (negada, como no Normal Map); conferido na viewport com o node em identidade.

## 2026-11-11 — Nodes GLSL: in_<nome>(uv) em outra UV

- Input ligado direto num Image Texture (Flat, sem mapping, Vector solto) é relido na UV pedida pelo
  sampler do próprio nó, com sRGB → linear, saída Alpha e luminância para `gray`; senão o valor do socket.
  Preset Box Blur (categoria Images).
- Correção (codegen): um atributo compartilhado (UV) era declarado com o tipo do primeiro nó que o lê; com
  Image Texture (vec3) e um nó GLSL de cabeçalho (texco_uv vec2) no mesmo material o shader não compilava.
  Agora cada leitura converte por componentes (`.xy`, `vec3(var, 0.0)`).

## 2026-11-11 — Nodes GLSL: parâmetro meshmap

- `@param x: meshmap(ao|curvature|thickness|normal|position)` reaproveita o slot de imagem, amostra sem sRGB
  e gera `mesh_x(uv)` com decodificação e valor neutro sem mapa. Preset Mesh Wear (categoria Mesh Maps).
- Correção (revisão do Codex): o limite de 4 imagens era checado pelo texto `": image"`; `x:image` sem
  espaço passava e escrevia fora de `info->images`. Agora a checagem usa o tipo já lido.

## 2026-11-11 — Nodes GLSL: parâmetro image e contagem de usuários de node->prop

- `@param <nome>: image` no formato com cabeçalho (até 4 por nó): botão de escolha no nó, `img_<nome>(uv)` no
  código. `GPU_link_script` recebe as imagens como `GPU_TEX2D` e `codegen_print_scripts` define `SCRIPT_IMG<i>`.
- Correção da engine: `node_free_node_ex` tirava usuários dos IDs de `node->prop` também ao liberar a cópia
  localizada do material, então uma imagem guardada no nó ia a 0 usuários a cada compilação e não era salva.
  Agora só `nodeFreeNode` tira (como os sockets), e duplicar/colar/separar do grupo soma com
  `nodePropIDUsersPlus`. Conferido: 3 compilações, duplicar, apagar a cópia, salvar e reabrir. Os dois pontos
  foram apontados ou revisados pelo Codex.

## 2026-11-11 — Nodes GLSL por arquivo (cabeçalho @name/@input/@param)

- O nó GLSL Script aceita o formato da spec "Formato de Node GLSL": cabeçalho de comentários (`@output`,
  `@input`, `@param` float/int/bool/color/enum, `@name`, `@category`) + `vec4 node(vec2 uv)`. É traduzido para
  uniforms `u_` + `main`, reaproveitando sockets, `@choice`, uniforms sem recompilar e erro com linha.
  Add > GLSL Library lista `presets/glsl_nodes/*.glsl` (Noise e Checker Tint de exemplo). Detalhes e limites em
  [shader-nodes.md](shader-nodes.md#arquivos-de-node-com-cabeçalho-2026-11-11). Análise de lacunas pelo Codex.
- Código: `node_shader_glsl_script.c` (`script_translate_header`), `bl_operators/node.py`
  (`NODE_OT_glsl_node_add`), `nodeitems_builtins.py`.

## 2026-11-11 — TAA: movimento de GPU Skinning

- Personagens com "RanGE GPU Skinning" passam a ter vetor de movimento da pose (paleta de ossos do quadro
  anterior em `prevBoneMatrices`, guardada por `RAS_MeshUser::GetPreviousBones`). Medido com
  `tools/debug/cenas/criar_cena_taa_skin.py`: rastro cai de +2,6 para +1,0 ponto de pixels cinza, igual ao
  objeto rígido. Skinning na CPU, instancing e partículas continuam sem vetor
  ([plano-taa.md](plano-taa.md#como-ficou-a-etapa-2-2026-11-11)).

## 2026-11-11 — TAA etapa 2: movimento por objeto

- Objetos que andam junto com a câmera (carro visto de trás) não borram nem deixam rastro com TAA. Materiais
  opacos escrevem num alvo extra (RGBA16F) o deslocamento no mundo desde o quadro anterior; o passe TAA soma
  esse deslocamento à posição reconstruída pela profundidade antes de reprojetar. Detalhes e limites em
  [plano-taa.md](plano-taa.md#como-ficou-a-etapa-2-2026-11-11).
- Código: `gpu_codegen.c` (saída `varmotion`, `USE_VELOCITY`), `gpu_shader_vertex.glsl` (`unfprevobmat`),
  `gpu_material.c` (`GPU_material_velocity_slot`, layout do launcher), `RAS_MeshUser` (matriz do quadro
  anterior), `BL_BlenderShader`, `KX_RenderPipeline` (contador de quadro e limpeza do alvo), `LA_Launcher`
  (attachment), `RAS_2DFilter*` e `RAS_TAA2DFilter.glsl` (`TAA_VELOCITY_SLOT`, `ge_TAAVelocity`).
- Revisado pelo Codex: aceitos a string quebrada, o contador antes das sondas, o layout único para
  overlays/LibLoad e a limpeza por cena; shaders Python próprios e ligar o TAA durante o jogo ficaram
  documentados como limites.
- Medido em cena controlada: pixels do carro que mudam entre parado e andando, 5,7-7,1% só com a câmera
  contra 0,4% com o vetor (igual a sem TAA). A/B: `RANGE_TAA_VELOCITY_OFF=1`. Falta aceite com janela.

## 2026-11-11 — Organização dos mapas de código

- Atualizadas as referências de linhas e tamanhos nos mapas de game engine e RNA Object com `tools/check_docs.py --fix`; a verificação passou sem erros ou avisos.
- `KX_FontObject`: a textura do atlas volta a ser consultada após a liberação do cache, evitando letras como retângulos brancos. O usuário confirmou o teste visual numa versão compilada após a alteração.

## 2026-11-11 — Performance Report: VRAM e uso da GPU

- O evento `memory` do Game Trace (módulo `runtime`) ganhou `vram`, `shared`, `gpu3d` e `igpu`, lidos uma vez por segundo numa thread própria (`CM_Trace.cpp`, `GpuSampler`). Windows: DXGI `QueryVideoMemoryInfo` (local/non local) e contador PDH `GPU Engine(pid_*engtype_3D)`, ambos por `LoadLibrary`, sem lib nova no link. Linux: `/proc/self/fdinfo` `drm-*` (AMD/Intel; o driver NVIDIA não escreve). Web fora. Ideia tirada do gputaskman (MIT), sem código dele.
- Relatório: gráfico GPU (VRAM + uso 3D 0-100%) na seção Memória com legendas, quadros "Pico de VRAM" e "Uso 3D da GPU", dicas de limite GPU x CPU e de VRAM transbordando para a memória do sistema. Traces antigos geram o relatório como antes.

## 2026-11-10 — Material Atlas com paleta de cores

- Material Atlas ganhou modos Auto, Palette e Bake. Auto olha os materiais do objeto: só cores lisas usa Palette; com textura usa o Bake de antes. O painel mostra o resumo (materiais na paleta x no bake) e o motivo de cada material que precisa de bake.
- Palette (`material.anastacio_palette_atlas`, `bl_operators/anastacio_palette_atlas.py`): uma imagem 256x256 por cena (`AnastacioPalette`, quadrados de 8 px, até 1024 cores) e `AnastacioPaletteData` (Roughness/Metallic/Specular). A UV `AnastacioPalette` aponta cada face para o centro do quadrado da sua cor, então a cor nunca vaza para o vizinho. Vale para PBR (Principled, Principled + Emission, Mix com Transparent BSDF para alpha) e legado sem texture slot. Transparentes vão para `AnastacioPalette_Alpha`. Objetos convertidos depois reaproveitam as cores e os materiais de resultado, o que ajuda o Static Batch. Restore Original Materials desfaz.
- Bake em objeto misturado: materiais Principled sem nada ligado nos mapas viram quadrados exatos numa faixa embaixo do atlas (`use_palette_cells`, ligado por padrão), sem gastar área de bake.
- Objeto misturado com material liso transparente: o Auto deixa essas faces fora do bake e as coloca no `AnastacioPalette_Alpha` da cena (`skip_slots` no bake nativo). Resultado: 2 materiais, Restore desfaz.
- Testes: `tools/test_palette_atlas.py` e `tools/test_palette_atlas_mixed.py`; `tools/test_material_atlas.py` continua passando. Falta aceite visual no jogo.

## 2026-11-09 — UI Tree e notas do microfone

- UI Tree: corrigido `Cannot add node of type RangeUIProgressBar` (nó registrado herdando de outro); campo Width; alça do widget ao lado da prévia; Translation Key em Label e Button (`locale/translations.csv`); imagem no Button com tintas por estado; Change Scene lista as cenas; imagem escolhida ganha fake user para não sumir ao salvar.
- Microfone escolhido em Record > Select Microphone vale para a UI Tree no jogo; nome inválido cai no padrão do sistema.
- Detector YIN em `audaspace/util/PitchDetector`, `Microphone::getPitch()`, `aud.Microphone.pitch`, `Range.audio.microphonePitch()` e `microphoneNote(a4=440.0)`; nó Tuner na UI Tree; demo `tools/debug/cenas/criar_demo_bolinha_voz.py`. Teste sintético em `tests/pitch` (pior acerto 3,84 cents com harmônicos, 0,35 ms por análise).

## 2026-11-09 — Editor Mind Map (versão 1)

- Mind Map: painel lateral `N` com texto, nota, cor, ícones, tarefa e vínculo da ideia; painel `T` com as ferramentas e o visual da caixa (cor de fundo `BACKGROUND_COLOR`, cor do texto e formato caixa ou linha `STYLE="fork"`, como no FreeMind). Tarefa passou para `Shift+T` e nota para `Shift+N`.
- Mind Map: menus Map, Edit, Idea, View e Help, guia rápido e faixa de atalhos no topo (botão `Hints` desliga). Buscas de enum mostram o ícone do item. Ícone novo `MINDMAP` nos três estilos (`tools/icons/make_mindmap_icon.py`).

- Mind Map: exportar o mapa inteiro em PNG, selecionar várias ideias com `Shift+clique` e vínculo que continua válido depois de renomear o alvo.
- Mind Map: busca por texto e nota (`Ctrl+F`, `F3`), abrindo ramos dobrados; copiar, recortar e colar ramos pela área de transferência (`Ctrl+C`, `Ctrl+X`, `Ctrl+V`), com linhas de texto virando ideias.
- Mind Map desenha ícones reais da engine e permite buscar qualquer um deles (`I`, atributo `ANASTACIO_ICON`).
- Versão 2 do Mind Map: vínculo de ideia com objeto, cena ou texto (`L`, `O` ou clique em `>`) e tarefas com progresso por ramo (`T`), em atributos `ANASTACIO_LINK` e `ANASTACIO_TASK` do `.mm`.
- Área nova `Mind Map`: mapas no formato FreeMind `.mm`, guardados em datablocks `Text`, com leitura e gravação que preservam o que o editor não conhece.
- Desenho com raiz central e ramos para os dois lados; zoom, pan e `Home`. O desfazer global cobre as edições.
- Teclado: `Insert`, `Enter`, `F2`, `Delete`, setas, `Espaço`, `N`. Mouse: selecionar, arrastar para outro pai ou reordenar, duplo clique, menu do botão direito, indicador de dobra.
- Cor, ícone e nota por ideia; novo mapa, importar e exportar `.mm`. Plano em `docs/plano-mind-map.md`; testes em `tests/mindmap`.

## 2026-11-09 — Versão 0.7.1 em preparo

- Versão no executável, no About e nos scripts de release; notas em `docs/release-notes-0.7.1.md`.

## 2026-11-09 — Editor: valores de material e slots de textura sem recompilar shaders

- No editor, Diffuse, Specular, Alpha, Emit, Hardness, Ambient, Translucency, Mirror e os fatores/Offset/Size/Rotation dos slots só redesenham; os ramos que pulavam código por valor padrão ficam ligados nos shaders do editor.
- Shaders do editor (`values_live`) não são reutilizados pelo jogo: o Play no editor volta a compilar shaders dobrados, como o player.
- Continuam recompilando: Normal Factor, Ambient/Translucency Factor, parâmetros de textura procedural e demais campos que mudam código.
- Medição: `tools/debug/cenas/medir_valores_vivos.py` (~3 ms por ajuste). Aguardando aceite visual.

## 2026-11-09 — Editor: valores de lâmpada, sombra e mundo sem recompilar shaders

- Materiais vêm com Constant Lamp/World/Mist ligados, então os ajustes ainda recompilavam tudo. No editor esses valores agora são sempre uniforms; no jogo continuam fixos (`GPU_material_lamp_values_live_set`, desligado pelo `LA_Launcher`).
- Só redesenham: Distance, atenuações, Sphere, Color, Energy, Gamma/Size da Area, Hemi Cutoff, Cutoff Threshold, Radius, Spot Size, Shadow Color, Bias, Slope/Bleed Bias e valores do mundo/névoa.
- Continuam recompilando: Soft da sombra, Clip, tamanho do buffer, Frustum Size, tipo/forma/método/filtros, Environment Color e Environment Energy ao entrar/sair de 0.
- Aceite: Distance e Sphere na Hemi e Distance/Gamma na Area confirmados pelo usuário com janela.

## 2026-11-08 - Testes da engine no Linux; Save As Runtime leva lib/

- `tools/testes_engine` roda no Linux: usa o pacote mais novo de `build-linux/dist` (extraído em `artifacts/testes/pacote`) e abre na tela real com GPU; `ANASTACIO_TELA_VIRTUAL=1` usa Xvfb/Xephyr (llvmpipe, ~13 FPS: física e animação por frame falham).
- Save As Runtime no Linux não copiava `lib/` nem `*.so`: o jogo exportado não abria (`libOpenColorIO.so.1`). Agora copia; o player acha por `$ORIGIN/lib`.
- Caso novo `jogo_microfone_real` (OpenAL com o dispositivo do sistema). `jogo_fisica` pega o plano criado, não o "Plane" da cena padrão do pacote Linux. `rodar.py` cria a pasta de saída.
- Linux (Intel RPL-P, pacote 0.7.0 com o addon corrigido): 16 de 16 OK. Microfone físico gravou WAV válido; nível 0 (entrada muda ou silêncio).

## 2026-11-08 - Versão 0.7.0 em preparo

- Versão no executável, no About e nos scripts de release; notas em `docs/release-notes-0.7.0.md`.

## 2026-11-08 - Compatibilidade de addons 2.7x e 2.8+

- `bpy.utils.register_module`/`unregister_module` restaurados (ja faltavam na Range 1.6 original); a lista e guardada no registro porque consultar classes ja desregistradas derruba o Python.
- Propriedades por anotacao ja eram aceitas pelo `register_class` em C (`bpy_rna.c`). Apelidos `context.preferences`, `Object.select_get`/`select_set`.
- Sprytile 0.4.6 (Jeiel Aranal, com ajustes de Anastacio Games) incluido em `addons/SpryTile`, desativado por padrao: previa com contorno, escolha do grid pelo material do objeto, modulos sem carga dupla, correcoes de raycast e de Python 3.11, updater removido.
- Sprytile 0.4.5 ativa, desativa e reativa sem alteracao. Addons que exigem `gpu_extras`, `gpu.types` ou `WorkSpaceTool` (Sprytile 0.5.25) seguem fora.

## 2026-11-08 - Microfone (jogo, editor, Web e Android)

- Núcleo `aud.Microphone` com backends OpenAL, WebAudio e Test; `aud.voice_fx`, `aud.edit`, `aud.peak`, WAV próprio.
- Jogo: `Range.audio.microphone*`, `playVoice`, `playLive`; sensor Microphone, atuador Voice, nós e peças de UI.
- Web/Android: `getUserMedia` + AudioWorklet, opção Microphone no export, `RECORD_AUDIO` só quando o jogo usa.
- Editor: gravar e Ajustar Som no atuador, nó, Sequencer e evento Dialog; Record Voice no Rec Play.
- Builds desktop e Web OK; testes em background com o backend Test. Falta aceite com microfone físico.

## 2026-11-07 - Automatic Occluders aprovado com janela

- Cena jogável `criar_cena_visibilidade.py -- saida.range aceite` (W/A/S/D, setas, contador de FPS): nada some
  nem pisca ao andar e virar nas portas, paredes mantêm a colisão. Aprovado pelo usuário.

## 2026-11-07 - Use Frame Rate: descrição corrigida

- O texto dizia que desligar renderiza o máximo de quadros possível; não é verdade desde a Range original: o
  jogo sempre espera pela taxa de lógica (`KX_KetsjiEngine::UpdateSleepTime`) e o flag só escolhe o passo da
  física (`ProceedDeltaTimeCar` x `ProceedDeltaTime`, em `KX_SimulationPipeline`). Comportamento mantido; texto e
  traduções corrigidos. Para medir sem limite, suba o FPS de lógica da cena (ex.: 1000), como fazem
  `criar_cena_benchmark_kx10.py` e `criar_cena_visibilidade.py`. As medições antigas de `medir_fsr.py` ficaram
  presas em 60 FPS e não comparam os upscalers.
- Scene Doctor: dica para ligar Automatic Occluders (>= 150 malhas e >= 8 paredes/prédios candidatos).

## 2026-11-07 - Automatic Occluders

- Nova opção em Scene > Culling: malhas estáticas grandes, opacas e simples viram occluders no load sem perder
  a colisão; no jogo a oclusão liga/desliga sozinha contando, a cada 30 quadros, quantos objetos ela esconde.
  Prédio de salas com GPU 8x: 5,1 → 3,75 ms; cena aberta desliga sozinha. Detalhes em
  `docs/plano-visibilidade-portais.md`.

## 2026-11-07 - Estudo de código aberto: OIDN com normal e PVS descartados

- OIDN guiado por normal (albedo branco) no Baked Lighting: sem ganho medido (RMSE 0,103 x 0,104); não aplicado.
  Só reavaliar com OIDN >= 1.3 (filtro RTLightmap).
- PVS/portais (ideia do Quake/Doom 3): medido com `tools/debug/cenas/medir_visibilidade.py` num prédio de 36 salas;
  o Occluder herdado desenha 50 objetos contra 239 de um PVS ideal por sala. Plano descartado, registro em
  `docs/plano-visibilidade-portais.md`; segue o Occluder automático.

## 2026-11-07 - Referência velha de logic brick no Python

- Trocar `actuator.type`/`sensor.type`/`controller.type` realoca o data; a variável Python antiga mantinha o subtipo velho e gravava em memória de tamanho errado (crash, herdado do upstream). `pyrna_struct_validity_check` agora compara com o subtipo atual e lança `ReferenceError` pedindo para pegar de novo do objeto.

## 2026-11-07 - Lote 5: Dope Sheet Cache File e cutscene

- Dope Sheet no modo Cache File filtrava o `bDopeSheet` como canal (`ANIMCONT_CHANNEL`), lendo memória do tipo errado; agora usa `ANIMCONT_DOPESHEET`.
- Cutscene: remover a última sequência ou evento deixava o índice ativo em -1; agora fica em 0.

## 2026-11-07 - Lote 4: curve.draw, UV Follow Active Quads e painéis

- Crash: `curve.draw` chamado por script sem traço lia fora do buffer no fitting; agora cancela.
- `uv.follow_active_quads` só aparece em Edit Mode (dava ValueError em Object Mode).
- Painéis Sky/Sun/Night do World: poll e draw usam o mesmo mundo; `properties_game_physics.py` lê `use_start_asleep` do objeto.
- Conferido no editor invisível; varreduras de render, menus/painéis e física sem outros crashes.

## 2026-11-07 - Lote 3: Logic Tree, UI Tree, receitas de material e World

- Logic Tree: cadeia de "Then" sem gatilho é cortada até o fim (antes sobravam regras da cadeia); erro no meio do compile grava o registro, para os bricks não ficarem órfãos; Convert to Nodes grava o nome do estado e copia todos os valores dos bricks (antes perdia os iguais ao padrão do nó).
- UI Tree: Bake ignora nó de ação/Reroute/Frame dentro da Screen (quebrava); evento ligado por Reroute chega à ação; Setup Game Logic funciona sem objeto ativo.
- Material from Texture Set: reconhece nomes com resolução/variante (`metal_plate_diff_4k`), o último nome de mapa vence ("metal" no nome não vira Metallic) e o prefixo não pega conjunto vizinho; preset opaco desliga o Alpha herdado.
- `world.atmosphere_reset`, `flare_sun_set` e `game_header_add/edit` usam o mundo da cena fora do Properties (davam traceback no F3).
- Conferido no editor invisível.

## 2026-11-07 - Lote 2 de bugs achados pelos agentes de teste

- Crashes: Shift+]/[ (Activate Same Type) no Node Editor sem nó ativo; redo de passo Sculpt com objeto ativo que não é malha; `vertex_group_fix`/`vertex_group_lock` usavam o objeto ativo em vez do objeto do contexto que o poll valida.
- Remover um Animation Event ajusta o índice dos sensores Animation Event que apontavam para eventos seguintes (antes o sensor ficava mudo).
- Import de texto com erro de sintaxe vira ImportError em vez de SystemError.
- Clip Editor "Copy as Default" (TypeError float→int) e ícones inválidos do Track Tool (`check_ui_icons` voltou a 0).
- Conferido no editor invisível: cada caso reproduzido cancela ou segue sem crash; varredura `object.` sem crash.

## 2026-11-07 - Crashes achados pela varredura de operadores

- `outliner.parent_drop` sem pai ou filho válido, `node.select_grouped` sem nó ativo e `object.skin_armature_create` sem malha ativa usavam ponteiro inválido; agora cancelam.
- Conferido por repetição no editor: os dois primeiros cancelam com erro tratado e a varredura `object.` passa pelo terceiro sem crash.

## 2026-11-07 - Rec Play: botões não herdam o modo do clique anterior

- Watch, Movie e Rerecord ficavam memorizados no operador: depois de um Watch, Record e Rerecord só assistiam, e depois de um Rerecord, Record substituía o Take. As três opções agora valem só para o clique delas.
- Conferido com arrastes e cliques reais no Rec Studio: Park, Hero, Run, Record, Watch, Rerecord, Undo e Record depois de Watch.

## 2026-11-07 - Rec Play: evento acompanha o nome do Take

- Renomear um Take agora renomeia também o evento PLAY_TAKE que tinha o nome antigo. Nome digitado à mão no evento é mantido.

## 2026-11-07 - Minimap: Show on Minimap com cor por objeto

- Painel Minimap na aba Object: liga o marcador do objeto sem digitar propriedade e dá cor própria (`minimap_color`, `#rrggbb`, que um script pode trocar no jogo). Sem cor própria vale Markers do nó.

## 2026-11-07 - Rec Play: animação do Take em sincronia com o corpo

- Com Generate Keyframes, ator que ficou parado antes de animar tocava o NLA adiantado (28 quadros no teste) e a animação acabava antes do corpo. O relógio do NLA agora começa junto com o Take, mesmo antes da primeira faixa. `playNLA` por script não muda.

## 2026-11-07 - Minimap: Bake pede .range salvo

- Add > Minimap e Bake Map Image recusam cena nunca salva, com mensagem clara. Antes o PNG ia para a pasta temporária e o mapa ficava branco no jogo. Add > Minimap sem Bake continua permitido.

## 2026-11-07 - UI Tree: primeiro menu depois do Minimap

- O template Menu agora abre ao iniciar quando entra depois de Add > Minimap: o primeiro menu da árvore preenche `ui_screen` vazio e desliga `ui_hud`. Com menu anterior, a escolha do projeto é mantida.

## 2026-11-06 - Rec Play: correções da revisão

- Take sem amostras não prende mais o ator: quem tem clipes, Action ou tracks segue em reprodução até o fim e devolve física e lógica; quem não tem nada não é tocado.
- Filho que só anima guarda amostras, então a animação toca no Watch com Generate Keyframes desligado. Objeto preso a osso não ganha mais Action.
- Skip de cutscene leva os Takes dela à pose final, inclusive os pendentes e os que continuam depois de a sequência acabar; Stop e Restart os encerram. Takes de `play_take` por script não são afetados.
- Ator escondido por Activity Culling volta a aparecer durante o Take.
- Remover Take fica bloqueado na UI ao vivo; o painel Rec Studio só aparece na tela Rec Studio; renomear Take atualiza as cutscenes e mantém o nome único.
- Amostras seguem o pai do editor mesmo com `setParent`/`removeParent` em jogo, e o limite entre clipes acompanha o Fixed Rate.

## 2026-11-06 - Textura de fundo no tema

- Tema > User Interface ganhou **Background Texture**: imagem seamless repetida nos painéis e headers, com Strength, Scale e Tint, e menu Presets com Clouds, Marble, Wood, Voronoi e Stucci.
- As texturas prontas ficam em `datafiles/ui_textures` e são geradas por `tools/criar_texturas_ui.py` com as fórmulas de textura da engine. O tema guarda `ui_textures/<nome>.png`, relativo à instalação.
- As coordenadas seguem a posição na janela, para não haver emenda entre regiões. Engines sem os campos ignoram os atributos do XML; preferências antigas recebem os padrões sem textura ligada.
- Caixas Menus, Panels, Buttons e Editors liberam a textura em menus e popups, painéis, botões comuns e caixas, e nas áreas de Logic Bricks e Outliner. Começam desligadas.
- A 3D View, amostras de cor, sliders, campos, tooltips e busca ficam sem textura. Aceite visual com janela em 2026-11-06.

## 2026-11-06 - Rec Play: Fases 9 e 10 (kit de conteúdo e API Python)

- Asset Browser: Actions agora têm miniatura (`bAction.preview`, campo novo no DNA, exige rebuild limpo) renderizada numa pose do meio.
- Soltar uma Action define `ae_rec_action` no ator sob o cursor. Se o cursor pegar algo que não é ator, como o chão, vale o ator ativo. Soltar um personagem no Rec Studio já o marca como ator e o ativa.
- As abas Scenery, Characters e Actions são exclusivas (`file.rec_studio_tab`): `filter_id` é conjunto e seus botões somavam filtros.
- Kit em `release/datafiles/rec_kit`, gerado por `tools/criar_rec_kit.py`: 3 personagens, 6 ações e 4 cenários. O Rec Studio abre nele quando o usuário não tem biblioteca.
- API: `scene.takes`, `scene.play_take(nome)`, `obj.play_take(nome)`, `obj.stop_take()`, `obj.is_playing_take()`. Referência em [rec-play-api.md](rec-play-api.md).
- Lógica e física do ator voltam quando o Take acaba ou é interrompido.
- Testado com mouse real e no Runtime. Pendente: aceite visual do usuário.

## 2026-11-06 - Rec Play: Fase 7 (Take em DNA, reprodução exata)

- O Take virou DNA da cena (`MotionTake`, com versão), em `scene.ae_rec_takes`. Guarda a pose amostrada de cada ator e os trechos de Action como eventos; o vínculo com o objeto é por ponteiro, então renomear não quebra.
- Repetição e Play Take seguem as amostras: distância até a trajetória gravada de 0,00001 m, incluindo filho. As amostras ficam no espaço do nó de `parentinv` que o conversor cria.
- Generate Keyframes desligado agora cria Take, sem Action. Takes antigos (propriedades da cena) migram ao abrir e repetem pela Action.
- No Play Take o ator fica sem lógica enquanto repete e a recupera no fim. Pose por osso: formato reservado, captura ainda não feita, então IK e scripts em ossos não são gravados.

## 2026-11-06 - Rec Play: Fase 6 (filme)

- Botão **Movie** toca os Takes como o Watch e salva a área do jogo em vídeo, com som, pelo Screencast, na pasta do arquivo. O Watch não mostra contador, para a imagem sair limpa.

## 2026-11-06 - Rec Play: Fase 5 (camadas, Watch e Rerecord)

- Ao gravar, quem não está marcado repete o Take mais recente dele, com a lógica desligada e sem colidir por padrão (`Play Other Takes`, `Collide on Replay`).
- **Watch** toca todos os Takes no jogo sem gravar e fecha no fim do mais longo. **Rerecord** grava de novo os atores do Take selecionado e o substitui, sem depender das marcas.
- Com Takes na cena, gravar e assistir voltam ao primeiro frame antes de começar.
- Character repetindo sai da física (`SuspendPhysics`), também no evento Play Take. `UpdateActivity` respeita a marca de repetição.

## 2026-11-06 - Rec Play: Fase 4 (controle rápido e contagem)

- Contagem (`Countdown`, padrão 3 s) com o mundo congelado: o Take começa da primeira pose. Sair durante a contagem, por Esc ou F10, cancela sem criar Take.
- Ator marcado sem sensores, controladores nem componentes anda com WASD ou setas: W/S andam e A/D giram. Vale para objeto simples, corpo rígido e Character. Câmera fica de fora.
- A Action escolhida no painel toca em loop na armature do ator enquanto ele se move e vira faixas de NLA. `Walk Speed` e `Faces -Y` ficam em Advanced.
- Aviso REC pisca. Teste com teclas reais: `tools/debug/editor_rec_wasd.py`.

## 2026-11-06 - Rec Play: Fase 3 (personagem completo)

- Ator agora inclui os filhos. Filho parado em relação ao pai não gera Action.
- Armature grava as Actions que tocaram: cada trecho vira uma faixa no NLA, em track `Rec_<n>_<camada>`. Takes diferentes ficam em tracks diferentes, e Use Take e Play Take silenciam os outros.
- Play Take toca as faixas com `playNLA`, ainda muda o mute das tracks nos dados carregados.
- Teste no runtime com armature com malha: erro mediano 0,0000 na pose do osso, com loop e troca de Action; o osso entra um passo depois dos objetos. Armature sem malha não atualiza a pose no jogo.
- Não gravado: Action de forma (shape key), IK e pose por script.

## 2026-11-06 - Rec Play: Fase 2.6 (Play Take no Cutscene)

- Evento `PLAY_TAKE` no Cutscene e botão Add to Cutscene no Take, que cria a sequência se preciso e coloca o evento depois dos Takes já presentes.
- No jogo, `KX_Scene::PlayMotionTake` lê o Take das propriedades da cena, suspende a física dos atores e toca as Actions na camada 7. A física não volta sozinha no fim do Take.
- O jogo lê a rotação de objeto como Euler XYZ, então a gravação passa o ator para XYZ. Antes, ZXY tocava certo no editor e errado no jogo.
- Teste: gravar, Add to Cutscene e tocar no runtime contra o registro do jogo, erro máximo de 2,2 mm em posição e 0,001 na matriz, com Cubo físico, Girador e Filho.

## 2026-11-06 - Rec Play: Fase 2.5 (Takes e duração)

- Take agrupa as Actions de uma gravação: lista no painel (`Scene.ae_rec_takes`, sem DNA novo), Use Take, apagar e Replace Selected Take.
- Max Duration encerra a gravação sozinha; contador REC no topo da tela pelo ImGui (`KX_DebugMode::RenderRecordOverlay`).
- Teste com janela por dados: limite de 2 s e 1 s, substituição, Ctrl+Z e Use Take OK. Aparência do painel e do contador sem aceite visual do usuário.

## 2026-11-06 - Rec Play: Fase 2 (captura e Action)

- Rec Play grava os atores marcados (ou o objeto ativo) e, ao sair do jogo, cria uma Action `Rec_<objeto>` por ator, com chaves lineares simplificadas e Ctrl+Z.
- O buffer fica em `BKE_motion_record` porque as cenas do jogo são destruídas ao sair. A captura roda em `KX_SimulationPipeline::Update`, com relógio único que para em cena suspensa.
- F10 encerra a gravação mesmo com sensor na tecla de saída; qualquer saída salva. Rec Play recusa cena com multiplayer.
- Filho de objeto móvel: cada amostra guarda também a matriz do pai no jogo, porque o pai do editor fica parado na conversão.
- Teste com janela (`tools/debug/editor_rec_play.py`, cena `tools/debug/cenas/criar_cena_rec_play.py`): 300 passos, Action tocada no editor contra a matriz real do jogo, erro máximo de 2,4 mm em Cubo físico, Girador em ZXY e Filho; duas gravações convivem e Ctrl+Z desfaz a segunda. F10 e Esc não entraram nesse teste automático.

## 2026-11-06 - Distance Culling em box e exemplos de KX_LightObject

- Cull Distance e Glow Scale da luz agora ficam em um box. O plano de brilho já existia: com Glow Scale 1 ele sai pequeno demais de longe; com valor alto, aparece no jogo (conferido com janela).
- `KX_LightObject` no `.rst`: explicação da Lamp e dos tipos, mais exemplos comentados. Os exemplos não foram rodados no jogo.

## 2026-11-06 - Tamanho da sombra com presets

- Campo Size da luz virou menu Low/Medium/High/Very High (512 a 4096) e Custom, inclusive nas cascatas Near, Medium e Low.
  O menu só grava em `shadow_buffer_size` e nos tamanhos das cascatas; valor fora da lista aparece como Custom.
- `light.shadowMapSize` continua sem arredondar para múltiplos de 16: não há ganho, e a leitura mudaria o valor pedido.
- Teste em segundo plano dos valores OK; falta conferir o painel com janela.

## 2026-11-06 - Rec Play: Fase 1 (botão, ícone e flag)

- Botão **Rec Play** com ícone próprio `REC_PLAY` no cabeçalho, na barra flutuante e no painel Motion Recording
  (Experimental). `VIEW3D_OT_game_record` inicia o jogo como o Play e liga a chave `rec_play`, sem DNA; ainda não grava.
- Com a chave ligada o Live UI fica desligado, e o operador entra na lista de bloqueio do jogo ao vivo.
- Plano revisado contra o código: nova ordem das fases e regras técnicas em [gravação de movimento](gravacao-de-movimento-plan.md).
- Painel "Player" renomeado para "Play Game".

## 2026-11-06 - Motion Recording: painel na aba Render

- Painel **Motion Recording** (`RENDER_PT_game_motion_record`) em Properties > Render, categoria System, logo depois de
  Player: atores (`Object.ae_rec_actor`), câmera, contagem, amostragem, keyframes/simplificação e camadas.
- Propriedades `Scene.ae_rec_*` em `bl_operators/anastacio_motion_record.py`, salvas no `.blend`. Ainda só configuração:
  o botão Rec Play e a captura em C++ são as próximas fases ([plano](gravacao-de-movimento-plan.md)).
- Painel simplificado em três passos (personagem, ação `Object.ae_rec_action`, Rec Play); opções técnicas em
  Advanced, fechado por padrão.
- Só sintaxe e ícones conferidos aqui (Linux, sem build); falta abrir o painel no editor.

## 2026-11-05 - KTX2 HQ: cor em UASTC por imagem

- `Image.save_ktx2(high_quality=True)` grava cor em UASTC: mesmo formato na GPU, sem os blocos do ETC1S em degradês. Em 64x64 de
  degradê, erro médio de 0,0118 para 0,0012 e arquivo 55% maior.
- Caixa `KTX2 HQ` por imagem no Prepare Textures, guardada na propriedade `range_ktx2_high_quality`, que entra na chave do cache.
  Sem ela o arquivo sai idêntico; normal map ignora a opção.

## 2026-11-05 - Light Probe Volumes: corrida real na Pista_4 e luz guardada

- Checagem de objetos movidos em uma passada para todos os volumes (era uma por volume, ~140 ms por segundo com 119). Peças presas
  a objeto dinâmico ficam fora da captura.
- Com vários volumes: uma sonda por quadro, e volumes a até 120 m da câmera primeiro. Pista_4 foi de 39 para 60 fps (RX 6800M).
- `RANGE_PROBE_VOLUME_BAKE`: corridas normais acumulam os volumes prontos em `<cena>.probes`; a rodada seguinte lê o arquivo e
  captura só o resto. Testado com 10 volumes lidos e 23 de 119 salvos. GPU integrada não captura ao vivo (ainda sem teste).

## 2026-11-05 - Web: Static Batch deslocado pela posição do objeto de referência

- Na Web a matriz do objeto vai ao shader por uniform, e o lote mandava a do objeto de referência sobre vértices já em coordenadas
  do mundo: tudo andava a posição dele. `RAS_DisplayArrayBucket::RunBatchingNode` agora manda identidade na Web e no perfil core.
  O PC (compat) não muda.
- Visto no celular com dois planos em x = ±1,1 (`criar_cena_ktx2_gpu.py`); referência perto da origem escondia o erro.
- KTX2 (marca de normal map e orientação) aceito com janela no PC e no celular (Adreno 660). Resta a opção de qualidade: ETC1S
  marca blocos em degradês suaves.

## 2026-11-05 - i18n: textos novos desde 01/11 em pt_BR, es e ru

- Nova tabela `translations_features.py` (349 textos): Wet Surfaces, Track Tool, Light Probe Volume, regras novas do Scene Doctor,
  Game Trace, Minimap, UI Tree, casas brasileiras e textos soltos. es/ru pedem revisão nativa.
- Tooltips e mensagens em português no código passaram para inglês (`range_track`, `range_ui_tree.py`). As mensagens do
  `range_ui_tree.py` agora usam `pgettext_tip`. Os erros internos de `range_track` ficam em inglês, sem tradução.
- A varredura dos arquivos alterados caiu de 359 para 45 textos sem tradução: nomes próprios, siglas e palavras iguais nos idiomas.

## 2026-11-05 - KTX2: normal map por marca no arquivo e orientação das linhas

- `imb_ktx2_write` agora chama `basis_compressor` direto, com os mesmos ajustes de `basis_compress2`, que não aceita key/values.
  Grava `KTXorientation = ru` em todo arquivo e `AnastacioNormalXY = 1` nos normal maps. Os blocos comprimidos saem idênticos
  aos de antes (conferido por hash em cor, alfa e normal).
- `ktx2_api.cpp`: só a marca define normal map, com a mesma regra em `imb_load_ktx2` e `imb_ktx2_decode_rect`. UASTC sem marca é
  cor comum, com alpha conforme o arquivo.
- Arquivo sem `KTXorientation` segue o padrão KTX2 (de cima para baixo) e é invertido ao carregar: pixels por `flip_rows`, BC1/BC3
  por `FlipDXTCImage`. ETC2/ASTC não têm inversão de blocos, então esse caso decodifica para RGBA e avisa no console.
- Compatibilidade: `KTX2_VERSION` passou para v2, o que refaz `//textures_ktx2/` e os pacotes no próximo export. Um pacote já
  exportado leva o próprio runtime e segue coerente. Se um `.ktx2` antigo for aberto por um runtime novo, o normal map vira cor com
  aviso no console (`warn_old_normal`) e a cor antiga (ETC1S) aparece de cabeça para baixo, sem aviso: nada a distingue de um
  arquivo de fora.
- Testes em background: `tools/debug/cenas/testar_ktx2_marca.py` e `ktx2_externo.cpp`. Falta o aceite visual com janela e o teste
  Web e celular.

## 2026-11-05 - Light Probe Volumes: orçamento de captura compartilhado (Track Tool P3)

- Os volumes dividem um só orçamento de faces por quadro, do mais perto da câmera ao mais longe
  (`KX_TextureRendererManager::RenderVolumes`, `KX_ProbeVolume::BoxDistance`). Cena de 20 volumes: de ~18 fps nos primeiros
  3 s para 60 fps; a luz completa passa a demorar mais. `RANGE_PROBE_VOLUME_OWN_BUDGET=1` volta ao modo antigo para medir.

## 2026-11-05 - Game Trace: sugestões aplicáveis no Scene Doctor (Trace Doctor, etapa 2)

- O trace grava `physics`, `parent` e `logic` em cada `object` e `auto_static_batch` em cada `scene_load`
  (`BL_Converter.cpp`). Com isso a regra de Static Batch do relatório passa a disparar (só em cena com o Auto
  Static Batch desligado; objetos estáticos sem lógica nem pai).
- O relatório grava `sugestoes.json` com as correções seguras: Static Batch e Load Mode "With Scene" de objeto
  On Demand convertido no jogo. O Scene Doctor ganhou **Game Trace...**: abre o arquivo e mostra cada sugestão
  com Fix e Revert, conferida de novo no `.range` aberto.
- Teste em background com `tools/debug/cenas/criar_cena_trace_doctor.py`: sugestões certas, Fix salvo no arquivo,
  Revert volta. Aceito com janela pelo usuário no mesmo dia.

## 2026-11-05 - Docs: chaves wet_* do setWeather no rst do KX_WorldInfo

- `bge.types.KX_WorldInfo.rst`: `setWeather`/`getWeather` listam as chaves das superfícies molhadas da chuva
  (`wet`, `wet_smooth_quality`, `wet_darkness`, `wet_gloss`, `wet_distance`, `wet_dry_time`, `wet_smooth_*`),
  que o C++ já aceitava (363ee888, b6b02bc0) mas a referência da API não mostrava.

## 2026-11-05 - Web: carga KTX2 x DDS medida; limite de FPS sem espera ativa

- Cena `tools/debug/cenas/criar_cena_web_carga.py`: 6 cubos, 12 texturas 2048 (cor + normal map), export Web em
  KTX2 e DDS. Chrome headless no PC, sem rede: download 7,9 MB (KTX2) x 50,9 MB (DDS); texturas carregam em
  2,6 s (KTX2 transcodificado para BC) x 0,84 s (DDS); 3,2 s x 1,1 s sem compressão na GPU. VRAM estimada pelo
  formato: ~48 MB nos dois no PC; no celular ~48 MB (KTX2 → ETC2) x ~256 MB (DDS decodificado para RGBA).
- `KX_KetsjiEngine::WaitUntil` volta na hora na Web: sem threads o sleep é laço, e o limitador prendia a thread
  da página (~6,6 s de 8 s girando o relógio). O laço do `LA_Launcher` pula os rAF que chegam antes do próximo
  quadro do jogo: 60 FPS continuam 60 em tela de 120 Hz; thread principal ~86% ociosa (04c23849).
- Cena DDS/KTX2 de teste: cubos com UV e normal map não preta (2fbaba66). Linux pendente (roadmap).

## 2026-11-05 - Range Trace passa a se chamar Game Trace

- A ferramenta é do fork, não da Range Engine. Variáveis `GAME_TRACE`, `GAME_TRACE_MODULES` e `GAME_TRACE_RAIL`;
  o C++ (`CM_TraceGetEnv`) ainda aceita os nomes `RANGE_TRACE*` quando os novos não existem, para exe e scripts
  de versões diferentes continuarem funcionando.
- Arquivos: `docs/game-trace.md`, `tools/debug/game_trace_launcher.py`, atalho `Game Trace.lnk`. O launcher lê
  `range_trace_launcher.json` se ainda não houver `game_trace_launcher.json`. Performance Report, pacote Web
  (`/game_trace`), `timing_ab.py` e `.bat` usam os nomes novos. Entradas antigas deste changelog mantêm o nome antigo.


## 2026-11-05 - Track Tool: gerar e apagar Light Probe Volumes na pista (P2)

- Botões **Generate** e **Clear** no subpainel Track > Light Probe Volumes. Generate refaz a prévia,
  confirma com a conta (`invoke_props_dialog`) e recusa acima do limite com o espaçamento que cabe.
- `probes.generate_probes`: um Empty Cube por caixa (`PV_<pista>_000`, centro e escala = meia caixa),
  propriedades de jogo `probe_volume` = espaçamento, `probe_volume_quality` e os padrões do painel,
  grupo `<pista>_ProbeVolumes`, `range_track_owner` + `range_track_part = PROBES`. `clear_volumes` apaga
  só esses e o grupo vazio. `generate()` ganhou a parte opcional `PROBES` (fora de `ALL`); limpar
  outras partes não toca nos volumes.
- Teste em `test_probes.py`: regerar 2× dá os mesmos Empties, volume manual intocado, grade do painel
  igual à do plano, recusa acima do limite. Pista_4 (cópia, operadores em background): 119 volumes em
  0,4 s, Scene Doctor sem aviso de limite.

## 2026-11-05 - Track Tool: prévia de Light Probe Volumes ao longo da pista (P1)

- Plano em [plano-track-probes.md](plano-track-probes.md). Só Python; nada é criado na cena ainda (P2).
- `range_track/probes.py`: divide a pista em trechos (curva até `probe_max_turn`, caixa até `probe_max_waste`
  vezes o volume da faixa, grade dentro do limite da qualidade) e devolve caixas alinhadas ao mundo, em
  múltiplos do espaçamento (sondas de caixas vizinhas no mesmo ponto). Conta de sondas igual à do
  `KX_ProbeVolume`. A parte de uma caixa que já está dentro da vizinha é cortada (fica um plano em comum).
- Seção larga demais para a qualidade (ex.: pista em diagonal no Medium a 4 m) vira um aviso só, com o
  espaçamento que cabe, em vez de centenas de caixas.
- Painel **Track > Light Probe Volumes**: configurações `probe_*` no traçado, botão Preview (conta e
  caixas no overlay, laranja onde a engine aumentaria o espaçamento) e espaçamento sugerido acima do limite.
- Teste `tools/debug/track_tool/test_probes.py` (cobertura, alinhamento, sobreposição, limite). Pista_4
  (1,9 km): 78 caixas / 8.356 sondas em Medium a 8 m; 178 / 40.254 em High a 4 m. Todas as checagens OK.
- Padrão meio-termo: Medium, espaçamento 6 m, altura 4 m, limite 15.000 (Pista_4: 119 caixas, ~13,9 mil sondas).


## 2026-11-05 - Range Trace: "como corrigir" no relatório (Trace Doctor, etapa 1)

- Plano em [plano-trace-doctor.md](plano-trace-doctor.md). Só Python (`tools/debug/relatorio_trace.py`), sem C++.
- Tabela de regras `sintoma -> sugestão` (`REGRAS_FN`): imagem enviada à GPU no jogo, On Demand convertido no
  jogo, LibLoad/AddScene no jogo, shaders compilados ao carregar cena no jogo (`load_shaders.compiled`) ou no
  meio do jogo (`create` no `shaders.txt`), e script caro (média ≥ 0,5 ms/frame ou pior frame ≥ 5 ms).
  Seção nova "Como corrigir" no `relatorio.html` e no `resumo.md`, agrupada por alvo, com vezes, frames
  lentos em que foi o culpado e ganho estimado (custo medido do sintoma, não previsão).
- Frames lentos ganham a coluna "como corrigir". O culpado de carga passa a ser a **maior** carga do frame
  (antes era a primeira: no RolimaRacer apontava uma imagem de 1 ms num frame com outra de 47 ms).
- Sem dados, a regra não dispara e o relatório diz qual módulo falta. A regra de Static Batch fica calada:
  o evento `object` grava só a marca manual, e o Auto Static Batch (padrão desde 2026-10-30) e a física do
  objeto não estão no trace. Os campos ficam para a etapa 2. O trace também não grava o objeto dono de
  um script, por isso a sugestão de script cita só o nome.
- Conferido em `trace-cpu-rolima13-seminst2`, em `trace-cpu-rolima3` (cópias) e num trace sintético com o
  módulo `load`. Falta validar com o usuário num trace real com `load` e `shaders`.
- Testado num trace completo do RolimaRacer (Modo IA, todos os módulos): coluna preenchida nos 12 frames lentos.
  Script caro em média que, num frame, gasta 10× a média (e ≥ 5 ms) recebe a dica de pico isolado nesse frame
  (`AddAllPlayers`, 3,1 s); culpado "Overhead" ganhou dica geral.
- Visual: títulos e barra de seções com os mesmos ícones do Performance Report (lidos de
  `anastacio_perf_report.SECTION_ICONS`, um lugar só), mais ícones de trilho, deixados de fora e arquivos.

## 2026-11-04 - Static Batch sem luz do sol nem sombras

- Bug: o nó de batching não definia o objeto atual (`SetClientObject`) antes de ativar o material. A seleção
  de luzes (`RAS_Rasterizer::ProcessLighting`) lê a camada dele; sem objeto, nenhuma lâmpada: o lote ficava só com
  luz ambiente, sem sol e sem sombras recebidas. Afetava o Static Batch automático (padrão desde 34b530cc).
- Correção: `RunBatchingNode` define o objeto de referência do lote. Aceito com janela (cena RA4-passes
  com e sem Static Batch iguais).

## 2026-11-04 - Instancing fora do Static Batch (desenho N²)

- Bug: objetos com material Geometry Instancing entravam no Static Batch (o automático, padrão desde
  34b530cc, ou o manual). O nó de instancing tem prioridade sobre o de batching
  (`RAS_DisplayArrayBucket::GenerateTree`), então cada instância desenhava o lote mesclado inteiro:
  400 cubos viravam 160 mil, com geometria em lugar errado. Esferas em 2000 instâncias derrubaram o driver AMD.
- Correção: `BL_StaticBatchObjects` ignora objetos com material de instancing.
- Também em `GPU_material_bind_instancing_attrib`: atributos de cor/layer/info que o shader mantém ativos
  mas o material não pediu apontavam para offsets não inicializados. Agora recebem valor constante.
  Não era a causa da lentidão.
- Medido (RX 6800M, cena `criar_cena_ra4_passes.py`): 2000 instâncias 19,8 → 0,38 ms de GPU na câmera;
  5000 com sol CSM ~122 → 1,37 ms; iGPU com 400: 9,0 ms antes. RA4 original: uploads só nos quadros
  com mudança, 1 desenho. Detalhes em [revisao-directx-claude.md](revisao-directx-claude.md).

## 2026-11-04 - Pesquisa de referências para processamento moderno

- [Estudo](estudo-modernizacao-processamento.md) de enkiTS, oneTBB, ozz-animation, Jolt, Flecs,
  ISPC e meshoptimizer, com revisões fixadas e cópias em `artifacts/modernization-study/`.
- Comparação com o código atual: animação em blocos e snapshot de sombras já existem; candidatos
  de medição incluem filtragem da sincronização Bullet, preparação compacta de tarefas, SIMD
  sobre o snapshot e otimização dos índices de desenho no cooking. Sem migração, fonte alterado
  ou ganho medido. Trocas globais de física/ECS/agendador não recomendadas sem prova específica.

## 2026-11-04 - Análise dos exemplos novos do DirectX

- [Estudo](analise-directx-clusters-ptlas.md) dos exemplos públicos de Clustered Geometry/PTLAS e da
  especificação, com revisões fixadas. Comparação com instancing, batching, buffers e queries OpenGL.
- Candidatos: envio parcial de instancing e leitura adiada das queries do painel; cache de metadados
  do batch condicionado a perfil. Confirmado que batching já faz culling por membro e instancing já
  evita uploads em repouso. Sem alteração C++, build ou benchmark; ganhos ainda não demonstrados.

## 2026-11-04 - Range.track: project(pos, near)

- `Track.project(pos, near=None)`: com `near` (o `s` do quadro anterior) a amostra mais próxima é
  procurada só a até 50 m dele, e o carro não salta para outro trecho que passa perto (grampo, retas
  paralelas). Mais de 15 m longe desse trecho (respawn) = busca na pista toda, como sem `near`.
- Teste em `criar_cena_track_cpp.py` (grampo com retas a 8 m): API 10/10, vetores 3171/3171.

## 2026-11-03 - Track Tool: Range.track em C++ (F5)

- Módulo `Range.track` (alias `bge.track`) em `Ketsji/KX_PyTrack.cpp`: `get(nome)`, `names()`,
  `fromJson(texto)`, `reload()` e o tipo `Track` (`project`, `pointAt`, `tangentAt`, `lateralAt`,
  `bankAt`, `widthAt`, `edgeAt`, `racingLine`, `isOnRoad`, `surfaceAt`, `name`, `length`, `cyclic`,
  `count`, `surfaces`). Doc em `source/doc/python_api/rst/bge.track.rst`.
- Lê o Text `TRACK_<nome>.json` (formato v1, cJSON de `extern/cjson`) dos Mains do conversor (arquivo
  do jogo + LibLoad) no primeiro `get()` e guarda por nome; a lista de Mains mudou (LibLoad/LibFree)
  = cache esquecido; limpo no início e no fim do jogo. Semântica passo a passo de
  `range_track/runtime.py` (amostra mais próxima por grade XY de 12 m com peso 2 na altura,
  4 segmentos em volta, raiz da equação de 2º grau da lateral interpolada).
- Teste `--server`: `tools/debug/track_tool/criar_cena_track_cpp.py` com os vetores de
  `tools/debug/track_tool/ref/`: 3171/3171, erro máximo 1,5e-5 m (Vector em float) e `project`
  idêntico até 1e-9. LibLoad/LibFree de um arquivo só com `TRACK_lib.json` aparecem e somem em
  `names()`/`get()`. `project()` ~0,0007 ms por chamada pelo Python (20 carros), contra ~0,027 ms
  do `runtime.py`.



## 2026-11-03 - UI Tree: nó Minimap

- Nó HUD **Minimap** (`range_ui_tree.py`): imagem do mapa, World Min/Max com Fit to Scene,
  Zoom Radius, Rotate with Player, formato redondo/quadrado, borda, seta do jogador e pontos
  dos marcadores (propriedade ou prefixo do nome), presos na borda quando fora da área.
- Desenho em `range_ui_draw.draw_minimap` (editor e jogo); `draw_widget` recebe `markers`.
- Edge Softness: miolo opaco + anel com alpha descendo a 0 no contorno (sem serrilhado);
  marcadores presos dentro da parte opaca. Aprovado com janela.
- Formas prontas (Circle/Square de lados iguais, Rectangle, Ellipse; o antigo Round abre
  como Circle) e Border Style None/Solid/Soft; borda Solid virou anel preenchido em vez de
  GL_LINE_LOOP.
- Camera Tilt: câmera virtual atrás do jogador olhando o chão; textura com coordenada
  homogênea (glTexCoord4f) para perspectiva correta, marcadores projetados e maiores perto;
  tilt 0 é idêntico à vista de cima.
- Add > Minimap (3D View) com estilos Radar/Whole Map/GPS 3D e Bake Map Image (Blender
  Internal numa câmera ortográfica temporária; especular das luzes desligado durante a foto,
  senão o mapa sai branco; sem margem para o clamp estender o chão). Imagem e árvore com
  Fake User (só o nome é guardado: sem isso sumiam ao salvar). setup_game_logic liga
  `ui_hud` quando a árvore não tem menu.
- Runtime (`range_ui_runtime.minimap_markers`): busca dos marcadores em cache, refeita só
  quando o número de objetos da cena muda; objetos removidos são ignorados.
- Testado em background: Fit, Bake, desenho com bgl falso (giro e clamp) e marcadores com
  objetos falsos. Aceite visual com janela pendente. Plano em
  [plano-minimap-ui-tree.md](plano-minimap-ui-tree.md).



## 2026-11-01 - Retratos dos pilotos: estúdio isolado, Lanczos e menu sem recorte

- `render_card`: cópias em cena temporária, limpeza em `finally`, materiais opacos e normal Non-Color
  apenas nas cópias. A transparência anterior a `finish_pilot` causava sobreposição de rosto/cabelo e
  aparência lavada. Nenhuma alteração no shading dos meshes do jogo ou nos arquivos dos pilotos.
- Cartão idle em pé com enquadramento integral; foto proporcional à cabeça; três luzes, AA 16,
  render 1024x2048/1024x1024 e redução Lanczos-3 premultiplicada para 512x1024/256x256.
- RolimaRacer: corrigidos UV parcial herdado do Fabio e aspecto dos cartões novos; 18 PNGs regenerados,
  backups e atualização de ambos os menus empacotados. Comparação com três referências antigas em
  `artifacts/retratos-antes-depois.png`. Guia e procedimentos no [plano](personagem-auto-rig-plan.md).
- Execução em background: nove estados/arquivos dos pilotos preservados; regressão de sucesso/falha
  passou; ambos os jogos reabertos e imagens empacotadas/UV/aspecto/referências/cena inicial conferidos.
  Módulo sincronizado em `build/bin/2.79/scripts/modules/`. Runtime não aberto; aceite visual pendente.
- `check_docs --fix` sincronizou 53 referências/tamanhos já desatualizados no mapa de gameengine;
  verificação final sem erros ou avisos.



## 2026-11-01 - TAA (anti-aliasing temporal), etapa 1: só movimento da câmera

- Plano em [plano-taa.md](plano-taa.md). Novo passe `FILTERPASS_TAA` (26), depois do Tonemap e antes de FXAA,
  lens flare, lente/grão e filtros customizados (`RenderOrderKey`: TAA 23, FXAA 24, flare 25, lente 26).
  `reservedPassIndex` passa a 27 (filtros customizados andam uma chave para frente).
- Jitter Halton(2,3) de 8 quadros somado à projeção em `KX_RenderPipeline::RenderCamera` (só a câmera do jogo,
  sem estéreo, modo texturizado). Culling, picking e matrizes da câmera no Python continuam sem jitter.
- Shader `RAS_TAA2DFilter.glsl`: reprojeção pela profundidade mais próxima do 3x3 com a VP do histórico, os
  dois jitters tirados do movimento; histórico lido com Catmull-Rom; clip na caixa de variância em YCoCg;
  peso do quadro atual 0,08 parado e 0,25 em movimento; mistura com peso por luma; sharpen opcional.
- Histórico próprio (RGBA16F, unidade 22) em `RAS_2DFilterManager`: invalidado em resize, troca de viewport,
  corte de câmera (`ViewProjectionJumped`) e se o TAA ficou parado mais de 2 quadros. Saída nunca vai para um
  eye off screen multisample (não dá para copiar). Histórico desenhado num off screen (não é cópia de textura), então também roda no WebGL 2 (ainda sem teste no navegador). `RANGE_TAA_OFF=1` desliga o
  histórico para comparação A/B.
- Cena: `scenefx_settings.use_taa` e `taa_sharpen` (ocupam `pad[0]` e `pad_grain`; arquivos antigos abrem
  com TAA desligado e sharpen 0,25 via versioning). Painel Render > TAA. Python:
  `scene.filterManager.taaEnabled` e `taaSharpen` (cria o passe na hora se a cena carregou sem ele).
- Teste (Linux, `build-linux`, Mesa llvmpipe em xvfb, `tools/debug/teste_taa.py` em
  `tools/debug/cenas/teste_efeitos.range`): sem erro de shader; imagem estável parada (diferença média 0,5/255
  entre quadros); sem rastro girando a câmera; sem fantasma após corte. Índice de serrilhado da região da
  parede vermelha: 3,97 sem TAA, 2,35 com TAA, 5,09 com histórico desligado (só sharpen).
- Revisão: tela dividida (câmera com viewport), estéreo e modo não texturizado desligam jitter e histórico
  (`SetTaaAllowed`): o passe reprojetaria tudo com a matriz da última câmera. Painel TAA no padrão de box
  (box próprio, ajustes num sub-box, aviso de FXAA junto num box separado).
- Windows (2026-11-01): build OK e `teste_taa.py` PASS em GPU real; dica do botão não diz mais "not on the Web".
- Pendente: teste no navegador e num jogo (RolimaRacer: carro visto de trás vai borrar até a
  etapa 2), custo em ms, painel no editor (não houve build do editor nesta sessão).

## 2026-11-01 - Cutscene: revisão e traduções

- Câmera lenta (`slowmo_scale`) de tomada ou curva volta ao normal quando a cutscene acaba, mesmo sem Restore
  (antes o jogo continuava em câmera lenta).
- Traduções pt/es/ru dos textos RNA da cutscene que faltavam (eventos Fade/Letterbox, campos novos e textos
  antigos como "Camera Path", "Timed cutscene event"); descrição do Speaker fala do Dialogue Box.

## 2026-11-01 - Cutscene: Camera Path com informações de corte da curva

- A curva do **Camera Path** lê propriedades de tomada (game properties, mesmas do Shot Tool): `transition`
  (CUT = entra direto; SMOOTH = desliza de onde a câmera está até a curva em `transition_speed` segundos, posição
  e rotação), `ease` (LINEAR, IN, OUT, IN_OUT), `duration` (se o evento tiver 0), `target` (se o evento não tiver
  Look At), e no Python `fov`, `shake`, `noise`, `slowmo_scale`, `filter_on`/`filter_off`. Sem essas propriedades
  o caminho funciona como antes (velocidade constante, corte seco).
- Efeitos da curva duram até a próxima tomada ou a volta da câmera (Restore, Camera Stop, pular, parar), que
  devolve FOV e escala de tempo. O tremor não acumula com a câmera parada.
- `range_cutscene_runtime.update()` passou para depois do `UpdateCutscenePaths` (o tremor vai por cima da curva).
- Addon Shot Tool: curvas ganham "Make Curve Shot" (propriedades sem `order` e com `ease`), e o painel do evento
  avisa quando a curva tem ou não as propriedades.

## 2026-11-01 - Cutscene: tomadas por Empty (Cutscene Shot Tool) nativas

- **Camera Shot** aceita um Empty de tomada em *Camera*: a câmera ativa sai do pai e vai até ele seguindo as
  propriedades do addon Shot Tool: `transition` (CUT/SMOOTH), `transition_speed`, `fov`, `target` (olha para),
  `pan_target` (desliza até ele durante `duration`), `follow` (acompanha mantendo a distância), `shake`, `noise`,
  `slowmo_scale` (`setTimeScale`), `filter_on`/`filter_off` (mandados como mensagem no início/fim da tomada).
- **Camera Start** sem `CutsceneCameraManager` na cena toca todos os Empties com `order` (ou alias), cada um pelo
  seu `duration`; **Camera Stop**, Restore Gameplay Camera, pular e parar devolvem pai, posição, FOV e escala de
  tempo. Com o componente do jogo na cena, o comportamento antigo continua.
- Lógica em `range_cutscene_runtime.py` (`shot_to`, `start_shots`, `restore_shot_camera`), testada com objetos
  falsos e `mathutils`; falta testar no jogo.

## 2026-11-01 - Cutscene: fala no Dialogue Box da UI Tree

- O evento Dialog usa o **Dialogue Box** da UI Tree quando uma caixa lê o objeto escolhido em *Text Object*
  (Source Property ou Text Object): a fala vai para a caixa na tela e *Speaker* substitui o nome da caixa só
  durante a fala. Com *Wait for Advance*, a espera acaba quando a caixa fecha a última página
  (`range_cutscene_runtime.update()` manda `cutscene_dialog`). O objeto Text com Setup Dialogue continua valendo.
- O aviso do painel não aparece mais para objetos lidos por um Dialogue Box.
- Exemplo `create_cutscene_story_example.py` agora usa o template HUD (só a caixa), ligado na câmera do jogo.

## 2026-11-01 - Cutscene: pular, Fade e Letterbox

- **Pular:** Tab ou Start do controle (botão 6 SDL) pulam a cutscene em andamento; `scene.skip_cutscene()` faz o
  mesmo e `globalDict["cutscene_skip"] = False` desliga a tecla. `KX_CutsceneManager::Skip()` devolve os eventos
  restantes; a cena roda só os que deixam o estado final certo (câmera, Lock/Unlock, Spawn, Change Scene, mouse) e
  descarta fala, esperas, Camera Path, Player Anim, Fade e Letterbox; depois some com fala, voz e efeitos.
- **Novos eventos** `FADE` (18: To Black/From Black, Duration) e `LETTERBOX` (19: Show Bars, Duration), sem campos
  novos no DNA (`param_int`, `param_bool`, `param_float`). Desenhados num filtro 2D no passo 121
  (`range_cutscene_runtime.py`); o fade continua depois do fim da sequência (fade-out antes de Change Scene).
- `range_cutscene_runtime.update()` roda a cada quadro só com cutscene em andamento ou efeito na tela.
- JSON: ações `fade`/`letterbox` e tipo `enum` na tabela. Exemplo `create_cutscene_story_example.py` abre do preto
  com faixas. Checado com compilação de sintaxe (C++ e RNA) e teste do runtime com `Range` falso; falta Windows.

## 2026-11-01 - Cutscene: diálogo na tela, voz e corte de câmera nativos

- **Dialog** ganhou *Text Object*, *Speaker* e *Wait for Advance* (slots `template_object`, `param_str_a`,
  `param_int`; sem mudar DNA). A fala vai para o objeto Text (com Setup Dialogue: máquina de escrever e avanço);
  com espera, o relógio para no evento (`KX_CutsceneManager::Update`) e um Wait Trigger `cutscene_dialog` é
  liberado quando o jogador passa da última página (`td_message` trocado só durante a fala). Antes o texto era
  escolhido e descartado. Sem Text Object segue o overlay `_dialogue`, agora com `globalDict["cutscene_dialog"]`.
- **Voz:** `dialog_audio_path` toca via `aud` (antes era TODO); Hide Dialog e Stop param a voz.
- **Camera Shot** ganhou *Camera*: corte direto para a câmera, guardando a câmera de jogo uma vez; Restore
  Gameplay Camera e `stop/restart_cutscene` voltam para ela. Vazio mantém o `CutsceneCameraManager` (Shot Order).
  Uma legenda filha de câmera passa para a câmera ativa a cada corte.
- Lógica Python em `range_cutscene_runtime.py`; C++ em `KX_SceneCutscene.cpp`. Export/import JSON com os campos
  novos. Exemplo: `tools/create_cutscene_story_example.py` (duas personagens, três planos, três falas).
- Checado só com compilação de sintaxe no Linux; falta build Windows e testar o exemplo no jogo.

## 2026-11-01 - Range Trace: culpado provável de cada frame lento

- `relatorio_trace.py` cruza frames, `scripts`, `work` e cargas e escreve uma coluna "culpado provável" na tabela
  de frames lentos (HTML e `resumo.md`). Ordem: script que tomou ≥ 1 ms e ≥ 20% do frame; carga no frame ou no
  anterior; contador do `work` ≥ 3× a mediana (mín. 50); senão a categoria do profiler que mais pesou.
- Novo bloco "Quem mais pesa" (categorias e scripts mais caros em média por frame de jogo) e a lista dos culpados
  que mais se repetem. Só o relatório mudou; formato do trace e C++ intactos.
- Testado com traces sintéticos (com e sem `scripts`/`work`). Falta usar num trace real.

## 2026-10-31 - NLA: correções no editor e no `playNLA()`; aba Car antes da Física

- `playNLA()` (33f08f26): chamar de novo com os mesmos argumentos não reinicia (pode ir no Always com pulso);
  a primeira strip entra com valor cheio, como no Blender (regra por objeto, não por osso); velocidade
  negativa começa do fim; NLA sem loop que termina com a armature fora da tela aplica a última pose quando
  ela volta; ossos procurados uma vez só; curva de influência avaliada numa cópia (evaluate_fcurve escreve
  na curva). Teste: `playNLA(speed=-1)` todo frame desce 51, 50, 49… sem reiniciar.
- NLA Editor (bugs herdados do 2.79): Apply Scale não copia action só por causa do Fake User; Move Up/Down
  respeita track travada; nome da strip não passa da borda; Mute/Reverse não ficam apagados com influência
  animada; dica do Duplicate > Linked corrigida; clique no vazio não escreve "Error" no console.
- Tweak Mode conferido: o jogo ignora `NLATRACK_DISABLED` e toca todas as tracks, então salvar em Tweak Mode
  não muda o resultado.
- Properties (49669bd6): aba Car antes da Física; Física volta a ser a última, como no Blender.

## 2026-10-31 - NLA no jogo: `playNLA()` (branch feat/nla-game)

- Antes a engine ignorava o NLA Editor. Novo `BL_NlaPlayer` (Ketsji), dono opcional do `BL_ActionManager`:
  avalia as faixas de baixo para cima com as mesmas funções de mistura de pose dos Action Actuators
  (`SetPoseByAction` + `BlendInPose`). Roda antes das layers de ação, que misturam por cima.
- Suporta: faixas mutadas/Solo, strips mutadas, Replace e Add, influência (fixa, blend in/out e curva de
  influência animada), repeat, scale, reverse e extrapolação (Hold / Hold Forward / Nothing). Ossos chaveados
  pelas strips voltam ao repouso a cada frame; strip Add parte do repouso, então só soma o que ela chaveia.
- Fora por enquanto: strips Transition/Meta, Subtract/Multiply (viram Replace), curva de tempo da strip e
  objetos que não são armature.
- Python: `playNLA(speed=1.0, loop=True)`, `stopNLA()`, `isPlayingNLA()`, `getNLAFrame()`, `setNLAFrame(f)`.
  Ações copiadas por objeto (como o `BL_Action`) para as threads de animação.
- Teste: `tools/debug/cenas/criar_cena_nla.py` (player `--server`): rotação 45/90/180/0/90 e soma Add 0,5
  nos frames 11/25/40/1/21, como esperado. Armature sem malha filha precisa de Culling None para atualizar.

## 2026-10-31 - Correção: material compartilhado entre cenas desenhava branco ou crashava

- `BL_BlenderShader::ReloadMaterial` liberava as GPU materials do `Material` em todas as cenas; outra cena
  rodando com o mesmo material (ex.: ícone `icone_menu` do popup de música em instância de grupo) ficava
  com ponteiro solto: ícone branco de vez em quando ou crash em `GPU_pass_bind`.
- Novo `GPU_material_free_scene()`: o reload libera só as da própria cena. Testado várias vezes no
  RolimaRacer sem repetir o bug.

## 2026-10-30 - GPU Particles: Use Object Rotation

- Opção nova `use_object_rotation` (DNA: `RangeGPUParticleSettings`, antigo `pad5[0]`; desligada = como antes):
  gravidade, velocidade, direção de emissão, posição do emissor e eixo do vórtice seguem a rotação do objeto.
  O vórtice agora gira em volta de qualquer eixo (tornado de lado). Painéis normal e Mix, debug UI (com
  "Apply to .blend") e Python `KX_ParticleSystem.useObjectRotation`.
- Comportamento: a gravidade também gira; girar o objeto move o funil inteiro (partículas já no ar inclusive).
  Escala do objeto não é aplicada ao offset.

## 2026-10-30 - Verificador de cascata e traduções para a próxima versão

- `tools/check_cascata.py`: lê o diff e diz em qual camada falta cada propriedade RNA nova ou atributo
  Python do jogo (DNA, versioning, painel/FlowMenu, conversor, `logic_to_python`, Logic Tree, traduções,
  changelog, inventário da API); no final roda `check_docs`. Regra no AGENTS.md.
- API Python: `KX_CharacterWrapper.posture`, `canStand` e `running` documentados.
- Auditoria de tradução (`tools/tests/web_profile/i18n_*.py`, pt_BR/es/ru): traduzidos os textos novos dos
  controles no cabeçalho, Glare estilo Blender 5, preset de qualidade, contador de FPS, Auto Static Batch,
  flipbook, tamanho e superfície pré-calculada da lua; "Performance" vira "Desempenho" e "Bias:" vira
  "Viés:"/"Sesgo:". O que sobra nas listas é nome próprio, sigla ou palavra igual no idioma.
- Mapas de código com números de linha atualizados (`check_docs --fix`).

## 2026-10-30 - Character: Face Movement, diagonal com Ad, preset de bricks e cápsula fora da origem

- **Face Movement** (`use_face_movement`, `OB_POSTURE_FACE_MOVE` em `posture_flag`, sem campo DNA novo): o Character
  gira suave (~0,25 s meia-volta) para a direção em que anda; a frente é o eixo do Crawl Front. Usar com direções do
  mundo ou da câmera (VR Gaze), não Local.
- **Motion actuator, Character:** com **Ad**, os bricks somam a direção no mesmo frame (W + D = diagonal, velocidade do
  mais rápido); antes misturavam com o frame anterior e travavam. Brick só de pulo (Loc zero) não zera mais a
  caminhada dos outros (o pulo andando quase parava no ar).
- Painel: Run, Jump e Stand | Crouch | Crawl numa linha; VR Gaze no fim.
- Preset de logic bricks **Character (Posture)** em `logic_presets.py`: WASD relativo à câmera, Shift, C, Z, Espaço,
  pivô da câmera por vertex parent e Mouse Look (Y: 0,3, ±15°, Local, Reset).
- **Cápsula com a origem fora dos pés:** o Character usa sempre a multisphere (a cápsula comum afundava o raio com a
  origem no meio) e foi corrigido `btGhostObject::convexSweepTest` no Bullet: a soma de Minkowski usava min+min /
  max+max, certa só para formas centradas; formas abaixo da origem (abaixar/rastejar com origem no meio) não viam o
  chão e afundavam.
- Testes: `tools/debug/cenas/criar_cena_capsula_origem.py` (origem no meio x pés, em pé e rastejando),
  `criar_cena_postura_bricks.py` (só bricks); `criar_cena_postura_character.py` segue 19/19.


## 2026-10-30 - Auto Static Batch ligado em cena nova

- Cena nova e arquivo de fábrica vêm com Auto Static Batch ligado (`BKE_scene_init` e `versioning_defaults.c`).
  Arquivos salvos mantêm o que tinham (RolimaRacer continua desligado).
- Conferido em background: fábrica `True`, `scenes.new` `True`, RolimaRacer `False`. Cena de 400 cubos/4 materiais +
  um cubo movido por script de outro objeto: 6 draws (chão, 4 lotes, cubo móvel), sem erro. Falta aceite com janela.


## 2026-10-30 - Contador de substeps da física; Auto Static Batch medido

- Novo contador `physicsSubsteps` em `Range.logic.getRenderStats()` e `substeps` no módulo `work` do Range Trace
  (`CM_WORK_PHYSICS_SUBSTEPS`, retorno de `stepSimulation`, somado entre as cenas com física).
- RolimaRacer, Pista_1 com 20 IA: 11 substeps em todos os quadros (Pista_1 5 + 0_SCN_System 4 + demais). A física
  que varia entre 2,7 e 5 ms não vem de substeps extras, e sim do número de contatos.
- Auto Static Batch no benchmark da Thunder (1.600 objetos, plano Silent): desligado 590-720 fps, Auto 1.265-1.280,
  igual ao Static Batch manual (1.268-1.279). Thunder na mesma hora: 1.309 (em 2026-10-09, em outro plano de energia,
  as duas faziam ~2.330). Pasta `D:\ThunderPlayer-investigacaoenchmark\diagnosticoutosb_1030`.
- Corrida com 20 IA, build de 28/10 x atual: diferença menor que a variação entre rodadas; os scripts Python
  (~7 ms) dominam o quadro e os ganhos do plano 29/10 (sombras, materiais, propriedades) quase não aparecem ali.


## 2026-10-30 - Character: capsula na malha e postura (abaixar, rastejar, pulo)

- Capsula do Character agora fica no centro da malha quando a origem nao esta no centro (antes ficava presa na origem e o boneco afundava/flutuava). Forma convexa de duas esferas (btMultiSphereShape), sem compound.
- Postura: Crouch Height, Crawl Height e Jump Tuck no painel de fisica; campo Posture no actuator Motion (Character); Python `character.posture` ('STAND'/'CROUCH'/'CRAWL'/'JUMP_TUCK') e `character.canStand`. So a forma de colisao muda.
- Levantar/esticar as pernas so acontece se a forma em pe couber (contactTest com tolerancia da margem do outro objeto); sob teto o boneco fica abaixado e levanta sozinho ao sair. Pulo bloqueado ao rastejar.
- DNA: Object.crouch_height/crawl_height/jump_tuck/posture_flag (versioning por campo), bObjectActuator.posture no pad.
- Crawl Front (+Y/-Y/+X/-X, Object.crawl_axis no pad): deitado o corpo sai de tras dos pes para a frente escolhida. Actuator so de postura (Loc zero) nao zera mais a caminhada de outro brick. Textos traduzidos (pt/es/ru) em translations_labels.py; quadro tambem no painel do FlowMenu.
- Sugestoes da revisao: Crouch/Crawl Speed (passo de caminhada escalado so no update), Auto Crouch (sonda a frente: em pe nao cabe e abaixado cabe), Posture Property (KX_Scene::UpdateCharacterPostureProperties apos a fisica grava STAND/CROUCH/CRAWL/JUMP_TUCK, so quando muda), giro deitado desfeito se jogar o corpo na parede, no "Character Motion" no Logic Tree e posture no conversor Logic->Python. DNA: crouch_speed, crawl_speed, posture_prop[64].
- Corrida: Run Speed (padrao 1.8, so em pe), opcao Run no actuator Motion (Character) e no no Character Motion, Python `character.running`; Posture Property mostra RUN correndo. DNA: run_speed (+pad), ACT_CHAR_RUN 2048.
- Revisao: btMultiSphereShape escala so os raios (nao as posicoes) -> CcdMultiSphereShape escala ambos (personagem com escala != 1 e origem fora do centro flutuava 0.4 m); SetScaling do personagem escala a forma em pe e refaz as de postura; troca de forma limpa os pares em cache (cleanProxyFromPairs); dica da Posture Property cita RUN.
- Teste: tools/debug/cenas/criar_cena_postura_character.py (todos os casos OK); falta aceite com janela e postura nos bricks do Logic Tree/Bricks 2.0.


## 2026-10-30 - Propriedades de jogo em lista contínua com hash

- `EXP_Value` guardava as propriedades num `std::map`; agora é um vetor ordenado por nome com o hash do nome em
  cache (busca linear por hash até 32 entradas, binária acima). A ordem continua alfabética (`getPropertyNames`,
  chaves no Python, `GetProperty(int)`, que ficou O(1)). `RemoveProperty` tira da lista antes de liberar o valor.
- Micro A/B (2.000 objetos, `obj[chave]` no Python, mediana por acesso): 1 propriedade 315 → 123 ns, 20 curtas
  686 → 123 ns, 20 longas 1.479 → 255 ns, chave ausente 658 → 176 ns. Cenas de lógica com 1 propriedade por objeto:
  Actuators ~−5%, frame dentro do ruído. Teste de comportamento idêntico ao build anterior.
- Investigação da submissão mais barata com GPU ocupada (plano 29/10, item 3) refeita com Silent e Turbo: não se
  reproduz no build atual e o plano de energia não muda a CPU de render. Encerrada sem código.

## 2026-10-30 - Passadas de sombra percorrem só os materiais visíveis

- `RAS_BucketManager` guarda a lista dos materiais com algo visível na passada (`RAS_MaterialBucket::MarkActive`
  registra na 1ª ativação). As passadas com shader de override (sombra, profundidade de colisão, wireframe) montam
  a árvore só com eles, e a limpeza do fim da passada também; a câmera mantém a ordem original dos materiais.
  `RemoveMaterial` tira o material da lista e `Merge` (LibLoad) aponta os materiais movidos para o novo gerenciador.
- Cena 900 objetos / 8 luzes / 900 materiais (43 passadas de sombra), 9 rodadas alternadas: `Shadows` 4,99 → 4,70 ms
  (−6%); frame igual (15,2 ms). Capturas da cena e das cenas de sombra CSM e colorida idênticas pixel a pixel;
  RolimaRacer (LibLoad) correu 60 s sem erro.

## 2026-10-30 - Colisão (narrowphase) em paralelo no Bullet

- `CcdCollisionDispatcher` substitui o dispatcher do Bullet: os pares do broadphase são testados em threads. Pools de
  algoritmo/manifold ficam sob mutex, cada algoritmo convexo tem seu simplex solver, e criações/liberações são
  reaplicadas na ordem dos pares (mesma ordem de manifolds do serial). Liga por padrão; `RANGE_PHYSICS_MT=0` desliga.
- RolimaRacer, Pista_1 com 20 IA, 2 rodadas alternadas: física 2,96/5,66 → 2,18/4,75 ms (-16 a -26%), +4 a +6 fps.
- Determinismo: cena `tools/debug/cenas/criar_cena_determinismo_fisica.py` (64 corpos convexos e compound sobre
  trimesh, `-g fixed_timestep 1`, posições no quadro 400) deu arquivo idêntico em 2 rodadas serial e 3 paralelas.
## 2026-10-29 - Revisao da Lua e tamanho ampliado

- Corrigidos espelhamento abaixo do horizonte no Procedural e ajuste de direcao no Atmospheric. O caminho de textura agora independe da visibilidade inicial da Lua.
- A pedido do usuario, Moon Size aceita ate 1.0 (antes 0.1), sem mudar valores salvos ou padrao. A cena de comparacao usa 0.1; ambos os modos aceitam a faixa ampliada.
- Revisao anterior ao aumento: editor/player recompilados e oito execucoes com saida 0, sem erros nos logs. O bloqueio de arquivo pelo teste de fisica foi removido pelo encerramento desse teste. Build final de RangeEngine e RangeRuntime passou (artifacts/moon-size-final-build.log); quatro cenas no tamanho 1.0 foram salvas, reabertas para confirmar persistencia e executadas com saida 0, sem erros de shader nos logs (giant-results.json). Evidencias em artifacts/moon-precomputed/ e artifacts/moon-size-*-build.log. Ticks de logica nao medem ganho de render; aparencia e iGPU pendentes.

## 2026-10-29 - Lua com superfície pré-calculada: primeira etapa experimental

- Checkbox Precomputed Surface em World > Sky > Night, desligado por padrão. Textura RGBA8 512²
  compartilhada e gerada uma vez na primeira utilização; não grava textura no `.cooked` nesta etapa.
  Geometria do disco, halo, posição, tamanho e brilho continuam dinâmicos. O modo procedural permanece.
- Build RangeEngine/RangeRuntime passou com vcvars64 e VSLANG=1033. Quatro cenas reabertas para conferir
  persistência do checkbox e executadas com saída 0: Procedural/Atmospheric × procedural/pré-calculada,
  sem erros de shader nos logs. Primeira tentativa de runtime descartada: arquivo de inspeção chamado
  inspect.py sombreava a biblioteca padrão; renomeado antes das quatro execuções válidas.
- O probe registrou intervalos de ticks de lógica (~16,67 ms), não tempos exclusivos de render; não
  sustenta ganho de FPS. Aparência e desempenho em iGPU continuam pendentes. CPU/GPU podem produzir
  ruído diferente e a textura limita detalhes. Gerador em tools/debug/cenas/criar_cena_lua_precalculada.py;
  evidências em artifacts/moon-precomputed/. [Plano e limites](efeitos-precalculados.md).

## 2026-10-29 - Animação: tarefas em blocos e skinning sem paralelismo aninhado

- `KX_Scene`: pose e skinning vão ao pool em blocos (~4 por thread) em vez de uma tarefa por objeto; com 400 armatures o envio uma a uma gastava ~21% da thread principal travando o agendador.
- `armature_deform_verts_set_threading()` (`BKE_lattice.h`, flag por thread): dentro da tarefa de skinning da engine o `armature_deform_verts` não abre outro `BLI_task_parallel_range` (criava e liberava um pool por malha). Restaurado ao fim da tarefa; editor sem mudança.
- Cenas novas `tools/create_perf_physics_anim_test.py` (física e animação). RX 6800M, 3 rodadas alternadas: 400 personagens 19,8 → 28,8 fps (quadro −31%; Animations 16,6 → 8,6 ms, Skinning 19,0 → 11,5 ms); 100 personagens 64,2 → 74,7 fps. Pose fixa no quadro 21 capturada antes/depois: 0 pixels diferentes.

## 2026-10-29 - Envio de luz por objeto sem repetição (`abc20326`)

- IES: sem lâmpada IES nos slots, `unfiesinfo` recebe zeros uma vez por programa (`GPU_shader_uniform_cache_tag`) em vez de dois vetores sem cache em todo desenho. Com IES, igual a antes.
- Texturas de sombra: registro do que cada unidade tem durante a passada (`GPU_texture_bind_cached`/`GPU_texture_unit_clear_cached`), zerado em `KX_Scene::RenderBuckets` e antes de cada chamada do viewport do editor (que fica no comportamento antigo).
- RX 6800M, 900 objetos/8 luzes: `lightUniforms` 5400 → 4 por quadro; quadro −5,3% (1 material) e −4,1% (N materiais), melhor em 7 de 8 pares; p95 sem efeito. Capturas antes/depois idênticas pixel a pixel nas cenas pbr, de sombra (`tools/debug/cenas/criar_cena_sombras_ab.py`: CSM, spot, point, colorida, materiais clássicos) e IES (`tools/create_ies_test.py`, point e spot). Aceito com janela. Não testado: VSM, overlay, outras GPUs.

## 2026-10-29 - Telas internas do jogo criadas sob demanda (VRAM)

- `RAS_ICanvas` criava as 9 telas internas no tamanho da janela de uma vez (filtros, olhos esquerdo/direito, profundidade,
  colisão e `CUSTOM`, que nunca é usada pelo canvas). Agora cria só as 4 usadas em todo quadro; olho direito, cópia de
  profundidade e colisão nascem no primeiro `GetOffScreen`. `~RAS_OffScreen` zera o ponteiro da última tela ligada.
- 1280x720, quente, 4 rodadas alternadas: física 2000 226 → 162 MB; 900 materiais 392 → 356 MB; animação 400
  524 → 488 MB. Tempo até pronto igual ao exe recompilado sem a mudança (3,26 x 3,26 s).
- Capturas idênticas ao exe sem a mudança: RenderEffects, ParticleFlipbook (profundidade suave), colisão de partículas
  por profundidade e estéreo anáglifo (olho direito sob demanda).

## 2026-10-29 - Cache de shaders do usuário descarta binários sem uso

- O cache do usuário (`%LOCALAPPDATA%\AnastacioEngine\ShaderCache\<jogo>-<hash>.shaders`) só crescia: era lido
  inteiro, ficava todo na RAM durante o jogo e era regravado com tudo, inclusive binários de versões antigas dos
  shaders. Nesta máquina a pasta tinha 5 GB; o do RolimaRacer, 778 MB com 2583 binários.
- Formato `ANASHAD2`: contador de aberturas no cabeçalho e, por binário, a abertura em que foi usado. Binário sem
  uso por 8 aberturas sai; se voltar a ser preciso, compila no primeiro desenho e retorna. Fora isso, só o
  contador do cabeçalho é atualizado no lugar (regravação inteira só quando algo sai ou um carimbo envelhece).
  Arquivos `ANASHAD1` são lidos e regravados no formato novo uma vez.
- Teste: 1 abertura com salt A + 11 com salt B: os 7 binários de A saem na 9ª (1,3 → 0,7 MB); migração do formato
  antigo conferida. A/B, cena de 900 materiais, mesmo exe e salt, 4 rodadas alternadas: cache inchado (263 MB) x
  enxuto (24 MB): pronto **5,87 → 4,22 s**, RAM privada **1214 → 1013 MB**.

## 2026-10-29 - Principled BSDF: Multiscatter GGX e verniz refletindo o ambiente (branch `bsdf-energia`)

- Tabela de BRDF do ambiente 64×64 RGBA16F (`gpu_brdf_lut.h`, gerada por `tools/debug/bsdf/integrar_brdf.py`), textura global criada em `GPU_invalid_tex_init` (`6d40afa9`). Canais `(A, B, Ecc, 0)`; detalhes e erros em [bsdf-energia.md](bsdf-energia.md).
- Distribution **Multiscatter GGX** passa a valer no jogo (`125b8b1c`): `ms = 1 + Cspec0·(1−Ess)/Ess` com `Ess = A+B`, um só fator para luzes e ambiente (forma do Filament, aproximação, não o random walk do Cycles). No furnace o metal rugoso deixa de escurecer. GGX (padrão) não muda.
- Clearcoat reflete World, sondas e SH9 com a própria roughness e normal (`9204bd2a`): `env_cc_mirror·Ecc·0,25·clearcoat`, somado. Segunda leitura de ambiente só quando Clearcoat > 0 ou ligado.
- `gpu_codegen.c`: limite de parâmetros por função GLSL 32 → 48 e o parser para com aviso em vez de escrever fora do vetor; função acima do limite é descartada (`fde36177`, `0cc30d8f`). O Principled passou de 32 e derrubava a cena HDRI+SSGI.
- Custo medido em A/B no mesmo binário (RX 6800M, 1080p, 24 esferas cobrindo a tela, GPU do passe de malhas): GGX 1,34 ms; Multiscatter 1,37 ms (+0,03); Clearcoat 1 em todas 1,60 ms (+0,26, dos quais 0,15 é a segunda leitura de ambiente). Escala ~16x num HD 4400: ~+0,5 ms Multiscatter e ~+4 ms com verniz em tela cheia. RolimaRacer e YoFrankie abrem sem falha de shader. Falta aceite visual com janela.

## 2026-10-29 - Animações podem ignorar o time scale

- `Range.logic.setAnimationsUseTimeScale(False)` / `getAnimationsUseTimeScale()`: o relógio de animação avança pelo passo sem escala (`m_timestep`) em vez de `m_framestep`. Padrão `True` mantém o CLK-02. Pedido do Kitsuy: jogo em escala reduzida com animações em velocidade cheia, sem compensar cada ação.
- Para não abrir divergência: `BL_Action` passa a iniciar no relógio de animação (`GetAnimationsTime`) e a suspensão de cena desconta `GetAnimationStep()`.
## 2026-10-28 - Versão 0.6.1 em preparo: tempo de jogo no Wine e Fixed Timestep suave

- Versão `0.6.1` em `ANASTACIO_VERSION_STRING`, About e scripts de release; seção em `docs/releases.md`. O pacote espera o retorno do Linux/Wine.
- `WaitUntil` mede ao abrir quanto um sleep de 1 ms atrasa e só dorme quando não pode passar do quadro (`c8d9d76b`). Windows com timer de 15 ms no modo legado: velocidade 96% → 100%.
- Interpolação de desenho no Fixed Timestep (`982173b1`): transformações antes do último passo, misturadas pelo tempo que sobra no acumulador; saltos acima de 10 m não misturam; `RANGE_NO_INTERP=1` desliga. A ~33 fps a variação do passo por quadro cai de 18,7% para 0,6%. RolimaRacer roda a corrida inteira com e sem.
- Fixed Timestep ligado por padrão em cenas novas (`scene.c` e `versioning_defaults.c`). O modo legado avança 1 passo por quadro desenhado, então fica em câmera lenta quando o PC desenha abaixo da taxa de lógica (Wine sem GPU: ~50%).
- Linux nativo (Intel, 60/120 fps): tudo na velocidade certa, volta no mesmo lugar ([timing-linux.md](timing-linux.md)).

## 2026-10-28 - Gravação de tela: x264 com vários núcleos e preset rápido de verdade

- `writeffmpeg.c`: o libx264 declara `AV_CODEC_CAP_AUTO_THREADS` e caía no ramo que forçava `thread_count = 1`
  (vale também para o render de vídeo do editor). Na gravação ao vivo, `x264-params subme=1`: o `subq` padrão do
  libavcodec (8) passava por cima do preset superfast.
- `screencast.c`: `RANGE_SCREENCAST_STATS=<arquivo>` grava quadros capturados/gravados/perdidos e o custo do
  codificador (o stdout do player não aparece).
- Medido no RolimaRacer (1280x720, 60 fps, CRF 16, 3 pilotos): 136 ms → ~20 ms por quadro, vídeo de 7 para ~48 fps.
  Ainda perde quadros enquanto a pista carrega. Mais threads (núcleos − 2) piorou (21,5 ms); ficou metade.

## 2026-10-28 - Online: pista trocada pela rede entra como cena de fundo

- `KX_NetworkManager` (`ChangeScene` no host e `SceneChange` no cliente): a cena nova é removida/adicionada como
  background em vez de `ReplaceScene` na mesma posição. A sessão nasce da sala (`_network_menu`, overlay); a pista
  entrava como overlay e o céu/World desenhado era o da primeira cena (`0_SCN_System` no RolimaRacer).
  Testado no RolimaRacer como host (sala criada pela `_network_menu`, largada na Pista_1): lista de cenas
  `['Pista_1', '0_SCN_System', ...]` e céu da pista. Falta: cliente real e a volta à sala (`return_to_lobby`
  agora traz a sala como background).

## 2026-10-28 - Simulador de PC fraco, GPU por etapa no relatório e menu Performance em submenus

- Simulador (`KX_WeakGpu`, `RANGE_WEAK_GPU=N`): mede o tempo de GPU do frame com timestamps e gasta (N - 1) vezes isso numa passada de tela cheia que não muda a imagem; FPS, GPU Latency e resolução dinâmica reagem como numa placa N vezes mais lenta. Também força a GPU a ser tratada como integrada (Auto = Low). Detalhes e limites em [weak-pc-simulator.md](weak-pc-simulator.md).
- Performance Report: o Measure grava `profile.txt` (`RANGE_PROFILE`) e o relatório ganhou **GPU time by step**, com coluna estimada para GPU 8x mais lenta (ou o fator do simulador); `settings.json` guarda o fator e o topo do relatório avisa quando estava ligado.
- Menu Performance: no topo ficam Scene Doctor e Measure; Simulate Weak PC, Reports, Optimize Scene, Prepare for Export e Web / Android viraram submenus com seta. Traduções pt_BR/es/ru.
- Validado: build do editor e runtime; registro do menu e da opção em `-b`; relatório gerado com `profile.txt` de teste. Runtime em `teste_efeitos.range` (10 s cada): Off 17,4 ms (vsync, GPU em clock baixo); 8x 22,6 ms, GPU Latency 21,6 ms, com as etapas a ~2,8 ms em clock alto (8 × 2,8 ≈ 22,6, fator certo).
- Ícone inválido em parâmetro de função (`layout.menu(icon='MEMORY')`) quebrava o menu: o makesrna dá aos parâmetros uma cópia da lista de ícones, e `pyrna_icon_fallback` só comparava o ponteiro. Agora reconhece também pelo nome `icon` e cai no ícone ERROR com aviso de uma linha.
- Erro de enum desconhecido com mais de 30 opções não despeja mais a lista inteira: mostra a quantidade e os nomes parecidos (`enum "DECIMAT" not found (56 options); similar: 'DECIMATE'`). Listas curtas seguem completas.

- Acabamento (mesmo dia): botão "Measure ( Play StandAlone )" traduzível (o sufixo do simulador também); selo com desenho de PC antigo no topo do relatório quando o simulador está ligado; ícones de traço nas seções e na navegação do relatório; opção 32x e descrições corrigidas (no notebook do usuário, RX 6800M, 16x ficou perto de um i5 antigo com HD 4400); estimativa padrão do relatório passou para 16x.
- Céu como etapa própria de GPU (`render.sky`, com `render.camera_setup` antes) e dica no relatório quando céu + lens flare passam de ~4 ms na GPU fraca, citando o que está ligado (estrelas realistas, lua, lens flare, Sky Quality High; o Measure grava em `settings.json`). Testado pelo usuário: apontou os principais pesos. Lens flare com o sol fora da tela custa <0,05 ms (saída antecipada) e some da tabela.
## 2026-10-28 - Céu e lens flare mais leves em GPU integrada

- Motivo: no Intel HD 4400 (notebook sem placa de vídeo) a cena inicial vazia rodava a ~10 fps, com GPU Latency de ~100 ms; o usuário isolou lens flare e estrelas/lua.
- Cena inicial (`BLO_update_defaults_startup_blend`): o World do `startup.blend` não liga mais estrelas, lua e lens flare. Mundos novos já vinham com tudo desligado; AA 2× fica (folhagem Hashed).
- Lens flare (`RAS_LensFlare2DFilter.glsl` e `gpu_shader_fx_lensflare_frag.glsl`): sai cedo quando o sol está escondido ou fora da tela; o ramo é igual em todos os pixels.
- Estrelas realistas (`world_stars_real`): retorna antes de tudo de dia (`night <= 0`); as 58 estrelas nomeadas viram direções pré-calculadas (o laço por pixel ficou sem trigonometria); o ruído da Via Láctea só roda perto da faixa. `do_sky_simple`/`do_sky_atmospheric` pulam as estrelas quando `env_sky > 0.001` em vez de multiplicar por zero.
- Validado: `glslangValidator` sem erro nos três shaders (biblioteca de material com `SKY_LOW`/`SKY_VERY_LOW`). Falta: build no CI e o usuário medir FPS e conferir o céu noturno no jogo real.

## 2026-10-27 - Composicao inicial do splash 0.6.0 no Rolima Racer

- Nova proposta independente `criar_splash_rolima_surpresa.py`: camera rente ao
  chao baseada no enquadramento Claude B escolhido pelo usuario, horizonte
  inclinado, spray de agua, nevoa/Sky Layers e impacto eletrico. Cena anterior arquivada com scripts/captura em
  `artifacts/splash-0.6.0-aprovada/`, hash do `.range` identico ao original.
- Segunda proposta de camera: angulo traseiro pelo lado esquerdo, mais baixo e
  proximo, lente de 30 mm e piloto deslocado para a direita da composicao.
- Particulas das quatro rodas na copia: velocidade Z de 1,5 para 0,1 e rastro
  dirigido para tras (Y=-1,2), com cone levemente descendente.
- Fragmentos suspensos removidos da composicao apos retorno visual do usuario;
  asset de madeira quebrada ainda nao havia sido testado no jogo.
- Filtro 2D custom de velocidade: desfoque radial discreto nas bordas, mascara
  do piloto para o enquadramento atual e tecla B para comparar ligado/desligado.
- Raio localizado a frente do piloto e pequena explosao nativa com clarao:
  primeiro evento em 2 s, ciclo ajustado para 10 s e cinco pulsos do raio por evento.
  R dispara manualmente. Impulso zero; copia original do jogo preservada.
- Direcao de arte Codex: ceu diurno atmosferico herdado desligado, ceu/nuvens
  de tempestade e iluminacao azul/ambar. Desfoque radial aumentado para 0,10
  com 16 amostras e riscos animados que independem de movimento real. DOF e
  circulos de chuva reduzidos. Copia anterior preservada nos artefatos.
  Filtro compilado no player com log vazio; captura nativa `captura-arte.png`
  conferida, com rastros visiveis no cenario e piloto preservado pela mascara.
- Gerador `tools/debug/cenas/criar_splash_rolima_060.py`: cena separada com Pista 1,
  carrinho, Fabio em pose de pilotagem e fragmentos da cerca do jogo. Sem salvar
  sobre o projeto original; texturas locais encontradas. Recursos nativos de chuva,
  pocas/SSR, relampagos e pos-processamento. [Uso e limites](splash-0.6.0.md).
- Copia reaberta e controlador executado por 120 quadros no player `--server`;
  marcador de conclusao registrado. Carregamento inicial demorado. Validacao visual,
  ajuste de composicao e captura final pendentes; splash instalado preservado.

## 2026-10-27 - Preparação da 0.6.0 e teste do pacote Linux

- Versão 0.6.0 em `ANASTACIO_VERSION_STRING`, About e scripts de release. A 0.5.4 Linux não sai; a 0.6.0 a substitui.
- `tools/linux/testar-release.sh <versao>`: extrai o tar numa pasta limpa e confere `ldd`, arquivos que já faltaram, Python 3.11 do pacote, os `tools/test_*.py` e o `AnastacioRuntime --server` numa cena de 60 frames (`tools/linux/release_smoke_scene.py`, conferida no Windows). Roteiro em `docs/releases.md` (0.6.0).
- Pré-conferência no Windows: `ctest` 15/15, `tools/test_*.py` OK (`test_baked_static_smoke.py` atualizado para o texto em inglês), 80 traduções novas (pt_BR/es/ru) em `translations_more.py` e 6 cenas dos recursos novos rodando 120 frames no `--server`. O `testar-release.sh` foi conferido no WSL com o pacote 0.5.1; libs de som/OpenGL/X11 do sistema viram aviso.
- Pacotes Windows: `tools/stage_rangearmor_windows.py` monta o zip da RangeArmor a partir do zip anterior (painel recompilado, 26 testes OK, mesma lista de 19 arquivos); `stage_release_windows.py` passou a ignorar `.log`.
- Linux (2026-10-27): pacote 0.6.0 montado e `testar-release.sh` 23/23 OK (com janela). Três correções no caminho: stubs Web de UI (`UI_but_operator_ptr_get` e mais quatro, usados pela faixa de presets em `rna_ui_api.c`) que quebravam o link do runtime Web; `#include <cstring>` em `KX_CompositorFilter.cpp` (GCC não compilava); `prepare_cooked.py` da RangeArmor apaga o `imgui.ini` que o cook criava em `data/` e ia em todo pacote. Export Web e Universal com Compile Scripts conferidos no Linux.
- Rec (gravação de tela): não fecha mais o editor quando o build não tem gravador de vídeo (Linux). Linux grava AVI MJPEG (`WITH_CODEC_AVI`), com índice contínuo, nome `.avi` e limite de 1,9 GB; tamanho de captura arredondado para baixo (janelas de tamanho ímpar perdiam todos os quadros, Windows incluso); aviso de som indisponível; `start_avi` com buffer `FILE_MAX`.

## 2026-10-27 - Faixa de efeitos e presets no Node Editor (estilo Blender 5)

- Node Editor ganha uma faixa embaixo (região TOOL_PROPS, aberta por padrão em todas as árvores) com miniaturas de itens prontos e abas por categoria. Liga/desliga pelo botão com ícone ao lado do Auto Arrange ou em View > Effects Shelf.
- **Compositing:** 12 efeitos que rodam no jogo (Vignette, Chromatic Aberration, Fisheye, Film Grain, Sepia, Split Toning, Tune Image, Bloom, Sun Beams, Pixel Art, Outline, Motion Blur). Abas All/Camera & Lens/Color/Glow/Style. Entram como nós soltos num Frame (o jogo não lê grupos), entre a imagem e o Composite/Viewer.
- **Shader:** os 9 presets de `node.shader_preset_add` (abas Stylized/Nature/Surface). **Logic Tree:** as 6 receitas de `node.range_logic_tree_recipe` (Movement/Gameplay). **UI Tree:** templates Menu + Options e HUD (Screens/HUD).
- Miniaturas em `release/scripts/startup/node_effects/` (256x256; `<id>.png` no Compositing, `shader_`/`logic_`/`ui_<id>.png` nas outras). Geradas por `tools/debug/gerar_miniaturas_efeitos.py` e `gerar_miniaturas_presets.py`; trocar o PNG troca a miniatura. Novo item: entrada em `EFFECTS` ou em `_shelf_items`/`_SHELF_CATEGORY` (`bl_operators/node_effects.py`).
- `UILayout.operator_preview(operator, icon_value, scale, description)`: botão de prévia grande para operador.
- Abas de categoria do Node Editor (Input, Output, Color...) abrem ao passar o mouse (`UI_BLOCK_POPOVER_HOVER_OPEN`).
- Correção: trocar uma área para o Node Editor fechava o programa (região da faixa criada sem tipo no `node_init`), cc551a39.
- Aprovado com janela e enviado até 5ee15752. Próximo: prévia ao vivo ao passar o mouse na miniatura.

## 2026-10-27 - Cutscene: espera congela a linha do tempo

- Wait Trigger, Wait Time e Wait Camera End param a linha do tempo da cutscene; os eventos seguintes mantêm o espaçamento em vez de dispararem juntos ao fim da espera.
- Novo `KX_CutsceneManager::GetPlayTime()` (tempo tocado, com esperas) para caminhos de câmera e prazo do Wait Time.
- `tools/debug/revisao_relogio.py` convertido para conferir o contrato corrigido do relógio (CLK-01 a 05).

## 2026-10-27 - Export: Compile Scripts funciona e o .range aberto sai do pacote

- **Compile Scripts:** o `build_release.py` ignorava a chave, que só o antigo `build_data.py` (data.dat) lia. Agora a cópia da entrega troca cada .py de `data/` por um .pyc ao lado, compilado com o Python 3.11 do pacote. O painel Export (RangeArmor) da engine tem a caixa nova. Um erro de sintaxe para o export.
- **.range aberto no pacote:** desde 3074d8af a entrega copiava `data/` inteira, inclusive o .range ao lado do .rasec cifrado. Agora sai todo .range/.blend que tem .rasec ao lado (o player troca para o .rasec sozinho), além dos backups `.range1`/`.rasec1`/`.blend1`. Um .range sem .rasec fica, porque pode ser LibLoad.
- **Validação:** export completo em background, com o zip extraído numa pasta limpa e o jogo rodando no player do pacote (`--server`) só com .rasec e .pyc. `scripts/teste.pyc` importa `scripts/ajuda.pyc`. Só Windows; não havia player Linux para testar.

## 2026-10-27 - Frente 2: relógio único com escala de tempo, cutscene pausa com a cena (CLK-01 a CLK-05)

- **CLK-01 e CLK-03:** escala 0 pausa sem divisão inválida. O limite de passos é no mínimo 1, e `setMaxLogicFrame(<1)` dá `ValueError`.
- **CLK-02:** os relógios de frame, lógica e animação avançam pelo passo escalado (`m_framestep`), o mesmo da física e do desconto de suspensão. Com isso, `setTimeScale` deixa animações, cutscenes e efeitos que leem `getFrameTime` em câmera lenta ou rápida, junto com a física.
- **CLK-04:** a cutscene tem relógio próprio (`KX_CutsceneManager::Advance`), que começa em 0 no início da sequência e para enquanto a cena está suspensa.
- **CLK-05:** `setUseExternalClock` foi descontinuado e emite `DeprecationWarning`.
- **Validação:** feita em `--server`, com física, colisão, vertex parent e animação iguais aos resultados anteriores. Detalhes em `docs/revisao-scenegraph-loop.md`.

## 2026-10-27 - Compositing no jogo: Directional Blur, Color Correction, Tonemap, Dilate/Erode, Z Combine, Crop e Bilateral Blur

- Color Correction e Crop seguem a 2.79 (selo de jogo cheio). Crop Image Size estica a caixa na tela, porque o quadro do jogo mantém o tamanho.
- Directional Blur: até 32 cópias (2^Iterations), com o mesmo alcance total quando passa disso.
- Tonemap (Rh Simple e Photoreceptor): a média da imagem sai do último mipmap de uma textura intermediária (log da luminância no alpha). A chave automática usa máximo e mínimo de 16 leituras de um nível grosso.
- Dilate/Erode (Step, Distance, Threshold, Feather) e Bilateral Blur: grade de até 9x9 leituras, exata até 4 px e espaçada depois disso. Feather aproximado por queda suave.
- Z Combine sem o anti-aliasing da máscara (borda dura).
- Presets `nos_dblur`, `nos_cor2`, `nos_tonemap_r`, `nos_mascara` e `nos_zcombine` em `medir_compositing_jogo.py`. Na RX 6800M a 720p, sem trava, todos ficam entre 906 e 947 fps (base 931).
- Revisão (/code-review): a chave automática do Photoreceptor ficava NaN quando a média passava do máximo amostrado (agora limitada a 0..1); o log no alpha do cache vai codificado em 0..1 (log/24 + 0,5), então um alvo de 8 bits sem float não corta mais a parte negativa; o Determinator do Bilateral Blur também ganha textura intermediária quando é uma cadeia; o Dilate/Erode lê presa à imagem, sem erodir a partir das bordas da tela. Medido de novo: 893 a 914 fps (base 915).
- iGPU: Dilate/Erode e Bilateral Blur usam grade de até 7x7 leituras (9x9 na placa dedicada); o preset nos_mascara foi de +3,0 para +1,9 ms a 720p, mesma imagem. Medidos também nos_filtro (+0,66 ms) e nos_tonemap_r (+1,1 ms, quase tudo no passo com mipmap, igual ao Glare).

## 2026-10-26 - Frente 2: fila QAddFront e m_modified na réplica (SG-04, SG-05)

`SG_QList::QAddFront` conferia a lista errada (`Empty` em vez de `QEmpty`); agora recusa item já na fila secundária. O construtor de cópia de `SG_Node` inicializa `m_modified = true`, então a réplica calcula a transformação no primeiro update, como um nó novo. O teste serial `tools/debug/revisao_scenegraph.cpp` passou a exigir as correções (sai 0 e imprime `SG_ALL_FIXED`); com SG-04/05 aplicados os valores conferiram (`admitted=false shared_item=false`). Build completo e regressões no player ainda não rodados para este commit: rodar no próximo passo.

## 2026-10-26 - Frente 2: movimento global com pai escalado e movimento zero (SG-03, SG-06)

`SG_Node::RelativeTranslate` global desfazia só a rotação do pai; com pai em escala 2 um `applyMovement((1,0,0))` andava 2. Agora divide também pela escala do pai (eixo zero fica sem divisão), e o vertex parent, que herda só a posição, recebe o deslocamento direto. `RelativeTranslate`, `RelativeRotate` e `RelativeScale` com valor neutro (zero, identidade, um) não marcam mais o nó como modificado. Teste serial: `world_delta=1`, 0 callbacks em 50 movimentos zero; pai girado com escala não uniforme e negativa e vertex parent deslocam exatamente o pedido. Física, colisão, vertex parent e animação no player passaram (o player de animação falhou uma vez logo após o link e passou em 4 repetições; o teste depende de atrasos de 90 ms).

## 2026-10-26 - Frente 2: escala zero não gera orientação inválida (SG-02)

As relações normal, slow parent e bone parent extraíam a rotação dividindo por cada eixo da escala mundial; com um eixo zerado a orientação do filho virava NaN/inf. A função `KX_RotationWithoutScale` (KX_NodeRelationships.h) mantém a última orientação do filho quando a escala tem eixo zero ou o resultado não é finito; posição e escala seguem calculadas. Teste serial: `orientation_finite=true`. Regressões de física, colisão e as 4 cenas de animação no player passaram.

## 2026-10-26 - Frente 2: vertex parent avisa os descendentes (SG-01)

`KX_VertexParentRelation::UpdateChildCoordinates` recalculava o filho mas não ligava `parentUpdated`, então um neto com relação normal não acompanhava quando o filho de vertex parent mudava. Agora liga, como a relação normal. Validado no teste serial (`tools/debug/revisao_scenegraph.cpp`: neto em 4) e numa cena `--server` com pai, filho por vértice e neto: mover o filho em +3 levou o neto junto.

## 2026-10-26 - Frente 2: poses e eventos durante catch-up (ANI-01)

- Animação avaliada em cada passo elegível do lote, preservando o gate da taxa global, restrição
  de FPS da cena e half animations. Apenas a deformação é adiada para o último passo.
- Conjunto de deformações pendentes conserva poses de passos anteriores quando o último é
  restringido. Remoção retira o objeto antes de liberar referências; servidor descarta o conjunto
  sem skinning; ImageRender consome trabalho pendente mesmo se a pose atual for restringida.
- Probes C++ de política e acumulador passaram, incluindo input anterior, half animations,
  restrição no último passo, suspensão, servidor, remoção e duplicação de entradas.
- Quatro cenas `--server` passaram (224 passos), com ações, armature/filho de osso e eventos.
  No caso normal, 54 triggers uma vez cada, antes da leitura da lógica. Gerador salva/reabre
  as cenas e inspeciona os dados. Evidências em `artifacts/revisao-animacao-20261026/`.
- Editor/player compilados, instalados e executados em segundo plano. Detector de trabalho
  repetido e selftest passaram sem novos achados nos C++ alterados. Nenhuma janela aberta.
- Pendentes: validação com render/skinning/ImageRender, auditoria parada, contatos dinâmicos e
  custo de CPU. [Relatório e ferramentas](revisao-scenegraph-loop.md). Restam 11 achados SG/CLK.

## 2026-10-26 - Frente 4: personagem removido e callbacks de colisão sem memória liberada

- [Revisão](revisao-fisica.md) FIS-04/05.
- `constraints.getCharacter()` guardado e usado depois de `endObject` no personagem abortava o
  player; agora dá `ReferenceError`.
- Os pontos de contato de um evento de colisão são copiados. Antes, um callback que suspendia ou
  removia um corpo fazia os callbacks seguintes do frame (e a destruição nativa) lerem o contato
  já liberado pela Bullet.
- Regressão em `tools/debug/cenas/criar_cena_revisao_colisao.py`; 5 casos, mais os 9 de física, passaram em `--server`.

## 2026-10-26 - Frente 4: constraint apagada não derruba mais o Python

- [Revisão](revisao-fisica.md) FIS-01/02/03.
- `KX_ConstraintWrapper` guardava o ponteiro da constraint. Usá-lo depois de `removeConstraint` ou
  de `endObject` num dos corpos derrubava o player; agora dá `ReferenceError`, como no veículo.
- `constraint_id` volta a ser sequencial (1, 2, 3…). Antes saía um pedaço do endereço, porque na
  Bullet o id e o ponteiro do usuário dividem uma `union`.
- Regressão em `tools/debug/cenas/criar_cena_revisao_fisica.py`; os 8 casos passaram em `--server`.
- Remover um corpo com a física suspensa agora apaga as constraints dele (FIS-03). Antes elas
  ficavam vivas apontando para o corpo já liberado.

## 2026-10-26 - Frente 2: captura e consumo do joystick por passo (INP-02/03)

- Captura Python antes da lógica, com bordas acumuladas até o consumo. Limpeza após todas
  as cenas de cada passo, nos modos fixo e variável; zero passos preserva as bordas.
- Flags dos sensores deixam de ser limpas na captura SDL e passam a ser consumidas ao fim
  do passo. Mantida a detecção por estado vivo, inclusive controle virtual.
- Diagnóstico C++ passou com zero/um/quatro passos, modo variável, soltura/reaperto acumulados,
  duas cenas simuladas, Evaluate real de botão/eixo e regressão dos 15 botões INP-01.
  Hardware/pipeline substituídos; manifesto de 13 arquivos conferido.
- Build completo de editor/player e instalação passaram após aguardar os testes e builds do
  Claude; nenhum processo dele foi interrompido. O bloqueio inicial LNK1104 e uma colisão de
  instalação com outro Ninja estão detalhados no relatório.
- Editor executou Python em background e encerrou com saída zero; player permaneceu ativo dez
  segundos em `--server`, encerrado pelo smoke. Inicialização validada, não input físico.
- [Relatório e limites](revisao-scenegraph-loop.md). Nenhuma janela aberta; joystick físico pendente.

## 2026-10-26 - Frente 2: soltura e reaperto do joystick (INP-01)

- `KX_PythonJoystick::UpdateJoystickEvents` preserva um estado NONE/ACTIVE por botão e limpa
  as bordas anteriores com Clear; soltar não esvazia mais o estado nem reapertar conserva soltura antiga.
- Diagnóstico C++ atualizado: 15 botões, segurar/soltar/reapertar e 100 ciclos por botão passaram;
  usa corpos extraídos dos fontes atuais, com hardware substituído e manifesto conferido.
- Editor/player recompilados; editor executou Python em background com saída zero; player
  permaneceu ativo por 10 segundos em `--server`, encerrado pelo smoke conforme pre_release.
- [Relatório e limites](revisao-scenegraph-loop.md): joystick físico pendente; INP-02/03 e ANI-01
  continuam reproduzidos. Próxima peça: captura e consumo de bordas por passo lógico.

## 2026-10-26 - Frente 5: LibLoad/LibFree sem liberação dupla nem merge em cena removida

- [Revisão](revisao-conversao-libload.md) LIB-01..03 em `BL_Converter`.
- `LibFree` repetido no mesmo frame não libera a mesma `Main` duas vezes; antes o heap corrompia.
- `LibFree` durante um carregamento assíncrono fica na fila até o carregamento acabar; antes era
  descartado e o Python recebia `True`.
- Remover a cena de destino conclui antes os merges pendentes para ela (`FinishMergesInto`); antes
  o merge caía numa cena já liberada e o player travava.
- Regressão em `tools/debug/cenas/criar_cena_revisao_libload.py`; os 4 casos passaram em `--server`.

## 2026-10-26 - Frente 2: input, joystick e animação no catch-up

- Terceira rodada da [revisão](revisao-scenegraph-loop.md), IDs INP-01..03 e ANI-01. Leitura dos
  caminhos de captura, estado e consumo, pose/bone parents e aplicação de taxas durante o lote.
- Diagnóstico extrai corpos dos métodos atuais e do acumulador, usa CM_Clock real e substitui
  hardware/pipeline. Compilado com MSVC, vcvars64 e VSLANG=1033; execução passou e hashes conferidos.
- Reproduzidos estado vazio na soltura, quatro leituras da mesma ativação em quatro passos e
  descarte de bordas/flags sem consumo lógico. Gate de pose só no último passo conferido no
  agendamento; efeito em armature/Bullet permanece sem teste integrado.
- Sem mudança de produto ou abertura de jogo/janelas. Lista/roadmap atualizados; próxima peça é
  a invariante INP-01. Evidências em `artifacts/revisao-input-catchup-20261026/`.

## 2026-10-26 - Compositing no jogo: aceite, Blur rápido, Glare e Auto Arrange

- Compositing no jogo aprovado com janela. Com Use Nodes, a árvore do compositor vira 2D Filters no fim da
  cadeia (`KX_CompositorFilter`); nós Value/RGB mudam ao vivo com `scene.filterManager.compositor.setUniform()`.
- Blur, Lens Distortion e Glare que recebem uma cadeia leem uma textura intermediária desenhada uma vez
  (antes recalculavam a cadeia a cada amostra). GPU 720p, RX 6800M: Blur após 8 nós de cor 10,1 → 0,82 ms,
  Blur sobre Blur 12,3 → 1,17 ms. iGPU (Radeon do 5900HX): 15,2 → 1,8 ms e 78,7 → 3,0 ms. Imagem igual
  (diferença máx. 1-8/255). `RANGE_COMPOSITOR_NO_CACHE=1` compara; profiler `filter.compositor_cache`.
- Nó Glare no jogo: Fog Glow (soma dos mipmaps da parte brilhante), Streaks, Simple Star e Ghosts, pelas
  fórmulas da 2.79 (limiar por luminância, MixGlare); Quality/Iterations não são seguidos à risca. ≤ 1,3 ms.
- Glare tipo Bloom (como no Blender 5, só no jogo; no render vira Fog Glow): soma de todos os níveis de mipmap
  da parte brilhante, cada um suavizado por 9 amostras. Brilho mais largo e macio que o Fog Glow, mesmo custo.
- Compositing no jogo, nós novos: Filter (Soften, Sharpen, Laplace, Sobel, Prewitt, Kirsch, Shadow, com os
  kernels da 2.79), Pixelate, Translate (com Wrap e Relative), Rotate, Scale (Relative/Absolute), Flip,
  Transform, Map Value, Map Range, Switch, Separate/Combine HSVA e o nó Sun Beams (~Game: 32 amostras).
  Fora da imagem fica transparente, como no render. O Filter e o Sun Beams leem a cadeia anterior de uma
  textura intermediária. Presets `nos_*` no `medir_compositing_jogo.py`.
- Glare Bloom e Sun Beams mais leves: o Bloom lê 4 pontos bilineares por nível no lugar de 9 (mesmo
  filtro 1-2-1); o Sun Beams usa 16 amostras com deslocamento por pixel, lidas no mipmap 2. iGPU (Radeon
  do 5900HX, 720p): Bloom +2,3 → +1,4 ms, Sun Beams +2,4 → +1,5 ms; RX 6800M ≤ 0,1 ms. Imagem igual a
  olho (diferença média 1-2/255). `COMP_UNCAP=1` no `medir_compositing_jogo.py` tira a trava do Game Rate.
- Glare Blender 5 Style: campo Smoothness (padrão 0.1 em nós novos), clamp suave e adaptativo no limiar e no
  Max Brightness como o `adaptive_smooth_clamp` do Blender 5. Nós antigos ficam com 0 (corte seco, igual antes).
  O tipo Kernel do Blender 5 (convolução por imagem/FFT) fica fora do jogo.
- Glare tipo Sun Beams (só no jogo; no render vira Fog Glow): raios da parte brilhante no sentido
  oposto à Sun Position, até Length x diagonal da imagem (sem passar do sol), como no Blender 5; amostras
  com deslocamento por pixel para não formar faixas. Campos novos `sun_pos`/`beams_len` no `NodeGlare`
  (no lugar do `pad_f2`); nó antigo trocado para Sun Beams recebe sol 0.5, 0.5 e Length 0.2.
- Glare "Blender 5 Style" (só no jogo, chave no nó em modo jogo): limiar pelo valor HSV com Max Brightness e
  mistura aditiva com Strength, Saturation e Tint, como o Glare do Blender 5. Campos novos no `NodeGlare`
  com a chave desligada por padrão: arquivos antigos e da Range original saem idênticos (diferença 0).
- Node Editor em modo jogo: selo "Not in Game" nos nós do compositor que não rodam no jogo e "~Game" nos
  aproximados (lista única em `BKE_compositor_game.h`, usada também pelo gerador).
- Botão Auto Arrange ao lado do nome da árvore: colunas pelas ligações; na Logic Tree, um fluxo por faixa
  (sensor / controller / actuator).
- Medição: `tools/debug/cenas/medir_compositing_jogo.py` (presets, `COMP_SHOT` grava print). Para a iGPU:
  valor `GpuPreference=1;` em `HKCU\Software\Microsoft\DirectX\UserGpuPreferences` para o runtime
  (remover depois). O FPS trava no campo FPS (Game Rate); medir pelo tempo de GPU do profiler.

## 2026-10-26 - Frente 6: mensagens de Logic Bricks

- `GetMessages` sem destinatário não duplica mais o broadcast (World Sound executava cada comando de
  áudio 2x). [Revisão](revisao-logica-python.md), LOG-01.

## 2026-10-26 - Frente 2: rel?gio, acumulador e suspens?o

- Continua??o da leitura linha a linha dos trechos de tempo de `KX_KetsjiEngine`, bindings e
  consumidores de suspens?o. [An?lise e evid?ncias](revisao-scenegraph-loop.md), IDs CLK-01..05.
- Diagn?stico extrai os corpos atuais de m?todos/bloco do acumulador; compila tamb?m `CM_Clock`
  e `KX_CutsceneManager` reais, com servi?os substitu?dos por stubs, sem abrir jogo ou janela.
- MSVC com vcvars64 e VSLANG=1033: build e execu??o passaram. Confirmados quociente n?o finito
  na pausa zero, rel?gios sem escala versus delta escalado, cap negativo e evento de cutscene
  atravessado ao retomar com tempo global. Suspens?o de a??es conferida aritmeticamente.
- Contrato de rel?gio externo registrado por an?lise est?tica. Sem altera??es de produto,
  build dos execut?veis, benchmark ou alega??o de integra??o. Logs/hashes em
  `artifacts/revisao-relogio-20261026/`. Roadmap e observa??o antiga do Plano 8 atualizados.

## 2026-10-26 - Revisão do multiplayer: saída de jogadores

- `Quit`, kick e violação agora geram `ClientExpired`: os objetos do jogador são removidos ou voltam ao
  servidor em vez de ficarem com dono inexistente (e serem herdados por quem pegasse o mesmo id).
- Kick entrega `ClientLeft`/`ClientExpired` no próximo `update()` da sessão.
- Manager devolve ao servidor o dono dos objetos de cena quando o jogador expira.
- ENet limita pacote a 64 KiB e dados em espera a 4 MiB por peer (antes 32 MiB cada).
- Frente 7 lida inteira: BitStream, mensagens, snapshot, sessão, replicação, RPC, predição, lag
  compensation, WebSocket, LAN e transportes.
- [Revisão](revisao-multiplayer.md); `net_tests` 121/121.

## 2026-10-26 - Frente 2: revisão de SceneGraph e sequência da simulação

- Lidas 2.354 linhas de 13 arquivos de nós, filas, relações de parenting e pipeline. Consulta seletiva
  do engine principal; relógio/acumulador ainda pendentes. [Relatório](revisao-scenegraph-loop.md).
- Harness serial compilou os fontes reais e reproduziu descendente stale no vertex parent,
  orientação não finita com escala zero, movimento global afetado pela escala do pai e reinserção
  inválida em QAddFront (sem uso atual encontrado). Movimento zero gerou 50 callbacks em 50 chamadas;
  setter idêntico gerou zero. Não é benchmark de FPS nem teste de concorrência.
- Registrado por leitura membro m_modified não inicializado na cópia de SG_Node, sem reprodução
  do impacto no jogo. Evidências em `artifacts/revisao-scenegraph-20261026/`.
- Sem alteração de produto ou abertura de janelas/jogo. Modelo local indisponível por conexão
  recusada; análise direta e selftest do detector concluídos. Mudanças concorrentes preservadas.

## 2026-10-26 - Segunda revisão da frente 8 pelo Codex

- Conferidos os oito commits de dados/editor/plataformas até 40762df8. Três casos reproduzidos:
  limpeza Web fora do destino protegido, diretórios aceitos como marcadores e seleção bloqueada
  no Scene Overview. Identificado por leitura desequilíbrio de referências no Player Anim.
- Cutscene: cópia/remoção preservaram contagem de usuários e independência dos eventos. Sete
  cópias com metadados de versão alterados passaram; isso não substitui arquivos com DNA antigo.
  RNA/UI e caminhos relativos/junction testados em background; suíte Web 136/136, saída zero.
- [Achados, prioridades e limites](revisao-dados-editor.md). Evidências em
  `artifacts/revisao-cruzada-frente8-20261026/`. Sem mudança de produto, novo build ou execução do jogo.
- Correção (Claude): export Web usa temporários exclusivos e não apaga pastas vizinhas; marcadores
  precisam ser arquivos; Overview recusa objeto com seleção bloqueada sem limpar a seleção;
  Player Anim libera proxy/retorno e mostra o erro do `Action()`. Web 136/136.

## 2026-10-26 - Revisão e correção do helper de argumentos Python

- Helper comum revisado linha por linha e 25 usos em nove arquivos conferidos quanto a formato,
  nomes, tipos e destinos. Cache estático por tipos confundia keywords de setParent/replaceMesh;
  ambas as ordens foram reproduzidas. Lista temporária de nomes também era retida pelo cache.
- Helper usa array local de nomes e parser público, sem estado compartilhado. Testes alternados
  passaram nas duas ordens: 41 verificações em cada processo. Sete regressões anteriores passaram;
  CTest 15/15 em 46,41 s. Player atualizado e hash estável nas nove execuções.
- Build inicial interrompido por LNK1104 de objeto temporariamente ausente, com outro ninja observado
  na mesma pasta. Após a concorrência terminar, alvo RangeRuntime passou. O usuário fechou o editor;
  build final de RangeEngine/RangeRuntime passou. Editor atualizado reabriu a cena em background,
  com inspeção de nove objetos e três controladores; runtime preservou o hash já testado.
- [Relatório](revisao-parser-python.md) separa o que foi validado das pendências de LibLoad/lookAt.
  Evidências em `artifacts/revisao-parser-python-20261026/`; frente 8 preservada.

## 2026-10-26 - Correções de KX_GameObject e regressões validadas

- Corrigidos OBJ-01/02/03: autoatribuição de LOD, retomada da lógica ao retirar o último culling de
  física e divisão por eixo de escala singular. Parenting singular é rejeitado antes de mudar a hierarquia.
- Corrigidos PY-01 a PY-08: referências dos getters, damping sem mutação em erro de conversão,
  aridade de raycast vazio, representabilidade em float, chaves não textuais e contratos de parsers.
  Keywords dos setters de peso/velocidade de camada também funcionam, com listas próprias por método.
  Mudança visível: `gameOb[chave]` com chave não-hashável (lista, dict) lança `TypeError`, como um
  `dict`, em vez de `KeyError`. Docstrings de `setActionLayerWeight`/`Speed` agora dizem que `layer`
  é obrigatório e o valor é opcional (padrão 0), como o parser sempre fez.
- O teste de keywords revelou cache compartilhado por tipos no helper comum de parsing. As duas
  chamadas corrigidas usam o parser público; revisão global do helper permanece no roadmap.
- Build final de editor/player concluído com vcvars64 e VSLANG=1033; CTest 15/15. Sete modos de
  regressão completaram com saída zero, inclusive o caso de LOD que antes terminava em corrupção de heap.
  Verificador estático/selftest passaram; cinco contadores de atualização em zero na cena parada
  após aquecimento. Evidências em `artifacts/correcoes-gameobject-20261026/`.
- Relatórios do [núcleo](revisao-kx-gameobject.md) e [bindings](revisao-kx-gameobject-python.md)
  preservam o diagnóstico original e acrescentam o estado corrigido. Hipóteses e contratos de réplica
  continuam abertos. Nenhuma alteração na frente 8 ou nos projetos do usuário.

## 2026-10-26 - Revisão integral dos bindings de KX_GameObject

- Lidas 4.728 linhas dos dois arquivos de bindings. Com o núcleo/header da rodada anterior, são
  8.881 linhas da classe revisadas; [relatório](revisao-kx-gameobject-python.md) documenta contratos,
  compreensão por trecho, achados e limites. Sem alterações de C++.
- Reproduzidos: referência extra por consulta de malha; referência ausente de None no LOD vazio;
  damping alterado mesmo com falha de conversão; retorno do raycast degenerado com tamanho incorreto;
  parâmetro de veículo finito convertido em infinito; consulta de chave inteira divergente entre APIs.
- Identificados dois contratos incorretos do parser C. As chamadas de pose matching e half animations
  completaram normalmente; não há crash reproduzido nesses testes. Riscos estáticos ficam separados.
- Cena gerada, reaberta e inspecionada. Quatro modos completaram dez frames com saída zero no player
  instalado (Python 3.11.7). Gerador em `tools/debug/cenas/criar_cena_revisao_gameobject_python.py`;
  resultados e hashes em `artifacts/revisao-gameobject-python-20261026/`. Frente 8 preservada.

## 2026-10-26 - Revisão do núcleo de KX_GameObject

- Leitura integral de 4.153 linhas do núcleo C++ e header, com contratos e compreensão por trecho no
  [relatório](revisao-kx-gameobject.md). Bindings consultados seletivamente, ainda sem revisão integral.
- Cena controlada gerada, reaberta e inspecionada. Reproduzidos: corrupção de heap na autoatribuição
  do LOD, lógica suspensa após desligar culling de física e valores infinitos com escala singular do pai.
  Controle de LOD sem atribuição e os outros dois modos completaram 45 frames com saída zero.
- Confirmados compartilhamento da lista de callbacks de colisão e reset dos parâmetros armazenados
  de veículo nas réplicas; contrato esperado ainda pendente. Riscos estáticos registrados separadamente.
- Gerador em `tools/debug/cenas/criar_cena_revisao_gameobject.py`; evidências, hashes e resultados em
  `artifacts/revisao-gameobject-20261026/`. Sem mudanças de C++ ou novo build. Trabalho concorrente
  na frente 8 (dados/editor/exportação) preservado.

## 2026-10-26 - Revisão integral de KX_Scene e quatro defeitos reproduzidos

- Lidos `KX_Scene.cpp` e `KX_Scene.h` integralmente e seguidos os contratos necessários em objetos,
  callbacks Python, conversão e simulação. [Relatório](revisao-kx-scene.md) registra compreensão por
  trecho, achados com referências e limites da revisão.
- Cena isolada gerada/reaberta/inspecionada: reproduzidos dois crashes `0xC0000005` (lista de callbacks
  limpa durante execução e sequência ignore que lança em explode), reset de gravidade sem terremoto e
  busca de template inconsistente após rename. Scripts e logs separados dos projetos do usuário.
- Nenhuma alteração de C++ nem correção aplicada. Gerador reutilizável em
  `tools/debug/cenas/criar_cena_revisao_kx_scene.py`; evidências locais em
  `artifacts/revisao-kx-scene-20261026/`. Pendências registradas no roadmap.
- Validação documental: `check_docs.py` sem erros/avisos; documentos novos também conferidos
  explicitamente pelas rotinas do verificador. Casos finais no player: básico termina em oito ticks;
  as duas reproduções de crash encerram com código 11 e backtraces nos símbolos esperados.

## 2026-10-26 - Levantamento dos módulos críticos para análise de código

- Adicionado [roteiro por módulo](levantamento-modulos-criticos.md), com prioridade arquitetural,
  tamanho observado, arquivos de entrada, dependências e validações propostas.
- Conferidos trechos de simulação, culling, componentes, física e mensagens. Registrada a divisão já
  existente do GameObject e os dois caminhos de registro de componentes (réplica e pós-conversão).
- Escopo documental e análise estática seletiva; sem alteração de runtime ou benchmark.
- Atualizadas referências de linhas/tamanhos nos mapas gameengine e GPU com `check_docs.py --fix`;
  verificação final de 91 documentos e 6 mapas: zero erros e zero avisos.

## 2026-10-26 - FPS Counter (contador compacto)

- Render > Display e Game > Overlays: **FPS Counter** (`game_settings.show_fps_counter`, bit `SCE_SHOW_FPS_COUNTER`
  em `gm.lodflag`, pois `gm.flag` não tem bit livre). Liga só a janelinha de taxas (Logic/Render/Animation)
  com a contagem de draw calls do último quadro, sem o profile completo. Vale também no jogo exportado (o
  runtime lê a opção da cena). `Show Profile` segue como antes.

## 2026-10-26 - PCSS vira sombra dura em Low/Very Low + menu simples de filtro

- Presets de qualidade Low e Very Low (e Auto quando resolve para Low: iGPU, Web, Android) desenham lâmpadas
  PCF Penumbra com sombra dura e não compilam o código do PCSS (flag `SHADOW_PCSS` some do shader). A escolha
  da lâmpada não é alterada, então voltar para Medium/High traz o PCSS de volta. Decisão central em
  `gpu_lamp_pcss()` / `gpu_pcss_allowed()` em `gpu_material.c`.
- Painel da lâmpada (Use Shadow > Buffer): linha **Look: Hard / Soft / Realistic** (NONE / PCF / PCF Penumbra)
  acima da lista completa de filtros. Com cascatas e Realistic, Samples e Soft aparecem (o CSM usa PCSS).
- Teste: `tools/debug/cenas/criar_teste_pcss_preset.py` (Very Low/Low `0x42`, Medium/High `0x442`).

## 2026-10-26 - Sombra de sol com cascatas (CSM) no Principled

- O laço de luzes do Principled agora recebe a sombra do sol com CSM: slot com `enabled = 3` usa uniforms
  `unfcsm*` (mapas das cascatas de fora, matrizes, bias, imat, splits, filtro igual ao clássico, PCSS incluso).
  O shader só ganha os samplers extras (flag `SHADOW_CSM`) quando algum sol tem cascatas, por causa do limite
  de 16 samplers na Web. Unidades de textura: max-8 e max-13.
- Limites: um sol CSM por draw; sol com VSM continua sem sombra no Principled; sombra colorida no CSM só no
  material clássico; sem fade entre cascatas.
- Teste: `tools/debug/cenas/criar_teste_csm_principled.py` (shaders `0x842` compilam sem erro no `--server`).

## 2026-10-26 - Auto Static Batch (opção da cena)

- Scene > Level of Detail > **Auto Static Batch** (`scene.game_settings.use_auto_static_batch`, bit
  `SCE_AUTO_STATIC_BATCH` em `gm.lodflag`, nunca usado antes; arquivos antigos ficam desligados). Ligada, a
  conversão põe no Static Batch, sem marcar um por um, toda malha Static/No Collision sem logic bricks nem
  componentes, sem pai, sem animação (action, drivers, NLA), com cor de objeto branca e sem LoD/deformador/
  destruição. Réplicas de grupo entram (ficam na raiz da cena). Objetos marcados à mão seguem iguais.
- Script que mexe num objeto pelo nome continua funcionando: o membro sai do lote ao se mover (custo de
  remontar o lote uma vez). Cor de objeto alterada por script num membro não aparece (o lote usa a do primeiro);
  por isso cor diferente de branco fica fora.
- Teste sem janela: `tools/debug/cenas/criar_teste_auto_static_batch.py` (ligado e desligado, RESULTADO OK).
  A saída do lote ao mover só acontece no desenho e não é coberta pelo `--server`.

## 2026-10-26 - Property Actuator: Add numérico sem alocar

- Cena nova de estresse de lógica: `tools/create_perf_logic_test.py` (500 e 2000 cubos, cada um com
  Always → AND → Motion + Property Add, ou o mesmo num controller Python de módulo). Medir com
  `tools/run_perf_suite.py projects-teste/perf/logic`.
- O perfil (com PDB) dos bricks mostrou alocação (`RtlAllocateHeap`/`RtlFreeHeap` ~8,5%) vinda do
  `SCA_PropertyActuator::Update` no modo Add: montava `EXP_Operator2Expr` + `EXP_ConstExpr` e um valor novo a
  cada quadro. Agora int + int e float + float somam direto na propriedade (`AddInPlace`), com o mesmo resultado
  (o float mantém o arredondamento para 0 abaixo de 0,001); tipos misturados seguem o caminho antigo.
- Conferido: Add int, float, float minúsculo, int + "2.7" e float + "3" dão os mesmos valores nas duas versões
  após 30 quadros. A/B 3 rodadas alternadas: bricks 2000 obj 6,11 → 4,84 ms (−20,8%), 500 obj −17%; Python
  não passa por aqui (diferença dentro do ruído).

## 2026-10-26 - Buckets: material marca se tem malha visível no passe

- `RAS_MaterialBucket` ganha `MarkActive/HasActive`, ligado em `ActivateMesh` e limpo com os slots. `PrepareBuckets`, `GenerateTree` e a limpeza pulam materiais sem nada visível sem varrer as malhas (antes eram 3 varreduras completas por face de sombra).
- Perfil com PDB (`tools/debug/sampler`, 900 obj/8 luzes/N mat): sombras ~54% do quadro, driver ~28%; culling por face 20% e montagem da árvore 17% do passe de sombra.
- A/B 3 rodadas alternadas: 8 de 10 cenas de CPU 1-5% mais rápidas (900o_8l_1m −4,7%), draw calls iguais; 900o_4l_Nm +4,9% dentro do ruído da base (10,5%).

## 2026-10-26 - TrackLine.locate(): busca global testa todos os segmentos

A busca global (sem `seg`, ou quando o carro se perde) pegava o vértice mais perto e testava só os
dois segmentos ligados a ele. Com pontos de espaçamento desigual isso escolhia o segmento errado:
`TrackLine([(0,0,0),(100,0,0),(50,10,0),(50,11,0)]).locate((50,0,0))` dava o segmento 1 a ~9,8 m
em vez do 0 a 0 m (achado pela revisão do Codex). Agora projeta em todos os segmentos; o custo é o
mesmo laço O(n) que já existia. A busca local com `seg` não mudou.

## 2026-10-26 - CPU: passes de sombra pulam materiais sem nada visível

- `RAS_MaterialBucket::GenerateTree` sai antes de consultar instancing (chamadas virtuais) quando nenhuma malha do material está visível para a luz; cada um dos ~43 passes de sombra percorria os 900 materiais.
- No passe com shader de sombra único, o cull face só é reenviado ao GL quando muda entre materiais.
- Cena pbr_900o_8l_Nm_cpu: 16,36 → 15,48 ms (−5,4%); demais cenas −1 a −4%. O custo restante é por malha distinta (900 cópias), não por material.

## 2026-10-26 - CPU: leitura de arquivos antigos sem casar campos a cada bloco; amostrador de CPU

- **Amostrador sem administrador** (`tools/debug/sampler/range_sampler.cpp`): abre o processo, pausa a thread
  principal a cada ~1 ms e soma a pilha por função usando o PDB (WPR/xperf exigem admin). `SAMPLER_FILTER=nome`
  separa fases (ex.: `EngineMainLoop` = quadros, `BLO_read_from_file` = leitura). `run_perf_suite.py --exe
  tag=caminho` compara dois binários alternando as rodadas.
- **Leitura de `.range`**: `DNA_struct_reconstruct` era ~94% do tempo de ler a cena perf de 900 objetos — para cada
  bloco casava de novo os campos pelo nome (`strlen`/`atol`/`strcmp`). Agora `DNA_reconstruct_info_new` monta, uma
  vez por tipo de struct, os passos (offset, tamanho, cast) com as mesmas regras, guardados no `FileData` (cada
  arquivo tem o seu; LibLoad assíncrono segue seguro). Conferido byte a byte com o caminho antigo em ~17 mil blocos
  de 40 arquivos (Rolima, demos, YoFrankie 2.4x, Range Store): zero diferenças. Editor `-b`: cena perf 3,50 → 2,61 s,
  `_overlay_build_test_out` 4,39 → 3,33 s; arquivos já salvos com o DNA atual não mudam.
  Diferença única (achada na revisão do Codex): campo que é array de structs e cresceu (`arr[1]` → `arr[3]`). O
  código antigo só avançava pelos elementos copiados e gravava os campos seguintes dentro do array; o plano avança
  pelo campo inteiro, então eles vão para o lugar certo e o resto do array fica zerado. Nenhum dos 40 arquivos
  tinha esse caso.
- Achados do perfil dos quadros (cena perf 900 obj/8 luzes): 60% em `KX_ShadowRenderer::Render`; as sombras custam
  5,3 ms com 1 material e 8,1 ms com 900, mesmo com shader de sombra único e os mesmos draw calls — custo por
  material (árvore + nós + troca de VAO) em cada um dos 43 passes. Próximo passo: agrupar o passe de sombra por
  malha. Guardar `UseInstancing` no shader tirou a função do topo mas não mudou o ms/quadro (revertido).

## 2026-10-25 - CPU: API Python mais barata e Range.types.TrackLine para IA de corrida

- `obj.get` com METH_FASTCALL e busca de propriedade sem alocar string (0,34 → 0,20 µs); `obj["x"] = número`
  grava no valor existente (0,55 → 0,33 µs) e inteiro grande dá `OverflowError` em vez de deixar exceção pendente;
  `update()` dos componentes sem recriar nome/argumentos; grain 256 no culling paralelo.
- **`Range.types.TrackLine(points)`**: polilinha fechada em C++ para IA de corrida, com `locate(pos, seg, back,
  ahead, lost)`, `point(s)`, `side(s)`, `setProfile(nome, valores)`/`profile(nome, s)` e `length`. Mesmas contas
  da versão Python (diferença < 0,1 mm, float32 x double); `locate` 128 → 3,3 µs.
- RolimaRacer (`pole_position.py` usando o TrackLine + faixa base guardada por carro): Components 8,7 → 6,9 ms
  por quadro na corrida com 20 pilotos. Física medida por dentro do Bullet: o custo é a colisão carro (composto) ×
  malha visual da pista (8,4k-8,8k faces); a saída é uma malha de colisão simplificada no jogo.

## 2026-10-25 - Sombras: PCSS (filtro PCF Penumbra) no clássico, Principled e CSM

- O filtro **PCF Penumbra** não compilava (lia o mapa de sombra como `sampler2D`). Agora é PCSS: sombra dura no
  contato e macia longe do objeto. Busca de bloqueadores só com comparações de profundidade (sem textura extra,
  funciona no WebGL2); Soft define o tamanho da luz (Sun Soft 3 ≈ 3,4°; Soft 6 recomendado); Samples > 1.
- Funciona em Spot e Sun (com e sem CSM) no material clássico e no Lamp Data; no Principled em Spot e Sun sem CSM
  (o Principled não recebe sombra de CSM, limite anterior). No Principled os outros filtros PCF continuam com a
  leitura simples, então cenas existentes não mudam.
- Compilação: o PCSS do Principled só entra no shader (`#define SHADOW_PCSS`) quando alguma lâmpada usa o filtro;
  sem isso a 1ª abertura na Web subia de 31 s para 51 s em toda cena com Principled.
- Custo: 64 leituras de sombra por pixel por lâmpada (PCF 16, sombra dura 1). Commits a6913c0d, 9c1146a6,
  11e2c055, f9026fb8. Cenas de teste: `tools/debug/cenas/criar_cena_pcss.py`, `criar_cena_pcss2.py`.

## 2026-10-25 - Diálogos sem código: nó Dialogue Box (UI Tree) e Setup Dialogue no objeto Text

- **UI Tree > HUD > Dialogue Box**: caixa de diálogo 2D que quebra o texto na largura do nó, pagina pela
  altura e escreve letra a letra (Speed letras/s, som opcional por letra). Enter/Espaço/clique/botão A
  completa a página e depois avança; seta piscando quando a página terminou. `|` força página nova, `\n`
  linha nova, `{prop}` mostra propriedades; Speaker opcional em cima. Saídas **On Page** e **On Finish**.
  Fonte do texto: **Text** (digitado), **Property** (vazio esconde, o fim esvazia) ou **Text Object** (lê o
  texto de um objeto Text e o esconde no 3D enquanto a caixa mostra).
- **Ação Show Dialogue** (UI Tree): grava o texto numa propriedade de qualquer objeto (Dialogue Box com
  Source = Property, ou `Text` de um objeto Text) — botão abre conversa sem script.
- **Game Text > Text Box > Setup Dialogue**: no objeto Text 3D liga Always + `range_text_dialogue.main` e as
  propriedades `td_speed`, `td_end` (Hide/Restart/Keep, botões no painel) e `td_message` (mensagem no fim).
  Trocar o texto recomeça e reaparece. Remove Dialogue desfaz.
- Teste `--server`: objeto Text 6 páginas, avanço, esconde no fim e volta com texto novo; Dialogue Box por
  propriedade 2 páginas → fim esvazia a propriedade e some; Text Object esconde o 3D; palavra gigante cortada.

## 2026-10-25 - Texto: Text Boxes funcionando no jogo (quebra de linha, páginas, máquina de escrever)

- O painel Text Boxes do objeto de texto era ignorado pelo `KX_FontObject`: só `
` quebrava linha. Agora a
  1ª caixa vale no jogo: **Width** quebra por palavra (palavra maior que a caixa é cortada entre letras, UTF-8),
  **Height** limita as linhas e divide em páginas (`altura / (Size × Line Spacing)` linhas por página). Funciona
  com fonte e com atlas de bitmap. Width/Height 0 = comportamento antigo.
- Python novo em `KX_FontObject`: `textBox` (w, h, RW), `lines` (linhas após a quebra), `page` (RW, limitado),
  `pageCount`, `visibleCharacters` (efeito máquina de escrever, -1 = tudo; o corte acontece depois do
  alinhamento, então o texto não "anda" enquanto aparece) e `characterCount` (caracteres da página).
- Otimização: `obj.text = mesmo_texto` (HUD que reescreve todo frame) não refaz layout nem bounds;
  `split_string` sem cópia.
- Limite conhecido: o alinhamento X/Y continua no bloco inteiro (não por linha dentro da caixa); a posição X/Y
  da caixa não desloca o texto.
- Teste: `--server` com caixa 6×2,4: 15 linhas, 8 páginas, `page=99` → 7, `visibleCharacters=5` encolhe as
  dimensões, `textBox=(0,0)` volta a 2 linhas.

## 2026-10-24 - Logic Tree: Color desligado pelo usuário é respeitado

- `LogicNode.paint()` religava a cor do conjunto a cada compilação mesmo com Color desligado no nó. Agora o
  nó guarda `range_logic_painted`; desligado com a nossa cor ainda no campo = escolha do usuário. Teste em
  background (4 casos) e `f6`/`f7` sem falhas.

## 2026-10-24 - Range Trace: módulos scripts e runtime no relatório e no launcher

- A engine já gravava `scripts`, `memory`, `sound`, `scene_add` e `scene_remove` (`09b397e2`), mas o
  `relatorio_trace.py` ignorava esses eventos e o launcher não oferecia os módulos. Agora o HTML tem as seções
  Scripts (média ms/frame, pior frame, total, chamadas) e Runtime (memória início/pico/fim, cenas, sons), o
  `resumo.md` traz os mesmos itens e o launcher lista `scripts` e `runtime`.
- `scene_add` passou para `KX_SceneScheduler::PostProcessScene`: antes só o `AddScene` gravava, e
  `replace`, overlay/background agendados e cenas async ficavam de fora.
- Teste: cena do World Sound em `--server` com `frames,scripts,runtime`: controlador listado, memória
  222 → 231 MB, `+A -A +B -B`.

## 2026-10-24 - World Sound: comandos por mensagem (etapa 3)

- Mensagem com assunto `audio` e sem destinatário (Message actuator ou `sendMessage`) comanda os módulos:
  `play music`, `play ambient chuva fade=2`, `stop music fade=1`, `pause`/`resume <módulo>`,
  `next`/`prev <módulo>`, `volume music 0.5`, `stopall`. Nomes com espaço entre aspas. Comando inválido só
  avisa no console. `KX_AudioManager::ExecuteCommand`; a engine lê as mensagens logo após cada troca de lista
  (inclusive nos passos extras do fixed timestep), então nenhuma se perde.
- Teste headless (`--server`): volume mudou por mensagem; comando desconhecido e módulo inexistente não
  derrubam o jogo. Tocar não dá para conferir sem janela (o servidor não toca som, nem pela API Python).
- Windows: editor e player relinkados e `ctest` 15/15 de novo.

## 2026-10-23 - RNA: rna_object.c dividido (rna_object_game.c)

Sem mudança de comportamento. As definições dos sistemas da engine no Object (partículas GPU, reverb, raio,
rede, destruição, explosivo, deformação) e seus callbacks saíram de `rna_object.c` (5.492 → 4.024 linhas)
para `rna_object_game.c` (1.586), novo item de `PROCESS_ITEMS` (`RNA_def_object_game`, logo após
`RNA_def_object`) e de `DEFSRC`. Precisa ser item próprio: o makesrna põe o código gerado de cada struct no
`_gen.c` do arquivo que o definiu, então callbacks e `rna_def_` ficam juntos. Três funções usadas pelos dois
arquivos viraram não-static em `rna_internal.h`. Mapa em `docs/code-map-rna-object.md`.

## 2026-10-23 - Build Windows, ctest e divisão do properties_game.py e do KX_Scene.cpp

- Windows: editor e player compilados após as mudanças só testadas no Linux. O install falhava
  procurando `debugmode_configfile/imgui.ini`; era `cmake_install` desatualizado, resolvido com `cmake .`.
- `ctest` no Windows: 14/15; `script_load_modules` caía em `range_ui_runtime` (só de jogo, importa
  `Range`). Adicionado à lista de exclusão (`de08a965`); 15/15.
- `bl_ui/properties_game.py` (3.365 linhas) dividido em `properties_game_object/physics/render/scene/world/light.py`.
  O arquivo original reexporta tudo e mantém a tupla `classes`: ordem de registro e imports do flowmenu
  idênticos. Conferido no editor em background (mesmas 1.006 classes registradas, mesma ordem de `classes`),
  pyflakes sem nome novo indefinido e `ctest` 15/15. Falta aceite visual da aba Game.
- `Ketsji/KX_Scene.cpp` (5.349 linhas): cutscene e Trace Rail (750 linhas) movidos sem alteração para
  `Ketsji/KX_SceneCutscene.cpp`, mesma classe `KX_Scene`. Editor e player compilam, `ctest` 15/15.
- `Ketsji/KX_GameObject.cpp` (7.135 linhas): bindings Python movidos sem alteração para
  `Ketsji/KX_GameObject_Python.cpp` (mathutils, tabelas, tipo e atributos) e
  `Ketsji/KX_GameObject_PyMethods.cpp` (métodos); o núcleo C++ fica com 2.728 linhas. Validado no CI Linux.
- Mapa novo `docs/code-map-gpu.md` (gpu_material.c e gpu_shader_material.glsl, com receitas). `tools/check_docs.py` passa a conferir funções livres C/GLSL (antes só `Classe::Metodo`), o que revelou e corrigiu dezenas de linhas velhas nos mapas antigos.

## 2026-10-23 - Logic Tree: Highlight Active ao vivo e abas com nome

- Botão **Highlight Active** no cabeçalho da Logic Tree: com o jogo rodando no editor, nós que disparam ganham moldura, portas acendem pelo caminho e os fios brilham com o pulso correndo (como no Logic Editor). Brilho vem de `debug_intensity` (novo, só leitura) em Sensor/Controller/Actuator; `wm_event_system.c` redesenha áreas de nós da Logic Tree.
- Barra de abas dos editores de nós mostra ícone + nome; abas da Logic Tree com os ícones do menu Add do Logic Editor.
- Nós de brick: seção **More** recolhível mostra os demais campos (pulso, Skip, Tap, Invert) dentro do nó.

## 2026-10-23 - UI Tree: template e guia

- Painel UI Tree: **+ Menu** (Menu/Opcoes com som e volume), **+ HUD** (vida e velocímetro) e **Setup Game Logic** (Always + `range_ui_runtime.main` e propriedades na câmera, sem duplicar).
- Guia de uso em `docs/ui-tree.md`.

## 2026-10-23 - Logic Tree F6 (destaque dos nós que dispararam)

- `SCA_ILogicBrick`: atributo Python `fireCount` (virtual `GetFireCount`: subidas do sensor, inícios do
  actuator; 0 nos controllers).
- `range_logic_tree.py`: com o Debug Mode da cena, a compilação cria o texto `range_logic_trace.py` e um par
  Always + controller Python Module por estado. Ao remover a cena (fim do jogo), ele grava
  `%TEMP%/range_logic_trace.json` com o `fireCount` dos bricks. O `game_post` pinta de verde os nós que
  dispararam, e o painel N mostra a contagem e o botão Clear Highlight. O `game_pre` limpa o destaque.
- Revisão da F5: `compile_object(ob, scene)` usa a cena de `compile_all` (objeto ligado em várias cenas); dica
  de nó renomeado no painel N; pausa num gatilho segue o sensor sem o Not (documentado).
- Teste `tools/tests/logic_tree/f6_highlight_test.py` (build + runtime + `check`).

## 2026-10-23 - Logic Tree F5 (depuração) e ícones das abas

- `range_logic_tree.py`: o registro (`logic_tree_record`) guarda `nodes` (`"tipo:brick"` -> nó), com
  `bricks_of_node()`/`node_of_brick()`; o painel N mostra os bricks que o nó ativo gerou no objeto ativo.
  Opção "Pause When Fired" em gatilhos e ações (rótulo com `*`): com o Debug Mode da cena ligado, compila um
  actuator Scene Suspend da própria cena ("Pause: <nó>"), ligado ao controller da ação ou a um And próprio do
  gatilho. Sem Debug Mode nada é gerado. O botão de pausa da janela de depuração retoma.
- `interface_panel.c` (`UI_panel_category_icon`): ícones para as abas Triggers (HAND), Logic (LOGIC), Recipes
  (PACKAGE) e Mifth (CURVE_BEZCURVE). Compilado isolado (cl) no Windows; falta o build do executável.
- Teste `tools/tests/logic_tree/f5_debug_test.py` (16 provas) e `f5_runtime_check.py` (a cena pausa no tick 21
  enquanto outra cena continua), Windows. F1-F4 continuam passando.

## 2026-10-23 - Logic Tree F4 (todos os bricks e Run Python)

- `range_logic_tree.py`: nós para os demais sensores (Delay, Random, Radar, Movement, Joystick, Animation Event,
  Actuator State, VR Head) e actuators (Camera Follow, Mouse Look, Edit Object, Property completo, Random Value,
  Scene, Game, Parent, Visibility, Constraint, 2D Filter, Vibration, State), gerados do RNA. Nó Run Python vira
  controller Python Module. Campos do painel N só vão ao brick quando alterados.
- Teste `tools/tests/logic_tree/f4_nodes_test.py` (9 provas + runtime do Run Python), Linux.

## 2026-10-23 - Logic Tree F3 (receitas)

- `range_logic_tree.py`: menu Add > Recipes com 6 receitas (Walk WASD, Jump, Collect Item, Health and Damage,
  Door with Key, Moving Platform) feitas de nós comuns num Frame, no cursor; cria as propriedades de jogo que
  faltam. Nós novos: Ray, Near, Toggle Property, Send Message.
- Testes `tools/tests/logic_tree/f3_recipes_test.py` (10 provas) e `f3_runtime_check.py`, Linux.

## 2026-10-23 - Logic Tree F2 (Then, Frames de Estado, Go To State)

- `range_logic_tree.py`: saída Then em Wait, Sound e nos nós novos Play Action, Steering e Video (sensor Actuator
  Finished); Frame com "Logic State" vira um estado (nome em `state_names`, estado inicial, um bit por
  controller); nó Go To State vira actuators State Remove + Add. O registro guarda nomes e bits iniciais
  alterados e os desfaz ao recompilar. Erros novos: Then de ação sem gatilho, estado inexistente, Frames com o
  mesmo nome.
- Testes `tools/tests/logic_tree/f2_compile_test.py` (13 provas) e `f2_runtime_check.py` (plataforma vai-e-volta
  no `AnastacioRuntime --server`, fases de 32 ticks), Linux.

## 2026-10-23 - Logic Tree F1 (árvore, nós e compilador)

- Novo `source/release/scripts/startup/range_logic_tree.py`: tipo de árvore "Logic Tree", `Object.logic_tree`
  e `Object.logic_tree_record`. Nós Triggers (Always, Key, Mouse, Collision, Property, Message), Logic (And,
  Or, Not) e Actions (Motion, Set Property, Add to Property, Sound, Remove Object, Wait), com campos copiados
  do RNA dos bricks. Compila em `game_pre`/`save_pre` e pelo botão Compile (painel N e cabeçalho do Logic
  Editor) no grupo `Tree: <nome>`; recompilar troca só os bricks registrados.
- Regras: gatilho direto ou E/Ou só de gatilhos viram And/Or nativos; o resto vira um Expression com nomes ASCII;
  várias entradas numa ação são um Ou; gatilho dentro de Não liga o pulso de nível falso (senão o controller não
  roda com o gatilho parado em falso); controllers vão para cada estado inicial do objeto.
- Achados: `PropertySensor.value_min` grava no mesmo campo de `value` (fica fora do nó); os operadores de
  bricks exigem objeto ativo, então a compilação passa o objeto pelo contexto (salvar sem seleção funciona).
- Testes `tools/tests/logic_tree/f1_compile_test.py` (13 provas no editor) e `f1_runtime_check.py` (5 regras,
  0 diferenças em 118 ticks no `AnastacioRuntime --server`), Linux.

## 2026-10-23 - Plano da Logic Tree (lógica por nós)

- Novo `docs/logic-tree-plan.md`: árvore de nós de lógica como complemento aos Logic Bricks. Proposta de compilar
  para bricks nativos (sem runtime novo; Web, janela de depuração e "To Python" herdados), comparada com gerar
  Python, interpretar em runtime e runtime C++.
- Levantamento do que se reaproveita: padrão e Bake automático da UI Tree, melhorias genéricas do Node Editor,
  `_Bricks` dos presets, "Então"/Esperar/estados/grupos do Bricks 2.0 e `AND`/`OR`/`NOT`/`IF` do parser de
  expressões (`InputParser.cpp`).
- Só documentação (plano, roadmap, índice). Sem build.

## 2026-10-23 - UI Tree na Web/Android

- `bgl` na Web: `glBegin`, `glEnd`, `glOrtho`, `glVertex2f` e `glTexCoord2f` chamam a emulação de GL legado direto (os ponteiros GLEW ficavam nulos).
- `blf.draw` do Python na Web usa a matriz e a cor atuais do `bgl`.
- `range_ui_draw`: `GL_TRIANGLE_FAN` no lugar de `GL_POLYGON`.

## 2026-10-23 - Física: Start Asleep

- Nova opção **Start Asleep** (`game.use_start_asleep`, `gameflag2 & OB_START_ASLEEP`) no painel Physics de
  Dynamic/Rigid Body: o corpo começa em `ISLAND_SLEEPING` e o Bullet o acorda quando um corpo acordado
  encosta. Caso de uso: centenas de cercas quebráveis sem tremer e sem sensores/scripts por peça.
- Painel mostra aviso quando ligado; desativado se **No Sleeping** estiver marcado.
- Build RangeEngine/RangeRuntime OK; falta teste com janela.

## 2026-10-22 - Veículos: primeiro controlador arcade reutilizável

- Adicionado `AnastacioVehicleArcade` na demo, herdando o controlador nativo básico.
  Extraída LUT de redução de direção do RolimaRacer; cache só muda com parâmetro.
  Interface `set_commands`/`clear_commands` para input externo, sem leitura de teclas
  do jogo nem dependência de HUD/pontuação. Motor/câmbio/freios permanecem únicos.
- Botão Add Arcade Component cria dependência básica e script arcade sem sobrescrever
  arquivos existentes; recusa segundo controlador conhecido. Diagnóstico básico também
  reconhece arcade. Template/demo conferidos por AST; instalação sincronizada.
- `validar_vehicle_arcade.py`: 43 campos, salvar/reabrir, preservação de configuração,
  botão real e bloqueio de duplicado. Player em força legada e torque 175 Nm/câmbio:
  240 frames, cinco grupos de verificações PASS, inclusive quatro rodas em contato,
  cache/ajuste live, limites/NaN dos comandos, aceleração, frenagem e telemetria.
  Velocidade antes do freio ~12,1 / 22,5 km/h, sem alegar paridade de dirigibilidade.
- Detector parado com render: cinco contadores de atualização zerados nos segundos 4–6,
  encerramento com `# fim`. Selftest PASS; quatro suspeitos estáticos C++ preexistentes.
  `check_docs.py`: os mesmos 65 erros nos mapas antigos e 118 avisos; diff sem whitespace.
- Artefatos locais: `artifacts/vehicle-arcade-v2/`. RolimaRacer original não alterado.
  V2 permanece aberta para demais assists e comparação no jogo real; nenhuma alteração C++.

## 2026-10-22 - Veículos: branch e primeiro lote Smart Component básico

- Criada `feat/vehicle-smart-components`. Inspeção read-only de RolimaRacer.range:
  cinco veículos (quatro NativeRolima, um NativeVehicle), todos com montagem por
  script e is_vehicle desativado. JSONs candidatos divergem dos args/painel;
  valores preservados, sem migração. Inventário e limites no plano de veículos.
- Básico da engine recebeu 42 campos Range.args, dicas/limites/condições e Editor
  com diagnóstico e gizmos de suspensão/rodas/COM. Sem alteração automática da
  física, sem novo C++ e sem dependência de bpy no runtime.
- Demo estava atrás do template: sincronizada com a versão que já tinha update_args,
  releitura de teclas e Steering/Drive live. Métodos do runtime do template anterior
  preservados por comparação AST. Painel instalado em build/bin sincronizado.
- Novo inspetor e validador em tools/debug/cenas. Editor: 25 checagens PASS,
  incluindo valores antigos no reload, persistência, condições/avisos sem mutação
  e gizmos com rotação/COM. Player --server: contato, tipos de args, ausência de
  import bpy, update_args, aceleração/freio/telemetria PASS nos modos força legada
  e torque 175 Nm com câmbio; 240 frames por cena, exit 0.
- Primeiro teste de torque precisou corrigir o harness: o powertrain consulta
  pedais separados em _resolve_pedals, além de _read_input. Código do motor não alterado.
- Detector existente em cena parada com render: após estabilizar (segundos 4–6),
  sceneNodeUpdates/transformSyncs/boundsPushes/meshMatrixChanges/updateNotifies = 0;
  log terminou com `# fim`. Verificador estático: quatro suspeitos preexistentes
  no C++; selftest PASS. Sem alegação de ganho de FPS.
- `git diff --check` PASS nos arquivos da entrega. `check_docs.py`: os mesmos
  65 erros e 118 avisos preexistentes (erros somente no mapa de código defasado).
- V0/V1 continuam parciais: falta baseline/aprovação no jogo real, preparação
  com Undo/Redo e avaliação com janela. Assists avançados ainda não extraídos.

## 2026-10-22 - Revisão do plano de veículos: Smart Components e RolimaRacer

- Auditoria estática da API, demo/template e Smart Components; comparados NativeVehicle,
  NativeRolima, descritores, mixin de física, input e rede em `D:/ProjetoRolimaRacer`
  (somente leitura). Modelo local indisponível; leitura direta das fontes.
- Corrigido inventário que marcava como ausentes COM, torque/RPM, câmbio, rodas motrizes,
  direção/freios/volante já implementados. Novas etapas V0–V4: baseline, componente
  básico, extração gradual de assists, presets e adaptador.
- Registradas diferenças de montagem (`createVehicle/addWheel` versus `getVehicle`),
  força/LUT versus torque/RPM, precedência JSON e dependências de HUD/pausa/input.
  NativeVehicle já usa Smart Component; NativeRolima ainda declara args legados.
- Roadmap, índice e relatório alinhados. Só documentação alterada, sem build/runtime
  ou mudanças no jogo. Dirigibilidade, migração e compatibilidade seguem pendentes.
- Verificação: `git diff --check` passou nos cinco documentos; `tools/check_docs.py`
  encontrou 65 erros preexistentes, todos de linhas defasadas em `docs/code-map-gameengine.md`,
  e 118 avisos. Nenhum erro nos documentos revisados; mapa fora do escopo preservado.

## 2026-10-22 - Merge: DDS Marco 4, Preparar Audio e export compartilhado

- `main` recebeu `feat/preparar-texturas-dds`, `feat/dds-marco4` e `feat/preparar-audio` (sem push).
- Marco 4: flag `IB_dds_blocks`; DXT 2D POT carrega so os blocos (sem `rect`). `IMB_dds_ensure_rect`
  decodifica sob demanda no acquire comum; `BKE_image_acquire_ibuf_compressed` serve so a GPU.
  DDS truncado limita os mipmaps aos niveis presentes; fallback sem S3TC decodifica na hora.
- Preparar Audio (Codex): Vorbis q5 musica, q4 ambiente/efeitos, acima de 25 s ou WAV >= 1 MiB; encoder
  externo (libsndfile local nao grava Vorbis). `anastacio_export_assets.py` substitui o contexto
  exclusivo do DDS nos exportadores: workers em background, copias de toda a arvore de `.range`.
- Revisao: dialogo Prepare Textures estima DXT1/DXT5 pela profundidade (antes lia todos os pixels);
  `color_usage()` uma vez por export; textura preparada desatualizada exporta o original com aviso.
- LibLoad em jogo (headless, `Game.exe --server`, originais escondidos): biblioteca exportada carrega,
  objetos entram e o Sound actuator da biblioteca toca o OGG. Corrigido: o som original trocado ficava
  com um usuario fantasma e ia empacotado (WAV) junto do OGG na copia exportada.
- Testes: AUDIO_EXPORTERS_OK repetido apos as ultimas correcoes; 14 testes RangeArmor e testes de
  audio/pacote limpo do Codex em `build/audio-export-validation/`.
## 2026-10-22 - Scene Doctor: colisao simplificada, fase 1

- Nova `rule_collision_primitive` em RULES: volumes via bmesh e escala mundial, Box/Sphere/Cylinder/
  Capsule Z, limite de 85%, contencao dos vertices e escolha do melhor encaixe. Analise nao altera dados.
- Somente STATIC/DYNAMIC/RIGID_BODY com bounds Triangle Mesh/Convex Hull. Exclui veiculos nativos e
  wrappers/componentes (inclusive NativeVehicle do Rolima), rodas/filhos, CHARACTER, Soft Body,
  destrutiveis, compostos/proxies, malhas abertas/desconectadas, modificadores, shape keys e linked.
- Sphere usa `game.radius` na engine, portanto so e sugerida se o raio existente ja corresponder ao
  limite da geometria e a origem estiver centralizada; o fix nao altera raio, escala nem vertices.
  Sphere/Capsule exigem escala uniforme; Cylinder exige escala XY uniforme; shear fica fora.
- Fix revalida a sugestao e captura o tipo atual; revert restaura Triangle Mesh ou Convex Hull.
  Severidade LOW em estaticos, MEDIUM nos corpos moveis.
- `tools/tests/validate_scene_doctor_collision.py`: background, 26 objetos, nove sugestoes corretas,
  malha L recusada, exclusoes, diagnose, fix/revert, sugestao obsoleta e reabertura passaram, exit 0.
  Artefatos locais em `D:/AnastacioEngine/build/collision-primitive-validation/`.
- RolimaRacer: 30 cenas analisadas sem salvar, zero sugestoes; SHA256 antes/depois identico.
  Nao foi aberta janela de jogo. Script sincronizado em build/bin/2.79/scripts; sem mudancas C++/export.
- `check_docs.py`: 65 erros e 118 avisos existentes nos mapas/referencias, mesmos totais anteriores;
  mapas nao alterados. Pendentes contatos no jogo real e medicao em cena com candidatos elegiveis.

## 2026-10-22 - DDS: aceite visual da textura de teste

- Usuario confirmou a textura com metade transparente e metade opaca. Build final e regressao
  incluindo PREMUL passaram; pendencias historicas de link abaixo foram resolvidas.
- Ainda pendentes: visual no jogo real, benchmarks RolimaRacer/iGPU e execucao Linux.

## 2026-10-22 - DDS: valida??o final Windows

- Usu?rio fechou o editor; build final RangeEngine/RangeRuntime passou.
- Regress?o completa passou, incluindo PREMUL: `build/dds-validation/native-final.log`, marcador DDS_API_VALIDATED, exit code 0. O erro DDS no log ? o teste negativo NPOT esperado.
- Bloqueio de link resolvido. Visual real, benchmark e Linux/iGPU continuam pendentes.

## 2026-10-22 - Prepara??o de texturas DDS (branch)

- Branch `feat/preparar-texturas-dds`, ap?s revis?o do plano do Claude. rgbcx v1.12 vendorizado na
  revis?o `f66c2e489b07138f2673a2fb3d27c1aa1d565c48`, licen?a MIT inclu?da na instala??o/export runtime.
- Gravador imbuf C++/API C/RNA `Image.save_dds`: AUTO BC1/BC3, mipmaps completos, redu??o POT,
  filtro de cor em luz linear ponderado por alpha, sem alterar o buffer original.
- Menu Performance, lista com estimativas e sele??o, qualidade/tamanho, progresso/cancelamento entre
  imagens e revers?o das configura??es. Normal/data/RGBM/fontes/NPOT/multiview/tiles ficam fora.
- Derivados publicados atomicamente, hash de fonte efetiva/op??es/interpreta??o/encoder e hash do DDS.
  Snapshot da fonte impede converter o buffer antigo do editor ap?s edi??o externa. Cache obsoleto
  bloqueia o export. RangeArmor/runtime usam remapeamento tempor?rio para c?pias packed, com restaura??o.
- Build inicial editor/player passou (448 passos); API RGB/RGBA, orienta??o, alpha, redu??o, cache e
  restaura??o ap?s falha passaram. Player confirmou formatos GL 33777/33779, mip 1 de 64 pixels para
  fonte 128, `compressed=1` e GL error 0. `ANASTACIO_NO_S3TC=1`: RGBA8/32856, `compressed=0`, GL error 0.
  Export `.range` reaberto com DDS packed, sem os originais substitu?dos; `.rasec` executou no fallback.
- Inspe??o somente leitura do RolimaRacer: 191 imagens, 38 eleg?veis com pol?tica conservadora.
  Corrigida a classifica??o para n?o interpretar aliases volume/part?culas do RNA como usos de superf?cie.
- Identificado que imbuf byte j? normaliza fontes PREMUL para straight. Ajuste final exporta DDS straight
  para alinhar blocos comprimidos e fallback. Player recompilado; link do editor falhou com LNK1104
  porque `AnastacioEngine.exe` est? aberto pelo usu?rio. Solicitado fechamento; n?o foi encerrado ? for?a.
- Doze testes existentes do staging RangeArmor passaram. `check_docs.py`: 65 erros e 118 avisos pr?vios
  nos mapas/refer?ncias; os mapas n?o foram alterados nesta branch.
- Regress?o Python ampliada passou (exceto o caso nativo PREMUL, que depende do link final): filtro
  sRGB num?rico, arquivo externo alterado com buffer antigo, DDS corrompido, pixels dirty, falha de
  publica??o e restaura??o de fake user. Testes reais dos saves RangeArmor e runtime passaram.
- Runtime empacotado em ZIP de 144.167.748 bytes, extra?do e executado com a pasta das fontes de teste
  temporariamente renomeada: DXT1/DXT5, mipmaps e GL error 0. Licen?a rgbcx e `blender.crt/` presentes.
- Uma checagem de processo mal formatada pareceu indicar fechamento do editor; segunda tentativa de link
  repetiu LNK1104. Confirmado PID 29600 ativo, sem novas tentativas enquanto o execut?vel permanecer aberto.
- Pendente: link do editor/teste PREMUL, visual e benchmark RolimaRacer/iGPU, execu??o Linux.
  Sem altera??o do jogo original ou expans?o do `.cooked`. Procedimento em `docs/plano-texturas-dds.md`.

## 2026-10-22 - Veículo nativo: ajustes em tempo real pelo Python

- Novos: `gameOb.setVehicleMaxTorque/setVehicleMaxRPM/setVehicleGearRatios` e `vehicle.setSuspensionRestLength(valor, roda)` / `vehicle.setWheelRadius(valor, roda)` (aplicados no próximo passo da física pela fila de comandos).
- `getWheelState()['isInContact']` voltava sempre False: o sync das rodas chamava `updateWheelTransform`, que zera o contato da Bullet. O valor do raycast do passo agora é preservado.
- `savePreset` falhava com máscara de raio 0xFFFF (16 bits gravados como short negativo); agora grava/lê 0-65535. `savePreset`/`loadPreset` pelo Python passam a incluir o bloco `engine` (torque, RPM, câmbio), como o Vehicle Lab.
- Teste: `tools/debug/cenas/veiculo_runtime/` (carro de teste + chão; contato True nas 4 rodas, carro sobe 18 cm ao mudar a suspensão, preset restaura o torque).
- `world.setWeather('rain', True)` agora funciona numa cena que abriu sem chuva: o passe é criado na hora (uma compilação) e segue o liga/desliga do World a cada quadro (antes, desligar não tirava o passe). Teste: `chuva_runtime.py` (capturas antes/com/depois; antes = depois).
- Mesmo para nuvens (inclui Sky Layers e Volumetric Clouds, que dividem o passe) e lens flare: `world.setWeather('clouds'/'lens_flare', True)` cria o passe na hora numa cena que abriu sem eles; desligar tira o passe. A névoa volumétrica já fazia isso (KX_Scene). Teste: `ceu_runtime.py`.
- `setTimeScale(0)` (pausa): forças e torques aplicados durante a pausa ficavam guardados na Bullet e saíam todos ao voltar (carro dava tranco, ~-9,5 m/s e giro). Agora, sem passo da física, as forças do quadro são descartadas (`ProceedDeltaTime`/`ProceedDeltaTimeCar`). Testes: `pausa_fis.py` (caixa) e `pausa_carro.py`.
- Rodas do veículo com `vehicle_com_offset` (ou centro de massa deslocado pela caixa de colisão): o ponto de fixação era aplicado a partir do centro de massa e as rodas saíam do lugar pelo mesmo offset. Agora `AddWheel` desconta o offset; `getWheelConfig` continua mostrando o ponto a partir da origem do objeto. RolimaRacer não é afetado (chassis sem offset). Teste: `rodas_com.py` (offset 0,4 m → diferença 0; antes 0,4).
- Loop de tempo sem passo fixo e sem vsync: `UpdateSleepTime` calculava a espera em segundos (~0,02) e a passava como milissegundos inteiros, então dormia 0 ms e girava um núcleo inteiro. Agora `SleepUnderRate` dorme em microssegundos, limitado ao tempo que falta no quadro (`m_timeUnderRate` virou `double`). Também em `FrameOver`, o ramo de atraso negativo usava `m_deltaTime` (passo lógico) onde o resto usa `m_deltatime` (tempo real); trocado. Teste `criar_cena_loop_sleep.py` (60 Hz, 10 s): antes 60,3 FPS e 106% de CPU; depois 59,5 FPS e 7%.
- Static Batch: o construtor de `RAS_BatchGroup` ficou protegido; só `KX_BatchGroup` cria grupos, então os `static_cast` de `GetBatchGroup()` para ele são garantidos pelo compilador.

## 2026-10-22 - 1º desenho da cena sem frustum

- Traces frios do RolimaRacer: travadas de 600-1000 ms no swap no meio da corrida, poucos quadros depois de algo ser desenhado pela 1ª vez (`nuvem` entrando na câmera, `agua.001` na sombra, níveis 1-2 de LoD dos carros/pilotos ~2 s depois da largada). O programa já vinha do aquecimento, mas o driver AMD monta a variante final no 1º draw call que a usa.
- Agora as 3 primeiras passadas de câmera de cada cena (`KX_Scene::m_drawAllPasses`) pulam o frustum e mandam todo objeto renderizável para o desenho, cada uma forçando um nível de LoD (`KX_GameObject::ShowLodLevel`); a 1ª passada de sombras também pula o teste. Fora da tela a GPU recorta, e esses quadros ficam atrás da tela de Loading. `RANGE_NO_FIRST_DRAW_ALL=1` desliga. Teste: `tools/debug/cenas/criar_cena_first_draw_all.py`.
- RolimaRacer frio (Modo IA + trilho, 2 rodadas): corrida sem nenhum quadro acima de 50 ms depois da largada (antes: 2-4 travadas de ~650 ms); Loading igual (~36 s).
- Não cobre objetos de camada inativa adicionados depois (`addObject`). O quadro de 742 ms de uma rodada quente não teve nada novo na tela e segue sem causa.

## 2026-10-22 - Shader do céu no aquecimento; travadas do RolimaRacer medidas

- O shader do World (céu por nós ou Blend/Paper/Real) só era compilado no primeiro desenho da cena. Agora entra no passo 0 do aquecimento, junto da Camera FX: enviado ao driver no prefetch paralelo (`GPU_material_world_prefetch`) e montado antes do fim do load (`KX_WorldInfo::PrefetchShader/PrepareShader`), no addScene assíncrono e no normal. RolimaRacer com cache vazio (`RANGE_SHADER_SALT`): `WOWorld.001` saiu do 1º desenho (1,1 s) e foi montado no Loading em 3 ms; Loading 34,5 → 32,7 s.
- Medições (Range Trace, Modo IA + trilho, 25-40 s): cache quente, Loading sai aos 6 s e a corrida fica limpa (mediana ~15 ms); cache vazio, todos os picos (1º desenho ~8 s no driver AMD, filtros 2D do SparksFX/OutlineFilter ~3,6 s no swap) ficam atrás da tela de Loading. Um quadro esporádico de 742 ms no swap (GPU ~14 ms) apareceu em 1 de 3 rodadas quentes.
- RolimaRacer (jogo): `Speed_FX` com Preload/Keep aplicado no `.range` real; carros da IA voando corrigidos no `ia_car.py` (freio de giro do magic assist passava do ponto em carros de inércia pequena).

## 2026-10-21 - Performance Report (Game > Performance)

- Ferramenta genérica da engine para qualquer jogo, ideia vinda do Range Trace (que segue sendo do RolimaRacer). Ver [performance-report.md](performance-report.md).
- Módulos novos do `CM_Trace`: `scripts` (`CM_TraceScriptScope` em `KX_GameObject::UpdateComponents` e `SCA_PythonController::Trigger`, evento `scripts` por frame) e `runtime` (`memory` a cada segundo, `sound` em `KX_AudioManager`/`KX_SoundActuator`/`KX_Speaker`, `scene_add`/`scene_remove` em `KX_SceneScheduler`).
- Correção ao usar no jogo do usuário: rodar da pasta do próprio jogo (antes a cópia em pasta temporária quebrava caminhos relativos).

## 2026-10-21 - Testes com janela e sombra colorida mais suave

- Usuário testou com janela (`debug-logs/testes_2026-10-21/ABRIR_TESTES.bat`): crash do Logic Editor com armaduras não se repetiu (30 s, cópias a cada 0,5 s) e Static Batch com grupos instanciados aparece certo, inclusive ao mover uma peça.
- Vitral com Sun em cascatas: a mancha aparece no chão, mas saturada demais. `shadow_color_output` tingia por completo a partir de alpha 0,66 (`a * 1.5`); agora a tinta segue o alpha do vidro e a luz que passa escurece até 35% (`mix(1, cor, a) * (1 - 0.35 a)`). Aceito pelo usuário pela comparação antes/depois.

## 2026-10-21 - Relatório de crash útil sem PDB

- Os `.crash.txt` do Discord (Intel HD 4000, driver 10.18.10.4242) só traziam o símbolo exportado mais próximo (nomes errados, como `initGameTypesPythonBinding`) e nenhum deslocamento; o cabeçalho montado em `writeCrashFile` nunca era escrito e endereço/módulo da exceção iam só para o console.
- Agora o arquivo começa com versão, código e local da exceção (`módulo+offset`), endereço lido/escrito, GPU/driver/versão GL (`GPU_crash_device`) e o último material ligado (`GPU_crash_material`, posto em `GPU_material_bind`); cada linha do backtrace ganha `[módulo+offset]`, que se resolve com o PDB do build publicado. Testado com crash forçado (`ctypes.c_int.from_address(8)`).

## 2026-10-21 - Static Batch: merge/split parcial

- `RAS_BatchGroup::MergeMeshUser`: se um material do objeto não pode ser unido (formato diferente), os slots já unidos voltam para o mesh original; antes ficavam desenhados pelo batch sem o objeto pertencer a ele. `SplitMeshUser`: separa todos os slots mesmo que um falhe e sempre solta o grupo; antes parava no meio com o objeto ainda marcado como batched. Teste com grupos instanciados: 10 no batch; mover um objeto deixa 9 e o movido fora.

## 2026-10-21 - Explosive > Light Flash (clarão de luz na explosão)

- Opção nova `use_light_flash` (Python `useLightFlash`) no painel Explosive, ao lado de Sound; também vale no efeito de quebra do Destructible. Flag `EXPLOSIVE_LIGHT_FLASH` (1 << 8), sem mudar a struct.
- Como funciona: se algum explosivo da cena tem a opção, `BL_Converter::GetFlashLamp` cria antes da conversão uma lâmpada pontual "ExplosionFlash" (energia 0, sem sombra, todas as camadas) para os materiais compilarem com ela. A cada explosão, `KX_Scene::FlashExplosionLight` leva a luz até lá, com cor por estilo (Fire laranja, Electric azul, Concrete fraco, Water bem fraco; a cor do usuário tinge), alcance pelo raio/tamanho, subida rápida e queda suave com leve tremulação (0,3 s + 0,25 s × tamanho).
- Custo: a cena tem uma luz a mais o tempo todo. Uma lâmpada por cena: explosões simultâneas usam a última. A lâmpada é apagada só quando o jogo termina (apagar antes liberaria materiais GPU ainda usados por outras cenas). Cenas convertidas por addScene assíncrono ou LibLoad não ganham a lâmpada. Ligar a opção pelo Python durante o jogo não cria a lâmpada.
- Controles (mesmo dia): Flash Color, Strength e Duration abaixo do Light Flash (DNA `flash_color`, `flash_strength`, `flash_duration`; Python `flashStrength`/`flashDuration`). Preenchidos com a cor/força do estilo ao ligar a opção; `flash_strength == 0` (arquivos anteriores) mantém o automático. No editor os materiais são recompilados ao criar a lâmpada (antes o jogo embutido reaproveitava os shaders da viewport, sem a luz).
- Teste: `tools/debug/cenas/criar_cena_light_flash.py`. Com a opção, o brilho médio da imagem sobe de 114 para 129 logo após a explosão e volta a 112 em 0,8 s; sem a opção, fica em 114.

## 2026-10-21 - Static Batch inclui grupos instanciados

- O Static Batch rodava em `BL_ConvertBlenderObjects`, antes de `DupliGroupRecurse` criar as cópias dos grupos instanciados, então elas ficavam de fora. Virou `BL_StaticBatchObjects`, chamado no fim de `BL_PostConvertBlenderObjects`, depois das instâncias; objetos já num batch (LibLoad) são pulados sem erro. Cena de teste (2 cubos num grupo, 4 instâncias, 2 cubos soltos, todos Static + Static Batch): 10 objetos num único batch.

## 2026-10-21 - Crash do Logic Editor com o jogo rodando (armaduras)

- Causa provável dos crashes em `logic_buttons` (dumps editor/medir2/pacing): o jogo copia cada armadura para o `G.main` (`BL_ArmatureObject`, `BKE_object_copy`). `BKE_sca_logic_copy` religava os links da cópia por `mynew` sem conferir o destino; num sensor ligado a controlador de outro objeto, esse `mynew` é o Object que o Logic Editor guarda ali (`set_sca_ob`), e o link virava um Object tratado como controlador. Agora só religa quando o `mynew` é um brick da própria cópia. Compilado; falta reproduzir com janela (jogo com armadura + Logic Editor aberto).

## 2026-10-21 - Cook com destino acentuado

- `CcdCookedData` lia `ANASTACIO_COOK` com `getenv`, que no Windows devolve o código de página ANSI, enquanto `BLI_fopen` espera UTF-8: destino com caractere fora do ASCII falhava ao gravar. Agora lê com `_wgetenv` e converte para UTF-8. Testado no runtime com pasta `coção ç` e destino `saída_é.cooked` (exit 0, arquivo gravado).

## 2026-10-21 - Giro extra de osso por Python (setBoneRotationOffset)

- `BL_ArmatureObject` ganha `setBoneRotationOffset(osso, rot)` (euler XYZ em radianos ou quaternion w x y z, no espaço local do osso) e `clearBoneRotationOffset(osso=None)`. O giro é aplicado em `KX_Scene::UpdateAnimPoseTask`, depois das actions e antes do skinning; antes disso, editar `channels` pelo Python era apagado pela action no frame seguinte, porque as animações rodam antes da lógica.
- Guarda a pose base e o valor escrito: se nenhuma action reescreveu o osso no frame, o giro não acumula. `clear` devolve a pose base.
- Uso: `Camera_LR.py` do RolimaRacer vira a cabeça do piloto junto com a câmera de olhar para os lados/trás. Build `RangeEngine`/`RangeRuntime` OK; ainda sem teste com janela.

## 2026-10-21 - Feedback visual do vácuo no RolimaRacer

- `Speed_lines_FX.py` do jogo em `D:/ProjetoRolimaRacer` acrescenta risquinhos nas bordas da tela com transição suave, reutilizando os passes existentes. `camera_effect.py` abre o FOV em aproximadamente 3 graus, com prioridade do nitro.
- `slipstream.py` limpa `slipstream_active` ao cair abaixo da velocidade mínima e evita reescrever a propriedade quando não muda.
- Após comparar alternativas, o usuário escolheu somente a primeira opção: removidas fitas, refração e alternância por F8. O `.range` original não foi alterado.
- Validação final em `build/tests/slipstream-20261021/`: seis amostras PASS, shaders válidos, contadores de transformação em zero na cena parada e player encerrando com exit code 0 (`runtime-first-only.log`). Custo GPU no jogo real não medido.
- Um crash intermediário do teste foi causado pelo auxiliar `inspect.py`, que ocultou o módulo padrão usado pelo NumPy; renomeado para `scene_inspection.py` antes da validação final.

## 2026-10-21 - Smart 2D Filter: Object como uniform

- Uniforms `vec2`, `vec3` e `vec4` anotados com `@object` recebem uma Game Property String e um seletor de objeto no painel do Custom Filter. A cada quadro, o shader recebe a posição do alvo na tela (`xy`), a distância à câmera (`z`) e a visibilidade (`w`); alvo ausente ou atrás da câmera fica inválido. Vetores sem `@object` permanecem não editáveis.
- Adicionadas a cena visual `criar_cena_smart_2dfilter_object.py` e seu inspetor: o halo amarelo segue o cubo vermelho em movimento. O teste de jogo comparou três posições contra `getScreenPosition` e confirmou `w=0` atrás da câmera.
- Sliders Float do painel Smart passam a usar o armazenamento direto da Game Property com os limites `@min` e `@max` do shader. Antes, o botão RNA substituía esses limites pelo intervalo genérico da property e permitia valores como `300000` ao arrastar.

## 2026-10-21 - Smart 2D Filter: uniforms Bool

- `RAS_2DFilter` agora encaminha Game Properties Bool para uniforms `bool` com `glUniform1i`, como já fazia para Int. O painel Smart do atuador Custom Filter cria Bool a partir de `@default` diferente de zero e mostra-o como caixa de marcar; `@choice` continua reservado a Float e Int.
- A cena e o inspetor do Smart 2D Filter agora mantêm `u_enabled` como propriedade Bool ligada. O shader inverte a cor quando ela é desligada, para que a alternância seja observável no teste visual. Validação em jogo confirmou o pixel vermelho/azul e a inversão das cores dos cubos.

## 2026-10-21 - Smart 2D Filter no atuador Custom Filter

- O atuador 2D Filter > Custom Filter agora lista no Logic Editor os uniforms do Text anotados com `@min`, `@max`, `@default` ou `@choice`. Slider, menu Choice e campo numérico editam a Game Property de mesmo nome; o runtime não mudou.
- Cada uniform tem o botão `+`, e `Create Missing Properties` (`LOGIC_OT_filter2d_property_add`) cria de uma vez as propriedades ausentes com o tipo e o `@default` declarados. Propriedades existentes de tipo incompatível são preservadas.
- `bool`, vetores, matrizes e samplers aparecem como `Não editável nesta versão`: o runtime do filtro 2D só envia uniforms `int` e `float` a partir das Game Properties.
- O leitor compartilhado `BLI_glsl_annotations` concentra as anotações GLSL e passou a ser usado tanto pelo Custom Filter quanto pelo nó GLSL Script. Os templates bloom, SSAO, SSGI e contorno já vêm anotados.
- Adicionadas documentação, cena de teste, inspetor e sonda de runtime para o Smart 2D Filter; o plano também registra os critérios de revisão do parser, Choice, limites, propriedades incompatíveis e regressão do GLSL Script. O teste com janela foi aprovado; integrado no `main` pelo merge `fb94b489` (código `82654d8d`), sem push.

## 2026-10-21 - GLSL Script: Choice em uniforms numéricos

- Uniforms `int` e `float` do GLSL Script agora aceitam `@choice Rótulo=valor, ...` no comentário da declaração. O Node Editor mostra um menu com os rótulos e grava o valor inteiro explícito no socket; links continuam tendo precedência.
- A anotação valida rótulos/valores repetidos, o limite de 32 opções, valores que um float representa com exatidão, `@default` e os limites `@min`/`@max`. Texto inválido volta ao campo numérico normal e valores antigos fora da lista mostram `Valor fora das opções`.
- Ao carregar arquivos antigos, `readfile.c` agora atualiza os GLSL Scripts para reconstruir as opções a partir do Text, sem alterar valores ou links. O painel Material > Script Uniforms também troca `split(percentage=...)`, incompatível com esta UI, por `split(factor=...)`.
- Adicionadas a cena `tools/debug/cenas/criar_cena_smart_node_choice.py` e o inspetor correspondente: cobrem um uniform legado, Choice local em `7` e Choice ligado, cujo valor local permanece `7`. A criação e reabertura em background passaram com o editor construído em 21/10/2026. O teste visual aprovado confirmou o menu Linear/Smooth/Step, a alteração do material, o LegacyRaw numérico e a precedência do link.

## 2026-10-20 - Player acha o jogo na própria pasta e pacote Universal

- Ideia do Kitsuy (Discord). `GPG_Ghost`: aberto sem arquivo (ou com um caminho inexistente que não seja
  `.range`/`.blend`), o player sem jogo embutido procura `<nome do player>.range` ao lado dele e depois
  `game.range`. `MeuJogo.exe` e o `MeuJogo` do Linux usam o mesmo `MeuJogo.range`; o `.cooked` vem junto.
  Runtimes exportados com o jogo dentro e o caminho criptografado não mudaram.
- RangeArmor `build_release.py --universal`: além dos pacotes por plataforma, gera `<Jogo>-<versão>-Universal`
  com os dois launchers, `engine/Windows64` e `engine/Linux64`; o launcher já escolhe `Engine<plataforma>` pelo
  sistema. O zip mantém o bit de execução do launcher Linux e de `engine/Linux64`. Botão
  "Universal (Win + Linux)" no Panel; o Export 1 Click passa `--universal` (sem efeito com uma plataforma só).
- Testes: `tools/tests/test_rangearmor_release.py` (12 OK); player testado sem janela com `game.range` e
  `<player>.range`. Falta abrir o pacote Universal no Linux.

## 2026-10-20 - Crash do player em driver de vídeo antigo

- Relato do Discord (0.5.3, Intel HD antiga): `EXCEPTION_ACCESS_VIOLATION` em `ig7icd64.dll` durante o aquecimento
  de shaders da primeira abertura ("[Cooked] compiling every shader once"). Como o cache de shaders nunca era gravado,
  toda abertura repetia o aquecimento e travava no mesmo lugar.
- `CcdCookedData`: arquivo `<cache>.shaders.warming` enquanto o aquecimento roda; se ele sobrou de uma abertura que
  morreu, o aquecimento é pulado (shaders compilam ao desenhar) com aviso no log. Apagado quando o cache é gravado.
- `GPG_Ghost`: o diálogo de crash agora aparece depois de gravar o backtrace e mostra o caminho real do
  `<jogo>.crash.txt` (antes dizia "<file>.crash.txt", e o usuário procurou o nome errado). Quando o módulo é driver
  OpenGL (Intel `ig*icd*`, NVIDIA `nvoglv*`, AMD `atio*/atig*/amdx*`), o log ganha `Hint` e o diálogo sugere
  atualizar o driver ou baixar AA, Dynamic Resolution e filtros 2D.

## 2026-10-20 - Screencast grava o som

- Opção **Audio** (ligada por padrão) no popover do Rec, no operador `screen.screencast` (`audio`) e no Standalone
  (`RANGE_SCREENCAST_AUDIO`). O MP4 ganha uma faixa AAC estéreo 48 kHz 192 kbps.
- Captura em `blenkernel/intern/screencast_audio.cc`: WASAPI process loopback (Windows 10 2004+), que pega o som
  deste processo e dos filhos, qualquer que seja o device do audaspace (OpenAL/SDL), sem o som de outros programas.
  As amostras são posicionadas na linha do tempo da gravação pelo timestamp QPC de cada pacote (mesmo relógio do
  `PIL_check_seconds_timer`); lacunas viram silêncio, e o tempo pausado é descartado.
- `writeffmpeg`: fonte de áudio ao vivo (`BKE_ffmpeg_context_audio_source_set`) no lugar do mixdown da cena e
  `BKE_ffmpeg_audio_flush` no fim. Sem suporte (Windows antigo, Linux): grava sem som e avisa.
- Validado com teste isolado (tom de 1 s tocado via waveOut): duração 1,003 s, ~40 ms após o início reportado
  pelo waveOut. Falta ouvir uma gravação real do editor/Standalone.

## 2026-10-20 - Bricks Espertos

- `modules/range_brick_inspector.py`: verificações e desenho na viewport por tipo de brick nativo, só no editor (o jogo exportado não muda). Registro com `@check(kind, tipo)` e `@gizmo(kind, tipo)`.
- Avisos: Steering sem alvo, Path Following sem navmesh, Track To/Camera/Parent sem objeto, Add Object sem objeto ou em camada visível, Action/Sound/Scene não escolhidos, propriedade inexistente (Property sensor/actuator), Near/Radar/Collision sem objeto com a propriedade e em objeto No Collision, Ray/Near com distância 0, Message sem quem escute/envie, Motion com força em objeto não dinâmico, Python controller sem módulo/arquivo, Keyboard sem tecla, além de bricks sem ligação.
- Viewport (mesma opção "Component Gizmos"): esfera do Near, cone do Radar, linha do Ray, seta do Steering/Track To/Camera até o alvo, com o nome do brick.
- Painel "Brick Inspector" no Logic Editor (N): lista os problemas do objeto ativo, clique abre o brick; lista outros objetos com problemas.
- Presets novos: Mouse Look, Shoot, Spawn Every 2 Seconds, Turret, Pause Key. Door com Reset Distance corrigido.

## 2026-10-20 - Smart Component Wizard: etapas 2-4

- `Range.args`: opções de editor que o jogo e o C ignoram: `show_if="Campo"` / `("Campo", "valor")`,
  `required`, `filter` (MESH, LAMP...), `line`, `create`, `circle`, `warn_above`. Tipos novos sem C:
  `ObjectList` (texto "A;B", chega como str; `objects(scene, valor)` dá os KX_GameObject, inclusive os de camada
  escondida) e `Point(x, y, z)` (VEC3, chega como Vector).
- `range_component_editor` cuida dessas opções sem classe `Editor`: avisos automáticos (vazio, tipo errado, é o
  próprio objeto, nome que não existe, camada escondida → None no jogo, acima do limite), seta/caminho/círculo/cruz
  na viewport, e `meta_of` / `is_visible` para o painel.
- Caixa do component (`draw_component_body`): esconde campos pelo `show_if`; ObjectList com linhas, selecionar,
  subir, remover, "Add Selected", "New"; Point com "3D Cursor" e "Selected"; Object com "+" (cria luz/câmera se o
  filtro pedir). Botão "Add Field" no fim da caixa: põe um campo novo só no `args` do código (texto ou arquivo),
  confere se compila e recarrega.
- Wizard: tipos Object List e Point, filtro, "Show only if", prévia da caixa no painel e `wizard_preview.py` que
  segue cada mudança. Receitas novas: Vida, Câmera seguidora, Luz piscando, Girador; Patrulha usa lista de pontos;
  Spawner sorteia entre "Modelos" e pode nascer num Point.
- Achado: no jogo, Object de camada escondida chega como None (`KX_PythonComponent.cpp` só busca nos ativos);
  fica o aviso no editor e o ObjectList como saída, sem mexer em C.
- Testado em background: 11 receitas, todos os tipos, Add Field (inclusive nome repetido recusado), prévia ao vivo,
  desenho das caixas; e `--server` com Patrulha (anda P1 → P2) e Spawner (bolas no Point 7, 8, 9).

## 2026-10-20 - Smart Component Wizard (etapa 1)

- Properties > Game > Component Manager: o "Create New Script" virou o Smart Component Wizard
  (`startup/smart_component_wizard.py`); também em Text Editor > Text > New Smart Component.
- Receitas para começar: Vazio, Perseguidor, Patrulha, Coletável, Spawner, Porta, Zona de gatilho. Cada uma vem
  com campos e código de jogo; se um campo da receita for removido ou renomeado, `update()` fica vazio (aviso).
- Lista de campos (+ por tipo, −, subir/descer, duplicar) com padrão, min/max, dica, opções do Choice, ícone de
  seção. Extras que geram a classe `Editor`: linha até o Object, círculo do Float, obrigatório, aviso acima de um
  valor, escolher objeto pelo nome ao adicionar, botão "Criar <campo>" (Empty já ligado ao campo).
- Gera texto interno do .blend ou `//scripts/<arquivo>.py`, adiciona no objeto ativo e mostra o código; a lupa mostra
  a prévia em `wizard_preview.py`. Gerador sem bpy em `modules/range_component_wizard.py`.
- Testado em background: as 7 receitas criam, registram e o editor acha campos e `Editor`. Falta teste com janela
  e Play das receitas.

## 2026-10-20 - Release 0.5.4 (Linux, montada e testada; não publicada)

- Causa do WEB-PKG-001 da 0.5.3 Linux: no build Web feito no Linux o `PYTHON_EXECUTABLE` fica `NOTFOUND`, então o
  POST_BUILD que regenera `RangeRuntime.manifest.json` não era criado. `blenderplayer/CMakeLists.txt` agora cai
  no `python3` do sistema (`WEB_MANIFEST_PYTHON`). Conferido: apagar o `.wasm` e relinkar regenera o manifesto.
- Versão 0.5.4 (`ANASTACIO_VERSION_STRING`, About, scripts de release). Runtime Web recompilado; pacotes
  `AnastacioEngine-0.5.4-linux-x86_64.tar.xz` e `RangeArmor-0.5.4-linux-x86_64.tar.xz` em `build-linux/dist/`.
  Notas em `docs/releases.md` (0.5.4). **Não lançada de propósito:** a 0.5.4 vai receber mais recursos antes
  de sair; pacotes e notas serão refeitos na hora de publicar.
- Testes no pacote extraído: manifesto Web confere; Export Web pelo editor (`validate-web.py --export`) sem
  problemas; `tools/test_*.py` OK (os dois de atlas com janela não rodaram); `AnastacioRuntime --server` roda a
  cena; painel RangeArmor sem biblioteca faltando (glibc máx. 2.30). Sem teste no navegador (máquina sem Node).

## 2026-10-20 - Build Linux no container mais rápido

- `tools/linux/container-build.sh` é o jeito normal: gera (uma vez) a imagem `anastacio-build:22.04-<hash>` do
  `Containerfile.22.04` com apt, cmake, ccache, libsndfile 1.2.2 e Python 3.11 (`container-deps-22.04.sh`) e roda
  o `container-build-22.04.sh` nela. O hash vem das receitas, então mudar uma delas gera a imagem de novo.
  Rodar o `container-build-22.04.sh` direto no `ubuntu:22.04` continua funcionando (instala tudo antes).
- ccache em `/work/.ccache-linux` (no `.gitignore`); `-j$(nproc)` no lugar de `-j16`.
- `package-runtime.sh` comprime com `XZ_OPT=-T0` (xz em todos os núcleos); o `.tar.xz` fica ~5 MB maior.
- Medido neste PC (16 núcleos): 1º build com imagem nova e cache vazio 1007 s; sem mudança no código, de 341 s
  (xz com 1 núcleo) para 72 s. Pacote conferido: `python3.11` do pacote e o editor em `-b` rodam.

## 2026-10-20 - Export Game (1 Click) no Linux acha um Python

- O pacote Linux (0.5.2 e 0.5.3) leva `2.79/python/lib/python3.11`, mas não `2.79/python/bin/python3.11`; o
  "Get RanGE" copia a mesma pasta, então o 1 Click parava com "Could not find a Python interpreter".
  `_resolve_python` (`bl_operators/wm.py`) mantém os caminhos do `config.json` e, só no Linux e se nenhum
  existir, usa `/opt/anastacio-python311/bin/python3.11` e depois o `python3` do sistema.
- Teste no pacote 0.5.3 extraído (projeto limpo, `logic-bricks-2-tutorial.blend` como `data/game.range`, sem
  Python posto à mão): build Linux64 ok; jogo copiado para fora do projeto roda sem erro no log.
- O `python3.11` passou a ir no pacote (`package-runtime.sh`); o fallback acima fica só como reserva.

## 2026-10-20 - Template "04 Smart Component" no Text Editor

- `templates_components/04_smart_component.py`: o Perseguidor do exemplo num arquivo só, com o cabeçalho
  explicando que é o jeito novo (Range.args + classe `Editor`, tudo opcional, jogo igual), passo a passo
  de uso e a lista dos campos de `Range.args`.
- Menu Templates > Components: só lista `.py` (aparecia a pasta `__pycache__` como "Pycache").
- `range_component_editor`: component vindo de texto interno (sem arquivo no disco) recarrega pelo
  conteúdo do texto, já que não há mtime. Testado: abrir o template, renomear para `perseguidor.py`, Add,
  avisos, editar o texto (o aviso novo aparece) e Play `--server` (persegue e para a 1,5 m).

## 2026-10-20 - Smart Components: classe `Editor` (etapa 4)

- Component pode ter `requires = {"physics": "...", "components": ["mod.Classe"]}` e uma classe interna
  `Editor` (só editor; o jogo ignora): `on_attach(self, obj)`, `on_change(self, obj, nome, valor)` (texto
  devolvido = aviso embaixo do campo; roda para todos os campos quando algo muda e ao abrir), `buttons =
  [(texto, metodo, icone)]` com `metodo(self, obj, context)`. Dentro: `self.object`, `self.component`,
  `self.args["Campo"]` lê/grava.
- `scripts/modules/range_component_editor.py`: importa o component com um `Range` falso tolerante (qualquer
  `logic.x`/`events.y` no topo do módulo funciona), cache por arquivo + mtime (checa a cada 1 s), tira do
  `sys.modules` o que veio da pasta do jogo. Erro em código do `Editor` vira linha vermelha na caixa e é
  impresso uma vez; erro de import só no console (Add/Reload já avisam). `on_change` roda num
  `scene_update_post` só para o objeto ativo e só quando um valor muda.
- C: `BKE_python_component_attached` chama `range_component_editor._attached` depois do `BLI_addtail` em
  `components.new()` e nos operadores Add/Create (`logic_ops.c`). Painel: aviso por campo, erro e botões
  (`LOGIC_OT_component_editor_button`, com undo).
- Testes (background): requires, on_attach por `new()` e pelo operador, avisos que dependem de outro campo,
  botões, erro proposital, dois components que se pedem (sem laço), jogo `--server` igual; os 66 tipos de
  component do RolimaRacer importam sem erro.
- `Range.args.Scene(tip=...)` (`CPROP_TYPE_SCENE` = 11, nome em `strval`): seletor de cena no editor
  (`ComponentSceneProperty`, `value` + `scene_name`); no jogo chega o nome (str), pronto para
  `logic.addScene`. Testado: o exemplo adiciona a cena "Pegou" por cima ao pegar o jogador.
- Painel: `Header` com ícone que não existe usa `FULLSCREEN` em vez de não desenhar o cabeçalho.

## 2026-10-20 - Gravação de tela (screencast) refeita

- O screencast da 2.79 (Ctrl+Alt+F3) não existia mais nesta base; só o screenshot. Volta como
  `SCREEN_OT_screencast` (liga/desliga), menu Window ▸ Record Screen e Ctrl+Alt+F3. Opções: `fps` (30),
  `quality` (Low/Medium/High/Very High = CRF 28/23/18/14), `full` (janela inteira ou só a 3D View), `show_cursor`,
  `filepath` (vazio: `<blend>_screencast_<data-hora>.mp4` ao lado do .blend, ou na pasta padrão).
- Núcleo em `windowmanager/intern/wm_screencast.c`: captura logo antes de cada swap
  (`wm_window_swap_buffers`), então grava o editor e o jogo rodando embutido; lê o back buffer (o front buffer
  é indefinido com compositor) por um anel de 3 PBOs com fence, sem travar a GPU; encoder H.264/MP4 numa
  thread própria com fila e pool de 8 quadros (se não der conta, descarta e avisa em vez de travar a UI);
  cada quadro leva o tempo de captura como pts, então janela parada não gera trabalho e o vídeo sai em tempo
  real; cursor desenhado no quadro (anel, preenchido com botão apertado). Segue a janela pelo `ghostwin`
  (sobrevive a abrir outro arquivo); para sozinho ao fechar a janela e ao sair.
- Header Info: botão vermelho "Recording mm:ss" (atualiza a cada 1 s) que para e informa o arquivo salvo.
- `writeffmpeg.c`: encoder usa várias threads (o padrão do libavcodec era 1; na gravação ao vivo, metade dos
  núcleos), buffer RGB intermediário alocado uma vez por stream (era por quadro), cópia por linha com
  `memcpy`; modo realtime (`BKE_ffmpeg_context_realtime_set`) pula as opções x264 legadas (subq 6, 3
  B-frames, CAVLC) que anulavam o preset rápido. Também vale para render de animação em vídeo (threads e
  buffer).
- Screenshot: indentação enganosa do crop corrigida e `glFinish` redundante removido.
- Compilado (RangeEngine + RangeRuntime). Gravação testada pelo usuário com janela: OK.
- Header Info, lado esquerdo (depois dos menus; no canto direito o popover saía da janela): botão `Rec` + popover `INFO_PT_screen_recorder` (Start/Stop, Full Window, Show
  Cursor, Frame Rate, Quality, pasta de destino, `Open Folder`, `Play Last`). Clique direito no header Info:
  checkbox `Screen Recorder` (`WindowManager.info_show_screen_recorder`) mostra/esconde. As opções ficam em
  `WindowManager.screencast_*` (Python) e o operador C as lê quando não recebe a propriedade, então o
  Ctrl+Alt+F3 usa as mesmas. RNA novo: `WindowManager.is_screencast_running` e `screencast_filepath`
  (vídeo atual ou último da sessão). Operadores em `bl_operators/anastacio_screencast.py`.
- `Full Window` desligado grava a 3D View: a ativa, senão a maior da tela (antes era a área ativa, que
  pelo popover seria o próprio header Info); sem 3D View, grava a janela. Jogo em Standalone (processo
  separado, `AnastacioRuntime`) agora também é gravado, veja abaixo.
- Gravação do Standalone automática: o núcleo (PBOs, fila, encoder, cursor) saiu de `wm_screencast.c` para
  `blenkernel/intern/screencast.c` (`BKE_screencast.h`), usado pelo editor e pelo runtime. Com o editor
  gravando e `Record Standalone Player` ligado (padrão), `wm.blenderplayer_start` passa
  `RANGE_SCREENCAST_FILE/_FPS/_CRF/_CURSOR` ao runtime, que grava a própria janela desde o 1º quadro até sair
  (`GPG_Canvas::SwapBuffers`, encerra em `GPG_ScreencastEnd` antes de fechar a janela; sobrevive a restart e
  troca de arquivo do jogo). Arquivo `<blend>_standalone_<data-hora>.mp4` na mesma pasta. Enquanto o
  Standalone roda, a gravação do editor fica pausada (`WindowManager.screencast_paused`, tempo fora do
  vídeo). `Play Last` abre a mais recente das duas. Testado em background (janela escondida do Cook): vídeo
  1280x720 com a imagem do jogo; falta teste com janela.

## 2026-10-20 - Components: `components.new()`, `Range.args` e campo Object

Etapas 1-3 de `docs/componentes-editor-plano.md`.

- `obj.game.components.new("modulo.Classe")` / `.remove(comp)` no RNA (`GameObjectComponents`), sem depender
  do objeto ativo; falha de import vira `RuntimeError`. `load_component` limpa erro pendente no fim.
- `Range.args` (puro Python, `scripts/modules/range_args.py`; real no `Range` falso do editor e no jogo):
  `Float`/`Int` (`min`, `max`, `tip`), `Bool`, `Text`, `Choice` (ordem declarada, diferente do `set`),
  `Object` e `Header` (gera o `C_Header/Nome/Icone`). São subclasses de `int`/`float`/`str`: o jogo recebe os
  mesmos valores de antes.
- DNA `PythonComponentProperty`: `min`, `max`, `metaflag`, `tip[256]` (zero = sem dica; arquivos antigos e da
  Range upstream iguais). Limite dinâmico no `value`, slider no painel com `min` e `max`, dica no tooltip
  (`interface_region_tooltip.c`). Reload mantém o valor e atualiza as dicas.
- `CPROP_TYPE_OBJECT`: nome em `strval`, seletor de objeto no editor (`value` ponteiro, `object_name`); no
  jogo `KX_PythonComponent` entrega o `KX_GameObject` da cena ou `None` (awake/start/update_args).
- Testado em background: editor (tipos, clamp 50 → 20, Choice, Object, Reload, alvo apagado) e
  `AnastacioRuntime --server` (args no `start`: Object chega como `KX_LightObject`, apagado como `None`).
  RolimaRacer abre com os 483 components iguais. Sem teste com janela ainda (tooltip e slider).

## 2026-10-20 - Idiomas do jogo (Range.locale) e atlas de texto

- `Range.locale` (puro Python, `scripts/modules/range_locale.py`, ligado pelo `initGamePython`): tabela
  `//locale/translations.csv` (key + uma coluna por idioma BCP 47; colunas `context`/`note`/`_x` ignoradas) e
  `//locale/locale.json` (base, nomes, `font`/`atlas` por idioma; `atlas: "-"` = sem atlas). Reserva
  `pt-BR → pt → base → chave`; `tr(key, **fmt)`; idioma do sistema na 1ª abertura; escolha em
  `globalDict["locale.language"]`; `onChange`.
- Curve: `locale_key[64]` (Translation Key) e flag `CU_LOCALE_FONT` (Language Font). `KX_FontObject` aplica o
  idioma na hora (`Range.logic._setLocale` percorre as cenas), no `ProcessReplica` e no desenho; atlas vem de
  `m_atlasCurve` (próprio ou de outro Curve). Python novo: `font`, `atlas`, `translationKey`, `useLanguageFont`.
- Editor: painel Text ▸ Translation e Scene ▸ Localization (`bl_operators/anastacio_locale.py`): criar/abrir
  a tabela, chaves a partir dos textos, `Generate Language Atlases` (Curve `LocaleAtlas_<código>` com fake user,
  só as letras da coluna + dígitos/pontuação).
- Bitmap Atlas: "Generate from Font" não gera .json (dados ficam no .range); botões Show JSON (Text Editor),
  Open Folder e Copy Atlas to Selected; Load aceita `X.json` + `X.png`.
- Testado com `--server` (cena gerada): troca de texto/atlas, reserva, `addObject` já traduzido, normalização.
  Sem teste com janela ainda.
- RolimaRacer migrado: `Tools/migrar_idiomas.py` gerou a tabela (129 chaves), `_language.py` virou ponte
  (mesmos textos conferidos chave a chave), `Language Font` em 169 textos, russo com Roboto-Regular.
- Fluxo simplificado (painel Scene ▸ Game Languages em passos): `Enable Languages` (idioma dos textos +
  primeira tradução, já prepara a cena), lista de idiomas com "N to translate"/"done", `Add/Remove
  Language`, `Translate All Texts` (chave sem acento a partir do texto; textos iguais dividem a chave),
  `Preview Language` na viewport (guarda o original em `_locale_base_body`; `save_pre` restaura, o .range
  nunca salva a prévia), `Guide`. Componente `range_language.LanguageButton` (clique/tecla → próximo,
  anterior ou um idioma; mostra o nome nativo) e `Range.locale.next/previous/step/native_name` (também
  como controlador Python em modo Module). Guia em `docs/idiomas.md`. Testado em background (editor + `--server`).

## 2026-10-19 - Fresnel, Z Offset e Shadow Casting Alpha no modo Game

- Fresnel da transparência (`raytrace_transparency.fresnel`/`fresnel_factor`): mesma fórmula do Blender Internal
  (`shade_alpha_fresnel`); precisa de Transparency e blend Alpha/Alpha Sort. Painel Transparency do Game.
- Z Offset: o jogo já aplicava só o termo de inclinação (nada em decal visto de frente); agora soma
  `-zoffs * 8` unidades de profundidade (`RAS_MaterialBucket::BindNode`). Viewport GLSL faz igual (`gpu_draw.c`).
  Muda o resultado de materiais antigos com Z Offset diferente de zero.
- Shadow Casting Alpha (`shadow_cast_alpha`): no jogo o caster vai para o bucket de sombra alfa e descarta
  em pontilhado (`shadow_cast_alpha_discard`, uniform `GPU_DYNAMIC_SHADOW_DEPTH_PASS`); o filtro suave vira
  sombra parcial. Não vale com Variance. Viewport: prévia por stipple 25/50/100% (`draw_mesh_object`).
- Cena `tools/debug/cenas/criar_cena_material_bi_game.py` (uma opção por layer); aceita no jogo.

## 2026-10-19 - Material Shadows Only no modo Game (shadow catcher)

- `use_only_shadow` agora funciona no GLSL do jogo (antes só no Blender Internal): o material mostra só a
  sombra recebida, na cor difusa, com alpha = alpha do material × sombra (maior valor entre as lamps com sombra).
  Precisa de Alpha Blend; o painel Shadow do Game mostra a opção e avisa se o blend for Opaque/Clip.
- `gpu_material.c` (`shade_one_light`/`GPU_shaderesult_set`), GLSL `shade_only_shadow_amount`/`_result`,
  campo `onlyshadow` no `GPUShadeResult`. Só materiais clássicos (não nós).
- Cena de teste `tools/debug/cenas/criar_cena_shadow_catcher.py`: layers 1-3 com jeitos manuais
  (Multiply, cor do horizonte, Multiply com borda esmaecida) e layer 4 com a opção nativa; aceita no jogo.

## 2026-10-19 - Range Trace, fase 3 (frames lentos e trilho de câmera)

- Módulo `frames`: uma linha por frame com o tempo das categorias do profiler (`KX_KetsjiEngine`, ao lado do
  `KX_EngineProfiler::EndFrame`). O relatório lista os frames lentos com as categorias e o que carregou junto.
- Módulo `sector`: `RANGE_TRACE_RAIL=cena;curva;objeto;segundos[;reverse]` põe uma câmera na curva com
  velocidade constante em tempo real, olhando 8 m à frente, VSync desligado, e fecha o jogo no fim
  (`KX_Scene::StartTraceRail`/`UpdateTraceRail`, reaproveitando `BL_SampleCutscenePath` e
  `EvaluateCutscenePath` da Cutscene). Relatório: 40 trechos, faixa e mapa de calor visto de cima.
- Launcher: módulos `frames` e `sector`, cartão do trilho (cena, curva, câmera, segundos, inverter sentido)
  lembrado por jogo; RolimaRacer já vem com `Pista_1`, `Pista1.009`, `Camera_debug_track`.
- Ajustes depois do teste no RolimaRacer: viewports das outras câmeras desligadas no trilho (tela dividida);
  olhar suavizado (média de 4 a 16 m à frente e constante de 0,15 s; o maior tranco de giro caiu de 27°
  para menos de 4° por frame); início do trilho no CheckPoint com `Finish Line` (`auto`), num objeto pelo
  nome ou no primeiro ponto; campo Início no launcher. No RolimaRacer o `auto` acha a `LinhadeChegada`.
- Testado com um `.range` gerado (círculo de 50 m, `--server`): a câmera percorre a curva nos dois sentidos,
  olhando ~4° para dentro da curva (o esperado para 8 m à frente), e o jogo fecha no fim.

## 2026-10-19 - Range Trace, fase 2 (launcher com janela)

- `tools/debug/range_trace_launcher.py` (tkinter) e `abrir_trace_launcher.bat`: escolhe jogo, executável,
  saída e módulos, lembra as escolhas em `%APPDATA%\AnastacioEngine`, roda o jogo e abre o relatório ao fechar.
- Editor: Game > Range Trace... (`bl_operators/anastacio_trace.py`) abre o launcher com o arquivo atual.
- `usage` validado com janela no RolimaRacer (313 `visible`, 182 `image`).
- Evento `object` ganha `visible`, `navmesh` e `static_batch`; o relatório separa os invisíveis por design
  (navmesh, colisores) da lista de nunca desenhados e marca os objetos com Static Batch.

## 2026-10-19 - Range Trace, fase 1 (o que carrega e o que é desenhado)

- Novo `CM_Trace` (`gameengine/Common`): `RANGE_TRACE=<pasta>` grava `trace.jsonl`, módulos por
  `RANGE_TRACE_MODULES`. Módulo `load` em `BL_Converter.cpp` (catálogo de objetos, malhas, materiais com
  imagens e deixados de fora por cena; tempos de conversão/texturas/shaders; On Demand convertido no jogo).
  Módulo `usage` em `KX_Scene::CalculateVisibleMeshes` (primeira vez visível na câmera ou sombra) e gancho
  `GPU_profile_image_hook` (`gpu_shader.c`/`gpu_draw.c`) para cada imagem enviada à GPU.
- `tools/debug/relatorio_trace.py` (HTML + `resumo.md`) e `tools/debug/abrir_trace.bat`. Guia: `docs/range-trace.md`.
- Teste `--server` no RolimaRacer: 5 cenas, 533 objetos, 187 malhas, 60 materiais, 35 imagens registrados;
  sem janela nada é desenhado, então o módulo `usage` falta conferir no jogo com janela.

## 2026-10-18 - Release 0.5.3 (Windows)

- Versão 0.5.3 com as correções do módulo Effects (sons da chuva) e das partículas/chuva no WebGL2.
  Zips Windows e RangeArmor montados e conferidos; Linux (engine e RangeArmor Linux) fica para depois.
  Detalhes em `docs/releases.md` (0.5.3).
- Linux 0.5.3: pacote da engine e primeira RangeArmor para Linux (`tools/linux/stage_rangearmor_linux.sh`);
  `test_weather_sounds_auto.py` ajustado ao módulo Effects completo de `79556dad`.

## 2026-10-18 - .cooked de outro compilador quebrava a colisão

- O BVH de malha estática no `.cooked` é o `btOptimizedBvh` gravado com `serializeInPlace` (layout de memória
  do compilador). Cache do MSVC lido no GCC (ou o contrário) era aceito e os objetos atravessavam o chão
  (tutorial Logic Bricks 2.0 no Linux com o `.cooked` commitado do Windows). `CcdPhysicsController.cpp`:
  versão do BVH = compilador + `sizeof(btOptimizedBvh)`, BVH estranho é recusado e refeito;
  `CcdCookedData::AddBvh` substitui a entrada recusada para o `.cooked` ser regravado.
- Teste: cache do Windows no runtime Linux, 1ª execução `bvh 1 loaded, 1 used, 1 new` e Player em z=0,5;
  2ª execução reaproveita (`0 new`). `docs/logic-bricks-2-tutorial.cooked`/`.blend1` fora do git, `*.cooked` no `.gitignore`.

## 2026-10-18 - 0.5.2 no Linux: sons de efeito fora do pacote

- `creator/CMakeLists.txt` não instalava `release/datafiles/sounds/`: chuva, trovão, explosão e destruição
  ficavam fora do pacote (Linux e, sem cópia manual no `build/bin`, também o zip Windows). Regra de
  `install` adicionada; `container-build-22.04.sh` confere `sounds/effects/trovao1.wav` no tar.
- Pacote Linux 0.5.2: `ctest` 10/10 e testes Python do pacote extraído; detalhes e avisos para o Windows
  em `docs/releases.md` (0.5.2).

## 2026-10-18 - Sons automáticos com projeto na mesma unidade da engine

- Projeto na mesma unidade da engine: o save deixava o caminho do som da engine relativo e
  `ensure_weather_sounds` só copiava caminhos absolutos, então chuva/trovão ficavam apontando para dentro da
  engine (sumiriam no jogo exportado). Agora resolve o caminho antes de copiar para `sounds/`.
- `bpath.c`: slots vazios do World Sound não são mais remapeados (viravam `//..\..\` e pareciam
  preenchidos); `_slot_path` limpa esse caminho em arquivos já salvos.
- Pacote Windows sem o `AnastacioEngine_BakeTest.exe`. Teste: `tools/test_weather_sounds_auto.py` em C: e D:.

## 2026-10-18 - Preparação da 0.5.2

- Versão 0.5.2 em `ANASTACIO_VERSION_STRING`, About (`wm.py`), `stage_release_windows.py` e
  `container-build-22.04.sh`. Novidades, testes feitos e checklist do Linux em `docs/releases.md` (0.5.2).
- `script_load_modules` (ctest) falhava ao importar `anastacio_video` (só existe no jogo, importa `Range`):
  entrou na BLACKLIST de `bl_load_py_modules.py`. ctest 15/15.

## 2026-10-18 - Liga/desliga o som de cada efeito e variação dos one-shots

- Checkbox de som em todo efeito que toca som da engine, ligado por padrão (arquivos antigos seguem com som):
  World Rain e Lightning (ícone de alto-falante no cabeçalho, `use_rain_sound`/`use_rain_lightning_sound`,
  bits em `World.weather_sound_mute`, ex-`rain_aura_pad`), Empty Lightning (`lightning.use_sound`,
  `LIGHTNING_NO_SOUND`) e Explosive/Destruction (`use_sound` no `RangeExplosiveSettings`, `EXPLOSIVE_NO_SOUND`).
  O preenchimento automático respeita esses checks e agora só preenche os slots do evento que falta.
- `KX_AudioManager::PlayEvent`: cada one-shot (trovão, explosão, destruição) sai com pitch ±12% e até 15% mais baixo.
- Teste: `tools/test_weather_sounds_auto.py`.

## 2026-10-18 - Som de chuva e trovão automático

- Chuva ou raio ligados (World Weather ou Empty Lightning) sem som no Effects ficavam mudos: o som só
  entrava pelo Add Sound Module > Effects ou Use Engine Sounds. Agora `save_pre`, `save_post` e
  `game_pre` chamam `ensure_weather_sounds()` (`properties_world_sound.py`): cria o módulo Effects ou os
  slots que faltam, põe `chuva.wav`/`trovao1-3.wav` da engine e copia para `<projeto>/sounds`; num
  arquivo novo o caminho relativo é gravado a partir do segundo salvamento. Slots já preenchidos não mudam.
- Teste: `tools/test_weather_sounds_auto.py`. Teste das categorias da aba Object
  (`tools/test_object_render_categories.py`) confere Network e Activity Culling na aba Game.

## 2026-10-18 - Highlight Active: realce ao vivo dos logic bricks

- Com o jogo embutido rodando, o Logic Editor acende os bricks que disparam (moldura laranja) e os fios
  entre bricks acesos, com um pulso correndo do sensor ao atuador; apaga em 0,4 s. Funciona com o
  cadeado aberto ou fechado (travado, só o Logic Editor redesenha e não é escurecido; até 30 Hz).
- Regras: sensor aceso enquanto positivo; controlador quando disparado por sensor positivo ou enquanto
  um sensor seu segue positivo e um atuador dele roda; atuador enquanto roda sem evento negativo.
- `SCA_ILogicBrick::m_blenderBrick` liga o brick do jogo ao do Blender (conversores); o
  `SCA_LogicManager` junta os pulsos e `LA_BlenderLauncher::LogicDebugCollect()` entrega a
  `WM_logic_debug_pulses()`. Só coleta com um Logic Editor aberto e o toggle ligado.
- Toggle `Highlight Active` no header (`SpaceLogic.show_highlight_active`, bit negado
  `SLOGIC_HIGHLIGHT_ACTIVE_OFF`, ligado por padrão). Cena: `tools/debug/cenas/criar_cena_logic_realce.py`.

## 2026-10-17 - Qualidade do SSGI nativo

- Traçado: amostragem intercalada Bayer 4x4 (Keller & Heidrich) no lugar do ruído estático, jitter de passo
  por raio, fade suave no raio máximo, clamp de fireflies e bias proporcional à profundidade.
- Composição: joint bilateral upsampling (Kopf 2007) com posição sub-texel; filtro guiado por normal e plano.
- Nova opção `ae_ssgi_denoise` (Off 3x3 / Normal 5x5 / High 7x7) em `ge_SSGIParams[1].w`; presets Low/Medium
  usam High, High/Ultra usam Normal. Teste: `criar_cena_ssgi.py -- out.range modo denoise`; prints com `SSGI_SHOT`.

## 2026-10-17 - SSGI nativo mais fácil de usar (branch local `feat/ssgi-facilidade`)

- Painel: as 8 regras genéricas viraram só problemas que bloqueiam o efeito, cada um com correção (botão
  para PBR Shading Nodes, slots a liberar), mais `Check Scene` com contagem total/aproximado/excluído e
  motivo por material. `Limits` ficou com espaço de tela e desktop.
- `gpu_material.c`: `gpu_ssgi_closure()` desce por Mix/Add Shader (`ssgi_mix_closure`/`ssgi_add_closure`
  em GLSL; o fac reaproveita link, uniform dinâmico do Fast Shader Loading ou constante). Transparent/
  Holdout contam zero. Nova opção `ae_ssgi_approximate` (padrão ligada): closures sem saída de SSGI
  recebem GI pela cor (`ssgi_approximate_closure`), especulares só bloqueiam raios. Alpha Clip aceito
  (nós e material simples). O slot de cor linear passou a ser sempre a saída Surface.
- `LA_Launcher.cpp`: `GPU_material_ssgi_disabled_reason()` registra por que o SSGI ligado não roda.
- Validação: `criar_cena_ssgi.py` ganhou modos `graphs`/`graphs_strict`. RX 6800M, 640x480: `standard`
  1488 pixels válidos/1435 elegíveis; `graphs` (Mix, Mix+Transparent, Add, Toon com Alpha Clip, Glossy)
  1488/1344, GI nas paredes Mix (deltas vermelho/branco > 0), sem erro GL; `graphs_strict` 1348/1297
  (Toon/Glossy excluídos). `Check Scene` bate com o runtime. Aviso conferido com PBR desligado.
  Falta aceite visual.

## 2026-10-17 - CSM Auto Bias também para Variance (VSM)

- `gpu_lamp_csm_auto_bias()` deixou de excluir VSM: a mesma análise de "um texel de profundidade por
  cascata" agora alimenta o parâmetro que o shader VSM já usava (`test_shadow_vsm()` lê `bias` como
  10x o piso de variância). Para Simple o cálculo continua igual (bias de profundidade + slope bias
  em espaço de mundo); para Variance, o piso de variância vira `10 * texelDepth²`, onde `texelDepth`
  é o mesmo erro de profundidade de 1 texel usado no slope bias do Simple. Slope bias continua sem
  efeito no VSM (shader não recebe esse parâmetro).
- UI (`properties_game.py`): `Auto` no painel Bias agora aparece com CSM ligado em qualquer tipo de
  buffer (antes só Simple); com Auto ativo em VSM, `Bleed Bias` continua editável ao lado de
  `Strength`. A tabela de cascatas também passou a mostrar o Bias manual por cascata quando Auto está
  desligado, mesmo em VSM (antes a coluna ficava sempre oculta para VSM, mas o shader já lia esse
  valor por cascata).
- Fatores ainda sem validação visual (igual ao Auto Bias do Simple, 2026-10-16).

## 2026-10-17 - Splash: apoio à Anastacio Engine e à Range Engine

- A barra inferior da splash agora exibe dois botões Patreon identificados separadamente: `Patreon Anastacio`
  aponta para `https://www.patreon.com/cw/AnastacioEngine` e `Patreon Range` aponta para
  `https://www.patreon.com/rangeengine`, preservando o apoio ao projeto original do qual o fork deriva.

## 2026-10-16 - Use Shadow: seções e painel próprio do CSM

- `Buffer & Quality` deixou de ser botão laranja e virou seção em box dentro do painel, com seta sem relevo.
- `Cascaded Shadow Mapping` virou painel próprio (`DATA_PT_shadow_csm_game`, só Sun), com seta nativa e o
  liga/desliga no cabeçalho como o `Use Shadow`, e o conteúdo dentro de um box.
- Subpainéis `bl_parent_id` foram testados e descartados: no editor Properties saem sem seta, com cabeçalho
  quebrado e fora do box.

## 2026-10-16 - Painel Use Shadow reorganizado

- Ordem nova: geral (com rótulo `Color:`), alcance (Clip Start/End e Frustum Size), Buffer & Quality e
  Cascaded Shadow Mapping, com o liga/desliga do CSM no próprio cabeçalho.
- Tamanho (e Bias, sem Auto Bias) de cada cascata numa tabela Near/Medium/Low; os sliders de proporção mudam
  de nome conforme Camera/Light e um aviso diz qual cascata vai até o Clip End/Frustum Size.
- Removidos da UI os controles sem efeito: `CSM Shadow Soft Medium/Low` (`csm_soft` não é lido pela engine) e
  Samples/Soft com CSM ligado (o shader das cascatas lê uma amostra; filtros PCF mostram aviso).

## 2026-10-16 - CSM: performance no modo Camera, 2 ou 3 cascatas e Auto Bias

- Queda de FPS no modo Camera com Static Shadow: as cascatas seguem a câmera, então o cache estático era
  re-renderizado todo frame em movimento (passada estática + blit + dinâmica, mais caro que sem cache). Agora,
  enquanto a cascata se move, desenha-se uma passada simples; o cache só é refeito com a matriz parada.
- O ajuste de Z às caixas dos casters (modo Camera) passou de 3 varreduras por frame (uma por cascata) para
  uma por luz; o modo Light não faz essa varredura.
- Cache de matrizes CSM: a chave agora inclui a projeção da câmera (lente/zoom/aspecto) e usa
  `GetCameraToWorld()` como o cálculo (VR).
- Nova propriedade `csm_cascade_count` (2 ou 3, bit `LA_CSM_TWO_CASCADES` em `csm_flag`): com 2 a Medium
  vai até o Clip End/Frustum Size, só 2 passadas, e a Low fica com buffer de 16 px espelhando a Medium.
- Novo `use_csm_auto_bias` (bit `LA_CSM_AUTO_BIAS`, Simple apenas): Bias = 0,5 texel de profundidade e
  Slope Bias = 1 texel por cascata, calculados no bind das matrizes; o campo Bias vira `Strength`. Os bias
  das cascatas no shader CSM passaram a uniform dinâmico. Fatores ainda sem validação visual.
- `RAS_DebugDraw::DrawCameraFrustum(persmat, color)`, já usado pelo debug colorido do CSM, entra no repositório.

## 2026-10-16 - Weather Rain: seções expansíveis

- Droplets, Ripples, Splash, Puddles, Aura e Lightning agora têm cabeçalhos horizontais expansíveis, cada qual
  com uma seta e seu próprio controle de ativação no lado direito. Ripples e Splash deixaram de dividir uma
  mesma seção e de usar colunas, para manter esse padrão visual.
- As seções vêm abertas em Worlds novos e são abertas uma vez ao carregar arquivos existentes, preservando a
  apresentação anterior até o usuário escolher quais recolher.

## 2026-10-16 - Weather Rain: Ripples e Splash lado a lado

- O painel de chuva agora organiza todos os controles de Ripples em uma coluna e todos os controles de Splash
  na coluna ao lado. Em cada cabeçalho, o checkbox do efeito e seu próprio `Only in Puddles` ficam na mesma
  linha; os avisos das game properties foram quebrados em duas linhas para caberem na nova largura.

## 2026-10-16 - CSM com referência pela câmera ou pela luz Sun

- A Lamp Sun com CSM ganhou a opção `Reference`: `Camera` mantém as três faixas de profundidade anteriores;
  `Light` cria três áreas quadradas concêntricas orientadas pela luz, com vermelho no centro, verde ao redor e
  azul como área externa definida por `Frustum Size`. Nesse modo, os limites usados para escolher a cascata no
  shader também são quadrados no espaço local da Sun, em vez de distância ao longo da câmera.
- O desenho de debug do editor e o debug do runtime acompanham a referência escolhida. Em `Light`, as caixas
  são desenhadas da maior para a menor para preservar a leitura das cores transparentes; em `Camera`, o desenho
  em fatias do frustum permanece inalterado. O painel contextualiza os controles como `Inner Size` e
  `Middle Expansion` no modo da luz.
- `RangeEngine` e `RangeRuntime` foram recompilados com sucesso após reinicialização liberar o executável do
  editor. As cenas controladas `csm-camera.range` e `csm-light.range` foram reabertas e inspecionadas com o
  editor atualizado; referência, CSM, debug, clipping e tamanho externo persistiram. A confirmação visual das
  caixas concêntricas e da propagação da sombra no jogo real permanece pendente.
- No primeiro teste visual, somente a área vermelha projetava sombra; verde e azul selecionavam a cascata,
  mas amostravam matrizes antigas ou ainda zeradas. As sub-lamps Medium/Low recebiam `viewmat`, `winmat` e
  `persmat` novos durante o passe, porém o cache de uniforms dinâmicos não incluía essas matrizes em sua chave.
  `GPU_lamp_shadow_buffer_bind_matrices()` agora invalida esse cache ao instalar cada matriz CSM. Editor e
  runtime foram recompilados, mas o teste visual mostrou que essa primeira correção não bastava.
- Instrumentação temporária na cena real `projects-teste/sombras_cascaded.range` confirmou dois casters nas
  três cascatas e profundidade escrita nos três mapas (905.216/139.490/5.253 pixels); os depth maps brutos
  mostraram a silhueta do cubo também em verde e azul. Bias efetivo (`0,005/0,0005/0,0005`), slope zero e as
  três matrizes GPU distintas também foram conferidos. O degradê observado era o blend de 10% misturando a
  sombra vermelha com uma amostra externa branca, não o parâmetro `Soft`.
- No modo `Light`, o shader agora calcula o XY de amostragem diretamente no espaço local da Sun com o half-size
  de cada quadrado (`split0`, `split1`, `Frustum Size`) e usa a matriz Near compartilhada somente para Z, já que
  as caixas concêntricas têm a mesma orientação e clipping de profundidade. Isso evita depender da matriz das
  sub-lamps para localizar a amostra; `Camera` mantém o caminho anterior. Referência, splits e tamanho externo
  passaram a ser uniforms vivos. A instrumentação foi retirada, shaders/editor/runtime recompilados, e a
  confirmação visual desta correção permanece pendente.

## 2026-10-15 - Material: filtros de painéis e conversão PBR para Classic

- As abas Object e Render do Game também receberam filtros no topo. Object usa
  `Object | Game | Transform`: relações/organização/exibição; recursos específicos do jogo; e transformações;
  do jogo. Render usa `System | Graphics`: System reúne cook/player/animações e runtime/display/VR;
  Graphics reúne shading/iluminação/pós-processamento e o Bake de Textura legado. As faixas foram incorporadas aos primeiros painéis das
  abas, evitando que a ordenação do Blender 2.79 as leve para o rodapé. Load Object with Scene, Network,
  Activity Culling e Animation Events foram reunidos na própria aba Object com Culling e LOD. O seletor do
  objeto usa somente o `Fake User` nativo (`F`), sem uma segunda caixa redundante. No Game ele é um painel
  normal `Object`; no Blender Render o seletor histórico continua sem cabeçalho. Como o Blender 2.79 exibe
  painéis reativados conforme o `sortorder` persistido na tela, a UI ganhou a opção genérica de painel
  `PIN_TO_TOP`; o painel superior de Object a utiliza para permanecer acima de todos os grupos mesmo depois
  de alternar os filtros.
- Na aba Texture do Game, o preview deixou de ser um painel vertical separado e passou para dentro da caixa
  `Texture`, ao lado da lista de slots. Um botão de visibilidade na coluna de ações mostra ou oculta o
  preview; ele inicia oculto e a lista recupera a largura disponível. Os controles nativos
  Texture/Material/Both, forma do material e alpha continuam disponíveis no preview integrado.
- No Game, `Material Slot` e `Material Preview` compartilham uma única caixa no topo: lista de slots à
  esquerda e preview sem título à direita. Os seletores do preview ficam em uma linha sob a imagem; os
  botões de adicionar, remover, menu e ordenar slots formam uma coluna à direita do preview. Abaixo dessa
  faixa, o seletor do material, o vínculo, os tipos de superfície e o nó ativo usam toda a largura da caixa.
  Um botão de visibilidade abaixo do menu mostra ou oculta o preview; ele inicia oculto e a lista de slots
  ocupa toda a largura disponível, preservando a coluna de ações à direita.
  O painel vertical de preview é ocultado nesse modo para não duplicar o conteúdo; no Blender Render ele
  permanece na organização histórica.
- Uma faixa no rodapé de `Material Slot`, antes de todos os subpainéis, filtra a aba em três grupos, na ordem
  `Surface`, `Game` e `Setup`: Surface reúne pipeline, Diffuse, Specular, Shading, Node Shader e Subsurface;
  Game reúne Game Settings, Foliage, Options, Shadow e Transparency; Setup reúne PBR, Quick Material,
  conversão, atlas e preview. No Blender Render a organização histórica
  não muda. A faixa inicialmente registrada como painel sem cabeçalho foi movida para o próprio Material Slot
  porque o Blender 2.79 ordena painéis sem cabeçalho no final da coluna.
- O painel agora se chama `Convert Material` e mostra `PBR` e `Classic` lado a lado. O novo operador
  `material.to_classic_nodes` converte Principled, Emission e Glass reconhecíveis para uma árvore Classic com
  `Extended Material`; leva valores de cor/metallic/roughness/specular/alpha/emit e cria texture slots para
  Base Color, Specular, Roughness (invertida para Hardness), Normal/Bump, Alpha e Emit, preservando o UV Map.
- Texts anexados em Vertex/Geometry/Fragment permanecem no material. Múltiplos Principled/imagens e recursos
  sem equivalente (Subsurface, Anisotropic, Sheen, Clearcoat, Transmission e Vertex Offset por nós) geram
  aviso explícito de aproximação; a operação confirma antes, participa do Undo e alinha a cena para Classic.
- `tools/test_material_classic_and_categories.py` validou cinco mapas, valores, alpha, emissão, os três Texts,
  os três filtros e os dois botões. A cena salva abriu no `AnastacioRuntime`, executou cinco frames com os
  shaders anexados e gravou `material_classic_runtime.ok`.

## 2026-10-15 - Quick Material separado da conversão PBR

- `Quick Material` voltou a ter título próprio e foi dividido nas caixas `Create Material` (texture set e
  material pronto) e `Layered Materials` (mistura por máscara e superfícies molhadas/reflexivas). Todos os
  cabeçalhos internos agora usam ícone; os ícones repetidos foram retirados dos botões PBR/Classic.
- `Convert Material to PBR` virou um painel expansível independente, fechado por padrão, com somente o botão
  de conversão dentro da caixa.

## 2026-10-15 - PBR Shading Nodes também na aba Material

- A aba Material do Game Engine ganhou, imediatamente abaixo de `Material Slot`, um painel expansível
  `PBR Shading Nodes`, fechado por padrão. Dentro da caixa há somente o botão homônimo, ligado à mesma
  propriedade global usada pela aba Render; os dois controles permanecem sincronizados.

## 2026-10-15 - Conversão PBR explicita o UV Map padrão

- Ao converter um material legado, slots com coordenadas `UV` agora sempre recebem um nó `UV Map`, em vez
  de `Texture Coordinate`. O mapa indicado no slot continua tendo prioridade; quando o campo `Map` está
  vazio, o conversor grava explicitamente a primeira camada UV do mesh ativo. Se o mesh não possui UV, o nó
  ainda é criado, mas seu nome fica vazio.
- `tools/test_material_to_pbr_uv.py` cobre mapa implícito, mapa explícito e mesh sem UV. Os três casos
  passaram no `AnastacioEngine.exe` instalado em `build/bin/`.

## 2026-10-15 - Baked Lighting: interface em português

- O painel agora usa `Iluminação Pré-calculada`, com os três modos, avisos, contagem de receptores,
  cobertura do atlas, botões e dicas em português. Mensagens de progresso e de erro do bake também foram
  traduzidas.
- O antigo `Texture Bake (Legacy)` foi renomeado para `Bake de Textura (Legado)` e seu aviso direciona
  para o painel moderno em português. Os scripts de fonte e da instalação `build/bin/` foram sincronizados.

## 2026-10-15 - OpenCL bake: aviso indevido de `kernel_lamp_emission`

- Reproduzido em `projects-teste/baked_gpu.range`: o plano tem material de nós sem texture slot,
  mas isso não causava o aviso. O cubo está como Rigid Body; só o plano Static participa do bake.
- `OpenCLSplitPrograms::load_kernels` não compila os kernels split quando `use_baking` está ativo,
  mas `OpenCLDevice::wait_for_availability` tentava carregá-los assim mesmo. O erro vinha dessa
  checagem indevida; o kernel OpenCL de bake separado continuava funcionando, por isso a operação
  podia terminar com imagem válida apesar do aviso. Agora o caminho de bake ignora os kernels split.
- O executável de teste atualizado, linkado separadamente porque o editor do usuário estava aberto,
  fez AO, Static e Indirect na RX 6800M sem o aviso, todos com atlas de 256x256 e 99,98% de cobertura.
  AO na CPU teve a mesma cobertura e faixa de valores do AO na GPU. Após fechar o editor, o link normal
  ainda falhou com `LNK1104` para `bin/AnastacioEngine.exe` e removeu o executável antigo. Uma cópia
  byte a byte do executável de teste corrigido foi instalada sob o nome principal; SHA-256 idêntico.
  AO, Static e Indirect foram repetidos no executável principal, todos sem o aviso e com a mesma
  cobertura. A causa do `LNK1104` no link normal e a validação visual no jogo seguem pendentes.

## 2026-10-15 - Bake CPU/GPU: seleção explícita e erro de kernel não vira sucesso

- `GPU` desligado agora força Cycles na CPU durante o bake, mesmo se a cena estiver configurada para GPU;
  o dispositivo original e as preferências de GPU são restaurados ao final. O console informa o dispositivo usado.
- No OpenCL, selecionamos apenas uma entrada da GPU dedicada. Nesta máquina a RX 6800M aparecia duas vezes
  na lista de dispositivos e o bake anterior habilitava ambas.
- `RE_bake_engine` agora devolve falha quando o motor registra erro; o operador de lightmap verifica o retorno
  de cada passe e não salva uma imagem nova após falha. Um erro de kernel exige novo bake, preferencialmente
  com `GPU` desligado se persistir.
- Build `RangeEngine`/`AnastacioRuntime` passou (6/6). Smokes CPU Static e AO passaram; smoke OpenCL
  `Indirect + Dynamic Shadows` passou em 512x512 com light volume 20x20x5, sem aviso de kernel. A falha
  exata da cena do usuário ainda não foi reproduzida; validação visual nessa cena permanece pendente.

## 2026-10-15 - Baked Lighting moderno: interface contextual, AO e iluminação estática

- Acabamento do fluxo: `Bake Scene` mostra contagem de receptores e motivos de exclusão, deixa o controle
  `Receive Baked Lighting` visível para o objeto ativo, informa cobertura real dos pixels baked no atlas e explica
  que mover luzes ou objetos após o modo estático exige novo bake. O antigo painel virou `Texture Bake (Legacy)`
  e o X virou `Clear Baked Lighting`. O novo controle preserva o atributo legado `ae_lightmap_exclude`.
- O smoke estático foi repetido com o plano ativo e confirmou que a seleção não limita o bake da cena; também
  confirmou inclusão/exclusão por objeto e cobertura do atlas. Scripts da UI sincronizados em `build/bin`.
- `Render > Baked Lighting` agora escolhe entre `Indirect + Dynamic Shadows` (comportamento anterior e
  padrão compatível) e `Ambient Occlusion`. O painel mostra separadamente o modo do resultado atual e o
  modo do próximo bake, oculta controles sem efeito e agrupa Lightmap, Moving Objects e Advanced.
- O AO usa o atlas/UV automático existente, com `Distance` e `Strength`, restaura as configurações temporárias
  do World e não cria Light Volume. No Game PBR ele multiplica somente a parcela ambiente; luz direta,
  especular, sombras e elegibilidade para SSGI permanecem dinâmicas.
- O novo modo `Static Lighting + Shadows` grava no atlas a irradiância difusa direta e indireta com sombras.
  A marca interna do atlas distingue-o do Light Volume: somente os receptores estáticos deixam de somar
  difuso direto em tempo real; especular permanece dinâmico, e objetos móveis conservam luz direta completa.
  O Light Volume continua contendo apenas indireta/World.
- Correção posterior: o primeiro encaixe de AO/estático ampliava a assinatura GLSL do Principled e causava
  `node_bsdf_principled: no matching overloaded function` ao converter um material para PBR. A interface
  legada foi preservada; o tipo do bake passou a ser uma marca interna na amostra da lightmap. Build
  `ge_rasterizer_shaders` + `RangeEngine` passou novamente e o smoke estático passou sem erro GLSL.
- `Use in Game`, conclusão e limpeza do bake invalidam os materiais explicitamente. Arquivos antigos sem
  `ae_lightmap_mode` continuam sendo interpretados como iluminação indireta.
- Build `ge_rasterizer_shaders` + `RangeEngine` passou (105/105). `tools/test_baked_ao_smoke.py` validou bake
  256x256, RGBM grayscale, faixa 0..1, restauração do World, persistência do modo e reabertura da cena; o
  usuário confirmou o AO em Play e Standalone. `tools/test_baked_static_smoke.py` validou dois receptores
  estáticos, exclusão de objeto dinâmico do atlas, RGBM com contraste, Light Volume 1x1x1 e persistência do
  modo; `AnastacioRuntime` encerrou com código 0 e sem erros GLSL. O usuário validou uma cena simples com
  cubo e plano Static; uma cena maior com materiais variados ainda não foi testada visualmente.

## 2026-10-15 - Quick Material: conversão PBR visível no título

- O título do painel agora é `Quick Material / Convert Material to PBR`; a conversão continua no mesmo
  painel, evitando criar outro menu para um fluxo já relacionado.
- Removido o controle duplicado `Specular Color` do Quick Material; o ajuste fica somente no painel
  `Specular`.

## 2026-10-15 - World: painéis recolhíveis Sky, Sun e Night

- `Sky`, `Sun` e `Night` são painéis irmãos, cada qual com sua própria seta de expansão. `Sun` e `Night`
  preservam seus campos dentro de uma caixa; propriedades e comportamento do runtime permanecem inalterados.

## 2026-10-15 - Pacote Windows: incluir addon Anastacio Ragdoll

- A instalação 0.5.1 usada nos testes estava sem `anastacio_ragdoll.py` e
  `anastacio_ragdoll_runtime.py`, embora os arquivos existissem em `build/bin/`.
  Os dois arquivos foram restaurados no pacote local e o empacotador agora valida
  sua presença antes de gerar um novo ZIP.

## 2026-10-15 - Links de apoio: Patreon da Anastacio Engine

- Os links de suporte da splash e da tela About agora direcionam para
  `https://www.patreon.com/cw/AnastacioEngine`, substituindo o Patreon da Range Engine.

## 2026-10-14 - Web/Android: alternar controles para acessar menus

- Diagnóstico no jogo externo do itch.io: pacote usa `fps`/stick dinâmico; zonas invisíveis dos sticks
  capturam toques sobre Start. Usuário confirmou que `?touch=0` permite iniciar. O link direto também
  mudou o contexto de exibição em relação ao iframe; dimensionamento e movimento lateral da nave
  não foram diagnosticados nem alterados nesta entrega.
- `tools/web/package-web.py`: botão persistente **Controles: ligados/desligados**, canto superior
  direito com safe area e estado acessível (`aria-pressed`). Começa ligado; esconder remove controles
  e captura, solta eixos/botões/teclas virtuais e cancela o loop de olhar/zera giro acumulado.
  Religamento preserva o layout atual, incluindo escolha feita pelo botão de troca. Layout `none`,
  `?touch=0` e desktop sem toque forçado não exibem o botão. Sem alteração de C++ ou dimensionamento.
- Pacote gerado com `build-web-release/bin` e cena existente `projects-teste/pad`; execução no
  Edge headless/CDP: `verify-touch.cjs` **39/39**, incluindo toque no canvas recebido como mouse
  pelo runtime, liberação durante movimento/tiro/olhar e rotação com controles desligados.
  O painel de logs do teste cobria o ponto de toque: desabilitada sua captura apenas durante essa
  verificação. Sintaxe JS conferida; `test_range_web.py` **40/40**, `test_android.py` **21/21**.
- Documentação atualizada. `python tools/check_docs.py`: 31 erros e 73 avisos em links/mapas
  anteriores e alheios a esta mudança (incluindo `demos/revisados/README.md` ausente).
- Pendente: teste em celular real, Web no iframe do itch.io e APK. Pacotes já publicados precisam
  de nova exportação; não houve publicação ou alteração no jogo do amigo.

## 2026-10-14 - Ragdoll: componente comum, NPCs e presets passivos

- Addon 0.3 prepara rigid bodies, juntas cone-twist e anexa automaticamente
  `anastacio_ragdoll_runtime.AnastacioRagdoll`, módulo compartilhado da instalação. Geração
  inicial de autoria continua separada. Atualização não duplica componente/objetos;
  remoção e Undo/Redo incluem física, componente e pasta, preservando o controlador.
- FREE para controlador Rigid Body/Dynamic BOX e ANCHOR para assento/empty, recuperação
  automática opcional/tempo de simulação; NPC sem retorno automático permanece caído.
  Confirmação explícita de transições, flags preservadas em falha, callbacks do jogo,
  herança linear e angular, sem setters de damping/velocidade por quadro.
- Presets Duro/Equilibrado/Leve ajustam amplitudes e damping, sem músculos/motores.
  Massa total independente distribuída por volume/peso relativo; campos por osso.
- Diagnóstico: nomes de constraints ganham sufixo durante staging; runtime usa nome
  real exportado no pivô. Esta API não expõe blenderObject; bounds consultados por
  cullingBox. Cache mundial é diferido: composição de localTransform na transição.
  Escala não uniforme do controlador distorcia ciclos até NaN; agora recusada, com
  validação finita antes de escrever poses. Raycast com máscara precisa xray=1 para
  atravessar os corpos excluídos e alcançar o chão.
- Testes no player: cinco rigs simultâneos, 100 ciclos por modo, Active inicial,
  automático/permanente, herança angular/linear, obstáculo/veto e alvo inválido;
  demo de cinco humanoides/50 corpos passou 370 frames. UI validou Undo/Redo completo.
  Evidências em `debug-logs/ragdoll-runtime-final-20261014/`; guia em
  [ragdoll-runtime.md](ragdoll-runtime.md). Não houve C++ ou migração do jogo.
- FREE usa AABB com limites documentados; cápsulas/Character, compounds/terreno
  complexo, colisões configuráveis, blend, instâncias dinâmicas e Web ainda pendentes.
  A avaliação visual dos presets pelo usuário permanece aberta.

## 2026-10-14 - Ragdoll: retirada do addon antigo e escopo de NPCs

- Removido `easy_ragdoll_RangeEngine.py` do fonte distribuído e da instalação atual,
  incluindo bytecode instalado, por autorização explícita do usuário. Backup fora dos
  scripts em `debug-logs/ragdoll-legacy-removed-20261014/`; referência original de tools
  e scripts externos do RolimaRacer preservados. Novo addon Anastacio Ragdoll mantido.
- Usuário confirmou autoria em rig próprio e decidiu manter addon/componentes Python
  enquanto a API atender, sem C++ novo. Acrescentado ao plano: NPCs usando o mesmo
  núcleo, recuperação automática opcional e atraso configurável; não implementado ainda.

## 2026-10-14 - Ragdoll: collections no Outliner e acesso ao painel

- Addon Anastacio Ragdoll 0.2: collection por armature, dentro da pasta do rig, contendo
  caixas e pivôs sem mudar parenting. UID por cena e referência do rig preservam a pasta
  após renomear; atualização não duplica; remoção limpa somente pasta vazia. Conteúdo
  alheio e subpastas são preservados. Falha ao organizar descarta a pasta recém-criada.
- Painel disponível pela armature em Object Mode sem seleção de osso, e por corpo/empty
  gerado. Incluída escolha Pose/Rest Position. Usuário validou prévia em rig próprio.
- Novo exemplo desativa a constraint externa usada no teste de preservação, responsável
  pelo deslocamento do Root em Pose Mode na primeira cena. Nenhum arquivo aberto pelo
  usuário foi sobrescrito, incluindo seu novo esqueleto.
- Regressão bpy/editor em `debug-logs/ragdoll-collections-20261014`: geração, reabertura,
  Undo/Redo de atualização e remoção, callback de prévia. Mantém autoria NO_COLLISION;
  runtime comum e dois modos de recuperação continuam na próxima etapa.

## 2026-10-14 - Ragdoll: autoria por osso e validação no jogo

- Usuário confirmou bom funcionamento dos scripts corrigidos. Rodada `194141`:
  três ativações por input, duas por impacto, cinco retornos; sem erros e sem SPIKE
  nas janelas das quedas/retornos. Dados em `debug-logs/perfil-rolima-20261014-194141/`.
- Novo addon `anastacio_ragdoll.py`, fonte e cópia instalada, separado do legado:
  prévia sem criar objetos, ajustes de caixas por osso, geração em staging com rollback,
  substituição/remoção somente dos dados próprios, Undo/Redo e persistência. Primeira
  entrega de autoria, com NO_COLLISION e influência zero; runtime/juntas ainda pendentes.
- `validar_autoria_ragdoll.py` passou em geração, geometria, rollback, referências
  externas, independência de rigs, salvar/reabrir, Undo/Redo de atualização/remoção
  e execução real do callback POST_VIEW sem exceções. Aparência ainda não avaliada.
  No primeiro teste UI, `open_mainfile` dentro do script de startup invalidou contexto
  da janela; corrigido passando o arquivo na linha de comando antes de `--python`.
  Teste desativa confirmação de saída só na sessão, sem salvar preferências globais.
  C++ e `.range` original do jogo não alterados.

## 2026-10-14 - Ragdoll: auditoria e planejamento

- Implementada primeira correção nos dois scripts externos do RolimaRacer:
  inicialização completa, transições síncronas/idempotentes com sucesso confirmado,
  constraints próprias, cache por ligação real, fonte física/assento explícitos,
  remoção de damping manual por quadro e refresh sem deriva. Recuperação com falha
  mantém flags e erro explícito; fumaça não invalida retorno. Sem alteração de C++,
  do addon instalado ou do `.range` original. Validação visual ainda pendente.
- Regressão no player: 100 ciclos alternando input/impacto com trace ligado/desligado,
  Active inicial, menu, constraints extras, colisores auxiliares e referência alterada
  sem falso retorno. Quatro rigs reais: 100 ciclos por rig, simultaneamente,
  20/20/22/23 corpos, 800 transições e nenhum erro. Geradores reutilizáveis em
  `tools/debug/cenas/validar_correcao_ragdoll.py` e `validar_rigs_rolima.py`.
  No gerador isolado, arquivo de biblioteca sem bloco de startup não serviu ao player;
  corrigido exportando cena + texto do driver e regravando como mainfile completo.
- Rodada instrumentada em jogo real `perfil-rolima-20261014-192125`: confirmados os
  módulos externos por caminho/hash, três ativações por V e três por impacto, seis
  retornos e nenhum erro registrado. Componente com 20 corpos: ativação 0,436–0,538 ms,
  desativação 0,233–0,295 ms; retorno completo do controlador até 1,076 ms. Nenhum
  SPIKE nas janelas das quedas/retornos (+2 s); pausas de 1606,3 e 693,9 ms entre
  quedas, dominadas por swap. Sem prova da causa de GPU/driver ou da lâmpada de
  faísca relatada pelo usuário. Resumo e dados brutos preservados na pasta da rodada.
- Continuação: inspeção bpy confirmou quatro armatures com o componente externo
  `scripts.VehicleSystem.ragdoll_system.ragdoll.Ragdoll`, sem texto embutido de ragdoll.
  Duas rodadas em jogo real registraram picos dominados por `endframe.swap`, sem eventos
  para vincular cada pico a uma queda. Preparado diagnóstico opt-in no RolimaRacer:
  motivos/etapas, origem dos módulos, câmeras e filtros observados, ativado pelo iniciador
  com `ROLIMA_RAGDOLL_TRACE`; resumo em `tools/debug/analisar_ragdoll.py`.
- Validação: cena isolada de um osso/corpo percorreu impacto, input e retorno no player,
  com diagnóstico ligado e desligado; duas quedas, quatro transições e nenhum erro de
  observação. Exceção intencional preservada pelo decorator; AST sem instrumentação igual
  ao código anterior. Cena gerada foi reaberta e inspecionada. Próxima rodada no jogo
  completo ainda pendente. Sem mudanças em C++ ou no `.range` do jogo.
- `tools/check_docs.py` continua com 31 erros e 73 avisos preexistentes (links de demos
  e mapas desatualizados); os links novos e diffs foram conferidos separadamente.

- Localizados o fonte do addon em `source/release/scripts/addons/`, a cópia instalada
  (hash idêntico), a referência original em `tools/` e os dois scripts do RolimaRacer.
- Registrados os riscos de inicialização, seleção de constraints, retorno, damping que
  acorda corpos e contornos de culling/compound no [plano](ragdoll-modernization-plan.md).
- Proposta: prévia no editor por Python, núcleo comum e modos livre/vinculado; C++ somente
  para lacunas verificadas. Nenhum código ou `.range` alterado, nenhum build ou teste físico.

## 2026-10-14 - Correção do pacote Windows 0.5.1: operadores e splash

O ZIP publicado excluía `bl_operators/logic_to_python.py`: o filtro genérico de logs no
empacotador removia qualquer arquivo cujo nome começasse por `log`. Como o
`bl_operators/__init__.py` ainda importa esse módulo, a inicialização Python abortava com
`KeyError: 'logic_to_python'`, deixando a tela inicial incompleta e emitindo erros RNA.

- `tools/stage_release_windows.py` agora exclui somente os nomes de logs, preserva
  `logic_to_python.py`, não leva `__pycache__` e valida todos os módulos declarados pelo
  `bl_operators/__init__.py` antes de compactar.
- O `AnastacioEngine-0.5.1-windows-x64.zip` foi remontado de `build/bin/`, extraído e
  aberto a partir da cópia extraída; a validação dos módulos de startup passou.

## 2026-10-13 - Link da comunidade Discord da Anastacio Engine

Os links Discord da tela inicial e do menu About do editor agora apontam para
`https://discord.gg/AsbjKgh4E`.

## 2026-10-14 - Linux: ícone do cubo dourado no menu e dock

- O pacote e o instalador de atalho Linux agora usam o mesmo cubo dourado do
  recurso do executável Windows e do ícone de janela X11. O antigo ícone
  vermelho `range-engine.png` deixou de ser incluído no pacote.
- `AnastacioEngine.desktop` declara `Icon=AnastacioEngine`; ao executar
  `install-desktop.sh`, o PNG é registrado em
  `~/.local/share/icons/hicolor/256x256/apps/AnastacioEngine.png` (ou no
  equivalente de `XDG_DATA_HOME`). O instalador aceita tanto o nome-fonte
  legado `RangeEngine.desktop` quanto o arquivo já renomeado no pacote.

## 2026-10-14 - Linux: executáveis AnastacioEngine e AnastacioRuntime

- O desktop Linux agora segue o Windows: os alvos CMake internos `RangeEngine` e
  `RangeRuntime` produzem `AnastacioEngine` e `AnastacioRuntime`. Web/Android/macOS,
  APIs e formatos continuam com os nomes de compatibilidade anteriores.
- Atualizados pacote portátil, atalho do desktop, quickstarts, teste de rede e RangeArmor.
  O RangeArmor prefere o nome novo no Linux e continua aceitando `RangeRuntime` em
  projetos antigos, sem alterar caminhos personalizados.
- Os dois presets Linux foram reconfigurados, recompilados e instalados. `AnastacioEngine
  --background --version` passou; o player novo respondeu com a ajuda esperada sem arquivo.
  A suíte Python do RangeArmor passou (13 testes). O teste Rust do launcher não rodou nesta
  máquina porque `cargo` não está instalado.
- Pacote de validação local, sem `web/`: `build-linux/dist/AnastacioEngine-0.5.1-rename-test-linux-x86_64.tar.xz`.
  SHA-256 conferido após extração; contém os dois binários e `AnastacioEngine.desktop`, sem
  `RangeEngine`/`RangeRuntime`. O editor e player extraídos abriram pelos nomes novos.
- Durante a validação, o empacotador passou a executar `ldd` com `lib/` do staging no
  `LD_LIBRARY_PATH`; sem isso a própria `libpython` copiada podia gerar falso “not found”.

## 2026-10-13 - Web: PNG no wasm32 e runtime release carregam a cena

`ImBuf` contém `double ppm[2]`, mas `IMB_allocImBuf` o criava por `MEM_mallocN`; no caminho lock-free do wasm32 a alocação pode ter só 4 bytes de alinhamento, e a primeira escrita de `ppm` em `IMB_initImBuf` abortava como `alignment fault` no decoder PNG. A struct agora usa `MEM_mallocN_aligned(..., 8)` (liberação normal por `MEM_freeN`). Reconfigurado o preset Linux release, o `RangeRuntime` recompilou e o pacote da `WEB_TESTE_2D.range` passou no Chrome headless: Python inicializou, a cena converteu 34 objetos, carregou texturas em 90 ms e compilou oito materiais sem aborto. Falta teste jogável/visual antes de incluir `web/` num novo pacote Linux.

## 2026-10-13 - Release 0.5.1 Linux: pacote sem web/, testes e pacote

Testes do pacote de release 0.5.1: `ctest` completo (10/10, ver entrada do bevel abaixo) e a suite
`tools/tests/web_profile` (133/133, 4 skip esperados por falta de JDK/Android SDK/Node). Dois bugs achados e
corrigidos no caminho: `script_load_modules` usava `bpy.utils.register_module` (não existe neste `bpy.utils`;
trocado por `register_class`) e um teste do `web_profile` apontava para
`projects-teste/teste-editor-web/criar_m1c_nos.py`, removido do versionamento desde `794225d0`; o gerador de
cena foi recuperado do histórico para `tools/debug/cenas/criar_cena_m1c_nos.py` (local correto para geradores
versionados) e o teste atualizado. `tools/linux/package-runtime.sh` gerou
`AnastacioEngine-0.5.1-linux-x86_64.tar.xz` com `SKIP_WEB=1` (ver item aberto em
[roadmap.md](roadmap.md#web-webglwebassembly): preset `web-runtime-release` só compila no Windows/WSL,
faltando aqui o Python wasm32 cross-compilado); o pacote Linux saiu sem `web/`, então Export Web/Build APK
ficam indisponíveis nessa cópia especificamente.

## 2026-10-13 - Bevel: resultado não-determinístico em vértice com muitas arestas

`ctest bmesh_bevel` falhava de forma intermitente (~1 em 6 execuções) no caso `Bentstar_test` (10 arestas
convergindo num vértice), por "Vertex Coordinate Mismatch". `adjust_offsets` (`bmesh_bevel.c`) percorria
`bp->vert_hash` (GHash indexado por ponteiro `BMVert *`) para decidir por qual vértice começar a caminhada
de cada cadeia/ciclo de offsets; a ordem de iteração de um GHash por ponteiro depende do endereço de alocação
e não é reprodutível entre execuções, e o ponto de partida do ciclo muda o arredondamento final do float
(dentro da tolerância apertada do teste, `FLT_EPSILON * 60`). A própria `BM_mesh_bevel` já evita esse problema
em outro trecho (comentário no código: usa `BM_ITER_MESH`, ordem determinística por índice do vértice, em vez
de `GHASH_ITER`); `adjust_offsets` passou a fazer o mesmo na primeira passada (a sensível à ordem), recebendo
`bm` como parâmetro. Testado: `ctest -R bmesh_bevel` 10/10 em execuções separadas, suite completa 100%.

## 2026-10-13 - Release 0.5.1: ORM Occlusion por canal e versão

`ANASTACIO_VERSION_STRING` e o splash (`wm.py`) foram para `0.5.1`. A Occlusion (canal R) do "RGB to ORM"
sobrescrevia Diffuse Ref, Specular Intensity e Ambient ao mesmo tempo, sem opção de restringir a um
subconjunto, mesmo quando a textura tinha `mapto` ligado nas três por outro motivo. `MTex.orm_occlusion_to`
(novo campo, reaproveita o byte de padding existente em `MTex`) deixa escolher quais das três influências
recebem a Occlusion; default e migração de arquivos antigos preservam o comportamento anterior (as três
ligadas). UI em `properties_texture.py` (checkboxes "Diffuse"/"Specular"/"Ambient" sob "ORM").

## 2026-10-13 - Sombra colorida no Sun com cascatas

No Sun com CSM (`vitral_csm.range`) só apareciam fios coloridos na base dos vidros, sem a mancha no chão.
Visto da luz, o vidro é uma faixa de poucos texels no alvo de cor (meia resolução, e cada texel da cascata
cobre muito chão); o filtro linear misturava a profundidade dele (alpha) com o 1.0 limpo em volta, e o vidro
"ficava atrás" do chão. `shadow_color_tint` agora lê a profundidade dos 4 texels com `texelFetch`, ignora os
limpos e usa o caster mais distante (o mais próximo pintava o próprio vidro inclinado). Conferido por
screenshot: CSM com mancha no chão; Sun sem CSM, Spot e cena legada iguais a antes. Resta um serrilhado
pequeno na borda do vidro no CSM.

## 2026-10-13 - SSGI não corta mais vidro transparente

Com SSGI ligado, vidros em Alpha Blend sumiam pela metade, com borda em degraus (`vitral_sun.range`). A
composição (`RAS_SSGIImage2DFilter.glsl`) trocava o pixel pela cor linear do opaco + GI, e essa cor não tem
o que foi desenhado por cima; a troca era decidida por bloco de meia resolução. Agora soma só a diferença
que o GI causa (`scene + display(linear+gi) - display(linear)`). Conferido por screenshot: vidros inteiros
com SSGI, sem os quadradinhos soltos.

## 2026-10-13 - Release: template Android e pasta web/ no pacote

Usuário da 0.5.0 não conseguia gerar APK: `range_web/android.py` só achava o template em
`tools/android/webview-template` (árvore de desenvolvimento) e o zip não o trazia. O tar Linux da 0.5.0 não
tinha `web/` nenhuma (Export Web também quebrado no Linux).

- `android.template_dir()` procura também `web/android-template/` ao lado do executável.
- `tools/stage_release_web.py` monta `web/runtime`, `web/tools` e `web/android-template` (só arquivos do git;
  ~55 MB, quase tudo o runtime). `tools/linux/package-runtime.sh` passa a chamá-lo; no Windows é passo do
  procedimento em `docs/distribution-0.1.md`.
- Testes (2026-10-13): `test_android.py` (21, inclui layout da release); zip 0.5.0 extraído com o `android.py`
  novo e `web/` montada pelo script gerou o APK por `engine_android_export.py` (12/12). Build Linux com o
  script ainda não rodado.

## 2026-10-13 - Export: jogo publicado sem overlays de depuração

Um usuário publicou o jogo Web com o painel de framerate/profile ligado (flag salva na cena, não do export).

- **Web**: `package-web.py` passa `-g show_framerate/show_profile/show_properties/show_render_queries = 0` ao
  player no `index.html`; `--debug-overlays` mantém o que está no `.range`. Painel Web ganhou "Keep debug
  overlays" (desligado por padrão). O `.range` não é alterado.
- **Desktop** (RangeArmor e Save As Runtime): `export_debug_overlays_off` (`bl_operators/wm.py`) desliga
  Framerate/Profile e Debug Properties só durante o salvamento da cópia (`.rasec`/runtime) e os religa depois;
  mesma opção "Keep debug overlays" nos dois. Physics Visualization fica de fora (o player não lê `-g show_physics`).
- Testes (2026-10-13): cópias salvas em background saem com as flags desligadas (ligadas com a opção) e a cena
  volta ao estado anterior; no Chrome headless o mesmo `.range` (overlay ligado) roda sem o painel no pacote
  padrão e com o painel usando `--debug-overlays`.

## 2026-10-13 - Linux: OpenColorIO 2.x, FFmpeg 5+, Ctrl+C no player e imgui.ini

Trazido do branch `claude/project-thread-q8gfb3` (trabalho de 2026-10-04 que nunca tinha entrado no `main`).

- **OpenColorIO 2.x** (`intern/opencolorio`, caminho 2.x atras de `OCIO_VERSION_HEX`, 1.x intocado; Cycles usa
  o CPU processor da 2.x). A 2.x escondia Filmic, Film e False Color (fora de `active_views`): o wrapper lista
  todas, como a 1.x. `config.ocio`: papel `XYZ` virou `cie_xyz_d65_interchange` (a 2.x recusava o arquivo) e
  `DCIP3`, display inexistente, saiu de `active_displays`.
- **FFmpeg 5+/6.x**: shims em `ffmpeg_compat.h` so para libavcodec >= 59; `VideoFFmpeg`, `anim_movie`, `util`,
  `indexer` e `writeffmpeg` (export de video e audio) funcionam com 4.x e 6.x. Presets Linux seguem com
  `WITH_CODEC_FFMPEG=OFF` (decisao de empacotamento); ligar com `-DWITH_CODEC_FFMPEG=ON`.
- **Player: SIGINT e segundo sinal.** Mantido o mecanismo do `main` (`LA_SigTermRequested`, 570c1108); Ctrl+C
  (SIGINT) usa o mesmo caminho e um segundo SIGTERM/SIGINT mata o processo (jogo travado antes do proximo frame).
- **`imgui.ini`**: no Linux nascia um arquivo chamado `\imgui.ini`; agora `program_dir + "imgui.ini"`.
- Testes (2026-10-13): build no Ubuntu 24.04 (OCIO 2.1.3, FFmpeg 6.1, `-DWITH_CODEC_FFMPEG=ON`):
  `tools/linux/av_ports_test.py` 14/14 (views do OCIO, export MP4/MKV/OGG/AVI com audio e cores, filme como
  imagem e strip, proxy); `tools/linux/video_texture_test.py` H.264, MPEG-4, VP9 e MJPEG em ordem e em loop;
  SIGTERM e SIGINT fecham em ~0,05 s com codigo 0, jogo preso em loop Python sai no segundo SIGTERM. Container
  22.04 (OCIO 1.1.1, pacote oficial) compila e empacota sem regressao. Windows/MSVC nao compilado.

## 2026-10-12 - Preparacao da release 0.5.0 (Windows, Linux e Web)

- Versao: `ANASTACIO_VERSION_STRING` e About (`wm.py`) ja em 0.5.0 (6eec04e2); `container-build-22.04.sh` com `VERSION` padrao 0.5.0.
- README: downloads apontam para `v0.5.0`, "Como usar" com `AnastacioEngine.exe`/`AnastacioRuntime.exe`, secao "Novidades da 0.5.0". Galeria `release-images/v0.4.7/` renomeada para `v0.5.0/` (o nome 0.4.7 era provisorio).
- Linux: `package-runtime.sh` remove `Range_Components_Label.rar` (antes so o procedimento manual da doc removia). `container-build-22.04.sh` confere no tar `libae_uvatlas.so`, `libae_denoise.so`, `icons_upbge/`, `icons_blender5/`, `anastacio_network/` e a ausencia do `.rar`.
- Docs: `distribution-0.1.md` ganhou o procedimento atual do Linux (container, `.tar.xz`); `linux-build.md` e `roadmap.md` sem referencias velhas de versao.
- Nao feito: OIDN nao esta no apt do container, entao o bake de lightmap no Linux usa o box blur. Nenhum pacote foi gerado nem testado nesta entrada.
- Correcoes achadas nos testes do pacote: (1) **crash com SSGI** no nó Diffuse: o GLSL `node_bsdf_diffuse_ambient_ssgi` ganhou `emit` (emissivos no SSGI) e o nó nao passava o argumento (access violation no `GPU_stack_link`); novo wrapper `node_bsdf_diffuse_ambient_ssgi_node` com emit 0, reconhecido em `GPU_material_ssgi_outputs`. (2) Build Web: historico das nuvens em `gpu_compositing.c` so com `GL_VERSION_4_3` (`glCopyImageSubData`). (3) wasm-ld: stubs de `uiTemplateHeader3D_controls`, `uiItemS_type` e `ED_view3d_layers_shown` no blenderplayer. (4) Exportar Web acha o runtime e o empacotador em `web/runtime` e `web/tools` ao lado do exe (zip da release) e usa o Python embutido.
- Web: Volumetric Fog nao compilava no navegador (`sampler2DShadow` sem precisao no GLSL ES); o cabecalho `#version 300 es` agora declara `precision highp sampler2DShadow` e `sampler3D`. Teste no Chrome headless: nevoa liga sem erro a 60 FPS, mas o feixe do Spot nao aparece (no desktop aparece) — pendente.
- `startup.blend` de fabrica trocado pelo salvo pelo usuario em 2026-10-12 (mesmos addons, sem pie menus); anterior em `startup.blend1`.

## 2026-10-12 - Sombra colorida (vitral), feixe colorido na névoa, poeira no feixe e emissivos no SSGI

- **Sombra colorida:** opção **Material > Shadow > Colored** (`MA_COLORED_SHADOW`, só com Alpha Blend e Cast). Depois da passada de profundidade, cada Sun/Spot desenha esses materiais numa textura RGBA16F da lâmpada (`colortex`, criada só se algum material usa a opção): rgb = luz que passa (Base Color do Principled ou cor do material antigo, mais branca quanto mais transparente), alpha = profundidade do vidro mais próximo (blend MIN). O receptor atrás dele multiplica a luz por essa cor. Caminhos: material antigo (`shade_shadow_tint`, `shade_shadow_tint_csm` para Sun com cascatas) e loop de luzes do Principled (`scene_light_shadow_tint`). Bucket novo `COLOR_SHADOW` em `RAS_BucketManager`; passada em `KX_ShadowRenderer`, também com o cache estático.
- **Feixe colorido na névoa:** os shafts do Sun e das Spots leem a mesma textura (`vfog_shadowcolor0-2`, unidades 23-25 do filtro) e o feixe sai com a cor do vidro.
- **Poeira no feixe:** World > Volumetric Fog > **Dust** (`vfog_dust`, 0 = desligado, arquivos antigos iguais). Pontinhos claros só onde a luz chega (sol e lâmpadas, respeitando sombra e vidro), derivando com o vento; desligado em Low. `vfog_data` ganhou o índice 56.
- **Emissivos no SSGI** (Codex): Emission ligado direto no Material Output e Emit do material antigo viram fonte de luz do SSGI.
- Não feito: Point lamp, sombra Variance e nó Lamp Data seguem com sombra preta; Sun com cascatas no Principled não tem sombra nenhuma hoje, então também não tem cor.
- Teste: `tools/debug/cenas/criar_cena_vitral.py` (modos sun, spot, csm, legacy, nodes_off). Aceite visual do usuário no runtime: sombra colorida OK em sun/spot/csm, nodes_off preta como antes, névoa e feixes visíveis. Valores da poeira ajustados no olho.
- Depois: **Glow** no material (`shadow_color_emit`, no lugar do antigo `pad8`; 0 = como antes, até 3 = luz 4x mais forte), aceito no runtime. Margem de 0.002 na comparação de profundidade tira a acne (pontos coloridos no próprio vidro, visíveis com Glow). Tentativa de borrar a mancha (9 amostras) desfeita: pesada e feia. Com SSGI ligado o vidro transparente sai cortado em degraus (limitação antiga do SSGI com Alpha Blend, não desta entrada). Medição de FPS (`VITRAL_BENCH`) não liberou o limite de 60; no profile a cena fica 94% ociosa.
- Otimização: a passada de cor desenha só os objetos com material Colored (`KX_CollectColorShadowCasters`) e é pulada quando nenhum está na área da luz/cascata e o alvo já está branco (`GPU_lamp_shadow_color_dirty`). Alvo de cor com metade do tamanho do mapa de sombra e framebuffer próprio, sem depth test (a profundidade fica no alpha): 1/4 da memória e da limpeza. Névoa: poeira só nos passos que o sol alcança; nas lâmpadas a sombra é lida antes e passo sombreado pula densidade e poeira. Margem anti-acne baixada para 0.0008 (0.002 vira ~1 m numa cascata).
- Pendente: no Sun com cascatas (`vitral_csm`, material antigo) a mancha colorida no chão sumiu, só aparecem fios na ponta da projeção; funcionava antes de mover a luz da cena. Suspeitos: bias das cascatas empurrando o receptor para a frente do vidro, ou o framebuffer sem depth test. Comparar com `vitral_legacy` (sem cascatas) para separar.

## 2026-10-12 - Culling de atividade: desligar uma flag tirava o objeto da lista da outra

- Causa: `KX_GameObject::SetActivityCulling(..., false)` removia o objeto de `m_cullinglist` ao desligar só a fisica (ou só a logica), mesmo com a outra flag ligada. Sem estar na lista, `UpdateActivity` nunca rodava nele e a logica não era mais suspensa por distância. Mesmo caso para o contrário.
- Outros dois problemas no mesmo ramo: se o objeto estava culled ao perder a última flag, ficava fora da render list para sempre (`m_bRender` nunca voltava a true); e desligar a logica de um objeto culled não retomava o `m_actionManager`.
- Correção em `KX_GameObject.cpp` (`SetActivityCulling`): a lista só é limpa quando não sobra nenhuma flag de fisica/logica; ao sair da lista, o objeto é restaurado se estava culled; a logica retoma também o action manager.
- Hipótese de Kitsuy (Discord, 2026-10-11) de `m_cullinglist.clear()` no construtor de `KX_Scene`: não se aplica, a lista é um `std::vector` membro e já nasce vazia.
- Segunda lista de Kitsuy (2026-10-12: `m_animatedlist`, `m_euthanasyobjects`, `m_tempObjectList`, listas de partículas/reverb/sombra, `m_rainAura`): mesmo caso, todos `std::vector` membros (nascem vazios); `m_rainAura` é `unique_ptr` nulo, criado sob demanda. Teste `tools/debug/cenas/criar_cena_restart_estado.py`: 6 rodadas com `scene.restart()`, 8 rigid bodies perto e 8 longe (culling de física): alturas idênticas nas 6, cubos longe parados em todas, frame mediano 16,66 ms em todas. Nenhum estado sobra entre reinícios.
- Sugestão de Kitsuy de remover `PIL_sleep_ms(1)` em `wm_window.c` (`wm_window_process_events`, linha 1570): esse trecho só roda no `WM_main` do editor, com a UI ociosa. O jogo (Play no editor via `LA_BlenderLauncher` e player standalone via `GPG_Ghost`/`LA_PlayerLauncher`) roda no loop próprio `LA_Launcher::EngineMainLoop` (`while ... EngineNextFrame()`), que lê eventos direto do GHOST e não passa por esse sleep. Remover não ganha nada no jogo e faria o editor ocioso girar a CPU a 100%. Não alterado.
- Teste: `tools/debug/cenas/criar_cena_activity_culling_logic.py` (headless). A (fisica desligada no frame 5) e B (controle) saem do raio no frame 60. Antes: A contava 59 / 99 / 179 nos frames 60 / 100 / 180; depois: 59 / 60 / 60, igual ao controle.
- Não testado: o caso de objeto culled que perde a última flag (restauração de `m_bRender`/render list) e o retorno do action manager. Não há leitura de `m_bRender` no Python; dependem de visual ou de um probe em C++.

## 2026-10-12 - World Sound: filtro Music / Ambient no painel

- Painel **Sound Modules** ganhou dois botões em linha (Music e Ambient); a lista mostra só os módulos do tipo escolhido.
- O filtro é `WindowManager.world_sound_filter` (estado da tela, não entra no `.range`). Padrão: Music.
- Testado em background: propriedade existe, padrão MUSIC, troca para AMBIENT e volta. Desenho do painel na janela: pendente de conferência do usuário.

## 2026-10-12 - World Sound, etapa 2: `KX_AudioManager` e `Range.audio`

- Escopo fechado pelo usuário: só Music e Ambient (sem módulos de Efeitos/Voz), com opção de eco das Reverb Areas nos dois.
- `Ketsji/KX_AudioManager.{h,cpp}`: criado no launcher ao lado do `KX_NetworkMessageManager` (`LA_Launcher.cpp`) e entregue ao engine (`Set/GetAudioManager`). O engine registra, antes da lógica de cada quadro, o World de cada cena ativa (uma vez por World; módulo de nome já registrado só recebe os sons que faltam) e chama `Update()` uma vez por quadro, com relógio real próprio.
- Music: uma faixa por vez, crossfade com o Fade do módulo, avanço automático ao fim da faixa (Shuffle/Loop), faixa única em Loop sem intervalo. Ambient: todas as camadas em loop, com fade. Volume final = módulo x som x fade; Mute zera.
- Diferença do plano: não usa `AUD_PlaybackManager`. O fade já exige ajustar o volume de cada handle a cada quadro, então o volume do módulo entra na mesma conta e pause/stop percorrem os handles do módulo.
- Eco: flag nova `WO_SOUND_USE_REVERB` (bit no `flag` existente) / `use_reverb_areas`. `KX_Scene::UpdateReverbAreas` passa a área vencedora ao gerenciador; com várias cenas no quadro vale a mais forte, e sem relato por 0,5 s o eco sai (a cena das áreas acabou).
- Python `Range.audio` (alias `bge.audio`): `play(module, sound="", fade=-1)`, `stop(...)`, `pause`, `resume`, `next`, `previous`, `setVolume`, `getVolume`, `isPlaying`, `playing`, `sounds`, `modules`. Nome inexistente devolve `False`/`None`, sem exceção.
- Headless (`--server`): os módulos existem e a API responde, nada toca.
- Testado sem janela (`AnastacioRuntime.exe --server`, cena de `tools/debug/cenas/criar_cena_world_sound.py`): módulos e sons visíveis já no primeiro quadro, API responde, troca da cena A para a B (World sem módulos) mantém os módulos registrados, encerra sem erro.
- **Não testado**: som de verdade (crossfade, avanço da playlist, pausa, eco num som 2D), porque o modo sem janela não tem dispositivo de áudio; depende do usuário abrir a cena. O `AnastacioEngine.exe` não foi relinkado nesta rodada porque o editor estava aberto (os objetos compilaram; o player foi linkado).

## 2026-10-12 - World Sound, etapa 1: dados no World e aba no editor

- Motivo: todo jogo refaz música, volumes e troca de faixa (no RolimaRacer é um componente Python numa cena sempre viva). Plano em três etapas; esta é só a parte do editor, ainda **sem som no jogo**.
- DNA (`DNA_world_types.h`): `WorldSoundModule` (nome, tipo Music/Ambient, volume, fade, flags Play on Start/Shuffle/Loop/Mute) e `WorldSoundEntry` (nome, caminho, volume, pitch); `World.sound_modules`. Lista vazia é o padrão, então arquivos antigos e da Range original abrem sem versioning.
- Cópia/liberação em `world.c`, gravação/leitura em `writefile.c`/`readfile.c`, caminhos dos áudios no `bpath.c` (Make Relative/Absolute e Save As cuidam deles).
- RNA (`rna_world.c`): `world.sound_modules` e `module.sounds` com `new/remove/move`; nomes únicos, porque o jogo vai achar módulo e som por nome.
- Aba **World Sound** ao lado de World (`BCONTEXT_WORLD_SOUND = 19`; `rna_space.c`, `buttons_context.c`, `space_buttons.c`) e painel em `bl_ui/properties_world_sound.py`: adicionar módulo, escolher vários arquivos de uma vez, ordenar, remover.
- Testado em background: criar, renomear, mover, remover, copiar o World, salvar e reabrir (valores e caminhos conferem); arquivo antigo (`tools/ProjetoCutscene/Cutscene_test.range`) abre com a lista vazia; a aba aparece no enum de contextos. Não conferido: a aba desenhada na janela do editor (aceite do usuário).
- Gotcha: `"//"` dentro de comentário de um `DNA_*.h` quebra o makesdna (erros de alinhamento num struct vizinho).
- Posição da aba: a fileira de cima do editor é controlada pela lista `top_context` em `bl_ui/space_properties.py` (cabeçalho e navigation bar). Sem `WORLD_SOUND` nela, a aba caía na coluna lateral com as abas de objeto. Corrigido e instalado em `build/bin`; conferência visual pendente.
- `docs/code-map-gameengine.md` e `docs/code-map-kx-gameobject.md`: números de linha atualizados com `check_docs.py --fix` (54 erros de linhas defasadas).

## 2026-10-12 - Decimate (Collapse): opção High Quality

- Queixa: objeto simples com muita subdivisão saía "torto" e com a UV deformada. Medição (`tools/debug/cenas/medir_decimate.py`, cinco formas com superfície e UV analíticas) mostrou que a forma em si quase não desviava; o defeito era triangulação (num cubo arredondado em Ratio 0,1, 144 de 480 triângulos com ângulo abaixo de 5°) e UV (erro de até 16% da textura).
- Opção nova **High Quality** no modificador (`use_collapse_quality`, bit `MOD_DECIM_FLAG_QUALITY` no `flag` existente, sem campo novo no DNA). Modificadores novos nascem com ela ligada; arquivos salvos antes ficam com ela desligada e o resultado deles continua idêntico (conferido contra o build anterior nas cinco formas). O Decimate do modo de edição usa sempre o método novo.
- O que muda em `bmesh_decimate_collapse.c` com a opção ligada:
  - quádricos pesados pela área da face, normalizados pela área média (independente da escala da malha);
  - posição do vértice por decomposição em autovalores: só as direções bem definidas do quádrico movem o vértice a partir do centro da aresta; quinas e vincos ficam exatos e áreas planas ou cilíndricas não jogam o vértice longe;
  - plano de preservação de volume (Lindstrom-Turk) somado ao sistema;
  - custo de forma (`comprimento² / qualidade do pior triângulo`), que ordena as áreas planas e evita triângulos finos; substitui o fallback de topologia;
  - UV lida no triângulo em que o vértice cai (da mesma ilha), em vez de interpolada só ao longo da aresta; os dois lados da aresta recebem o mesmo valor quando não há costura;
  - costuras de UV: vértice de dentro da ilha só colapsa para cima do vértice da costura, vértice de costura só desliza pela costura, encontro/fim de costura e polo de UV ficam no lugar. Colapso que move costura é permitido com custo alto, para o Ratio pedido continuar alcançável;
  - no modo Symmetry a aresta espelhada passa a ser conferida contra face virada (o método antigo não confere).
- Resultado nas cinco formas, Ratio 0,5 a 0,02, novo contra antigo: erro de UV médio 0,34x e máximo 0,22x; triângulos abaixo de 5° de 358 para 113; erro de volume menor (esfera a 2%: -10,9% para -7,8%); desvio de forma médio 1,06x (o método antigo já era bom nisso). Custa mais: cerca de 3x o tempo (esfera de 199 mil triângulos para 10%: 1,9 s para 5,4 s).
- Robustez conferida: quads mantidos (Triangulate desligado), malha sem UV, 2 UVs + cor de vértice, grupo de vértices, Symmetry (0 faces viradas contra 5 do antigo), malha em escala 0,001 e 1000, `validate()` sem correções em todos.
- Play: o conversor avisa no console quando um objeto entra no jogo com Decimate ligado (é recalculado na carga; todo quadro em malha animada) e o painel do modificador mostra "Apply before playing". Textos novos em pt-BR, es e ru.
- Não medido: custo do aviso/recalculo em jogo real; aceite visual do usuário pendente.

## 2026-10-12 - Componente Python de Rigid Body Joint

- `Shift+A > Constraints > Rigid Body Joint Component` cria `scripts/rigid_body_joint_component.py` e o anexa
  ao objeto ativo. O arquivo é deliberadamente editável: em `start()` procura o alvo e chama
  `Range.constraints.createConstraint()` para Hinge, Limited Hinge/Slider 6DOF, Ball Socket ou Cone Twist.
- O mesmo botão também fica na aba **Object Constraints** quando a cena usa `BLENDER_GAME`, abaixo de
  **Add Object Constraint**.
- O painel Game Components separa Joint, Pivot and Axis e Limits, com alvo em lista de objetos da cena,
  colisão entre corpos ligados, quebra e limites lineares/angulares. O botão de recarregar do componente
  refaz a lista de alvos sem apagar a escolha que ainda exista.
- Validação: geração do arquivo compilada por Python; no editor instalado, operador criou o arquivo e registrou
  `RigidBodyJointComponent` no objeto (`RIGID_BODY_JOINT_COMPONENT_EDITOR_SMOKE: PASS`). Teste visual/físico
  no jogo real permanece necessário.

## 2026-10-12 - Object Constraints: menu compatível com Game Engine

- Com `BLENDER_GAME`, o painel **Object Constraints** mantém o menu completo herdado, mas só deixa clicável
  **Rigid Body Joint**. Esta é a única constraint de objeto que `BL_BlenderDataConversion` converte para o
  runtime Bullet; as demais aparecem esmaecidas em vez de serem editáveis e depois ignoradas ao rodar o jogo.
- Arquivos existentes permanecem intactos: se o objeto contiver uma constraint incompatível, o painel mostra
  um aviso. O menu e o comportamento dos outros motores não mudam; constraints de osso continuam separadas.
- Textos novos traduzidos para pt-BR, espanhol e russo.

## 2026-10-12 - Logic Bricks → Python: teste integrado (mini-jogo) e o que ele achou

- Cena nova `tools/create_logic_convert_scene_game.py`: mini-jogo sem entrada do jogador com os sistemas interagindo (Player em dois estados que atira e perde vida, dois pontos que criam Enemies a partir de um modelo em camada inativa com os próprios bricks, Steering, colisões, placar por mensagem, level up que toca uma ação, Track To, Near, Ray, Visibility, Camera). 40 amostras de 20 valores, lidas no fim do quadro.
- Quatro diferenças reais entre bricks e convertido apareceram e foram corrigidas no conversor (o código entrou no commit `afef97e5`):
  - **Delay ao voltar para um estado:** a engine reinicia o sensor quando ele volta a ser usado (`SCA_ISensor::RegisterToManager` chama `Init`); o convertido continuava a contagem antiga e a máquina de estados ficava trocando de estado todo quadro. Delay e Random agora zeram fora do estado.
  - **Collision com objeto de física Sensor:** o sensor da engine ignora quem é do tipo Sensor e enxerga todo o resto, com ou sem Actor (`isActor()` em `KX_ClientObjectInfo` quer dizer "não é sensor"). O convertido enxergava todo mundo.
  - **Near:** a engine usa uma esfera física que dispara ao tocar a forma do outro objeto; o convertido media até o centro. Agora soma o raio da esfera de colisão do outro (objetos dinâmicos sem Collision Bounds, ou Bounds Sphere); as outras formas continuam pelo centro.
  - **Add Object de objeto em camada ativa:** o actuator copia; `scene.addObject` recusa e o erro parava o componente inteiro. Esse controller agora fica como brick, com o motivo no TODO.
- Resultado: bricks duas vezes idênticos; bricks × Component 800 de 800; bricks × Module 800 de 800; `LEFT_AS_BRICK 0`. Regressão: F6 a F12 e Steering iguais como antes, base e F5 só com o `-0.00` de sempre; testes de geração F5/F6/F7 passam.
- Levantamento só de leitura no RolimaRacer (42 arquivos, nada salvo): 324 controllers, 272 convertem, 12 são Python, 24 estão desativados e 22 ficam como brick (12 som empacotado, 6 Filter 2D custom sem shader, 3 Sound sem som, 1 Action sem ação); nenhum erro e todo o código gerado compila. Não foi rodado em jogo.

## 2026-10-12 - Logic Bricks → Python: lacunas da auditoria fechadas e rótulos do brick Property

- Conversor, sensores: **Collision com Pulse** gera evento quando muda a quantidade de objetos colidindo (é o que `KX_CollisionSensor` de fato compara; Near e Radar não têm a opção); **Mouse Over Any com Pulse** gera evento quando o cursor passa para outro objeto; **Keyboard `log`/`target`** convertido (`logic.keyboard.text`, backspace e enter como a engine; alvo que não é texto vira texto), e o sensor de registro sem controller continua como brick ativo, porque a engine o registra à força; **Random com Delta Time** usa `tick_skip_dt` e deixou de sortear no 1º quadro.
- Conversor, **Track To**: alvo vindo de propriedade do objeto ou do World (o nome é relido a cada atualização; sem alvo a orientação fica onde estava e o objeto fixo não volta). Todo Track To passa a usar a conta exata da engine: sem pai usava `alignAxisToVect`, que com Time > 0 errava bastante (-0,04 contra -0,19 dos bricks). A orientação local inicial do pai agora é gravada na conversão, não lida no `start()`.
- Conversor, **ordem dos actuators**: dentro de um objeto eles rodam na ordem da pilha de actuators, como a engine, e não na dos controllers (dois controllers no mesmo quadro com Assign 5 e Add 1 davam 5; os bricks dão 6).
- Conversor: Assign de texto em **World Property** segue a mesma regra de expressão do Assign de objeto.
- `use_priority` dos controllers: conferido no C++ e em jogo, não muda nada dentro de um objeto para os controllers que o conversor converte (só importa para controller Python e para a ordem entre objetos). Nada a fazer.
- Brick Property: os 16 rótulos fixos do modo Runtime API / Weather Effects / World Property em `logic_window.c` passam por `IFACE_()`; o item "Edge" da neblina volumétrica virou "Edge Softness" (caía na tradução de aresta de malha). Traduções novas em pt-BR, es e ru.
- Doc da API: assinatura de `KX_Camera.getScreenRay` corrigida no `.rst` (`dist` é obrigatório e `property` tem padrão `""`).
- Validado em jogo, bricks × convertido, `LEFT_AS_BRICK 0`: `create_logic_convert_scene_f11.py` (sensores) e `create_logic_convert_scene_f12.py` (Track To, 13 rastreadores) idênticos, também no modo Module; F10 ampliada (ordem dos actuators, World de texto) 361 de 361; F7, F8, F9, F6 e Steering iguais como antes. Na F11 as colunas de Mouse Over só valem quando a janela do runtime recebe o cursor (`cursor=centro` no arquivo); com outra janela na frente saem zeradas nos dois lados.
- Registro de teclas conferido depois com teclas simuladas pelo Windows (`tools/create_logic_convert_scene_keylog.py`; a, b, c, Backspace, d, Enter, e, z, z, cada tecla segurada 100 ms): texto registrado idêntico em bricks e convertido (`xabd
ezz`) e 9 disparos do sensor All Keys nos dois, nos mesmos intervalos de quadros. Teclas enviadas enquanto o jogo ainda carrega entram no texto mas não disparam o sensor, nos dois lados; por isso o teste espera 4,5 s antes de digitar.
- Mouse Over da F11 e Mouse Look da F5 repetidos com o cursor dentro da janela: iguais (F11 345 de 345).
- Editor religado depois; o item "Edge Softness" e os rótulos traduzidos foram conferidos em background pela consulta de tradução, não na tela do Logic Editor.
- Diferenças que são da arquitetura e ficam: ordem entre objetos (bricks reordenam a lista de actuators ativos; componentes rodam na ordem dos objetos), navmesh refeito em jogo no Steering, alvo procurado por nome.

## 2026-10-12 - Logic Bricks → Python: disparo dos controllers como na engine, casos que faltavam e traduções

- **Quando o controller dispara.** O código convertido agora segue `SCA_ISensor::Activate`: cada sensor gera um evento quando muda de valor ou por pulso repetido, e o controller só reavalia e reenvia o resultado aos actuators em quadro com evento de algum sensor dele. Antes o controller disparava só na própria subida ou no pulso True Level. Consequências:
  - controller que continua positivo dispara de novo quando outro sensor dele muda (ex.: Or de duas teclas com Property Add);
  - sensor que já começa positivo sem gerar evento (Delay ou Always com Invert, controller Nand/Nor parado) não dispara no 1º quadro;
  - **Tap** vale para todos os sensores (antes só Keyboard e Mouse), inclusive combinado com pulso True Level;
  - **pulso False Level** é lido; o **Skip** conta a partir da última mudança do sensor (antes saía em 1, 2, 5, 8 em vez de 1, 4, 7) e é do sensor, não de cada controller ligado nele;
  - **Delta Time** do pulso (`use_dt` / `tick_skip_dt`) é lido; **Level** dispara o controller que acabou de entrar no estado; Joystick com All Events dispara todo quadro enquanto positivo.
- **Bricks desativados** (sensor, controller ou actuator) não entram mais no código convertido, como a engine, que nem cria esses bricks. Para converter de novo, o operador guarda na propriedade `logic_to_python_off` do objeto quais bricks ele mesmo desativou e reativa só esses antes de converter. Objeto convertido antes deste registro (todos os controllers desativados) é reativado inteiro.
- **Casos que ficavam como brick e agora convertem:** Action com **Child** (os filhos tocam a própria ação; o mapa objeto → ação é gravado no `start()`), Motion Character com **VR Gaze** (`cam.gazeDirection`) e Add Object com o objeto vindo de **propriedade** (do objeto ou do World; tenta `scene.convertObject` no Load Mode On Demand).
- Correções achadas pelas cenas novas:
  - Add Object: Linear Velocity vira `applyForce`, como `InstantAddObject` (antes `setLinearVelocity`; num corpo dinâmico dava vx 2,98 contra 0,05 dos bricks);
  - Property Assign em propriedade de **texto**: o valor é expressão, então `"abc"` grava abc, inteiro grava o texto dele e nome de propriedade copia o valor; texto sem aspas que não é propriedade fica como brick;
  - Steering: retomada depois do Self Terminate, orientação inicial do pai usada pelo Facing e corpo com dinâmica suspensa. `acceleration` e `turn_speed` só são usados pela engine com simulação de obstáculos, que o conversor já recusa;
  - Action: repete as recusas de `BL_Action::Play` (camada ocupada por prioridade maior ou pela mesma ação); sensor Armature com Invert e constraint inexistente; Game Save/Load Config com campos vazios usa o padrão da engine.
- Traduções (pt-BR, es, ru) dos rótulos e dicas do brick Weather Effects: 73 do Fog/Clouds - Volumetric e 53 mais antigos (chuva, respingos, aura, raio, terremoto). Cinco rótulos fixos de `logic_window.c` estão no dicionário mas seguem em inglês até ganharem `IFACE_()` no C; o rótulo "Edge" da neblina cai na tradução de aresta de malha.
- Testes de geração: `test_logic_convert_f5_codegen.py` e `_f6_` estavam quebrados desde a F7 (faltava `render` no módulo falso e `delay_time` no sensor); corrigidos, e os bricks falsos ganharam os padrões das flags comuns.
- Validado em jogo, bricks × convertido (Component), `LEFT_AS_BRICK 0` em todas:
  - `create_logic_convert_scene_f8.py` (Child, VR Gaze, Add Object de propriedade): 281 de 281; um valor de ação de filho oscila de uma rodada para outra até entre duas rodadas de bricks;
  - `create_logic_convert_scene_f9.py` (Action com Blendin, camadas e conflito de prioridade; sensor Armature nos 5 testes com IK; Save/Load Config; Screenshot; Filter 2D): 1155 de 1155. Do Screenshot e do Motion Blur só se confere que rodam e que o arquivo é criado;
  - `create_logic_convert_scene_f10.py` (regra de disparo acima, bricks desativados, Assign de texto): 301 de 301, também no modo Module e convertendo duas vezes seguidas (`twice`);
  - `create_logic_convert_scene_steering.py` (22 objetos): 1101 de 1101;
  - regressão: F7 241 de 241, F6 igual, base e F5 iguais a menos de um `-0.00` contra `0.00` que já existia. O Mouse Look da F5 depende do mouse real e não é comparável com o mouse em uso.
- Lacunas conhecidas (auditoria das propriedades de todos os bricks): `use_pulse` do Collision e do Mouse Over (re-disparo ao trocar de objeto), Track To com alvo vindo de propriedade, `log`/`target` do sensor Keyboard, `use_priority` dos controllers, Random com Delta Time, navmesh refeito em jogo no Steering.

## 2026-10-12 - Logic Bricks → Python: bricks que faltavam e Weather Effects volumétrico

- Conversor (`bl_operators/logic_to_python.py`) passa a converter: atuador **Action** (Play, Ping Pong, Flipper, Loop Stop, Loop End, Property; mesmo fluxo de `BL_ActionActuator::Update` por cima de `playAction`), sensor e atuador **Armature**, **Filter 2D**, **Vibration**, Motion **Servo Control**, **Character Motion** e **Set Position**, Edit Object **Change Color**, Game **Save/Load Config** e **Screenshot**, Property **Level** e **Runtime API** (sensor e atuador), e **Mouse Over** com material, x-ray e máscara.
- Correções no conversor: Delay em segundos usava o campo de frames (`delay` em vez de `delay_time`); Mouse Over nunca convertia (`use_material` do sensor Mouse é enum, sempre verdadeiro); Motion Loc/Rot agora escalam por `60 * deltaTime` como a engine; Linear/Angular Velocity com Damping fazem a rampa da engine.
- Continuam como brick: Action com Child (a ação de cada filho não é exposta em Python), Motion Character com VR Gaze, Add Object com objeto vindo de propriedade.
- Brick Property > Weather Effects: categorias novas **Fog - Volumetric** (`vfog_effect`) e **Clouds - Volumetric** (`vcloud_effect`), e Sky Layers e cor das nuvens em Clouds. Valores novos de `ACT_RUNTIME_PROP_WEATHER_*` (50 a 91), sem renumerar os antigos.
- Correção: efeito Float de Weather Effects com valor exatamente 0 ou 1 gravava 0 (o texto era lido como bool).
- Correção: o campo Target do sensor Property (Runtime API) não aceitava objeto (faltava `PROP_EDITABLE`).
- API Python nova para o conversor: `KX_Camera.getScreenRay(x, y, dist, property="", xray=False, mask=0xFFFF)`, `filterManager.addFilter(index, type, fragmentProgram="", owner=None, mipmap=False)` (aceita `RAS_2DFILTER_OUTLINE`; `owner` liga as game properties aos uniforms) e `filterManager.setBuiltinFilterEnabled(type, enabled=True)`.
- Validado em background: 57 controllers com todos os bricks novos (inclusive ligados de outro objeto) convertem e o código gerado compila (`tools/test_logic_convert_f7_codegen.py`).
- O componente gerado chama `self.update()` no fim do `start()`: a engine roda o `start()` no 1º quadro e o `update()` só a partir do 2º, e os bricks já agem no 1º. Sem isso o convertido ficava um quadro atrasado.
- Validado em jogo com `tools/create_logic_convert_scene_f7.py` (10 amostras de 24 valores, bricks × convertido, `LEFT_AS_BRICK 0`): no modo Component os 240 valores batem no mesmo quadro, com a ação em loop de 1-40 e de 1-38,5. Nos modos Module/Script também batem os 240 quando a amostra é tirada no fim do quadro (argumento `post`, que lê no `post_draw`); os 204 de 240 medidos antes eram artefato da medição, porque o Checker é um controller Python e lia o quadro pela metade. A diferença real desses modos é só de ordem dentro do quadro: outro controller Python que leia o objeto no mesmo quadro vê a mudança um quadro antes do que veria com bricks. As cenas antigas (`create_logic_convert_scene.py`, `_f5`, `_f6`) continuam com CHECK idêntico. Não cobertos em jogo: Vibration (sem joystick), Screenshot, Load Config, Motion Blur e sensor Armature por erro de IK.

## 2026-10-12 - Bindings Python: partículas GPU, Explosive e clima

- `KX_ParticleSystem`: `blendMode`, `billboardMode`, `emissionMode` (strings), `useBackfaceCulling`, `useDebugUi`, `useVortex`, `vortexHeight`, `vortexRadiusTop`, `vortexRotationSpeed`.
- `KX_GameObject` (painel Explosive): `explosionRadius`, `explosionForce`, `upBias`, `useOcclusion`, `explosionEffect`, `effectLife`, `useParticleExplosion`, `particleSize`, `particleStyle`, `fireColor`, `smokeColor`, `sparkColor`, `fireAmount`, `smokeAmount`, `sparkAmount`, `smokeDuration`, `blastSpeed`, `useGroundMark`, `useMarkNearby`, `groundMark`, `markSize`, `markLife`. Documentados no RST.
- `KX_WorldInfo.setWeather/getWeather`: Sky Layers, Volumetric Clouds (`vcloud_*`), `cloud_detail`, `cloud_color_r/g/b` e o restante do Fog - Volumetric (`vfog_use_*`, `vfog_quality`, `vfog_max_lights`, `vfog_anisotropy`, `vfog_edge`, `vfog_noise_scale`, `vfog_shaft_intensity`, `vfog_morning_boost`, `vfog_wind_direction`).
- Sem binding de propósito: curvas de tamanho/cor, `emit_from`, `particle_look`, `collision_ground_object`, `use_burst_on_start`, `use_fragment_shader` (resolvidos na conversão da cena; `fragmentShaderPath` já liga/desliga o shader) e `vfog_resolution` (buffers criados no load).
- Teste: `tools/debug/cenas/criar_cena_teste_bindings_fx.py` (71 verificações, `BINDINGS_LOG`).

## 2026-10-12 - Explosive: estilos, Ground Mark e fumaça mais longa

- Particle Explosion ganha o tamanho Tiny, os estilos Fire/Electric/Concrete/Water e cores, quantidades, Smoke Duration e Blast Speed editáveis.
- **Ground Mark**: projeta o material do objeto Mark no chão estático sob a explosão. Usa a mesma projeção do Impact Decal (`KX_DestructionManager::ProjectDecal`). O botão **New** cria a marca do estilo na camada 20: queimado, queimadura elétrica, poeira ou mancha molhada. Size e Life são editáveis.
- **Mark Nearby Objects** (opção do Ground Mark): marca menor (metade) no lado virado para a explosão dos objetos com malha no alcance da marca, até 12, os mais perto primeiro; segue o objeto (parented) e as amassadas se ele tiver Deformation.
- A fumaça final dura mais: Fire 9 s, Electric 6 s, Concrete 10 s (antes 4,5/2,5/6). A névoa da água continua curta.
- Cena: `tools/debug/cenas/criar_cena_explosao_tamanhos.py --marca`.

## 2026-10-12 - Explosão de partículas: modo Burst, Drag, partículas suaves e Explosive > Particle Explosion

- GPU particles ganharam `emission_mode` (Continuous/Burst). No Burst o lote inteiro nasce de uma vez
  e fica morto até a próxima rajada: `use_burst_on_start`, `burst_interval` (0 = só no início ou por
  Python) e `particles.burst()`. Na rajada, a velocidade de cada partícula varia de 30 a 100% para encher
  a esfera. Novo `drag` (perda de velocidade por segundo, `exp(-drag*dt)`). Python: `burstMode`,
  `burstInterval`, `drag` e `obj.particlesMix` (segundo emissor).
- Correção: objetos adicionados em jogo (Add Object / Effect do Explosive) não recriavam o emissor Mix.
- Partículas suaves: o `main` de cada look (built-in ou custom) é embrulhado e o alpha some perto da
  geometria, usando a mesma cópia de profundidade da Depth Transparency (blit uma vez por câmera
  quando há emissores). Tira o corte reto onde os sprites cruzam o chão.
- Look Smoke: a máscara zera antes da borda do quad (sprites grandes mostravam canto reto).
- Physics > Explosive > **Particle Explosion** com **Explosion Size** (Small/Medium/Large/Huge, escala
  0.5/1/2/3.5): bola de fogo + fumaça + estilhaços nativos no ponto da detonação, sem objeto Effect
  (`KX_Scene::SpawnParticleExplosion`). Arquivos antigos: flag desligada.
- Cenas: `tools/debug/cenas/criar_cena_explosao_particulas.py` (rajada repetida ou `--explosivo` com
  Effect) e `criar_cena_explosao_tamanhos.py` (os 4 tamanhos). Conferido por capturas no Runtime.

## 2026-10-11 - Presets nativos de constraints e leitura do tutorial Blender 2.69

- `Shift+A > Constraints` agora oferece Hinge, Limited Hinge (6DOF), Slider (6DOF), Ball Socket e Cone
  Twist (6DOF). Cada preset anexa da biblioteca distribuída `demos/Physics/constraintsTutorial.range`
  o conjunto original do tutorial, centraliza-o no cursor 3D e preserva o `RIGID_BODY_JOINT`, alvo,
  limites e forma visual. Cada conjunto inclui os dois corpos físicos e os dois filhos `NO_COLLISION` que
  formam o acabamento central. A cena muda automaticamente para `BLENDER_GAME`.
- Todo preset recebe dois materiais explícitos: `Constraint Anchor - Magenta` na âncora e
  `Constraint Body - Cyan` no corpo móvel.
- O arquivo externo `constraintsTutorial.blend` (Blender 2.69) foi aberto sem gravação: 1 cena, 28 objetos
  e cinco joints de objeto lidos — Hinge, Ball e três Generic 6DOF. O conversor atual já suporta todos
  esses tipos. O script histórico `snap` só usa `Rasterizer` e não participa da física.
- Validação pela instalação real em `build/bin`: os cinco operadores terminaram com `FINISHED`, anexaram
  20 objetos (10 corpos + 10 peças de acabamento), cinco joints com alvos válidos, aplicaram os dois
  materiais e salvaram a cena já em `BLENDER_GAME` (`INSTALLED_FINISH_TEST: PASS`). A cena gerada rodou
  no `AnastacioRuntime` por 20 frames e encontrou os cinco donos de constraint. Não há alteração C++ que
  exija relink.

## 2026-10-11 - Qualidade de Clouds e Sky Layers (Low/Medium/High) e rótulos "Clouds - tipo"

- Painel World > Weather: os três tipos de nuvem passam a se chamar "Clouds - Procedural", "Clouds -
  Volumetric" e "Clouds - Sky Layers" (traduzidos em pt/es/ru em `translations_labels.py`).
- Novos campos no DNA do World (depois de `vcloud_pad`): `cloud_detail` e `sky_layer_detail` (oitavas do
  ruído, 1-8) e `sky_layer_relief` (0 desliga o relevo e pula uma passada de ruído). `cloud_detail == 0` /
  `sky_layer_detail == 0` é a sentinela de arquivo antigo em `direct_link_world` → Medium (5 oitavas,
  relevo 1), que é exatamente o visual de antes. As FBMs com Detail são normalizadas para a faixa de 5
  oitavas, então a cobertura não muda com o Detail.
- Botões Low/Medium/High (`world.cloud_quality_preset`, em `custom_pt_world.py`) só preenchem esses
  valores, que continuam editáveis; o botão que bate com os valores atuais fica pressionado. Clouds:
  Detail 3/5/7. Sky Layers: Detail 3/5/7, Relief 0/1/1.
- Chegam ao shader pelo uniform `clouds_quality` (3D View, `gpu_compositing.c`) e `ge_CloudsQuality`
  (jogo, `RAS_2DFilter` / `KX_Scene` / `KX_RenderPipeline`). A FBM da Volumetric continua com 5 oitavas.

## 2026-10-11 - Volumetric Clouds acendia o Céu em Camadas junto

- Os três tipos de nuvem (Clouds, Sky Layers, Volumetric Clouds) são opções separadas e compartilham uma
  máscara de bits (1, 2, 4). O teste das Sky Layers era `mask > 1.5`, escrito quando só existiam os bits
  1 e 2; com a Volumetric (4) ligada sozinha, as Sky Layers também eram desenhadas (se a cobertura
  delas fosse > 0). Agora testa só o bit 2, `mod(floor(mask / 2.0), 2.0) > 0.5`, no jogo
  (`RAS_Clouds2DFilter.glsl`) e na 3D View (`gpu_shader_fx_clouds_frag.glsl`).
- `tools/debug/cenas/criar_cena_valida_ceu.py`: modo `layers` (Clouds + Sky Layers em cores distintas,
  tecla 2 alterna Clouds) e modo `vclouds` (só Volumetric, com as outras desligadas mas com cobertura,
  para pegar a regressão). A tecla 2 passa `bool` para `setWeather("clouds", ...)`: flags de clima
  recusam `0.0`/`1.0`.

## 2026-10-11 - Chuva Volumetric sumia na 3D View (precisão do tempo)

- Os riscos do estilo Volumetric rolavam `time * speed * 500` no shader. Na 3D View `time` é o relógio
  do Windows (tempo desde que o PC ligou, `fmod` 10000 s): com algumas horas de uptime e Fall Speed
  alto o produto passava de 2^24, o `fract()` do risco ficava sempre 0 e a chuva não aparecia (o
  Classic já fazia wrap com `mod 4096` e seguia funcionando). No jogo o mesmo acontecia após alguns
  minutos de Play.
- A fase de queda agora é calculada na CPU em double com wrap em 20480 e entra como uniform próprio:
  `rain_fall_phase` (`gpu_compositing.c` → `gpu_shader_fx_rain_frag.glsl`) e `ge_RainFallPhase`
  (`KX_RenderPipeline.cpp` → `RAS_2DFilter` → `RAS_Rain2DFilter.glsl`). Aparência inalterada; uma
  troca de padrão a cada ~41 s / Fall Speed no wrap, imperceptível com a queda rápida.

## 2026-10-11 - Aba Texture: ícone do mundo só com o mundo selecionado e slots num painel recolhível

- `ED_texture_context_check_world` (`buttons_texture.c`) passou a exigir que não haja objeto ativo.
  Clicar no World no Outliner limpa o objeto ativo, então o ícone do mundo só aparece nesse caso e o
  contexto de textura não fica preso em World depois de visitar a aba World com um objeto ativo.
- `properties_texture.py`: o painel sem cabeçalho `TEXTURE_PT_context_texture` ficou só com os botões
  de contexto (agora com rótulo: Material, World, Lamp, Particles, Line Style, Other, definidos em
  `rna_space.c`); lista de slots, nome e tipo foram para o novo painel recolhível
  `TEXTURE_PT_texture_slots` ("Texture"), com o conteúdo numa caixa. O painel de botões mantém o
  idname antigo de propósito: o arquivo salva a ordem dos painéis por idname e um idname novo sem
  painel desenhado antes dele vai para o fim da região (`UI_panel_begin`). O addon Cycles exclui os
  dois da lista de painéis compartilhados.

## 2026-10-11 - Avisos do `--debug`: feedback loop no 1º quadro e memória não liberada ao sair

Investigação do que o editor imprimia com `--debug --debug-gpu` depois de três Plays na cena de
startup: 3 avisos `Feedback loop warning` e 25 blocos não liberados (66 KB). Cinco causas, todas
corrigidas; depois delas o editor (com 3 Plays e sem Play) e o runtime saem com zero blocos e sem o
aviso.

- **Feedback loop (1 por Play).** `RAS_2DFilterManager::RenderFilters` escolhe o off screen de
  destino sem deixar o filtro desenhar no dono da profundidade que ele lê, mas `UsesDepthTexture()`
  só responde certo depois do primeiro `Initialize()` do filtro, que acontecia dentro do `Render`.
  No primeiro quadro o filtro de nuvens (`FILTERPASS_CLOUDS`) era tratado como se não lesse
  profundidade e, com multisample, desenhava em `FILTER0` lendo a profundidade de `FILTER0`. Agora o
  gerenciador chama `Initialize()` antes de decidir. No desktop era um quadro inofensivo; no WebGL
  esse desenho é rejeitado.
- **`GPUNodeLink` (2 por material por Play).** Em `gpu_material.c` o link da cor do horizonte era
  criado antes de saber se o céu é atmosférico; `env_sky_atmospheric` não o consome e link sem nó
  nunca é liberado. `hor`/`zen`/`nad` passaram a ser criados só no ramo `env_sky`, nos dois lugares
  (material clássico e ambiente dos shader nodes).
- **Programa preso no cache de shaders.** Em `GPU_generate_pass`, um acerto do cache durante o
  prefetch (`9f440a1c`) caía no ramo de compilar: a referência recém-adquirida era perdida, o
  programa nunca mais chegava a zero usuários e ainda era mandado compilar de novo. Acontecia a
  partir do 2º Play no editor. Agora a referência é devolvida e nada é enviado.
- **`vsm_store_instancing`** faltava em `GPU_shader_free_builtin_shaders` (shader e interface).
- **Shaders próprios da viewport** (grade do chão em `view3d_draw.c` e raio da chuva em
  `view3d_rain.c`) nunca eram liberados: novo `ED_view3d_shaders_free()`, chamado no `WM_exit`
  antes do `GPU_exit()`.

**`-d memory` do runtime consertado.** A troca para o alocador com checagem acontecia no meio da
leitura dos argumentos, depois de `init_nodesystem()`; na saída o `free_nodesystem()` abortava com
`Memoryblock free: pointer not in memlist` e o relatório de blocos nunca aparecia. A troca agora é
feita no começo do `main`.

**Ferramentas:** `tools/debug/cenas/criar_cena_startup_autosair.py` (cena de startup que encerra o
jogo sozinha após ~3 s) e `tools/debug/editor_auto_play.py` (aperta Play N vezes dentro do editor e
fecha), para repetir esta checagem sem ninguém apertar P.

**Validação:** editor com 3 Plays e sem Play, runtime com `-d memory` na cena de startup, e runtime
com `-d gpu` nas cenas `valida_materiais` e `vclouds_luz`, sem erro de shader nem crash. Não
investigados: `Internal error, builtin font not loaded` nas placas de texto 3D do runtime e uma
linha `AVG` do profiler com tempo negativo entre um Play e outro no editor.

## 2026-10-11 - Volumetric Clouds: luz com borda prateada mais fina e lado iluminado branco

Ajuste do modelo de luz em `RAS_Clouds2DFilter.glsl` (jogo) e no espelho da viewport
`gpu_shader_fx_clouds_frag.glsl`. O lobo de silver lining em `cloudPhase` ficou mais estreito e
mais forte (Henyey-Greenstein `g` 0.99 → 0.996, ganho 2 → 4), para dar a borda fina e brilhante em
volta do sol em vez de um brilho largo. No acúmulo do raymarch a cor deixou de ser só a cor base
escalada: a parte na sombra usa um ambiente frio (`cloudColor * vec3(0.72, 0.8, 0.95)`) e a parte
iluminada mistura a cor base com branco conforme `lit`. Cenas de teste em `tools/debug/cenas/`:
`criar_cena_vclouds_luz.py` (4 variantes no mesmo `.range`, alternadas por Scene Actuator),
`inspecionar_vclouds_luz.py`, `criar_cena_vclouds_debug1.py`, `criar_cena_valida_ceu.py` e
`criar_cena_valida_materiais.py`.

**Validação:** o filtro compila sem erro e a cena `vclouds_luz` roda a 60 fps no
`AnastacioRuntime.exe` trocando entre as 4 variantes. Aceite visual do usuário pendente. O log do
runtime mostra `Internal error, builtin font not loaded` a cada cena (placas de texto 3D), não
investigado.

**Incidente de build do mesmo dia:** o editor fechava ao apertar P e o runtime caía na abertura
com `0xc0000409` (estouro de pilha no construtor de `RAS_2DFilterManager`). Não era bug de código:
depois de um build completo de `main` feito sem `VSLANG=1033` (2713 objetos com `#deps 0` em
`ninja -t deps`), um checkout para outra branch trocou 17 headers (`RAS_2DFilterData.h`,
`DNA_material_types.h` etc.) e o build incremental recompilou só 108 arquivos. Resolvido com
`ninja -t clean` + build completo em `main` com `VSLANG=1033`.

## 2026-10-11 - Volumetric Clouds (3º modo em World > Weather): raymarch real + 2 bugs legados corrigidos

Novo modo "Volumetric Clouds" em World > Weather, aditivo aos dois já existentes (Clouds e Sky
Layers, intocados). Raymarch volumétrico real num `RAS_2DFilter` (`RAS_Clouds2DFilter.glsl`,
mesma cadeia de post-process dos outros dois modos, agora um `cloud_mask` de 3 bits): duas fases
(coarse empty-space skip + detail com acumulação de luz Beer-Lambert), self-shadow via
mini-raymarch em direção ao sol (`cloudLightMarch`), phase function Henyey-Greenstein dual-lobe
para silver lining, sombra aproximada no terreno (`cloudTerrainShadow`, reusa o mesmo campo de
densidade do ponto de vista do sol, sem exigir cascade shadow map), disco/glow de sol desenhado
no próprio filtro (`sunAngle`/falloff gaussiano, tolerante a desalinhamento de câmera). Presets de
qualidade Low/Medium/High (24/12, 48/24, 64/48 passos). DNA/RNA novos em `DNA_world_types.h` e
`rna_world.c` (`vcloud_*`, flag `WO_VCLOUDS_ENABLE`), painel em `custom_pt_world.py` espelhando
Sky Layers. Gerador de cena de teste reutilizável em `tools/debug/cenas/criar_cena_vclouds.py`.

**Bug crítico corrigido:** o pass `RAS_2DFilter`/`FILTERPASS_CLOUDS` para todo o sistema de nuvens
(Clouds + Sky Layers + Volumetric) só é criado quando `filters.useClouds` é verdadeiro
(`KX_Scene.cpp`), e esse booleano ignorava a flag `WO_VCLOUDS_ENABLE` — com Volumetric Clouds
ligado sozinho (sem Clouds nem Sky Layers), o filtro inteiro nunca era instanciado e nada
aparecia. Corrigido somando `world->vcloud_flag & WO_VCLOUDS_ENABLE` à condição de criação e
populando os campos `filters.vcloud_*` nesse mesmo bloco.

**Bug legado separado corrigido (céu de fundo preto):** achado ao testar a cena de exemplo. Em
`gpu_material_old_world()` (`gpu_material.c`), quando a cena não tem `Sun` lamp vinculado, a cor
do sol de fallback usada pelo céu atmosférico (`do_sky_atmospheric`, que multiplica o céu inteiro
por essa cor) estava fixada em preto — trocada para branco. Achado colateral de tipo também
corrigido: a mistura horizonte↔zênite usava `node_mix_shader` (espera `vec4` com alpha) em cores
`vec3` puras (`set_rgb`), lendo alpha de lixo; nova função `mix_rgb3` (vec3→vec3) em
`gpu_shader_material.glsl` substitui as duas ocorrências. Também documentado: setar
`world.use_sky_blend` direto por script (sem passar pelo enum real `world.sky_type`) deixa bits
antigos Real/Atmospheric ligados e cai nesse caminho por engano — `criar_cena_vclouds.py` agora
usa `world.sky_type = 'GRADIENT'`.

**Validação:** bug crítico e bug do céu confirmados corrigidos via captura automática
(`bge.render.makeScreenshot()` + leitura do PNG, sem depender de print manual) e visualmente pelo
usuário. Composição com os 3 modos de nuvem simultâneos (`--all-modes` no gerador de cena) sem
regressão. FPS por preset Low/Medium/High não mostrou diferença mensurável na máquina de
desenvolvimento (GPU não é o gargalo nessa cena de teste — 93% do frame em espera de vsync mesmo
no preset High); validar o critério original (Low não cai >15-20% numa iGPU fraca) exige rodar em
hardware de referência real, não feito nesta sessão.

## 2026-10-11 - Planar Reflection: crash no runtime e espelho preto corrigidos

- **Crash no runtime (commit `9630e952`)**: a entrada abaixo dizia que o `AnastacioRuntime.exe` "não terminou
  por falta de display/GPU". Estava errado: o ambiente tem GPU e o runtime caía com SIGSEGV em
  `gpu_node_input_link` ← `GPU_stack_link` ← `node_shader_gpu_planar_reflection` (backtrace no
  `%TEMP%\<cena>.crash.txt` que o próprio engine grava). Causa: `node_exec_socket_use_stack()`
  (`nodes/intern/node_exec.c`) só dava slot de pilha a FLOAT/VECTOR/RGBA/SHADER. Os sockets `Enable`
  (BOOLEAN) e `Resolution` (INT) ficavam sem `bNodeStack`, viravam `GPU_NONE` e encerravam cedo a contagem de
  entradas do `GPU_stack_link`, que então lia os parâmetros restantes de um `va_list` sem argumentos. Agora
  BOOLEAN e INT ganham slot e são lidos como escalar (`node_socket_get_boolean_as_float`/`_int_as_float` em
  `node_util.c`; `nodestack_get_vec`/`node_gpu_stack_from_data` em `node_shader_util.c` os tratam como FLOAT).
  Foi o primeiro nó a levar um socket BOOLEAN/INT ao codegen de GPU (os `Enable` de Bloom/SSR de World são
  lidos direto em `KX_Scene.cpp`).
- **Espelho preto**: a captura e a projeção da UV estavam certas. Eram duas coisas:
  1. A cena de teste ligava `Color` no Base Color de um Principled, que ilumina o reflexo de novo com as luzes
     da cena. Espelho puro é `Color` → shader **Emission** → Surface (o Emission existe e funciona no jogo).
  2. A captura é desenhada com os materiais dos próprios objetos refletidos, que já terminam no Color
     Management da cena (`gpu_material_link_display_transform`); o material do espelho aplicava de novo.
     `node_planar_reflection` agora desfaz essa codificação (`game_view_untransform`, inversa de
     `game_view_transform`, com exposure/gamma/contraste enviados em `unfplanarview` por
     `GPU_material_bind_planar`) e devolve cor linear com alpha 1. Com Color Management desligado nada é
     desfeito. A tabela de contraste do Filmic saiu para `gpu_view_transform_contrast()`, usada pelos dois
     lados; o shading dos materiais existentes não muda.
- Conferido por pixel em `criar_cena_planar_reflection.py` (1280x720): fundo direto e fundo no espelho
  `63,63,80` nos dois; frente do cubo `184,93,68` direta e `184,94,70` refletida. Cena combinada
  `criar_cena_tudo_junto.py` (Billboard, Strands, Fur com e sem direção, Explode, espelho): 65 frames, exit 0.
- **Não conferido**: Filmic e exposure/gamma diferentes do padrão (só Standard foi testado); o Billboard, que
  nos screenshots fica atrás do painel de profile. O Strands gera poucos fios num plano de 2 triângulos
  (a densidade é por triângulo): para parecer grama a malha precisa ser subdividida.
- Merge do `main` (Céu em Camadas + SSGI nativo) nesta branch: dois conflitos aditivos
  (`node_shader_output_material.c`, includes de `KX_Scene.cpp`). O build incremental depois do merge crashava
  em qualquer cena (`GPU_material_free` ← `ED_render_id_flush_update`): o Céu em Camadas acrescenta campos a
  `World` antes de `gpumaterial` e o Ninja deste build não rastreia headers, então `render_update.c.obj`
  ficou com o layout antigo. Rebuild limpo resolveu; não era bug do SSGI. Regra de
  [build-notes.md](build-notes.md): depois de mudar `DNA_*.h`, inclusive por merge, `ninja -t clean`.

## 2026-10-11 - Reflexo planar dedicado: implementado (compilador de material aberto, com supervisão)

- Sessão seguinte à investigação abaixo ("Reflexo planar dedicado: investigado, não implementado"), mesmo
  dia: o usuário autorizou explicitamente abrir o compilador de material para fazer o nó de verdade. Nó
  novo `ShaderNodePlanarReflection` (`SH_NODE_PLANAR_REFLECTION`, categoria **Fragment** no Add menu do
  Shader Editor): `Enable` (bool, padrão False) + `Resolution` (int 16–2048, padrão 512) + `Clip End`
  (float, padrão 100) → saída `Color` (RGBA).
- Associação objeto→espelho: o nó reflete pelo plano local do próprio objeto (XY local, normal +Z, mesma
  convenção de `KX_TextureRenderer`/`KX_PlanarMap`) — não por um socket de objeto separado. Em
  `BL_BlenderDataConversion.cpp`, depois do scan de probes de cubemap, cada objeto tem seus materiais
  varridos (nível superior da árvore de nós, sem recursão em grupos); se o nó existe com `Enable` ligado,
  cria/reaproveita um `KX_PlanarReflector` via `KX_TextureRendererManager::AddPlanarReflector()`.
- Nova classe `KX_PlanarReflector` (`source/source/gameengine/Ketsji/KX_PlanarReflector.h`/`.cpp`),
  subclasse de `KX_PlanarMap` — mesma relação que `KX_LightProbe` tem com `KX_CubeMap`: sintetiza um
  `EnvMap` estático pra reusar o construtor de `KX_PlanarMap` sem slot de textura legado, e é dono de um
  `GPUTexture*` 2D próprio (`GPU_texture_create_2D`), criado sob demanda em `SetupCamera()`.
- Hook novo em `KX_TextureRenderer`/`KX_TextureRendererManager`: `SetFrameViewProjection(view, projection)`
  — virtual no-op por padrão (zero custo/risco para cubemap/probe existentes), chamado por
  `RenderRenderer()` logo depois de montar `view`/`projection` de cada face; `KX_PlanarReflector` o
  sobrescreve pra cachear `projection * view` da câmera espelhada daquele frame, usada depois pelo GLSL
  pra projetar a UV de tela.
- GPU codegen (`gpu_material.c`/`GPU_material.h`): `GPU_material_planar_reflection(mat)` marca a flag
  `use_planar_reflection` quando o nó existe no material (chamada em `node_shader_gpu_planar_reflection`,
  `node_shader_stage_nodes.c`); `GPU_material_bind_planar(mat, tex, viewproj)` faz o bind por objeto, mesmo
  padrão de `GPU_material_bind_probe` (unidade de textura própria, `unfplanarenabled` zerado quando não há
  `KX_PlanarReflector` pra aquele objeto). GLSL novo `node_planar_reflection` em `gpu_shader_material.glsl`:
  projeta a posição do fragmento (view→mundo via `GPU_INVERSE_VIEW_MATRIX`, mesmo builtin do `node_billboard`)
  pela `unfplanarviewproj` cacheada, divide por `w`, remapeia pra `[0,1]` e amostra `unfplanartex`.
- Binding em `BL_BlenderShader.cpp::Update()`, no mesmo bloco dos probes: se o material usa o nó, resolve
  o `KX_GameObject` do `RAS_MeshUser` (mesmo padrão de `BL_Shader::Update()`), busca o
  `KX_PlanarReflector` desse objeto via `FindPlanarReflector()` e chama `GPU_material_bind_planar()`. Nada
  disso roda pra materiais sem o nó (flag checada primeiro) nem toca o binding de probes/SSR existente.
- Build: `ninja RangeEngine` (via `vcvars64.bat`, skill `build-anastacio`) no worktree
  `D:\AnastacioEngine-shadernodes`. 1ª tentativa falhou no link (`LNK2019`, `KX_PlanarReflector.cpp`/`.h`
  esquecidos no `CMakeLists.txt` de `source/gameengine/Ketsji`); corrigido e `cmake . && ninja RangeEngine`
  gerou `AnastacioEngine.exe`/`AnastacioRuntime.exe` limpos (sem warning novo).
- Testado: `tools/debug/cenas/criar_cena_planar_reflection.py` via `AnastacioEngine.exe -b
  --factory-startup --python ... --` confirma `ShaderNodePlanarReflection` em `bpy.types` com os três
  sockets de entrada e a saída `Color`, e salva um `.range` com o nó ligado ao Base Color de um Principled.
  **Não confirmado**: `AnastacioRuntime.exe -w <W> <H> <scene.range>` não terminou dentro do tempo de
  espera neste ambiente (mesma limitação de display/GPU já documentada pro teste de Bloom/SSR) — nem a
  sobrevivência no runtime nem o reflexo aparecendo corretamente na tela foram confirmados visualmente.
  Depende do usuário testar com GPU/display real.
- Detalhe completo em
  [shader-nodes.md#reflexo-planar-planar-reflection](shader-nodes.md#reflexo-planar-planar-reflection).

## 2026-10-11 - Reflexo planar dedicado: investigado, não implementado

- Próximo item da fila de shader-nodes: um nó de material `ShaderNodePlanarReflection` para o `KX_PlanarMap`
  já existente (espelho/água real). Esta entrada é só a investigação e a decisão de escopo — nenhum código
  de engine foi alterado.
- Confirmado: `KX_PlanarMap` (`source/source/gameengine/Ketsji/KX_PlanarMap.h`/`.cpp`) já é uma câmera
  espelhada completa e funcional — reflete posição/orientação da câmera da cena pelo plano do objeto
  espelho, recorta com near-plane oblíquo (sem `glClipPlane` fixo), inverte front-face na reflexão e
  cacheia a projeção por câmera. Hoje é ligada só pelo sistema legado de Environment Map de slot de
  textura (`EnvMap`/`MTex`, `ENVMAP_REFLECTION`, `stype == ENV_REALT`), lido em
  `BL_BlenderDataConversion.cpp` (~linha 3715-3745) — fora do Shader Editor novo (`bNodeTree` de material).
- Comparado com o padrão usado em Bloom/SSR (nós de World sem GPU codegen, só lidos na conversão de cena em
  `KX_Scene.cpp`, ver entrada de 2026-10-11 "Bloom e SSR pelo World node graph"): esse padrão funciona pra
  Bloom/SSR porque os dois já são filtros de tela cheia automáticos; o nó só liga um interruptor que já
  existe. Reflexo planar não tem interruptor automático equivalente — produz uma textura por objeto que
  precisa ser amostrada por um material para aparecer.
- Também comparado com o reflexo de probes de cubemap que já funciona em qualquer material PBR com nós
  (fase 4, `KX_LightProbe` + `KX_TextureRendererManager::FindProbe` + `GPU_material_bind_probe`/
  `GPU_material_bind_probe2` em `BL_BlenderShader.cpp`): esse caminho é automático por posição do
  fragmento, sem nó nenhum no material, mas é cubemap (direção 3D). Reflexo planar precisaria de um
  binding por objeto/material equivalente (`sampler2D` + matriz view-projection da câmera espelhada,
  projetando a UV no fragment shader) — não existe hoje, e criar isso é trabalho novo em
  `gpu_material.c`/`GPU_material.h`/`BL_BlenderShader.cpp` (o compilador de nós e o binding de uniforms do
  material), não uma leitura de socket na conversão de cena.
- Alternativa "config only" (nó sem saída `Color`, só Enable/Clip Start/Clip End/Resolution, que criasse o
  `EnvMap`/`MTex` legado por baixo dos panos na conversão) foi descartada: não há confirmação de que
  material novo baseado em nós (Shader Editor, Principled) amostre esse slot legado hoje, então o nó
  arriscava não aparecer em tela pra quem usa o Shader Editor — escondendo a mesma incerteza em vez de
  resolvê-la.
- Decisão: parar e documentar em vez de implementar um nó que arrisca ser enfeite, ou abrir o compilador de
  material sem supervisão. Ver
  [shader-nodes.md#reflexo-planar-por-que-não-virou-nó-ainda](shader-nodes.md#reflexo-planar-por-que-não-virou-nó-ainda)
  e a entrada correspondente em `docs/roadmap.md`. Pendente: decisão do usuário sobre abrir esse codegen
  novo (com supervisão) ou manter reflexo planar fora do Shader Editor por ora.

## 2026-10-11 - Fur Shells: direção do pelo configurável

- Pendência do backlog de shader-nodes (ver [shader-nodes.md](shader-nodes.md)): o nó Fur Shells só inflava a
  malha ao longo da normal, sem jeito de controlar a direção do "pelo" (vento, direção custom).
- Dois sockets novos no nó Fur Shells, **depois** dos existentes (Length/Layers/Density/Vector) pra não quebrar
  link salvo em `.range` antigo: **Direction** (vetor, padrão `(0,0,0)`) e **Direction Strength** (fator 0-1,
  padrão 0). Com Direction Strength 0 (padrão) o resultado é idêntico ao de antes — só a normal, 100%
  retrocompatível. Conforme sobe até 1, cada shell desloca ao longo de
  `normalize(mix(normal, Direction, Direction Strength))` em vez de só `normal`.
- `GPU_material_shells` (`gpu_material.c`/`GPU_material.h`) ganhou os parâmetros `direction`/`direction_strength`;
  guarda o vetor já normalizado e o maior `direction_strength` pedido (igual ao padrão existente de
  `max_ff`/`max_ii` pra `shell_length`/`shell_layers`, caso mais de um Fur Shells no mesmo material).
- `GPUPassStages` (`gpu_codegen.h`) ganhou `shell_dir[3]`/`shell_dir_strength`, propagados em
  `gpu_material.c` pra dentro da struct de estágios junto com `shell_length`.
- `code_generate_geometry_stage` (`gpu_codegen.c`) emite `#define SHELL_DIR vec3(...)` e
  `#define SHELL_DIR_STRENGTH ...` junto com `SHELL_LENGTH`/`OUTLINE_WIDTH`, e o laço de shells agora calcula
  `vec3 shell_dir = normalize(mix(vs_varnormal[i], SHELL_DIR, SHELL_DIR_STRENGTH));` antes de deslocar o vértice
  (`SHELL_DIR_STRENGTH` 0 cancela o `mix`, mantendo o resultado idêntico ao `vs_varnormal[i]` de antes). O
  Outline (casco invertido) continua usando só a normal, sem mudança.
- `node_fur_shells` em `gpu_shader_material.glsl` ganhou os parâmetros `direction`/`direction_strength` na
  assinatura (não usados no corpo da função, que só calcula a máscara de fios) — necessário porque
  `GPU_stack_link` passa todo o array `in[]` do nó posicionalmente pros parâmetros `in` da função GLSL, então a
  ordem dos sockets novos (`in[4]`/`in[5]`) precisa bater com a ordem dos parâmetros novos na função.
- Compilado limpo (`RangeEngine`/`RangeRuntime` via `build-anastacio`, sem warning novo). Validado sem display
  com `tools/debug/cenas/criar_cena_fur_shells_direction.py`: sockets certos em `bpy.types`
  (`['Length', 'Layers', 'Density', 'Vector', 'Direction', 'Direction Strength']`), `.range` salvo; e, com GL
  disponível nesta sessão, `AnastacioRuntime.exe` rodou a cena 65 quadros sem crash e tirou um `shot.png` — o
  geometry shader do Fur Shells com os novos defines compilou e executou de fato. **Falta**: inspeção visual
  do `shot.png` (ninguém olhou se o pelo realmente "penteia" na direção configurada).

## 2026-10-11 - Shader nodes: Billboard, Strands, Explode (pendentes da fase 3)

- **Billboard** (`SH_NODE_BILLBOARD`, estágio vertex): entradas `Lock Axis`, `Scale`; saída `Offset` pro
  Vertex Offset do Material Output. `node_billboard` (`gpu_shader_material.glsl`) gira a malha (autorada no
  plano local XZ) pras direções direita/cima da câmera, lidas de `GPU_INVERSE_VIEW_MATRIX`/
  `GPU_INVERSE_OBJECT_MATRIX`; cilíndrico (eixo Z fixo) ou esférico conforme `Lock Axis`.
- **Strands** (`SH_NODE_STRANDS`, estágio geometry): entradas `Density`, `Length`, `Curvature`; saída
  `Tip Factor`. Novo modo `use_strands` em `code_generate_geometry_stage` (`gpu_codegen.c`): um triângulo
  fino por strand, origem pseudo-aleatória no triângulo de entrada, LOD por distância da câmera. Reaproveita
  o canal `varshelllayer`/`node_shell_layer` do Fur Shells/Outline em vez de criar varying nova (por isso não
  tem saída separada de índice da strand). `GPU_material_strands` novo em `gpu_material.c`/`GPU_material.h`.
- **Explode** (`SH_NODE_EXPLODE`, estágio geometry): entrada `Factor`; saída `Amount` (passthrough). Novo
  modo `use_explode`: cada triângulo sai inteiro deslocado por normal + direção aleatória por face (hash de
  `gl_PrimitiveIDIn`), `max_vertices = 3`. `GPU_material_explode` novo.
- Strands/Explode e Shells/Outline são mutuamente exclusivos no mesmo material (prioridade decidida em
  `GPU_generate_pass`: Shells/Outline > Strands > Explode > `geomcode` do usuário).
- Registro: `BKE_node.h` (1015-1017), `node.c`, `NOD_static_types.h`, `NOD_shader.h`, `nodeitems_builtins.py`
  (Billboard em Vertex; Strands/Explode em Geometry).
- Compilado limpo (`RangeEngine`/`RangeRuntime`, `ninja` via `build-anastacio`). Validado sem display com
  `tools/debug/cenas/criar_cena_billboard_strands_explode.py`: tipos certos em `bpy.types`, `.range` salva; e,
  com GL disponível nesta sessão, `AnastacioRuntime.exe` rodou a cena 65 quadros sem crash e tirou um
  `shot.png` — os geometry shaders novos compilaram e executaram de fato. **Falta**: inspeção visual do
  `shot.png`, cor do cabeçalho do nó por estágio, presets dedicados, custo no painel. Ver
  [shader-nodes.md](shader-nodes.md#billboard-strands-explode-fase-3).

## 2026-10-11 - GLSL Script: funções auxiliares sem conflito, uniforms `u_` e TIME

- Antes: funções auxiliares já compilavam, mas iam para o shader com o nome original; dois nós GLSL Script com um helper, constante ou `#define` de mesmo nome (ou o mesmo Text em dois nós) davam redefinição.
- Nomes por nó (`codegen_script_names` em `gpu_codegen.c`): funções, variáveis/constantes globais e structs do nível de cima do Text ganham `#define nome glsl_scriptN_nome` antes do `#line 1` e `#undef` no fim, junto com os macros do próprio script. As linhas do Text não mudam, então o erro de compilação continua na linha certa (conferido: erro posto na linha 9 saiu como `0:9`). Globais `in`/`out`/`varying` ficam como estão.
- Uniforms `u_` (`node_shader_glsl_script.c`): `uniform float|int|vec2|vec3|vec4 u_nome;` vira entrada do nó depois dos parâmetros do `main`, com `// @min @max @default` opcionais (`@min`+`@max` em float usa socket de fator, com slider). O valor fica no socket (salvo no `.range`, ligável) e aparece também em Material > Node Shader > Script Uniforms. No shader a palavra `uniform` é apagada da cópia do código e o wrapper preenche o global a partir do socket.
- Sem recompilar: entrada `u_` sem ligação entra como uniform dinâmico apontando para um valor guardado no `GPUMaterial` (`GPUScriptUniform`; a árvore de nós é uma cópia local durante a geração, então não dá para apontar para o socket). `GPU_material_script_uniform_set/get/reset` percorrem as três listas de variantes do material.
- Python do jogo: `KX_BlenderMaterial.setScriptUniform(nome, valor)` e `getScriptUniform(nome)`. O material guarda os valores e os reaplica quando o shader é gerado de novo; ao sair do jogo voltam ao valor do nó.
- `TIME` no script: quando o código usa a palavra, o nó recebe o tempo do material como entrada escondida e o wrapper preenche um global próprio do script.
- Teste: `tools/debug/cenas/criar_cena_glsl_script_uniforms.py`. No runtime (AMD RX 6800M), print conferido: cubo com xadrez + anéis de dois scripts com `pattern()`, `SCALE` e `TINT` iguais; esfera com os `@default` (verde, 4 listras) e esfera com o mesmo Text alterada pelo jogo (magenta, 10 listras); grade ondulando pelo script no Vertex Offset com `TIME` e `u_height` trocado pelo jogo. Sem erro de shader no log.
- Não testado: painel Script Uniforms e sliders no editor (só geração em background), embedded player, build Web.

## 2026-10-11 - Shader nodes: presets explicados em frames, código gerado, geometry livre e erro visível

- Presets (`bl_operators/node.py`): cada grupo já nasce separado em frames coloridos com rótulo (Inputs, Vertex, Geometry, Colour, Output), uma coluna por parte (`_preset_frames`; `part=` em `_preset_node` escolhe o frame quando o tipo do nó não diz). Presets novos: **Wind Leaves** (Wind + manchas de cor, Offset ligado sozinho), **Triplanar** (uma textura por eixo misturada pela normal, sem UV) e **Hologram** (linhas que correm + borda de Fresnel, Alpha Clip). Nomes dos presets no dicionário de tradução. Teste: os 9 presets criados em `-b` (frames sem nó solto nem coluna sobreposta) e os 3 novos conferidos em captura do runtime.
- **Show Generated Code** (`material.show_generated_code`; botão em Material > Node Shader e no cabeçalho do Node Editor): grava o GLSL final em `<material>_generated.vert/.geom/.frag` e mostra nos Text Editors abertos. Reusa `gpu.export_shader`, que passou a devolver também `geometry` (`GPUShaderExport.geometry`). Precisa de janela (sem contexto GL em `-b`) e do shader compilado. Teste no editor com janela: Toon Outline gerou os três Texts (geometry com `OUTLINE_WIDTH`), o Text Editor passou a mostrar o `.frag`; sem estágio geometry o `.geom` vira um aviso de uma linha.
- Campo Geometry em modo livre (`code_generate_geometry_stage`): Text com `void main()` em vez de `void geometry()` é usado como escrito. As linhas `layout(...) in;`/`layout(...) out;` do usuário sobem para o topo do shader (o layout de entrada dá o tamanho dos arrays `vs_*` que os helpers indexam) e ficam comentadas no lugar, mantendo a numeração de linhas do Text; sem elas valem `triangles` e `triangle_strip, max_vertices = 3`. Entradas `vs_*`, saídas e helpers `geom_*` continuam sendo declarados pela engine. Teste: `tools/debug/cenas/criar_cena_geometry_livre.py`; captura do runtime (RX 6800M) conferida com os três casos (faces afastadas, pirâmide por face com 12 vértices, triângulos encolhidos sem layout), sem erro de shader no log.

## 2026-10-10 - Nós de material com estágios de vertex e geometry (fases 1-4 do plano shader-nodes)

- Codegen (`gpu_codegen.c`): cada nó guarda os estágios em que roda. Os nós ligados à nova entrada **Vertex Offset** do Material Output (e do Output antigo) viram `vertex_nodes()` no vertex shader (`USE_VERTEX_NODES` em `gpu_shader_vertex.glsl`, depois do `vertex()` do usuário e antes da projeção); as funções da biblioteca que eles chamam são copiadas para o vertex (`glsl_lib_strip_vertex`). Atributos são lidos direto (`att`), posição/normal de view calculadas no próprio vertex. Nós só do vertex não entram no fragment.
- Estágio geometry gerado: toda varying do vertex vira `vs_<nome>` por `#define` e o GS gerado copia tudo (incluindo varyings declaradas no código do usuário e `gl_ClipDistance[6]` do `CLIP_WORKAROUND`). Sem suporte a GS (web/GLES) o material desenha como se não tivesse o estágio, com aviso único no console. Flag `GPU_SHADER_FLAGS_USER_GEOMETRY` no hash do cache; programas com GS continuam fora do binário cozido.
- `Material.geomcode` (linha "Geometry:" em Shader Sources, `script_geom` no RNA): o usuário escreve `void geometry()` com `geom_copy/geom_emit/geom_emit_offset/geom_set_position/geom_position/geom_normal` e `TIME`; `layout(... max_vertices = N) out;` opcional (padrão 3). DNA, readfile, library_query, material.c, atlas e recompilação ao editar o Text.
- Sombras: materiais que movem vértices (código do usuário, Vertex Offset ligado, Fur Shells, Outline) passam a sombrear com o próprio shader (`GPU_material_moves_vertices` em `KX_BlenderMaterial`).
- Nós novos (antigo e novo sistema): Vertex Offset, Wind, Wave (Vertex), Fur Shells, Outline, Shell Layer (Geometry), Camera Distance (Input) e **GLSL Script** (Script): o Text tem uma função `main`, seus parâmetros viram os sockets (float/int, vec2/vec3, vec4; `out` = saída), um wrapper converte os tipos; roda no fragment ou no vertex conforme o uso; editar o Text atualiza sockets e recompila.
- Fur Shells: camadas pela normal com uma invocação de GS por camada (`invocations`, GL 4.0; laço no 3.x), máscara de fios por célula de UV (saídas Layer/Alpha). Outline: casco invertido com winding trocado (precisa de backface culling).
- Menu Add no estilo do Blender 5: categorias Vertex, Geometry, Script e Presets nos dois sistemas de shading.
- Presets como grupos editáveis (`node.shader_preset_add`): Fur, Grass, Toon + Rim, Toon Outline, Dissolve, Water Waves (Offset ligado sozinho ao Vertex Offset; presets com Alpha põem o material em Alpha Clip).
- Materiais existentes geram o mesmo código (os acréscimos ao template ficam sob `#ifdef`); só o texto do template mudou, então o cache de shaders do usuário/`.cooked` recompila uma vez.
- Fase 5 (parcial): `#line 1` antes do código do GLSL Script e do geomcode, então o erro de compilação aponta a linha do Text.
- Teste: `tools/debug/cenas/criar_cena_shader_nodes.py` (água com Water Waves, esfera Fur, macaco Toon Outline, cubo GLSL Script, cubo de referência, cubo com geomcode). Runtime: 6 materiais compilados e linkados sem erro (AMD RX 6800M, GL 4.6 compat), 60 FPS. Avaliação visual pendente no jogo real.
## 2026-10-11 - CV3 corrigido: armature fora da tela não força mais pose+skinning todo frame

- **SP12 não era pendência:** `KX_AddObjectActuator::ResolveOriginalObject` já usa
  `KX_Scene::FindInactiveObjectAcrossScenes`, apoiado no índice O(1)
  `m_inactiveNameIndex` desde 2026-10-05. O índice cobre inserção, remoção, merge
  de LibLoad e o raro nome duplicado preservando “primeiro da lista vence”.
- **SP13:** `RAS_BatchGroup::SplitMeshUser` chama `OnMeshUserSplit`, que já remove o
  objeto do `KX_BatchGroup` e atualiza a referência. `KX_BatchGroup::SplitObjects`
  repetia a mesma remoção depois do retorno. A segunda busca linear foi removida;
  o `Split` e o upload do VBO continuam necessários e inalterados.
- **SP4/SP5, medição A/B:** uma cena temporária com uma icosfera subdividida 5 (hull) e um grid 128×128 (BVH),
  18 spawns alternados de cada tipo e `time.perf_counter()` ao redor de `addObject()` descartou o primeiro de
  cada sequência. Ao reconstruir reversivelmente o runtime base e depois restaurar a mudança: SP4 caiu de
  **6,645 para 0,182 ms** na média de 17 spawns steady (−97,3%; ~36,5×). SP5 foi de **0,845 para 0,708 ms**;
  confirma a rota sem regressão, mas não demonstra ganho de parede isolável, pois o setup restante do Bullet
  domina. O runtime final foi reconstruído e repetiu 0,182/0,708 ms com `PASS`; uma
  rodada adicional no binário final deu 0,154/0,600 ms e também passou.
- **SP4:** o `CcdShapeConstructionInfo` já é compartilhado pelas réplicas da mesma
  malha. Os pontos do hull agora são retidos nele após o primeiro `CreateBulletShape`;
  os spawns seguintes não fazem hash, cópia do cache `.cooked` ou
  `btConvexHullComputer`. `UpdateMesh` e `ProcessReplica` invalidam os pontos antes
  de trocar a geometria, inclusive para um deformer/`ReplaceMesh`.
- **SP5:** a chave da BVH também fica no
  `CcdShapeConstructionInfo`, portanto cópias normais não re-hasham os vértices e
  índices. A invalidação é junto da geometria em `UpdateMesh`/`ProcessReplica`; o
  lote de conversão mantém o hash paralelo existente. SP6/SP7 foram avaliados e continuam adiados: `RemoveValue`
  remove todas as ocorrências e a fila de eutanásia é FIFO para preservar a ordem e evitar dupla remoção de filho.
  SP9/SP10/SP11/SP14/SP15 também foram confirmados como adiados pelos contratos de Bullet, hot-reload,
  conversão/merge e ownership de meshes; a evidência por item está na tabela da auditoria.
- Configurado build Release próprio do worktree e compilado com êxito
  `KX_BatchGroup.cpp.obj`; após a alteração do header, recompilado e relinkado
  com êxito `ge_physics_bullet` e `KX_SoftBodyDeformer.cpp.obj`.
- **Regressão runtime SP4/SP5:** `RangeRuntime` foi relinkado e executou uma
  cena temporária controlada. Ela instanciou alternadamente 48 réplicas
  `RIGID_BODY`/`CONVEX_HULL` e 48 `STATIC`/`TRIANGLE_MESH` da mesma malha de
  cada tipo; o resultado persistido foi `PASS`, com 96 criações, zero retornos
  nulos e todos os objetos presentes ao fim. A cena foi reaberta em background:
  confirmou câmera, os dois tipos de bounds e o controlador Python. Isso valida
  o caminho funcional e o ciclo de vida do cache; não mede seu ganho. Uma
  comparação de desempenho deve usar a mesma cena no baseline e nesta alteração,
  com contadores temporários do cálculo de hull/hash BVH ou outra métrica
  diretamente sensível ao trabalho removido.

Continuação do mesmo worktree (`claude/auditoria-gpu-cache`). CV3 estava marcado como "decisão de
design" na auditoria: `anim_needs_update` (`KX_Scene.cpp:2192`) forçava pose + skinning completos
todo frame para um armature mesmo com todos os meshes deformados fora da tela (culled), porque o
código original (herdado do Blender 2.4x) sempre atualizou armaturas por segurança — o AABB usado
no teste de culling segue a última pose aplicada, então uma pose congelada pode manter um
personagem culled para sempre se uma ação movesse um membro para dentro da tela sem a raiz do
objeto se mover.

Usuário escolheu pular a pose/skinning quando culled, com uma rede de segurança em vez de manter o
comportamento atual. Implementado:
- `anim_needs_update` não força mais `needs_update = true` só por existir um filho deformado culled;
  o ramo que já forçava update ao primeiro filho não-culled continua idêntico (nunca foi o problema).
- `BL_ArmatureObject::TickCullSkip()` (novo campo `m_cullSkipFrames`, `BL_ArmatureObject.h`/`.cpp`)
  conta quantos frames consecutivos a pose foi pulada e força um update completo a cada 15 frames
  (`CULL_SKIP_FORCE_INTERVAL`), limitando a pose congelada a no máximo 15 frames mesmo no pior caso.
  `ResetCullSkip()` zera o contador sempre que um update real acontece por qualquer motivo.

`bf_ketsji`/`bf_converter` compilam limpos; build completo (`RangeEngine`/`RangeRuntime`) e smoke no
player sem crash. Validado com `tools/debug/cenas/criar_cena_cv3_correcao.py`: armature fora do
enquadramento da câmera com uma ação cíclica tocando (osso girando 0→1,2 rad em 20 frames, modo
LOOPEND). Lendo `channels['Bone'].pose_matrix` via Python frame a frame (só muda quando
`BL_Action::Update` aplica a pose de fato) em 180 frames: a pose ficou congelada em blocos de
exatamente 15 frames consecutivos e deu um salto visível no frame seguinte a cada marca de
15/30/45/.../180 — nunca mais que 15 frames sem atualizar, nunca atualizando fora da marca. Uma
tentativa de mover o armature para dentro do enquadramento da câmera no frame 101 não ficou
"visível" para o culling nessa cena específica (framing não cobriu a nova posição), então essa
transição não foi exercitada por este teste — mas o ramo de código responsável por ela já existia
antes e não foi alterado. Avaliação visual no jogo real (personagem culled não trava nem "pula"
de forma perceptível ao reaparecer) pendente do usuário.

## 2026-10-11 - KX10 (cache de shadow cull) validado com Spot/armature/layers, fecha como corrigido

Continuação do mesmo worktree (`claude/auditoria-gpu-cache`). O item KX10 (`AutoShadowStillValid`/
`BuildShadowCullCache`) já tinha passado no benchmark estático (sombras 0,613 → 0,194 ms, FPS +28,3%)
mas faltava a validação com Spot/deformadores/layers pedida em `docs/auditoria-suspeitos.md`.

Nova cena `tools/debug/cenas/criar_cena_kx10_correcao.py` (não é benchmark, é teste de corretude):
Spot com Auto Shadow, um personagem com modifier ARMATURE sempre dentro do alcance (parado, mas
com deformador), um cubo rígido que entra/sai do alcance via Python em 3 fases (perto/longe/perto2,
40 frames cada) e um objeto numa layer fora do `shadow_layer` do Spot. Roda com `--sem-armature`
para isolar o teste do objeto que entra/sai sem a interferência do deformador.

- **Com armature**: `lightsShadowUpdated` = 1 em todos os 150 frames das 3 fases — confirma que a
  checagem `entry.m_object->GetDeformer()` nunca deixa o cache congelar com deformador em alcance,
  mesmo com a pose parada.
- **Sem armature**: 0 em repouso (39 frames seguidos por fase) e exatamente 1 no frame seguinte a
  cada transição real de alcance do cubo (f=42 e f=82) — sem update perdido nem espúrio.
- O objeto fora da layer do Spot nunca apareceu na contagem (filtro de layer correto).

KX10 passa de "parcial" para **corrigido** em `docs/auditoria-suspeitos.md`. Checagem visual da
sombra renderizada no jogo real (com/sem o cache) continua pendente do usuário, como os demais itens
desta auditoria que dependem de avaliação visual.

## 2026-10-11 - Cluster GPU cache: GP6 e RA2 corrigidos; GP3/GP4/GP5/GP7 analisados sem alteração

Continuação do cluster "gpu / depsgraph" de `docs/auditoria-suspeitos.md` (GP1/GP2/RA1 corrigidos em
2026-10-09 com o mesmo padrão). Worktree `D:\AnastacioEngine-auditoria-claude`, branch
`claude/auditoria-gpu-cache`.

- **GP6 corrigido** (`gpu_material.c` `GPU_material_update_lamps`): cache por `GPULamp` (campos
  `dynupdate_*`) comparando viewmat/viewinv/vec/co/obmat por `memcmp` e um bitmask
  `dynupdate_computed`, já que materiais diferentes podem pedir subconjuntos diferentes de
  `DYN_LAMP_*` da mesma lamp. Hit evita `mul_m4_m4m4`/`mul_mat3_m4_v3` quando a mesma lamp é
  atualizada de novo com a mesma view (caso comum: todos os materiais do frame compartilham a
  câmera).
- **RA2 corrigido** (`gpu_material.c` `GPU_material_bind_uniforms`): cache de inversas em
  `GPUMaterial` (`invcache_*`, resetado por bind como `objectlay_valid`): quando o mesmo
  `obmat`+`viewmat` repete dentro da mesma ativação do material (multi-passe do mesmo objeto —
  z-prepass, sombra, principal, halo), `localtoviewmat`, `normalmat` e `invlocaltoviewmat` são
  reaproveitados em vez de recalculados via `invert_m3_m3`/`invert_m4_m4`.
- **GP3 analisado, não alterado**: o único chamador de `GPU_verify_image` com `compare=0`
  (`GPU_texture_from_blender`) depende do `bindcode` real retornado pela função; o atalho
  `compare=1` já existente devolve só um booleano, então trocar o flag corromperia o texture id.
  Corrigir direito exige reescrever o atalho para devolver o bindcode já conhecido
  (`ima->gputexture[gputt]->bindcode`), mudança mais profunda nos outros 4 chamadores da função —
  fora do escopo seguro desta sessão.
- **GP4 confirmado sem alteração**: mantém a conclusão de 2026-10-09 (cache de uniform já testado,
  sem ganho mensurável no RolimaRacer porque os inputs dinâmicos desse caminho mudam de fato todo
  frame nessa cena).
- **GP5 analisado, não alterado**: `GPU_lamp_visible` depende de `material->ma`, então um cache
  por lamp (como GP6) daria resultado incorreto entre materiais com visibilidade de camada
  diferente para a mesma lamp; custo baixo/prioridade baixa já no relatório não justifica o cache
  por par (lamp, material).
- **GP7 analisado, não alterado**: cache de `FindProbe` por posição do objeto não cobre o caso da
  sonda em si se mover com o objeto parado (regressão visual silenciosa); correção completa exige
  contador de geração em `KX_TextureRendererManager` para as posições dos `viewpoint` das sondas,
  desenho documentado para retomada.

Build: `bf_gpu` (alvo específico contendo `gpu_material.c`) e `RangeRuntime`/`RangeEngine`
completos compilados do zero neste worktree (sem build dir prévio) via CMake+Ninja com
Cycles/CUDA desligados só para acelerar esta verificação (configuração de teste, não committada).
Medição com `tools/debug/cenas/criar_cena_luzes_sombra.py` (40 cubos + chão, 2 materiais, 3 spots
com sombra) via `tools/debug/auditar_trabalho_repetido.py`, rodadas de 10 s: contadores de GL
(`lightUniforms` ~334, `drawCalls` 164, `physicsMs` ~0,05-0,06 ms) idênticos antes/depois do GP6 e
do RA2 dentro do ruído de medição, confirmando ausência de regressão — a cena não tem materiais ×
lamps nem passes por objeto suficientes para destacar o ganho de CPU acima do ruído dos
instrumentos existentes (não há contador dedicado a "lamp matrix recompute" nem a
`GPU_RENDER_INVERSE` nesta cena). Ambas as correções são estritamente redundantes com a mesma
saída (zero risco identificado) e escalam com N_materiais × N_lamps (GP6) ou N_passes por objeto
(RA2); cenas maiores devem mostrar o ganho que esta não evidenciou numericamente.

## 2026-10-11 - Auditoria Spawn/remoção/LibLoad: SP4/SP5 medidos, SP12 confirmado, SP13 corrigido

- **SP12 não era pendência:** `KX_AddObjectActuator::ResolveOriginalObject` já usa
  `KX_Scene::FindInactiveObjectAcrossScenes`, apoiado no índice O(1)
  `m_inactiveNameIndex` desde 2026-10-05. O índice cobre inserção, remoção, merge
  de LibLoad e o raro nome duplicado preservando “primeiro da lista vence”.
- **SP13:** `RAS_BatchGroup::SplitMeshUser` chama `OnMeshUserSplit`, que já remove o
  objeto do `KX_BatchGroup` e atualiza a referência. `KX_BatchGroup::SplitObjects`
  repetia a mesma remoção depois do retorno. A segunda busca linear foi removida;
  o `Split` e o upload do VBO continuam necessários e inalterados.
- **SP4/SP5, medição A/B:** uma cena temporária com uma icosfera subdividida 5 (hull) e um grid 128×128 (BVH),
  18 spawns alternados de cada tipo e `time.perf_counter()` ao redor de `addObject()` descartou o primeiro de
  cada sequência. Ao reconstruir reversivelmente o runtime base e depois restaurar a mudança: SP4 caiu de
  **6,645 para 0,182 ms** na média de 17 spawns steady (−97,3%; ~36,5×). SP5 foi de **0,845 para 0,708 ms**;
  confirma a rota sem regressão, mas não demonstra ganho de parede isolável, pois o setup restante do Bullet
  domina. O runtime final foi reconstruído e repetiu 0,182/0,708 ms com `PASS`; uma
  rodada adicional no binário final deu 0,154/0,600 ms e também passou.
- **SP4:** o `CcdShapeConstructionInfo` já é compartilhado pelas réplicas da mesma
  malha. Os pontos do hull agora são retidos nele após o primeiro `CreateBulletShape`;
  os spawns seguintes não fazem hash, cópia do cache `.cooked` ou
  `btConvexHullComputer`. `UpdateMesh` e `ProcessReplica` invalidam os pontos antes
  de trocar a geometria, inclusive para um deformer/`ReplaceMesh`.
- **SP5:** a chave da BVH também fica no
  `CcdShapeConstructionInfo`, portanto cópias normais não re-hasham os vértices e
  índices. A invalidação é junto da geometria em `UpdateMesh`/`ProcessReplica`; o
  lote de conversão mantém o hash paralelo existente. SP6/SP7 foram avaliados e continuam adiados: `RemoveValue`
  remove todas as ocorrências e a fila de eutanásia é FIFO para preservar a ordem e evitar dupla remoção de filho.
  SP9/SP10/SP11/SP14/SP15 também foram confirmados como adiados pelos contratos de Bullet, hot-reload,
  conversão/merge e ownership de meshes; a evidência por item está na tabela da auditoria.
- Configurado build Release próprio do worktree e compilado com êxito
  `KX_BatchGroup.cpp.obj`; após a alteração do header, recompilado e relinkado
  com êxito `ge_physics_bullet` e `KX_SoftBodyDeformer.cpp.obj`.
- **Regressão runtime SP4/SP5:** `RangeRuntime` foi relinkado e executou uma
  cena temporária controlada. Ela instanciou alternadamente 48 réplicas
  `RIGID_BODY`/`CONVEX_HULL` e 48 `STATIC`/`TRIANGLE_MESH` da mesma malha de
  cada tipo; o resultado persistido foi `PASS`, com 96 criações, zero retornos
  nulos e todos os objetos presentes ao fim. A cena foi reaberta em background:
  confirmou câmera, os dois tipos de bounds e o controlador Python. Isso valida
  o caminho funcional e o ciclo de vida do cache; não mede seu ganho. Uma
  comparação de desempenho deve usar a mesma cena no baseline e nesta alteração,
  com contadores temporários do cálculo de hull/hash BVH ou outra métrica
  diretamente sensível ao trabalho removido.

## 2026-10-11 - SP4/SP5 (cache de hull/BVH no spawn): cache implementado, validação ainda pendente

Worktree `codex/auditoria-spawn-liblod`. O Codex implementou o cache por `KX_Mesh` para SP4
(`btConvexHullComputer` por cópia) e SP5 (`shared_bvh_key`), mas reportou que o build completo do
RangeRuntime com as mudanças foi interrompido antes de terminar — não conta como validação.

Plano proposto para validar de fato: recompilar/linkar o RangeRuntime completo; criar uma cena
temporária controlada (um template inativo com colisão convexa e outro com mesh/BVH, um script
gera muitas réplicas da mesma malha, registra sucesso e fecha sozinho); rodar a cena no runtime e
confirmar pelo log que todas as réplicas nascem, simulam física e são removidas sem crash; e, para
medir o ganho, comparar baseline × alteração com um contador temporário de cálculo de hull/hash
BVH (o medidor geral de frame tende a não ser sensível, já que o cache elimina trabalho interno de
construção, não trabalho por frame) — instrumentação a ser removida antes de entregar.

Status em `docs/auditoria-suspeitos.md`: SP4/SP5 passam de "adiado" para "implementado, validação
pendente".

## 2026-10-10 - Troca de layer no editor: cache de shaders, aquecimento dos layers escondidos e medição

- Cache de shaders do editor (`gpu_shader_editor_cache.c`): binários dos materiais da viewport ficam em `%LOCALAPPDATA%\AnastacioEngine\ShaderCache\editor.shaders` (chave da GPU/driver, limite 256 MB), lidos após `GPU_init` e gravados no `WM_exit` e ao fim do aquecimento. São os ganchos padrão de `GPU_shader_binary_cache_set`: o Play põe os do `.cooked` e, ao limpar, os do editor voltam. `RANGE_NO_EDITOR_SHADER_CACHE=1` desliga.
- Buffers de malha (`gpu_buffer_setup`): preenchidos na CPU e enviados com `glBufferData`; o `glMapBuffer` esperava a GPU/driver (até 8,6 s para 137 KB no RolimaRacer).
- Aquecimento dos layers escondidos (`view3d_warmup_step`): 3 s após abrir o arquivo ou trocar de cena, os objetos dos layers que a vista não mostra são desenhados com cor e profundidade desligadas, ~30 ms por quadro, com a barra "Preparing Layers" no Info (job, cancelável). O driver da AMD compila de fato no primeiro desenho real (mesmo com binário do cache), 1–3 s por objeto; assim isso acontece antes de ligar o layer. `RANGE_NO_SHADER_WARMUP=1` desliga.
- Pré-compilação paralela na troca de layer foi tentada e desligada: programas enviados e não usados eram apagados enquanto o driver AMD compilava, congelando o editor ~30 s.
- Troca pelos botões do cabeçalho (RNA `layers`) passa pelo mesmo caminho da tecla (`ED_view3d_layers_shown`).
- Medição: com `RANGE_SHADER_LOG`, linhas `layer_switch` (total, dag, update, desenho, shaders, imagens, buffers), `draw_object` (objetos acima de 10 ms: buffers, shader, begin/bind de material, imagens), `buffer` e `warmup`; shader do cache sai como `cached`. `tools/debug/abrir_engine_log_layer.bat` abre o editor com o log em `debug-logs\layer_log.txt`.
- RolimaRacer (RX 6800M): ligar todos os layers foi de 9–46 s para ~50 ms com caches quentes. Pendente: confirmar com caches frios que, esperando a barra terminar, a primeira troca fica curta.

## 2026-10-10 - Ferramentas do 2D Filter custom: erros na linha do texto, recarga, uniforms e modelos

- Erro de compilação de filtro custom: o console cita o nome do Text (ou `addFilter(n)`) e as linhas do texto (`#line 1` só para fontes do usuário; antes `#line 0` deslocava uma linha). `GPU_shader_last_error_log()` guarda o log da última falha e ele fica em `filter.compileLog`. Embutidos continuam com `#line 0`, sem invalidar o cache de binários.
- Texto externo (`.glsl` em disco) do atuador é conferido 2x/s durante o jogo (`KX_2DFilterManager::ReloadChangedSources`, `BLI_stat`) e recompilado ao salvar; falhou, o programa anterior continua. `filter.recompile(fonte=None)`, `sourceName`, `sourcePath`. Recompilar refaz as propriedades de jogo ligadas (antes a lista era filtrada na 1ª compilação).
- Entradas estáveis: `bgl_ViewMatrix`, `bgl_ProjectionMatrix`, `bgl_InverseViewMatrix`, `bgl_InverseProjectionMatrix`, `bgl_PreviousViewProjectionMatrix`, `bgl_Resolution`, `bgl_Time`, `bgl_Frame` e `bgl_PreviousTexture` (imagem final do quadro anterior, RGBA16F na unidade 17; só alocada/copiada enquanto um filtro ativo a usa; desligada no Web). Normal: reconstruir da profundidade (exemplos na doc), sem buffer novo.
- `filter.activeUniforms` (nome, tipo, tamanho via `glGetActiveUniform`) e `filter.setUniform(nome, valor)` com o tipo do shader, reaplicado após recompilar.
- Modelos em Text Editor > Templates > 2D Filters (GLSL): SSAO, SSGI simples com reprojeção temporal, bloom em um passe e contorno. Referência em `docs/2d-filters.md`.
- Teste: `tools/debug/cenas/criar_cena_filtro2d.py` (erro citado na linha 3; recompile OK; KeyError/ValueError do `setUniform`; arquivo externo com erro mantém o filtro e mostra o log, corrigido recompila; os 4 modelos compilam; 60 FPS com vsync, 10 s). Avaliação visual dos modelos pendente com o usuário.

## 2026-10-10 - Qualidade de textura por mipmap, filtros sem recarga e tamanho de sombra em tempo real

- `Range.render.setTextureQuality(0/1/2)`/`getTextureQuality()`: só a textura em alta fica no projeto; no envio para a GPU caem os maiores níveis de mipmap (metade/um quarto), nunca abaixo de 256 px no lado maior e só em texturas com mipmap. DDS pula os níveis gravados no arquivo. Trocar recarrega as texturas do jogo e dos arquivos do LibLoad; no editor o valor volta ao sair do jogo.
- `setAnisotropicFiltering` e `setMipmapping` (linear/nearest, desligar) só atualizam os filtros das texturas carregadas (`GPU_update_image_filters`), sem `GPU_free_images`; antes recarregavam todas as texturas e ignoravam as do LibLoad. Linear <-> nearest antes não chegava às texturas já carregadas.
- Geração de mipmap na GPU aceitava só `GL_EXT_framebuffer_object`; agora também GL 3.0/ARB, como a função que gera.
- Mipmap desligado: o min filter das texturas sem mipmap era `GL_LINEAR` e o mag `GL_NEAREST`; agora ambos nearest (exibição sem filtro). DDS com um nível só não fica com filtro de mipmap; cabeçalho com 0 níveis cai para descompactado.
- Anisotrópico padrão do jogo exportado 2 -> 8.
- `light.shadowMapSize` (leitura/escrita): redimensiona o mapa de sombra de Sun/Spot sem recompilar (`GPU_texture_resize_2D` mantém os objetos de textura que os materiais referenciam); cascatas mantêm a proporção; o valor é reaplicado se a lâmpada da GPU for recriada (`setGLSLMaterialSetting`).
- Teste: `tools/debug/cenas/criar_cena_textura_qualidade.py` (textura 1024: 1024/512/256/1024; aniso 16 no mesmo frame; nearest 0x2701, none 0x2600; sombra 2048 -> 512, mantida após recriar a lâmpada, -> 1024). Avaliação visual da sombra pendente no RolimaRacer.

## 2026-10-10 - Deform da armature: correções em RanGE Optimized e GPU Skinning

- RanGE Optimized: vértice com peso só em grupo sem osso de deformação virava NaN (divisão por zero) e herdava a normal do vértice anterior; agora fica na pose de repouso, como no Blender. A normal ignorava a rotação entre armature e malha; agora usa a mesma paleta de matrizes da GPU (pre/post embutidos), com a rotação misturada pelos pesos.
- GPU Skinning: aviso de fallback saía a cada frame (agora uma vez); a paleta só vai para o shader quando a GPU está ativa (antes um fallback com material GPU Skinning seria deformado duas vezes); shape keys agora chegam ao VBO; caixa de culling/LOD calculada pelos ossos (caixa de repouso de cada grupo transformada pelo osso) em vez de ficar na pose de repouso; grupos sem osso de deformação saem dos pesos da GPU, como na CPU.
- Caixa com auto update desligado não fica mais invertida.
- Crash na reinicialização do aquecimento de shaders (GPUTexture negative refcount): `GPU_pass_load_images` (8b50d426) deixava a textura da imagem no input do pass, que a liberava ao ser destruído sem nunca ter sido desenhado.
- Descrições das opções de Deform e Culling no painel.
- RolimaRacer (cópia de teste, 10 pilotos, 30 s): Blender ~1,4 ms de Skinning, RanGE Optimized ~1,6 ms, GPU ~0,3-0,8 ms; nenhum crash.
- Pendente: Culling "Full" continua igual a "None" para armatures com malha deformada (91f7d8c0); torná-lo útil exige atualizar o skin só quando a malha volta a ser vista.

## 2026-10-10 - LOD de malha deformada mede do corpo, não da origem

- `KX_GameObject::UpdateLod` media a distância da origem do objeto. No ragdoll do RolimaRacer o corpo do piloto (filho da armature, presa ao carro) voa com os ossos e a origem fica no carro: com o carro longe, o piloto trocava para LOD baixo mesmo com a câmera do ragdoll colada nele. Objetos com deformer e bounds automáticos (skinning na CPU, shape/modifier) agora medem do centro da caixa deformada; estáticos seguem na origem. Skinning na GPU não atualiza a caixa (continua na pose de repouso).
- RolimaRacer (jogo `d70b243`): a câmera do ragdoll segue o `foco_camera_ragdoll` do próprio piloto (grupo do personagem ou o mais perto do carro no início), não o primeiro dos 10 da cena; grava `ref_camera_ragdoll`, lido pelo DoF.
- Verificação: `RangeEngine`/`RangeRuntime` compilados; cópia de teste com 10 pilotos e 4 ragdolls (tecla V): câmera no corpo do jogador em todos e corpo em LOD 0 com a origem a 10,3 m da câmera (LOD 1 começa em 10 m); usuário conferiu no jogo.

## 2026-10-10 - Travadas do RolimaRacer: imagens de nós no load e resolução dinâmica

- **Pico de ~39 ms em `cam.buckets`** (aberto desde 2026-10-09, visto em todas as rodadas recentes): era o primeiro desenho das nuvens. `clouds.png` (1024x512, 38 ms entre leitura e mipmaps) está no material `sprite.001`, usado só como nó Material dentro de `NuvemNodes`. O load sobe as imagens dos slots do material, não as de dentro da árvore de nós; essas subiam no `GPU_pass_bind` do primeiro desenho. Agora `BL_BlenderShader::ReloadMaterial` chama `GPU_material_load_images` (→ `GPU_pass_load_images`, que sobe as imagens de todas as entradas do pass e restaura a textura ligada na unidade ativa).
- **Resolução dinâmica só descia:** o timer de GPU (`GL_TIME_ELAPSED`) era encerrado depois do `UpdateSleepTime()`, e o sono do limite de FPS (~11 ms a 60 FPS) contava como GPU. A medida ficava em ~16 ms: nunca abaixo de 85% do alvo para subir, e qualquer oscilação acima de 105% baixava 5%. No RolimaRacer (escala AUTO aplicada desde o jogo `920cb28`) cada degrau recriava os buffers da tela: 120-170 texturas por rodada de 40 s, de 2560x1440 até 1152x648. O timer agora termina antes do sono.
- **`Speed_FX` reconvertida a cada nitro/velocidade:** os atuadores `FX_Line_speed` (Add Overlay) e `Remove FX` da câmera do carro (`Empty.camera.MASTER`, `.001`, `Empty.camera.CARRO`) destruíam e convertiam a cena de novo: 2 filtros de câmera + 2 do `SpeedLinesFX` + offscreen de meia tela a cada 1-6 s. Com **Preload** no add e **Keep** no remove (recurso de `cd76be52`) ela é convertida uma vez. Ajuste do `.range` do jogo, feito só na cópia de teste.
- `RANGE_SHADER_LOG` grava também as imagens enviadas (`image WxH [mipmap] nome`, com o tempo desde a leitura do arquivo) — `GPU_profile_log_image` em `GPU_verify_image`. `tools/debug/abrir_rolima_profile.bat` abre o RolimaRacer no player com os dois logs.
- Verificação: `RangeRuntime` compilado; cópia `RolimaRacer.perf-autopilot.range` (pede a Pista_1 direto, 1 piloto, tecla I = piloto automático), rodadas de 40 s: antes 1 pico de 44,8 ms no quadro em que as nuvens aparecem; depois nenhum quadro acima de 25 ms, nenhuma textura criada na corrida e `Speed_FX` convertida 1 vez. Falta: editor (`RangeEngine`) não recompilado (estava aberto); rodada com 10 pilotos pelo menu; ragdoll (~800 ms no swap) segue aberto.

## 2026-10-09 - Debug Mode: profile revisado, gráficos de barras/pizza e fonte maior

- Categoria nova `tc_components` ("Components"): os componentes Python rodavam dentro de `KX_Scene::LogicUpdateFrame` e o tempo deles aparecia como "Actuators" (no RolimaRacer era a maior linha do profile). `getProfileInfo()` ganha a chave `"Components"`; "Actuators" passa a ser só atuadores + áudio 3D.
- Porcentagens do painel Profile e de `getProfileInfo()`: o tempo (média de 25 quadros) era dividido pelo tempo do último quadro sozinho, então pulavam e não somavam 100. Agora dividem pela soma das médias.
- Atribuições corrigidas em `KX_SimulationPipeline`: cutscene contava em Skinning/ActivityCulling (agora Logic), earthquake em UpdateParents/Logic (agora Physics) e o `EndTick` da rede em ParticleUpdate (agora Overhead).
- Painel Profile: cor de "Sleeping" e "GPU Latency" estava trocada (a regra invertida "pouco é ruim" vale para Sleeping); cor de FPS < 24 era amarela e 24-30 vermelha (invertido); RenderRate/AnimationRate ficavam congelados com Show Profile ligado e Show Framerate desligado.
- Graph Profiler: lia só as 8 primeiras categorias de uma lista antiga. Agora soma todas em 10 grupos (Physics, Logic+Actuators, Components, Animations+Skinning, Scenegraph, Culling, Render, Shadows, Overhead, GPU Latency) e tem seletor **Chart**: Timeline, Bars (ordenado, com ms e %) e Pie. Em Bars/Pie a caixa **Sleeping** conta o tempo ocioso como fatia, e aí as porcentagens são as mesmas do painel Profile.
- Fonte: painel Profile, barra de cima e painéis do Debug Mode usam a fonte da engine gerada em 14 px (`KX_Imgui::RequestDefaultFont`), em vez da de 12 px reduzida a 80%.
- Painéis Scene/Options: ID único para objetos de mesmo nome, seleção limpa quando o jogo remove o objeto (ponteiro solto), destaque segue a câmera ativa, Show Framerate/Profile/Debug Properties viram caixas de seleção.
- Verificação: build RangeEngine/RangeRuntime ok; `tools/debug/cenas/criar_cena_profile_categorias.py` 4/4 no runtime (componente de 2 ms cai em Components, Actuators 0,00 ms, porcentagens somam 100). Falta: conferir no jogo os gráficos novos e a fonte da barra de cima.

## 2026-10-10 - gameOb.hiddenFromCamera: objeto escondido de uma câmera só

- `KX_GameObject.hiddenFromCamera` (Python, lê/escreve uma `KX_Camera` ou `None`): o objeto continua visível para as outras câmeras e some só da indicada. Uso: tela dividida, em que a câmera de primeira pessoa de um jogador esconde o próprio tronco e a do outro jogador ainda o vê. Filtro em `KX_RenderPipeline::RenderCamera` sobre uma cópia da lista de visíveis (o cache de culling é compartilhado entre câmeras com o mesmo cullingcam), só quando algum objeto usa o recurso (`s_hiddenFromCameraCount`). Réplicas nascem sem câmera; remover a câmera da cena limpa as referências (`KX_Scene::NewRemoveObject`). Não vale para sombras nem para a cópia de câmera do modo estéreo.
- Antes não dava para fazer em Python: `pre_draw_setup` roda para todas as câmeras antes de qualquer culling e `pre_draw` depois do culling da câmera.
- RolimaRacer: `fp_body_visibility.py` passa a usar `hiddenFromCamera` com a câmera de primeira pessoa do carro (`camera_change.py` grava `camera_foot` no colisor); sem o atributo, mantém o `visible = False` antigo. Também no Rolima: o cubo branco do multiplayer era `Empty.camera.MASTER.001` do `group_Cameras_Multiplayer` sem `hide_render` (corrigido no `.range`).
- Verificação: build RangeEngine/RangeRuntime ok; cena mínima com duas câmeras em tela dividida no runtime: atribuir/ler, `TypeError` para objeto que não é câmera, referência limpa ao remover a câmera, e no print o cubo aparece na metade da câmera 1 e não na da câmera 2. No RolimaRacer, multiplayer com um jogador em primeira pessoa: o outro vê o piloto inteiro (testado pelo usuário).

## 2026-10-09 - Controle na tela: layout de corrida (stick, setas ou inclinar)

- `tools/web/package-web.py`: layout `race` (gamepad 0): stick esquerdo na direção, gatilhos nos pedais (eixo 5 acelera, 4 freia), A/B/X/Y, Start e RB pequenos no topo. Tipos novos de controle, que valem para qualquer layout: botão com alvo `axis` (com `value`; duas setas opostas se anulam), `tilt` (a gravidade de `Module.rangeMotion` vira um eixo; `full` = seno da inclinação de curso todo) e `switch` (troca o layout inteiro pelo próximo da lista e guarda a escolha em `localStorage`). No `race`, o `switch` alterna stick → setas → inclinar; o jogo lê sempre o mesmo gamepad. Botões aceitam `left`, `top` e `size` (`small`/`wide`).
- `range_web/touch.py`: `race` em `LAYOUTS`/`_REACH` (com gatilhos, Start e RB); painel Web/Android: opção "Racing (steer + pedals)" com pt/es/ru.
- Sem mudança de C++: a ponte `Module.rangePad` já levava os seis eixos.
- RolimaRacer (fora deste repositório): controles do carro e das câmeras passaram a ler o Range Input System (`KeyMapping/Rolima*.json`, gerados de `scripts/input/InputConfig.py`), com leitor por jogador (tela dividida) e botões do controle na numeração da engine (Pause no Start; antes caía no clique do analógico).
- Verificação: `test_range_web.py` 40/40; JS da página com `node --check`; no Edge headless com toques simulados: gatilhos, botões, Start/RB, setas (esquerda+direita = 0), inclinar (30° = curso todo, zona morta) e a troca dos três modos. Falta: celular de verdade, e o pacote Web/APK do RolimaRacer (ainda não gerado com este layout).
- Achados não corrigidos no Input System: `process_scale` (`KX_InputTable.cpp`) tem erro de precedência no fator; `INDEX` de joystick em texto é lido como 0 (`valueint`); dois gatilhos na mesma ação não se subtraem; `inputMaps` monta um dict novo a cada leitura.

## 2026-10-09 - Cenas: Preload/Keep no atuador Scene e scene.end(keep=True)

- Atuador Scene: caixa **Preload** em Set/Add Overlay/Add Background (`use_preload`, flag `ACT_SCENE_PRELOAD` no antigo `pad1` de `bSceneActuator`, sem mudar o layout). Quando a cena dona do atuador é convertida, a cena alvo é pré-carregada; o add depois só insere a cena pronta.
- Atuador Remove Scene: caixa **Keep** (`use_keep`, `ACT_SCENE_KEEP`) e `scene.end(keep=True)`: a cena sai da lista e fica pausada (sem lógica, física ou desenho), sem ser destruída; o próximo add/replace do mesmo nome a devolve como estava, retomada. Liberada no stop da engine.
- `preloadScene` só enfileira (thread safe: o actuator pode ser convertido no LibLoad assíncrono); a checagem e a conversão rodam no fim do quadro.
- Conversor Logic Bricks → Python: Preload vira `awake(self, args)` com `logic.preloadScene(args.get(...))` (roda 1 quadro antes do `start`); Keep vira `sc.end(keep=True)`.
- RolimaRacer: `BrainCore.py` pré-carrega `_vignette` e `_pause` no estado 3 do loading.
- Profiler: com `RANGE_SHADER_LOG`, o SPIKE lista `firstbind:` (programas usados pela 1ª vez no quadro e no anterior). Achado: travadas de ~800 ms no swap ao voltar do ragdoll, sem shader novo; investigação aberta.
- Componente Python: `awake()` e `start()` agora rodam juntos no 1º quadro, e `update()` a partir do 2º. Antes o `awake()` ocupava o 1º quadro sozinho e `start()` + `update()` vinham no 2º. Ordem de um quadro: sensores/controllers → componentes → actuators; o `start()` agora cai no mesmo quadro dos primeiros bricks. `RANGE_COMPONENT_LEGACY_START=1` volta o horário antigo para comparar. Achado no RolimaRacer: o `PlayerController` procurava o piloto (`init_all`) antes de o `add_all_players` prendê-lo e o boneco ficava em pose T; o jogo dependia do quadro de atraso. Corrigido no jogo (`init_all` espera `can_start_logic`).
- Verificação: build RangeEngine/RangeRuntime ok; `tools/debug/cenas/criar_cena_preload_keep.py` 15/15 e `tools/debug/cenas/criar_cena_component_timing.py` 6/6 checagens ok no runtime; conversor testado headless (código compila, sem pendências); RolimaRacer autopilot 22 s sem traceback, 60 FPS, nenhum quadro >16 ms.

## 2026-10-09 - Travadas do RolimaRacer: preloadScene e instrumentos de pico

- Medição (`debug-logs/travadas-20261009a`..`k`, rodadas de ~22 s, cache de shader quente): o pico de 62 ms em t≈7,5 s era o `addScene` síncrono de `HUD` (13 ms) + `Pista_MiniMap` (44 ms: convert 12, texturas 22, shaders 7). Não era shader compilado no jogo. Também `Contagem_3_2_1` (28 ms, às vezes). O pico de ~40 ms em `render.cameras` é intermitente (4 de 11 rodadas, instante aleatório), cai em `cam.buckets(Pista_1)` sem draw lento ou em `Skinning`, sem shader novo: parece espera de driver/GL, ainda aberto.
- `Range.logic.preloadScene(name)`: converte a cena no fim do quadro (shaders e texturas) sem adicioná-la; `addScene`/`replaceScene`/`addScene(asynchronous=True)` do mesmo nome só inserem a cena pronta (`KX_SceneScheduler::PreloadScene`/`TakeOrConvertScene`). Cenas não usadas são liberadas no stop da engine.
- RolimaRacer: `scripts/AddOverlayScene.py` pré-carrega suas overlays no `start()` (tela de loading ainda aberta). Resultado (`debug-logs/travadas-preload-20261009o`..`q`): nenhum quadro acima de 16 ms em 3 rodadas; antes 62 ms em todas.
- Instrumentos (só com variável ligada): `RANGE_SHADER_LOG=<arquivo>` grava cada shader criado (tempo, flags, nome); o `SPIKE` do `RANGE_PROFILE` anota draws ≥3 ms, fases `cam.*` da câmera e `texreload:<imagem>`.

## 2026-10-09 - Python: céu, destruição, FXAA/grão e quantização de rede

Prioridade 1 de `D:\AnastacioDocs\inventario\faltando_python.md`.

- `KX_WorldInfo`: `skyType`, `useSkyStars`, `starStyle`, `useSkyMoon`, `moonSize`, `moonBrightness`, `useSkyAurora`, `auroraColors`, `atmosphere*` (enums pelos nomes do RNA). A lua é uniform ao vivo; o resto recompila só o shader do world no quadro seguinte. Os valores originais voltam ao fim do jogo. Materiais de objetos mantêm o tipo de céu com que foram compilados.
- `KX_GameObject`: `fragments`, `burstSpeed`, `debrisLifetime`, `useBreakOnCollision`, `useInheritVelocity`, `impactImpulse`, `useExplodeOnImpact`, `useChainReaction`, `dentImpulse`, `useDentOnCollision`, `bendAxis`, `bendAngle`, `bendMaxAngle`, `decal`, `decalSize`, `decalLife`, `maxDecals`, `isDeformable`. Valem por instância: o `KX_DestructionManager` guarda cópias das configurações e liga ou desliga os callbacks de colisão quando os flags mudam.
- `scene.filterManager`: `fxaaEnabled`, `fxaaEdgeThreshold`, `fxaaEdgeThresholdMin`, `fxaaSubpix`, `fxaaSearchSteps`, `grainEnabled`, `grainStrength`.
- `Range.network.replicate(..., quantize={nome: (min, max, bits)})`.
- Já existiam: `light.autoShadowUpdate` e os sync/priority/net_id de rede (`replicate()`, `net_id()`). `use_interpolate` não é lido pelo runtime, então ficou sem binding.
- Verificação: build RangeEngine/RangeRuntime ok; `tools/debug/cenas/criar_cena_api_prioridade1.py` teve 73/73 checagens ok no runtime.

## 2026-10-09 - Lote 4 de auditoria: itens restantes LP/SP

- LP3 (parcial): `KX_RenderPipeline::GetRenderData` usa arrays fixos em vez de `std::vector` por quadro (mono sem alocação). Estéreo adiado.
- LP13: `KX_SoundActuator::Update` só repete `AUD_Handle_getStatus` logo após `play()`.
- Revisados e adiados: LP9, LP10, SP9, SP10, SP12, SP13, SP14, SP15 (motivos em `docs/auditoria-suspeitos.md`).
- Verificação: build RangeEngine/RangeRuntime ok; `demos/escudo.range` 10 s sem erro.

## 2026-10-09 - Lote 3 de auditoria: PY, LP, SP

- LP1: `RAS_2DFilterManager::RenderFilters` sai cedo quando nenhum filtro está `Ok()` (passes de Camera FX desligados não copiam mais a tela inteira por frame).
- LP2: dicionário de profile Python montado só em `GetPyProfileDict()`.
- LP11: `BindTextures` faz um único `MipmapTextures`.
- PY4: `RAS_Shader::SetUniformfv/iv` com valor igual não marca o shader como sujo.
- PY5: `KX_Camera` lens/fov comparam antes de `InvalidateProjectionMatrix`.
- SP2: `ReplaceMesh` sai cedo com a mesma malha única sem física.
- SP8: `FreeBlendFileData` só chama `ReloadMaterials` se uma luz da biblioteca saiu.
- Já corrigidos: PY2 (bug), PY3, SP1, SP3. Adiados/decisão: PY1, PY6, PY7, LP4-LP8, LP12, LP14, SP4-SP7, SP11. Não revisados: LP3, LP9, LP10, LP13, SP9, SP10, SP12-SP15.
- Build ok; demos/escudo.range roda 10 s sem erro. Sem A/B de tempo; LP1 pede medição no RolimaRacer após o nitro.

## 2026-10-09 - Lote 2 de auditoria: CV1/KX2, GL2, GL3, GL4, PH9

- CV1/KX2: `BL_Action` guarda `m_hasObjectIpo` no `Play()` (lista de controladores nao vazia apos `BL_CreateIPO`); `Update()` so liga `m_requestIpo` com canais de transform do objeto. Acao so de bones nao chama mais `UpdateWorldDataThread` na subarvore. Shape/material/cor seguem atualizando.
- GL2: `NET_Replicator::capture` compara o estado bruto (transform, velocidades, props) bit a bit com o anterior; igual pula serializacao e hash (mesmo resultado do protocolo).
- GL3: grade de relevancia so e reconstruida com `m_gridDirty` (objeto adicionado/removido, `hasTransform` mudou ou troca de celula).
- GL4: `ImageBase::m_imageVersion` (sobe em `calcImage`/`refresh` e em `ImageBuff` load/clear/plot); `Texture::refresh` nao reenvia quando imagem, versao, tamanho e mipmap sao os mesmos e nao ha buffer exportado.
- PH9: contador de pares do `CallbackTriggers` virou vetor ordenado reutilizado (sem no de `std::map` por par). `new CcdCollData` por par/frame continua: quem deleta e o `KX_CollisionEventManager`.
- PH6 = GL8 (ja feito).
- Cena `tools/debug/cenas/criar_cena_lote2_auditoria.py` (30 armatures com 20 filhos, cubo com acao de location, 150 caixas com sensor Collision, ImageBuff com plot): comportamento igual antes/depois (mesmos contatos, cubo anda, textura atualiza). A/B de tempo inconclusivo: variacao entre rodadas do mesmo build (Animations 0,4-1,1 ms) maior que a diferenca. GL2/GL3 so compilados, sem teste em rede.

## 2026-10-09 - Lote de auditoria: CV4, PH5, GL7, GL8

- CV4: `BL_SkinDeformer` guarda snapshot de `obmat`/`chan_mat`/`pose_mat`; tempo novo com pose identica nao refaz skinning nem reenvia VBO. Forcado, shape aplicada ou qualquer diferenca ainda refazem.
- PH5: `CcdCharacter::updateAction` so publica a transform no motion state se o ghost mudou.
- GL7: cone do Ray Gaze testa distancia e cosseno (contra `cos(limite)`) antes de `IsSelf`/propriedade/material; sem `acos` por objeto.
- GL8: Near/Radar guardam a ultima transform gravada e so chamam `WriteMotionStateToDynamics` quando muda; cache zerado em replica e reparent.
- Cena `tools/debug/cenas/criar_cena_lote_auditoria.py`: personagem cai/anda/para; Near liga com alvo perto, desliga com dono afastado e volta; Ray com cone acompanha; armature girando e parada sem erro; exit 0. Visual de skinning e FPS pendentes.
- Analisados sem mudanca (motivo na tabela): RA6, RA7, PH1, PH4, PH7, GP3-GP7. CV5/CV6 ja estavam corrigidos. CV1/KX2, GL2-GL4, PH6/PH9 ficam para tarefa propria.

## 2026-10-09 - KX4, RA8; PH8 conferido

- KX4: billboard LOD (`KX_GameObject::UpdateLod`) so chama `NodeSetGlobalOrientation`/`NodeUpdate` quando a orientacao mundial difere da desejada (>1e-5 por elemento); comparar a matriz mundial cobre pai girando. Cena `tools/debug/cenas/criar_cena_kx4_ra8.py`: orientacao fixa com camera parada, gira no frame seguinte ao mover a camera.
- RA8: `RunBatchingNode` reusa `m_batchCounts`/`m_batchIndices` do `RAS_DisplayArrayBucket` em vez de alocar dois vetores por passada. Mesma cena: `KX_BatchGroup` de 40 cubos, 41 -> 2 draws, estavel apos mover um cubo.
- PH8: `ProcessFhSprings` ja testava `body` nulo; tabela da auditoria atualizada. Sem medicao de FPS.

## 2026-10-09 - RA4: cache do stream VBO de instancing

- `RAS_InstancingBuffer` so chama `GPU_buffer_lock_stream` se a lista/ordem de slots, o pass index do material ou alguma revisao de `RAS_MeshUser` mudou; `Realloc` invalida. Apenas `RAS_NORMAL` sem sort; billboard, halo e transparencia ordenada enviam como antes.
- Revisao de `RAS_MeshUser` agora e `uint64_t` vinda de um contador atomico global (na criacao e a cada mudanca de matriz/cor/layer/pass index). Evita ABA: objeto novo reaproveitando a memoria de um removido (addObject/endObject no mesmo tick, replaceMesh, LibFree) nunca repete a revisao cacheada.
- Novo contador `instancingUploads` em `getRenderStats()`. Cena `tools/debug/cenas/criar_cena_ra4_instancing.py` (agora grava todos os frames): 1 draw o tempo todo; uploads 1 inicial, 0 em repouso, 1 ao mover (f60), mudar cor (f100), ocultar (f140) e mostrar (f180). Sem medicao de FPS.
- Observado a parte: o player nao encerra apos `bge.logic.endGame()` nessa cena; nao investigado.

## 2026-10-09 - RA5 aceito; RA4 entregue para continuidade

- Usuario declarou RA5 concluido. Roadmap, relatorio e auditoria agora registram o aceite; nao se atribui ganho de ms/FPS sem medicao.
- RA4 foi iniciado e repassado ao Claude em `docs/auditoria-handoff-claude.md`. Editor e player compilaram; o diff local ainda exige a cena/runtime antes de qualquer conclusao: revisoes por `RAS_MeshUser`, snapshot de slots/revisoes no `RAS_InstancingBuffer`, contador `instancingUploads` em `getRenderStats()` e cache somente para instancing normal sem sort. Billboards, halos e transparencia ordenada continuam enviando o VBO a cada passe. Gerador novo: `tools/debug/cenas/criar_cena_ra4_instancing.py`.

## 2026-10-09 - RA5: preparar apenas materiais com geometria ativa no passe

- Confirmado: `PrepareBuckets` chamava `Prepare` (validacao de texturas e atualizacao de luzes) e incrementava `materialBinds` mesmo sem slots ativos. Agora consulta os display-array buckets e prepara somente materiais com geometria ativa no passe atual. Preparacao continua antes de `GenerateTree`; override permanece com retorno antecipado. Sem cache entre frames ou mudanca de layout de dados.
- Gerador reutilizavel `tools/debug/cenas/criar_cena_ra5.py`: 24 cubos com materiais Principled distintos, ocultacao/retorno, saida/entrada do frustum e ocultacao total. Cena reaberta e inspecionada; player anterior/corrigido encerraram com exit code 0 e sete amostras com draws identicos (24/1/24/1/24/0/24). `materialBinds` antes: 25 em todas; depois: 24/1/24/1/24/0/24. O contador mede preparacoes neste caminho, nao binds GL efetivos. Nenhum ganho de FPS atribuido.
- Editor/player compilados com vcvars64/VSLANG=1033, incluindo dependencias do header. Primeira linkagem falhou LNK1104 porque o player da referencia ainda estava aberto; apos encerramento confirmado, segunda tentativa passou. Ollama recusou conexao; leitura direta dos efeitos de Prepare/UpdateTextures usada como fallback. Evidencias em `%TEMP%/anastacio-ra5/`. Visual, texturas dinamicas e multiplos passes de sombra/probe no jogo real permanecem para validacao. Alteracoes preexistentes nos dois repositorios preservadas; sem commit.
- Variante `ALPHA_SORT` tambem encerrou com exit code 0 e as mesmas sete amostras de draws/preparacoes da versao opaca corrigida, sem erros Python/shader nos logs. Inspecao inicial corrigida para usar nome no membership da colecao bpy; gerador da variante corrigido para `mat.alpha`, pois o Principled legado nao tem socket Alpha. Falhas restritas aos scripts temporarios. Documentacao e diff verificados.
- Estado informado pelo usuario nesta retomada: RA3 validado no jogo e integrado em `12741810`; lote GL integrado a partir de `4fc43c91` (commit local `1d2462da`). Efeitos de roda do RolimaRacer validados, commits `81d53c1`/`ee41118`; nenhuma mudanca no jogo nesta sessao.

## 2026-10-09 - GL5/GL6/GL9/GL10: auditoria GameLogic integrada

- Integrado o lote validado em worktree isolada: cache seguro de literais no Property Actuator (GL5), uma só leitura de texto no Property Sensor Changed (GL6), retorno cedo do TimeEventManager sem Timer (GL9) e menos lookups/varreduras invariantes nos sensores de teclado/mouse (GL10).
- Cena de 300 objetos, 1.800 atuadores e 300 sensores de cada tipo: seis rodadas alternadas mantiveram valores finais idênticos e reduziram a média de 1,82 para 1,26 ms/frame (-31%). GL6 e GL9 foram falsos positivos em grande parte; o relatório preserva limites e ramos não alterados em [auditoria-claude-resultados.md](auditoria-claude-resultados.md).

## 2026-10-09 - RA3: benchmark A/B isolado

- Reconstruidos dois players isolados com os mesmos objetos/headers atuais, variando apenas a chamada zsort em RAS_MeshSlot (map/sort/unmap antigo versus cache). Ambiente VSLANG/vcvars; builds e dependencias fora de build/bin. Isso isola ativacao do cache, sem alegar baseline historico completo. Fontes C++ e trabalho do Claude preservados.
- Copia da cena aprovada com `tools/debug/cenas/preparar_benchmark_ra3.py`: post_draw conta frames, movimento por tempo real, 1280x720, vsync OFF, limites logica/render 10000 Hz, 3 s warmup + 10 s medidos. Tres rodadas por versao/modo, alternadas; 12 runtimes exit 0/END e sem erros Python/shader. Pilotos limitados descartados; diferencial anterior reexecutado com PASS.
- Medianas sem/com cache: repouso 0,6498/0,6497 ms; movimento 0,6225/0,6336 ms. Faixas sobrepostas e variacao alta: ganho/regressao inconclusivos. Profiling separado em repouso passou, mas draw.mesh_slot inclui mais que zsort e nao isola seu custo. Resultados completos, limites e evidencias no [plano RA3](ra3-transparencia-plan.md) e `%TEMP%/anastacio-ra3-benchmark/`.
- Usuario autorizou RolimaRacer/Pista_1; preparada e aberta copia temporaria com caminhos absolutos, sem salvar sobre o original. Visual do jogo real e casos adicionais continuam pendentes. Sem commit.

## 2026-10-09 - RA3: execucao no RolimaRacer/Pista_1

- O jogo original encerrava apos cerca de 20 s porque continha acidentalmente `audit_work.py`: 27 controladores `audit_py` e sensores `audit_always` chamavam `Range.logic.endGame()`. Copia de seguranca criada ao lado do jogo; a instrumentacao foi removida e a cena inicial restaurada para `0_SCN_System` (a limpeza inicial tinha salvo `Speed_FX` como ativa, produzindo tela cinza).
- O player atual carregou o fluxo `0_SCN_System` -> Loading -> `Pista_1`, com `Contagem_3_2_1`, HUD e minimapa. Uma copia de teste no diretorio do projeto solicitou Pista_1 ao BrainCore, preservando caminhos relativos dos componentes; o usuario confirmou que ficou rodando. A tecla I foi enviada apos a carga para testar o piloto automatico, sem inferir visual por log.
- Isto confirma abertura estavel da pista no jogo real e remove o fechamento artificial; nao mede FPS nem substitui inspeção visual detalhada de fumaça/transparencia e dos casos adicionais do plano.
- Revisao final simplificou `UpdateSize`: o VBO ja invalida os centros de poligono, e esta invalidacao propaga a ordem do IBO. Editor/player foram recompilados depois disso; o diferencial MSVC passou novamente (9.600 ordenacoes, 2.005+ comparacoes e retry map/unmap) e a cena automatica concluiu 240 frames, exit 0, sem erros Python/shader.

## 2026-10-09 - RA3: aceite visual da cena controlada

- Usuario confirmou a cena corrigida como correta apos esclarecer T: alterna o objeto esquerdo entre 9 e 5 camadas e restaura a topologia original. Aceite visual registrado no plano, roadmap e relatorio vigente.
- Diferencial/build/runtime ja passaram. Validacao no jogo real e benchmark continuam pendentes; casos adicionais ausentes da cena nao foram considerados aprovados. Nenhum commit nesta etapa.

## 2026-10-09 - RA3: primeira peca do cache de zsort

- Usuario confirmou a cena de referencia adequada para comparacao. Gerador `tools/debug/cenas/criar_cena_ra3_transparencia.py`: ALPHA_SORT, objetos compartilhando malha, duas cameras, movimento/escala negativa, deformacao e substituicao de topologia; controles Opaque/Alpha/Clip/Add. Inspecao bpy e runtime com marcador END passaram.
- Cache no RAS_DisplayArrayStorage representa a ultima direcao efetivamente escrita no IBO compartilhado. Comparacao exata; sorter/comparador preservados. Posicoes, topologia, recriacao/redimensionamento e mapeamento invalidam. FlushIndexMap retorna sucesso do unmap; falhas nao validam o cache.
- Teste isolado MSVC extrai sorter/cache reais com adaptadores minimos e map/unmap simulados: 9600 ordenacoes de referencia e mais de 2000 comparacoes passaram; 1000 chamadas repetidas nao acrescentaram maps apos a primeira. Nao comprova OpenGL real, mathfu, visual ou FPS.
- Editor/player compilados com VSLANG/vcvars. Primeira ligacao do editor falhou LNK1104; ausencia de processo conferida e repeticao passou. Player corrigido terminou 240 frames, exit 0, sem erros Python/shader. Referencia/detalhes em [plano RA3](ra3-transparencia-plan.md).
- Comparacao visual da versao corrigida, jogo real e benchmark pendentes. Sem commit. A copia tentada do player anterior ocorreu depois da ligacao: nao e baseline binario valido.

## 2026-10-09 - RA3: planejamento com checagem visual obrigatoria

- Pedido do usuario incorporado no [plano RA3](ra3-transparencia-plan.md): referencia visual antes de mudar C++, cache em peca pequena, diferencial/build/runtime, comparacao visual antes/depois no player real e medicao separada. Sem avaliacao visual, item permanece pendente.
- Roteiro cobre faces sobrepostas, IBO compartilhado entre objetos com rotacoes diferentes, movimento/escala negativa, troca de camera, geometria/topologia e empates. Materiais de controle e passes adicionais exigem conferir flags/caminho efetivo; ALPHA_SORT e configuracao explicita do caso principal. Map/unmap e recriacao do storage fazem parte dos testes de validade.
- Planejamento e documentacao apenas; nenhuma cena gerada, mudanca C++ ou benchmark nesta etapa. Proxima acao: preparar e executar a cena de referencia para avaliacao do usuario.

## 2026-10-09 - RA3: diagnostico da ordenacao e do IBO compartilhado

- Retomada apos RA2/GP8. `RAS_MeshSlot::RunNode` mapeia o IBO antes de `SortPolygons`; este conserva centros de poligonos, mas cria vector de PolygonSort e executa std::sort por chamada. `FlushIndexMap` desmapeia apos escrever todos os indices. Nao existe teste de repouso nesse caminho.
- O storage pertence ao display array, compartilhado entre slots; cache por objeto permitiria usar a ordem deixada por outro objeto. A chave deve representar a ultima ordem efetivamente escrita no buffer compartilhado. O algoritmo usa apenas a direcao Z da transformacao view x object para comparar profundidades: translacao nao altera a ordem. Posicoes/topologia e recriacao do IBO exigem invalidacao independente; falha de map nao pode validar o cache.
- Refinada a alegacao sobre sombras: RunNode ignora zsort com shader override; BucketManager desliga override para sombras alpha nao-variance, permitindo esse caminho. Nao ocorre em todas as sombras.
- Plano registrado no roadmap para uma primeira peca autocontida, preservando algoritmo e empates, com diferencial para slots/cameras alternados, geometria, recriacao e falha de map, seguido de build/runtime. Apenas leitura e documentacao nesta etapa; sem mudanca C++, benchmark ou ganho alegado. Skill do Claude modificada anteriormente e artefatos nao relacionados preservados.

## 2026-10-09 - Consolidacao KX14 e RA2/GP8 em commit

- Consolidado o cache de Text-Res/estado espacial dos speakers, reutilizacao do produto view x object, Damage seletivo/cache do contador e nome AnastacioRuntime nos textos do dialogo/log Windows. Builds editor/player e testes registrados nas entradas abaixo; player final apos ajuste de nome encerrou com exit code 0 e mesmas seis amostras dent/reset. Inicio do log atualizado confirmado.
- Validacao documental e diff sem erros. Benchmark de FPS, visual e audio no jogo real permanecem pendentes; matrizes inversas continuam por draw. Artefatos e mudancas nao relacionados permanecem fora do commit.

## 2026-10-09 - RA2/GP8: Damage seletivo e contador por programa

- `GPU_material_use_damage` consulta pass e localizacao do uniform no shader linkado; `BL_BlenderShader::UpdateObjectMatrix` so faz dynamic_cast do deformer se o contador Damage esta ativo. Nao conserva ponteiro de deformer nem depende de tipo de material no editor; reload consulta o novo GPUMaterial.
- `GPU_material_bind_damage` usa o helper existente `GPU_shader_uniform_int_cached` para count. Unico escritor desse uniform confirmado por busca; cache pertence ao GPUShader e preserva materiais que compartilham programa, transicoes hit -> zero e programa recriado. Arrays de hits/strength continuam enviados por chamada com count positivo, inclusive quando hits mudam mantendo a contagem.
- Teste C++ extraiu o binder antes/depois e o helper cached real, com estado/GL simulados. 6000 draws diferenciais com dois materiais compartilhando programa: count/arrays finais iguais, arrays com mesma quantidade de envios; contador 6000 -> 3001, sendo 3000 draws em repouso -> 1. Programa novo, sem uniform e sem shader passaram. Sem medida de FPS.
- Editor/player compilados com vcvars64/VSLANG=1033; header GPU recompilou dependencias. Primeira linkagem do player falhou LNK1104; destino ausente/gravavel e processo ausente conferidos, segunda linkagem passou. Sem crash de layout de header.
- Skill `anastacio-cena-de-teste` aplicada: gerador existente `tools/create_damage_marks_test.py` adaptado em `%TEMP%/anastacio-ra2-damage/make.py`, com objeto sem deformer compartilhando material Damage e controlador de dent/reset. Cena gerada e reaberta/inspecionada: material compartilhado, no Damage, Dent, camera e pulso/modulo confirmados. Runtime final exit code 0; tres dent e tres reset aceitos. Logs sem erro de shader; avaliacao visual no jogo real pendente.
- Erro inicial do teste: script temporario chamado `inspect.py` ocultou modulo padrao importado pelo NumPy; falha `No module named bpy` seguida de crash em AUD_initPython. Renomeado para `verify_scene.py`, runtime passou. Nenhum clean rebuild necessario: causa identificada no log como colisao de modulo do teste, nao layout C++.
- Usuario apontou nome RangeRuntime no dialogo. Textos fixos em `GamePlayer/GPG_ghost.cpp` (titulo/mensagem de crash e inicio do log Windows) atualizados para AnastacioRuntime; arquivo de log e variavel RANGE_NO_CRASH_DIALOG preservados. Executavel ja era AnastacioRuntime.exe; este era um texto legado.
- Evidencias em `%TEMP%/anastacio-ra2-damage/`: `before.c`, `after.c`, `damage_test.cpp`/`.exe`, `make.py`, `verify_scene.py`, `test.range`, `inspection.json`, `result.json`, `runtime-valid.txt`. Alteracoes KX14 e primeira peca RA2 preservadas, sem commit. Matrizes inversas continuam por draw; cache adicional depende de justificativa por medicao.

## 2026-10-09 - RA2: produto view x object compartilhado dentro do draw

- Retomada apos KX14; alteracoes locais de texto/speaker preservadas e sem commit. `BL_BlenderShader::UpdateObjectMatrix` delega as matrizes a `GPU_material_bind_uniforms`. Confirmadas ate tres multiplicacoes identicas de view x object quando os builtins local-to-view, normal e inversa coexistem.
- Produto calculado uma vez por chamada, somente com viewmat e algum desses builtins. Inversas, transposta e uploads permanecem no caminho original; sem estado novo, header alterado ou cache entre draws. Objeto, camera, passes de sombra/reflexao e matriz explicita de halo/billboard continuam entradas atuais de cada chamada.
- Teste C temporario extraiu as funcoes anterior/corrigida, com estruturas/API GPU simuladas e helpers matematicos controlados (nao os helpers Blender). 6400 casos diferenciais: todas as 16 combinacoes de builtins de matriz, view nula, info de particulas nula, translacao, shear, escala negativa e matriz zero. Uniforms capturados identicos byte a byte; inversas com contagens iguais; produtos 8400 -> 4900. Primeira compilacao do harness falhou por faltar `true` no stub; definicao adicionada e compilacao/execucao passaram.
- Editor/player compilados com vcvars64/VSLANG=1033. Cena existente e previamente inspecionada do KX11 executada pelo player atualizado com exit code 0: 22 amostras iguais a `after-final.json`, incluindo movimento de camera/luz e escala. Teste funcional sem comparacao visual; nao mede FPS nem a reducao das multiplicacoes dentro desse runtime.
- Damage (RA2/GP8): `GPU_material_bind_damage` retorna antes do upload se damagecountloc == -1; portanto nao ha envio de count=0 para materiais sem o uniform. O dynamic_cast em BL_BlenderShader ocorre antes desse retorno e continua por objeto; materiais com Damage ainda enviam count por draw. Cache de RA1 usa helpers cached explicitos, nao cobre genericamente esses uploads. Esta parte fica para a proxima peca, assim como eventual cache de inversas que exigiria validar todas as entradas e o estado de programas compartilhados.
- Evidencias em `%TEMP%/anastacio-ra2/`: `before.c`, `after.c`, `matrix_test.c`/`.exe`, `runtime-result.json` e logs de runtime. Ganho de tempo/FPS e visual no jogo real pendentes. RA2 parcial, sem commit.

## 2026-10-09 - KX14: cache de Text-Res e estado espacial dos speakers

- KX11 e registros KX12 commitados em `c3a1daf6` (`perf: cache seletivo de transformacao e cone das luzes KX11`). KX13 conferido: travessia direta dos filhos ja corrigida; nenhum novo trabalho nesse item.
- `KX_FontObject::UpdateTextFromProperty` guardava `m_resolution` (float) em `m_res` (string), invocando a atribuicao de um caractere e frustrando o cache. Agora le `Text-Res` uma vez e guarda o texto, inclusive entradas invalidas. So tenta `std::stof` quando o texto muda; falhas preservam a resolucao. Uma propriedade constante deixa de reaplicar a resolucao a cada frame, conforme o cache textual previsto; alteracoes de `Text` continuam pelo caminho existente.
- Teste C++ extraiu os metodos anterior/corrigido com propriedades simuladas e a conversao real `std::stof`. Em 6000 updates diferenciais (numericos, invalido, overflow, mudanca de texto e remocao da propriedade), resolucao/texto coincidiram. Conversoes 6000 -> 6; excecoes 2000 -> 2. Cena reaberta/inspecionada e player com exit code 0: 16 amostras confirmaram repouso, mudancas, preservacao da resolucao em entradas invalidas e remocao/recriacao da propriedade.
- `KX_Speaker` conserva os 10 floats de posicao/velocidade/orientacao relativos a camera, com validade independente. O helper compara bytes e chama apenas setters cujos valores mudaram; so conserva dados aceitos pela API, permitindo nova tentativa apos falha. `play()` e `ProcessReplica()` invalidam os caches, inclusive se o endereco de um handle for reutilizado. Culling/3D math, consulta de status, efeitos e outros parametros de audio continuam no caminho existente.
- Confirmado no backend OpenAL que cada setter espacial trava o device e chama `alSourcefv`; backend Software apenas atribui dados. Teste do helper extraido, com setters simulados: 3000 chamadas em repouso -> 3, mais transicoes, falha/retry e invalidacao de handle passaram. Cena com WAV mono de 4 s empacotado, speakers 3D/2D e template inativo: movimento de speaker/camera, rotacao, pausa/retomada, stop/play e replica. Reaberta/inspecionada; runtime exit code 0, 12 amostras com tempos de reproducao esperados, replica ativa e log sem erros. Tentativas iniciais do gerador usavam objeto ativo para `addObject`; corrigido para template em camada inativa, conforme a API. Estes dados nao substituem avaliacao auditiva do posicionamento/Doppler.
- Particulas: `RAS_ParticleBuffer::SetModelMatrix` apenas copia 16 floats na CPU; o upload do model ocorre depois no draw. Nenhuma mudanca nessa parte de KX14. Editor/player compilados com vcvars64/VSLANG=1033 apos mudanca do header do speaker; dependencias afetadas recompiladas e runtime sem crash.
- Evidencias em `%TEMP%/anastacio-kx14/`: `font_cache_test.cpp`/`.exe`, `make.py`, `test.range`, `verify_scene.py`, `inspection.json`, `result.json`; `audio_cache_test.cpp`/`.exe`, `make_audio.py`, `audio.range`, `verify_audio.py`, `audio-inspection.json`, `audio-result-valid.json` e `audio-runtime-valid.txt`. Reducao de trabalho comprovada nos testes isolados; ganho de FPS/tempo e visual/audio no jogo real nao medidos. KX14 sem commit; usuario pediu encerrar esta conversa apos o item atual. Proxima retomada: RA2, pois RA1 ja consta corrigido.

## 2026-10-09 - KX11: cache seletivo de transformacao e cone implementado

- `GPULamp`, struct privada em `gpu_material.c`, guarda a matriz de entrada, escala e validade. `GPU_lamp_update` normaliza/copia/inverte somente quando a entrada muda (comparacao exata dos 16 floats); `GPU_lamp_update_spot` conserva o cosseno enquanto o angulo permanece igual. Blend continua calculado a cada chamada. Inicializacao pelo Blender invalida ambos os caches; nao houve mudanca em header ou DNA.
- Layer/hide continuam atribuídos por chamada, assim como escalas Hemi/Spot e dimensoes Area (inclusive alteracoes de `Lamp` sem movimento). `gpu_lamp_calc_winmat` continua chamado quando ha shadow buffer, preservando o comportamento das matrizes compartilhadas com Point/CSM. Cores/atenuacao e Static Split nao foram alterados.
- Teste C temporario extraiu as duas funcoes do HEAD anterior e da fonte corrigida. Em 5000 atualizacoes diferenciais (5 tipos), comparou transformacoes normalizadas/inversas, posicao/direcao, escalas, Area, layer/hide, cone e projecao apos sobrescrita simulada. Incluiu translacao, rotacao, escala, angulo/blend, dimensoes/shape Area, invalidacao e matriz zero. Todas passaram; normalizacoes/inversas 5000 -> 30 e cossenos do cone 5000 -> 15. Helpers matematicos e projecao sao substitutos controlados neste teste, nao validacao da GPU ou medida de FPS.
- Cena controlada com material Principled, 2 meshes e 5 luzes (Point Auto Shadow/culling, Spot com sombra, Sun com CSM, Area e Hemi), criada e reaberta/inspecionada pelo editor. Executou por 120 ticks alterando posicao/escala, cone/blend, visibilidade, camera e cor/energia/distancia. Player anterior foi recompilado a partir do C original mantendo as outras correcoes; ambas as execucoes terminaram com exit code 0 e 22 amostras identicas de estado/contadores de sombras. Fonte corrigida restaurada byte a byte e produtos finais recompilados.
- Evidencias em `%TEMP%/anastacio-kx11/`: `make.py`, `test.range`, `verify_scene.py`, `inspection.json`, `cache_test.c`/`.exe`, `before.json`, `after.json` e logs de runtime. Editor/player compilados com vcvars64/VSLANG=1033; primeira linkagem do editor falhou com LNK1104, destino verificado ausente/gravavel e segunda tentativa passou. Visual real e benchmark de FPS permanecem pendentes; nenhum ganho percentual de FPS alegado. Sem commit.

## 2026-10-09 - KX12: UpdateBuckets verificado sem nova correcao

- `KX_Scene::RenderBuckets` chama `KX_GameObject::UpdateBuckets` para os objetos do passe. Matriz e front face so sao atualizados com `DIRTY_RENDER`; `KX_Mesh::UpdateBitmapText` retorna cedo quando o texto permanece igual. Os setters de camada, pass index e cor apenas atribuem dados CPU.
- `RAS_MeshUser::ActivateMeshSlots` preenche a lista de slots ativos para renderizar. `RAS_BucketManager` esvazia essa lista depois do passe por `RemoveActiveMeshSlots`; pular a ativacao para objetos estaticos retiraria esses objetos de passes posteriores. Nao foi identificado trabalho caro redundante que justifique novo cache neste item.
- KX12 classificado como verificado por leitura, sem alteracao C++, build ou benchmark novo. Nenhum ganho de performance atribuido a esta auditoria; KX11/RA9 permanece pendente. Documentacao validada com `tools/check_docs.py`.

## 2026-10-09 - KX11/RA9: atualizacao de luz e limites do cache

- `KX_ShadowRenderer` chama `UpdateDistanceCulling` e `KX_LightObject::Update` para cada luz antes das sombras. `RAS_OpenGLLight::Update` chama os quatro setters GPU; `GPU_lamp_update` normaliza a matriz, inverte e recalcula a projecao quando ha shadow buffer; `GPU_lamp_update_spot` recalcula o cosseno. Cores e atenuacao apenas escrevem dados CPU neste caminho; nao sao chamadas GL/uniforms por objeto.
- Um retorno antecipado baseado apenas em transformacao/parametros da luz nao basta: `GPU_lamp_shadow_point_face_bind` escreve `winmat` para as faces Point; `GPU_lamp_shadow_buffer_bind_matrices` escreve view/win para CSM. Area tambem consulta dimensoes em `Lamp`, e hide depende do culling da camera. Uma futura correcao deve separar o cache dos dados da luz da restauracao das matrizes usadas pelas sombras e preservar essas dependencias.
- A parte de RA9 sobre `dynamicCasterSet` e restrita a Static Split: o set e declarado por luz, mas so recebe casters quando `useStaticSplit` esta ativo. Nao e a reconstrucao do mapa Auto Shadow corrigida no KX10.
- Diagnostico por leitura de codigo, sem alteracao C++ ou alegacao de ganho. Medicao isolada e implementacao de cache seletivo continuam pendentes no roadmap. Documentacao conferida com `tools/check_docs.py`.

## 2026-10-09 - KX10: benchmark antes/depois com ganho medido

- Cena sintetica estatica: 1600 meshes com material, sem colisao, 16 Point com Auto Shadow e alcance 50, camera mirando a cena, Sun, 640x360, vsync OFF e logica a 1000 Hz (limite que ainda introduz espera). Gerador reutilizavel `tools/debug/cenas/criar_cena_benchmark_kx10.py`, derivado dos testes existentes. Cena reaberta e inspecionada: contagens, materiais, sombras/Auto, camera, modulo/funcao e pulso confirmados.
- Comparacao isolou o KX10: compilado temporariamente o CPP anterior, mantendo KX6/KX7; restaurado o CPP corrigido e recompilado `RangeRuntime` com vcvars64/VSLANG=1033. Tres rodadas por versao, cada uma com 3 s de aquecimento e 10 s medidos, profiler desligado: antes 704,3 / 701,9 / 717,9 FPS; depois 899,3 / 903,5 / 908,6 FPS. Medianas 704,3 -> 903,5 FPS (+28,3%); periodo medio correspondente 1,420 -> 1,107 ms. Todas as rodadas encerraram com exit code 0 e mantiveram shadowPasses/lightsShadowUpdated em zero no intervalo medido.
- Rodada separada por versao com profiler existente: media de `render.shadows` apos aquecimento 0,613 -> 0,194 ms (-68,3%, aproximadamente 0,419 ms poupados). 58/75 janelas de 120 frames. FPS acima vem das rodadas sem profiler. Rodadas agrupadas por versao, sem alternancia; resultado limitado a esta carga estatica sintetica, nao e previsao para o jogo real ou sombras continuamente invalidadas.
- Evidencias em `%TEMP%/anastacio-kx10-bench/`: `bench.range`, `inspection.json`, `before-1..3.json`, `after-1..3.json`, logs `before-profile.txt`/`after-profile.txt` e `summary.json`. Fonte corrigida conferida byte a byte com backup; player final compilado com KX10. Spot, deformadores, layers/parametros e visual real continuam pendentes. Sem commit.

## 2026-10-09 - KX10: mapa de casters somente na invalidacao de Auto Shadow

- `AutoShadowStillValid` consulta o mapa persistente da luz e conta casters no snapshot atual; so cria/substitui um `unordered_map` quando a sombra invalida. Preservados filtros de layer/alcance, tolerancia de transformacao, parametros da luz e invalidacao por deformadores. O snapshot de `BuildShadowCullCache` ja e compartilhado entre luzes/passadas no escopo de sombra do frame; varredura por frame e por luz permanece para detectar mudancas. Sem cache entre frames novo.
- `RangeRuntime` compilou com vcvars64/VSLANG=1033. Cena `%TEMP%/anastacio-kx10/test.range` com Point Auto Update, gerador `make.py` e inspecao `verify_scene.py`; `inspection.json` confirmou camera, luz, Auto Update, modulo/funcao e material. Player encerrou com exit code 0 antes e depois do patch. `before.json` e `after.json` tem 18 amostras identicas: 0 passadas em repouso e 6/1 luz apos movimento, saida/entrada do alcance, ocultar/mostrar, escala, movimento da luz e remocao do caster; volta a 0 apos cada evento.
- Removida a construcao/destruicao do mapa no caminho valido por inspecao de codigo; ganho de tempo/FPS nao medido. Spot, deformadores, layers, parametros e visual no jogo real ainda pendentes. KX10 parcial: custo da varredura permanece. KX6/KX7 e demais alteracoes locais preservadas, sem commit.

## 2026-10-09 - KX9: revisao da correcao existente e teste de frustum

- `KX_Camera::UpdateView` ja corrigido no commit `6d8c640d`: compara os 16 elementos de modelview, marca mudanca ao recalcular projecao e so entao liga `frustumDirty`. `ExtractFrustum` reconstrui sob demanda e limpa a flag. Atualizada a linha desatualizada da auditoria; nenhuma alteracao C++ nesta rodada. Culling de objetos continua por frame.
- Cena `%TEMP%/anastacio-kx9/test.range`, gerador `make.py`, inspecao `verify_scene.py` e resultados `inspection.json`/`result.json`. Camera, modulo, funcao e pulso conferidos; player encerrou automaticamente com exit code 0. Consultas `pointInsideFrustum` estaveis em repouso: origem e ponto lateral dentro; mover camera +1000 em X colocou ambos fora, retornar colocou ambos dentro. Lente 16 para 120 colocou ponto lateral fora, mantendo origem dentro; restaurar 16 recuperou classificacao original.
- Teste confirma resposta funcional de modelview/projecao; nao mede numero de reconstrucoes nem ganho em ms/FPS. Stereo, Camera FX e visual no jogo real pendentes. KX6/KX7 e demais alteracoes locais preservadas, sem commit.

## 2026-10-09 - KX8: Auto World Sun sem invalidacao continua reproduzida

- Auditoria de `UpdateAutoWorldSun`: `SG_Node::SetLocalPosition` e `SetLocalOrientation` ja ignoram valores iguais; a recaptura do World compara assinatura (incluindo direcao do sol) antes de `ForceUpdate`. Nenhuma mudanca C++ neste item.
- Cena temporaria `%TEMP%/anastacio-kx8/test.range`, gerador `make.py` e inspecao `verify_scene.py`: Auto World Sun ligado, camera e controlador MODULE conferidos em `inspection.json`. Player encerrou com exit code 0 e escreveu `result.json`. Frames 160/175 e 330/345: `sceneNodeUpdates`, `transformSyncs` e `meshMatrixChanges` zerados. Ao mover camera x=4 para x=8, sol acompanhou +4 em X, mantendo orientacao.
- A primeira execucao falhou porque o script temporario `inspect.py` ocultou o modulo padrao usado por numpy; renomeado para `verify_scene.py`, execucao passou. Nao foi erro de build/engine.
- Evidencia limitada a transformacoes em cena controlada; sombras com cascatas, sol com parent, alteracao de hora/direcao e visual no jogo real pendentes. Sem alegacao de ganho em ms/FPS. KX6/KX7 preservados, sem commit.

## 2026-10-09 - KX7: slow parent dorme no ponto fixo

- `KX_SlowParentRelation` compara exatamente posicao, escala e orientacao antes/depois da interpolacao. Resultado igual deixa de reagendar e de propagar `parentUpdated`. Primeira chamada preserva o reagendamento inicial; mudancas no pai/filho reativam pelo scene graph. Formula mantida, sem epsilon.
- `RangeRuntime` compilou. Cena temporaria `%TEMP%/anastacio-kx7/test.range` inspecionada via bpy e executada ate encerramento automatico: filho convergiu para x=4, retomou ao mover pai e convergiu para x=8. Frames 160/175 e 330/345: `sceneNodeUpdates`, `transformSyncs` e `meshMatrixChanges` em 0; frame 182: x=7.9375 com atualizacoes ativas. Evidencias `inspection.json` e `result.json` na mesma pasta.
- Translacao/repouso/retomada validados; rotacao/escala, visual no jogo real e ganho em ms/FPS pendentes. KX6 preservado, sem commit.

## 2026-10-09 - KX6: anexos de osso dormem com a armature parada

- `BL_ArmatureObject::UpdateTimestep()` agora agenda os filhos com relacao de osso quando uma acao, constraint actuator ou `armature.update()` avanca a pose. A relacao deixou de se reagendar incondicionalmente; armas e acessorios de uma armature ociosa nao percorrem mais sua subarvore a cada frame.
- A relacao ainda marca os descendentes quando executa, preservando anexos ligados ao objeto preso ao osso. `RangeRuntime` recompilou; falta apenas a conferencia visual no jogo real de um objeto preso a osso durante uma animacao.

## 2026-10-09 - KX13: animacao percorre filhos sem alocar vetor temporario

- Os passes de pose e de deformer de `KX_Scene` agora visitam diretamente os filhos de `SG_Node`, preservando a travessia por links sem objeto e encerrando assim que encontra um filho que exige pose. Armatures com muitos filhos deixam de alocar e preencher dois vetores por atualizacao.
- A investigacao tambem descartou a parte de strings do suspeito: `KX_AnimationEventManager::EventCall` armazena `const char*`; a conversao para a string Python so ocorre quando ha evento e callback a chamar.
- `RangeRuntime` recompilou com os warnings preexistentes de ordem de inicializacao e variavel nao usada em `KX_Scene.cpp`.

## 2026-10-09 - KX5: probe nao atualiza animacao seis vezes durante a captura

- A simulacao ja atualiza poses e deformers antes do pipeline de render. `KX_TextureRendererManager` deixou de chamar `UpdateAnimations()` dentro do loop de faces da probe; assim `setHalfAnimations()` continua alternando uma vez por passo, e uma probe cubica nao reavalia a mesma animacao ate seis vezes.
- A selecao de LOD por face foi mantida. A distancia correta para uma reflexao e a distancia da probe, portanto substituir a malha quando ela difere da camera principal e necessario para a imagem capturada.
- `RangeRuntime` recompilou. A confirmacao visual de uma probe atualizada com um objeto em `setHalfAnimations()` permanece para teste no jogo real.

## 2026-10-09 - CV5/CV6: shape keys paradas nao deformam a malha outra vez

- `BL_Action` pede nova deformacao apenas quando a avaliacao e os blends alteram algum `KeyBlock::curval`. `BL_ShapeDeformer` conserva os coeficientes usados anteriormente; curvas em hold deixam de chamar `BKE_key_evaluate_relative`, reskin e upload da malha a cada frame.
- `LoadShapeDrivers()` so habilita `BKE_animsys_evaluate_animdata` e `ForceUpdate()` se a key copiada tiver curvas de driver. Uma armature pai sem driver nao aciona esse caminho.
- `RangeRuntime` recompilou. A cena temporaria criada para medir no player confirmou a estrutura (acao, controlador, camera 16 mm, Sun e materiais contrastantes), mas o player desta sessao encerrou antes de executar o primeiro controlador e nao gerou marcador; a medicao em runtime permanece pendente.

## 2026-10-09 - CV7/CV8: objetos sem acao ativa deixam a atualizacao por frame

- `GetActionManager()` nao registra mais o objeto apenas porque um getter Python consultou nome, frame ou estado da acao. `PlayAction()` so adiciona a lista depois que iniciou uma layer com sucesso.
- Ao fim de `KX_Scene::UpdateAnimations`, depois de disparar eventos, objetos comuns sem nenhuma layer ativa saem de `m_animatedlist`; por isso deixam de gerar task e de entrar em `m_animNeedsUpdateCache` nos frames seguintes. Armatures permanecem na lista, pois constraints e deformers podem precisar de pose mesmo sem uma acao KX.
- Regressao controlada no `AnastacioRuntime.exe`: uma acao one-shot chegou a `x=4.000`, terminou, foi iniciada de novo e chegou a `x=3.556` antes de terminar (`PASS=True`). A mudanca elimina o trabalho ocioso, mas esta rodada nao mediu tempo de CPU numa cena grande.

## 2026-10-09 - PH3: deformer de soft body só invalida a malha quando ela mudou

- `KX_SoftBodyDeformer::Apply`: compara exatamente cada posição e normal de saída antes de escrever o array; `NotifyUpdate` recebe somente os atributos que mudaram. AABB deixa de ser percorrido, reinicializado e invalidado quando nenhuma posição mudou. Não há limiar nem estado artificial de sono: uma deformação real continua atualizando e subindo ao VBO.
- Medição temporária com grade triangular de 6 561 nós, câmera 16 mm, materiais contrastantes e Sun: com gravidade zerada o solver ainda altera nós e, corretamente, manteve `updateNotifies=1` e `boundsPushes=1` por frame (física ~7,5 ms). Após `suspendDynamics()`, os frames estáveis tiveram ambos os contadores em 0; a física ficou ~5,1 ms, mostrando que o custo do solver é independente do envio da malha.
- Correção complementar do defeito visual: pose matching não é criado para mesh planar, pois Bullet inverte uma matriz singular e a malha cresce sem limite. `soft_body_test.py` passou 16/16 no runtime recompilado.

## 2026-10-09 - Cache de uniforms de luz e sombra no GPUShader (GP1/GP2/RA1 corrigidos)

- `GPU_shader_uniform_vector_cached` / `GPU_shader_uniform_int_cached` (`gpu_shader.c`): guardam o último
  valor enviado por location dentro do `GPUShader` (os programas são compartilhados entre materiais pelo
  shader_cache) e pulam o `glUniform` quando o valor não mudou.
- `GPU_material_bind_shadow_lamps` e `GPU_material_bind_scene_lights` usam essas funções para persmat, bias,
  point, enabled, sampler das sombras e as 11 uniforms das luzes de cena. Os binds de textura de sombra
  continuam a cada draw, porque outros draws reusam as unidades.
- Medido na cena `tools/debug/cenas/criar_cena_luzes_sombra.py` (3 spots com sombra, 164 draws por frame com os cubos visíveis):
  `lightUniforms` de ~902 para ~334 por frame. RolimaRacer não muda (já era 0). O script da cena criava o plano no
  cursor 3D (acima dos cubos, que ficavam escondidos); agora o plano vai para a origem e os cubos são vermelhos.

## 2026-10-09 - Contador de uniforms de luz (GP1/GP2/RA1 medidos)

- Novo contador `lightUniforms` em `bge.logic.getRenderStats()` (`CM_WORK_LIGHT_UNIFORMS`): chamadas GL de
  `GPU_material_bind_shadow_lamps` e `GPU_material_bind_scene_lights` por frame. Também entra no detector
  `tools/debug/auditar_trabalho_repetido.py`.
- O detector aceita `-` no lugar da cópia: põe o medidor só na memória do editor aberto (sem `-b`) e não salva.
  Assim os imports `scripts.*` dos componentes continuam resolvendo, o que não acontecia na cópia salva fora da
  pasta do jogo.
- Medição: 0 no RolimaRacer em corrida (~400 draws), que não tem lâmpada com sombra em buffer; no COMPAT as luzes vão
  por `gl_LightSource`. Na cena nova `tools/debug/cenas/criar_cena_luzes_sombra.py` (41 malhas com Principled, 3 spots
  com sombra): ~880 GL por frame, ~22 por draw, repetidas com a cena parada.
- O detector também registra `lightBinds`. Foi ele que mostrou que a primeira versão da cena não tinha shader: sem
  `use_shading_nodes` o Principled cai nos nós antigos, o material fica sem programa e nada é desenhado.

## 2026-10-08 - Varredura de trabalho repetido e os 8 bugs de correção encontrados

- [auditoria-suspeitos.md](auditoria-suspeitos.md): varredura por leitura de código de Converter, Ketsji/SceneGraph,
  Rasterizer, Physics, GameLogic/Network/VideoTexture, Python, laço principal/filtros/ImGui/áudio, gpu e
  spawn/LibLoad. Suspeitos classificados por gravidade (0 = bugs de correção, 1-4 = custo); nada medido ainda.
- `KX_GameObject::RemoveRessources`: quando um material da malha vinha da biblioteca liberada, o `break` só
  saía do laço interno e o externo seguia iterando `m_meshes` já limpo por `RemoveMeshes()` (UB no `LibFree`).
  Agora retorna nos dois ramos. `RangeEngine` compilou; sem teste de `LibFree` em jogo.
- `CcdPhysicsEnvironment::ProcessFhSprings`: desreferenciava `body` antes do teste de nulo; com algum objeto
  Fh na cena, sensores e personagens (sem rigid body) derrubavam a engine. Agora pula `body` nulo.
- `KX_GameObject::ReplaceMesh` com física: as cópias compartilham o `CcdShapeConstructionInfo`, e
  `ReinstancePhysicsShape` sem `dupli` refazia o shape de todas elas. Agora passa `dupli=true`, como o
  `reinstancePhysicsMesh(dupli=True)` do Python. Compilou; falta conferir em jogo.
- `KX_Scene::AddNodeReplicaObject`: reconstruía a navmesh do original a cada cópia e a cópia ficava sem
  navmesh (`ProcessReplica` zera `m_navMesh`). Agora constrói a da cópia.
- `worldOrientation[i] = ...` (mathutils, `MATHUTILS_MAT_CB_ORI_GLOBAL`) gravava a orientação local.
- Texto bitmap 2.4x: cada cópia registrava uma malha duplicada no conversor que só saía no fim da cena.
  O objeto guarda essas malhas (`m_bitmapTextMeshes`) e `NewRemoveObject` as desregistra.
- `KX_GameObject::UpdateComponents`: os dois ramos eram iguais e o activity culling sempre parava os
  componentes. Agora só para com a opção Components ligada; outras suspensões continuam parando.
- `RAS_2DFilter`: offsets de amostragem (`ge_TextureCoordinateOffset`) eram calculados só no 1º frame;
  agora são recalculados quando o canvas muda de tamanho.
- Todos compilados no `RangeEngine`; nenhum conferido em jogo ainda.

## 2026-10-08 - Static Batch, culling sem AABB repetida e detector de trabalho repetido

- `377a0026`: checkbox **Static Batch** (`ob.use_static_batch`) no painel Physics; o conversor junta
  os objetos marcados num `KX_BatchGroup`. Cena de 1.600 objetos: ~707 → ~2.513 FPS sem culling.
- `98f54d7f`: `RAS_MeshBoundingBox::Update()` marcava `m_modified = true` sempre; com DBVT cada objeto
  reenviava a AABB ao Bullet todo frame (~320 µs com 1.600). Agora só marca quando a malha muda.
  Com culling e Static Batch: ~1.170 → ~1.700 FPS, empatando com a referência; sem Static Batch
  ~512 → ~640. Validado no jogo do usuário (nada sumiu ou piscou).
- `61d35afc`: contadores por frame em `getRenderStats()` (`sceneNodeUpdates`, `transformSyncs`,
  `boundsPushes`, `meshMatrixChanges`, `updateNotifies`) e `tools/debug/auditar_trabalho_repetido.py`.
  Com o bug recolocado, `boundsPushes` = 1.600/frame; corrigido, 0.
- Documentos: [batching-estatico-e-culling.md](batching-estatico-e-culling.md),
  [auditoria-trabalho-repetido.md](auditoria-trabalho-repetido.md).

## 2026-10-08 - `SetMatrix()` separa membro do batch quando a matriz muda

`RAS_MeshUser::SetMatrix()` compara a matriz antes de separar; matriz igual mantém o
batch. `RAS_BatchGroup::SplitMeshUser()` notifica um hook virtual, e `KX_BatchGroup`
atualiza a lista e a referência sem acoplar RAS ao KX. `RAS_MeshUser` agora separa os
slots antes de destruí-los. `RangeRuntime` compilou. Teste estático: 64 membros/1 draw
até frame 119; mover referência: 63 membros, `batchGroup=None`, referência seguinte e
draws 1→2; `destruct()` restaurou 64. Remoção da referência e de membro comum também
passou. Validação visual do objeto movido, reload e falha parcial seguem pendentes. A
leitura do checkout da referência não confirmou rebuild integral por quadro; não portar `Reset()`
sem entender o split/restauração. Evidências em `<investigacao-local>/benchmark/diagnostico/anastacio_batch_manual/RESULTADO.md`.

## 2026-10-08 - Ciclo de remoção de membro do KX_BatchGroup corrigido

`KX_GameObject::RemoveMeshes()` agora notifica `KX_BatchGroup` antes de destruir o
mesh user. O grupo remove o ponteiro da lista não proprietária e, se o membro removido
era a referência, troca para um membro restante ou limpa a referência RAS. `RangeRuntime`
compilou; no standalone, remoção do primeiro membro e de um membro comum passou, contagem
ficou em 63, referência correta, `destruct()` completou e exit code foi 0. A próxima peça
separada é invalidação por `SetMatrix`; reload, grupo vazio e falha parcial seguem pendentes.
Evidências em `<investigacao-local>/benchmark/diagnostico/anastacio_batch_manual/RESULTADO.md`.

## 2026-10-08 - Ciclo de remoção de membro do KX_BatchGroup corrigido

`KX_GameObject::RemoveMeshes()` agora notifica `KX_BatchGroup` antes de destruir o
mesh user. O grupo remove o ponteiro da lista não proprietária e, se o membro removido
era a referência, troca para um membro restante ou limpa a referência RAS. `RangeRuntime`
compilou; no standalone, remover o primeiro membro e um membro comum passou, contagem
ficou em 63, referência correta, `destruct()` completou e exit code foi 0. A próxima peça
separada é invalidação por `SetMatrix`; reload, grupo vazio e falha parcial seguem pendentes.
Evidências em `<investigacao-local>/benchmark/diagnostico/anastacio_batch_manual/RESULTADO.md`.

## 2026-10-08 - Split manual antes de mover membro do batch

Na cena sintética de 64 objetos, `KX_BatchGroup.split([obj])` antes da alteração
de `worldPosition` removeu o membro do grupo. Após um frame, `drawCalls` subiu de
1 para 2, mantendo os outros 63 objetos agregados; `destruct()` restaurou 64. O
standalone terminou com exit code 0. Isso valida um fallback manual quando o jogo
antecipa a transformação. Não resolve invalidação automática, referências na lista
Python após `endObject()` nem reload/troca de cena. Reproduções e log em
`<investigacao-local>/benchmark/diagnostico/anastacio_batch_manual/`.

## 2026-10-08 - Auditoria do batching existente para auto-batching

Continuação da investigação da referência. A Anastacio já possui batching estático via
`KX_BatchGroup`/`RAS_BatchGroup`/`RAS_BatchDisplayArray`, mas o uso é explícito por
Python. A principal lacuna para automação é que `RAS_MeshUser::SetMatrix()` não
separa/reconstrói o membro do batch quando sua transformação muda. Também foram
registrados os limites do mesh user de referência, `frontFace=true`, transparência,
deformers/atributos por objeto, falha parcial de merge e validação das passadas de
sombra. Próxima etapa recomendada: testar o batch manual, especialmente transformação,
remoção e reload, antes de automatizar a elegibilidade. Nenhum código C++ foi alterado
nesta etapa; mudanças de profiler que já estavam no workspace foram preservadas.
Detalhes em `docs/batching-estatico-e-culling.md`.

## 2026-10-08 - Teste do KX_BatchGroup manual no standalone

Cena sintética local de 64 objetos/16 meshes compartilhados executada no
`AnastacioRuntime.exe`: batch manual resultou em 1 draw call e `destruct()` restaurou
64. Mover membro manteve `batchGroup` ativo, consistente com a matriz copiada para os
vértices agregados; confirmação visual pendente. Remover um membro com `endObject()` e
destruir o grupo completou sem crash, mas `group.objects` ainda mostrava 64 no intervalo
observado; após destruição, 63 draws. Reload de cena no mesmo processo não testado.
Nenhum C++ foi alterado. Dados e limites em
`<investigacao-local>/benchmark/diagnostico/anastacio_batch_manual/RESULTADO.md`.

Para achar uma entrada por assunto: `grep -rn "^## .*termo" docs/changelog.md docs/changelog-arquivo.md`.
Entradas antigas não estão em ordem cronológica estrita; a data no título é a referência.

O histórico antigo (até 2026-10-06) está em [changelog-arquivo.md](changelog-arquivo.md).

## 2026-10-08 - Auto-batching RAS confirmado na engine de referência

Comparacao direta do checkout da referência com a Anastacio identificou `TryAutoBatch` no
RAS da referência. A cena estatica do benchmark tem 1.600 objetos em 16 meshes
compartilhados, um material; o player de junho marca `isMDEI=false`. Logo, MDEI nao
explica o resultado.

Foi feito A/B no mesmo executavel da referência de junho (SHA-256 no manifesto) e na mesma
cena, mudando apenas `bge_allow_auto_batch` nos 16 datablocks de mesh. Resolucao
1280x720, viewport 1281x721, MSAA/AF 2, VSync 0, culling desligado, ticrate 10000,
2 s de aquecimento e 4 s de amostra. Duas repeticoes alternadas: False 661,8/667,2
FPS (media 664,5); True 2610,0/2595,0 (media 2602,5), ganho de 3,92x. Todas as
rodadas produziram 128600 primitivas. A cena original sem a propriedade explicita
mediu 2636 FPS, alinhada ao valor True.

No fonte da referência, a conversao le a propriedade (default true) e configura
`RAS_Mesh::SetAllowAutoBatching`; o renderer so a consulta para decidir se tenta
`TryAutoBatch`. O A/B com o player real confirma que o auto-batching explica a maior
parte da diferenca na cena estatica. Nao houve alteracao de fonte/build da engine.
Nao foi capturado o numero exato de draws GL; a medicao de primitivas confirma que a
geometria permaneceu presente. Dados, cenas, scripts e hashes em
`<investigacao-local>/benchmark/diagnostico/autobatch_ab/RESULTADO-AUTOBATCH-AB.md`.

Proximo passo: avaliar um prototipo opt-in na Anastacio para objetos estaticos ou
raramente alterados, preservando fallback e invalidacao de transformacoes. Nao
inferir beneficio para carros dinamicos.

## 2026-10-08 — Cache da camada do objeto e validação do standalone

Usuário confirmou ausência de lag percebido na rodada sem instrumentação do
standalone e física funcionando bem, com limite de 60 FPS. Área da janela
confirmada em 2560×1440 usando configurações salvas (sem -w 1280 720). Agente
entrou pelo menu na Pista_1 e enviou I depois da contagem; teste anterior em janela
menor confirmou progresso automático pelos checkpoints. Isso valida funcionamento
da primeira otimização; não estabelece ganho de FPS no jogo.

Nova peça em gpu_material.c: GPU_OBJECT_LAY só é reenviado quando muda, com
invalidação em GPU_material_bind para programas compartilhados e novas passadas.
Nenhuma outra atualização de objeto é pulada. Editor e player recompilados.
Seis execuções de controle passaram: legado 1600 → 1 inteiros/quadro; camada
alternada 1600 → 16 (ordem de desenho por malha); ObjectInfo preserva 1600 matrizes
e vetores; PBR conserva 8 comandos de probes. Teste C do bloco real passou
troca/retorno de camada, zero, bits altos/múltiplos, reativação de programa
compartilhado e localização ausente.

Oito rodadas sem profiler, OFF/ON/ON/OFF, 5 s de aquecimento + 15 s de amostra:
MSAA 2/AF 2: 704,3 → 710,6 FPS (+0,89%, pequeno/inconclusivo). MSAA 4/AF 4:
controle variou de 561,5 a 672,8 e cache de 685,9 a 715,5; não atribuir a
diferença média ao cache sem repetição mais estável. Não há ganho consistente
demonstrado dessa peça, nem explicação da diferença grande com a referência legada.
Física/lógica intactas; validação visual no jogo dessa segunda peça pendente.
Checker mantém 30 referências antigas de física e 3 avisos preexistentes.
Evidências: `<investigacao-local>/benchmark/diagnostico/CACHE-CAMADAS.md`.

## 2026-10-08 — Segunda rodada do RolimaRacer e hipótese de desfoque

Usuário confirmou Pista_1, 10 carros e muitos efeitos; orientou continuar testes
e apenas registrar lags, investigando se forem frequentes. Suspeita de desfoque
da câmera em movimento rápido registrada como hipótese. Player de controle sem
cache executou o jogo: 37 médias e 26 picos, incluindo espera de 6,45 s em swap.
Nas duas sessões, recortes após 25 s com física tiveram mediana de 60 FPS e zero
uploads de probes. Sem ganho demonstrado do cache na pista; não comparar taxas
de picos porque trajetos/durações diferiram. Próxima rodada sem profiler/log de
animação, com efeitos preservados. Fonte/editor/player otimizado permanecem iguais.
Evidências: `<investigacao-local>/benchmark/diagnostico/rolima-real/COMPARACAO-PISTA1.md`.

## 2026-10-08 — Primeira execução do cache no RolimaRacer

Player principal abriu `D:/ProjetoRolimaRacer/RolimaRacer.range` pelo menu normal,
com profiler e log de animação, sem modificar jogo ou frequência de lógica/física
(tic rate inicial 60). Usuário relatou que chegou à corrida com alguns lags.
50 médias/19 picos: muitos trechos em 60 FPS; maiores pausas em `endframe.swap`,
incluindo 6,64 s, sem compilação/criação de textura naquele quadro. Causa ainda
não identificada; foco da janela e comparação sem cache pendentes. Houve também
picos de preparação de cenas. Probes tiveram zero uploads em todas as médias:
ganho do controle PBR não demonstrado no jogo. Pista não confirmada. Evidências:
`<investigacao-local>/benchmark/diagnostico/rolima-real/PRIMEIRA-VALIDACAO.md`.

## 2026-10-08 — Comparação de FPS do cache de probes ausentes

Dois players de teste compilados com o mesmo código de diagnóstico: o controle
desliga somente os retornos antecipados do cache. Fonte restaurada e editor/player
principais recompilados com a otimização. Série longa sem RANGE_PROFILE, ordem
OFF/ON/ON/OFF, 5 s de aquecimento e 15 s de amostra, 1600 objetos com Principled:
MSAA 2/AF 2: 240,2 → 288,9 FPS (+20,3%); MSAA 4/AF 4: 242,7 → 292,8 (+20,6%).
Janela 1280×720, viewport de desenho 1281×721, VSync 0 e 128602 primitivas iguais;
hardware AMD RX 6800M. O tic rate elevado só pertence à cena estática de benchmark.

Série curta exploratória teve variação grande no controle legado e não fundamenta
ganho nesse material; primeira rodada curta coincidiu com o término do rebuild.
Série longa ocorreu após os builds e é a evidência de FPS do PBR. Resultado não
mede jogo real nem compara com a referência. Cores seguem adiadas. Validação do carro
e probes visuais no jogo depende do arquivo do usuário. Dados/hashes em
`<investigacao-local>/benchmark/diagnostico/cache_long_summary.json`.

## 2026-10-08 — Cache de probes ausentes por ativação do material

`gpu_material.c` evita repetir os uniforms das duas probes ausentes durante uma
ativação do material. Reinicia em `GPU_material_bind`; probe ativa invalida o estado
ausente e continua vinculando textura por objeto. Mudança de maxlod força envio.
Não muda lógica, física, matrizes ou seleção de probes.

Editor e player compilados via MSVC. Quatro cenas executadas com MSAA 2 e AF 2:
PBR passou de 12.800 comandos de probe/quadro para 8; legado manteve 1.600 inteiros
de objeto, ObjectInfo manteve 1.600 matrizes e instancing permaneceu fora desse caminho.
Teste C com as funções reais extraídas e wrappers simulados passou repetição,
alteração de maxlod, probe ativa repetida, ativa para ausente, reinício e peso zero.
Ganho de FPS sem profiler e validação visual com probes no jogo real ficam pendentes.
Evidências: `<investigacao-local>/benchmark/diagnostico/CACHE-PROBES.md`.
Checker de docs: 30 referências antigas da física e 3 avisos preexistentes.

## 2026-10-08 — Contagem de uploads na atualização do objeto

- Novo GPU_render_profile.h e contadores no ponto de envio ao OpenGL, classificados
  por objeto, sombras, luzes/IES, probes, dano e skinning. Contagem de comandos após
  retornos por localização ausente/ponteiro nulo, não bytes nem uploads de imagem.
  Profiler grava médias por quadro e zeros; fases locais à thread.
- Na cena legada de 1600 objetos: 1600 uniforms inteiros de camada e zero uploads
  nas fases de sombra/luzes/probes/dano. No controle Principled: 30400 comandos por
  quadro, incluindo estado padrão de recursos ausentes. Controle Object Info:
  1600 matrizes 4×4 e 1600 vetores por quadro, validando os contadores positivos.
- Cenas de nós sem opt-in PBR não exercitaram o shader esperado e foram excluídas;
  os controles positivos usam game_settings.use_shading_nodes=True.
- RangeRuntime e RangeEngine compilados com VSLANG=1033/vcvars64. Execuções instrumentadas
  e controles sem profiler passaram. Nenhum corte de atualização implementado;
  frequência/passos de lógica/física e comportamento de veículos não foram alterados.
- Evidências locais: `<investigacao-local>/benchmark/diagnostico/CONTAGEM-UPLOADS.md`.
  Próxima peça: cache específico de um estado padrão, com invalidação e teste no jogo.

## 2026-10-08 — Decomposição do desenho por objeto

- RunNode dividido em medições de estado, ativação de material, push/apply/pop de
  matriz e submissão. Duas rodadas das quatro cenas, com ordem inversa na segunda,
  e quatro controles com profiler desligado encerraram com sucesso.
- Ativação do material foi a maior fase individual nas duas rodadas; matrizes e
  submissão também contribuem. Estados de alpha, front face e seleção de luzes já
  têm caches. Medições curtas continuam limitadas pelo piso do cronômetro.
- RangeRuntime compilado com ambiente MSVC correto. Controles sem profiler:
  681/1894/2186/3119 FPS (1600/400 objetos separados, instancing e mesh unido).
- Evidências locais: `<investigacao-local>/benchmark/diagnostico/FASES-DO-DESENHO.md`.
  Próxima peça: contar uploads e trabalho realmente executado na atualização do
  objeto. Nenhum corte de recursos ou otimização de comportamento aplicado.

## 2026-10-08 — Diagnóstico de render por objeto versus a engine de referência

- Adicionadas medições por amostragem ao profiler existente: mesh slot, atualização do
  objeto/uniforms, seleção/envio de luzes e submissão. Helper novo sem alterar layouts de structs.
- Quatro cenas executadas; o caminho `RAS_MeshSlot::RunNode` concentrou a maior parte do
  tempo de CPU de render na cena de 1600 objetos sem instancing. `ProcessLighting` já tem
  cache por camada/cena; contagem de entradas não indica reconstrução de luzes.
- Medição completa descartada por overhead; amostragem 1/61 inclui bloco vazio e fases
  separadas. Estimativas pequenas permanecem limitadas pelo custo do cronômetro.
- `RangeRuntime` compilado com ambiente MSVC correto e cenas instrumentadas encerraram
  com sucesso. Sem otimização gráfica aplicada; cores adiadas por decisão do usuário.
- Quatro controles com profiler desligado encerraram com sucesso: 683/2026/2179/3062 FPS
  (1600/400 objetos, instancing e mesh unido). Editor e runtime recompilados com sucesso.
- Checker de docs: 30 referências antigas no mapa de física e três avisos de tamanho,
  fora dos arquivos instrumentados.
- Evidências locais: `<investigacao-local>/benchmark/diagnostico/LOCALIZACAO-GARGALO.md`.
  Próxima investigação: decompor estado/matrizes/submissão de RunNode; culling é frente separada.

## 2026-10-08 — Conversão: normais e tangentes das malhas em paralelo

- `BL_PrepareMeshes` (`BL_BlenderDataConversion.cpp`), chamado no início de `BL_ConvertBlenderObjects`:
  junta as malhas dos objetos que vão converter (cena e grupos de dupli, na ordem da conversão) e calcula em
  threads (`std::thread`, uma por núcleo) o `CDDM_from_mesh`, o hash de loops, as normais de loop e as
  tangentes MikkTSpace. Cada thread só lê dados Blender de malhas distintas e escreve no próprio
  DerivedMesh; materiais, display arrays, `KX_Mesh`, cache de loops e `.cooked` continuam na thread principal.
  `BL_ConvertMesh` usa o DerivedMesh pronto (com o hash tirado antes das normais) e o resto do caminho é o mesmo.
- Malhas que vão sair do `.cooked` (chave prevista a partir dos materiais Blender) e cópias idênticas
  (mesmo hash; copiam do cache de loops) não calculam nada no lote. Previsão errada só devolve o trabalho
  ao caminho sequencial; o resultado não muda.
- `RANGE_NO_MESH_BATCH=1` volta ao cálculo malha a malha, para comparar. `[Load] convert` mostra
  `mesh batch N Xms` (tempo de parede do lote).
- Medido (10 núcleos), convert sequencial → lote: `level_1_home` (YoFrankie) sem `.cooked` 324–504 → 149–167 ms,
  com `.cooked` 101–134 → 74–79 ms; `make_cooked_small_test.py` 16 segmentos sem cozido 128–134 → 63 ms,
  com cozido 25–27 → 28–30 ms (todas cozidas: o lote só custa ~4 ms de threads e DerivedMesh).
- Checksum exato (posição, normal, tangente, UV, cor e polígonos em float32) idêntico entre build anterior,
  lote e `RANGE_NO_MESH_BATCH=1`, com e sem `.cooked`, em `level_1_home`, `make_cooked_small_test.py` e
  `make_cooked_mesh_test.py`.

## 2026-10-08 — Compilação paralela dos shaders de material

- Com `GL_ARB_parallel_shader_compile`, os programas de todos os materiais são enviados ao driver antes de
  montar cada material (`GPU_shader_prefetch_*` em `gpu_shader.c`, `GPU_material_prefetch`,
  `KX_BlenderMaterial::PrefetchMaterial`); o driver compila vários ao mesmo tempo e cada montagem só pega o
  programa pronto (mesma chave do binário do `.cooked`). Sem a extensão, nada muda.
- `addScene` assíncrono, LibLoad assíncrono e recarga por luzes novas enviam os materiais aos poucos, dentro do
  orçamento do frame, e só depois montam (`step_shaders` em `BL_Converter.cpp`): a tela de loading segue
  desenhando. No AMD a consulta `GL_COMPLETION_STATUS_ARB` espera a compilação acabar, por isso não é usada.
- `RANGE_NO_PARALLEL_SHADERS=1` volta à compilação um por um; `RANGE_SHADER_SALT=<texto>` põe um comentário em
  todo shader para o cache do driver errar e medir a primeira abertura.
- AMD RX 6800M, compilação a frio: `make_parallel_shader_test.py` (48 materiais) 16,5 → 4,2 s, imagens
  idênticas; RolimaRacer até a corrida 61,7 → 22,6 s (shaders da pista 49,1 → 11,2 s até ficar pronta).
  Sem testar ainda em NVIDIA.

## 2026-10-08 — `.cooked`: carregamento das malhas em bloco

- Vértices cozidos escritos em bloco (`RAS_DisplayArray::AppendVertices`/`AddVertexInfo`/`AddIndices`):
  normais e tangentes por `memcpy`, UV e cor camada por camada, em vez de um `AddVertex` por vértice.
- `hash_bytes` com 4 trilhas de 64 bits e campos juntados em bloco antes do hash (`hash_strided`); chave
  versão 4 (registros antigos de malha são regravados).
- `make_cooked_small_test.py`, 8 064 loops com cozido: 259 → 206 ms (parte cozida 141 → 96 ms, hash
  35 → 27 ms). O que sobra é limitado por memória (alocar e preencher os vértices).
  Checksum de `make_cooked_mesh_test.py` idêntico.

## 2026-10-08 — `.cooked`: normais e BVH de física

- O registro de malha (chave versão 3) guarda também a normal de cada vértice gerado: com o cozido o
  `calcLoopNormals` é pulado (200 malhas de 8 064 loops: 56 → 0 ms).
- Registro novo (tipo 4): a BVH das formas Triangle Mesh serializada pelo Bullet
  (`btOptimizedBvh::serializeInPlace`), com chave do hash dos arrays de física que o `CcdEndBvhBatch` já
  calculava. Carregar é uma cópia mais `deSerializeInPlace`. O cabeçalho repete a chave inteira e é conferido
  antes do uso. `[Load] convert` mostra `physics Xms (bvh Xms; ...)` e o `[Cooked]` conta as BVHs.
- `make_cooked_mesh_test.py` faz 400 raycasts na malha de física e põe ponto, normal e polígono no checksum:
  idêntico entre rodada normal e cozida; física do teste 15 → 1 ms.
- `make_cooked_small_test.py`, convert com cozido antes → depois: 8 064 loops 396 → 259 ms (BVH 100 → 14 ms),
  1 984 loops 98 → 78 ms. O `.cooked` desse teste foi de 42 para 87 MB.

## 2026-10-08 — `.cooked`: todas as malhas

- Removido o mínimo de 10 mil loops: o registro cozido ganha em qualquer tamanho. Novo
  `tests/convert_flag/make_cooked_small_test.py` (200 malhas únicas com UV), convert sem → com cozido:
  112 loops 45 → 21 ms (0,8 MB), 480 loops 120 → 35 ms (2,7 MB), 1 984 loops 436 → 98 ms (10 MB),
  8 064 loops 1 820 → 396 ms (42 MB). No RolimaRacer (537 malhas, só 15 com 10 mil+ loops) o mínimo
  antigo deixava quase tudo de fora.

## 2026-10-08 — `.cooked`: tangentes

- O registro de malha (versão 2 da chave) guarda também a tangente de cada vértice gerado (4 floats) quando a
  malha usa tangentes; com o registro cozido o `DM_calc_loop_tangents` (mikktspace) é pulado.
- `make_cooked_mesh_test.py` agora inclui as tangentes no checksum: idêntico entre rodada normal e cozida.
  Malha do teste (24 mil vértices): meshes 32 → 4 ms, tangentes 24 → 0 ms; `.cooked` de 849 KB.

## 2026-10-08 — `.cooked`: buffers de malha

- O `.cooked` ganhou um registro novo (tipo 3) com a montagem dos display arrays de cada malha: para cada
  vértice gerado, de qual loop ele veio (o bit alto marca face plana), mais os índices de primitiva e de
  triângulo (os de triângulo só quando diferem). Ao carregar, os vértices são remontados direto dos loops,
  sem a busca de vértices compartilhados, que era a parte lenta (`BL_CookedArrays` em
  `BL_BlenderDataConversion.cpp`).
- Chave: o hash de normais/tangentes que já existia mais slots de material, `mat_nr` das faces, todas as
  camadas de UV e de cor e uma versão. Ficam de fora malhas com menos de 10 mil loops, com dados de osso
  (GPU skinning) e com texto bitmap. Dados que não batem com a malha são rejeitados antes de tocar nos arrays.
- Primeira versão guardava os vértices prontos: 104 MB no teste de 12 objetos. Guardando só os loops ficou
  22,6 MB, com a malha um pouco mais lenta (esfera de 130 mil triângulos: 57 → 14 ms com vértices prontos,
  57 → 26 ms com loops).
- `[Load] convert` mostra `N cooked Xms` e o resumo `[Cooked]` conta as malhas.
- Validação (`tests/convert_flag/make_vs_libload.py`, Runtime, rodadas repetidas): convertObject
  834 → 332 ms e LibLoad 850 → 295 ms (convert 496 → 244 ms). Novo
  `tests/convert_flag/make_cooked_mesh_test.py` (2 materiais com um wire, faces lisas e planas, 2 UVs e cor):
  checksum de vértices, normais, UVs, cores e polígonos idêntico entre a rodada normal e a cozida.

## 2026-10-08 — Aquecimento de shaders: idiomas, reinício no editor e cache único

- Tela de aquecimento (`LA_Launcher.cpp`) em inglês, português, espanhol e russo, pelo idioma da engine (`BLT_lang_get`).
- Editor: o reinício pedido pelo aquecimento vinha sem arquivo e lia um caminho inválido (`Error: loading C:\ failed`). `BL_KetsjiEmbedStart.cpp` agora reinicia com os dados da memória quando não há arquivo, mantendo alterações não salvas.
- Cache do usuário (`CcdCookedData.cpp`): o hash do caminho trata `/` como `\` no Windows. O editor passava `D:/...` e o player `D:\...`, criando dois caches do mesmo jogo.
- Validado com RolimaRacer no editor: aquecimento de 321 shaders, reinício sem erro, e na abertura seguinte o editor reusou o cache do player (menu: 33 shaders em 55 ms). Tela traduzida não foi verificada visualmente.

## 2026-10-08 — Player Windows AnastacioRuntime.exe e integração com RangeArmor

- Usuário autorizou a segunda etapa. Alvo `RangeRuntime` mantém seu nome interno e
  produz `AnastacioRuntime.exe` no Windows; recurso e registro de `.range` atualizados.
  Linux e artefatos Web/Android mantidos. Standalone, Cook e export nativo adaptados.
- RangeArmor cria caminhos novos, aceita configuração legada e mantém prioridade de
  caminhos existentes/personalizados. Somente config da entrega é ajustado ao runtime
  copiado. Templates antigos conhecidos por hash usam launcher atual no Run/Export;
  descoberta da instalação portátil não exige variáveis de ambiente.
- Build editor/player passou (14 etapas). Launcher: três testes/build; painel: 26 testes
  release/build. Link dos testes debug falhou com LNK1104 no artefato antigo; perfil release
  passou. Doze testes Python e 132 Web/Android passaram. Quatro avisos herdados do painel.
- Player novo, Cook pelo editor, standalone e export nativo executaram a cena controlada;
  hull preparado usado. Corrigido fixture do editor que tentava abrir `.rasec` como `.range`.
  Artefatos antigos do player retirados da raiz de `build/bin/` para backup reversível.
- ZIPs atuais em `build/dist/validation-20261008-113829/`, CRC/caminhos/extração conferidos.
  Primeiro ensaio sem override usou pacote anterior enquanto o novo staging terminava;
  repetido sequencialmente com o pacote atualizado. Projeto/config/launcher legados,
  Cook, export e jogo extraído passaram. Evidências e limites na seção 14 do
  [plano](executable-rename-plan.md#14-player-windows-renomeado--2026-10-08).
  Nenhuma publicação ou alteração das associações no Registro.

## 2026-10-08 — Pacotes Windows atuais preparados e executados após extração

- Staging isolado da instalação atual gerou engine (188.011.888 bytes) e RangeArmor
  (10.435.006 bytes), com SHA256, caminhos `/` e CRC conferidos. Símbolos, logs,
  caches Python, testes e backup Godot excluídos; CRT e licenças preservados.
- Editor/painel extraídos iniciaram. Scripts e Python extraídos copiaram runtime,
  prepararam `.cooked` e exportaram fixture; launcher executou e confirmou uso do hull.
  Preferências restauradas. Corrigido campo DataSource ausente no primeiro fixture.
- Sem publicação nem rebuild nativo. Pacotes em `build/dist/validation-20261008-111756/`;
  evidências, instrução de instalação da ferramenta e limites no
  [plano de migração](executable-rename-plan.md#13-pacotes-windows-atualizados--2026-10-08).

## 2026-10-08 — Mapas atualizados e export comprimido pela GUI validado

- `check_docs.py --fix` atualizou 91 referências/contagens do mapa. Checagem posterior:
  zero erros e zero avisos. Alteração documental, sem necessidade de rebuild nativo.
- 132 testes Web/Android e nove testes de segurança/cópia da RangeArmor passaram.
- Export Windows64 pela GUI com compressão gerou ZIP, preservando entrega anterior.
  Integridade e caminhos `/` conferidos; pacote extraído em pasta com espaços executou
  launcher com exit 0 e confirmou uso do hull preparado. CRT e `.cooked` presentes.
- Preferências restauradas; nenhuma publicação. Evidências e limites no
  [plano da ferramenta](rangearmor-update-plan.md). Runtime de desenvolvimento torna
  ZIP grande; staging público deve excluir símbolos e arquivos internos.

## 2026-10-08 — Jogo confirmado pelo usuário e sobras do editor retiradas

- Usuário confirmou execução do jogo; plataforma/pacote e desempenho não especificados.
- Cinco artefatos antigos do editor movidos de `build/bin/` para backup reversível,
  incluindo executável de teste de setembro e símbolos antigos. Editor atual executou
  com startup de fábrica e retornou 0. Nenhum rebuild limpo necessário.
- Runtime e RangeArmor mantêm os nomes da primeira etapa. Inventário e backup no
  [plano de migração](executable-rename-plan.md).

## 2026-10-08 — Exportação pela GUI da RangeArmor testada e logotipo ampliado

- Projeto temporário aberto pelo botão Open Project/seletor de pasta; botão Export
  Windows64 gerou cache/entrega e mostrou sucesso. Launcher exportado executou a lógica
  da cena e utilizou hull preparado. MainFile inexistente mostrou falha na GUI e manteve
  entrega anterior. Controles reais acionados por automação de acessibilidade do Windows.
- Logotipo do cabeçalho ganhou área fixa de 280 × 84 pontos, com proporção preservada.
  Build release passou; painel instalado aberto para conferir aparência. Backup em
  `build/safety-backups/rangearmor-logo-20261008-105253/` e imagem em
  `build/rangearmor-logo-validation.png`.
- Lista de recentes/config do painel restaurada byte a byte. Sem alteração de projeto
  real ou publicação. Limites e evidências no [plano](rangearmor-update-plan.md).

## 2026-10-08 — Painel RangeArmor recompilado com tratamento de exit code

- Runner Rust considera exit code além de mensagens `X ` e aguarda leitura dos dois
  streams antes de marcar conclusão. Novo teste cobre saída 7 sem prefixo de erro.
- 26 testes passaram e build release concluiu com MSVC/vcvars64/VSLANG. Rust 1.92
  não satisfazia dependências egui/eframe; instalado toolchain 1.95.0 separado e usado
  explicitamente, sem mudar o compilador padrão. Avisos de campos não lidos em `project.rs`.
- Executável novo criou janela e fechou com exit 0 antes/depois da instalação; hashes
  SHA256 conferem. Backup em `build/safety-backups/rangearmor-panel-20261008-104444/`.
  Nenhuma publicação. Exportação pela GUI/jogo real continua pendente; [plano](rangearmor-update-plan.md).

## 2026-10-08 — Inicialização do painel RangeArmor verificada

- Painel instalado Rust/eframe criou sua janela e fechou normalmente, exit 0.
  Teste identificou janela por PID/título e enviou fechamento; `WaitForInputIdle`
  não era adequado ao executável. Evidência em `build/rangearmor-panel-startup.json`.
- GUI Godot permanece como backup. Interação com projetos/botões ainda pendente.
  Fonte Rust do runner ignora exit code e depende de prefixo `X `; correção para
  falhas silenciosas ficou registrada no [plano](rangearmor-update-plan.md).

## 2026-10-08 — Erros na cópia de runtimes da RangeArmor propagados ao chamador

- Script de cópia retornava sucesso após diagnóstico de falha. Agora encerra com código 1
  para projeto inválido, runtime ausente, plataforma não suportada ou exceção na cópia.
- Nove testes passaram, incluindo CLI real e restauração do runtime anterior após falha
  na substituição pelo staging. Script instalado atualizado com backup; execução sem
  config retornou 1. GUI permanece pendente; [plano](rangearmor-update-plan.md).

## 2026-10-08 — Runtime copiado pela RangeArmor executado fora do build

- Script instalado copiou instalação real para projeto temporário em caminho com espaço
  e acento. CRT/Python/player presentes, editores excluídos. Preparador instalado gerou
  `ANACOOK2` usando player copiado; execução de `.rasec` confirmou uso do cache e marcador
  da lógica da cena. Evidência em `build/rangearmor-real-copy-validation.txt`.
- Teste direto anterior revelou limitação de codificação do destino de `ANASTACIO_COOK`
  com acento; preparador atual passou com arquivo temporário e cópia Python. Limitação
  nativa registrada no [plano](rangearmor-update-plan.md), sem alteração de C++.
- GUI, jogo real, outra GPU/Linux e APK em aparelho continuam pendentes.

## 2026-10-08 — Cópia dos runtimes da RangeArmor atualizada

- Script instalado legado foi preservado em backup e substituído pelo fonte recuperado.
  Removida dependência de corte fixo do caminho Python e de lista fixa de DLLs que omitia CRT.
- Cópia exclui editores RangeEngine/AnastacioEngine, preserva player e dependências,
  usa staging e mantém runtime anterior em pasta `.previous-*`. Destinos sobrepostos
  à origem ou fora do projeto são recusados.
- Oito testes Python passaram; cópia executada sobre instalação simulada, com falha
  injetada e preservação do destino anterior. GUI, instalação completa e jogo real
  continuam pendentes. Ver [plano](rangearmor-update-plan.md).

## 2026-10-08 — Exportadores Web/Android verificados com o editor renomeado

- Usuário confirmou funcionamento do editor novo. 131 testes puros Web/Android passaram.
- Integração `engine_web_export.py` passou no `AnastacioEngine.exe`: pacote/manifesto,
  controles e preservação da exportação anterior verificados. Preflight inicial reportou
  `WEB-GFX-002`: falso positivo causado por log de tempo com "shaders" e "compiled".
  Heurística em `tools/web/package-web.py` agora exige indicação de falha. Teste JavaScript
  de regressão passou para logs de sucesso, falha real e diagnóstico estruturado; novo
  export/preflight real passou sem problemas. Diagnóstico inicial preservado em
  `build/editor-rename-web-preflight.json`. Jogo real continua exigindo validação visual.
- Integração `engine_android_export.py` passou, incluindo Gradle `assembleDebug`, relatório
  e conteúdo do APK. APK de teste gerado no diretório temporário registrado no plano;
  não instalado em aparelho nem publicado. Android NDK permanece congelado.
- Nomes `RangeRuntime.exe` e artefatos `RangeRuntime` Web preservados. Nenhuma alteração
  de C++ ou do formato de cooking nesta continuação. Ver [plano](executable-rename-plan.md).

## 2026-10-08 — Editor Windows renomeado para AnastacioEngine.exe

- `OUTPUT_NAME` no ramo executável Windows do alvo `RangeEngine`; módulo `bpy`, alvo interno,
  player, APIs, preferências, ProgIDs e nomes Linux/Web preservados. Recurso Windows compartilhado
  distingue `OriginalFilename` do editor e do player. Detecção do processo pai aceita nomes
  novo/legado com comparação exata sem distinção de caixa; ícones externos não dependem do nome novo.
- Build inicial teve LNK1104 no player e falha no install do editor por arquivo ausente.
  A instalação global do pós-build podia concorrer com o link do player. Dependência Windows
  `RangeEngine` → `RangeRuntime` agora ordena essas etapas; segundo build completo passou.
  CMake informou ausência do compilador CUDA neste ambiente; recompilação de cubins não foi validada.
- 32 arquivos de ferramentas/templates tiveram comandos Windows atualizados, além das instruções
  vigentes. README distingue fonte atual de releases anteriores, cujos executáveis não mudaram.
- Backup em `build/safety-backups/editor-rename-20261008-095726/`; editor antigo movido de
  `build/bin/` para esse backup. Não foi encontrado Registro apontando ao antigo executável desta
  instalação, portanto não foi criada nem removida associação de arquivos.
- Validação: `ninja RangeEngine RangeRuntime` passou com vcvars64/VSLANG; editor iniciou e expôs
  novo caminho; metadados dos dois executáveis corretos; Cook real, abertura de `.range`, save
  de cópia e resolução do painel pelo editor novo passaram. Caminho do painel foi capturado em
  teste, sem iniciar a GUI. Sete testes Python do backend RangeArmor continuam passando.
- ZIP local `build/dist/AnastacioEngine-rename-validation-20261008-100156.zip` extraído em pasta
  com espaços: editor iniciou; player gerou `.cooked` e executou `.rasec`. `blender.crt/` presente,
  executável antigo ausente do ZIP. Pacote de validação não publicado.
- Pendente: jogo real/GUI/console, Steam/LAN, registro e remoção HKCU/HKLM em ambiente de teste,
  Windows sem Visual Studio. Ver [plano de migração](executable-rename-plan.md).
  Verificador de docs mantém os 30 erros/61 avisos anteriores dos mapas de código.

## 2026-10-08 — RangeArmor: preparo do cooking e exportação com staging

- Backup em `build/safety-backups/rangearmor-20261008-093834/`: módulos de fonte antes da edição,
  scripts instalados originais da RangeArmor, launcher original e comparação com o snapshot.
  Fonte histórico `69df19d9` recuperado em `tools/rangearmor/`, fora da pasta ignorada.
- Cook manual prepara saída temporária, substitui o cache após sucesso e preserva o anterior em
  falha/timeout. Uma preparação vazia bem-sucedida remove o resultado antigo.
- Backend RangeArmor prepara o `.cooked` do `MainFile` protegido antes de empacotar. Export de um
  clique fornece o runtime do host; save protegido e JSON precisam terminar com sucesso.
  Painel usa caminho derivado do diretório do editor, sem corte fixo pelo nome do executável.
- Opção `Cook before export`, ligada por padrão no export de um clique. Desligada usa `--no-cook`:
  entrega sem `.cooked`, preservando os caches de autoria. Painel independente mantém preparo padrão.
- Release em staging, com entrega anterior preservada em `.previous-*`, falhas com exit code 1,
  nomes de saída confinados ao projeto e ZIP com `/`; formato escolhido pelo alvo Windows/Linux.
- Teste inicial do pacote extraído encontrou launcher obsoleto com panic `Option::unwrap()`.
  Launcher Windows recompilado do fonte recuperado, template instalado atualizado e hash do
  template antigo registrado para substituição apenas na entrega. Launchers personalizados e
  binários originais dos projetos existentes permanecem preservados.
- Validação: build `RangeEngine RangeRuntime` com vcvars64/VSLANG passou após um LNK1104 transitório
  no primeiro link; Cook, preset e opção de export executados no editor; sete testes Python de segurança e dois
  testes Rust passaram. Exportador instalado gerou ZIP, extraído em outra pasta, cujo launcher
  retornou 0 e cujo jogo gravou marcador de execução. Incluiu `blender.crt/` e `.cooked`.
- Pendente: jogo real, interação visual da GUI, Linux, outra GPU e
  migração dos runtimes de projetos antigos. GUI preservada; executáveis da engine não renomeados.
  `check_docs.py` continua apontando 30 erros/61 avisos anteriores nos mapas de código.

## 2026-10-08 — YoFrankie: fases cozidas e ReplaceMesh sem malha

- Medição no porte do YoFrankie (`D:\yofrankie`): o carregamento lento das fases era compilação de shaders
  (ex. `level_1_home`: 9,6 s com cache do driver frio, 1,1 s com ele quente, 0,2 s com o `.cooked`).
  Cook de todas as fases: minilevels 6–8 s → ~0,1 s, `level_underworld` 5,7 s → 0,19 s, seletor 2,1 s → 0,08 s.
  Sobra por fase ~0,3 s de conversão (tangentes ~0,2 s) e ~0,25 s de texturas.
- ReplaceMesh (`BL_ConvertActuators.cpp`): malha que nenhum objeto da cena usa agora é convertida na hora,
  como no Blender 2.4x. Actuator sem malha não avisa mais: os scripts do HUD a definem por nome
  (`actuator.mesh = ...`); o aviso aparecia 14 vezes em toda fase.

## 2026-10-07 — Arquivo cozido: pontos do Convex Hull em `.cooked`

- Medição por etapa (teste `tests/convert_flag/make_vs_libload.py`, que agora grava o `getLoadLog()` em
  `vs_results.txt`): LibLoad de 12 objetos 2336 ms = física 1604 ms (cada esfera Convex Hull de 130k
  triângulos ~210 ms no `btConvexHullComputer`), malhas 406 ms, 1º shader 317 ms; terreno Triangle Mesh
  ~13 ms. Tangentes e texturas 0.
- Novo `CcdCookedData` (Physics/Bullet): guarda os pontos do casco por hash dos vértices em
  `<arquivo principal>.cooked`, aberto/fechado pelo `BL_Converter`. Grava só quando o principal é `.blend`
  (jogar no editor); jogo exportado só lê. O hash ignora a ordem dos vértices: a mesma malha chegava em ordem
  diferente a cada objeto (8 esferas iguais davam 8 hashes).
- Export Game copia `<blend>.cooked` para `<jogo>.cooked` (ou apaga um antigo).
- Resultado (1 entrada de 464 KB): física 1661 → 41 ms; LibLoad 2388 → 763 ms; `convertObject` 2490 → 878
  ms; assíncrono 2770 → 967 ms. Mesmo sem arquivo, a 1ª rodada cai para ~1,2 s (as esferas iguais
  reaproveitam o casco). Jogo exportado conferido: física 40 ms no LibLoad.
- Botão **Cook** (`game.cook`, `bl_operators/anastacio_cook.py`) e **Clear Cooked** (`game.cook_clear`): painel
  "Cook" logo abaixo do Engine (Render) e os dois botões antes do Play no cabeçalho e na barra flutuante da 3D
  View. O Cook salva uma cópia temporária e abre o RangeRuntime com `ANASTACIO_COOK=<blend>.cooked`: converte
  todas as cenas e objetos (inclusive On Demand; só Editor Only fica fora) e sai antes do 1º frame, sem lógica.
  Testado com o `vs_convert.blend` (tudo On Demand): gerou a entrada do casco; runtime 5,4 s.
- Ícone novo `COOK` (panela) no espaço BLANK 42: `.dat` 16/32 do atlas embutido e PNGs de `icons_blender5` e
  `icons_upbge`.
- Shaders de material cozidos: `GPU_SHADER_FLAGS_BINARY_CACHE` (só no codegen; `RAS_Shader` religa o programa e
  fica fora) faz `gpu_shader.c` procurar o binário GL (`glProgramBinary`) pelos ganchos
  `GPU_shader_binary_cache_set`, ligados pelo `BL_Converter` ao `CcdCookedData` (registro tipo 2). Chave = hash
  de todos os trechos do código + flags + vendor/renderer/versão do driver; binário recusado pelo driver volta a
  compilar e é trocado. Shader do LibLoad 310 → 3 ms; com o Cook, LibLoad 2388 → 473 ms e `convertObject`
  2490 → 536 ms. Imagem conferida igual com e sem cache.
- Bug antigo achado pela chave instável: em `gpu_material.c`, sem sol no mundo (céu atmosférico e névoa), a
  direção/energia/tamanho do sol eram ponteiros para variáveis de bloco já encerrado quando o `GPU_link` lia —
  o shader recebia lixo (ex. `cons35 = vec3(2.2e38, ...)`), diferente a cada execução. Agora `static`.
- Cook não roda mais um passo de lógica: a cena inicial fica suspensa e o launcher desenha um frame (compila os
  shaders do desenho) e sai. Conferido com script que marca arquivo: não rodou. Cena sem Convex Hull agora gera
  `.cooked` (shaders), então o botão de limpar acende.
- `hash_bytes` do cache de normais/tangentes (`BL_BlenderDataConversion.cpp`) passa a ler 4 bytes por passo:
  hash 79 → 35 ms nos 12 objetos; LibLoad do teste 473 → 427 ms. Sobra a montagem dos buffers (~370 ms).
- Shaders no PC do jogador: o binário GL só vale na mesma GPU/driver, então o jogo exportado guarda os seus num
  cache do usuário (`%LOCALAPPDATA%\AnastacioEngine\ShaderCache\<jogo>-<hash do caminho>.shaders`; Linux
  `$XDG_CACHE_HOME` ou `~/.cache`), com cabeçalho `ANASHAD1` + chave da GPU/driver
  (`GPU_shader_binary_device_key`). O `.cooked` ao lado do jogo segue só leitura. Shaders novos durante o jogo
  entram no cache ao fechar.
- Aquecimento na primeira abertura (ou GPU/driver trocado): sem cache válido, `BL_SetShaderWarmUp` liga o mesmo
  modo do Cook (todas as cenas convertidas, cena inicial suspensa, um frame) e o launcher pede `RESTART_GAME`; o
  jogo volta já lendo o cache. Uma vez por arquivo e processo, e o cache é gravado mesmo vazio, para não reiniciar
  em loop. Teste exportado sem `.cooked`: 1ª abertura compilou (314 ms) e reiniciou; 2ª abertura 3 ms.
- Tela do aquecimento: `LA_Launcher` desenha fundo escuro e "Preparing shaders for this graphics card (first
  start only)..." (BLF, perfil compat) antes de converter. Conferido lendo os pixels (a captura do Windows não
  enxerga a janela GL). Launcher passa a incluir blenfont/glew com `GL_DEFINITIONS_RASTERIZER`.
- Testes do cache do usuário: chave de driver trocada no arquivo → aquece de novo; pasta impossível de gravar →
  aquece uma vez, avisa "could not write" e segue sem loop; shader de LibLoad no meio do jogo 310 ms → 3 ms na
  abertura seguinte. Aviso "compiling every shader" saiu do `CcdCookedData` para o `BL_Converter` (só quando
  aquece de fato).

## 2026-10-07 — Teste auditivo Web de Reverb Area com alternância de dois segundos

- Revisão a pedido do usuário: versão 0.1.1 troca pulsos por som contínuo em loop sem
  descontinuidade; gain 1, decay 10 s, reflections 3 e late gain 10. Mantém a limitação EFX.

- Novo gerador `tools/create_web_reverb_ab_scene.py`: Speaker 3D com WAV empacotado,
  pulsos idênticos e pausas, listener fixo e área CAVERN movida para dentro/fora a cada 2 s.
- `tools/web/reverb-ab-status.js` mostra o estado emitido pelo jogo;
  `tools/web/verify-reverb-ab.cjs` verifica logs, intervalo e saída AudioWorklet sem screenshots.
- Editor executou o gerador com exit 0; pacote usa o runtime release existente de 2026-10-04,
  sem recompilação. Edge passou seis estados (0–10 s), alternância ~2 s, effect 0/1 e gain 0,9
  na caverna; AudioWorklet running, 518144 frames, peak 0,12725. Não comprova reverb audível.
- Limitação confirmada no cache (`WITH_OPENAL=OFF`) e no header de compatibilidade:
  o backend SDL não oferece EFX. Estado Python ativo não significa aplicação de reverb no mixer.
  Usuário confirmou nenhuma diferença audível na versão contínua com reverb forte;
  pacote local em `build-web/dist/reverb-ab/`. Segunda execução: peak 0,12844, 518144 frames,
  seis estados PASS. Parser do verificador corrigido para aceitar tempo inicial -0.000.
- Suíte pura Web executada nesta sessão: 131 testes, todos OK (17,329 s).

## 2026-10-07 — Add Object carrega o objeto On Demand só quando dispara

- O atuador Add Object com alvo em Load Mode "On Demand" não converte nada na carga: guarda o nome e
  chama `BL_Converter::ConvertSceneObject` na primeira vez que adiciona (com os filhos). As vezes
  seguintes só replicam. Alvo "Editor Only" gera um aviso no console. Não é mais preciso deixar o
  atuador com o objeto vazio para evitar a carga antecipada.
- Nome vindo de propriedade: depois das camadas inativas e do External Files, procura um objeto
  On Demand da cena.
- O atuador mostra os botões With Scene / On Demand / Editor Only do objeto alvo (`logic_window.c`).
- Teste `tests/convert_flag/make_vs_libload.py`: mesmos 12 objetos por `convertObject` e por LibLoad.
  Tempo igual (~2,3 s), `convertObject` usa ~55 MB a menos; o LibLoad assíncrono não trava o frame.

## 2026-10-07 — Load Mode do objeto: com a cena, sob demanda ou só no editor

- Nova propriedade `Object.game_load_mode` (`SCENE` / `ON_DEMAND` / `EDITOR_ONLY`) sobre os bits
  `OB_TASK_CONVERT` e o novo `OB_TASK_EDITOR_ONLY` (bit 27 de `gameflag`, sem mudança de struct).
  `convert_object` continua valendo; ligá-lo tira o modo Editor Only.
- Editor Only nunca é convertido: `scene.convertObject()` e `setObjectConvert()` recusam o objeto, e filhos
  Editor Only ficam de fora quando o pai é convertido com `children=True`.
- `scene.unconvertedObjects`: nomes que `convertObject()` ainda pode criar (sem Editor Only nem malha liberada).
- `getLoadLog()`: o detalhe de "convert" traz "N left out (M editor only)".
- Outliner (motor de jogo): checkbox de Load with Scene à esquerda do olho; Editor Only aparece como fantasma.
- Painel "Loading" com os 3 modos e botões para os selecionados e filhos; textos traduzidos (pt_BR, es, ru).

## 2026-10-07 — Flag Convert vira "Load with Scene", com avisos no painel

- O rótulo da flag (`Object.convert_object`, bit `OB_TASK_CONVERT`) passa a ser "Load with Scene";
  o nome no Python e no arquivo não mudam. O tooltip cita `scene.convertObject()`.
- O painel "Game Object Tasks" virou "Loading" e vem aberto. Ele avisa os casos que antes falhavam
  em silêncio: objeto ligado sob um ancestral desligado (sai da carga do mesmo jeito), membro desligado
  de um grupo usado por um dupli group ligado, e malha compartilhada com objetos ligados
  (`freeUnconvertedData` não a libera). Com a flag desligada, mostra a chamada `scene.convertObject("nome")`
  e quantos filhos ficam de fora junto.
- Operador `object.game_load_with_scene` (botões "Load All" / "Leave Out All"): liga ou desliga a
  flag nos objetos selecionados e nos filhos deles, com undo.
- `BL_Converter::FindSceneObject` e `BL_Converter::IsChildOf` substituem as cópias que existiam em
  `BL_Converter.cpp` e `KX_PythonInit.cpp`. O teste de runtime de `tests/convert_flag/` sai igual.

## 2026-10-07 - Tesla Rhythm via Python Component

- Planejado e implementado `AnastacioTeslaRhythm`, anexado à câmera da nova
  `build/bin/demos/TeslaPiano/TeslaPiano_Rhythm.range`; fonte cinematic preservada.
- Cinco pistas A/S/D/F/G, 116 notas com acordes, música original sintetizada a 112 BPM,
  pontuação/combo/precisão, pausa, reinício, resultado e calibração de offset.
- WAV e mapa compartilham timestamps; áudio Audaspace é o relógio da descida e câmera.
  Sonda revelou oscilações pequenas na posição do backend; relógio tornado monotônico.
- Overlay post_draw preserva estado GL; câmera alterna lados frontais olhando ao Terminal,
  com fundo parentado à câmera. Controlador de piano anterior fica em estado inativo na variante.
- Núcleo passou fronteiras de julgamento, prevenção de duplicatas, perdas e mapa inteiro.
  RangeRuntime passou sonda com desenho real do HUD, relógio, julgamento, direção da câmera,
  pausa, resultado, reinício e limpeza. Evidência: `rhythm_probe_result.txt` na pasta da demo.
- `python tools/check_docs.py`: zero erros; 36 avisos de mapas existentes desatualizados.
  Aparência e latência percebida aguardam avaliação do usuário no jogo real.
- Contrato e fontes em [tesla-rhythm.md](tesla-rhythm.md).

## 2026-10-07 - Revalidacao das melhorias do Material Atlas

- Nova execucao em build/bin, sem alterar codigo: quatro casos modais passaram com exit 0
  (cancelamento inicial, cancelamento apos dois mapas, falha intermediaria e sucesso com Undo/Redo).
- Suite principal de pixels e persistencia, restauracao com save/reload e objeto compartilhado,
  integracao GI/atlas nas duas ordens e GPU AMD Radeon RX 6800M passaram com exit 0.
- Logs em debug-logs/material-atlas-{core,restore,integration}-retest.log e
  debug-logs/material-atlas-modal-*.log. Aparencia no jogo e Escape fisico seguem pendentes.

## 2026-10-07 - Cancelamento seguro do Material Atlas

- Interface passa a coordenar cinco jobs nativos do baker; Escape e a API
  material.anastacio_atlas_cancel solicitam parada. Main/mesh/nodes, validacao, packing e
  commit ficam na UI thread; a interface e operadores concorrentes de atlas ficam bloqueados.
- object_bake_api.c compartilha o inicio de job sem criar operador modal filho. Completion sink
  recebe FINISHED/CANCELLED na liberacao do job. Callback verifica G.is_break e stop do job;
  imagem parcial nao vira sucesso. ReportList privado evita leitura concorrente pela UI; report
  e callback do Render deixam de apontar para o job depois de liberar sua memoria.
- Rollback aguarda job finalizar/join antes de liberar IDs. Remove timer, restaura configuracao,
  selecao, malha e interface; commit so depois dos cinco mapas validados. Scripts/background
  permanecem sincronos; use_async=True habilita modo modal no editor com janela. Preparacao UV
  e validacao/packing continuam sincronos; nao prometer cancelamento instantaneo.
- Build RangeRuntime e depois RangeEngine, vcvars64 e VSLANG=1033: exit 0. Erro inicial C2664
  em RNA_def_property_flag corrigido com cast explicito de PropertyFlag, sem repetir cegamente.
- tools/run_material_atlas_modal_tests.py: quatro processos isolados com janela, todos exit 0.
  Cancelamento no inicio e apos dois mapas, erro Metallic fora de 0-1 e sucesso com pixels/packed
  maps/Undo/Redo automatico. Fonte/usuarios/UVs/selecao/settings preservados, sem IDs temporarios.
  A tecla fisica Escape nao foi validada: GHOST usa Raw Input e ignora PostMessage de teclado.
  Harness chama a mesma rotina nativa via API. Corrigidos Event.timer inexistente e quit dialog
  que mantinha o processo aberto; runner Python registra exit codes reais (PowerShell retornou null).
- Suites de pixels/rollback, GI nas duas ordens/GPU OpenCL e restore/save/reload passaram.
  Alguns encerramentos do harness modal avisaram 458 bytes nao liberados, origem nao determinada;
  caso final de sucesso encerrou com aviso de 64 bytes tambem visto antes desta mudanca.
  IDs de dados foram conferidos. Player final: exit 0 e ANASTACIO_ATLAS_RUNTIME_PASS.
  check_docs.py: 63 documentos, 0 erros e 36 avisos em mapas existentes; diff --check passou.

## 2026-10-07 - Restauracao explicita do Material Atlas

- Operador C++ material.anastacio_atlas_restore no painel Material Atlas. O commit do bake
  registra fonte e slot ativo com IDProperties da malha. Referencia ID sobrevive a renomeacao,
  duplicacao e salvar/reabrir; sem mudancas de DNA/headers.
- Restaura a malha fonte inteira e slots data-linked, preserva atlas com fake user e nao remove
  materiais/imagens compartilhados. Recusa modifiers, shape keys e slots object-linked.
  Atlas antigos nao recebem busca heuristica. Edicoes posteriores nao sao transferidas;
  GUI/report explicam rebake de GI quando a iluminacao foi feita depois do atlas.
- RangeRuntime compilou/linkou; RangeEngine terminou com exit 0 via vcvars64/VSLANG=1033.
  Teste --restore passou com fonte renomeada, reload, atlas compartilhado, recusa de modifier,
  slot ativo, UV fonte, packed maps e novo save/reload. Suite original de pixels/rollback passou.
  Player executou native_atlas_test.range, exit 0 e ANASTACIO_ATLAS_RUNTIME_PASS.
- Cancelamento permanece separado: object_bake_api.c bake_exec nao processa Escape em execucao
  sincrona. Exige jobs/controle de interrupcao; proxima peca aguardando revisao pelo workflow.
  Logs material-atlas-restore-{build,player-build,test,runtime}.log em debug-logs.

## 2026-10-07 — Física de malha de triângulos na conversão: metade do tempo

- A caixa local da forma (`btTriangleMeshShape::recalcLocalAabb`) varria todos os triângulos 6 vezes.
  `CreateBulletShape` agora calcula o mesmo mínimo/máximo numa passada pelos vértices dos triângulos e
  entrega pronto (`setPremadeAabb`), antes de cada forma, então vale também para `reinstancePhysicsMesh`.
- Durante a etapa de física do conversor (`CcdBeginBvhBatch`/`CcdEndBvhBatch`), o hash e a BVH de cada
  malha diferente ficam para o fim da etapa e rodam em todos os núcleos; cópias idênticas seguem
  dividindo uma BVH. Fila por thread, então o LibLoad assíncrono monta a sua. O hash agora lê 8 bytes
  por vez. `RANGE_NO_BVH_BATCH=1` volta à construção uma a uma, para comparar.
- 8 pilotos de ~327k triângulos: física 295 → 147 ms, load da cena 779 → 627 ms.
- Conferido com `tests/convert_flag/make_bvh_test.py` (malhas únicas, Shift+D, Alt+D com escala,
  LibLoad assíncrono e `reinstancePhysicsMesh`): 900 raios por grupo e 6 bolas caindo por 120 frames
  saem byte a byte iguais ao caminho original.

## 2026-10-07 — `scene.convertObject` e `bge.logic.freeUnconvertedData`

- `scene.convertObject(nome, children=True)` (`BL_Converter::ConvertSceneObject`): converte em runtime
  um objeto da própria cena deixado de fora pelo Convert, mais os filhos não convertidos. Usa a
  cena temporária de `FindOrConvertMainObject` com os layers da cena de origem: vai para `objects`
  se estiver num layer ativo, senão para `objectsInactive`. Objeto já convertido é devolvido como
  está. Pai já vivo na cena: o filho é convertido como raiz, religado com `SetParent` e posto sob
  um nó de `parentinv` com a relação da carga normal (normal, vértice, pai lento ou osso). Pai não convertido
  ou em layer ativo/inativo diferente: `ValueError`, como o load que descarta esse filho.
- Conferido no Play do editor (`make_editor_test.py` + `run_editor_test.py`, roda o player
  embutido e confere depois): os flags mudados por `setObjectConvert` voltam ao valor original e
  `freeUnconvertedData` dá `RuntimeError` sem tocar na malha.
- `bge.logic.freeUnconvertedData(scene)`: só no player standalone (`initPlayerPython` marca o Main
  como do jogo; no player embutido o Main é o do editor e a chamada dá `RuntimeError`). Libera a
  geometria (CustomData) das malhas cujos únicos usuários são objetos da cena com Convert
  desligado e não convertidos; `Mesh`, materiais e shape keys ficam. Depois disso
  `convertObject`, `setObjectConvert(..., True)` e `ConvertMeshSpecial` recusam esses dados.
  Teste de 8 pilotos, 2 convertidos: 37,5 MB liberados em 5 ms (a diferença para o `LibLoad`
  era ~45 MB). Testes: `tests/convert_flag/make_runtime_test.py` e `FREE_UNCONVERTED=1` em
  `make_test.py`.

## 2026-10-07 — Membros de dupli group respeitam o Convert

- `BL_ConvertBlenderObjects`: objetos de grupo com `convert_object` desligado não são mais
  convertidos ao instanciar o grupo (antes o flag só valia para objetos da cena). `DupliGroupRecurse`
  já ignora membros não convertidos. Teste: `tests/convert_flag/make_group_test.py`.

## 2026-10-07 — Conversão de malhas ~33% mais rápida, `getLoadLog` e armature sem pose

- `BL_ConvertDerivedMeshToArray`: a lista de vértices compartilhados (um `std::vector` por vértice
  da malha, uma alocação cada) virou cadeias num pool único (`BL_SharedVertexMap`), mesma ordem de
  busca; `RAS_DisplayArray::Reserve` pré-aloca vértices/índices por material. Vale para qualquer
  cena e para malhas de modifiers em runtime (`BL_ModifierDeformer`). Teste de 8 pilotos (~327k
  tris cada): etapa de malhas 595 → ~399 ms, load da Pista_1 ~976 → ~793 ms. Verificação
  temporária comparando busca nova x antiga: 0 diferenças em 2,46 M vértices (com e sem UV).
- `[Load] convert` detalha objetos, logic, mesh users, culling, bounds e malha (dm, normals, end).
  Nova `bge.logic.getLoadLog(clear=False)`: lista de dicts (scene, stage, ms, detail, total).
- `BL_ArmatureObject`: armature nunca avaliada (sem `pose`, ex. criada por script numa cena
  inativa) travava o player; a pose é construída com `BKE_pose_rebuild` antes da cópia.
- Medições (`tests/convert_flag/make_test.py`, opções `mat` e `arm`): material de nó com textura +
  Normal Map soma ~135 ms de tangentes (calculadas uma vez e copiadas para malhas iguais), shader
  1 compilado e 7 reutilizados; 20 armatures de 60 ossos com Action em layer inativo: ≤5 ms.
  Ainda dominam malha (~400 ms) e física triangle mesh (~345 ms). Build `RangeEngine RangeRuntime`.

## 2026-10-07 - Validacao adicional do Material Atlas

- `tools/test_material_atlas_integration.py`: GI -> atlas -> GI e atlas -> GI passaram com bake
  real de World, 256px/8 samples, sem denoise/light volume. Pixels finitos e iluminacao nao preta;
  atlas preserva pixels/UV de GI e rebake de GI preserva as cinco imagens/UV do atlas.
- GPU OpenCL AMD Radeon RX 6800M selecionada, CPU desabilitada nas preferencias: cinco passes
  e cores esperadas passaram; configuracao GPU preservada depois da operacao.
- Editor com janela: Undo/Redo restaurou dois materiais/UV fonte e depois material unico/cinco
  imagens packed. Script insere undo_push explicitamente; clique habitual permanece pendente.
  Primeira tentativa do harness perdeu contexto apos factory reset; corrigido preservando a janela.
  Ao encerrar, editor avisou um bloco nao liberado de 64 bytes; origem nao determinada.
- Pacote Web exportado por validate-web.py; preflight sem incompatibilidades. Edge 154.0.4258.62
  headless/WebGL 2 carregou cena, compilou shaders e emitiu ANASTACIO_ATLAS_RUNTIME_PASS.
  `tools/test_material_atlas_web.cjs` usa playwright-core e navegador instalado; nao captura telas.
- Logs em debug-logs/material-atlas-{integration,undo,web,web-runtime}.log. Nenhuma mudanca de
  producao nesta validacao; executaveis existentes usados. Linux sem binario atual disponivel;
  visual real, GI com denoise/volume e clique habitual de Undo seguem abertos.
- check_docs.py: 0 erros, 36 avisos de mapas existentes antes da atualizacao documental.

## 2026-10-07 — `bge.logic.setObjectConvert`: escolher objetos convertidos antes do load

- Novas funções `bge.logic.setObjectConvert(scene, object, convert, children=True)` e
  `getObjectConvert(scene, object)` em `KX_PythonInit.cpp`. Ligam/desligam o flag Convert
  (`OB_TASK_CONVERT`, painel Game Object Tasks) de um objeto e, por padrão, dos descendentes, numa
  cena ainda não carregada (busca inclui set scenes). Uso: no menu, desligar pilotos não escolhidos
  antes de `replace("Pista_1")`. `ValueError` se cena/objeto não existir; retorna quantos mudaram.
- Flags originais são guardados e restaurados em `exitGamePython()`, só para objetos ainda no
  `G.main`: no Play embutido as mudanças não vazam para o editor nem para o `.blend` salvo.
- Limites: só vale antes da conversão da cena; membros de dupli group ignoram o flag; logic bricks
  apontando para objeto desligado perdem o alvo; objeto ligado a várias cenas é afetado em todas;
  dados brutos do mesh continuam na RAM (economiza conversão: GPU, física, logic).
- Teste `tests/convert_flag/make_test.py` (8 pilotos pesados, 3 rodadas): load da Pista_1 com todos
  ~972 ms / 680 MB; com 2 via setObjectConvert ~356 ms / 466 MB; com 2 via LibLoad de arquivos
  separados ~377 ms / 421 MB. Custo dos flags ~0,05 ms. Build `RangeEngine RangeRuntime` passou.

## 2026-10-07 — Material Atlas nativo em C++ e correções de bake

- Nova ferramenta em Properties > Material > Anastacio Material Atlas. Operador C++
  `material.anastacio_atlas_bake`; painel padrão apenas invoca o operador, sem depender do addon.
  Um mesh ativo, materiais PBR opacos com Principled: Base Color, Roughness, Metallic, Specular e
  Normal, packed PNG 16 bits, UV AnastacioAtlas e material único. Malha fonte fica como backup;
  materiais fonte e demais objetos compartilhando a malha não são alterados.
- Reutiliza `ae_uvatlas` diretamente; triangulação real e detecção de UV conflitante por loop.
  Bake de cor/scalars por emissão evita iluminação duplicada e Base Color preto em materiais
  metálicos. Normal usa tangent space do atlas, preservando a UV fonte do Normal Map.
  Não aplica denoise de GI em mapas físicos; Lightmap e configuração de iluminação permanecem.
- `bake_api.c`: busca de UV nomeada corrigida de CD_MTFACE para CD_MLOOPUV; inicialização de
  primitivas inválidas acontece antes de retornar por UV ausente; stride da normal por polígono
  corrigido para poly * 3. A UV nomeada incorreta provocou crash reproduzido durante o teste.
- Execução prepara cópias, verifica os cinco passes/pixels, cria o material e só então aplica.
  Restaura render, samples/device e seleção; falha no pack libera temporários. Node tree final é
  embedded ID do material. Stubs de progresso adicionados ao player para permitir link do editor
  compartilhado, sem UI de bake no standalone.
- `ninja RangeEngine RangeRuntime` com vcvars64 e VSLANG=1033 passou; instalação em build/bin.
  No rebuild final, player e editor foram construídos em chamadas separadas, nessa ordem:
  a chamada conjunta apresentou LNK1104 no player e a instalação do editor tentou ler o EXE ausente.
  `ninja RangeRuntime` e depois `ninja RangeEngine` passaram sem alterar flags de compilação.
  `tools/test_material_atlas.py` passou: seis materiais, metal total, gradiente na UV fonte, normal
  inclinada reconstruída na UV de atlas, source/Lightmap preservadas, mesh compartilhado,
  rejeição de transmissão, rollback de pack degenerado, proteção contra rebake e save/reload.
  Também valida UV fonte ausente e rollback após passes executados com valores fora de 0–1;
  o formato PNG não pode cortar silenciosamente mapas HDR/dados inválidos.
  RangeRuntime carregou a cena, compilou shaders e confirmou material único, encerrando com código 0.
- Limites e pendências no [plano](material-atlas-plan.md): materiais legados, vários objetos,
  transparência, modifiers/shape keys e grafos mais amplos não entram nesta primeira peça.
  Visual no jogo real, Undo na interface, GPU e Web/Linux ainda pendentes.
- Check documental padrão encontrou arquivos rastreados removidos por outra tarefa (ex.
  `docs/parallel-work-plan.md`); execução do mesmo verificador filtrando arquivos ausentes passou
  com 0 erros e 35 avisos de mapas existentes. Nenhum arquivo removido foi restaurado.

## 2026-10-07 — pesquisa e preparação do atlas de materiais

- Complemento: auditoria do Baked Lighting atual, matriz de reutilização de UV/xatlas, bake Cycles, GPU, padding e progresso; contrato de coexistência Lightmap + AnastacioAtlas. Na etapa de preparação somente documentação foi alterada.

- Auditoria estática do `automate_atlas_bake.py` 1.3: gera mapas, mas não cria material final; falhas de passe podem terminar em FINISHED; UVs, materiais e imagens requerem proteção.
- Pesquisa de Material Combiner, Bake Groups, BakeToSingleMaterial e Auto-Bake, com versões/API e licenças observadas. Recomendação: evolução própria e reutilização das capacidades locais de UV/bake.
- [Plano](material-atlas-plan.md) registra contrato, etapas, limites, matriz de validação e fontes. A implementação foi autorizada posteriormente e registrada em entrada separada.

## Texture Paint: traços Line e Curve voltam a pintar (2026-10-07)

- `paint_image.c`: a checagem "mouse sobre face do objeto ativo" (`fff04797`) lê o backbuf de seleção a cada
  pincelada. Line e Curve geram as pinceladas de uma vez, sem redesenho; depois da primeira o backbuf devolve
  as cores da viewport (índices como 466210 numa malha de 6 faces) e o traço inteiro era descartado. Esses
  traços agora pulam a checagem (`texture_paint_brush_is_batched`); o traço livre continua com ela.
- Dicas do rodapé: modo Curve mostra os atalhos da curva (Ctrl LMB ponto, Enter pinta); Line diz
  `Drag + release`.
- Validado: curva por script altera os pixels; usuário confirmou pintura com Line e Curve.
- Em aberto: crash por corrupção de heap (`0xc0000374`) visto em 06/10 e 07/10 pintando, sem reprodução.

## Editor: dicas de atalho nos modos de pintura e sculpt (2026-10-07)

- `view3d_draw.c`: faixa no rodapé da 3D View, alinhada à esquerda e acima da barra flutuante Play/Standalone,
  com tecla + ação para Texture Paint, Sculpt, Vertex Paint e Weight Paint (tirado dos keymaps de
  `paint_ops.c`). Contextual: traço Line mostra `Drag Draw line · Alt Snap angle`; Fill com degradê mostra
  `Drag Gradient direction`. Quebra em linhas quando a viewport é estreita. O BLF desliga `GL_BLEND` a cada
  texto, por isso o blend é religado antes de cada moldura.
- Textos em inglês via `IFACE_`/`N_`, traduzíveis por Preferences > International Fonts.
- Liga/desliga: `UserDef.uiflag2` `USER_HIDE_PAINT_HINTS` (negativa, prefs antigas mostram as dicas), RNA
  `show_paint_hints`, em Preferences > Interface e no menu de botão direito do cabeçalho da 3D View
  (`screen_ops.c`). Nada novo no .blend da cena.
- `properties_paint_common.py`: topo do painel do pincel com `Free | Line | Curve` (`stroke_method`) e
  `Solid | Gradient` (`use_gradient`); o checkbox de degradê do fim do painel saiu.
- Build `RangeEngine` OK; screenshot validado em Texture Paint e Sculpt. Botões do painel ainda sem teste manual.

## Viewport: overlays restantes no estilo Blender 5 (2026-10-07)

Linhas com `GL_LINE_SMOOTH` + blend (desligado no picking, estado de blend do chamador restaurado),
larguras e pontos escalados por `U.pixelsize`, pontos redondos (`GL_POINT_SMOOTH`).
- `view3d_draw.c`: cursor 3D com anel de 8 traços vermelho/branco, halo escuro e cruz com vão; eixo Z do
  grid fino e suave; nome da vista e info do canto com sombra (novo `BLF_shadow_default` em `blf.c`).
- `drawobject.c`: origem do objeto quase opaca com borda escura; wire de curva/texto/superfície/metaball;
  edição de curvas (alças, splines, pontos); lattice; normais e marcas seam/sharp/crease/bevel do Edit Mode;
  bounds, colisão, rigid body e texture space; moldura do empty de imagem; particle edit.
- Transform: linhas de restrição, círculo proporcional, snap e helplines suaves; snap ativo vira anel com
  halo e ponto central. Knife suave e com pontos redondos. Motion paths suaves com pontos redondos.
- Anel do pincel: 96 segmentos, 1,5 px, halo escuro; no Sculpt alpha 0,8.
- Sem mudança: ruler e gestos de seleção (já seguiam o padrão), desenho de partículas fora do particle edit.
- Build `RangeEngine` OK; validação visual pendente.

## Viewport: bones e cursor de pintura no estilo Blender 5 (2026-10-07)

- Referência: fonte do Blender 5.0 em `D:\blender5-ref` (sparse: `sculpt_paint`, `uvedit`, `blenkernel`,
  `geometry`, `draw/engines/overlay`). Só overlays; shading dos meshes e formato do .blend inalterados.
- Bones (`drawarmature.c`): sólidos sem luz GL, com a mistura de 2 tons do
  `overlay_armature_shape_solid_vert.glsl` (luz `(0.1, 0.1, 0.8)` em view space, tom escuro = 35% da cor) em
  Octahedral, B-Bone (caixas) e Envelope (esfera/cilindro próprios no lugar do GLU). No Object Mode, arestas
  finas suaves na cor de wire do objeto (laranja quando selecionado); a primeira tentativa, um contorno escuro
  grosso por silhueta, foi rejeitada pelo usuário. Wire e Stick com linha suave, 2 px no bone selecionado.
  Seleção por clique (`G_PICKSEL`) continua com o desenho antigo.
- Axes dos bones (`drawaxes_colored` em `drawobject.c`): X/Y/Z em vermelho/verde/azul misturados com a cor do
  texto (0.1 selecionado, 0.65 não selecionado), letras mais claras, linhas suaves. Empties sem mudança.
- Cursor do pincel (`paint_cursor.c`): fora do Sculpt, cinza 0.75 com alpha 0.9 como os brushes essentials do
  5.2; só substitui o vermelho padrão, então uma cor de cursor customizada salva no arquivo é mantida.
- Texture Paint em plano grande perto da câmera: o Blender 5.0 tem o mesmo descarte do triângulo inteiro
  quando um vértice fica antes do near clip (`project_paint_flt_max_cull`, com `TODO`); não há correção para
  portar, e o teste de bucket da engine já é mais completo (aresta `v3-v1`).

## Multiplayer: correções da revisão Steam, retorno à sala e adaptadores (2026-10-07)

- ImGui Python: `push_style_var`/`pop_style_var` com constantes `STYLE_*` e
  `load_default_font(size)`, fonte da engine com ícones ForkAwesome em outro tamanho. O atlas
  fica travado durante o frame, então o tamanho é montado no `NextFrame` seguinte (retorna
  `None` até lá). Menu `AnastacioNetworkComponent` redesenhado (16 px, tema, ícones); capturas
  de configuração, sala e espera conferidas no player.
- Testes de plataforma da rede (local, 2026-10-07): Linux (WSL Ubuntu, GCC 15) build isolado com
  121/121 gtests, incluindo o plugin ABI via `.so`; wasm (emsdk local) 60/60 no filtro do CI, golden
  incluídos (rodar no node Linux: com `NODERAWFS` no Windows o gtest aborta sem cwd, e o caminho
  `D:/…` do golden precisa de um link `D:` → `/mnt/d` na pasta atual). Interoperabilidade:
  `net_echo` cliente Linux→servidor Windows (ENet) e Windows/wasm→servidor Linux (ENet e
  WebSocket), 3/3 ecos. Navegador: `RangeRuntime --server` no Windows + `net_web_watch` no Chrome
  headless (`--enable-logging=stderr`, sem playwright): `NETWEB PASS spawns=1 snapshots=40`,
  servidor `NETTEST server PASS`. Falta o RangeRuntime completo no Linux e o player web da engine.
- ImGui Python: `push_item_width`/`pop_item_width`/`set_next_item_width`; campos, slider e chat
  do menu de rede agora ocupam a largura do conteúdo. `load_font` não mexe mais no atlas no meio
  do frame: valida o arquivo, enfileira e devolve o id definitivo (fila única com
  `load_default_font`, montada em ordem no `NextFrame`); `push_font` com id ainda na fila usa a
  fonte atual, mantendo push/pop balanceados.
- Revisão final: sair da sala preserva convites não lidos; "Iniciar partida" some durante a
  partida; o controlador guarda a cena da sessão ao hospedar (`lobby_scene`). No RolimaRacer,
  o botão de resultado online faz o host chamar `return_to_lobby` (cliente aguarda) e `on_lobby`
  limpa HUD/resultado e reabre `_network_menu`. Só checagem de sintaxe; falta teste no jogo real.
- Complemento Windows lê `+connect_lobby` dos argumentos reais do processo, com tokens
  completos, validação de ID e suporte a caminhos com espaços. Mantido fallback da API Steam.
  Player externo aceita argumento de convite após o arquivo, sem tratá-lo como filename.
- Cancelamento e timeout retiram CCallResults, zeram pending e permitem nova operação.
  Handles tardios de create/join são recolhidos separadamente para deixar salas abandonadas;
  acompanhamento limitado a 64 operações. Teste SDK passou cancelar e recriar sem espera.
- Eventos de desconexão não são descartados; novas conexões são limitadas quando a fila
  acumula. Snapshot/Input descartam mensagens antigas por número da lane. ReplicaClient
  já descartava snapshots antigos por tick e InputQueue já descartava inputs consumidos.
  Membro cuja lista local ainda não atualizou aguarda até 3 segundos, com limite de conexões.
- `Range.network.return_to_lobby()`/`on_lobby` resetam partida/prontidão e notificam clientes.
  Controlador reabre Steam; retorno com nome de cena espera seu carregamento no host.
  Componente tem show/hide/return_to_lobby e reaparece ao voltar; show explícito funciona
  durante a partida. Convite em sessão pede confirmação, chat usa nomes, LAN mostra IPv4
  locais/porta, nome só é escrito ao editar e capacidade usa slider 2..64.
- Agente solicitado pelo usuário corrigiu adaptadores RolimaRacer: início delegado uma vez
  ao NetworkManager, responsável persistente pelo tick no SteamComponent e fallback no menu,
  enable_steam=False evita init e seleção de pista/carro fica com host. Pacote instalado
  foi adicionado ao ignore do jogo. Assets/veículos não alterados nem mudanças commitadas.
- Builds MSVC do complemento/editor/player e CTests passaram. Teste determinístico do
  complemento cobre argv, cancelamento/timeout, fila e sequenciamento; teste dos adaptadores
  simula on_start atrasado e confirma início único, tick, convite e chat. Dois players ENet
  passaram duas partidas, retorno/reset e reentrada; regressão spawner passou.
- SDK socket pair passou canais/handshake/replicação; menu Steam passou retorno, busca
  pública após propagação de metadados e segunda partida. Primeiro teste de busca consultou
  antes da publicação; aguardada propagação e PASS. Cena mínima de adaptadores passou
  pista → menu: corrigido o teste para resolver o componente vivo após a troca, em vez de
  conservar proxy destruído. Exportado Steam passou convite argv entregue ao componente
  e menu real; exportado LAN passou sem DLL Steam. Teste de lobby de baixo nível não pode
  competir com o componente pela mesma fila; prova de convite exportado usa o controlador.
- Exportador foi conferido contra distribution-0.1.md: RangeRuntime como player, Python
  completo e blender.crt são requisitos do pacote testado, já registrados na entrada anterior.
  Nenhum release publicado. Convites reais entre contas, relay externo, condição de ordem
  dos membros e corrida/carros reais continuam pendentes; argv com ID fictício não os prova.

## Multiplayer: transporte Steam, salas, componente e exportação nativa (2026-10-07)

- ABI C v2 do complemento, adaptador ITransport em Network e seleção `transport='steam'`
  em host/join. Control/Rpc confiáveis em lanes separadas; Snapshot/Input não confiáveis;
  envelope versionado preserva payload/protocolo nativo. Unload bloqueado com transportes vivos.
- Complemento SDK: P2P, poll groups, limites de payload/orçamento, identificação de peers,
  consulta de rota e desativação de ICE direto para prova de relay; callbacks compartilhados.
  Salas públicas/amigos, filtros jogo/build/protocolo, convites, cancelamento/tardios,
  host saindo e acesso por membros quando há lobby. Sem migração automática de host.
- Componente e estado reutilizáveis em `release/scripts/modules/anastacio_network/`, com menu
  ImGui LAN/Steam, pronto/chat/iniciar/sair. Player adiciona scripts/modules; editor purga
  helpers com Range temporário, inclusive quando importados por adaptadores de jogo.
- RolimaRacer: net_menu virou adaptador da engine, configuração em network_settings;
  SteamComponent compartilha init/callbacks e idioma/conquistas; NetworkManager coordena
  sala/saída e pista. RPC de pista não chama change_scene no cliente (SceneChange é do host).
  Assets `.range` e veículos originais preservados. Scripts anteriores do menu/Steam guardados
  localmente em build-steam/game-script-backup antes da alteração.
- Exportador legado: módulo reutilizável incluído mesmo sem Copy Scripts, seleção opcional de
  pasta Steam, Python completo e blender.crt, player RangeRuntime e perf_counter. Instalador
  explícito para outros exports nativos. AppID dev só entra com opção explícita; nada publicado.
- MSVC: complemento, RangeEngine/RangeRuntime, CTest rede PASS. SDK socket pair passou quatro
  canais nos limites 1200/65536, handshake, chat, transform/propriedade, spawn/despawn/ownership.
  Primeiro probe de spawn não inseria objeto no IWorld do teste; corrigido o fixture e PASS.
- Steam online numa conta: criar/listar sala pública com filtros, metadados, cancelamento,
  host nativo e unload guard PASS. Componente com ImGui no player PASS. Cópias dos adaptadores
  RolimaRacer em cena mínima passaram init compartilhado e transição para Pista_1.
- Regressão LAN spawner em dois players PASS (movimento, propriedade, spawn, pronto/chat/início
  e descoberta). Exports Steam/LAN executados e players passaram; LAN sem DLL Steam.
  ZIP local extraído para build-steam/export-extracted: Game.exe passou com sala real e componente.
- Pendentes: relay real entre duas redes/contas, convites aberto/fechado, corrida/carros reais,
  AppID comercial/conquistas, review da distribuição pública e Linux. Testes locais não são
  evidência desses itens. [Procedimentos](steam-complement-development.md).

## Multiplayer: inicialização Steam online validada, B2 (2026-10-07)

- Steam iniciada localmente; smoke test no RangeRuntime headless com AppID 480 e conta
  conectada confirmou inicialização SDK, identidade, callbacks e shutdown/reinit.
- `STEAMTEST real SDK online PASS` e `STEAMTEST PASS`; contexto de prova final permaneceu
  ativo até StopEngine, que o encerrou corretamente. Log local em build-steam/online-runtime-test.log.
- B2 encerrado para Windows/AppID de desenvolvimento. Transporte, salas, migração de
  conquistas/idioma e validação com AppID comercial continuam pendentes; jogo não foi alterado.

## Multiplayer: inicialização opcional Steam, B2 offline (2026-10-07)

- Novo projeto separado `source/complements/anastacio_steam/`: SDK local, DLL opcional,
  validação do AppID de lançamento, cliente/conta e dono existente; sem relançar editor.
- Serviço por processo em Network, API Python initialize/status/shutdown e bombeamento no
  NextFrame; StopEngine libera após destruir componentes. Nenhum script do RolimaRacer alterado.
- Builds Windows/MSVC de complemento, RangeEngine e RangeRuntime passaram. CTest da rede PASS.
  Smoke test no player headless: API, uint64, callbacks, duplicação e limpeza PASS; DLL real
  carregou e reportou `Steam client is not running`. Init online não validado, Steam fechada.
- Diagnóstico do erro Windows 126: dependência CRT inicial removida com CRT estático;
  a falha persistiu até normalizar separadores de caminho para busca DLL_LOAD_DIR. Provas
  isoladas WinDLL com caminho nativo carregaram; reteste no player passou depois do fix.
- [Guia local](steam-complement-development.md) e script `tools/net_engine_test/steam_runtime_test.py`.
  SDK mantém warnings C4996 nos próprios headers. Sem export/release, transporte ou salas.

## Multiplayer: carregador opcional do complemento, B1 (2026-10-07)

- ABI C v1 e carregador RAII em Network, sem SDK Steam: caminho absoluto, busca Windows
  restrita ao diretório da DLL/System32, validação de tabela e limpeza de contexto/biblioteca.
- Quatro DLLs de prova testam ciclo de vida, identidade uint64, falha/retry de init,
  recarga, versões/tamanhos incompatíveis e ponteiro ausente. Não são complemento Steam real.
- Builds MSVC `build-net/net_tests` e `build/ge_network` passaram. CTest da rede passou.
  Sem API Python ou ligação do serviço ao runtime; próximos passos na etapa B2.

## Multiplayer: inventário inicial do complemento Steam (2026-10-07)

- Consulta bpy no RolimaRacer.range pelo editor de build/bin, sem salvar: SteamComponent,
  NetworkManager, NetworkMenu e quatro NetworkVehicleSync confirmados; processo saiu com c?digo 0.
- SDK 1.55 local encontrado, incluindo lanes; AppID de desenvolvimento ? 480, comercial pendente.
- [Decis?o proposta](steam-multiplayer-plan.md#2-arquitetura): pacote reutiliz?vel da engine, complemento
  opcional por ABI C, ?nico dono do runtime e canais compat?veis com a sess?o atual.
- Pr?xima pe?a isolada: carregador e DLL de prova antes da integra??o SDK. N?o houve mudan?a C++
  nem gameplay; exportador efetivo e distribui??o do complemento ainda precisam ser fechados.

## Multiplayer: plano do complemento Steam (2026-10-07)

- Criado [plano do complemento Steam](steam-multiplayer-plan.md), com salas/convites Steamworks e
  adaptador opcional para o transporte da rede nativa. Componente e menu reutilizáveis devem ser
  distribuídos pela engine; RolimaRacer mantém configuração e regras da corrida.
- Etapas incluem inicialização única, contrato de canais/identidade, prova de relay em duas redes,
  integração de sessão, corrida real e distribuição. Não implementado; nenhum C++ ou jogo alterado.
- Fontes oficiais Steamworks consultadas; SDK/AppID e forma de distribuição precisam ser conferidos
  no inventário inicial. Engine padrão continua independente da biblioteca Steam.

## Sombra: atualização automática para Spot/Point (2026-10-07)

- Nova opção por lâmpada **Auto Update** (Spot/Point, painel de sombra; `LA_AUTO_SHADOW`, RNA
  `use_auto_shadow_update`, Python `light.autoShadowUpdate`), desligada por padrão. Com ela, a sombra só é
  redesenhada quando a lâmpada (transform, distância, cone, clip, bias, layer) ou algum objeto dentro da distância
  dela mudou, entrou ou saiu; objetos com deformador (armature/shape keys) contam sempre como movidos.
  Comparação no snapshot de bounds das passadas de sombra (`KX_Scene::GetShadowCullSnapshot`) em
  `KX_ShadowRenderer.cpp` (`AutoShadowStillValid`); `updateShadow()` e mudança na lista de casters forçam
  o redesenho. Limitação: movimento só por shader de vértice (vento/grama) não é detectado; deixe Auto desligado
  nessas lâmpadas. Etapa 1 do plano de otimização de luzes (etapas 2-3 sem GLSL; 4-5 dependem dos shaders).
- Teste `tools/create_auto_shadow_test.py` (`projects-teste/auto_shadow/`): 8 Points com sombra, 441 cubos,
  um cubo girando perto de 2 lâmpadas. Auto desligado: 48 passadas/8 lâmpadas por frame; ligado: 12/2.
  FPS travado em 60 nos dois (RX 6800M), então o ganho de tempo ainda não foi medido; falta a checagem visual
  do usuário (sombra acompanhando o cubo, sem sombra congelada).

## Demos de nós: cópias revisadas com frames e controles robustos (2026-10-07)

- Revisadas as 11 receitas da lista do usuário, com cópias `_revisado.range` em
  [`demos/revisados/`](../demos/revisados/README.md). Originais `.range` e geradores preservados.
  `tools/review_recipe_nodes.py` abre os assets existentes e organiza materiais, World, lâmpadas e
  grupos em frames por etapa, com notas separadas e colunas por dependência. Parentes são atribuídos
  antes das posições, evitando deslocamentos relativos da API 2.79; nós altos têm espaço reservado.
- Dissolve: extremos exatos (q <= 0 inteiro, q >= 1 invisível), brasa limitada à parte visível e
  largura única ligada à faixa e ao gradiente. Neve/musgo: extremos exatos de Amount, independentemente
  de ruído/suavidade; ruído em Object acompanha o objeto, normal do mundo mantém orientação da cobertura.
- Água: espuma acompanha Bump das ondas; materiais da costa usam Geometry Position para a altura do
  mundo. Triplanar: Bump discreto pela luminância (aproximação desligável por Strength = 0).
  Interior Mapping: dimensões limitadas a 0.001 nos divisores; limites nas entradas do grupo.
  Escudo, lava e shaders de vértice de vento/grama/pelos mantêm a lógica original; frames indicam
  o texto GLSL correspondente. Nenhuma mudança em C++ ou no build.
- Toon: a primeira rodada do player avisou que o material de contorno não tinha vértices/primitivas.
  O casco Solidify ainda estava no modificador, mas o conversor usa a malha base (`CDDM_from_mesh`).
  Aplicado somente o modificador Contorno na cópia, preservando espessura, normais invertidas e slot
  de material; o gerador verifica que as faces do contorno existem. As faixas de iluminação não mudam.
- `python tools/validate_recipe_nodes.py`: **11/11 PASS** no player atual de `build/bin/` (RX 6800M),
  cada cópia temporária executando 120 ticks de lógica e encerrando, sem erros de shader/Python detectados.
  Testes percorrem conexões Math reais para os extremos, verificam limites dos frames e comprovam por
  SHA-256 a preservação dos originais. Os assets entregues não encerram automaticamente; logs e cópias
  de teste ficam em TEMP. A primeira execução do gerador expôs uma falha no avaliador de testes
  (override de quantidade no nó Math de Time); corrigido antes da validação completa.
- Validação visual da qualidade dos efeitos e do layout permanece para o usuário no editor/jogo real;
  não foi usada captura automatizada. `check_docs.py` antes da atualização: 54 erros/4 avisos já existentes
  nos mapas/referências, relacionados a linhas de código fora desta revisão.

## Tesla Piano: acentos de partículas GPU (2026-10-07)

- `tools/add_tesla_gpu_effects.py` adiciona 11 emissores nativos, com pool total de 348 partículas:
  oito Sparkle azulados nos toros (32 cada), carga sutil na bola central (20) e dois Smoke baixos
  nas laterais (36 cada). Sem texturas externas, shaders novos ou alterações em C++.
- Controlador musical aciona o emissor correspondente por 0.45 s; espaço aciona todos por 0.75 s.
  A opacidade cai nos últimos 0.2 s antes de desligar. Névoa e carga central são ambientes contínuos.
- Atualizada `TeslaPiano_Cinematic.range`, preservando backup `TeslaPiano_Cinematic_before_gpu_effects.range`.
  Sonda no runtime passou: acionamentos reais de nota/espaço, emissores ativos, redução temporizada
  e desligamento (`debug-logs/tesla-gpu-result.txt`). `check_docs.py`: mesmos 35 erros/23 avisos anteriores.
  Aparência e desempenho precisam ser avaliados pelo usuário no jogo real.

## Tesla Piano: UV do fundo e tremor reduzido (2026-10-07)

- Fundo preto diagnosticado na cena salva: plano `Anastacio_Fundo_Industrial` sem qualquer UV.
  A cena já usava Game PBR, no qual Image Texture/Emission são suportados. Corrigido com UV
  completo 0..1 e nó UV Map ligado explicitamente à imagem; textura convencional adicional
  disponível para fallback legado. A autoria usa `uv_textures.new` da API 2.79.
- Amplitude do tremor 0.045 → 0.012, frequência 18 → 14 Hz, decay 0.65 → 0.85/s, roll desligado;
  impulso por nota 0.24 → 0.18 e espaço 1 → 0.85. Fator do blur associado 0.75 → 0.35.
- `tools/fix_tesla_background_shake.py` atualiza a cena com backup separado; corrigida também a
  criação de UV em `tools/upgrade_tesla_atmosphere.py`. Gravação e verificações de UV/nós/amplitude
  bem-sucedidas no editor. Validação visual do fundo deve ser feita pelo usuário no jogo real.

## Tesla Piano: foco central e Camera FX (2026-10-07)

- `tools/configure_tesla_camera_fx.py` configura a câmera de `TeslaPiano_Cinematic.range`
  com foco Object no `Terminal` (bola central), faixa nítida de 8 m, suavização de 0.2 s,
  DOF Medium com blur de 3.5 px e diafragma de seis lâminas.
- Speed Blur e Directional Blur ligados com forças moderadas e Protect Focus; Cat Eye Bokeh
  suave e vinheta de 0.12. O Speed Blur acompanha trauma² via `speedOverride`, pois o tremor
  por lens shift não translada a câmera. Sem trauma, o override volta a zero.
- Cena atualizada com backup `TeslaPiano_Cinematic_before_camera_fx.range`. Sonda separada
  no runtime confirmou foco válido no Terminal, efeitos ligados, blur seguindo o impacto
  e voltando a zero, além da inicialização musical (`debug-logs/tesla-focus-result.txt`: PASS).
  Avaliação visual permanece no jogo real pelo usuário.

## Tesla Piano: tremor musical e fundo industrial (2026-10-07)

- `tools/upgrade_tesla_atmosphere.py` aplica o tremor existente de `KX_Camera` ao controlador
  musical: cada nota chama `shake(0.24)` e espaço chama `shake(1.0)`. O trauma nativo acumula,
  limita em 1 e decai a 0.65/s; amplitude 0.045, frequência 18 Hz e roll ligado no Camera Game FX.
- Gerada paisagem industrial noturna com imagegen integrado, salva em
  `build/bin/demos/TeslaPiano/textures/tesla_background.png` e empacotada na cena. Plano de fundo
  emissivo, alinhado à câmera, sem colisão e com margem para tremor.
- Entrega em `build/bin/demos/TeslaPiano/TeslaPiano_Cinematic.range`, preservando as versões
  original e PBR. Execução no editor e teste no runtime bem-sucedidos; sonda separada confirmou
  inicialização do piano, impulso isolado, acumulação rápida, redução até zero e impacto forte.
  Resultado em `debug-logs/tesla-shake-result.txt`. Aparência/enquadramento e sensação do tremor
  aguardam avaliação do usuário no jogo real; nenhuma captura automática usada como prova visual.

## Tesla Piano: materiais procedurais PBR (2026-10-07)

- `tools/upgrade_tesla_materials.py` transforma uma cena existente sem recriar sua lógica e grava
  uma cópia irmã `TeslaPiano_PBR.range`. Aplicado a 35 objetos da demo em `build/bin/demos/TeslaPiano/`.
- Nós editáveis: cobre com espiras horizontais, aço com microtextura, bases grafite, concreto com
  variação de cor/relevo e máscara procedural de rugosidade molhada, terminal e teclas emissivos.
  Game Shading Nodes ligado; luz Hemi convertida em Sun, compatível com Game PBR.
- Build `RangeEngine` bem-sucedido com `vcvars64.bat` e `VSLANG=1033`; execução do script e gravação
  bem-sucedidas. Runtime manteve-se aberto no teste de inicialização; validação visual e musical
  no jogo real pendente. A geometria/cenário da referência artística não foi recriada.
- `check_docs.py` encontra 35 erros e 23 avisos preexistentes, sobretudo linhas dos mapas de código
  alteradas por trabalho paralelo; nenhum mapa foi reescrito nesta tarefa.

## Chuva: poças d'água (2026-10-07)

- Weather > Rain > Puddles (`WO_WEATHER_RAIN_PUDDLES`, bit 11). Campos novos no DNA: `rain_puddle_amount`,
  `_size`, `_darkness`, `_reflection`, `_distance`, `_min_up` (versioning dá os padrões 0.5/4/0.4/0.8/40/0.9).
- No filtro de chuva (jogo e viewport): ruído em XY do mundo nas superfícies viradas para cima; borda
  molhada escura, água refletindo a cor horizonte/zênite do World com fresnel, e a normal dos Ripples
  distorce o reflexo. Profundidade/normal agora calculadas uma vez para poças e ripples.
- Game property `puddles_effect` com a mesma regra dos outros efeitos (bit 4 de `KX_RainSurfaceMask`).
- Com Intensity 0 o filtro continua desenhando as poças (secam pelo Amount). `setWeather`: `puddles`,
  `puddle_amount`, `puddle_size`, `puddle_darkness`, `puddle_reflection`, `puddle_distance`, `puddle_min_up`.
- Ripples + Puddles: o fresnel usa a água plana e a refração dos ripples dentro da poça foi reduzida,
  para os anéis não ficarem azuis demais.
- Screen Space Reflection opcional (`WO_WEATHER_RAIN_PUDDLE_SSR`, bit 12; `setWeather('puddle_ssr')`): 32 passos
  em world space contra o depth, refino por bisseção, cai no céu onde o raio sai da tela ou passa atrás de objeto.
- Only in Puddles em Ripples (bit 13) e Splash (bit 14), `ripple_puddle_only`/`splash_puddle_only`: o efeito só
  aparece na água da poça e liga o Puddles junto. As duas podem ficar ligadas: vão em `Puddle1.x = 1 + 1 + 2`.
- Revisão: `fwidth` da borda das poças saiu de dentro do branch por pixel (derivada indefinida em fluxo
  não uniforme) e `setWeather('puddle_ssr')` ganhou o setter que faltava.

## Chuva: Ripples/Splash/Aura por propriedade, ajustes iguais e raios laterais (2026-10-07)

- UI do Weather > Rain: checkbox Droplets no topo; Ripples e Splash com a mesma lista e ordem
  (Intensity, Size, Rate, Normal, Distance, Upward Surface). Campos novos no DNA: `rain_ripple_size`,
  `rain_ripple_rate`, `rain_splash_normal`, `rain_splash_min_up` (antes fixos no shader: 1, 0.8, 1, 0.7);
  viewport e engine usam os mesmos valores.
- Game properties `ripples_effect`/`splash_effect`: se algum objeto tiver, só ele recebe o efeito; sem
  nenhum, continua em toda superfície. `KX_RainSurfaceMask` desenha os objetos marcados numa textura RG32F
  (bits + profundidade de vista) e o filtro de chuva compara com a profundidade da cena. Não segue
  armature/shape key. Só no jogo (a viewport mostra em tudo).
- Aura: propriedade padrão `aura_chuva` → `aura_rain_effect` (versioning renomeia no World e nos objetos);
  sem objeto marcado, todo objeto com malha dentro de Distance recebe a aura.
- Lightning > Sideways Bolts (`WO_WEATHER_RAIN_LIGHTNING_SIDE`): metade dos raios corre na horizontal
  entre nuvens. `setWeather`: `ripple_size`, `ripple_rate`, `splash_normal`, `splash_min_up`, `lightning_side`.
- Otimizações: a máscara pula objetos fora da câmera ou além da Distance (pela esfera do AABB) e não
  redesenha quando câmera/objetos não mudaram; Aura mede a Distance pelo AABB (não pela origem) e, sem
  objeto marcado, usa só os 32 mais próximos; splash rejeita pela máscara antes de reconstruir
  profundidade/normal. Corrigido teste de bit da máscara (objeto com as duas propriedades perdia o splash).

## Sombra com materiais Clip / código de vértice corrigida + demo de pelos (2026-10-07)

- Materiais que fazem a sombra com o próprio shader (Clip, alpha-to-coverage e, desde 2026-10-06, opacos
  com código de vértice) deixavam a cena inteira "na sombra" e travavam a GPU (~60 ms). Na passada de
  sombra o material ligava como sampler a textura de profundidade da lâmpada que era o próprio alvo
  (feedback) e recalculava luzes/matrizes compartilhadas da lâmpada com a vista dela. Agora, com
  `GetShadowMode() != RAS_SHADOW_NONE` (`GetDrawingMode()` não marca a passada de sombra): sem
  `ProcessLighting`/`UpdateLights` e sem lâmpadas ligadas (unidades de textura de sombra esvaziadas).
  Objetos com esses materiais passam também a receber sombra corretamente (a grama da demo de vento
  ficou mais escura por isso).
- Código de vértice do usuário: `UV`, `ORCO`, `TANGENT` e `COLOR` eram globais inicializadas com
  atributo (inválido no GLSL atual: o shader não compilava e o material ficava branco); viram `#define`.
- `tools/create_fur_test.py` → `demos/pelos.range`: pelo em 40 cascas no vertex shader
  (`pelos_vertex.glsl`, `#define` ajustáveis), fios afinando, gravidade e vento, xadrez e malhado; ~42 FPS
  com duas Suzannes e sombra na RX 6800M.

## Efeitos de câmera não recompilam mais ao ligar/desligar (2026-10-07)

- `KX_2DFilterManager::UpdateCameraFX` removia os passes `FILTERPASS_CAMERA_DOF`/`FILTERPASS_CAMERA_LENS`
  quando o efeito desligava e recriava (compilando o shader) quando voltava. No RolimaRacer isso
  acontecia a cada nitro e a cada troca de câmera, com travada visível.
- Agora o passe é criado uma vez e só alterna `SetEnabled`; desligado, o `RAS_2DFilter::Render` já
  devolve a entrada sem desenhar.

## Coleção "fora do jogo" deixava a layer 20 ligada (2026-10-07)

- Marcar uma coleção do outliner como "fora do jogo" liga a layer 20 da cena (para os objetos movidos
  continuarem visíveis), mas religá-la não desligava. Sem nenhuma coleção excluída, o conversor deixa de
  ignorar a layer 20, e tudo que mora nela (no RolimaRacer, o molde `group_Cameras` da Pista_1) entrava
  ativo no jogo: um segundo rig de câmera parado longe do carro. `outliner_collection_game_exclude_set()`
  agora desliga a layer 20 quando a última coleção excluída volta ao jogo. Arquivos já salvos com a layer
  presa precisam desligar a layer 20 da cena uma vez (ou excluir e religar uma coleção).

## 2026-12-02 — Grass: painel no Object Properties
- Painel "Grass" (Object Properties, fechado por padrão) com botão "Build Grass..." que abre o diálogo de propriedades do operador `object.grass_build` (Density, Cell Size, Fade/LOD Distance etc.). Aparece em malhas que não começam com "Grass".

## 2026-12-08 — Versão 0.7.3 em preparo

- Notas em [release-notes-0.7.3.md](release-notes-0.7.3.md); seção 0.7.3 em [releases.md](releases.md).

## 2026-12-22 - Sequencer: playhead não fica mais para trás do áudio

- Causa: cena em Sync = "Play Every Frame" avançava 1 frame por tick, enquanto o áudio corre em tempo real; com o preview lento (projeto grande, zoom) o playhead atrasava e a diferença só crescia. O modo de descarte de frames também perdia a fração de frame a cada tick (`floor`).
- Agora, em cena com strips no Sequencer, a reprodução descarta frames para acompanhar o relógio (a menos que o botão de play peça explicitamente sem descarte), e o descarte acumula a fração de frame. Cenas sem Sequencer não mudam. Compilado no Windows; falta o aceite visual no `espelho_montagem_v43.range`.

## 2026-12-22 - Sequencer: botões de qualidade do preview

- Barra flutuante no canto superior esquerdo do preview (Full, 100%, 75%, 50%, 25%) que troca o Proxy render size; o botão da qualidade atual fica laranja. O menu do cabeçalho continua. Só scripts Python (`sequencer_preview.py`, `sequencer_float.py`) e traduções. Falta o aceite visual.
