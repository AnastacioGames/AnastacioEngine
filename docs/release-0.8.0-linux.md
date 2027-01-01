# 0.8.0: parte Linux

Para o chat que roda no PC com Linux. O Windows já está publicado: release `v0.8.0` com o zip e o
`SHA256SUMS.txt`. Falta o pacote Linux.

## Regras

- Ler [AGENTS.md](../AGENTS.md). Responder em português do Brasil.
- Não mover a tag `v0.8.0`, não trocar o zip Windows e não mudar as notas além do trecho Linux.
- Se o pacote falhar, não subir. Corrigir no `main`, anotar aqui e avisar o usuário: um pacote de código
  diferente da tag precisa da aprovação dele.
- Abrir janela só com o usuário avisado.

## Situação

O primeiro build do CI (run 53202231061) falhou nos testes: o editor não abria por falta de `libjack.so.0`.
Corrigido no empacotador (`libjack` e `libxcb-shape` passam a ir em `lib/`); o workflow usa o
`package-runtime.sh` do `main` sobre o código da tag. Use o run mais recente.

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

## Passos

1. `git pull` no `main`.
2. Pegar o pacote montado pelo CI (workflow `linux-release.yml`, já disparado na publicação):

   ```bash
   gh run list --workflow=linux-release.yml -L 3
   gh run watch <id>
   gh run download <id> -D ~/release080-linux
   ```

   O workflow compila a tag num container 22.04, usa o runtime Web do zip publicado e roda
   `testar-release.sh` e `testar-recursos.sh` com Mesa por software. Ler os `resultado.txt`: zero falhas.
   Se precisar repetir: `gh workflow run linux-release.yml -f version=0.8.0`.
3. Testar no PC, com placa de vídeo real, a partir do pacote extraído numa pasta limpa:
   - o editor abre; um projeto de exemplo roda com `P` e no `AnastacioRuntime`;
   - vídeo: o Video Player toca no jogo e a exportação do Sequencer gera um arquivo;
   - água e Volumetric Lighting desenham sem erro no console;
   - Export to Web gera o jogo;
   - o menu de shading da 3D View cabe na tela, no cabeçalho e na barra flutuante.
4. Subir o pacote (conferir o sha256 antes):

   ```bash
   cd ~/release080-linux/pacote-linux
   sha256sum AnastacioEngine-0.8.0-linux-x86_64.tar.xz
   gh release upload v0.8.0 AnastacioEngine-0.8.0-linux-x86_64.tar.xz
   ```

5. Acrescentar a linha do Linux ao `SHA256SUMS.txt` da release, mantendo a do Windows:

   ```bash
   gh release download v0.8.0 -p SHA256SUMS.txt --clobber
   sha256sum AnastacioEngine-0.8.0-linux-x86_64.tar.xz >> SHA256SUMS.txt
   sha256sum -c SHA256SUMS.txt --ignore-missing
   gh release upload v0.8.0 SHA256SUMS.txt --clobber
   ```

6. Atualizar os textos e fazer push:
   - [release-notes-0.8.0.md](release-notes-0.8.0.md), em Downloads:
     ``- Linux: `AnastacioEngine-0.8.0-linux-x86_64.tar.xz` (Ubuntu 22.04 ou mais novo; inclui o runtime Web)``
     e depois `gh release edit v0.8.0 --notes-file docs/release-notes-0.8.0.md`;
   - `README.md`: link e versão do Linux (hoje 0.7.4) e o aviso "em preparação";
   - [releases.md](releases.md), seção 0.8.0: sha256, tamanho, resultado dos testes e a placa usada.
