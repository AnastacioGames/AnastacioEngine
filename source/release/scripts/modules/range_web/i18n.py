# Tradução em tempo de exibição para os módulos puros (testáveis sem o motor).
# Dentro do editor usa o catálogo registrado em translations.py; fora dele devolve o texto original.

try:
    from bpy.app.translations import pgettext_iface as _bpy_gettext
except ImportError:
    def _bpy_gettext(msgid):
        return msgid

# Idioma forçado: a janela Export to Web tem botões PT/EN/ES próprios, então enquanto ela roda
# um operador ou desenha, as mensagens saem no idioma dela e não no do editor.
_forcado = None


class forcar_idioma:
    """with forcar_idioma(funcao_de_traducao): ... (None não força nada)."""

    def __init__(self, funcao):
        self.funcao = funcao

    def __enter__(self):
        global _forcado
        self.antes = _forcado
        _forcado = self.funcao
        return self

    def __exit__(self, *erro):
        global _forcado
        _forcado = self.antes
        return False


def _(msgid):
    if _forcado is not None and msgid:
        return _forcado(msgid)
    return _bpy_gettext(msgid)


class Msg(str):
    """Mensagem de regra: o valor é o texto em inglês (JSON, testes); guarda molde e argumentos
    para `tr` traduzir na exibição, já que o catálogo só casa o molde, não o texto formatado."""

    def __new__(cls, template, *args):
        self = str.__new__(cls, template % args if args else template)
        self.template = template
        self.args = args
        return self


def tr(text):
    """Texto de exibição de uma mensagem; argumentos que também são Msg são traduzidos."""
    if not isinstance(text, Msg):
        # Texto fixo (dica de correção) casa direto no catálogo; o resto volta como veio.
        return _(text) if isinstance(text, str) and text else text
    template = _(text.template)
    if not text.args:
        return template
    try:
        return template % tuple(tr(a) if isinstance(a, Msg) else a for a in text.args)
    except (TypeError, ValueError):
        return str(text)
