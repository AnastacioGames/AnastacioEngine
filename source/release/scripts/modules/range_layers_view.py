"""Vista em camadas: uma pilha de folhas em perspectiva desenhada sobre um
editor (docs/camadas-plan.md). Quem usa entrega as folhas; aqui ficam a
geometria, a moldura, os rótulos, o arraste e o redimensionamento.

"state" é qualquer objeto com layers_direction, layers_size, layers_x e layers_y."""

import math

# Retângulo desenhado em cada região (esquerda, baixo, largura, altura), para o mouse.
_rects = {}
_fixed = {}  # parte da largura que não escala (rótulos e margens)
_GRIP = 16.0
_TITLE = 24.0

# Folha inclinada: (u, v) da tela -> (u * KX, v * KY + u * SKEW).
KX, KY, SKEW = 0.75, 0.9, 0.2
FRONT = {"HORIZONTAL": "right", "VERTICAL": "bottom", "DIAGONAL": "lower right"}
# ORBIT (3D): giro em graus; a pilha é vista em projeção ortográfica.
YAW, PITCH = 35.0, 20.0
YAW_MAX, PITCH_MAX = 75.0, 60.0


def clear(region):
    """Nada desenhado nesta região: o mouse passa direto."""
    _rects.pop(region.as_pointer(), None)


def outline(bgl, x, y, w, h):
    bgl.glBegin(bgl.GL_LINE_LOOP)
    for px, py in ((x, y), (x + w, y), (x + w, y + h), (x, y + h)):
        bgl.glVertex2f(px, py)
    bgl.glEnd()


# Uma cor por folha, repetindo do fundo para a frente.
COLORS = ((0.42, 0.68, 1.0), (0.42, 0.86, 0.62), (1.0, 0.76, 0.36),
          (0.78, 0.58, 1.0), (1.0, 0.52, 0.56), (0.38, 0.84, 0.90))
_PANEL = (0.095, 0.100, 0.115)  # fundo da área das folhas
_SAMPLES = 2  # as folhas são desenhadas com o dobro da resolução e reduzidas
_offscreens = {}  # por região
_MAX_OFFSCREENS = 4  # regiões fechadas não avisam: a mais antiga sai


def _round_points(x, y, w, h, r):
    for cx, cy, start in ((x + w - r, y + h - r, 0.0), (x + r, y + h - r, 90.0),
                          (x + r, y + r, 180.0), (x + w - r, y + r, 270.0)):
        for step in range(7):
            angle = math.radians(start + step * 15.0)
            yield cx + r * math.cos(angle), cy + r * math.sin(angle)


def _round(bgl, x, y, w, h, r, color, line=False):
    bgl.glColor4f(*color)
    bgl.glBegin(bgl.GL_LINE_LOOP if line else bgl.GL_POLYGON)
    for px, py in _round_points(x, y, w, h, r):
        bgl.glVertex2f(px, py)
    bgl.glEnd()


def _panel(bgl, x, y, w, h):
    """Sombra suave, corpo, faixa do título e borda."""
    bgl.glEnable(bgl.GL_BLEND)
    bgl.glBlendFunc(bgl.GL_SRC_ALPHA, bgl.GL_ONE_MINUS_SRC_ALPHA)
    for i in range(8, 0, -1):
        _round(bgl, x - i, y - i - 3, w + i * 2, h + i * 2, 9.0 + i, (0.0, 0.0, 0.0, 0.045))
    _round(bgl, x, y, w, h, 9.0, _PANEL + (1.0,))
    _round(bgl, x, y + h - _TITLE - 4, w, _TITLE + 4, 9.0, (0.16, 0.17, 0.20, 1.0))
    bgl.glColor4f(0.16, 0.17, 0.20, 1.0)
    bgl.glRectf(x, y + h - _TITLE - 4, x + w, y + h - _TITLE + 6)
    bgl.glEnable(bgl.GL_LINE_SMOOTH)
    bgl.glColor4f(1.0, 1.0, 1.0, 0.08)
    bgl.glBegin(bgl.GL_LINES)
    bgl.glVertex2f(x, y + h - _TITLE - 4)
    bgl.glVertex2f(x + w, y + h - _TITLE - 4)
    bgl.glEnd()
    _round(bgl, x, y, w, h, 9.0, (1.0, 1.0, 1.0, 0.16), line=True)


