# Catálogo pt_BR do perfil Web. As chaves são os textos em inglês do código; o inglês é o idioma-fonte.
# Registrado em bl_ui.register(); só tem efeito com o editor compilado com WITH_INTERNATIONAL.

_PT_BR = {
    # Propriedades
    "Version of the Web profile settings": "Versão das configurações do perfil Web",
    "Check Web compatibility": "Verificar compatibilidade Web",
    "Shows Web compatibility warnings while editing. Web export always validates, regardless of this option":
        "Mostra avisos de compatibilidade Web durante a edição. "
        "A exportação Web sempre valida, independentemente desta opção",
    "Web runtime used in the package; availability is checked on export":
        "Runtime Web usado no pacote; a disponibilidade é verificada na exportação",
    "Entry scene": "Cena de entrada",
    "Initial scene of the Web package; empty uses the current scene":
        "Cena inicial do pacote Web; vazio usa a cena atual",
    "Preflight after export": "Pré-voo após exportar",
    "After exporting, opens the package in a windowless Chrome/Edge (about 15 s) "
    "and adds the problems seen in the browser to the report":
        "Depois de exportar, abre o pacote num Chrome/Edge sem janela (cerca de 15 s) "
        "e junta ao relatório os problemas vistos no navegador",
    "Open after export": "Abrir após exportar",
    "After exporting, starts a local server and opens the game in the default browser":
        "Depois de exportar, sobe um servidor local e abre o jogo no navegador padrão",
    "Keep debug overlays": "Manter overlays de depuração",
    "Keeps the framerate/profile and debug properties overlays in the exported game "
        "as saved in the scene. Off: the published game never shows them":
        "Mantém no jogo exportado os overlays de framerate/profile e de propriedades de depuração como estão na cena. Desligado: o jogo publicado nunca os mostra",
    "Destination": "Destino",
    "Output directory of the Web package": "Diretório de saída do pacote Web",

    # Operadores (nomes e dicas)
    "Validate Web": "Validar Web",
    "Analyzes the file's scenes, controllers, scripts and assets against the Web profile":
        "Analisa cenas, controllers, scripts e assets do arquivo contra o perfil Web",
    "Export Web": "Exportar Web",
    "Validates again and generates the Web package; errors block it and the previous export is preserved":
        "Valida de novo e gera o pacote Web; erros bloqueiam e o export anterior é preservado",
    "Test package in browser": "Testar pacote no navegador",
    "Opens the exported package in a windowless Chrome/Edge and adds what the browser saw to the report (about 15 s)":
        "Abre o pacote exportado num Chrome/Edge sem janela e junta ao relatório o que o navegador viu (cerca de 15 s)",
    "Open in browser": "Abrir no navegador",
    "Starts a local server with the exported package and opens the game in the default browser":
        "Sobe um servidor local com o pacote exportado e abre o jogo no navegador padrão",
    "Stop server": "Parar servidor",
    "Stops the local server of the Web package": "Para o servidor local do pacote Web",
    "Import Web preflight": "Importar pré-voo Web",
    "Reads the preflight report (JSON) of the package in the browser and adds the results to the report":
        "Lê o relatório de pré-voo (JSON) do pacote no navegador e junta os resultados ao relatório",
    "Locate": "Localizar",
    "Selects the origin of the result (scene and object)": "Seleciona a origem do resultado (cena e objeto)",

    # Textos do painel
    "Desktop preview (P key) is not a Web test.": "Prévia desktop (tecla P) não é Teste Web.",
    "Serving at %s": "Servindo em %s",
    "No check has been run.": "Nenhuma verificação executada.",
    "Result of the last validation; revalidate after editing.":
        "Resultado da última validação; revalide após editar.",
    "... and %d more result(s).": "... e mais %d resultado(s).",
    "Chrome or Edge not found for the automatic test.": "Chrome ou Edge não encontrado para o teste automático.",

    # Mensagens (relatórios e status)
    "Serving at %s (click Play on the page).": "Servindo em %s (clique em Jogar na página).",
    "Could not start the local server: %s": "Não foi possível iniciar o servidor local: %s",
    "Preflight not run: %s": "Pré-voo não executado: %s",
    "Preflight: %d problem(s).": "Pré-voo: %d problema(s).",
    "Preflight found no problems.": "Pré-voo sem problemas.",
    "Save the file before exporting: the package uses the saved .range.":
        "Salve o arquivo antes de exportar: o pacote usa o .range salvo.",
    "Export from a development tree with tools/web/package-web.py.":
        "Exporte a partir de uma árvore de desenvolvimento com tools/web/package-web.py.",
    "Web runtime unavailable; see WEB-PKG-001 in the report.":
        "Runtime Web indisponível; veja WEB-PKG-001 no relatório.",
    "%s Fix and validate again.": "%s Corrija e valide novamente.",
    "Export failed; the previous one was preserved: %s": "Export falhou; o anterior foi preservado: %s",
    "Choose a folder for the Web package, not the drive root: %s": "Escolha uma pasta para o pacote Web, não a raiz da unidade: %s",
    "The Web package folder cannot contain the project: %s": "A pasta do pacote Web não pode conter o projeto: %s",
    "The folder is not empty and is not a previous Web export: %s": "A pasta não está vazia e não é um export Web anterior: %s",
    "Web package generated at %s": "Pacote Web gerado em %s",
    "Local server stopped.": "Servidor local parado.",
    "Stale result; validate again.": "Resultado desatualizado; valide novamente.",
    "Origin outside the scenes (spawn pool object).": "Origem fora das cenas (objeto do pool de spawn).",
    "Package not found at %s. Click Export Web first.": "Pacote não encontrado em %s. Clique em Exportar Web primeiro.",
    "The package is older than the saved .range. Click Export Web first.":
        "O pacote está desatualizado em relação ao .range salvo. Clique em Exportar Web primeiro.",
    "Could not open the browser: %s": "Não foi possível abrir o navegador: %s",
    "The browser did not send the report within %d s.": "O navegador não enviou o relatório em %d s.",
    "Unreadable preflight report.": "Relatório de pré-voo ilegível.",
    "the packager produced no files": "o empacotador não gerou arquivos",
    "%d error(s), %d warning(s)": "%d erro(s), %d aviso(s)",
    "No incompatibility detected (%d warning(s))": "Nenhuma incompatibilidade detectada (%d aviso(s))",
    "No incompatibility detected": "Nenhuma incompatibilidade detectada",
    # Controle na tela (A1)
    "Touch controls": "Controle na tela",
    "On-screen controls shown on touch screens (phones, tablets and the Android app)": "Controles desenhados na tela em telas de toque (celulares, tablets e o app Android)",
    "No on-screen controls; taps reach the game as mouse clicks": "Sem controles na tela; toques chegam ao jogo como cliques do mouse",
    "Stick + 2 buttons": "Stick + 2 botões",
    "Left stick and A/B buttons, as gamepad 0": "Stick esquerdo e botões A/B, como gamepad 0",
    "D-pad + 4 buttons": "D-pad + 4 botões",
    "D-pad and A/B/X/Y buttons, as gamepad 0": "D-pad e botões A/B/X/Y, como gamepad 0",
    "Two sticks": "Dois sticks",
    "Left and right sticks, as gamepad 0": "Sticks esquerdo e direito, como gamepad 0",
    "Stick as WASD + Space": "Stick como WASD + Espaço",
    "For games that read the keyboard: the stick presses W/A/S/D and the button presses Space": "Para jogos que leem o teclado: o stick aperta W/A/S/D e o botão aperta Espaço",
    "D-pad as arrows + Space/Enter": "D-pad como setas + Espaço/Enter",
    "For games that read the keyboard: the d-pad presses the arrow keys and the buttons press Space and Enter": "Para jogos que leem o teclado: o d-pad aperta as setas e os botões apertam Espaço e Enter",
    "First person (WASD + look)": "Primeira pessoa (WASD + olhar)",
    "For first-person games that read the keyboard and mouse: the left stick presses W/A/S/D, the right stick moves the mouse to look around and the buttons press Space and the left mouse button": "Para jogos em primeira pessoa que leem teclado e mouse: o stick esquerdo aperta W/A/S/D, o direito move o mouse para olhar em volta e os botões apertam Espaço e o botão esquerdo do mouse",
    "Racing (steer + pedals)": "Corrida (direção + pedais)",
    "For racing games that read gamepad 0: steering on the left stick, pedals on the triggers, A/B/X/Y, Start and RB. A button lets the player switch between stick, arrows and tilting the device": "Para jogos de corrida que leem o gamepad 0: direção no stick esquerdo, pedais nos gatilhos, A/B/X/Y, Start e RB. Um botão deixa o jogador trocar entre stick, setas e inclinar o aparelho",
    "Stick mode": "Modo do stick",
    "Where the on-screen stick appears": "Onde o stick da tela aparece",
    "Where the finger touches": "Onde o dedo toca",
    "The stick appears under the finger, anywhere on its half of the screen": "O stick nasce embaixo do dedo, em qualquer ponto da metade dele na tela",
    "In the corner": "No canto",
    "The stick stays in the corner": "O stick fica no canto",
    "Shown only on touch screens; test on a PC with ?touch=1 in the address.": "Só aparece em telas de toque; no PC, teste com ?touch=1 no endereço.",
}

