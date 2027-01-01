# AnastacioEngine 0.8.0

![AnastacioEngine 0.8.0](https://raw.githubusercontent.com/AnastacioGames/AnastacioEngine/main/release-images/v0.8.0/capa.png)

Versão grande: editor de vídeo dentro da engine, água nativa, luz volumétrica, vídeo 4K no jogo, o Video Player
no Linux e muita correção de estabilidade.

## Novidades

### Editor de vídeo

- **Video Properties:** editor próprio para o Video Sequencer, com Projeto, Strip, Mídia, Aparência, Áudio e
  Desempenho.
- **Edição simples:** lâmina, aparar no cursor, inserir e sobrescrever, snap magnético, arrastar da seção Mídia
  para a timeline, miniaturas nas strips e mover, redimensionar e recortar direto no preview.
- **Texto e efeitos:** estilos, contorno, brilho, sombra e efeitos animados; transições, zoom lento, tela verde,
  pixelizar, VHS, formas e aberturas prontas; legendas `.srt` e lista de cortes.
- **Áudio:** efeitos de áudio e velocidade do vídeo.
- **Exportação:** 8 ou 10 bits, H.264 10-bit e ProRes HQ, grão de filme, progresso com tempo restante e render
  bem mais rápido.
- Dois tutoriais de edição de vídeo.

### Jogo e render

- **Água nativa**, com os nomes de campos da Range 1.8: superfície, espuma, volume submerso, cáusticas, reflexo
  planar opcional, flutuação, gotas na lente e `getWaterHeight`. **Quality** Auto/Full/Simple para PC fraco e
  celular.
- **Volumetric Lighting** das lâmpadas, no jogo e na 3D View.
- **Sombra em Area Lamp** (opcional, desligada por padrão).
- **Vídeo 4K** decodificado pela placa de vídeo no Windows e envio à GPU mais leve.
- **Lightmap:** botão Bake Scene em segundo plano, com progresso e Esc; vários objetos montam a cena uma vez só.
- Animação de armatures mais rápida.
- UI Tree: uma Screen por cima do HUD bloqueia o clique; opção de congelar o HUD.
- Python: `world.environmentRotation` e `environmentStrength`, `setTexture3D` e consultas dos filtros internos.
- Editor de nós mais limpo; botões de temas e presets corrigidos.
- Recorte opcional das áreas transparentes de cards de folhagem (**Trim Alpha Cards**) e impostores de LOD com
  contorno justo.
- **Logic Bricks:** visual clássico como padrão, agora com bricks coloridos por tipo e fios em degradê; o estilo
  moderno continua em View > Modern Style.
- Botão de câmera para ver a prévia de Depth of Field, Speed Blur, Directional Blur e Cat Eye Lens na 3D View.
- **Aviso de arquivo pesado** (300 MB ou 10.000 objetos): sugere desligar o Undo global e o Auto Save, que voltam
  ao abrir outro arquivo.

### Linux, Web e Android

- **Video Player e exportação de vídeo funcionam no Linux** (FFmpeg ligado).
- Export de jogo no Linux leva as bibliotecas e o player.
- Web: pré-voo com tela de erros na janela Export to Web; água e materiais com Alpha Sort não derrubam mais o
  jogo.
- Web e Android: Alpha Clip recortado no shader, sombras mais baratas, arquivos do jogo podem ser regravados e o
  APK não perde mais arquivos `.nome` e pastas `_nome`.

## Correções

- `.range` e `.cooked` estragados dão aviso em vez de derrubar o jogo. Jogos já cozidos refazem a colisão até o
  próximo Cook.
- Crashes: undo com contexto copiado, vértice usado após `mesh.destruct()`, `actuator.navmesh = None`, argumentos
  errados na API Python e jogo congelado sem placa de vídeo.
- Editor carrega mesmo sem `numpy`.
- O foco do desfoque volta a acompanhar a câmera com a cena suspensa (`suspend()`, usado em modo foto).
- O menu de shading da 3D View cabe na tela: duas colunas, abrindo para cima na barra flutuante.

## Downloads

- Windows: `AnastacioEngine-0.8.0-windows-x64.zip`
- Linux: `AnastacioEngine-0.8.0-linux-x86_64.tar.xz` (Ubuntu 22.04 ou mais novo, inclui o runtime Web).
  Inclui a correção do efeito subaquático para drivers Mesa.

Confira os arquivos com `SHA256SUMS.txt`.

Linux: se o editor não abrir, instale o `libopengl0` (`sudo apt install libopengl0`).