def _sheet(bgl, w, h, color, lit, width):
    """Folha em vidro: sombra, degradê e borda na cor dela."""
    r, g, b = color
    drop = max(w, h) * 0.012
    bgl.glColor4f(0.0, 0.0, 0.0, 0.22)
    bgl.glRectf(drop, -drop, w + drop, h - drop)
    bgl.glShadeModel(bgl.GL_SMOOTH)
    low, high = (0.22, 0.34) if lit else (0.05, 0.15)
    bgl.glBegin(bgl.GL_QUADS)
    for x, y, alpha in ((0.0, 0.0, low), (w, 0.0, low), (w, h, high), (0.0, h, high)):
        bgl.glColor4f(r, g, b, alpha)
        bgl.glVertex2f(x, y)
    bgl.glEnd()
    bgl.glShadeModel(bgl.GL_FLAT)
    bgl.glLineWidth(width * (2.0 if lit else 1.2))
    bgl.glColor4f(r, g, b, 1.0 if lit else 0.85)
    outline(bgl, 0.0, 0.0, w, h)
    bgl.glLineWidth(width)


def free():
    """Libera os buffers de todas as regiões."""
    for buffer in _offscreens.values():
        buffer.free()
    _offscreens.clear()


def _offscreen(key, width, height):
    """Buffer da região no tamanho pedido; None se a placa não der."""
    current = _offscreens.get(key)
    if current is not None and (current.width, current.height) == (width, height):
        return current
    try:
        import gpu
        if current is not None:
            del _offscreens[key]
            current.free()
        while len(_offscreens) >= _MAX_OFFSCREENS:
            _offscreens.pop(next(iter(_offscreens))).free()
        _offscreens[key] = current = gpu.offscreen.new(width, height, samples=0)
    except Exception:  # sem contexto ou memória: desenha direto na tela
        _offscreens.pop(key, None)
        return None
    return current


def _supersampled(bgl, key, x, y, w, h, paint):
    """Chama paint(largura de linha) num buffer maior e copia suavizado para (x, y, w, h)."""
    x, y, w, h = int(x), int(y), int(math.ceil(w)), int(math.ceil(h))
    buffer = _offscreen(key, w * _SAMPLES, h * _SAMPLES) if w > 0 and h > 0 else None
    if buffer is None:
        paint(1.0)
        return
    scissor = bgl.glIsEnabled(bgl.GL_SCISSOR_TEST)
    previous = bgl.Buffer(bgl.GL_FLOAT, 4)
    bgl.glGetFloatv(bgl.GL_COLOR_CLEAR_VALUE, previous)
    bgl.glDisable(bgl.GL_SCISSOR_TEST)  # o recorte da região usa coordenadas da janela
    bound = False
    try:
        buffer.bind(True)
        bound = True
        bgl.glMatrixMode(bgl.GL_PROJECTION)
        bgl.glPushMatrix()
        bgl.glLoadIdentity()
        bgl.glOrtho(x, x + w, y, y + h, -100.0, 100.0)
        bgl.glMatrixMode(bgl.GL_MODELVIEW)
        bgl.glPushMatrix()
        bgl.glLoadIdentity()
        try:
            bgl.glClearColor(_PANEL[0], _PANEL[1], _PANEL[2], 1.0)
            bgl.glClear(bgl.GL_COLOR_BUFFER_BIT)
            bgl.glLineWidth(_SAMPLES)
            paint(_SAMPLES)
        finally:
            bgl.glLineWidth(1.0)
            bgl.glMatrixMode(bgl.GL_PROJECTION)
            bgl.glPopMatrix()
            bgl.glMatrixMode(bgl.GL_MODELVIEW)
            bgl.glPopMatrix()
    finally:
        if bound:
            buffer.unbind(True)
        bgl.glClearColor(previous[0], previous[1], previous[2], previous[3])
        if scissor:
            bgl.glEnable(bgl.GL_SCISSOR_TEST)
    bgl.glDisable(bgl.GL_BLEND)  # cópia opaca: o fundo já está no buffer
    bgl.glActiveTexture(bgl.GL_TEXTURE0)
    bgl.glEnable(bgl.GL_TEXTURE_2D)
    bgl.glBindTexture(bgl.GL_TEXTURE_2D, buffer.color_texture)
    bgl.glTexParameteri(bgl.GL_TEXTURE_2D, bgl.GL_TEXTURE_MIN_FILTER, bgl.GL_LINEAR)
    bgl.glTexParameteri(bgl.GL_TEXTURE_2D, bgl.GL_TEXTURE_MAG_FILTER, bgl.GL_LINEAR)
    bgl.glColor4f(1.0, 1.0, 1.0, 1.0)
    bgl.glBegin(bgl.GL_QUADS)
    for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)):
        bgl.glTexCoord2f(u, v)
        bgl.glVertex2f(x + u * w, y + v * h)
    bgl.glEnd()
    bgl.glBindTexture(bgl.GL_TEXTURE_2D, 0)
    bgl.glDisable(bgl.GL_TEXTURE_2D)
    bgl.glEnable(bgl.GL_BLEND)


