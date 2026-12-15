"""Qualidade da prévia de ambiente: High mostra o fundo nítido, Low usa mips menores (mais macio);
o desfoque padrão é 0 (nítido)."""
from PIL import Image, ImageFilter, ImageStat
from rodar import py

RENDER = '''
import bpy
for a in bpy.context.screen.areas:
    if a.type == 'VIEW_3D':
        sp = a.spaces.active
        sp.region_3d.view_perspective = 'CAMERA'
        sp.viewport_shade = 'MATERIAL'
        sp.show_only_render = True
        sp.environment_preview = 'MOUNTAIN_CITY'
        if %r:
            sp.environment_quality = %r
        ov = dict(bpy.context.copy(), area=a, region=[r for r in a.regions if r.type == 'WINDOW'][0])
        padrao = [sp.environment_blur, sp.environment_quality]
bpy.ops.render.opengl(ov, view_context=True)
bpy.data.images['Render Result'].save_render(r'%s')
resultado = padrao
'''


def detalhe(png):
    im = Image.open(png).convert('L')
    return ImageStat.Stat(im.filter(ImageFilter.FIND_EDGES)).mean[0]


def testar(t):
    e = t.editor(t.gerar("sc = bpy.context.scene\nsc.render.resolution_x, sc.render.resolution_y, "
                         "sc.render.resolution_percentage = 960, 540, 100\n"))
    fotos = {}
    for q in ('HIGH', 'MEDIUM', 'LOW'):
        png = str(t.pasta / (q + '.png'))
        info = py(e, RENDER % (q, q, png))
        fotos[q] = detalhe(png)
    t.nota('padrão (blur, qualidade): %s; detalhe %s' % (info, fotos))
    assert info[0] == 0.0, 'o blur padrão deveria ser 0'
    assert fotos['HIGH'] > fotos['MEDIUM'] > fotos['LOW'], 'a qualidade não muda a nitidez'
