"""Export to Desktop sem janela, pelo mesmo caminho da janela do editor (testar-recursos.sh).

AnastacioEngine -b <projeto>/data/jogo.range --python-exit-code 1 --python este.py
"""
import subprocess

import bpy

import range_export_desktop as janela

comandos, ambiente, projeto = janela._preparar(bpy.context)
for etapa, comando in comandos:
    print("==", etapa, comando, flush=True)
    subprocess.run(comando, cwd=projeto, env=ambiente, check=True)
