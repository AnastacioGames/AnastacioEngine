# Mede o ruido de bakes gravados por medir_bake_cycles.py (.npy RGBA RGBM gamma 2, range 8).
# O layout do atlas (xatlas) muda a cada execucao, entao comparar texel a texel com uma referencia nao serve.
# Metrica independente do layout: media do residuo |px - mediana 3x3| na irradiancia linear decodificada,
# so em texels cobertos e longe de bordas fortes (residuo abaixo de 4 = descarta bordas de sombra).
# Uso: python comparar_bake_cycles.py <pasta> [rotulo ...]
import sys, os
import numpy as np

pasta, *rot = sys.argv[1:]


def carregar(tag):
    p = np.load(os.path.join(pasta, tag + ".npy"))
    lin = ((p[..., :3] * p[..., 3:4] * 8.0) ** 2).mean(-1)
    return lin, p[..., 3] > 0.001


def ruido(tag):
    lin, cob = carregar(tag)
    h, w = lin.shape
    pad = np.pad(lin, 1, mode="edge")
    viz = np.stack([pad[i:i + h, j:j + w] for i in range(3) for j in range(3)])
    cobp = np.pad(cob, 1, mode="constant")
    todos = np.stack([cobp[i:i + h, j:j + w] for i in range(3) for j in range(3)]).all(0)
    res = np.abs(lin - np.median(viz, axis=0))
    ok = todos & cob & (res < 4.0) & (lin < 60.0)
    return float(res[ok].mean()), float(lin[cob].mean())


for tag in rot or sorted(f[:-4] for f in os.listdir(pasta) if f.endswith(".npy")):
    r, m = ruido(tag)
    print("%-28s ruido %.4f  media %.3f" % (tag, r, m))
