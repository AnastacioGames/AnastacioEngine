"""Video Sequencer para o controle por IA: estado da timeline, quadro composto e edição em lote.

Frames: `inicio` é o primeiro frame visível e `fim` é o primeiro frame depois da strip (exclusivo).
O lote é validado por inteiro antes de mexer em qualquer coisa; se algo não passar, nada muda.
"""
import hashlib
import json
import os

import bpy
from bl_operators import sequencer_fade as fades

CANAIS = 32
ESTACIONAR = 1000000  # frames: onde as strips mexidas esperam enquanto as outras são posicionadas
# propriedades que o lote pode alterar (além de tempo, canal e fade)
PROPRIEDADES = {'mute', 'blend_alpha', 'blend_type', 'color_multiply', 'color_saturation', 'use_translation',
                'transform.offset_x', 'transform.offset_y', 'text', 'font_size', 'location', 'align_x', 'align_y',
                'wrap_width', 'use_shadow', 'color', 'volume', 'pitch', 'pan',
                # texto: contorno, brilho, sombra e efeitos animados
                'shadow_color', 'shadow_offset', 'shadow_blur', 'use_outline', 'outline_color', 'outline_width',
                'use_glow', 'glow_color', 'glow_size', 'text_effect', 'smoke_color', 'fire_color', 'spark_color',
                'effect_size', 'effect_speed'}


def cena():
    return bpy.context.window_manager.windows[0].screen.scene


def _strips(scene):
    ed = scene.sequence_editor
    return list(ed.sequences) if ed else []


def _descrever(scene, s):
    d = {'nome': s.name, 'tipo': s.type, 'canal': s.channel, 'inicio': s.frame_final_start,
         'fim': s.frame_final_end, 'mudo': s.mute, 'travada': s.lock}
    if s.type == 'IMAGE':
        d['arquivo'] = bpy.path.abspath(s.directory + s.elements[0].filename) if len(s.elements) else None
    elif s.type == 'MOVIE':
        d['arquivo'] = bpy.path.abspath(s.filepath)
        if abs(getattr(s, 'playback_speed', 1.0) - 1.0) > 1e-4:
            d['velocidade'] = round(s.playback_speed, 3)
    elif s.type == 'SOUND':
        d['arquivo'] = bpy.path.abspath(s.sound.filepath) if s.sound else None
        d['volume'] = round(s.volume, 3)
        if getattr(s, 'ae_fx_source', ''):
            d['efeito_audio'] = {'effect': s.ae_fx_effect, 'amount': round(s.ae_fx_amount, 2),
                                 'bass': round(s.ae_fx_bass, 2), 'treble': round(s.ae_fx_treble, 2),
                                 'normalize': s.ae_fx_normalize, 'original': bpy.path.abspath(s.ae_fx_source)}
    elif s.type == 'TEXT':
        d['text'] = s.text
        d['location'] = [round(v, 3) for v in s.location]
        d['font_size'] = s.font_size
    if s.type != 'SOUND':
        d['blend_type'] = s.blend_type
        d['blend_alpha'] = round(s.blend_alpha, 3)
    fade = fades.fade_read(scene, s)
    if fade is None:
        d['animacao_propria'] = True
    elif fade[0] or fade[1]:
        d['fade_entrada'], d['fade_saida'] = fade[0], fade[1]
    return d


def _valor(s, prop):
    for parte in prop.split('.'):
        s = getattr(s, parte, None)
    if s is None or isinstance(s, (bool, int, float, str)):
        return s
    return list(s)


_TIPOS = {'add_imagem': 'ImageSequence', 'add_video': 'MovieSequence', 'add_som': 'SoundSequence', 'add_texto': 'TextSequence'}


def _validar_valor(rna, prop, valor):
    """None se o valor serve para a propriedade desse tipo de strip; senao, o motivo."""
    if '.' in prop:
        parte, prop = prop.split('.', 1)
        if parte not in rna.properties:
            return 'esta strip não tem "%s"' % parte
        rna = rna.properties[parte].fixed_type
    p = rna.properties.get(prop)
    if p is None or p.is_readonly:
        return 'esta strip não tem "%s"' % prop
    if p.type == 'ENUM':
        return None if valor in [e.identifier for e in p.enum_items] else 'valor fora das opções'
    if p.type == 'STRING':
        return None if isinstance(valor, str) else 'deve ser texto'
    tamanho = getattr(p, 'array_length', 0)
    if tamanho and (not isinstance(valor, (list, tuple)) or len(valor) != tamanho):
        return 'deve ser uma lista com %d números' % tamanho
    for v in (valor if tamanho else [valor]):
        if p.type == 'BOOLEAN':
            if not isinstance(v, (bool, int)):
                return 'deve ser verdadeiro ou falso'
        elif isinstance(v, bool) or not isinstance(v, (int, float)) or v != v:
            return 'deve ser um número'
        elif p.type == 'INT' and v != int(v):
            return 'deve ser um número inteiro'
    return None


