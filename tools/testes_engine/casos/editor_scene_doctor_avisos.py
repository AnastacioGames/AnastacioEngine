"""Scene Doctor: avisos de GPU Skinning, tessellation e AO assado dentro do volume de sondas.
Carrega o script do repositório (não o instalado) e confere achado, correção, reversão e traduções."""
import subprocess

import controle

VERIFICAR = r'''
import ast, bpy, importlib.util

def carregar(nome, caminho):
    spec = importlib.util.spec_from_file_location(nome, caminho)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod

scripts = RAIZ + '/source/release/scripts/'
caminho = scripts + 'startup/bl_operators/anastacio_scene_doctor.py'
doc = carregar('doctor_teste', caminho)
for regra in (doc.rule_gpu_skinning, doc.rule_tessellation):
    assert regra in doc.RULES

# Toda mensagem das regras novas e das antigas em tip_() tem tradução.
tabela = carregar('tools_teste', scripts + 'modules/range_web/translations_tools.py')
arvore = ast.parse(open(caminho, encoding='utf-8').read())
novas = {'rule_gpu_skinning', 'rule_tessellation', 'rule_probe_volume'}
msgs = {c.args[0].s for f in arvore.body if isinstance(f, ast.FunctionDef) and f.name in novas
        for c in ast.walk(f) if isinstance(c, ast.Call) and getattr(c.func, 'id', '') == 'tip_'}
outras = carregar('features_teste', scripts + 'modules/range_web/translations_features.py')
for lingua in ('PT_BR', 'ES', 'RU'):
    conhecidas = set()
    for mod in (tabela, outras):
        for chave in getattr(mod, lingua):
            conhecidas.add(chave[-1] if isinstance(chave, tuple) else chave)
    assert not msgs - conhecidas, (lingua, msgs - conhecidas)

cena = bpy.context.scene
for ob in list(cena.objects):
    bpy.data.objects.remove(ob, do_unlink=True)

def novo(nome, dados):
    ob = bpy.data.objects.new(nome, dados)
    cena.objects.link(ob)
    return ob

def malha(nome, mat, n=3):
    me = bpy.data.meshes.new(nome)
    me.from_pydata([(i, i % 2, 0) for i in range(n)], [], [(0, 1, 2)])
    me.materials.append(mat)
    return novo(nome, me)

def rodar(regra):
    cena.update()
    return {i.rule: i for i in regra(cena, list(cena.objects))}

# GPU Skinning
arm = bpy.data.armatures.new('arm')
rig = novo('rig', arm)
mat = bpy.data.materials.new('pele')
corpo = malha('corpo', mat)
corpo.parent = rig
corpo.modifiers.new('a', 'ARMATURE').object = rig

arm.deform_method = 'BGE_CPU'
assert not rodar(doc.rule_gpu_skinning), 'malha pequena na CPU não avisa'
doc.GPU_SKIN_MIN_VERTS = 3
achado = rodar(doc.rule_gpu_skinning)['gpu_skinning_off']
assert achado.severity == 'LOW' and achado.objects == [corpo]
desfazer = achado.fix()
assert arm.deform_method == 'BGE_GPU' and mat.use_gpu_skinning
assert not rodar(doc.rule_gpu_skinning)
desfazer()
assert arm.deform_method == 'BGE_CPU' and not mat.use_gpu_skinning

arm.deform_method = 'BGE_GPU'
achado = rodar(doc.rule_gpu_skinning)['gpu_skinning_off']
assert achado.severity == 'MEDIUM' and achado.fix
mat.use_instancing = True
assert rodar(doc.rule_gpu_skinning)['gpu_skinning_off'].fix is None
mat.use_instancing = False
for i in range(65):
    corpo.vertex_groups.new('g%d' % i)
achados = rodar(doc.rule_gpu_skinning)
assert set(achados) == {'gpu_skinning_groups'}, achados

# Tessellation
assert not rodar(doc.rule_tessellation)
mat.game_settings.tessellation_level = 4
assert rodar(doc.rule_tessellation)['tessellation_fallback'].objects == [corpo]

# AO assado dentro do volume de sondas
volume = novo('volume', None)
volume.empty_draw_size = 10
bpy.context.scene.objects.active = volume
bpy.ops.object.game_property_new(type='FLOAT', name='probe_volume')
assert 'probe_volume_baked_ao' not in rodar(doc.rule_probe_volume)
slot = mat.texture_slots.add()
slot.texture = bpy.data.textures.new('ao', 'IMAGE')
slot.use_map_ambient = True
assert rodar(doc.rule_probe_volume)['probe_volume_baked_ao'].objects == [corpo]
corpo.location.x = 50
assert 'probe_volume_baked_ao' not in rodar(doc.rule_probe_volume)

# Nenhuma regra quebra no diagnóstico completo.
assert not [i for i in doc.diagnose(cena) if i.key == 'error']
print('DOCTOR_OK')
'''


def testar(t):
    script = t.pasta / 'verificar.py'
    script.write_text('RAIZ = %r\n' % controle.RAIZ.as_posix() + VERIFICAR, encoding='utf-8')
    r = subprocess.run([str(controle.EDITOR), '-b', '--factory-startup', '--python-exit-code', '1',
                        '--python', str(script)], capture_output=True, text=True, errors='replace', timeout=120)
    saida = r.stdout + r.stderr
    assert r.returncode == 0 and 'DOCTOR_OK' in saida, saida[-3000:]
