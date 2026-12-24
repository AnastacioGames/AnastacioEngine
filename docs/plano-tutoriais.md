# Plano: Tutoriais (dentro da engine + vídeo curto)

Data: 2026-11-13. Status (2026-11-28): 52 tutoriais prontos, todos aguardando aceite com janela.

## Catálogo

**Fonte única do que existe e do que falta.** Regra em `AGENTS.md`: antes de criar um tutorial, `git fetch`,
marcar a linha como **reservado** (data + branch/sessão), commit e push; só então começar. Ao terminar,
**feito** com a pasta. Status: feito · reservado · falta · fora (com o motivo).

### Feitos (falta aceite com janela)

| # | Área | Tutorial | Pasta |
|---|---|---|---|
| 1 | Basics | Conhecendo a interface | `basico_interface` |
| 2 | Basics | Mover, girar e escalar | `basico_transformar` |
| 3 | Basics | Primeiro jogo: um cubo que cai | `basico_primeiro_jogo` |
| 4 | Logic Bricks | Objeto andar com Logic Bricks | `logica_andar` |
| 5 | Export | Windows e Linux | `exportar_desktop` |
| 6 | Export | Web (itch.io e celular) | `exportar_web` |
| 7 | Components | Smart Component: objeto que gira | `smart_wizard_girador` |
| 8 | Text | Caixa de texto e diálogo | `texto_caixa_dialogo` |
| 9 | Sound | World Sound | `som_world_sound` |
| 10 | Logic Tree | Objeto andar com a Logic Tree | `logica_arvore_andar` |
| 11 | Cutscene | Cutscene de abertura | `cutscene_abertura` |
| 12 | Node Editor/UI Tree | Mini mapa no HUD | `minimap_radar` |
| 13 | Optimization | Material Atlas | `material_atlas_paleta` |
| 14 | Optimization | Medir o desempenho | `performance_medir` |
| 15 | Animation | Rec Play | `rec_play_gravar` |
| 16 | Track | Track Tool | `track_pista` |
| 17 | Vehicle | Carro e Vehicle Lab | `veiculo_carro` |
| 18 | Buildings | Casas e ruas brasileiras (só com o addon Anastacio Brazilian Buildings ligado) | `casas_brasileiras` |
| 19 | Physics | Parede que quebra e bomba | `destruicao_bomba` |
| 20 | Optimization | LOD automático | `lod_automatico` |
| 21 | World | Céu de fim de tarde com nuvens e estrelas | `ceu_entardecer` |
| 22 | Video | Gravar um vídeo do jogo (Screencast) | `screencast_gravar` |
| 23 | World | Chuva e névoa | `chuva_nevoa` |
| 24 | Node Editor/Compositing | Efeitos de tela com o Compositing | `compositing_efeitos` |
| 25 | Render | Luz rebatida com Light Probe Volume | `probe_volume_luz` |
| 26 | Render | Luz rebatida na tela com SSGI | `ssgi_luz` |
| 27 | Optimization | Não desenhar o que está atrás das paredes (Occlusion Culling) | `occlusion_culling` |
| 28 | Video | Vídeo tocando no jogo (Video Player) | `video_player` |
| 29 | Sound | Fazer o cubo subir com a voz (Microphone) | `microfone_pular` |
| 30 | Camera | Câmera que foca e segue o cubo (Focus & Tracking, Depth of Field) | `camera_foco` |
| 31 | Render | Sombra suave e realista | `sombra_realista` |
| 32 | Node Editor/Shader | Material pronto com nós (presets) | `shader_preset` |
| 33 | Optimization | Deixar um modelo mais leve (Decimate) | `decimate_hq` |
| 34 | Logic Bricks | Personagem que anda, corre, abaixa e rasteja (preset Character) | `personagem_postura` |
| 35 | Node Editor/Shader | Nó GLSL da biblioteca (xadrez no cubo) | `glsl_node` |
| 36 | Text Editor | Escrever scripts (autocompletar, erros, VS Code) | `editor_texto_codigo` |
| 37 | First Game | Jogo completo 1: pegar moedas (trilha T1) | `jogo_moedas` |
| 38 | First Game | Jogo completo 2: pontos na tela (trilha T2) | `jogo_pontos` |
| 39 | First Game | Jogo completo 3: pular (trilha T3) | `jogo_pular` |
| 40 | First Game | Jogo completo 4: câmera que segue (trilha T4) | `jogo_camera` |
| 41 | First Game | Jogo completo 5: cair e recomeçar (trilha T5) | `jogo_buraco` |
| 42 | First Game | Jogo completo 6: vencer (trilha T6) | `jogo_vitoria` |
| 43 | Modeling | Modelar peças de fase | `modelar_fase` |
| 44 | Material | Material: dar cor a um objeto | `material_basico` |
| 45 | Light | Luzes: uma lâmpada colorida | `luz_basica` |
| 46 | Sound | Som quando algo acontece | `som_evento` |
| 47 | Logic Bricks | Criar objetos durante o jogo (chuva de bolas) | `criar_objetos` |
| 48 | Animation | Porta que abre: animar com keyframes | `animar_porta` |
| 49 | Python | Seu primeiro script Python | `primeiro_script` |
| — | Node Editor/UI Tree | Primeiro menu de jogo (piloto) | `ui_tree_menu` |
| — | Node Editor/UI Tree | Os nós de HUD | `ui_tree_hud` |
| — | Mind Map | A barra do Mind Map | `mind_map_barra` |

