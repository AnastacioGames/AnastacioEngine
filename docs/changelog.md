# Changelog — AnastacioEngine

Registro histórico do que foi feito, alterado ou adicionado no fork. Entradas antigas preservam o contexto
da época e podem conter hipóteses corrigidas em entradas posteriores. Para o estado vigente, consulte
`docs/roadmap.md` e `relatorio-melhorias-anastacioengine.md`.

**Como está organizado.** Este arquivo guarda as entradas recentes (novas entradas vão no topo). O histórico antigo está em [changelog-arquivo.md](changelog-arquivo.md); não leia inteiro, use grep. Quando este arquivo passar de ~60 KB, mova as entradas mais antigas para o fim do arquivo.



## 2027-01-02 — Online: carregar uma cena pesada não derruba mais o outro jogador

- Converter uma cena para o laço do jogo. Se o anfitrião ou o cliente ficasse parado por muito tempo, a conexão caía: a sessão
  desiste em 10 s, e o ENet, por conta própria, a partir de 5 s sem confirmação em rede rápida.
- O servidor avisa antes de converter (`SceneLoading`, mensagem 202), e os dois lados passam a tolerar 60 s de silêncio a partir
  do aviso. Fora da carga continuam os 10 s. O ENet agora espera 70 s, para a decisão ser da sessão.
- Os pacotes acumulados durante a parada não contam como excesso, e cargas repetidas não seguram um cliente que já sumiu.
- Os dois jogadores precisam da versão nova: a antiga ignora o aviso. Uma queda real durante a carga pode levar até 60 s para
  aparecer.
- Testes: 125 de rede e 1 de ENet real. Dois jogos no mesmo PC (Windows, LAN), uma rodada de cada caso com parada forçada de
  15 s: anfitrião parado, a versão anterior perdeu o cliente e a nova seguiu conectada; cliente parado, a nova também seguiu.
  Internet, Steam e WebSocket não foram testados com a parada. [Protocolo](multiplayer-protocol.md).

## 2027-01-02 — LibLoad: abrir um arquivo de cena só quando for jogar

- `LibLoad(arquivo, "Scene", merge=False)` abre o arquivo e registra as cenas sem converter nem misturar na cena atual.
  `addScene`, `replace` e `preloadScene` passam a achá-las pelo nome, com World, câmera, lógica e ações próprias.
- `LibFree` espera a cena acabar (e qualquer cena agendada ou malha emprestada a outra cena) antes de liberar o arquivo;
  um novo `LibLoad` antes disso cancela a liberação. Cenas só preparadas são descartadas.
- A leitura é na hora (`asynchronous` é ignorado); os shaders seguem aos poucos com `addScene(asynchronous=True)`.
- Medido numa cópia do RolimaRacer sem os links das 16 pistas: abertura 11,8 s para 2,9 a 4,3 s; RAM no 1º quadro 3,8 para
  0,8 GB e na Pista 10, 4,7 para 2,0 GB; mesma cena, 60 FPS. Cinco corridas alternadas e casos raros (malha emprestada,
  cena preparada abandonada, liberar no mesmo quadro do addScene) sem erro. Editor (P), Web e Android não testados.

## 2027-01-01 — Publicação do pacote Linux 0.8.0

- Pacote validado no CI e em Intel RPL-P com Mesa. O efeito subaquático compilou e o Sequencer
  exportou H.264 em 8 e 10 bits. [Resultados e instruções para o PC Windows](release-0.8.0-linux.md).

## 2027-01-01 — Linux 0.8.0 — filtro subaquático no Mesa

- O Mesa da Intel rejeitou a variável GLSL `packed` na cena de água. O filtro agora usa
  `packedDroplets`. A mesma correção entra no pacote Linux sobre a tag original, conforme
  [roteiro da release](release-0.8.0-linux.md).

## 2027-01-01 — Cenas linkadas: ajustes perdidos e abertura lenta

- A versão Range/UPBGE do arquivo não era lida nas bibliotecas (ficava 0). Toda cena linkada, anexada ou carregada por LibLoad passava
  de novo pelas conversões de arquivo antigo: partículas GPU voltavam ao padrão (rosa), lâmpadas ganhavam sombra, mundo perdia nós.
  Agora `read_file_version`, `split_main_newid` e `lib_versions_store/restore` (`readfile.c`) levam a versão até o fim.
- `is_yet_read` procurava cada bloco pelo nome numa lista; `BLO_expand_main` passa a usar uma tabela. Arquivo de 302 MB com 8 pistas
  linkadas (34 mil objetos): 17,1 s para 9,1 s.
- O link acompanha `collision_bound` (colisor de outro objeto).
- Conferido no RolimaRacer: 16 cenas linkadas iguais às do arquivo único, propriedade por propriedade. Web e Android não testados.

## 2027-01-01 — Editor: aviso de arquivo pesado

- Ao abrir um arquivo com 300 MB ou 10.000 objetos ou mais, o cartão do aviso de arquivo antigo oferece desligar
  o Global Undo e o Auto Save. Ao abrir outro arquivo, voltam como estavam (`anastacio_arquivo_pesado.py`).
