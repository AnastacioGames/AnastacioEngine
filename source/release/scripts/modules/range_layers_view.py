"""Vista em camadas: uma pilha de folhas em perspectiva desenhada sobre um
editor (docs/camadas-plan.md). Quem usa entrega as folhas; aqui ficam a
geometria, a moldura, os rótulos, o arraste e o redimensionamento.

"state" é qualquer objeto com layers_direction, layers_size, layers_x e layers_y."""

# Retângulo desenhado em cada região (esquerda, baixo, largura, altura), para o mouse.
_rects = {}
_fixed = {}  # parte da largura que não escala (rótulos e margens)
_GRIP = 16.0
_TITLE = 24.0

# Folha inclinada: (u, v) da tela -> (u * KX, v * KY + u * SKEW).
KX, KY, SKEW = 0.75, 0.9, 0.2
FRONT = {"HORIZONTAL": "right", "VERTICAL": "bottom", "DIAGONAL": "lower right"}


def clear(region):
    """Nada desenhado nesta região: o mouse passa direto."""
    _rects.pop(region.as_pointer(), None)


def outline(bgl, x, y, w, h):
    bgl.glBegin(bgl.GL_LINE_LOOP)
    for px, py in ((x, y), (x + w, y), (x + w, y + h), (x, y + h)):
        bgl.glVertex2f(px, py)
    bgl.glEnd()


def draw(region, state, title, size, sheets):
    """Desenha as folhas, do fundo para a frente.

    size é (largura, altura) de uma folha; sheets é uma lista de (nome, desenho),
    onde desenho() pinta o conteúdo nas coordenadas da folha, de (0, 0) a size.
    Um nome "A: B" quebra em duas linhas na separação horizontal.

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
    if direction == "HORIZONTAL":
        step_x, step_y = fw * (KX + 0.08), 0.0
        label_w, label_h, max_w = 0.0, 30.0, 0.9  # nome embaixo de cada folha
    elif direction == "VERTICAL":
        step_x, step_y = 0.0, fh * KY + fw * SKEW * 0.3
        max_h = 0.85
    else:
        step_x, step_y = fw * 0.22, fh * 0.28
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
    bgl.glEnable(bgl.GL_BLEND)
    bgl.glBlendFunc(bgl.GL_SRC_ALPHA, bgl.GL_ONE_MINUS_SRC_ALPHA)
    bgl.glColor4f(0.08, 0.08, 0.09, 0.92)
    bgl.glRectf(left, bottom, left + box_w, bottom + box_h)
    bgl.glColor4f(1.0, 1.0, 1.0, 1.0)
    blf.size(0, 12, 72)
    blf.position(0, left + pad + _GRIP, bottom + box_h - 18, 0)
    blf.draw(0, "%s  (%s = front)" % (title, FRONT[direction]))
    # Canto de redimensionar.
    top = bottom + box_h
    bgl.glBegin(bgl.GL_TRIANGLES)
    bgl.glVertex2f(left + 3, top - 3)
    bgl.glVertex2f(left + 3 + _GRIP, top - 3)
    bgl.glVertex2f(left + 3, top - 3 - _GRIP)
    bgl.glEnd()
    placed = []
    for i, (name, content) in enumerate(sheets):
        ox = left + pad + step_x * i * scale
        oy = bottom + pad + label_h + step_y * (n - 1 - i) * scale
        a, b, d = KX * scale, SKEW * scale, KY * scale
        placed.append((ox, oy, a, b, d))
        matrix = bgl.Buffer(bgl.GL_FLOAT, 16, [a, b, 0, 0, 0, d, 0, 0, 0, 0, 1, 0, ox, oy, 0, 1])
        bgl.glPushMatrix()
        try:
            bgl.glMultMatrixf(matrix)
            bgl.glEnable(bgl.GL_BLEND)
            bgl.glColor4f(0.35, 0.6, 0.9, 0.10)
            bgl.glRectf(0.0, 0.0, fw, fh)
            bgl.glColor4f(0.45, 0.7, 1.0, 0.8)
            outline(bgl, 0.0, 0.0, fw, fh)
            content()
        finally:
            bgl.glPopMatrix()
        # Nome da folha: embaixo, ou ligado ao canto direito dela.
        if direction == "HORIZONTAL":
            bgl.glColor4f(1.0, 1.0, 1.0, 1.0)
            blf.size(0, 11, 72)
            for line, part in enumerate(name.split(": ")):
                blf.position(0, ox, oy - 13 - 13 * line, 0)
                blf.draw(0, part)
            continue
        ex, ey = ox + fw * a, oy + fw * b + fh * d * 0.5
        tx = left + box_w - label_w
        bgl.glEnable(bgl.GL_BLEND)
        bgl.glColor4f(0.45, 0.7, 1.0, 0.6)
        bgl.glBegin(bgl.GL_LINES)
        bgl.glVertex2f(ex, ey)
        bgl.glVertex2f(tx - 4, ey)
        bgl.glEnd()
        bgl.glColor4f(1.0, 1.0, 1.0, 1.0)
        blf.size(0, 11, 72)
        blf.position(0, tx, ey - 4, 0)
        blf.draw(0, name)
    bgl.glDisable(bgl.GL_BLEND)
    bgl.glColor4f(0.0, 0.0, 0.0, 1.0)
    return placed


def sheet_point(sheet, u, v):
    """Posição na tela do ponto (u, v) de uma folha devolvida por draw."""
    ox, oy, a, b, d = sheet
    return ox + u * a, oy + u * b + v * d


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