Testados pela IA, sem aceite com janela (o usuário não vai testar um a um):

- 40: cliques no editor invisível.
- 41 a 49 (vistoria de 2026-11-28, correções em `cc930a031`): foto de cada passo, com as ações feitas por
  script; teclado real só nas teclas do 48. P dentro do editor não foi apertado e o som não foi ouvido.

### Trilha "Meu primeiro jogo completo"

Fundamentos que faltam para um iniciante montar um jogo do começo ao fim. Cada tutorial continua a cena do anterior.

| # | Tema | Status |
|---|---|---|
| T1 | Pegar moedas (sensor Collision, objeto que some) | feito: 37 (`jogo_moedas`), aceito em 2026-11-28 |
| T2 | Pontos com propriedade, mostrados no HUD | feito: 38 (`jogo_pontos`), aceito em 2026-11-28; a vida foi para o T5 |
| T3 | Pular com física | feito: 39 (`jogo_pular`), aceito em 2026-11-28 |
| T4 | Câmera que segue o jogador | feito: 40 (`jogo_camera`), falta aceite com janela |
| T5 | Cair e recomeçar | feito: 41 (`jogo_buraco`), falta aceite com janela |
| T6 | Vencer e trocar de cena (a vida ficou fora: pede inimigo) | feito: 42 (`jogo_vitoria`), falta aceite com janela |

### Edição de vídeo (categoria Video Editing)

Cada tutorial continua o anterior. Botão de tutoriais no Video Properties abre a janela nesta categoria.

- Clipes de treino: `tutoriais/video_midia/` (`tools/tutoriais/desenhar_clipes.py`). O roteiro pede a pasta com
  `"pasta_midia"`; o sistema a copia para junto da cena temporária e abre o File Browser nela.
- Cenas iniciais: `tools/tutoriais/criar_inicio_video.py` (precisa de janela; em Linux sem tela, `xvfb-run`).
- Testados em Linux com tela virtual e mouse simulado; falta o aceite no Windows.
- Para o V7: a cena tem End em 360; depois do V2 sobra tela preta no fim, ensinar a ajustar o End antes de exportar.

| # | Tema | Status |
|---|---|---|
| V1 | Começando um vídeo (formato, arquivos, linha do tempo) | feito: 50 (`video_comecar`), falta aceite com janela |
| V2 | Cortar e juntar | feito: 51 (`video_cortar`), falta aceite com janela |
| V3 | Títulos e textos | falta |
| V4 | Transições e animações | falta |
| V5 | Música e som | falta |
| V6 | Cores e efeitos | falta |
| V7 | Exportar o vídeo | falta |

### Falta (reservar antes de começar)