# Nomes de operadores Python usam o contexto "Operator"; o resto usa o padrão "*".
_CONTEXTS = ("*", "Operator")

from . import translations_android, translations_c, translations_catalog, translations_features, translations_gaps, translations_addons, translations_interior, translations_labels, translations_more, translations_particles, translations_perf, translations_recent, translations_rules, translations_sequencer, translations_tools, translations_ui
from .translations_es_ru import ES as _ES, RU as _RU

# Textos de UI da Range/UPBGE fora do catálogo do Blender (gerados; ver translations_ui.py).
_PT_BR.update(translations_ui.PT_BR)
_ES.update(translations_ui.ES)
_RU.update(translations_ui.RU)
# Entradas traduzidas nos .po do Blender, mas ausentes do MO distribuído neste build.
_PT_BR.update(translations_catalog.PT_BR)
_ES.update(translations_catalog.ES)
# Painel e mensagens do export Android.
_PT_BR.update(translations_android.PT_BR)
_ES.update(translations_android.ES)
_RU.update(translations_android.RU)
# Mensagens das regras Web (resultados do painel).
_PT_BR.update(translations_rules.PT_BR)
_ES.update(translations_rules.ES)
_RU.update(translations_rules.RU)
# Textos fixos dos layouts Python e do C fora do RNA (scans estaticos); os dicionarios acima vencem.
for _table, _labels in ((_PT_BR, translations_labels.PT_BR), (_ES, translations_labels.ES),
                        (_RU, translations_labels.RU), (_PT_BR, translations_c.PT_BR),
                        (_ES, translations_c.ES), (_RU, translations_c.RU),
                        (_PT_BR, translations_more.PT_BR), (_ES, translations_more.ES),
                        (_RU, translations_more.RU), (_PT_BR, translations_perf.PT_BR),
                        (_ES, translations_perf.ES), (_RU, translations_perf.RU),
                        (_PT_BR, translations_tools.PT_BR), (_ES, translations_tools.ES),
                        (_RU, translations_tools.RU), (_PT_BR, translations_features.PT_BR),
                        (_ES, translations_features.ES), (_RU, translations_features.RU),
                        (_PT_BR, translations_sequencer.PT_BR), (_ES, translations_sequencer.ES),
                        (_RU, translations_sequencer.RU), (_PT_BR, translations_recent.PT_BR), (_ES, translations_recent.ES),
                        (_RU, translations_recent.RU), (_PT_BR, translations_interior.PT_BR),
                        (_ES, translations_interior.ES), (_RU, translations_interior.RU),
                        (_PT_BR, translations_particles.PT_BR), (_ES, translations_particles.ES),
                        (_RU, translations_particles.RU), (_PT_BR, translations_gaps.PT_BR),
                        (_ES, translations_gaps.ES), (_RU, translations_gaps.RU),
                        (_PT_BR, translations_addons.PT_BR), (_ES, translations_addons.ES), (_RU, translations_addons.RU)):
    for _msgid, _msgstr in _labels.items():
        _table.setdefault(_msgid, _msgstr)

