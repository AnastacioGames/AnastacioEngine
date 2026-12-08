# Plano: GI da Range 1.8 na AGE

Objetivo: o demo de recursos da Range 1.8 mostrar o GI na AGE e o botão E ligar e desligar.
Implementação própria (a Range não tem código-fonte disponível).

## O que já se sabe

- Os botões E já funcionam na AGE; falta o efeito.
- O GI da Range é um bake em grade de probes, guardado na propriedade `_range_probe_bake` do Empty.
- O demo usa materiais clássicos; o Probe Volume da AGE só ilumina materiais por nós PBR.
- Três grades no demo, a maior com 1.482 probes; nosso construtor limita a 256.

## Passos

- [x] 0. Formato do bake provado com cenas controladas na Range (ver abaixo).
- [x] 1. Importação em caminho próprio (`KX_ProbeVolume::LoadRangeBake`). Testada com os três bakes do demo e um corrompido; ainda sem efeito nos materiais clássicos.
- [x] 2. Luz somada no material clássico (`probe_range_light`), só em arquivos com bake da Range; também no caminho de instancing (rochas e bambu do demo).
- [x] 3. `probe_exposure` e `probe_sky_occlusion` lidos do arquivo (campos novos no DNA de Object); a oclusão atenua a luz do World no clássico (`probe_range_sky`). O `blend_distance` ainda não é usado.
- [x] 4. Botão E liga e desliga as grades (`changeGlobalIlluminationValues`), junto com o SSGI da cena.
- [x] 5. Validação: fotos nas duas engines com liga/desliga; cena própria com Probe Volume igual antes e depois (`tools/debug/cenas/criar_cena_probe_volume_cores.py`); revisão do Codex. FPS: o roteiro oscila demais para medir o custo. Recarga de cena não testada ao vivo. Malha atravessando duas grades usa uma só (ver limites).

## Limites conhecidos

- GPU com menos de 32 unidades de textura (sem a variante de atlas) não recebe o bake.
- Um desenho instanciado usa uma só grade, a que contém mais instâncias.
- Cada objeto usa uma só grade.
- Um bake da Range trazido por LibLoad não ilumina materiais já compilados sem a variante de grade.
- A AGE continua mais clara que a Range no demo mesmo sem GI (diferença anterior a este trabalho, ainda não investigada).

## Fora do escopo

Efeitos de tela da Range (bloom, color grading, vignette); Web e Android numa primeira etapa.

## Formato de `_range_probe_bake` (versão 3)

- 23 floats: versão, nx, ny, nz, 1 flag, matriz 4x4 mundo→caixa (por colunas), 1 valor desconhecido, blend distance.
- nx*ny*nz índices de registro, x mais rápido; `-1` = sem probe (longe de qualquer superfície).
- Registros de 28 floats: SH9 RGB da irradiância (DC, Y, Z, X, xy, yz, 3z²-1, xz, x²-y²) e visibilidade do céu (1 = céu aberto).
- Os coeficientes são os da AGE multiplicados por π. O céu do World não entra neles, e a exposição também não.
- `probe_exposure` e `probe_sky_occlusion` não estão no bake: vêm dos campos do objeto (passo 3).