| Área | Tema | Observação |
|---|---|---|
| Material | Textura com imagem e UV | o 44 só cobre cor |
| Import | Importar um modelo pronto | o aluno teria de navegar até um arquivo; falta um exemplo fácil de achar |
| Logic Bricks | Salvar o progresso do jogador | pede Python além do básico |
| Input | Gamepad e toque | sem controle físico não dá para conferir o resultado |
| Render | Sombra colorida | pede material transparente montado antes |
| Smart Modules | Smart 2D Filter | ~10 passos com fios no Logic Editor; pede cena pronta |
| Character | Personagem automático (File › Import › Fuse Character) | |
| Optimization | HLOD (Build HLOD) | pede cena com muitos objetos |
| Textures | Prepare Textures (DDS/KTX2) | pede cena salva com texturas |

### Partes que ficaram para outro tutorial

Speed/Directional Blur e Camera Shake; Sky Layers e Sky Quality; raios e fumaça/fogo; legendas e actuator Video; nó Tuner da UI Tree.

### Fora (com o motivo)

| Tema | Motivo |
|---|---|
| Aba Input (mapear ações) | estado difícil de conferir (o tema Gamepad e toque acima pode ir por Logic Bricks) |
| Jogo em vários idiomas (Range.locale) | pede editar o CSV |
| NLA no jogo (playNLA) | só por Python |
| Multiplayer em rede local | precisa de servidor e cliente ao mesmo tempo |
| Static Batch | ligado por padrão |
| Game Trace / Trace Doctor | roda por launcher externo e pede trace gravado |

## Objetivo

Ensinar as frentes novas a quem nunca usou a engine. Cada tutorial é escrito **uma vez**, em um
roteiro, e esse roteiro gera:

1. o **tutorial interativo dentro da engine** (painel com passos que avança sozinho);
2. o **vídeo curto** (1 a 3 min) gravado automaticamente, para o YouTube e o site.

## Piloto

Tema: **"Seu primeiro menu de jogo com a UI Tree"**: menu pronto pelo template **+ Menu**, botão
Jogar renomeado para Start, Setup Game Logic e P. Pause e HUD ficam para outro tutorial.

Roteiro: `source/release/scripts/tutoriais/ui_tree_menu/roteiro.json` (7 passos, com falas).

## Formato do roteiro

`tutoriais/<nome>/roteiro.json`:

```json
{
  "titulo": "Seu primeiro menu com a UI Tree",
  "cena_inicial": "inicio.range",
  "passos": [
    {
      "texto": "Abra o Node Editor e escolha UI Tree.",
      "narracao": "Primeiro, vamos abrir o Node Editor e trocar o tipo para UI Tree.",
      "destaque": "NODE_EDITOR",
      "acao_video": [{"op": "..."}],
      "checagem": "node_editor_ui_tree"
    }
  ]
}
```

- `texto`: uma frase curta, em linguagem de iniciante (vai para o painel e para a legenda do vídeo).
- `acao_video`: o que o script faz para gravar o vídeo (via `tools/testes_engine/controle.py`).
- `checagem`: **nome** de uma checagem implementada no código do painel (não se executa Python vindo
  do JSON); `null` = passo só de explicação, o usuário clica em Next.
- `destaque`: no piloto é só a **área** (ex.: `NODE_EDITOR`), não um botão.

## Etapas

### 1. Roteiro e cena inicial
- Escrever o `roteiro.json` do piloto.
- Gerar `inicio.range` por script (skill cena-de-teste), para que tutorial e vídeo partam da mesma cena.
- **Aceite:** você lê o roteiro e aprova os textos.

### 2. Vídeo automático
- `tools/tutoriais/gravar_video.py`: abre o editor **visível**, liga o Screencast, executa
  `acao_video` passo a passo com o mouse em velocidade humana (pausa de ~1,5 s por passo) e para a gravação.
- Legendas `.srt` geradas a partir dos `texto`; capa e corte final pelo ffmpeg (igual ao trailer).
- **Narração por voz sintética (TTS)**: cada passo tem `narracao` (texto falado, pode ser um pouco
  mais longo que o `texto`). Gera-se um `.wav` por passo; a duração do áudio define quanto tempo o
  passo fica na tela. O ffmpeg mistura a narração por cima do som da engine (que fica baixo).
  Motor padrão: **Piper** (offline, gratuito, voz neural pt-BR); alternativa: voz do Windows (SAPI).
