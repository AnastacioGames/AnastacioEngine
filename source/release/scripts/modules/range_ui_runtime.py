"""Runtime da UI Tree (protótipo).

Ligue um sensor Always (pulso ligado) a um controlador Python em modo Module:
    range_ui_runtime.main

Lê o texto ui_tree_data.py gravado por "Bake UI", desenha a tela ativa por
cima do render (post_draw) e executa as ações ligadas a cada evento.

A tela ativa é a propriedade de jogo "ui_screen" do dono do controlador:
nome da tela para mostrar, texto vazio para esconder o menu.  Assim dá para
ligar e desligar pelos Logic Bricks (atuador Property) ou por Python
(own["ui_screen"] = "Menu", ou range_ui_runtime.show("Menu")).  Sem a
propriedade, começa na primeira tela.

Telas marcadas como HUD ficam sempre visíveis, por baixo do menu, enquanto a
propriedade "ui_hud" for verdadeira (padrão).  Com um menu aberto por cima, o
clique/tecla não chega aos Diálogos do HUD (opção Block HUD Input da Screen, ou
"ui_block_hud" = False no objeto); com Freeze HUD (ou "ui_freeze_hud" = True) os
Diálogos do HUD também param de digitar.  Os widgets de HUD leem as
propriedades de jogo do objeto escolhido a cada frame.

Navegação sem mouse: setas (ou analógico/direcional do controle) mudam o foco,
Enter/Espaço (ou botão A) apertam, esquerda/direita mexem o Slider em foco.

Voltar: Esc (se não for a tecla de sair do jogo) ou Pause, que é o que o botão
Voltar do Android manda, abrem a primeira tela e escondem o HUD; numa outra
tela, voltam para a primeira.

Propriedades opcionais do dono: "ui_nav" = False desliga a navegação por
teclado/controle (menu só de mouse, ex.: painel de ajuste aberto enquanto se
dirige com as setas); "ui_back" = False desliga o Voltar acima.
"""

import math
import sys
import time

import Range
import range_ui_draw
from Range import events, logic

# Instâncias ativas (uma por dono do script); a API do módulo usa a primeira.
_instances = []

# Profundidade (Screen > Depth): deslocamento da folha da frente, em fração da altura da tela,
# com o mouse na borda. Entrada em camadas: atraso entre folhas, duração e subida de cada uma.
DEPTH_SHIFT = 0.03
ENTER_STAGGER, ENTER_TIME, ENTER_RISE = 0.06, 0.35, 0.08


class Element:
    """Botão ou controle clicável: retângulo normalizado (x, y do topo)."""

    def __init__(self, data):
        self.data = data
        self.hover = False
        self.pressed = False

    def contains(self, screen, px, py, width, height):
        """px, py em pixels, y de baixo."""
        x, y, w, h = screen.place(self.data, width, height)
        return x <= px <= x + w and y <= py <= y + h

    def enabled(self, owner):
        prop = self.data.get("enabled_prop")
        return not prop or bool(owner.get(prop, False))

    def selected(self, owner):
        prop = self.data.get("selected_prop")
        return bool(prop) and bool(owner.get(prop, False))

    def reset(self):
        self.hover = self.pressed = False


class Button(Element):
    def __init__(self, data):
        super().__init__(data)
        # Valores animados; seguem o alvo do estado (range_ui_draw.state_target).
        self.color, self.scale = range_ui_draw.state_target(data["style"], "NORMAL")

    def state(self, owner):
        if not self.enabled(owner):
            return "DISABLED"
        if self.pressed and self.hover:
            return "PRESSED"
        if self.hover:
            return "HOVER"
        return "SELECTED" if self.selected(owner) else "NORMAL"

    def reset(self):
        super().reset()
        self.color, self.scale = range_ui_draw.state_target(self.data["style"], "NORMAL")

    def animate(self, dt, owner):
        color, scale = range_ui_draw.state_target(self.data["style"], self.state(owner))
        duration = self.data["style"].get("anim_time", 0.0)
        # Aproximação exponencial: ~95% do caminho em anim_time segundos.
        k = 1.0 if duration <= 0.0 else min(1.0, dt * 3.0 / duration)
        self.color = tuple(c + (t - c) * k for c, t in zip(self.color, color))
        self.scale += (scale - self.scale) * k


class Control(Element):
    """Toggle ou Slider: grava numa propriedade de jogo."""

    @property
    def kind(self):
        return self.data["kind"]


class Dialogue:
    """Estado de um Dialogue Box: texto atual, página e letras já escritas.
    As páginas dependem do blf, então são montadas no desenho e guardadas."""

    def __init__(self, data):
        self.data = data
        self.reset()

    def reset(self):
        self.text = None
        self.pages = None
        self.layout_key = None
        self.page = 0
        self.shown = 0.0
        self.done = False
        self.last_sound = 0.0

    def current_text(self, ui):
        data = self.data
        source = data.get("source", "TEXT")
        obj = ui.obj_for(data)
        if source == "PROPERTY":
            return str(obj.get(data["property"], "")) if obj is not None else ""
        if source == "TEXT_OBJECT":
            return getattr(obj, "text", "") if obj is not None and data.get("object") else ""
        return range_ui_draw.format_label(data["text"], ui.widget_values(data))

    @property
    def visible(self):
        return bool(self.text) and not self.done

    def page_length(self):
        return range_ui_draw.page_length(self.pages[self.page]) if self.pages else 0


