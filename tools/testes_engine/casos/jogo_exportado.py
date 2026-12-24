"""Save As Runtime gera um pacote que abre sozinho, com Python, DLLs e a cena embutida."""
import os, shutil

EXT = '.exe' if os.name == 'nt' else ''

CENA = '''
import addon_utils, os
addon_utils.enable('game_engine_save_as_runtime')
cube = bpy.data.objects['Cube']
cube.name = 'Marcado'
cube.game.physics_type = 'NO_COLLISION'
bpy.context.scene.game_settings.show_fullscreen = False  # tela cheia não abre no desktop invisível
pasta = os.path.join(os.path.dirname(saida), 'pacote')
os.makedirs(pasta)
ext = '.exe' if os.name == 'nt' else ''
# pelo operador, com os padrões que o menu File > Export usa (player e bibliotecas)
assert bpy.ops.wm.save_as_runtime(filepath=os.path.join(pasta, 'Jogo' + ext)) == {'FINISHED'}
'''


def testar(t):
    t.gerar(CENA, limite=540)  # copiar o Python leva minutos
    pasta = t.pasta / 'pacote'
    t.abertos.append(lambda: shutil.rmtree(pasta, ignore_errors=True))  # roda por último: o pacote é grande
    if os.name == 'nt':
        partes = ('Jogo.exe', 'python311.dll', 'blender.crt/blender.crt.manifest', '2.79/python/lib/encodings/__init__.py')
    else:
        partes = ('Jogo', 'lib/libpython3.11.so.1.0')
        # o nome do .so muda com a distro (Ubuntu 22.04: .so.1; 24.04: .so.2.x)
        assert list(pasta.glob('lib/libOpenColorIO.so.*')), 'faltou o OpenColorIO no pacote'
        assert list(pasta.glob('2.79/python/lib/**/encodings/__init__.py')), 'faltou a biblioteca Python no pacote'
    for parte in partes:
        assert (pasta / parte).exists(), 'faltou no pacote: ' + parte
    j = t.jogo(pasta / ('Jogo' + EXT), exportado=True, espera=300)  # 1ª abertura de pacote novo é lenta
    j.esperar(frames=5)
    nomes = j.py(codigo="resultado = [o.name for o in cena().objects]")
    assert 'Marcado' in nomes, 'a cena embutida não veio: %s' % nomes
    origem = j.py(codigo="import sys; resultado = sys.executable + ' | ' + logic.expandPath('//')")
    assert 'pacote' in origem, 'o jogo não rodou de dentro do pacote: %s' % origem
    t.nota('%d objetos; %s' % (len(nomes), origem))
