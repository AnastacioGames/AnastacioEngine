"""Fundos de jogo da prévia de ambiente: studiolights/jogo/*.png (originais) -> studiolights/<nome>.jpg,
com a emenda lateral do panorama suavizada. Depois rode gerar_miniaturas_ambientes.py.
Uso: python tools/debug/preparar_fundos_jogo.py (precisa de Pillow e numpy)"""
import os

import numpy as np
from PIL import Image

PASTA = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'source', 'release', 'datafiles',
                     'studiolights')
NOMES = {'deserto': 'desert', 'neve': 'snow', 'espaco': 'space', 'fundo_do_mar': 'underwater',
         'vulcao': 'volcano', 'neon': 'neon', 'fantasia': 'fantasy', 'toon': 'toon',
         'cidade_noite': 'city_night', 'cidade_montanhas': 'mountain_city'}
FAIXA = 96

for origem, nome in NOMES.items():
    a = np.asarray(Image.open(os.path.join(PASTA, 'jogo', origem + '.png')).convert('RGB'), dtype=np.float32).copy()
    # o degrau entre a última e a primeira coluna é repartido por uma faixa de cada lado
    degrau = (a[:, -1] - a[:, 0])[:, None, :] * 0.5
    peso = (1.0 - np.arange(FAIXA, dtype=np.float32) / FAIXA)[None, :, None] ** 2
    a[:, :FAIXA] += degrau * peso
    a[:, -FAIXA:] -= degrau * peso[:, ::-1]
    Image.fromarray(np.clip(a + 0.5, 0, 255).astype(np.uint8)).save(
        os.path.join(PASTA, nome + '.jpg'), quality=92)
