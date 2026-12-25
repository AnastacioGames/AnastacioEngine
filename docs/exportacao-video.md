# Exportação de vídeo: velocidade, qualidade e progresso

Guia do que a exportação de vídeo (MP4 pelo Video Sequencer ou pelo compositor) faz hoje, como medir e como
configurar. Para o histórico e as medições, veja o changelog de 2026-12-22.

## Export Video no editor

`Video Properties > Export Video` (ou o menu do Sequencer) abre o seletor de arquivo. No painel lateral dele:

| Opção | Efeito |
|---|---|
| **Quality** `Standard (8-bit)` | H.264 8 bits. Toca em qualquer player. |
| **Quality** `High (10-bit)` | H.264 10 bits (`yuv420p10le`, BT.709). Sem faixas nas cenas escuras. O YouTube aceita; o player padrão do Windows trava ou não abre. VLC e mpv tocam. |
| **Film Grain** | Segunda passada: o vídeo é montado, depois lido de volta por um compositor que soma o grão. Leva cerca de o dobro do tempo. |
| **Grain Amount** | Intensidade do grão (padrão 0,15). |
| **Size %** | Porcentagem da resolução da cena. |

Com o grão ligado, a primeira passada vai para `nome.age_tmp.mp4` ao lado do arquivo final e é apagada no fim.
O som vem desse arquivo; não é preciso ter o `ffmpeg` instalado. O projeto não é alterado (o grão usa uma cena
temporária que some depois).

Pelo Python: `bpy.ops.sequencer.export_video(filepath=..., quality='HIGH', film_grain=True, grain_amount=0.15, percentage=100)`.
Em lote (`-b`) as passadas rodam em sequência; com janela, um operador modal espera o fim de cada uma
(`bpy.app.is_render_running`).

## Progresso

- **No editor:** a linha de informações do render mostra `Frame 47/150 (31%) | 7.6 fps | 0:13 left`, e a barra de
  progresso cobre a animação inteira, quadro a quadro. A velocidade é a média dos últimos 30 s.
- **Em lote (`-b`):** o motor imprime a cada 2 s
  `[AGE-PROGRESS] frame 47/150 (31%) | 7.6 fps | elapsed 0:06 | remaining 0:13`.
- **Para outros programas:** com `AGE_PROGRESS_FILE=<arquivo>` o motor grava nele `done`, `total`, `percent`, `fps`,
  `elapsed_s`, `eta_s` e `finished` (1 no fim). Dá para acompanhar de um monitor externo.

## Medir onde o tempo vai

`AGE_RENDER_PROFILE=1` (ou `2`, uma linha por quadro) imprime o custo médio por quadro: Sequencer, compositor,
conversão para byte e codificação, mais o detalhe por etapa do Sequencer. `AGE_CM_FAST=0` desliga os atalhos de
cor (conversão sRGB por tabela) para comparar.

## Tempos de referência

Full HD, 30 fps, H.264 10 bits CRF alto, 1 clipe de 9.720 quadros de cenas escuras, uma máquina de mesa:

| Etapa | fps | Tempo do clipe inteiro |
|---|---|---|
| Sequencer | ~7,5 | ~18 min |
| Grão (compositor) | ~7 | ~26 min |
| Total com grão | | ~1 h 24 min (inclui junção e áudio no pipeline por scripts) |

Para ver em player comum, converta uma cópia: `ffmpeg -i entrada.mp4 -c:v libx264 -preset fast -crf 18 -pix_fmt yuv420p -c:a copy saida.mp4`.

## Teste automático

`tools/test_export_video.py` monta uma cena pequena (sem depender de projeto), exporta em 8 bits, 10 bits e
8 e 10 bits com grão, e confere cada arquivo (existe, 30 quadros, `yuv420p` ou `yuv420p10le`, temporário apagado,
cenas e sons do projeto intactos). Windows: `AnastacioEngine.exe -b -P tools/test_export_video.py`.
Linux: `bash tools/test_export_video_linux.sh` (usa `ffprobe` se houver; sai com 1 se algo falhar).
Status: passou no Windows (18 verificações, antes do caso de 8 bits com grão). **Falta rodar no Linux**, para saber se o libx264 do FFmpeg do
build aceita 10 bits.