_hex_colors = {}


def _saved_microphone():
    """Microfone escolhido no cabeçalho do editor (sound.select_microphone); "" = padrão."""
    import os
    folder = os.environ.get("BLENDER_USER_CONFIG")
    if not folder:
        try:
            import bpy
            folder = bpy.utils.user_resource('CONFIG')
        except Exception:
            folder = ""
    if not folder:
        if os.environ.get("APPDATA"):
            folder = os.path.join(os.environ["APPDATA"], "AnastacioEngine", "Blender", "2.79", "config")
        else:
            base = os.environ.get("XDG_CONFIG_HOME") or os.path.expanduser("~/.config")
            folder = os.path.join(base, "anastacio-engine", "2.79", "config")
    try:
        with open(os.path.join(folder, "anastacio_microphone.txt"), encoding="utf-8") as f:
            return f.read()
    except OSError:
        return ""


def _start_microphone():
    """Liga o microfone escolhido; em outro PC ele não existe e vale o padrão do sistema."""
    from Range import audio
    name = _saved_microphone()
    if not (name and audio.microphoneStart(name)):
        audio.microphoneStart()


def _translated(key, fallback):
    """Texto da chave no idioma atual; sem chave ou sem a linha na tabela, o do nó."""
    if key:
        import range_locale
        if range_locale.has(key):
            return range_locale.tr(key)
    return fallback


def _hex_color(text):
    """'#rrggbb' -> (r, g, b, 1); None se vazio ou inválido (usa a cor do nó)."""
    if not isinstance(text, str):
        return None
    if text not in _hex_colors:
        value = text.lstrip("#")
        try:
            color = tuple(int(value[i:i + 2], 16) / 255.0 for i in (0, 2, 4)) + (1.0,)
        except ValueError:
            color = None
        _hex_colors[text] = color if len(value) == 6 else None
    return _hex_colors[text]


class Screen:
    def __init__(self, data):
        self.name = data["name"]
        self.mode = data.get("scale_mode", "STRETCH")
        self.design = data.get("design", (640.0, 360.0))
        self.fade = data.get("fade", 0.0)
        self.block_hud = data.get("block_hud", True)
        self.freeze_hud = data.get("freeze_hud", False)
        self.sounds = data.get("sounds", {})
        self.camera = data.get("camera", "")
        self.depth = data.get("depth", 0.0)
        self.enter = data.get("enter", False)
        self.shift = (0.0, 0.0)  # -1..1: segue o mouse, suavizado no desenho
        self.since = 0.0  # segundos desde que a tela apareceu
        self.buttons = [Button(b) for b in data["buttons"]]
        widgets = sorted(data.get("widgets", ()), key=lambda w: range_ui_draw.draw_order(
            w["kind"], w.get("layer", 0), w.get("backdrop")))
        self.controls = [Control(w) for w in widgets if w["kind"] in ("TOGGLE", "SLIDER")]
        self.dialogues = [Dialogue(w) for w in widgets if w["kind"] == "DIALOGUE"]
        self.widgets = [w for w in widgets if w["kind"] not in ("TOGGLE", "SLIDER", "DIALOGUE")]
        # Ordem de leitura (de cima para baixo, da esquerda para a direita)
        # para a navegação por teclado.
        self.focusables = sorted(self.buttons + self.controls,
                                 key=lambda e: (round(e.data["rect"][1], 3), e.data["rect"][0]))
        # Ordem de desenho (o último fica na frente); a navegação não muda.
        items = [(range_ui_draw.draw_order(w["kind"], w.get("layer", 0), w.get("backdrop")), w)
                 for w in self.widgets]
        items += [(range_ui_draw.draw_order(e.data["kind"], e.data.get("layer", 0)), e)
                  for e in self.dialogues + self.controls]
        items += [(range_ui_draw.draw_order("BUTTON", b.data.get("layer", 0)), b) for b in self.buttons]
        items.sort(key=lambda item: item[0])
        self.items = [item[1] for item in items]
        # Folha de cada elemento, a mesma ordem da Layers View: 0 = Backdrop (parado), 1 = a da frente.
        keys = sorted({key for key, item in items if key[0]})
        self.levels = {id(item.data if isinstance(item, (Element, Dialogue)) else item):
                       (keys.index(key) + 1.0) / len(keys) for key, item in items if key[0]}

    def reset(self):
        for element in self.focusables + self.dialogues:
            element.reset()

    def entered(self, data):
        """0..1: quanto este elemento já entrou."""
        if not self.enter:
            return 1.0
        delay = ENTER_STAGGER * len(self.levels) * self.levels.get(id(data), 0.0)
        left = 1.0 - min(1.0, max(0.0, (self.since - delay) / ENTER_TIME))
        return 1.0 - left * left * left

    def place(self, data, width, height):
        """Retângulo na tela, já com a profundidade e a entrada: vale para desenho, hover e clique."""
        x, y, w, h = range_ui_draw.place(data["rect"], self.mode, self.design,
                                         data.get("anchor", "CENTER"), width, height)
        level = self.levels.get(id(data), 0.0)
        if level:
            step = self.depth * DEPTH_SHIFT * height * level
            x += self.shift[0] * step
            y += self.shift[1] * step
            if self.enter:
                y -= (1.0 - self.entered(data)) * ENTER_RISE * height
        return x, y, w, h