- Testado numa janela fora da tela com o limite reduzido; falta ver com um arquivo pesado de verdade.

## 2027-01-01 — Câmera: foco do desfoque acompanha com a cena suspensa

- Com a cena em `suspend()`, a distância do foco da câmera ativa ficava congelada, mesmo que o Python movesse a
  câmera ou mudasse `focusManualDistance`. Agora `KX_Camera::UpdateSuspendedFocus` atualiza só o foco, e só com o
  Depth of Field ligado. Rastreio, tremor e demais efeitos continuam parados na pausa.
- Feito para o modo foto do RolimaRacer.

## 2027-01-01 — Logic Bricks: visual clássico volta a ser o padrão

- O Logic Editor abre no visual antigo (caixas do tema, botões no cabeçalho do brick e ícones de ligação), com as
  cores do novo: cabeçalhos pela cor do tipo no tema (suavizada; a cor salva no brick prevalece) e fios coloridos. O visual de cartões é a opção View › **Modern Style**, desligada por padrão; ligá-la também liga
  Brick Menu e Round Ports, que continuam disponíveis em separado nos dois visuais.
- Bits novos em `SpaceLogic.flag` (`SLOGIC_MODERN_STYLE`, `SLOGIC_BRICK_MENU`, `SLOGIC_COLORED_LINKS`); sem campo
  de DNA novo. Arquivos salvos antes abrem no visual clássico.
- Cada fio faz degradê da cor do brick de origem até a do destino. Aceito pelo usuário.

## 2027-01-01 — Preparação da 0.8.0