- **Vinheta**: todo vídeo abre com a vinheta do Rolima Racer (clipe fixo com um trecho da música),
  colada no início pelo ffmpeg. O arquivo da vinheta é fornecido pelo usuário.
- Antes do vídeo inteiro, uma **prova curta** (10 s): gravar com `--visivel` e conferir se o
  cursor e os cliques injetados pelo controle aparecem no Screencast.
- Saída: `artifacts/tutoriais/<nome>.mp4` (fora do git).
- **Aceite:** você assiste e aprova ritmo, legenda e duração.

### 3. Painel na engine
- Menu **Help › Tutorials** lista os tutoriais de `scripts/tutoriais/`.
- Painel lateral na 3D View: título, passo atual (n/total), texto e botões Back/Skip/Restart.
- Um timer confere a `checagem` e avança sozinho, com um ✓ verde.
- `destaque`: contorno piscando na região indicada.
- Python puro em `source/release/scripts`, sem C++ no piloto. Sincronizar com `build/bin/2.79/scripts`.
- **Aceite:** teste com janela, você faz o tutorial do zero.

### 4. Publicação
- Página no site (D:\AnastacioDocs) com o vídeo embutido e o texto dos passos.
- O upload no YouTube fica com você (título, descrição e tags eu escrevo).

## Estado (2026-11-13)

- **Vídeo: parado.** O piloto foi gravado (mouse real, tela cheia, UI 1.5, legenda queimada numa
  faixa), mas a voz sintética lê os nomes em inglês da interface como português. Reprovado pelo
  usuário. Se voltar: sem narração (só legenda) ou voz gravada por uma pessoa.
- **Painel na engine: feito, falta aceite com janela.** `startup/range_tutorials.py`, menu
  **About › Tutorials**. Cartão na 3D View (passo n/total, uma frase, Fechar/Voltar/Pular), contorno
  laranja na área alvo, avanço automático pela `checagem`. Roteiro encurtado para 6 passos (saiu o
  passo só de explicação). Testado com o controle invisível: avanço automático e cliques no cartão.
- Revisão do Codex do painel: **aceito** remover o timer na hora, encerrar o modal ao fechar e
  desenhar só na janela do tutorial; **recusado** checagens mais rígidas (sensor, tela Menu, estado
  inicial), que deixariam o tutorial frágil para iniciante.
- **Quadro piscando no local da ação** (pedido do usuário): o passo ganhou `alvo` no roteiro
  (botão pelo texto, `op:`, `prop:` ou `tip:`; ou um nó da UI Tree). Quem sabe onde o botão está é
  a engine: `WindowManager.ui_highlight_button(space_type, region_type, name)` (C, em
  `interface.c`, desenhado no fim de `ED_region_do_draw`). O nó é desenhado pelo Python. Roteiro
  passou a 8 passos, uma ação por passo. Conferido por screenshot em todos os alvos.
- Revisão do Codex do quadro: **aceito** pular botão fora da região, limpar o quadro ao trocar de
  passo, não acelerar com timers de outros operadores (pelo relógio; o 2.79 não expõe
  `event.timer`) e usar `fdrawbox`; **recusado** identificar janela/área do alvo (o tutorial supõe
  um editor de cada tipo).
- Textos só em português; versão em inglês fica para decidir.

## Depois do piloto
Se o piloto for aprovado, entram 4 tutoriais seguindo o mesmo molde: Smart Wizard, Logic Tree,
Text Boxes (diálogos sem código) e World Sound.

## Revisão do Codex (2026-11-13)
- **Aceito:** identificador certo é `RangeUITree`; checagens por nome em vez de Python no JSON;
  piloto reduzido a menu + Start; operador modal com timer para avançar os passos; destaque só da
  área (não há API para achar o retângulo de um botão no 2.79); prova curta de gravação antes do vídeo.
- **Parcial:** vídeo totalmente automático continua sendo a meta, mas depende da prova curta.

## Riscos
- Os cliques do vídeo dependem de coordenadas: dar preferência a `op`/`py` do controle, com clique real só onde for visual.
- `checagem` frágil: para cada passo, testar com o controle que a expressão muda de falso para verdadeiro.
- Tema/escala da UI diferente no PC do usuário: o destaque precisa ser por região, não por pixel.