def estado():
    scene = cena()
    r = scene.render
    strips = sorted((_descrever(scene, s) for s in _strips(scene)), key=lambda d: (d['inicio'], d['canal']))
    d = {'fps': r.fps / r.fps_base, 'largura': r.resolution_x, 'altura': r.resolution_y,
         'inicio': scene.frame_start, 'fim_inclusive': scene.frame_end, 'frame_atual': scene.frame_current,
         'marcadores': sorted([m.frame, m.name] for m in scene.timeline_markers), 'strips': strips}
    base = dict(d)
    base.pop('frame_atual')
    # a revisao cobre tambem o que o lote altera e o resumo nao mostra
    base['props'] = [[s.name] + [_valor(s, p) for p in sorted(PROPRIEDADES)] for s in _strips(scene)]
    d['revisao'] = hashlib.sha1(json.dumps(base, sort_keys=True).encode()).hexdigest()[:12]
    return d


def quadro(arquivo, frame=None, largura=640):
    """Renderiza o quadro composto pelo Sequencer (o mesmo caminho do render final) e devolve tudo como estava."""
    scene = cena()
    if not _strips(scene):
        raise ValueError('a cena não tem strips no Sequencer')
    r = scene.render
    antes = (scene.frame_current, r.resolution_percentage, r.filepath, r.image_settings.file_format,
             r.use_sequencer, r.image_settings.color_mode)
    frame = scene.frame_current if frame is None else int(frame)
    largura = max(64, min(int(largura), 1920))
    try:
        scene.frame_set(frame)
        r.resolution_percentage = max(1, min(100, int(round(largura * 100.0 / r.resolution_x))))
        r.image_settings.file_format = 'PNG'
        r.image_settings.color_mode = 'RGB'
        r.use_sequencer = True
        r.filepath = arquivo
        bpy.ops.render.render(write_still=True, scene=scene.name)
        if not os.path.exists(arquivo):
            raise RuntimeError('o render não gravou o quadro')
    finally:
        r.resolution_percentage, r.filepath = antes[1], antes[2]
        r.image_settings.file_format, r.use_sequencer = antes[3], antes[4]
        r.image_settings.color_mode = antes[5]
        scene.frame_set(antes[0])
    return {'frame': frame, 'arquivo': arquivo}