class UIRuntime:
    def __init__(self, data, owner):
        menus = [s for s in data["screens"] if not s.get("hud")]
        self.screens = {s["name"]: Screen(s) for s in menus}
        self.huds = [Screen(s) for s in data["screens"] if s.get("hud")]
        self.owner = owner
        self.scene = owner.scene
        if "ui_screen" not in owner:
            owner["ui_screen"] = menus[0]["name"] if menus else ""
        if "ui_hud" not in owner:
            owner["ui_hud"] = True
        self.active = None
        self.alpha = 1.0
        self.leaving = None  # tela saindo em fade-out
        self.leave_alpha = 0.0
        self.focus = None
        self.dragging = None
        self.last_mouse = None
        self.last_stick = 0
        self.sounds = {}
        self.textures = {}
        self.minimap_objects = {}  # id(dados) -> [nº de objetos da cena, lista]
        self.speeds = {}  # id(objeto) -> [tempo, posição, km/h]
        self.last_draw = None
        self.last_tick = None
        self.joy_advance = False
        self.master_volume = None
        self.first = menus[0]["name"] if menus else ""
        self.audio_controls = [w for s in data["screens"] for w in s.get("widgets", ())
                               if w.get("audio", "NONE") != "NONE"]
        self.scene.post_draw.append(self.draw)
        # HUD com botão precisa do cursor (o menu liga ao abrir, em show()).
        if any(h.focusables for h in self.huds):
            Range.render.showMouse(True)
        _instances.append(self)

    @property
    def screen(self):
        return self.screens.get(self.active) if self.active else None

    def show(self, name):
        """Troca a tela ativa; "" esconde o menu."""
        if name and name not in self.screens:
            print("[UI] screen not found: %r" % name)
            name = ""
        old = self.screen
        if old is not None:
            old.reset()
            if old.fade > 0.0:
                self.leaving, self.leave_alpha = old, self.alpha
        self.focus = self.dragging = None
        self.active = name or None
        self.owner["ui_screen"] = name
        screen = self.screen
        if screen is not None:
            screen.since = 0.0
            self.alpha = 0.0 if screen.fade > 0.0 else 1.0
            if self.leaving is screen:
                self.leaving = None
            Range.render.showMouse(True)

    def obj_for(self, data):
        name = data.get("object", "")
        return self.scene.objects.get(name) if name else self.owner

    # -- eventos -------------------------------------------------------------

    def update(self):
        self.apply_audio()
        self.update_dialogues()
        wanted = self.owner.get("ui_screen", "")
        if wanted != (self.active or ""):
            self.show(wanted)
        if (self.first and self.owner.get("ui_back", True) and self.back_pressed()
                and self.active != self.first):
            if self.active is None:
                self.owner["ui_hud"] = False
            self.show(self.first)
        screen = self.screen
        if screen is None:
            # Sem menu: botões do HUD (ex.: Pause) respondem ao mouse/toque.
            if self.owner.get("ui_hud", True):
                for hud in self.huds:
                    if hud.focusables and not hud.camera:
                        self.update_screen(hud, hud=True)
                        if self.screen is not None:
                            break
            return
        self.update_screen(screen)

    def element_at(self, screen, px, py, width, height):
        """Botão ou controle da frente sob o ponto, ou None."""
        for element in reversed(screen.items):
            if (isinstance(element, (Button, Control)) and element.enabled(self.owner)
                    and element.contains(screen, px, py, width, height)):
                return element
        return None

    def update_screen(self, screen, hud=False):
        current = self.screen
        mx, my = logic.mouse.position  # 0-1, y a partir do topo
        if self.last_mouse is not None and (mx, my) != self.last_mouse:
            self.focus = None  # o mouse mexeu: volta a mandar o hover
        self.last_mouse = (mx, my)
        width = Range.render.getWindowWidth()
        height = Range.render.getWindowHeight()
        px, py = mx * width, (1.0 - my) * height
        lmb = logic.mouse.inputs[events.LEFTMOUSE]
        nav_press, nav_release = (False, False) if hud else self.navigate(screen)

        # Botões/controles sobrepostos: só o da frente recebe o mouse.
        top = self.element_at(screen, px, py, width, height)
        if hud:
            # HUD desenhado depois fica na frente dos anteriores.
            later = self.huds[self.huds.index(screen) + 1:]
            if any(not h.camera and self.element_at(h, px, py, width, height) for h in later):
                top = None

        for element in list(screen.focusables):
            if not element.enabled(self.owner):
                if element.hover:
                    self.fire(element, "On Exit", screen)
                element.reset()
                continue
            if self.focus is not None:
                inside = element is self.focus
                just_pressed, just_released = inside and nav_press, nav_release
            else:
                inside = element is top
                just_pressed, just_released = lmb.activated, lmb.released
            if inside and not element.hover:
                self.fire(element, "On Enter", screen)
            elif element.hover and not inside:
                self.fire(element, "On Exit", screen)
            element.hover = inside
            if self.screen is not current:
                return  # uma ação trocou de tela
            if isinstance(element, Button):
                self.update_button(element, screen, inside, just_pressed, just_released)
            else:
                self.update_control(element, screen, inside, just_pressed, just_released, px)
            if self.screen is not current:
                return

    def visible_screens(self):
        screens = list(self.huds) if self.owner.get("ui_hud", True) else []
        if self.screen is not None:
            screens.append(self.screen)
        return screens

    def advance_pressed(self):
        """Enter/Espaço, clique ou botão A do controle."""
        keyboard = logic.keyboard.inputs
        pressed = any(keyboard[k].activated for k in (events.RETKEY, events.PADENTER, events.SPACEKEY))
        pressed = pressed or logic.mouse.inputs[events.LEFTMOUSE].activated
        joy = next((j for j in logic.joysticks if j is not None), None)
        down = joy is not None and 0 in joy.activeButtons
        pressed = pressed or (down and not self.joy_advance)
        self.joy_advance = down
        return pressed

    def update_dialogues(self):
        now = logic.getFrameTime()
        dt = 0.0 if self.last_tick is None else max(0.0, now - self.last_tick)
        self.last_tick = now
        dialogues = [d for s in self.visible_screens() for d in s.dialogues]
        if not dialogues:
            return
        advance = self.advance_pressed()
        menu = self.screen
        covered = menu is not None
        block = covered and menu.block_hud and self.owner.get("ui_block_hud", True)
        freeze = covered and (menu.freeze_hud or self.owner.get("ui_freeze_hud", False))
        for dialogue in dialogues:
            below = covered and dialogue not in menu.dialogues
            if below and freeze:
                continue  # HUD congelado: nem digita
            # Screen por cima consome o clique/tecla: o Diálogo do HUD não avança.
            self.update_dialogue(dialogue, dt, advance and not (below and block))

    def update_dialogue(self, dialogue, dt, advance):
        data = dialogue.data
        text = dialogue.current_text(self)
        if text != dialogue.text:
            dialogue.reset()
            dialogue.text = text
            self.hide_text_object(dialogue, bool(text))
        if not dialogue.visible or dialogue.pages is None:
            return  # as páginas saem no 1º desenho
        length = dialogue.page_length()
        before = int(dialogue.shown)
        speed = data["speed"]
        dialogue.shown = min(length, dialogue.shown + speed * dt) if speed > 0.0 else length
        now = logic.getFrameTime()
        if data["sound"] and int(dialogue.shown) > before and now - dialogue.last_sound > 0.06:
            dialogue.last_sound = now
            self.play_sound(data["sound"], 0.6)
        if not advance:
            return
        if dialogue.shown < length:
            dialogue.shown = length
        elif dialogue.page + 1 < len(dialogue.pages):
            dialogue.page += 1
            dialogue.shown = 0.0
            self.fire(dialogue, "On Page", None)
        else:
            dialogue.done = True
            self.hide_text_object(dialogue, False)
            obj = self.obj_for(data)
            if data.get("source") == "PROPERTY" and obj is not None:
                obj[data["property"]] = ""
            self.fire(dialogue, "On Finish", None)

    def hide_text_object(self, dialogue, hidden):
        """Source = Text Object: o texto vai para a tela e o objeto 3D some."""
        if dialogue.data.get("source") != "TEXT_OBJECT" or not dialogue.data.get("object"):
            return
        obj = self.obj_for(dialogue.data)
        if obj is not None:
            obj.visible = not hidden

    def back_pressed(self):
        keyboard = logic.keyboard.inputs
        keys = [events.PAUSEKEY]
        if logic.getExitKey() != events.ESCKEY:
            keys.append(events.ESCKEY)
        return any(keyboard[k].activated for k in keys)

    def update_button(self, button, screen, inside, just_pressed, just_released):
        if inside:
            self.fire(button, "On Over", screen)
            if just_pressed:
                button.pressed = True
                self.fire(button, "On Press", screen)
        if just_released and button.pressed:
            button.pressed = False
            self.fire(button, "On Release", screen)
            if inside:
                self.fire(button, "On Click", screen)

    def update_control(self, control, screen, inside, just_pressed, just_released, px):
        data = control.data
        if control.kind == "TOGGLE":
            if inside and just_pressed:
                obj = self.obj_for(data)
                if obj is not None:
                    obj[data["property"]] = not obj.get(data["property"], False)
                    self.fire(control, "On Change", screen)
            return
        # Slider: arrasta enquanto o botão do mouse estiver apertado.
        if inside and just_pressed and self.focus is None:
            self.dragging = control
        if just_released and self.dragging is control:
            self.dragging = None
        if self.dragging is control:
            x, _, w, h = screen.place(data, Range.render.getWindowWidth(),
                                      Range.render.getWindowHeight())
            # O puxador anda dentro do trilho (meia bola de cada lado).
            knob = h * 0.8
            frac = (px - x - knob * 0.5) / max(1e-6, w - knob)
            self.set_slider(control, screen, frac)

    def set_slider(self, control, screen, frac):
        data = control.data
        obj = self.obj_for(data)
        if obj is None:
            return
        frac = max(0.0, min(1.0, frac))
        value = data["min"] + (data["max"] - data["min"]) * frac
        current = obj.get(data["property"])
        if isinstance(current, int) and not isinstance(current, bool):
            value = int(round(value))
        if current != value:
            obj[data["property"]] = value
            self.fire(control, "On Change", screen)

    def navigate(self, screen):
        """Teclado e controle: move o foco e devolve (apertou, soltou)."""
        if not self.owner.get("ui_nav", True):
            return False, False  # menu só de mouse: setas/controle ficam para o jogo
        keyboard = logic.keyboard.inputs
        step = 0
        side = 0
        if keyboard[events.UPARROWKEY].activated:
            step = -1
        elif keyboard[events.DOWNARROWKEY].activated:
            step = 1
        if keyboard[events.LEFTARROWKEY].activated:
            side = -1
        elif keyboard[events.RIGHTARROWKEY].activated:
            side = 1
        confirm = (events.RETKEY, events.PADENTER, events.SPACEKEY)
        press = any(keyboard[k].activated for k in confirm)
        release = any(keyboard[k].released for k in confirm)

        joy = next((j for j in logic.joysticks if j is not None), None)
        if joy is not None:
            axes = joy.axisValues
            stick = 0
            if len(axes) > 1:
                stick = -1 if axes[1] < -0.5 else (1 if axes[1] > 0.5 else 0)
            if stick and stick != self.last_stick:
                step = stick
            sx = 0
            if axes:
                sx = -1 if axes[0] < -0.5 else (1 if axes[0] > 0.5 else 0)
            if sx and not self.last_stick and not stick:
                side = sx
            self.last_stick = stick or sx
            pressed_now = 0 in joy.activeButtons
            press = press or (pressed_now and not getattr(self, "_joy_a", False))
            release = release or (not pressed_now and getattr(self, "_joy_a", False))
            self._joy_a = pressed_now

        items = [e for e in screen.focusables if e.enabled(self.owner)]
        if self.focus is not None and self.focus not in items:
            self.focus = None
        if step and items:
            if self.focus not in items:
                self.focus = items[0] if step > 0 else items[-1]
            else:
                self.focus = items[(items.index(self.focus) + step) % len(items)]
        if side and isinstance(self.focus, Control) and self.focus.kind == "SLIDER":
            data = self.focus.data
            obj = self.obj_for(data)
            if obj is not None:
                span = data["max"] - data["min"]
                frac = range_ui_draw.bar_fraction(data, {data["property"]: obj.get(data["property"], 0)})
                self.set_slider(self.focus, screen, frac + side * 0.05 if span else 0.0)
        if self.focus is None:
            return False, False
        return press, release

    def fire(self, element, event, screen):
        sound = None
        if screen is None:
            pass  # Dialogue Box: sem som padrão da tela
        elif event == "On Enter":
            sound = screen.sounds.get("hover")
        elif event in ("On Click", "On Change"):
            sound = screen.sounds.get("click")
        if sound:
            self.play_sound(sound, 1.0)
        for action, value in element.data.get("events", {}).get(event, ()):
            if action == "PRINT":
                data = element.data
                print("[UI] %s: %s" % (data.get("name") or data.get("text") or data.get("kind"), value))
            elif action == "MESSAGE":
                logic.sendMessage(value)
            elif action == "SCREEN":
                self.show(value)
            elif action == "SCENE":
                self.scene.replace(value)
            elif action == "QUIT":
                logic.endGame()
            elif action == "SOUND":
                self.play_sound(*value)
            elif action == "SET_PROP":
                self.set_property(*value)
            elif action == "ADD_PROP":
                self.add_property(*value)
            elif action == "TOGGLE_PROP":
                self.owner[value] = not self.owner.get(value, False)
            elif action == "DIALOGUE":
                name, prop, text = value
                obj = self.scene.objects.get(name) if name else self.owner
                if obj is not None:
                    obj[prop] = text
                    # Mesma fala de novo: o texto não muda, então a caixa que mostra
                    # este objeto recomeça aqui.
                    for screen in list(self.screens.values()) + list(self.huds):
                        for dialogue in screen.dialogues:
                            if self.obj_for(dialogue.data) is obj:
                                dialogue.reset()
            elif action == "PYTHON":
                self.run_python(value)
            elif action == "MIC_ON":
                from Range import audio
                _start_microphone()

    def set_property(self, name, text):
        """Converte o texto para o tipo atual da propriedade (bool/int/float)."""
        current = self.owner.get(name)
        if isinstance(current, bool):
            value = text.strip().lower() in ("1", "true", "yes", "on")
        elif isinstance(current, (int, float)):
            try:
                value = type(current)(float(text))
            except ValueError:
                print("[UI] invalid value for %s: %r" % (name, text))
                return
        else:
            value = text
        self.owner[name] = value

    def add_property(self, name, text):
        try:
            delta = float(text)
        except ValueError:
            print("[UI] invalid value for %s: %r" % (name, text))
            return
        current = self.owner.get(name, 0)
        if isinstance(current, bool):
            self.owner[name] = (current + delta) != 0  # bool continua bool
        elif isinstance(current, int):
            self.owner[name] = type(current)(current + delta)
        else:
            self.owner[name] = current + delta

    def run_python(self, path):
        import importlib
        module_name, _, func_name = path.rpartition(".")
        try:
            func = getattr(importlib.import_module(module_name), func_name)
        except (ImportError, AttributeError, ValueError) as exc:
            print("[UI] Run Python: %r not found (%s)" % (path, exc))
            return
        func(self)

    def apply_audio(self):
        """Toggle com Audio=Sound e Slider com Audio=Volume mandam no volume
        geral do jogo (todos os sons, não só os da UI)."""
        if not self.audio_controls:
            return
        volume = 1.0
        for data in self.audio_controls:
            obj = self.obj_for(data)
            value = obj.get(data["property"]) if obj is not None else None
            if value is None:
                continue
            if data["audio"] == "SOUND":
                volume *= 1.0 if value else 0.0
            else:
                span = data["max"] - data["min"]
                volume *= max(0.0, (value - data["min"]) / span) if span else 1.0
        if volume != self.master_volume:
            import aud
            aud.Device().volume = volume
            self.master_volume = volume

    def play_sound(self, path, volume):
        import aud
        sound = self.sounds.get(path)
        if sound is None:
            try:
                sound = aud.Sound.file(logic.expandPath(path))
            except Exception as exc:
                print("[UI] sound did not load: %r (%s)" % (path, exc))
                return
            # Guarda decodificado: cliques seguidos não releem o arquivo.
            sound = self.sounds[path] = sound.cache()
        aud.Device().play(sound).volume = volume

    # -- desenho -------------------------------------------------------------

    def widget_values(self, data):
        if data.get("source") == "PITCH":
            # Tuner: a nota do microfone, sem script.
            from Range import audio
            if not getattr(self, "_mic_started", False):
                self._mic_started = True
                _start_microphone()
            note, cents, _midi = audio.microphoneNote(data["a4"])
            return {"note": note, "cents": cents}
        if data.get("source") == "MIC":
            # Microphone Meter: o nível da voz no lugar da propriedade.
            from Range import audio
            if not getattr(self, "_mic_started", False):
                self._mic_started = True
                _start_microphone()
            return {data["property"]: audio.microphoneLevel()}
        obj = self.obj_for(data)
        if obj is None:
            return {}
        values = {prop: obj[prop] for prop in obj.getPropertyNames()}
        # Velocidade do objeto em km/h, sem script: Object = carro e o
        # velocímetro (prop "velocidade") já anda. Prop de mesmo nome ganha.
        speed = self.speed_of(obj)
        values.setdefault("speed", speed)
        if obj is not self.owner:
            values.setdefault("velocidade", speed)
        return values

    def speed_of(self, obj):
        """km/h pelo quanto o objeto andou desde a última medida: vale para
        física, Motion (loc/dLoc), parent e pulo.  Medido no máximo uma vez
        por frame lógico e suavizado para não tremer."""
        frame = logic.getFrameTime()
        last = self.speeds.get(id(obj))
        pos = obj.worldPosition.copy()
        if last is None:
            self.speeds[id(obj)] = [frame, pos, 0.0]
            return 0.0
        dt = frame - last[0]
        if dt > 0.0:
            raw = (pos - last[1]).length / dt * 3.6
            last[2] += (raw - last[2]) * min(1.0, dt * 10.0)
            last[0], last[1] = frame, pos
        return last[2]

    def texture(self, path):
        """Textura GL da imagem (carregada uma vez com Range.texture)."""
        if path in self.textures:
            return self.textures[path]
        import bgl
        bindcode = 0
        try:
            source = Range.texture.ImageFFmpeg(logic.expandPath(path))
            pixels = source.image
            w, h = source.size
            ids = bgl.Buffer(bgl.GL_INT, 1)
            bgl.glGenTextures(1, ids)
            bindcode = ids[0]
            bgl.glBindTexture(bgl.GL_TEXTURE_2D, bindcode)
            bgl.glTexParameteri(bgl.GL_TEXTURE_2D, bgl.GL_TEXTURE_MIN_FILTER, bgl.GL_LINEAR)
            bgl.glTexParameteri(bgl.GL_TEXTURE_2D, bgl.GL_TEXTURE_MAG_FILTER, bgl.GL_LINEAR)
            bgl.glTexImage2D(bgl.GL_TEXTURE_2D, 0, bgl.GL_RGBA, w, h, 0,
                             bgl.GL_RGBA, bgl.GL_UNSIGNED_BYTE, pixels)
            bgl.glBindTexture(bgl.GL_TEXTURE_2D, 0)
        except Exception as exc:
            print("[UI] image did not load: %r (%s)" % (path, exc))
        self.textures[path] = bindcode
        return bindcode

    def minimap_markers(self, data):
        """[(x, y, yaw, é_jogador, cor ou None)]: o Object do nó é o jogador;
        os outros vêm da propriedade/prefixo e podem ter `minimap_color`.  A busca na cena só se refaz quando o
        número de objetos muda ou algum da lista some (respawn no mesmo
        frame mantém a contagem)."""
        player = self.scene.objects.get(data["object"]) if data["object"] else None
        objects = self.scene.objects
        cache = self.minimap_objects.get(id(data))
        if cache is None or cache[0] != len(objects) or any(o.invalid for o in cache[1]):
            prop, prefix = data["marker_prop"], data["marker_prefix"]
            found = [o for o in objects if not o.invalid and
                     ((prop and prop in o) or (prefix and o.name.startswith(prefix)))]
            cache = self.minimap_objects[id(data)] = [len(objects), found]
        markers = []
        for obj in cache[1]:
            if obj is player:
                continue
            p = obj.worldPosition
            markers.append((p.x, p.y, 0.0, False, _hex_color(obj.get("minimap_color"))))
        if player is not None and not player.invalid:
            p = player.worldPosition
            # Pela frente (Y local) e não pelo Euler: carro inclinado não distorce.
            fx, fy = player.worldOrientation.col[1].xy
            markers.append((p.x, p.y, math.atan2(fy, fx) - math.pi * 0.5, True, None))
        return markers

    def hud_area(self, screen):
        """(esquerda, baixo, largura, altura) do viewport da câmera do HUD, ou
        None para a janela inteira."""
        if not screen.camera:
            return None
        cam = self.scene.objects.get(screen.camera)
        if cam is None or not getattr(cam, "useViewport", False):
            return None
        left, bottom, right, top = cam.viewport
        if right <= left or top <= bottom:
            return None
        return left, bottom, right - left, top - bottom

    def draw_widget(self, bgl, blf, screen, data, width, height):
        x, y, w, h = screen.place(data, width, height)
        if data.get("backdrop"):
            x, y, w, h = 0, 0, width, height
        kind = data["kind"]
        bindcode = self.texture(data["path"]) if kind in ("IMAGE", "MINIMAP", "PANEL") and data.get("path") else 0
        markers = self.minimap_markers(data) if kind == "MINIMAP" else None
        if data.get("key"):
            data = dict(data, format=_translated(data["key"], data["format"]))
        range_ui_draw.draw_widget(bgl, blf, data, self.widget_values(data),
                                  x, y, w, h, bindcode=bindcode, markers=markers)

    def draw_dialogue(self, bgl, blf, screen, dialogue, width, height):
        data = dialogue.data
        x, y, w, h = screen.place(data, width, height)
        speaker = range_ui_draw.format_label(data["speaker"], self.widget_values(data)) \
            if data["speaker"] else ""
        key = (dialogue.text, speaker, int(w), int(h))
        if key != dialogue.layout_key:
            dialogue.pages = range_ui_draw.dialogue_pages(blf, data, dialogue.text, speaker, w, h)
            dialogue.layout_key = key
            dialogue.page = min(dialogue.page, len(dialogue.pages) - 1)
        complete = dialogue.shown >= dialogue.page_length()
        blink = complete and (time.perf_counter() * 2.0) % 2.0 < 1.4
        range_ui_draw.draw_dialogue(bgl, blf, data, speaker, dialogue.pages[dialogue.page],
                                    int(dialogue.shown), x, y, w, h, blink)

    def draw_screen(self, bgl, blf, screen, width, height, dt, animate, alpha=1.0, origin=(0, 0)):
        if animate:
            screen.since += dt
            if screen.depth > 0.0:
                # Mouse medido dentro da área da tela (o viewport da câmera no split screen).
                mx, my = logic.mouse.position
                u = (mx * Range.render.getWindowWidth() - origin[0]) / width
                v = ((1.0 - my) * Range.render.getWindowHeight() - origin[1]) / height
                target = tuple(max(-1.0, min(1.0, c * 2.0 - 1.0)) for c in (u, v))
                k = min(1.0, dt * 8.0)
                screen.shift = tuple(s + (t - s) * k for s, t in zip(screen.shift, target))
        range_ui_draw.set_alpha(alpha)  # a tela anterior pode ter parado no meio da entrada
        for item in screen.items:
            if screen.enter:
                data = item.data if isinstance(item, (Element, Dialogue)) else item
                range_ui_draw.set_alpha(alpha * screen.entered(data))
            if isinstance(item, Button):
                data = item.data
                x, y, w, h = screen.place(data, width, height)
                if animate:
                    item.animate(dt, self.owner)
                image = data["style"].get("image")
                range_ui_draw.draw_button(bgl, blf, data["style"], _translated(data.get("key"), data["text"]),
                                          x, y, w, h, item.state(self.owner), item.color, item.scale,
                                          bindcode=self.texture(image) if image else 0)
            elif isinstance(item, Control):
                data = item.data
                x, y, w, h = screen.place(data, width, height)
                range_ui_draw.draw_widget(bgl, blf, data, self.widget_values(data), x, y, w, h,
                                          hover=item.hover or self.dragging is item)
            elif isinstance(item, Dialogue):
                if item.visible:
                    self.draw_dialogue(bgl, blf, screen, item, width, height)
            else:
                self.draw_widget(bgl, blf, screen, item, width, height)

    def draw(self):
        hud = self.huds if self.owner.get("ui_hud", True) else []
        screen = self.screen
        if screen is None and self.leaving is None and not hud:
            return
        import bgl
        import blf
        now = time.perf_counter()
        dt = 0.0 if self.last_draw is None else min(0.1, now - self.last_draw)
        self.last_draw = now
        width = Range.render.getWindowWidth()
        height = Range.render.getWindowHeight()
        # O render deixa iluminação/shader ligados; sem isso as cores do
        # desenho imediato saem escurecidas.
        # Na Web a emulação de GL faz o glPushAttrib consultando todo o estado
        # (~44 ms por frame no celular): lá só o que a UI mexe é guardado.
        if WEB:
            saved = [(cap, bgl.glIsEnabled(cap)) for cap in _WEB_CAPS(bgl)]
        else:
            bgl.glPushAttrib(bgl.GL_ALL_ATTRIB_BITS)
        bgl.glUseProgram(0)
        bgl.glDisable(bgl.GL_LIGHTING)
        bgl.glDisable(bgl.GL_TEXTURE_2D)
        bgl.glDisable(bgl.GL_CULL_FACE)
        bgl.glMatrixMode(bgl.GL_PROJECTION)
        bgl.glPushMatrix()
        bgl.glLoadIdentity()
        bgl.glOrtho(0, width, 0, height, -1, 1)
        bgl.glMatrixMode(bgl.GL_MODELVIEW)
        bgl.glPushMatrix()
        bgl.glLoadIdentity()
        bgl.glDisable(bgl.GL_DEPTH_TEST)
        range_ui_draw.set_alpha(1.0)
        for hud_screen in hud:
            area = self.hud_area(hud_screen)
            # draw_screen: os botões e controles do HUD (Pause, A/B...) também.
            if area is None:
                self.draw_screen(bgl, blf, hud_screen, width, height, dt, True)
                continue
            # Split screen: o HUD vive dentro do viewport da sua câmera.
            left, bottom, w, h = area
            bgl.glEnable(bgl.GL_SCISSOR_TEST)
            bgl.glScissor(left, bottom, w, h)
            bgl.glPushMatrix()
            bgl.glTranslatef(left, bottom, 0.0)
            self.draw_screen(bgl, blf, hud_screen, w, h, dt, True, origin=(left, bottom))
            bgl.glPopMatrix()
            bgl.glDisable(bgl.GL_SCISSOR_TEST)
        if self.leaving is not None:
            self.leave_alpha -= dt / self.leaving.fade
            if self.leave_alpha <= 0.0:
                self.leaving = None
            else:
                range_ui_draw.set_alpha(self.leave_alpha)
                self.draw_screen(bgl, blf, self.leaving, width, height, dt, False, self.leave_alpha)
        if screen is not None:
            if self.alpha < 1.0:
                self.alpha = min(1.0, self.alpha + dt / screen.fade) if screen.fade > 0.0 else 1.0
            range_ui_draw.set_alpha(self.alpha)
            self.draw_screen(bgl, blf, screen, width, height, dt, True, self.alpha)
        range_ui_draw.set_alpha(1.0)
        bgl.glEnable(bgl.GL_DEPTH_TEST)
        bgl.glMatrixMode(bgl.GL_PROJECTION)
        bgl.glPopMatrix()
        bgl.glMatrixMode(bgl.GL_MODELVIEW)
        bgl.glPopMatrix()
        if WEB:
            for cap, on in saved:
                (bgl.glEnable if on else bgl.glDisable)(cap)
            bgl.glLineWidth(1.0)
        else:
            bgl.glPopAttrib()