Número da versão, About e [notas do release](release-notes-0.8.0.md). Pacote Windows montado com build limpo
(HIP desligado) e testado extraído; hash e pendências em [releases.md](releases.md#080). O empacotador passou a
ignorar executáveis antigos renomeados (`.exe.old-running`, `.exe.preso`). Nada publicado.

## 2026-12-31 — Guia multiplayer no Linux (issue #7)

- Ubuntu 22.04 com Xvfb, build incremental de editor e player. A correção `16434829` passou no
  registro de componente com `network`, `audio`, `texture` e `from Range.network import steam`.
  Dois registros consecutivos passaram com limpeza dos módulos temporários.
- O controlador do teste agora espera `Partida.start()` antes de acessar `jogadores`. O script confere
  a saída dos dois processos, conexão, início e fim da partida e procura exceções também no stdout.
- Guia de `anastacio-docs` em `5f7fba2a`, host e cliente em 127.0.0.1, saída 0. Movimento do cliente
  replicado. O exemplo cria apenas o boneco do cliente, pois o host local não dispara `on_player_join`.
  Em cópia do guia com criação explícita do host, ambas as instâncias registraram os dois movimentos.
- Passaram os 121 testes do núcleo de rede, 102 do menu e duas partidas com retorno ao lobby e reentrada.
  Dos dez cenários de `run_net_test.sh`, oito passaram de primeira com cópias dos backups `.blend1`.
  Faltavam as cenas originais. A cópia de predição precisou de `Rig` com replicação e propriedade inteira
  `ammo` replicada. Com llvmpipe, faltaram amostras nos tempos padrão. Com `NET_SECONDS=17` em
  `relevance` e `24` em `predict`, ambos passaram (73 quadros com entrada e 36/36 disparos compensados).
  Sem renderização, ambos passaram nos tempos padrão. O editor avisou que faltava `cycles` ao usar os
  scripts da árvore de fontes. Os três geradores passaram sem esse erro com os scripts instalados.
  Evidências locais em `artifacts/issue7/`.

## 2026-12-31 — Windows Release, RTX 5060 Laptop, driver 616.64

- Vídeos sintéticos de 5 s em loop, 3840×2160 a 30 fps, 8 bits 4:2:0. O player registrou
  D3D11VA para H.264, HEVC e VP9. O contador VideoDecode do processo e o decodificador
  NVIDIA ficaram ativos. Com dois e três planos H.264, foram duas aberturas D3D11VA em
  cada cena, conforme o teto. Sem medição dos quadros apresentados pelo terceiro plano.
  VP9 também abriu por D3D11VA no jogo dentro do editor. Sem inspeção visual.
- Bake STATIC de 12 objetos, 512×512, 16 amostras sem denoise, três rodadas por dispositivo.
  Medianas CPU/CUDA de 2,29/2,01 s e ruído de 0,0808/0,0814 pelo comparar_bake_cycles.py.
- CYC-009 passou em teste isolado do método extraído de device_cuda.cpp com contexto CUDA
  real. Conferência integral de 2176 MiB e nova leitura de 64 MiB no deslocamento de 2112 MiB.
  Evidências locais em `artifacts/rtx/`.

## 2026-12-31 — Validação local no Linux

- Checkout Linux atualizado de `70d4f197` para `1e4836f2` via fast-forward. A lista do CI contém
  84 casos de editor e jogo, todos com script presente e sintaxe Python válida.
- Verificações estáticas de documentação e ícones e o autoteste do detector de trabalho repetido passaram.
- Editor e player compilados e instalados em `build-linux-editor/bin/` com Podman e Ubuntu 22.04.
  Os 11 testes registrados no `ctest` passaram, assim como `aud_pitch_tests`. Os testes Python que
  exigem os dados externos do Blender ficaram fora do `ctest`.
- Os 84 casos de editor e jogo da lista do CI passaram com Xvfb e OpenAL no dispositivo nulo.
  A lista não inclui `jogo_exportado`. A checagem de microfone registrou ausência de dispositivo físico.
  O Podman usou `--init` para
  o `xvfb-run` receber o sinal de prontidão. Logs locais em `artifacts/linux-build-validacao.log`
  e `artifacts/linux-suite-validacao.log`.

## 2026-12-27 — Água simples para celular

- Nova opção **Quality** no painel Water Shader (`water_quality`): **Auto** (padrão: Simple em celular e tablet, Full no
  computador), **Full** e **Simple**, que também pode ser usada no PC. Usa o padding antigo de `GameSettings`; arquivos
  antigos abrem em Auto. A Web é a mesma no PC e no Android: o aparelho é reconhecido pelo `userAgent`.
- A Simple compila com `WATER_SIMPLE`, sem o código retirado: espuma Low, sem anel de espuma em volta dos objetos, sem
  aberração cromática, sem o brilho mais fino do sol, uma iteração na posição da onda e, na Web/Android, uma leitura por
  mapa de sombra (Point fica com borda dura).
- Find X3 Pro (Adreno 660, 1280x720), superfície na tela: ~24 → ~41 FPS, com o aparelho a 44-48 °C. O céu refletido não
  pesa; o resto do custo está no laço de luzes e na leitura do fundo.
- Conferido: Full e Auto no PC idênticos entre si (Windows e Chrome), e no Chrome idênticos à versão anterior; troca ao
  vivo na 3D View. Não medido: ganho no PC. Não testado: iPhone e iPad.

## 2026-12-27 — Água e Volumetric Lighting na Web

- **Queda corrigida:** material com Alpha Sort (a água sempre usa) derrubava o jogo na Web com "null function", porque
  `glMapBufferRange` não existe no WebGL2. `RAS_StorageVbo` agora monta os índices na memória e envia com
  `glBufferSubData` no build Web. O desktop não muda.
- **Espera menor:** o shader da água consulta a sombra uma vez por lâmpada, e não em três laços. No Chrome (Direct3D 11,
  RX 6800M), os shaders da cena de praia caíram de ~87 para ~24 s, com três cenas abertas ao mesmo tempo. Numa cena
  parada com um Sun, a imagem na Web ficou idêntica, pixel a pixel. Vale também para o desktop.
- **Conferido no Chrome (Windows):** superfície, mergulho, gotas na lente, reflexo planar; Volumetric Lighting com Point,
  Spot e Sun; Geometry Instancing. Sem erros de shader.
- Não testado: Firefox, Safari, várias lâmpadas sobre a água.

## 2026-12-27 — Sombra mais barata no Android e na Web

- Testados em APK no Find X3 Pro (Adreno 660, 1280x720): Volumetric Lighting com 4 lâmpadas a 59-60 FPS; água com
  imagem correta, 60 FPS submersa e só ~9 FPS com a superfície na tela.
- Causa: o shader repetia a consulta de sombra inteira para cada uma das 4 vagas de lâmpada, e a GPU do celular paga
  por esse código mesmo com uma lâmpada só. Em GLSL ES (sem cascata nem PCSS) a conta é feita uma vez e só a leitura
  escolhe o mapa. Superfície da água: ~24 FPS. Vale para todo material que usa o laço de luzes; só a água foi medida.
- Cena com Sun, dois Spots, Point e material clássico: Web igual (0,0003% dos pixels mudam, no máximo 5/255) e shaders
  em 3,9 s em vez de 11,1 s no Chrome; Windows idêntico pixel a pixel.
- Ainda pesa no celular: a espuma. Com **Quality** em Low ou **Foam Amount** em 0, ~32 FPS.

## 2026-12-27 — Documentação, traduções e textos em dia

- Traduções (pt, es, ru) de 129 textos: material de água, nuvens do céu atmosférico, estado do bake, codecs e texto do
  Sequencer, Game Library no Outliner e sobras dos scans. es/ru pedem revisão nativa.
- A dica de **Enable Underwater** dizia "not drawn yet", mas o efeito existe desde 21/12. O botão "Mídia" do Asset
  Browser estava fixo em português; agora é "Media" com tradução.
- Roadmap: a grama e o Hair da Range 1.8 constavam como "nada implementado", mas estão prontos desde 06/12; entraram as
  pendências de Volumetric Lighting, Area Lamp e HIP. Relatório, arquitetura e diagramas atualizados.
- Entradas até 2026-12-19 movidas para o [arquivo](changelog-arquivo.md).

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