def draw(region, state, title, size, sheets, highlight=None, lifted=None):
    """Desenha as folhas, do fundo para a frente.

    size é (largura, altura) de uma folha; sheets é uma lista de (nome, desenho),
    onde desenho() pinta o conteúdo nas coordenadas da folha, de (0, 0) a size.
    Um nome "A: B" quebra em duas linhas na separação horizontal.

    Com layers_direction "ORBIT", state também tem layers_yaw e layers_pitch.
    highlight é o índice da folha a destacar; lifted, (índice, dx, dy), é a folha
    na mão do mouse: desenhada deslocada e por cima (o retorno não muda).

    Devolve as folhas, ou None se nada foi desenhado; cada folha é
    (ox, oy, a, b, d), para sheet_point."""
    clear(region)
    if not sheets:
        return
    import bgl
    import blf
    fw, fh = size
    n = len(sheets)
    direction = state.layers_direction
    pad, label_w, label_h = 12.0, 130.0, 0.0
    max_w, max_h = 0.5, 0.6
    kx, skew, ky = KX, SKEW, KY
    if direction == "ORBIT":
        yaw, pitch = math.radians(state.layers_yaw), math.radians(state.layers_pitch)
        kx, skew, ky = math.cos(yaw), math.sin(yaw) * math.sin(pitch), math.cos(pitch)
        gap = max(fw, fh) * 0.3
        depth = [(i - (n - 1) * 0.5) * gap for i in range(n)]
        raw = [(z * math.sin(yaw), -z * math.cos(yaw) * math.sin(pitch)) for z in depth]
        min_x = min(x for x, y in raw)
        min_y = min(y for x, y in raw) + min(0.0, fw * skew)
        offsets = [(x - min_x, y - min_y) for x, y in raw]
        total_w = max(x for x, y in offsets) + fw * kx
        total_h = max(y for x, y in offsets) + max(0.0, fw * skew) + fh * ky
        max_h = 0.85
    else:
        if direction == "HORIZONTAL":
            step_x, step_y = fw * (KX + 0.08), 0.0
            label_w, label_h, max_w = 0.0, 30.0, 0.9  # nome embaixo de cada folha
        elif direction == "VERTICAL":
            step_x, step_y = 0.0, fh * KY + fw * SKEW * 0.3
            max_h = 0.85
        else:
            step_x, step_y = fw * 0.22, fh * 0.28
        offsets = [(step_x * i, step_y * (n - 1 - i)) for i in range(n)]
        total_w = fw * KX + step_x * (n - 1)
        total_h = fh * KY + fw * SKEW + step_y * (n - 1)
    # 100% = até metade da largura e 60% da altura; nunca maior que o editor.
    scale = min((region.width * max_w - label_w) / total_w,
                (region.height * max_h - label_h) / total_h) * state.layers_size / 100.0
    scale = min(scale, (region.width - 20 - label_w - pad * 2) / total_w,
                (region.height - 20 - pad * 2 - 20 - label_h) / total_h)
    if scale <= 0.0:
        return
    if direction == "HORIZONTAL":
        label_w = max(0.0, 60.0 - fw * KX * scale)  # o nome da última folha cabe
    box_w = max(total_w * scale + label_w + pad * 2, 260.0)  # cabe o título
    box_h = total_h * scale + pad * 2 + 20 + label_h
    left = max(0.0, region.width - box_w - 10 - state.layers_x)
    bottom = max(0.0, min(10.0 + state.layers_y, region.height - box_h))
    _fixed[region.as_pointer()] = box_w - total_w * scale
    _rects[region.as_pointer()] = (left, bottom, box_w, box_h)
    _panel(bgl, left, bottom, box_w, box_h)
    top = bottom + box_h
    bgl.glColor4f(0.93, 0.94, 0.96, 1.0)
    blf.size(0, 12, 72)
    blf.position(0, left + pad + _GRIP, top - 17, 0)
    blf.draw(0, title)
    hint = "middle drag = turn" if direction == "ORBIT" else "%s = front" % FRONT[direction]
    x = left + pad + _GRIP + blf.dimensions(0, title)[0] + 10
    blf.size(0, 11, 72)
    if x + blf.dimensions(0, hint)[0] < left + box_w - 6:
        bgl.glColor4f(0.55, 0.58, 0.64, 1.0)
        blf.position(0, x, top - 17, 0)
        blf.draw(0, hint)
    # Canto de redimensionar.
    bgl.glEnable(bgl.GL_BLEND)
    bgl.glColor4f(0.75, 0.78, 0.84, 0.9)
    bgl.glBegin(bgl.GL_LINES)
    for k in (6.0, 10.0, 14.0):
        bgl.glVertex2f(left + 6, top - 6 - k)
        bgl.glVertex2f(left + 6 + k, top - 6)
    bgl.glEnd()

    placed = []
    for i in range(n):
        ox = left + pad + offsets[i][0] * scale
        oy = bottom + pad + label_h + offsets[i][1] * scale
        placed.append((ox, oy, kx * scale, skew * scale, ky * scale))

    shown = list(placed)
    order = list(range(n))
    if lifted is not None and lifted[0] < n:
        held, dx, dy = lifted
        ox, oy, a, b, d = placed[held]
        shown[held] = ox + dx, oy + dy, a, b, d
        order.remove(held)
        order.append(held)

    def paint(width):
        for i in order:
            content = sheets[i][1]
            ox, oy, a, b, d = shown[i]
            matrix = bgl.Buffer(bgl.GL_FLOAT, 16, [a, b, 0, 0, 0, d, 0, 0, 0, 0, 1, 0, ox, oy, 0, 1])
            bgl.glPushMatrix()
            try:
                bgl.glMultMatrixf(matrix)
                bgl.glEnable(bgl.GL_BLEND)
                bgl.glBlendFunc(bgl.GL_SRC_ALPHA, bgl.GL_ONE_MINUS_SRC_ALPHA)
                _sheet(bgl, fw, fh, COLORS[i % len(COLORS)],
                       i == highlight or (lifted is not None and i == lifted[0]), width)
                content()
            finally:
                bgl.glPopMatrix()

    # Só a área abaixo do título e dentro dos cantos arredondados.
    _supersampled(bgl, region.as_pointer(), left + 4, bottom + 7, box_w - 8, box_h - _TITLE - 12, paint)

    # Nomes das folhas: direto na tela, para o texto ficar nítido.
    used = []  # alturas dos nomes já escritos (3D)
    bgl.glEnable(bgl.GL_BLEND)
    bgl.glEnable(bgl.GL_LINE_SMOOTH)
    blf.size(0, 11, 72)
    for i, (name, _content) in enumerate(sheets):
        ox, oy, a, b, d = shown[i]
        color = COLORS[i % len(COLORS)]
        if direction == "HORIZONTAL":
            for line, part in enumerate(name.split(": ")):
                bgl.glColor4f(*(color + (1.0,) if not line else (0.88, 0.90, 0.93, 1.0)))
                blf.position(0, ox, oy - 14 - 13 * line, 0)
                blf.draw(0, part)
            continue
        ex, ey = ox + fw * a, oy + fw * b + fh * d * 0.5
        tx = left + box_w - label_w
        ly = ey
        if direction == "ORBIT":  # giradas, as folhas podem ficar na mesma altura
            while any(abs(ly - other) < 13.0 for other in used):
                ly -= 13.0
            used.append(ly)
        bgl.glEnable(bgl.GL_BLEND)
        bgl.glColor4f(color[0], color[1], color[2], 0.55)
        bgl.glBegin(bgl.GL_LINES)
        bgl.glVertex2f(ex, ey)
        bgl.glVertex2f(tx - 6, ly)
        bgl.glEnd()
        _round(bgl, tx - 6, ly - 3, 6.0, 6.0, 3.0, color + (1.0,))
        bgl.glColor4f(0.92, 0.93, 0.95, 1.0)
        blf.position(0, tx + 6, ly - 4, 0)
        blf.draw(0, name)
    bgl.glDisable(bgl.GL_LINE_SMOOTH)
    bgl.glDisable(bgl.GL_BLEND)
    bgl.glColor4f(0.0, 0.0, 0.0, 1.0)
    return placed


