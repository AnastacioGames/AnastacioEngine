# 0.8.0: parte Linux

Publicado na [release 0.8.0](https://github.com/AnastacioGames/AnastacioEngine/releases/tag/v0.8.0).
O pacote Linux veio do [run 53216181353](https://github.com/AnastacioGames/AnastacioEngine/actions/runs/53216181353).
O ZIP Windows e a tag permanecem originais. Consulte o [histórico](releases.md) para conferir o SHA-256.

## Situação

O primeiro build do CI (run 53202231061) falhou nos testes: o editor não abria por falta de `libjack.so.0`.
Corrigido no empacotador (`libjack` e `libxcb-shape` passam a ir em `lib/`); o workflow usa o
`package-runtime.sh` do `main` sobre o código da tag.

O run 53211800353 passou no CI, mas no Intel RPL-P (Mesa 25.2.8) o efeito subaquático foi desativado
com `unexpected PACKED_TOK`. Em 2027-01-01 o usuário autorizou publicar o Linux com uma única correção
sobre a tag. O workflow troca a variável GLSL `packed` por `packedDroplets` no filtro subaquático e
confere o SHA-256 do shader corrigido. Não usar o pacote do run 53211800353.

## Atualização no PC Windows

1. Na raiz do repositório, confira `git status`. Com a árvore limpa, rode `git switch main` e
   `git pull --ff-only origin main`. O commit `ae31c2de` corrige o filtro e `ec18b631` atualiza o mapa
   de leitura dos arquivos. O ZIP Windows da 0.8.0 continua sendo o original.
2. No ambiente MSVC de [AGENTS.md](../AGENTS.md), com `VSLANG=1033`, rode
   `ninja ge_rasterizer_shaders RangeEngine RangeRuntime` em `build`. Isso incorpora o GLSL nos dois
   executáveis. O Ninja apenas embute o texto. A compilação do shader acontece na GPU ao executar a cena.
3. Na raiz, gere uma cena com
   `build\bin\AnastacioEngine.exe -b --factory-startup -P tools\debug\cenas\criar_cena_agua.py -- "%CD%\artifacts\agua080.range"`
   em cmd, criando a pasta `artifacts` se necessário. Rode com P no editor e com
   `build\bin\AnastacioRuntime.exe artifacts\agua080.range`. Teste também a câmera dentro e fora da água.
   Verifique o efeito submerso e as gotas na lente. Procure no console por `GPUShader: compile error`,
   `PACKED_TOK` ou `Underwater effect disabled`.
4. O problema foi observado no Intel com Mesa. Ainda falta validar no driver do PC Windows.
   Não mover a tag nem substituir o ZIP publicado ao atualizar os binários locais.

## Resultados no PC Linux

Testes em uma extração limpa no Ubuntu 24.04.5 com Intel RPL-P, Mesa 25.2.8 e OpenGL 4.6.

- O projeto gravou a marca de 60 quadros com P, no player em janela e com `--server`.
  O menu de shading abriu em duas colunas no cabeçalho e para cima na barra flutuante (janela de 1854 × 1000).
- A câmera passou de Z = −1 para Z = 1 na cena de água sem erro de compilação do filtro.
- O Video Player avançou no vídeo de 640 × 360. O `ffprobe` confirmou 30 quadros H.264 em cada
  exportação do Sequencer, 8 e 10 bits, com e sem grão. O teste de exportação Web gerou o pacote.
  O aviso WEB-PKG-004 se refere ao caminho local onde a cena de teste grava a marca de 60 quadros.
- Luz volumétrica sem erros de shader. Após esperar a gravação dos PNGs, a diferença média do canal
  vermelho entre ligado e desligado foi 16,43 (Point), 7,57 (Spot) e 3,26 (Sun), dentro da tolerância.
  Em `jogo_volumetric_lighting.py`, a comparação de dois pixels do Spot falhou na Intel (45 e 45).
  A média de 15 × 15 pixels em torno dos mesmos pontos deu 35,93 na sombra e 49,88 ao lado,
  com 49,41 do lado oposto. O teste original continua sensível ao ruído. Nenhum ajuste no render
  de luz volumétrica entrou no pacote.
