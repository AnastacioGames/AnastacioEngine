"""Mede cintilacao (flicker) de SSAO/SSR/SSGI com TAA e camera parada.

    python tools/debug/medir_taa_efeitos_jitter.py <pasta com as cenas de criar_cena_taa_efeitos_jitter.py>

Para cada cena tira 8 prints seguidos (um ciclo do jitter do TAA) e mede a diferenca media entre prints
consecutivos numa faixa do piso (rasante) e na imagem toda. Imprime 'JITTER ...'.
Comparar a linha 'taa' (so TAA) com 'taa_ssao', 'taa_ssr', 'taa_ssgi': efeito que soma cintilacao bem acima
da base de so TAA indica reconstrucao de posicao sem o jitter. Sem TAA a imagem parada deve dar 0."""
import sys
import time
from pathlib import Path

import numpy as np
from PIL import Image

RAIZ = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(RAIZ / 'tools/testes_engine'))
import controle  # noqa: E402

pasta = Path(sys.argv[1]).resolve()
N = 8
for cena in sorted(pasta.glob('*.range')):
    j = controle.abrir_jogo(cena)
    try:
        j.esperar(frames=90)
        taa = j.py(codigo="resultado = logic.getCurrentScene().filterManager.taaEnabled")
        imgs = []
        for i in range(N):
            arq = str(pasta / ('%s_%d.png' % (cena.stem, i)))
            j.tela(arquivo=arq)
            for _ in range(20):  # o arquivo pode ainda estar sendo gravado
                try:
                    imgs.append(np.asarray(Image.open(arq).convert('RGB')).astype(np.float32))
                    break
                except (OSError, SyntaxError):
                    time.sleep(0.25)
            else:
                raise RuntimeError('captura incompleta: ' + arq)
        h = imgs[0].shape[0]
        faixa = slice(int(h * 0.55), int(h * 0.95))  # piso rasante
        d_todo = np.mean([np.abs(imgs[i + 1] - imgs[i]).mean() for i in range(N - 1)])
        d_piso = np.mean([np.abs(imgs[i + 1][faixa] - imgs[i][faixa]).mean() for i in range(N - 1)])
        d_max = max(np.abs(imgs[i + 1] - imgs[i]).max() for i in range(N - 1))
        print('JITTER %-22s taaEnabled=%s  dif_media_todo=%.3f  dif_media_piso=%.3f  dif_max=%d' % (
            cena.stem, taa, d_todo, d_piso, d_max))
    finally:
        j.fechar()
