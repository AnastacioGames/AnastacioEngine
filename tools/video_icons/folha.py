"""Gera referencia.png com todos os icones do Video Properties e o nome de cada um.
Uso (na raiz do repositorio): python tools/video_icons/folha.py   (precisa do Pillow)
Um PNG em bl_ui/video_icons_png/<nome>.png aparece no lugar do desenho por codigo."""
import os
from PIL import Image, ImageDraw

SOURCE = 'source/release/scripts/startup/bl_ui/video_icons.py'
src = open(SOURCE, encoding='utf-8').read().split('_previews = []')[0]
src = src.replace('import bgl\nimport bpy.utils.previews\n', '')
ns = {'__file__': SOURCE}
exec(src, ns)

names = list(ns['ICONS'])
cols = 6
sheet = Image.new('RGB', (cols * 170, (len(names) + cols - 1) // cols * 78), (48, 48, 50))
draw = ImageDraw.Draw(sheet)
for i, name in enumerate(names):
    path = os.path.join(ns['PNG_DIR'], name + '.png')
    if os.path.isfile(path):
        icon = Image.open(path).convert('RGBA').resize((64, 64), Image.LANCZOS)
    else:
        data = bytes(int(v * 255) for v in ns['pixels'](name, 64))
        icon = Image.frombytes('RGBA', (64, 64), data).transpose(Image.FLIP_TOP_BOTTOM)
    x, y = (i % cols) * 170, (i // cols) * 78
    sheet.paste(icon, (x + 6, y + 6), icon)
    draw.text((x + 78, y + 32), name, fill=(230, 230, 230))
sheet.save('tools/video_icons/referencia.png')