def sheet_point(sheet, u, v):
    """Posição na tela do ponto (u, v) de uma folha devolvida por draw."""
    ox, oy, a, b, d = sheet
    return ox + u * a, oy + u * b + v * d


def sheets_at(placed, size, mx, my):
    """[(índice, u, v)] das folhas sob o ponto da região, da frente para o fundo."""
    found = []
    for i in range(len(placed) - 1, -1, -1):
        ox, oy, a, b, d = placed[i]
        u = (mx - ox) / a
        v = (my - oy - u * b) / d
        if 0.0 <= u <= size[0] and 0.0 <= v <= size[1]:
            found.append((i, u, v))
    return found


def depth_steps(placed, dx, dy):
    """Quantas folhas o arraste (dx, dy) anda para a frente (negativo: para o fundo)."""
    if len(placed) < 2:
        return 0
    n = len(placed) - 1
    sx, sy = (placed[-1][0] - placed[0][0]) / n, (placed[-1][1] - placed[0][1]) / n
    length = sx * sx + sy * sy
    if length < 100.0:  # visto quase de frente: a horizontal decide
        sx, sy, length = 40.0, 0.0, 1600.0
    return int(round((dx * sx + dy * sy) / length))


def hit(region, mx, my):
    """None fora da vista; "BODY" dentro; "TITLE" para mover; "GRIP" para redimensionar."""
    rect = _rects.get(region.as_pointer())
    if rect is None:
        return None
    left, bottom, w, h = rect
    if not (left <= mx <= left + w and bottom <= my <= bottom + h):
        return None
    if my < bottom + h - _TITLE:
        return "BODY"
    return "GRIP" if mx <= left + _GRIP * 1.5 else "TITLE"


def drag_start(region, state):
    """O que drag_move precisa, medido no início do arraste (só depois de hit)."""
    left, bottom, w, h = _rects[region.as_pointer()]
    return (region.width - 10 - w - left, bottom - 10, state.layers_size,
            max(1.0, w - _fixed.get(region.as_pointer(), 0.0)))


def drag_move(state, origin, resize, dx, dy):
    x, y, size, width = origin
    if resize:
        # A borda direita fica parada: puxar para a esquerda aumenta.
        state.layers_size = int(size * max(0.2, (width - dx) / width))
    else:
        state.layers_x = int(max(0, x - dx))
        state.layers_y = int(max(0, y + dy))