WEB = sys.platform == "emscripten"


def _WEB_CAPS(bgl):
    return (bgl.GL_LIGHTING, bgl.GL_TEXTURE_2D, bgl.GL_CULL_FACE, bgl.GL_DEPTH_TEST,
            bgl.GL_BLEND, bgl.GL_SCISSOR_TEST)


# -- API para scripts ---------------------------------------------------------

def get():
    """UIRuntime ativo (ou None antes do primeiro pulso)."""
    # Donos de cenas que já acabaram ficam inválidos: descarta.
    _instances[:] = [ui for ui in _instances if not ui.owner.invalid]
    return _instances[0] if _instances else None


def show(name):
    """Mostra a tela pelo nome; show("") esconde o menu."""
    ui = get()
    if ui is not None:
        ui.show(name)


def hide():
    show("")


def set_hud(visible):
    ui = get()
    if ui is not None:
        ui.owner["ui_hud"] = bool(visible)


def main(cont):
    owner = cont.owner
    ui = owner.get("_ui_tree")
    if ui is None:
        try:
            import ui_tree_data
        except ImportError as exc:
            # A engine também levanta ImportError quando o texto existe mas não
            # compila: separa os dois casos para a mensagem não enganar.
            import bpy
            if "ui_tree_data.py" in bpy.data.texts:
                print("[UI] text ui_tree_data.py exists but failed to load (%s); "
                      "see the error above and use Bake UI again" % exc)
            else:
                print("[UI] text ui_tree_data.py not found; use Bake UI in the editor")
            owner["_ui_tree"] = False
            return
        ui = owner["_ui_tree"] = UIRuntime(ui_tree_data.DATA, owner)
    if ui:
        ui.update()
