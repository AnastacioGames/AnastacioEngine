# ##### BEGIN GPL LICENSE BLOCK #####
#
#  This program is free software; you can redistribute it and/or
#  modify it under the terms of the GNU General Public License
#  as published by the Free Software Foundation; either version 2
#  of the License, or (at your option) any later version.
#
#  This program is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#  GNU General Public License for more details.
#
#  You should have received a copy of the GNU General Public License
#  along with this program; if not, write to the Free Software Foundation,
#  Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
#
# ##### END GPL LICENSE BLOCK #####

# <pep8 compliant>
"""Conteudo dos paineis do Video Properties dentro de um box."""


class _BoxedPanel:
    """O painel visto pelo desenho: igual a ele, mas com o layout trocado pelo box."""

    def __init__(self, panel):
        self._panel = panel
        self.layout = panel.layout.box()

    def __getattr__(self, name):
        return getattr(self._panel, name)


def boxed(draw):
    """Embrulha o `draw` de um painel. Serve tambem para desenhos compartilhados com o Sequencer."""
    def draw_boxed(self, context):
        draw(_BoxedPanel(self), context)
    return draw_boxed


classes = ()
