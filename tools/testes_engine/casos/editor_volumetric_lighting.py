"""Volumetric Lighting na 3D View: aparece com o efeito e o botão da viewport ligados, em perspectiva e em
ortográfica, e o botão da viewport o esconde."""
import subprocess
from PIL import Image, ImageChops, ImageStat
from rodar import py
import controle

SCRIPT = controle.RAIZ / 'tools/debug/cenas/criar_cena_volumetric_lighting.py'
VISTA = '''
sc = bpy.context.scene
for a in bpy.context.screen.areas:
    if a.type == 'VIEW_3D':
        sp = a.spaces.active
        sp.viewport_shade = 'TEXTURED'
        sp.show_only_render = True
        r3 = sp.region_3d
        r3.view_perspective = '%s'
        r3.view_location = (0, 0, 4)
        r3.view_distance = 14
        r3.view_rotation = (0.7071, 0.7071, 0, 0)
sc.scenefx_settings.use_volumetric = %s
sc.scenefx_settings.render_editor_volumetric = %s
resultado = bool(sc.scenefx_settings.volumetric)
'''


def testar(t):
    r = subprocess.run([str(controle.EDITOR), '-b', '--factory-startup', '--python-exit-code', '1', '--python',
                        str(SCRIPT), '--', str(t.pasta)], capture_output=True, text=True, errors='replace', timeout=60)
    assert r.returncode == 0, (r.stdout + r.stderr)[-1500:]
    ruins = []
    for luz in ('point', 'spot', 'sun'):
        e = t.editor(t.pasta / (luz + '_on.range'))
        for vista in ('PERSP', 'ORTHO'):
            fotos = {}
            for nome, usa, mostra in (('off', False, True), ('on', True, True), ('escondido', True, False)):
                py(e, VISTA % (vista, usa, mostra))
                arq = str(t.pasta / ('%s_%s_%s.png' % (luz, vista, nome)))
                r = e.pedir('tela', arquivo=arq, editor='VIEW_3D')
                assert r['ok'], r.get('traceback') or r['erro']
                fotos[nome] = Image.open(arq).convert('RGB')
            # Só o miolo da 3D View: a foto é da janela inteira.
            w, h = fotos['off'].size
            miolo = (int(w * 0.33), int(h * 0.2), int(w * 0.56), int(h * 0.55))
            brilho = lambda n: ImageStat.Stat(ImageChops.difference(fotos[n], fotos['off']).crop(miolo)).mean[0]
            t.nota('%s %s %.1f, escondido %.2f' % (luz, vista, brilho('on'), brilho('escondido')))
            if brilho('on') < 0.8 or brilho('escondido') > 0.2:
                ruins.append((luz, vista))
        t.fechar_tudo()
    assert not ruins, 'viewport errada em %s' % ruins