## Ferramentas para criar tutoriais (2026-11-13, sem commit)

- **Cartão por cima da janela:** `bpy.types.WindowManager.draw_handler_add(func, args)` (C: `WM_draw_overlay_cb_*` em `wm_draw.c`) desenha depois de todas as áreas, em pixels da janela. Funciona sem 3D View e em qualquer layout. O cartão fica embaixo, ou em cima quando o passo acontece na metade de baixo.
- **Contorno de área:** em qualquer editor (`"destaque": "LOGIC_EDITOR"`, `"BAIXO"`).
- **Quadro em qualquer nó:** `"alvo": {"no": ...}` aceita o texto do Button da UI Tree, o nome ou o label.
- **Checagens no JSON:** `{"area"|"modo"|"objeto"|"ativo"|"expr"}`. Ver o docstring de `range_tutorials.py`.
- **Gravar:** Help › Tutorials › Record Tutorial. Cada clique vira um passo com o alvo preenchido, e o menu escolhido vai junto. Stop Recording salva `tutoriais/gravado_<data>/roteiro.json`; depois é só reescrever os textos e pôr as checagens.
  - Do lado do C: anel de 16 cliques (`UI_last_click_*`), lido por `WindowManager.ui_click_count()` e `ui_last_click(index)`.
- **Revisão do Codex:** aceitos a remoção adiada no laço de overlay, o estado GL restaurado e o consumo dos cliques no Stop; parcial o `eval` (vale a confiança de um script); recusadas as refs Python na saída.

## Rodada 3 (2026-11-13, sem commit)

- **Organização:** `"categoria"` no roteiro gera os submenus. A gravação preenche com o editor que mais recebeu cliques. Um tutorial se apaga, recomeça, edita ou exporta pelo clique direito.
- **Cena inicial:** a gravação salva `inicio.range`. Ao começar do passo 0, o tutorial abre uma cópia temporária dela (pergunta antes, se há mudanças não salvas) e começa sozinho no `load_post`.
- **Editor de passos:** 3D View › Tool Shelf › aba Tutorial. Edita título, categoria, texto e dica; move e apaga passos; ▶ toca a partir de um passo.
- **Progresso:** fica em CONFIG/`range_tutorials.json`. O menu mostra ✓ nos concluídos e (n/total) nos começados, e continua de onde o usuário parou.
- **Dica:** depois de 20 s parado no passo, mostra `"dica"` em amarelo, e o quadro pisca mais rápido.
- **Busca:** Search Tutorials… no topo do menu.
- **Idiomas:** `titulo`, `texto` e `dica` aceitam `{"pt":..,"en":..,"es":..}`, conforme o idioma da interface (sem o idioma, vale `en`).
- **Exportar e importar .zip:** a importação recusa caminhos absolutos, `.`, `..` e nomes repetidos, e nunca sobrescreve tutorial existente.
- **Revisão do Codex:** cinco pontos, todos aceitos (enum da busca estável, zip duplicado, `_pendente` limpo, Restart sem zerar antes da confirmação, salvar fecha a reprodução).

## Tutorial da barra do Mind Map (2026-11-14, falta aceite com janela)

- `tutoriais/mind_map_barra/`: 11 passos, um por botão da barra (Map, Idea, Look, Marks, Link, Find), pt e en.
- Alvos `op:MINDMAP_OT_*` na região `WINDOW`; checagens `expr` sobre o texto `.mm` do mapa aberto. Sem `inicio.range`.

## Tutorial dos nós de HUD (2026-11-14, falta aceite com janela)

- `tutoriais/ui_tree_hud/`: 16 passos a partir do template + HUD (Progress Bar, Label, Gauge, Button A, Dialogue
  Box), um Label novo com `{pontos}`, Setup Game Logic e P. Supõe uma UI Tree nova, pelos nomes dos nós.

## Tutoriais básicos (2026-11-14, falta aceite com janela)