translations_dict = {
    lang: {(ctx, msgid): msgstr for msgid, msgstr in table.items() for ctx in _CONTEXTS}
    for lang, table in (("pt_BR", _PT_BR), ("es", _ES), ("ru_RU", _RU))
}
# "Play" do jogo (barra da 3D View): contexto proprio, porque o "Play" do catalogo e o de animacao.
for _lang, _play in (("pt_BR", "Jogar"), ("es", "Jugar"), ("ru_RU", "Играть")):
    translations_dict[_lang][("Game", "Play")] = _play
# Modificadores novos do Sequencer: o C busca o nome no contexto "Sequence".
for _lang, _table in (("pt_BR", _PT_BR), ("es", _ES), ("ru_RU", _RU)):
    for _name in ("Green Screen", "Pixelate"):
        translations_dict[_lang][("Sequence", _name)] = _table[_name]
# pt_PT partilha o mesmo texto (o catálogo do Blender também oferece os dois).
translations_dict["pt_PT"] = translations_dict["pt_BR"]

_DOMAIN = "range_web"


def register():
    import bpy
    try:
        bpy.app.translations.register(_DOMAIN, translations_dict)
    except ValueError:
        # Já registrado (recarga dos scripts): refaz para pegar edições.
        bpy.app.translations.unregister(_DOMAIN)
        bpy.app.translations.register(_DOMAIN, translations_dict)


def unregister():
    import bpy
    bpy.app.translations.unregister(_DOMAIN)
