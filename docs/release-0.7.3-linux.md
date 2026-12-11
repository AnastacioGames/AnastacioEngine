# Release 0.7.3 — teste final do Linux (notebook)

**Atualização:** o pacote Linux **já foi publicado** (2026-12-11), montado e testado pelo CI. Falta só o teste
final com GPU real, descrito em "O que ainda precisa do notebook". Se achar problema, troque o pacote
(`gh release upload v0.7.3 ... --clobber`, com o `SHA256SUMS.txt` atualizado) e tire o aviso "em teste final" do
[README.md](../README.md) e de [release-notes-0.7.3.md](release-notes-0.7.3.md) quando estiver tudo certo. Os passos
de montagem abaixo valem se for preciso refazer o pacote.

## Regras

- **Não** rode `gh release create` (a release `v0.7.3` já existe; confira com `gh release view v0.7.3`).
- Não mude a tag nem a versão (já é 0.7.3). Se precisar corrigir código, commit pequeno com caminhos explícitos
  (`git add <arquivos>`, nunca `-a`), push no `main` e anote o hash.
- Abra janelas do editor/jogo só se o usuário pedir; valide em background.

## Já feito no GitHub (2026-12-11)

O workflow [linux-release.yml](../.github/workflows/linux-release.yml) (Actions > "Linux release package" >
Run workflow, `version` = 0.7.3) monta o pacote da tag `v0.7.3` no container Ubuntu 22.04 e o testa com Xvfb e
Mesa (OpenGL por software). Última execução: **verde** (run 48838869978). Ele guarda como artefatos o
`pacote-linux` (tar.xz, sha256 `6ecf922590a394838630a78db26fa23c1f2d4206dcf12654dbf1a47ac3341c1a`) e os
`resultados` (logs e capturas de tela). Os artefatos expiram em 90 dias; rode o workflow de novo se precisar.

- `testar-release.sh`: 23/23 OK (bibliotecas, Python 3.11 do pacote, testes headless, runtime `--server`).
- `testar-recursos.sh` (cenas de PBR e Classic juntos, lightmap, atlas, SSGI, Probe Volume, Retrorreflexão,
  DDS/KTX2, Export Web, Export to Desktop): tudo OK. O jogo exportado pelo Export to Desktop rodou no Linux.
- O launcher Linux do Export to Desktop não está no git: o workflow o pega do RangeArmor 0.7.2 e do zip Windows
  e o coloca em `2.79/scripts/export_desktop/launcher/` antes de compilar. Se montar à mão, faça o mesmo.
- O teste KTX2 só confere o ciclo escrever e ler; o caso `externo.ktx2` (arquivo de outra ferramenta) não existe no CI.

## O que ainda precisa do notebook

Só o que depende de GPU e janela reais (o CI desenha por software):

1. Abrir o editor e o jogo com a GPU de verdade: visual PBR/Classic, SSGI, Probe Volume, Retrorreflexão e a
   janela Export to Desktop (temas e idiomas).
2. Exportar um jogo e rodar o resultado.
3. Se estiver tudo certo, **não precisa recompilar**: baixe o artefato `pacote-linux` do workflow
   (`gh run download <run> -n pacote-linux`), confira o sha256 e siga do passo 6 abaixo (hashes e envio).
   Compile só se achar problema no pacote.

## Passos

1. **Clone de release** (separado do de trabalho): `git fetch --tags && git checkout main && git pull`.
   Houve mudança em `DNA_*.h` desde a 0.7.2: **build limpo** (apague `build-linux*/` e `build-web-release/`).
   Compile a tag (`git checkout v0.7.3`), para o Linux sair do mesmo código do Windows. Se faltar correção para
   o Linux, use o `main` e anote o hash.
2. **Runtime Web** (`emsdk` ativo): `cmake --preset web-runtime-release-linux -S source` e
   `cmake --build --preset web-runtime-release-linux`. Se não linkar por função do editor sem stub no player,
   adicione o stub.
3. **Container**:
   `VERSION=0.7.3 WEB_RUNTIME_DIR=/work/build-web-release/bin bash tools/linux/container-build.sh`
   Saída: `build-linux/dist/AnastacioEngine-0.7.3-linux-x86_64.tar.xz` + `.sha256`.
4. **Testes**: `bash tools/linux/testar-release.sh 0.7.3` (pacote extraído em pasta limpa), tudo OK. Depois,
   Export Web do pacote extraído com um projeto que use LibLoad. Confira no pacote a pasta
   `2.79/scripts/export_desktop/` (Export to Desktop) e que o editor carrega sem erro de Python em
   `-b --python-expr "import bpy"`.
5. **RangeArmor:** não há mais pacote separado a partir desta versão.
6. **Hashes**: baixe o `SHA256SUMS.txt` da release (`gh release download v0.7.3 -p SHA256SUMS.txt`) e
   acrescente a linha do `.tar.xz`, mantendo a do Windows.
7. **Enviar**:
   `gh release upload v0.7.3 AnastacioEngine-0.7.3-linux-x86_64.tar.xz SHA256SUMS.txt --clobber`
   Baixe de volta e confira o hash.
8. **Tirar o aviso** de "Linux sai depois" (volte ao `main` antes de editar): no [README.md](../README.md) (link do pacote Linux 0.7.3), em
   [release-notes-0.7.3.md](release-notes-0.7.3.md) e na página da release
   (`gh release edit v0.7.3 --notes-file docs/release-notes-0.7.3.md`).
9. **Registrar** em `## 0.7.3` de [releases.md](releases.md) a subseção `### Linux (<data>, notebook, <hash>)`
   com tamanho, sha256, testes e problemas. Commit desses arquivos e push no `main`.

## Se algo falhar

Pare e relate a etapa, o comando e as últimas linhas do erro. Não publique pacote parcial.
