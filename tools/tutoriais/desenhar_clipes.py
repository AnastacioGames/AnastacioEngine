"""Desenha os clipes de treino dos tutoriais de edicao de video (tutoriais/video_midia).

    python tools/tutoriais/desenhar_clipes.py

Tres clipes curtos, proprios, 640x360 a 30 fps, sem som: nascer do sol no mar, cidade a noite e
balao no campo.  Precisa do Pillow e do ffmpeg.
"""
import math
import random
import subprocess
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

SAIDA = Path(__file__).resolve().parents[2] / "source/release/scripts/tutoriais/video_midia"
W, H, FPS, SEGUNDOS = 640, 360, 30, 4


def _fundo(d, cima, baixo, altura=H):
    for y in range(altura):
        t = y / altura
        d.line([(0, y), (W, y)], fill=tuple(int(a + (b - a) * t) for a, b in zip(cima, baixo)))


def mar(d, t):
    _fundo(d, (70, 110, 180), (255, 190, 120), 220)
    y = 230 - 120 * t
    d.ellipse([270, y - 50, 370, y + 50], fill=(255, 226, 130))
    d.rectangle([0, 220, W, H], fill=(36, 86, 132))
    for i in range(7):
        linha = 232 + i * 19
        for x in range(-80, W, 80):
            x0 = x + (t * 120 * (1 + i * 0.2)) % 80 + i * 13
            d.arc([x0, linha, x0 + 40, linha + 10], 200, 340, fill=(130, 180, 215), width=2)


def cidade(d, t):
    _fundo(d, (14, 18, 46), (60, 46, 96))
    sorte = random.Random(7)
    for _ in range(70):
        x, y = sorte.randrange(W), sorte.randrange(170)
        d.point((x, y), fill=(255, 255, 255))
    d.ellipse([500, 40, 560, 100], fill=(240, 240, 220))
    x = -40 - int(60 * t)
    while x < W + 40:
        largura, altura = sorte.randrange(50, 90), sorte.randrange(80, 210)
        d.rectangle([x, 310 - altura, x + largura, 310], fill=(26, 28, 52))
        for wx in range(x + 8, x + largura - 10, 16):
            for wy in range(310 - altura + 10, 300, 20):
                if sorte.random() < 0.4:
                    d.rectangle([wx, wy, wx + 7, wy + 9], fill=(255, 210, 110))
        x += largura + 6
    d.rectangle([0, 310, W, H], fill=(30, 30, 36))
    carro = -80 + int((W + 160) * t)
    d.rectangle([carro, 322, carro + 64, 338], fill=(226, 86, 86))
    d.rectangle([carro + 14, 312, carro + 46, 322], fill=(226, 86, 86))
    for roda in (carro + 8, carro + 44):
        d.ellipse([roda, 332, roda + 14, 346], fill=(10, 10, 10))


def balao(d, t):
    _fundo(d, (110, 180, 240), (214, 238, 252))
    for i, (x, y) in enumerate(((80, 60), (380, 90), (560, 40))):
        x = (x + t * (30 + 12 * i)) % (W + 120) - 60
        for dx, dy, r in ((0, 0, 22), (26, -10, 28), (54, 2, 20)):
            d.ellipse([x + dx - r, y + dy - r, x + dx + r, y + dy + r], fill=(255, 255, 255))
    d.ellipse([-200, 250, 420, 520], fill=(108, 178, 96))
    d.ellipse([230, 275, 840, 540], fill=(84, 154, 84))
    x, y = 170 + 260 * t, 190 - 90 * t + 6 * math.sin(t * 9)
    d.line([(x - 30, y + 30), (x - 8, y + 68)], fill=(90, 70, 50), width=2)
    d.line([(x + 30, y + 30), (x + 8, y + 68)], fill=(90, 70, 50), width=2)
    d.ellipse([x - 45, y - 55, x + 45, y + 45], fill=(232, 120, 60))
    d.ellipse([x - 18, y - 55, x + 18, y + 45], fill=(255, 205, 90))
    d.rectangle([x - 11, y + 66, x + 11, y + 82], fill=(130, 92, 56))


CLIPES = (("clip_1_sea.mp4", mar), ("clip_2_city.mp4", cidade), ("clip_3_balloon.mp4", balao))


def main():
    SAIDA.mkdir(parents=True, exist_ok=True)
    fonte = ImageFont.load_default(size=44)
    total = FPS * SEGUNDOS
    for numero, (nome, desenho) in enumerate(CLIPES, 1):
        ffmpeg = subprocess.Popen(
            ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (W, H),
             "-r", str(FPS), "-i", "-", "-c:v", "libx264", "-preset", "veryslow", "-crf", "26",
             "-pix_fmt", "yuv420p", "-g", "15", str(SAIDA / nome)], stdin=subprocess.PIPE)
        for quadro in range(total):
            imagem = Image.new("RGB", (W, H))
            d = ImageDraw.Draw(imagem)
            desenho(d, quadro / (total - 1))
            d.ellipse([20, 20, 76, 76], fill=(20, 20, 24))
            d.text((48, 47), str(numero), font=fonte, fill=(255, 255, 255), anchor="mm")
            ffmpeg.stdin.write(imagem.tobytes())
        ffmpeg.stdin.close()
        if ffmpeg.wait():
            raise SystemExit("ffmpeg falhou em " + nome)


if __name__ == "__main__":
    main()
