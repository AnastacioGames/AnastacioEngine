"""Sem numpy o editor carrega toda a interface e os operadores; só o que precisa dele avisa."""
import os
import subprocess

import controle

VERIFICAR = '''
import aud, bpy, bl_operators, bl_ui
try:
    import numpy
    print('NUMPY_PRESENTE')
except ImportError:
    faltam = [n for m in (bl_operators, bl_ui) for n in m._modules if m.__name__ + '.' + n not in
              {carregado.__name__ for carregado in m._modules_loaded}]
    assert not faltam, faltam
    som = aud.Sound.sine(440).limit(0, 0.01)
    try:
        som.data()
    except ImportError as erro:
        assert 'numpy' in str(erro), erro
    else:
        raise AssertionError('Sound.data() sem numpy devia levantar ImportError')
    print('TUDO_CARREGADO')
'''


def testar(t):
    falso = t.pasta / 'falso' / 'numpy'
    falso.mkdir(parents=True)
    (falso / '__init__.py').write_text("raise ImportError('numpy ausente (simulado)')\n", encoding='utf-8')
    script = t.pasta / 'verificar.py'
    script.write_text(VERIFICAR, encoding='utf-8')
    ambiente = dict(os.environ, PYTHONPATH=str(falso.parent))
    r = subprocess.run([str(controle.EDITOR), '-b', '--factory-startup', '--python-exit-code', '1',
                        '--python', str(script)], capture_output=True, text=True, errors='replace', timeout=120,
                       env=ambiente)
    saida = r.stdout + r.stderr
    if 'NUMPY_PRESENTE' in saida:
        t.nota('o Python deste editor ignora PYTHONPATH: não dá para simular a falta do numpy')
        return
    assert r.returncode == 0 and 'TUDO_CARREGADO' in saida, saida[-2000:]