def folha(arquivo, frames=None, colunas=4, largura=320):
    """Vários quadros numa imagem só, da esquerda para a direita e de cima para baixo.
    Sem `frames`, pega 12 igualmente espaçados no intervalo da cena."""
    scene = cena()
    if frames is None:
        total = scene.frame_end - scene.frame_start + 1
        frames = sorted({scene.frame_start + int((i + 0.5) * total / 12) for i in range(12)})
    if not isinstance(frames, list) or not 1 <= len(frames) <= 36:
        raise ValueError('"frames" deve ser uma lista com 1 a 36 números')
    colunas = max(1, min(int(colunas), len(frames)))
    linhas = (len(frames) + colunas - 1) // colunas
    largura = max(64, min(int(largura), 640))
    folha_px, celula = None, None
    temporario = arquivo + '.quadro.png'
    try:
        for i, frame in enumerate(frames):
            quadro(temporario, frame, largura)
            img = bpy.data.images.load(temporario)
            try:
                w, h = img.size
                pixels = list(img.pixels)
            finally:
                bpy.data.images.remove(img)
            if folha_px is None:
                celula = (w, h)
                largura_total = colunas * w + (colunas - 1) * 4
                folha_px = [0.0, 0.0, 0.0, 1.0] * (largura_total * (linhas * h + (linhas - 1) * 4))
            # a imagem do Blender começa pela linha de baixo
            x = (i % colunas) * (celula[0] + 4)
            y = (linhas - 1 - i // colunas) * (celula[1] + 4)
            for linha in range(h):
                destino = ((y + linha) * largura_total + x) * 4
                folha_px[destino:destino + w * 4] = pixels[linha * w * 4:(linha + 1) * w * 4]
        saida = bpy.data.images.new('_folha', largura_total, len(folha_px) // 4 // largura_total, alpha=True)
        try:
            saida.pixels = folha_px
            saida.filepath_raw = arquivo
            saida.file_format = 'PNG'
            saida.save()
        finally:
            bpy.data.images.remove(saida)
    finally:
        if os.path.exists(temporario):
            os.remove(temporario)
    return {'frames': [int(f) for f in frames], 'colunas': colunas, 'arquivo': arquivo}


def _inteiro(op, chave, padrao=None):
    v = op.get(chave, padrao)
    if v is not None and (isinstance(v, bool) or not isinstance(v, (int, float)) or v != int(v)):
        raise ValueError('"%s" deve ser um número inteiro de frames' % chave)
    return None if v is None else int(v)


def _abre(tipo, caminho):
    """Abre a mídia fora da timeline: um arquivo inválido é recusado antes de qualquer mudança."""
    if tipo == 'add_imagem':
        img = bpy.data.images.load(caminho)
        ok = img.size[0] > 0
        bpy.data.images.remove(img)
        return ok
    teste = bpy.data.scenes.new('_teste_midia')
    som = None
    try:
        seqs = teste.sequence_editor_create().sequences
        try:
            if tipo == 'add_video':
                seqs.new_movie('m', caminho, 1, 1)
                return True
            s = seqs.new_sound('m', caminho, 1, 1)
        except RuntimeError:
            return False
        som = s.sound
        return s.frame_final_duration > 0
    finally:
        bpy.data.scenes.remove(teste)
        if som is not None and not som.users:
            bpy.data.sounds.remove(som)


def _planejar(scene, operacoes):
    """Monta como a timeline ficaria, sem tocar na cena. Devolve (modelo, novas, apagadas)."""
    if scene.sequence_editor and scene.sequence_editor.meta_stack:
        raise ValueError('há uma meta strip aberta; saia dela antes de editar')
    atual = {s.name: s for s in _strips(scene)}
    modelo = {n: {'tipo': s.type, 'canal': s.channel, 'inicio': s.frame_final_start, 'fim': s.frame_final_end,
                  'travada': s.lock, 'entradas': getattr(s, 'input_count', 0), 'mexida': False, 'fade': None,
                  'props': {}, 'deslocar': 0, 'aparada': False}
              for n, s in atual.items()}
    novas, apagadas = [], []

    for i, op in enumerate(operacoes):
        def erro(msg):
            raise ValueError('operação %d (%s): %s' % (i + 1, op.get('op'), msg))

        tipo = op.get('op')
        if tipo in ('add_imagem', 'add_video', 'add_som', 'add_texto'):
            nome = str(op.get('nome') or '')
            if not nome or nome in modelo or len(nome.encode('utf-8')) > 63:
                erro('informe um "nome" novo, sem repetir o de outra strip, com até 63 bytes')
            inicio, duracao, canal = _inteiro(op, 'inicio'), _inteiro(op, 'duracao'), _inteiro(op, 'canal')
            if inicio is None or canal is None:
                erro('informe "inicio" e "canal"')
            # sem duração informada, ela vem do arquivo: o canal precisa estar livre daí em diante
            aberta = tipo == 'add_som' or (tipo == 'add_video' and duracao is None)
            if aberta:
                duracao = 10 ** 7
            if not duracao or duracao < 1:
                erro('informe "duracao" maior que zero')
            if tipo != 'add_texto' and not os.path.isfile(bpy.path.abspath(str(op.get('arquivo', '')))):
                erro('arquivo não encontrado: %s' % op.get('arquivo'))
            if tipo != 'add_texto' and not _abre(tipo, bpy.path.abspath(str(op['arquivo']))):
                erro('não consegui abrir o arquivo como %s: %s' % (tipo[4:], op['arquivo']))
            modelo[nome] = {'tipo': tipo, 'canal': canal, 'inicio': inicio, 'fim': inicio + duracao, 'travada': False,
                            'entradas': 0, 'mexida': True, 'fade': None, 'props': {}, 'deslocar': 0, 'aparada': False,
                            'aberta': aberta, 'origem': inicio}
            if tipo == 'add_texto':
                modelo[nome]['props']['text'] = str(op.get('texto', ''))
            novas.append((nome, op))
            continue

        nome = op.get('nome')
        m = modelo.get(nome)
        if m is None:
            erro('não existe a strip "%s"' % nome)
        if m['travada']:
            erro('a strip "%s" está travada' % nome)
        eh_nova = m['tipo'].startswith('add_')

        if tipo == 'mover':
            if m['entradas']:
                erro('strip de efeito acompanha as entradas; mova as entradas')
            inicio, canal = _inteiro(op, 'inicio'), _inteiro(op, 'canal')
            if inicio is not None:
                delta = inicio - m['inicio']
                m['inicio'] += delta
                m['fim'] += delta
                m['deslocar'] += delta
                if 'origem' in m:
                    m['origem'] += delta
            if canal is not None:
                m['canal'] = canal
            m['mexida'] = True
        elif tipo == 'aparar':
            if m['entradas'] or m['tipo'] == 'add_som' or m.get('aberta'):
                erro('esta strip não pode ser aparada aqui')
            inicio, fim = _inteiro(op, 'inicio', m['inicio']), _inteiro(op, 'fim', m['fim'])
            if fim - inicio < 1:
                erro('a strip ficaria sem frames')
            if m['tipo'] == 'add_video' and inicio < m['origem']:
                erro('o vídeo não tem quadros antes do começo dele; use "mover"')
            m['inicio'], m['fim'] = inicio, fim
            m['mexida'] = m['aparada'] = True
        elif tipo == 'apagar':
            usada = [s.name for s in atual.values()
                     if s.name not in apagadas and s.name != nome and
                     atual.get(nome) is not None and
                     atual[nome] in (getattr(s, 'input_1', None), getattr(s, 'input_2', None))]
            if usada:
                erro('a strip é entrada do efeito "%s"; apague o efeito primeiro' % usada[0])
            if eh_nova:
                erro('não apague no mesmo lote uma strip criada nele')
            apagadas.append(nome)
            del modelo[nome]
        elif tipo == 'fade':
            if not eh_nova and fades.fade_read(scene, atual[nome]) is None:
                erro('a strip já tem animação própria de opacidade ou volume')
            m['fade'] = (_inteiro(op, 'entrada', -1), _inteiro(op, 'saida', -1))
        elif tipo == 'definir':
            prop = op.get('propriedade')
            if prop not in PROPRIEDADES:
                erro('propriedade não permitida; use uma de: %s' % ', '.join(sorted(PROPRIEDADES)))
            classe = _TIPOS.get(m['tipo'])
            rna = getattr(bpy.types, classe).bl_rna if classe else atual[nome].bl_rna
            motivo = _validar_valor(rna, prop, op.get('valor'))
            if motivo:
                erro(motivo)
            m['props'][prop] = op.get('valor')
        else:
            erro('operação desconhecida; use add_imagem, add_video, add_som, add_texto, mover, aparar, apagar, fade ou definir')

    for nome, m in modelo.items():
        if not m['mexida']:
            continue
        if not 1 <= m['canal'] <= CANAIS:
            raise ValueError('a strip "%s" iria para o canal %d (vale de 1 a %d)' % (nome, m['canal'], CANAIS))
        for outro, o in modelo.items():
            if (outro != nome and o['canal'] == m['canal'] and m['inicio'] < o['fim'] and o['inicio'] < m['fim']):
                raise ValueError('"%s" (%d a %d) ficaria em cima de "%s" (%d a %d) no canal %d' %
                                 (nome, m['inicio'], m['fim'], outro, o['inicio'], o['fim'], m['canal']))
    return modelo, novas, apagadas


def _definir(s, prop, valor):
    alvo = s
    if '.' in prop:
        parte, prop = prop.split('.', 1)
        s.use_translation = True
        alvo = getattr(s, parte)
    if not hasattr(alvo, prop):
        raise ValueError('a strip "%s" (%s) não tem "%s"' % (s.name, s.type, prop))
    setattr(alvo, prop, valor)


def _resumo(modelo, novas, apagadas):
    return {'mudam': {n: {'canal': m['canal'], 'inicio': m['inicio'], 'fim': m['fim']}
                      for n, m in modelo.items() if m['mexida']},
            'criadas': [n for n, _ in novas], 'apagadas': apagadas,
            'com_fade_ou_propriedade': sorted(n for n, m in modelo.items() if m['fade'] or m['props'])}


def editar(operacoes, revisao=None, simular=False):
    if not isinstance(operacoes, list) or not operacoes or len(operacoes) > 500:
        raise ValueError('"operacoes" deve ser uma lista com 1 a 500 itens')
    scene = cena()
    if revisao and revisao != estado()['revisao']:
        raise ValueError('a timeline mudou desde a revisão %s; leia o estado de novo' % revisao)
    modelo, novas, apagadas = _planejar(scene, operacoes)
    if simular:
        for nome, op in novas:
            if modelo[nome].get('aberta'):
                modelo[nome]['fim'] = None  # só se sabe depois de abrir o arquivo
        return dict(_resumo(modelo, novas, apagadas), simulado=True)

    ed = scene.sequence_editor_create()
    atual = {s.name: s for s in ed.sequences}
    # o fade antigo é guardado e refeito nas bordas novas
    antigos = {}
    for nome, m in modelo.items():
        if nome in atual and (m['aparada'] or m['fade']):
            fade = fades.fade_read(scene, atual[nome])
            if fade is not None:
                antigos[nome] = fade
                if fade[0] or fade[1]:
                    fades.fade_write(scene, atual[nome], 0, 0, fade[2])

    for nome in apagadas:
        fcu = fades.fade_curve(scene, atual[nome])
        if fcu is not None and fades.fade_read(scene, atual[nome]) is not None:
            scene.animation_data.action.fcurves.remove(fcu)
        ed.sequences.remove(atual.pop(nome))

    # primeiro tira do caminho tudo que vai mudar de lugar, depois posiciona
    mexidas = [n for n, m in modelo.items() if m['mexida'] and n in atual and not modelo[n]['entradas']]
    for i, nome in enumerate(mexidas):
        atual[nome].frame_start += ESTACIONAR * (i + 1)
    for i, nome in enumerate(mexidas):
        s, m, parada = atual[nome], modelo[nome], ESTACIONAR * (i + 1)
        s.channel = m['canal']
        if m['aparada']:
            s.frame_final_end = max(m['fim'] + parada, s.frame_final_start + 1)
            s.frame_final_start = m['inicio'] + parada
            s.frame_final_end = m['fim'] + parada
            s.frame_start -= parada
        else:
            s.frame_start += m['deslocar'] - parada

    for nome, op in novas:
        m = modelo[nome]
        if m['tipo'] == 'add_imagem':
            s = ed.sequences.new_image(nome, bpy.path.abspath(op['arquivo']), m['canal'], m['inicio'])
            s.frame_final_duration = m['fim'] - m['inicio']
            s.blend_type = 'ALPHA_OVER'
        elif m['tipo'] == 'add_video':
            s = ed.sequences.new_movie(nome, bpy.path.abspath(op['arquivo']), m['canal'], m['origem'])
            if not m['aberta']:
                s.frame_final_end = m['fim']
                s.frame_final_start = m['inicio']  # o começo aparado pula quadros do arquivo
            s.blend_type = 'ALPHA_OVER'
        elif m['tipo'] == 'add_som':
            s = ed.sequences.new_sound(nome, bpy.path.abspath(op['arquivo']), m['canal'], m['inicio'])
        else:
            s = ed.sequences.new_effect(nome, 'TEXT', m['canal'], m['inicio'], frame_end=m['fim'])
            s.blend_type = 'ALPHA_OVER'
        atual[nome] = s
        m['inicio'], m['fim'] = s.frame_final_start, s.frame_final_end

    for nome, m in modelo.items():
        if nome not in atual:
            continue
        s = atual[nome]
        for prop, valor in m['props'].items():
            _definir(s, prop, valor)
        antigo = antigos.get(nome)
        if m['fade'] or (antigo and (antigo[0] or antigo[1])):
            base = antigo or fades.fade_read(scene, s)
            entrada, saida = m['fade'] or (-1, -1)
            pico = m['props'].get(fades.fade_prop(s), base[2])
            fades.fade_write(scene, s, base[0] if entrada < 0 else entrada, base[1] if saida < 0 else saida, pico)

    for area in bpy.context.window_manager.windows[0].screen.areas:
        if area.type == 'SEQUENCE_EDITOR':
            area.tag_redraw()
    return dict(_resumo(modelo, novas, apagadas), revisao=estado()['revisao'])