- Basics: `basico_interface`, `basico_transformar`, `basico_primeiro_jogo` (primeiro jogo e física juntos).
- Logic Bricks: `logica_andar`. Export: `exportar_desktop` (aba Export Game › Export), `exportar_web`.
- Intermediários: ver as seções seguintes.

## Tutoriais 7 a 10 (2026-11-14, falta aceite com janela)

- `smart_wizard_girador` (Components), `texto_caixa_dialogo` (Text), `som_world_sound` (Sound),
  `logica_arvore_andar` (Logic Tree).
- Pause na UI Tree não virou tutorial próprio: é o botão II do template + HUD, já no tutorial do HUD.
- Pontos para o aceite: o painel Component Manager começa fechado (o quadro só aparece depois de aberto); o
  World Sound supõe que a cena tem World; o passo do texto pede sair da edição com Tab antes de conferir.

## Tutoriais 11 a 14 (2026-11-14, falta aceite com janela)

- `cutscene_abertura` (Cutscene), `minimap_radar` (Node Editor/UI Tree), `material_atlas_paleta` e
  `performance_medir` (Optimization).
- Pontos para o aceite: o destaque dentro do popover Performance; o + de eventos do Cutscene criando
  SPAWN_OBJECT antes da troca de Type; o Minimap pede o .range salvo para tirar a foto do mapa.
- Rec Play, Track Tool e Vehicle Lab viraram os tutoriais 15 a 17 (seção seguinte). Camera FX não foi achado
  nos scripts com esse nome; fica para quando o usuário apontar o recurso.

## Tutoriais 15 a 17 (2026-11-14, falta aceite com janela)

- `rec_play_gravar` (Animation): aba Render › System, painel Motion Recording, Record "Cube", Max Duration,
  Rec Play, Watch, Add to Cutscene, P.
- `track_pista` (Track): Add › Curve › Track, aba Track do painel N, Road, Live, editar a curva, Generate All.
- `veiculo_carro` (Vehicle): chão, chassi Rigid Body, aba Vehicle (Enabled), 4 cilindros No Collision nos
  cantos, Add Wheel ×4, objetos das rodas, Steering na frente, AWD, Add Vehicle Component, P, Debug Mode e a
  caixa Vehicle Lab na janela Options do jogo.
- Pontos para o aceite: o painel Motion Recording fica no meio dos painéis de System (rolar); o Live do Track é
  conferido pelo estado do módulo `bl_operators.anastacio_track`; o carro com as medidas do tutorial (rodas
  em X ±1,2, Y ±1, Z -0,8, chão em Z -2) precisa andar sem capotar; a vista não segue o carro.

## Tutoriais 18 a 20 (2026-11-14, falta aceite com janela)

- `casas_brasileiras` (Buildings): Add › Mesh › Brazilian House, Seed, Style e Detail no painel do operador
  (Tool Shelf ou F6), Brazilian Street Block.
- `destruicao_bomba` (Physics): aba Physics › Damage, Destruction com Generate Fragments, esfera Rigid Body
  com Explosive e Particle Explosion caindo no cubo.
- `lod_automatico` (Optimization): Monkey com Ctrl+2, Performance › Optimize Scene › Generate LODs, painel
  Levels of Detail - LOD (aba Object › Game).
- Pontos para o aceite: se a explosão padrão (raio 5, força 30) quebra o cubo com o Break Impulse padrão; o
  destaque dentro do submenu Optimize Scene do popover Performance.
- Ficaram de fora por ora: aba Input (estado em propriedades dinâmicas, difícil de conferir) e Locale (pede
  editar a tabela CSV e um script para trocar o idioma no jogo).

## Três idiomas (2026-11-14)

- Os tutoriais têm pt, en e es em `titulo`, `resumo`, `abertura`, `encerramento`, `texto` e `dica`.
- Regra de escrita: nomes de botões, abas, menus, campos e teclas ficam como na engine (inglês), em todos os
  idiomas: "clique em Next", "Enter, Space". Rótulos que a engine mostra em português (Jogar, Girador,
  Velocidade) ficam como estão.
- O cartão do tutorial usa Close, Back, Next, Skip e Finish; o rótulo "Dica:"/"Tip:"/"Consejo:" e o
  "feito!" seguem o idioma da interface.
