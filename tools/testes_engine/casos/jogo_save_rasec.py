"""saveGlobalDict num jogo .rasec grava jogo.save; o jogo.rasec.save antigo ainda é lido quando não há novo."""
CENA = '''
bpy.context.scene.render.engine = 'BLENDER_GAME'
bpy.ops.wm.save_as_mainfile_protected('EXEC_DEFAULT', filepath=saida[:-6] + '.rasec', check_existing=False, copy=True)
'''


def testar(t):
    t.gerar(CENA)
    jogo, novo, antigo = (t.pasta / n for n in ('cena.rasec', 'cena.save', 'cena.rasec.save'))
    assert jogo.exists(), 'o .rasec não foi salvo'
    j = t.jogo(jogo, largura=320, altura=200)
    j.py(codigo="logic.globalDict['x'] = 41; logic.saveGlobalDict()")
    j.fechar()
    assert novo.exists() and not antigo.exists(), sorted(p.name for p in t.pasta.iterdir())
    novo.rename(antigo)
    j = t.jogo(jogo, largura=320, altura=200)
    r = j.py(codigo="logic.loadGlobalDict(); resultado = logic.globalDict.get('x')")
    assert str(r) == '41', 'save antigo não foi lido: %r' % (r,)
