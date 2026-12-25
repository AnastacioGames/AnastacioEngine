"""filterManager: is*Enabled(), argumentos omitidos em change*Values e KX_2DFilter.setTexture3D."""
from PIL import Image, ImageStat

FILTRO = '''
import bgl
fm = cena().filterManager
f = fm.addFilter(90, logic.RAS_2DFILTER_CUSTOMFILTER, """
uniform sampler3D vol;
void main() { gl_FragColor = vec4(texture3D(vol, vec3(0.5)).rgb, 1.0); }
""")
ids = bgl.Buffer(bgl.GL_INT, 1)
bgl.glGenTextures(1, ids)
bgl.glBindTexture(bgl.GL_TEXTURE_3D, ids[0])
for p in (bgl.GL_TEXTURE_MIN_FILTER, bgl.GL_TEXTURE_MAG_FILTER):
    bgl.glTexParameteri(bgl.GL_TEXTURE_3D, p, bgl.GL_NEAREST)
bgl.glPixelStorei(bgl.GL_UNPACK_ALIGNMENT, 1)
px = bgl.Buffer(bgl.GL_BYTE, 32, [0, 127, 0, 127] * 8)
bgl.glTexImage3D(bgl.GL_TEXTURE_3D, 0, bgl.GL_RGBA, 2, 2, 2, 0, bgl.GL_RGBA, bgl.GL_UNSIGNED_BYTE, px)
bgl.glBindTexture(bgl.GL_TEXTURE_3D, 0)
f.setTexture3D(0, ids[0], 'vol')
logic.tex3d_teste = ids
resultado = ids[0]
'''


def testar(t):
    j = t.jogo(t.gerar("bpy.context.scene.render.engine = 'BLENDER_GAME'"), largura=640, altura=360)
    j.esperar(frames=20)
    for nome, muda, extra in (('SSR', 'changeSSRValues', '32'), ('SSAO', 'changeSSAOValues', '8'),
                              ('LightScatter', 'changeLightScatterValues', '16'), ('Bloom', 'changeBloomValues', '1.0'),
                              ('ColorGrading', 'changeTonemapValues', '1.0'), ('FXAA', 'changeFxaaValues', '')):
        ler = 'resultado = cena().filterManager.is%sEnabled()' % nome
        for liga in (1, 0):
            j.py(codigo='cena().filterManager.%s(%d%s)' % (muda, liga, ', ' + extra if extra else ''))
            j.esperar(frames=3)
            r = j.py(codigo=ler)
            assert str(r) == str(bool(liga)), '%s: esperado %s, veio %r' % (nome, bool(liga), r)
    j.py(codigo='resultado = cena().filterManager.isTAAEnabled()')
    j.py(codigo=FILTRO)
    j.esperar(frames=5)
    arq = str(t.pasta / 'tex3d.png')
    j.tela(arquivo=arq)
    r, g, b = ImageStat.Stat(Image.open(arq).convert('RGB')).mean
    t.nota('textura 3D: RGB %.0f %.0f %.0f' % (r, g, b))
    assert g > 100 and r < 10 and b < 10, 'setTexture3D não chegou ao shader'
