"""Export to Android: a janela passo a passo do export Android (mesmo visual do Export to Web).

    1 App -> 2 Build -> 3 Assinatura -> 4 Ferramentas -> 5 Instalar

É só outro desenho do painel Android (bl_ui/properties_android.py): as mesmas propriedades de
scene.range_android (mais touch_layout, de scene.range_web, e a senha do WindowManager) e os mesmos
operadores scene.range_android_*.  O que cada passo mostra está em range_web/android_catalog.py.
Os textos seguem o idioma do editor (nomes das propriedades + range_web/translations_recent.py).

Cada área clicável é (retângulo, ação, valor); nas ações "prop" e "op" o valor começa com o nome da
propriedade ou do operador, e é por isso que o teste do catálogo sabe o que foi desenhado.
A geração do APK roda numa thread do próprio operador; a janela só mostra o andamento.

Como na janela do Export to Desktop, o Build vira três telas no lugar do passo: Gerando (barra e etapas),
Erro (Copiar log / Tentar de novo) e Pronto (Abrir pasta / Instalar no celular).  `estado["fase"]` guarda qual.
"""
import os

import bgl
import bpy
from bpy.props import StringProperty
from bpy.types import Operator

import range_export_desktop as rd
import range_export_web as rw
import range_tutorials as rt
import range_tutorials_janela as rj
from range_web import android_catalog as catalog

_ = rw._  # texto no idioma escolhido nos botões PT/EN/ES

VERMELHO = rw.VERMELHO
PASSOS = {"app": "App", "build": "Build", "signing": "Signing", "tools": "Tools", "install": "Install"}

estado = {}  # vazio = fechada
_ferramentas = {}  # cache do que o passo Ferramentas encontrou: (jdk, sdk) -> texto


def _pa():
    from bl_ui import properties_android
    return properties_android


def _dono(prop):
    """Onde mora a propriedade: a maioria é de scene.range_android."""
    if prop in catalog.EXTERNAL_PROPERTIES:
        return bpy.context.window_manager if prop == "range_android_password" else bpy.context.scene.range_web
    return bpy.context.scene.range_android


def _valor(prop):
    return getattr(_dono(prop), prop)


def _nome(prop):
    return _(_dono(prop).bl_rna.properties[prop].name)


def _itens(prop):
    return [(item.identifier, _(item.name), _(item.description))
            for item in _dono(prop).bl_rna.properties[prop].enum_items]


def _mensagem():
    """(erro?, texto) do último aviso do painel; ou None."""
    ultimo = _pa()._last_message
    return None if ultimo is None else (ultimo[0] == 'ERROR', ultimo[1])


def _ocupado():
    return _pa()._job


# ---------------------------------------------------------------- peças

def _escolhas(tela, x0, y, x1, prop, itens, colunas, tam=13):
    """Botões lado a lado, um por valor do enum; devolve o y abaixo."""
    e = tela.e
    atual = _valor(prop)
    vao = 8 * e
    largura = (x1 - x0 - vao * (colunas - 1)) / colunas
    for i, (valor, rotulo, _dica) in enumerate(itens):
        x = x0 + (i % colunas) * (largura + vao)
        topo = y - (i // colunas) * 38 * e
        r = (x, topo - 32 * e, x + largura, topo)
        if valor == atual:
            rj._ret(*r, cor=rj.DOURADO, raio=7 * e)
            cor = rj.ESCURO
        else:
            rj._ret(*r, cor=rj.BORDA if tela.sobre(r) else rj.LATERAL, raio=7 * e)
            cor = rj.TEXTO
        texto = rj._cortar(rotulo, largura - 12 * e, tam)
        rj._txt((r[0] + r[2] - rj._largura(texto, tam)) / 2, r[1] + 11 * e, texto, cor, tam)
        tela.alvos.append((r, "prop", (prop, valor)))
    return y - ((len(itens) + colunas - 1) // colunas) * 38 * e


def _marcar(tela, x, y, prop):
    tela.caixa_marcar(x, y, _nome(prop), _valor(prop), "prop", (prop, not _valor(prop)))


def _campo(tela, x0, y, x1, prop, dica=""):
    """Campo de texto (senha vira bolinhas); devolve o y abaixo."""
    e = tela.e
    rw._rotulo(x0, y - 12 * e, _nome(prop))
    r = (x0, y - 50 * e, x1, y - 20 * e)
    foco = estado.get("foco") == prop
    rj._moldura(*r, cor=rj.DOURADO if foco else (rj.TEXTO_3 if tela.sobre(r) else rj.BORDA), raio=6 * e,
                espessura=(2 if foco else 1) * e)
    texto = _valor(prop)
    mostrado = "*" * len(texto) if prop == "range_android_password" else texto
    visivel = mostrado
    while visivel and rj._largura(visivel, 14) > x1 - x0 - 24 * e:
        visivel = visivel[1:]
    rj._txt(r[0] + 10 * e, r[1] + 10 * e, visivel or ("" if foco else dica), rj.TEXTO if visivel else rj.TEXTO_3, 14)
    if foco:
        corte = len(visivel) - (len(texto) - min(estado.get("cursor", 0), len(texto)))
        cx = r[0] + 10 * e + rj._largura(visivel[:max(0, corte)], 14)
        rj._ret(cx, r[1] + 7 * e, cx + max(1.0, 1.5 * e), r[3] - 7 * e, rj.TEXTO)
    tela.alvos.append((r, "foco", prop))
    return r[1] - 16 * e


def _caminho(tela, x0, y, x1, prop, vazio, tirar=False):
    """Linha com o caminho atual e os botões de escolher (e tirar)."""
    e = tela.e
    rw._rotulo(x0, y - 12 * e, _nome(prop))
    r = (x0, y - 50 * e, x1, y - 20 * e)
    valor = _valor(prop)
    botoes = 104 * e + (86 * e if tirar and valor else 0)
    rj._ret(r[0], r[1], r[2] - botoes - 8 * e, r[3], rj.LATERAL, raio=6 * e)
    rj._txt(r[0] + 10 * e, r[1] + 10 * e, rj._cortar(valor or vazio, r[2] - botoes - r[0] - 28 * e, 13),
            rj.TEXTO if valor else rj.TEXTO_3, 13)
    tela.botao((r[2] - botoes, r[1], r[2] - botoes + 104 * e, r[3]), _("Choose..."), "escolher", prop)
    if tirar and valor:
        tela.botao((r[2] - 78 * e, r[1], r[2], r[3]), _("Remove"), "prop", (prop, ""))
    return r[1] - 16 * e


def _op(tela, r, nome, rotulo, primario=False, ativo=True):
    tela.botao(r, rotulo, "op", (nome,), primario=primario, ativo=ativo)


def _aviso(tela, x, y, largura, linhas=3):
    """Mensagem do último comando (verde ou vermelha); devolve o y abaixo."""
    msg = _mensagem()
    if msg:
        y = rw._nota(tela, x, y, msg[1], largura, cor=VERMELHO if msg[0] else rj.VERDE, linhas=linhas)
    return y


def _previa_app(tela, r):
    """Como o app aparece no celular: o ícone e o nome, sobre o fundo escuro da tela inicial."""
    e = tela.e
    pa = _pa()
    rj._ret(*r, cor=(0.10, 0.11, 0.14), raio=8 * e)
    cx = (r[0] + r[2]) / 2
    lado = 54 * e
    quadro = (cx - lado / 2, r[3] - 14 * e - lado, cx + lado / 2, r[3] - 14 * e)
    config = _valor("icon")
    try:
        imagem = bpy.path.abspath(config) if config else ""
        usar = bool(imagem) and os.path.isfile(imagem)
    except (ValueError, OSError):
        usar = False
    if usar:
        caixa = bgl.Buffer(bgl.GL_INT, 4)
        bgl.glGetIntegerv(bgl.GL_SCISSOR_BOX, caixa)
        ligado = bgl.glIsEnabled(bgl.GL_SCISSOR_TEST)
        try:
            rj._recortar(*quadro)
            rj._imagem(*quadro, caminho=imagem, cobrir=True)
        finally:
            bgl.glScissor(*list(caixa))
            (bgl.glEnable if ligado else bgl.glDisable)(bgl.GL_SCISSOR_TEST)
    else:
        rj._ret(*quadro, cor=(0.18, 0.19, 0.23), raio=13 * e)
        rj._icone_cubo(cx, (quadro[1] + quadro[3]) / 2, 17 * e, rj.DOURADO)
    nome = _valor("app_name") or os.path.splitext(os.path.basename(bpy.data.filepath))[0] or _("Your game")
    nome = rj._cortar(nome, r[2] - r[0] - 24 * e, 14)
    rj._txt(cx - rj._largura(nome, 14) / 2, quadro[1] - 20 * e, nome, (0.95, 0.95, 0.95), 14)
    versao = "v%s (%s)" % (_valor("version_name"), _valor("version_code"))
    rj._txt(cx - rj._largura(versao, 11) / 2, r[1] + 8 * e, versao, (0.60, 0.62, 0.66), 11)


# ---------------------------------------------------------------- passos

def _passo_app(tela, x0, y0, x1, y1):
    e = tela.e
    rw._titulo(tela, x0, y1, _("Your app on the phone"))
    topo = y1 - 32 * e
    divisoria = x0 + (x1 - x0) * 0.56
    # Esquerda: nome, identificador e versão.
    ix0, y, ix1 = rw._cartao(tela, (x0, y0, divisoria - 6 * e, topo), _("App"), "celular")
    y = _campo(tela, ix0, y, ix1, "application_id", "com.yourstudio.yourgame")
    y = _campo(tela, ix0, y, ix1, "app_name", _("Name of the Game box"))
    y = _campo(tela, ix0, y, ix1, "version_name", "1.0")
    rw._rotulo(ix0, y - 12 * e, _nome("version_code"))
    r = (ix0, y - 50 * e, ix1, y - 20 * e)
    codigo = _valor("version_code")
    rj._ret(*r, cor=rj.LATERAL, raio=6 * e)
    texto = str(codigo)
    rj._txt((r[0] + r[2] - rj._largura(texto, 14)) / 2, r[1] + 10 * e, texto, rj.TEXTO, 14)
    tela.botao((r[0], r[1], r[0] + 36 * e, r[3]), "-", "prop", ("version_code", max(1, codigo - 1)))
    tela.botao((r[2] - 36 * e, r[1], r[2], r[3]), "+", "prop", ("version_code", min(2100000000, codigo + 1)))
    rw._nota(tela, ix0, r[1] - 12 * e, _("Do not change the App ID after publishing"), ix1 - ix0, linhas=1)

    # Direita: prévia no celular, ícone e orientação.
    d0 = divisoria + 6 * e
    previa = (d0, topo - 124 * e, x1, topo)
    rj._ret(*previa, cor=rj.BORDA, raio=9 * e)
    _previa_app(tela, (previa[0] + e, previa[1] + e, previa[2] - e, previa[3] - e))
    ix0, y, ix1 = rw._cartao(tela, (d0, y0, x1, previa[1] - 10 * e), _("Appearance"), "imagem")
    y = _caminho(tela, ix0, y, ix1, "icon", _("Icon of the Game box"), tirar=True)
    rw._rotulo(ix0, y - 12 * e, _nome("orientation"))
    _escolhas(tela, ix0, y - 22 * e, ix1, "orientation", _itens("orientation"), 3)


def _passo_build(tela, x0, y0, x1, y1):
    e = tela.e
    meio = x0 + (x1 - x0) * 0.5
    rw._titulo(tela, x0, y1, _("How is it built?"))
    topo = y1 - 32 * e
    alto = 118 * e
    ix0, y, ix1 = rw._cartao(tela, (x0, topo - alto, meio - 6 * e, topo), _nome("build_type"), "ajustes")
    _escolhas(tela, ix0, y, ix1, "build_type", _itens("build_type"), 1)
    ix0, y, ix1 = rw._cartao(tela, (meio + 6 * e, topo - alto, x1, topo), _("Package"), "pasta")
    _caminho(tela, ix0, y, ix1, "output_directory", "//android/")
    ix0, y, ix1 = rw._cartao(tela, (x0, y0, x1, topo - alto - 10 * e), _nome("touch_layout"), "controle")
    itens = _itens("touch_layout")
    meio_c = ix0 + (ix1 - ix0) * 0.66
    _escolhas(tela, ix0, y, meio_c - 8 * e, "touch_layout", itens, 3, tam=11)
    # Direita: o celular com os controles do layout escolhido (o mesmo desenho do Export to Web).
    web = bpy.context.scene.range_web
    previa = (meio_c + 8 * e, y - 104 * e, ix1, y)
    rw._previa_toque(tela, previa, web.touch_layout, web.touch_stick == 'DYNAMIC')
    rw._nota(tela, previa[0], previa[1] - 12 * e,
             next((d for v, _r, d in itens if v == _valor("touch_layout")), ""), ix1 - previa[0], linhas=2)


def _passo_signing(tela, x0, y0, x1, y1):
    e = tela.e
    meio = x0 + (x1 - x0) * 0.5
    rw._titulo(tela, x0, y1, _("Sign the release"))
    topo = y1 - 32 * e
    if _valor("build_type") != 'RELEASE':
        ix0, y, ix1 = rw._cartao(tela, (x0, topo - 150 * e, x1, topo), _("Signing"), "check")
        y = rw._nota(tela, ix0, y - 12 * e,
                     _("Debug builds are signed automatically; a signing key is only needed for Release."),
                     ix1 - ix0, linhas=3)
        tela.botao((ix0, y - 44 * e, ix0 + 260 * e, y - 10 * e), _("Release (players)"), "prop",
                   ("build_type", 'RELEASE'))
        return
    ix0, y, ix1 = rw._cartao(tela, (x0, y0, meio - 6 * e, topo), _("Release Signing"), "check")
    y = _caminho(tela, ix0, y, ix1, "keystore", _("No key yet"))
    y = _campo(tela, ix0, y, ix1, "key_alias", "upload")
    _campo(tela, ix0, y, ix1, "range_android_password", _("Password of the key"))
    dx0, y, dx1 = rw._cartao(tela, (meio + 6 * e, y0, x1, topo))
    _marcar(tela, dx0, y - 8 * e, "aab")
    _op(tela, (dx0, y - 62 * e, dx1, y - 26 * e), "range_android_create_key", _("Create key"))
    y2 = rw._nota(tela, dx0, y - 82 * e,
                  _("Keep the key and the password with a backup: updates need the same key."), dx1 - dx0, linhas=3)
    _aviso(tela, dx0, y2 - 6 * e, dx1 - dx0)


def _achado(jdk, sdk):
    """O que o editor acha para JDK e SDK (guardado, porque achar varre pastas)."""
    chave = (jdk, sdk)
    if chave not in _ferramentas:
        from range_web import android
        from range_web.i18n import tr
        try:
            _pa()._toolchain(bpy.context)
            _ferramentas[chave] = (False, _("JDK and Android SDK found."))
        except android.AndroidError as erro:
            _ferramentas[chave] = (True, tr(erro.args[0]))
        except Exception as erro:  # varredura de pastas não pode derrubar o desenho
            _ferramentas[chave] = (True, str(erro))
    return _ferramentas[chave]


def _passo_tools(tela, x0, y0, x1, y1):
    e = tela.e
    rw._titulo(tela, x0, y1, _("Tools to build the app"))
    topo = y1 - 32 * e
    ix0, y, ix1 = rw._cartao(tela, (x0, topo - 214 * e, x1, topo), _("Tools"), "ajustes")
    y = _caminho(tela, ix0, y, ix1, "jdk_directory", _("Automatic"))
    y = _caminho(tela, ix0, y, ix1, "sdk_directory", _("Automatic"))
    rw._nota(tela, ix0, y - 6 * e, _("Only if not found automatically (Android Studio)"), ix1 - ix0)
    falhou, texto = _achado(_valor("jdk_directory"), _valor("sdk_directory"))
    r = (x0, topo - 306 * e, x1, topo - 224 * e)
    ix0, y, ix1 = rw._cartao(tela, r)
    cy = (r[1] + r[3]) / 2
    if falhou:
        rw._disco(ix0 + 20 * e, cy, 20 * e, VERMELHO, 0.18)
        rj._txt(ix0 + 20 * e - rj._largura("!", 20) / 2, cy - 8 * e, "!", VERMELHO, 20)
    else:
        rw._selo(tela, ix0 + 20 * e, cy, "check", 20 * e, cor=rj.VERDE)
    rw._nota(tela, ix0 + 54 * e, cy - 3 * e, texto, ix1 - ix0 - 54 * e, cor=VERMELHO if falhou else rj.VERDE,
             linhas=3)


ETAPAS = (("web", "Prepare the Web package"), ("projeto", "Assemble the Android project"),
          ("gradle", "Build with Gradle"), ("apk", "Generate the APK"))


def _etapas(job, fase):
    """{etapa: 'feito' | 'andando' | 'erro'} do Build, lido das linhas que android.build_apk escreve."""
    linhas = job.lines if job is not None else []
    vistas = [any(l.startswith(prefixo) for l in linhas) for prefixo in ("Projeto Android montado", "APK:")]
    ordem = ["web"] + [n for n, _r in ETAPAS[1:]]
    feitas = 1 if job is not None else 0  # com o trabalho em andamento o pacote Web já está pronto
    if vistas[0]:
        feitas = 2
    if vistas[1] or fase == "pronto":
        feitas = len(ordem)
    resultado = {}
    for i, nome in enumerate(ordem):
        if i < feitas:
            resultado[nome] = "feito"
        elif i == feitas:
            resultado[nome] = "erro" if fase == "erro" else "andando"
    return resultado


def _passo_do_problema():
    """Passo onde está o que impede o build (mesmas checagens e ordem de scene.range_android_build), ou None."""
    from range_web import android
    if not bpy.data.filepath:
        return None  # sem passo próprio: a mensagem fica na tela Instalar
    config = _pa()._config(bpy.context)
    if android.config_problems(dict(config, buildType="debug")):
        return "app"  # tudo que não é assinatura
    if config["buildType"] == "release" and android.keystore_problems(config):
        return "signing"
    try:
        _pa()._toolchain(bpy.context)
    except android.AndroidError:
        return "tools"
    except Exception:
        return "tools"
    if config["buildType"] == "release":
        import os
        senha = bpy.context.window_manager.range_android_password or os.environ.get(android.PASSWORD_ENV, "")
        if android.password_problem(senha):
            return "signing"
    return None


def _bloqueio():
    if not bpy.data.filepath:
        return _("Save the file before exporting: the package uses the saved .range.")
    return None


def _passo_install(tela, x0, y0, x1, y1):
    e = tela.e
    pa = _pa()
    rw._titulo(tela, x0, y1, _("Build and install on your phone"))
    why = _bloqueio()
    trabalho = _ocupado()
    ultimo = pa._last_build(bpy.context)
    topo = y1 - 32 * e
    meio = x0 + (x1 - x0) * 0.52
    # Resumo do que vai sair.
    ix0, y, ix1 = rw._cartao(tela, (x0, topo - 164 * e, meio - 6 * e, topo), _("Summary"), "cubo")
    tipos = dict((v, n) for v, n, _d in _itens("build_type"))
    layouts = dict((v, n) for v, n, _d in _itens("touch_layout"))
    for rotulo, valor in ((_nome("app_name"), _valor("app_name") or _("Name of the Game box")),
                          (_nome("application_id"), _valor("application_id") or "-"),
                          (_nome("version_name"), "%s (%s)" % (_valor("version_name"), _valor("version_code"))),
                          (_nome("build_type"), tipos.get(_valor("build_type"), "")),
                          (_nome("touch_layout"), layouts.get(_valor("touch_layout"), "")),
                          (_nome("output_directory"), _valor("output_directory"))):
        y = rw._linha_info(tela, ix0, y, ix1, rotulo, valor)
    # Ações.
    d0 = meio + 6 * e
    _op(tela, (d0, topo - 44 * e, x1, topo), "range_android_build", _("Build APK"),
        primario=True, ativo=not why and trabalho is None)
    _op(tela, (d0, topo - 98 * e, x1, topo - 54 * e), "range_android_install", _("Install on phone"),
        ativo=trabalho is None and ultimo is not None)
    ya = topo - 114 * e
    if why:
        rw._nota(tela, d0, ya, why, x1 - d0, cor=VERMELHO, linhas=3)
        tela.botao((d0, topo - 164 * e, d0 + 180 * e, topo - 130 * e), _("Save the file..."), "salvar_como")
    elif trabalho is not None:
        rj._txt(d0, ya - 4 * e, _(trabalho.label) + "...", rj.DOURADO, 15)
        if trabalho.lines:
            rj._txt(d0, ya - 28 * e, rj._cortar(trabalho.lines[-1], x1 - d0, 12), rj.TEXTO_3, 12)
    elif _mensagem():
        _aviso(tela, d0, ya, x1 - d0, linhas=4)
    elif ultimo is None:
        rw._nota(tela, d0, ya, _("No APK in the destination yet."), x1 - d0)
    base = y0 + 8 * e
    rw._nota(tela, x0, base + 60 * e,
             _("Uses the package from the Web panel; exports it again if it is outdated."), x1 - x0)
    tela.botao((x1 - 170 * e, base, x1, base + 34 * e), _("Open folder"), "pasta",
               ativo=os.path.isdir(pa._output_dir(bpy.context)))


def _rodape(tela, x0, y0, x1, y1, esquerda=(), principal=None):
    """Botões do rodapé das telas do Build: `esquerda` = [(rótulo, ação, valor)], `principal` = (rótulo, ação, valor)."""
    e = tela.e
    cy = (y0 + y1) / 2
    x = x0 + 32 * e
    for rotulo, acao, valor in esquerda:
        largura = max(120 * e, rj._largura(rotulo, 14) + 40 * e)
        tela.botao((x, cy - 20 * e, x + largura, cy + 20 * e), rotulo, acao, valor)
        x += largura + 12 * e
    if principal:
        rotulo, acao, valor = principal
        largura = max(160 * e, rj._largura(rotulo, 14) + 48 * e)
        tela.botao((x1 - 32 * e - largura, cy - 22 * e, x1 - 32 * e, cy + 22 * e), rotulo, acao, valor,
                   primario=True)


def _tela_gerando(tela, x0, y0, x1, y1, fx0, fy0, fx1, fy1):
    e = tela.e
    fase = estado.get("fase")
    job = estado.get("job")
    erro = fase == "erro"
    rw._titulo(tela, x0, y1, _("The build stopped") if erro else _("Building the app..."))
    etapas = _etapas(job, fase)
    feitas = sum(1 for n, _r in ETAPAS if etapas.get(n) == "feito")
    by = y1 - 48 * e
    rj._ret(x0, by, x1, by + 8 * e, rj.BORDA, raio=4 * e)
    if feitas:
        rj._ret(x0, by, x0 + (x1 - x0) * feitas / len(ETAPAS), by + 8 * e, rj.DOURADO if erro else rj.VERDE,
                raio=4 * e)
    y = by - 40 * e
    for nome, rotulo in ETAPAS:
        situacao = etapas.get(nome)
        cx, cy = x0 + 12 * e, y + 6 * e
        if situacao == "feito":
            rj._ret(cx - 11 * e, cy - 11 * e, cx + 11 * e, cy + 11 * e, rj.VERDE, raio=11 * e)
            rd._visto(cx, cy, 5 * e, rj.ESCURO)
        elif situacao == "andando":
            rj._ret(cx - 11 * e, cy - 11 * e, cx + 11 * e, cy + 11 * e, rj.DOURADO, raio=11 * e)
            rj._ret(cx - 4 * e, cy - 4 * e, cx + 4 * e, cy + 4 * e, rj.ESCURO, raio=4 * e)
        elif situacao == "erro":
            rj._ret(cx - 11 * e, cy - 11 * e, cx + 11 * e, cy + 11 * e, VERMELHO, raio=11 * e)
            rj._icone_x(cx, cy, 4 * e, (1, 1, 1))
        else:
            rj._ret(cx - 11 * e, cy - 11 * e, cx + 11 * e, cy + 11 * e, rj.BORDA, raio=11 * e)
        cor = rj.TEXTO if situacao in ("andando", "erro") else (rj.TEXTO_2 if situacao == "feito" else rj.TEXTO_3)
        rj._txt(x0 + 36 * e, y, _(rotulo), cor, 15)
        y -= 38 * e
    y -= 8 * e
    if erro:
        msg = _mensagem()
        cabem = max(1, int((y - y0) // (20 * e)))
        for linha in rd._linhas(msg[1] if msg else "", x1 - x0, 13, cabem):
            rj._txt(x0, y, linha, VERMELHO, 13)
            y -= 20 * e
        if estado.get("copiado"):
            rj._txt(x0, y - 4 * e, _("Log copied."), rj.TEXTO_3, 12)
        _rodape(tela, fx0, fy0, fx1, fy1, [(_("Previous"), "tela", "install"), (_("Copy log"), "copiar_log", None)],
                (_("Try again"), "construir", None))
    else:
        ultima = next((l for l in reversed(job.lines) if l.strip()), "") if job is not None else ""
        rj._txt(x0, y, rj._cortar(ultima, x1 - x0, 12), rj.TEXTO_3, 12)


def _tela_pronto(tela, x0, y0, x1, y1, fx0, fy0, fx1, fy1):
    e = tela.e
    pa = _pa()
    rj._ret(x0, y1 - 28 * e, x0 + 28 * e, y1, rj.VERDE, raio=14 * e)
    rd._visto(x0 + 14 * e, y1 - 14 * e, 7 * e, rj.ESCURO)
    rj._txt(x0 + 40 * e, y1 - 20 * e, _("Your app is ready!"), rj.TEXTO, 20)
    y = y1 - 64 * e
    for linha in rj._quebrar(_("Install it on the phone with the button below, or copy the file to the phone. It is in:"),
                              x1 - x0, 14):
        rj._txt(x0, y, linha, rj.TEXTO_2, 14)
        y -= 22 * e
    y -= 6 * e
    ultimo = pa._last_build(bpy.context)
    caminho = ultimo[0] if ultimo else pa._output_dir(bpy.context)
    rj._ret(x0, y - 18 * e, x1, y + 14 * e, rj.PAINEL, raio=6 * e)
    rj._txt(x0 + 12 * e, y - 7 * e, rj._cortar(os.path.normpath(caminho), x1 - x0 - 24 * e, 14), rj.TEXTO, 14)
    y -= 48 * e
    if ultimo and os.path.isfile(ultimo[0]):
        rj._txt(x0, y, "%.1f MiB  -  %s" % (os.path.getsize(ultimo[0]) / (1 << 20), ultimo[1]), rj.TEXTO_2, 13)
        y -= 30 * e
    tela.botao((x0, y - 40 * e, x0 + 180 * e, y), _("Open folder"), "pasta", ativo=os.path.isdir(pa._output_dir(bpy.context)))
    tela.botao((x0 + 192 * e, y - 40 * e, x0 + 412 * e, y), _("Install on phone"), "instalar",
               ativo=ultimo is not None, primario=True)
    _rodape(tela, fx0, fy0, fx1, fy1, [(_("Build again"), "tela", "install")], (_("Close"), "fechar", None))


TELAS = {"gerando": _tela_gerando, "erro": _tela_gerando, "pronto": _tela_pronto}


DESENHOS = {"app": _passo_app, "build": _passo_build, "signing": _passo_signing,
            "tools": _passo_tools, "install": _passo_install}


# ---------------------------------------------------------------- moldura

def _desenhar():
    if not estado or bpy.context.window.as_pointer() != estado["janela"]:
        return
    caixa = bgl.Buffer(bgl.GL_INT, 4)
    bgl.glGetIntegerv(bgl.GL_SCISSOR_BOX, caixa)
    ligado = bgl.glIsEnabled(bgl.GL_SCISSOR_TEST)
    escala = rt._escala
    try:
        bgl.glEnable(bgl.GL_BLEND)
        # Janela pequena ou DPI alto: encolhe tudo junto (860x600 + margem), senão os botões saem da moldura.
        win = bpy.context.window
        fator = min(escala(), (win.width - 40) / 860, (win.height - 40) / 600)
        rt._escala = lambda: fator
        _desenhar_tudo()
    finally:
        rt._escala = escala
        bgl.glScissor(*list(caixa))
        (bgl.glEnable if ligado else bgl.glDisable)(bgl.GL_SCISSOR_TEST)
        bgl.glDisable(bgl.GL_BLEND)
        bgl.glLineWidth(1.0)


def _desenhar_tudo():
    win = bpy.context.window
    tela = rd._Tela()
    tela.mouse = estado.get("mouse", (-1, -1))
    e = tela.e
    larg, alt = min(860 * e, win.width - 40 * e), min(600 * e, win.height - 40 * e)
    x0, y0 = int((win.width - larg) / 2), int((win.height - alt) / 2)
    x1, y1 = x0 + larg, y0 + alt
    rj._ret(x0 - 1, y0 - 1, x1 + 1, y1 + 1, rj.BORDA, raio=11 * e)
    rj._ret(x0, y0, x1, y1, rj.FUNDO, raio=10 * e)

    topo = 92 * e
    m1 = y1 - topo
    rj._ret(x0, m1, x1, y1, rj.PAINEL, raio=10 * e)
    rj._ret(x0, m1, x1, m1 + 12 * e, rj.PAINEL)
    rj._ret(x0, m1, x1, m1 + 1, rj.BORDA)
    cy = m1 + topo / 2
    if not rj._imagem(x0 + 24 * e, cy - 28 * e, x0 + 80 * e, cy + 28 * e):
        rj._icone_cubo(x0 + 52 * e, cy, 20 * e, rj.DOURADO)
    rj._txt(x0 + 96 * e, cy + 4 * e, _("Export to Android"), rj.TEXTO, 24)
    rj._txt(x0 + 96 * e, cy - 20 * e,
            rj._cortar(_("Turn your file into an app you can install on a phone."), larg - 340 * e, 13),
            rj.TEXTO_2, 13)
    ocupado = estado.get("ocupado")
    fechar = (x1 - 64 * e, cy - 20 * e, x1 - 24 * e, cy + 20 * e)
    if tela.sobre(fechar):
        rj._ret(*fechar, cor=rj.BORDA, raio=8 * e)
    rj._icone_x((fechar[0] + fechar[2]) / 2, cy, 7 * e, rj.TEXTO if tela.sobre(fechar) else rj.TEXTO_2)
    tela.alvos.append((fechar, "fechar", None))
    rw._botoes_idioma(tela, fechar, cy)

    # Passos: clicáveis, em qualquer ordem; os anteriores ao atual ficam verdes com o visto, como no Desktop.
    fase = estado.get("fase")
    atual = estado["passo"]
    indice = catalog.STEPS.index(atual)
    faixa = 56 * e
    s1 = m1 - faixa
    largura_passo = (larg - 64 * e) / len(catalog.STEPS)
    for i, passo in enumerate(catalog.STEPS):
        r = (x0 + 32 * e + i * largura_passo, s1 + 10 * e, x0 + 32 * e + (i + 1) * largura_passo, m1 - 10 * e)
        feito = i < indice or fase == "pronto"
        sendo = i == indice and fase != "pronto"
        if not sendo and tela.sobre(r):
            rj._ret(*r, cor=rj.LATERAL, raio=8 * e)
        cx, ccy = r[0] + 20 * e, (r[1] + r[3]) / 2
        rj._ret(cx - 13 * e, ccy - 13 * e, cx + 13 * e, ccy + 13 * e,
                rj.VERDE if feito else (rj.DOURADO if sendo else rj.BORDA), raio=13 * e)
        if feito:
            rd._visto(cx, ccy, 6 * e, rj.ESCURO)
        else:
            numero = str(i + 1)
            rj._txt(cx - rj._largura(numero, 13) / 2, ccy - 5 * e, numero, rj.ESCURO if sendo else rj.TEXTO_2, 13)
        nome = rj._cortar(_(PASSOS[passo]), largura_passo - 46 * e, 13)
        rj._txt(cx + 21 * e, ccy - 5 * e, nome, rj.TEXTO if sendo else rj.TEXTO_2, 13)
        tela.alvos.append((r, "passo", passo))
    rj._ret(x0, s1, x1, s1 + 1, rj.BORDA)

    rodape = 68 * e
    f1 = y0 + rodape
    rj._ret(x0, y0, x1, f1, rj.LATERAL, raio=10 * e)
    rj._ret(x0, f1 - 12 * e, x1, f1, rj.LATERAL)
    rj._ret(x0, f1 - 1, x1, f1, rj.BORDA)

    if ocupado and not fase:
        fase = "gerando"  # pacote Web sendo preparado: o editor trava até o Gradle começar
    if fase:
        TELAS[fase](tela, x0 + 48 * e, f1 + 16 * e, x1 - 48 * e, s1 - 32 * e, x0, y0, x1, f1)
        estado["alvos"] = tela.alvos
        return
    DESENHOS[atual](tela, x0 + 40 * e, f1 + 10 * e, x1 - 40 * e, s1 - 20 * e)
    if estado.get("aviso_passo") and atual != "install":
        rw._nota(tela, x0 + 40 * e, f1 + 56 * e, estado["aviso_passo"], larg - 80 * e, cor=VERMELHO, linhas=2)

    cy = (y0 + f1) / 2
    if indice:
        tela.botao((x0 + 32 * e, cy - 19 * e, x0 + 152 * e, cy + 19 * e), _("Previous"), "passo",
                   catalog.STEPS[indice - 1])
    direita = (x1 - 192 * e, cy - 20 * e, x1 - 32 * e, cy + 20 * e)
    if indice + 1 < len(catalog.STEPS):
        tela.botao(direita, _("Next"), "passo", catalog.STEPS[indice + 1], primario=atual != "install")
    else:
        tela.botao(direita, _("Close"), "fechar")
    estado["alvos"] = tela.alvos


# ---------------------------------------------------------------- ações

def _focar(prop):
    estado["foco"] = prop
    estado["cursor"] = len(_valor(prop)) if prop else 0


def _tecla(context, event):
    """Edita o campo com foco; True se a tecla foi usada."""
    prop = estado.get("foco")
    if not prop or event.value != 'PRESS':
        return False
    dono = _dono(prop)
    texto = getattr(dono, prop)
    c = min(estado.get("cursor", 0), len(texto))
    tipo = event.type
    if tipo in ('RET', 'NUMPAD_ENTER', 'TAB', 'ESC'):
        _focar(None)
        return True
    novo = texto
    if tipo == 'BACK_SPACE':
        novo, c = texto[:max(0, c - 1)] + texto[c:], max(0, c - 1)
    elif tipo == 'DEL':
        novo = texto[:c] + texto[c + 1:]
    elif tipo == 'LEFT_ARROW':
        c = max(0, c - 1)
    elif tipo == 'RIGHT_ARROW':
        c = min(len(texto), c + 1)
    elif tipo == 'HOME':
        c = 0
    elif tipo == 'END':
        c = len(texto)
    elif tipo == 'V' and (event.ctrl or event.oskey):
        colar = context.window_manager.clipboard.replace("\r", " ").replace("\n", " ")
        novo, c = texto[:c] + colar + texto[c:], c + len(colar)
    elif tipo == 'A' and (event.ctrl or event.oskey):
        novo, c = "", 0
    elif event.unicode and event.unicode.isprintable() and not event.ctrl and not event.alt:
        novo, c = texto[:c] + event.unicode + texto[c:], c + len(event.unicode)
    else:
        return False
    if novo != texto:
        setattr(dono, prop, novo)
    estado["cursor"] = c
    return True


def _chamar(nome):
    """Roda scene.<nome>; a mensagem fica em properties_android._last_message, que a janela mostra."""
    pa = _pa()
    pa._last_message = None
    try:
        getattr(bpy.ops.scene, nome)()
    except RuntimeError as erro:
        pa._last_message = ('ERROR', str(erro))
        return False
    return True


def _fechar():
    if not estado:
        return
    if estado.get("timer") is not None:
        bpy.context.window_manager.event_timer_remove(estado["timer"])
    bpy.types.WindowManager.draw_handler_remove(estado["handle"])
    estado.clear()
    rt._redesenhar()


class WM_OT_export_to_android(Operator):
    """Export the game as an Android app, step by step"""
    bl_idname = "wm.export_to_android"
    bl_label = "Export to Android"

    step: StringProperty(default="app", options={'HIDDEN', 'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        return not bpy.app.background and hasattr(context.scene, "range_android")

    def invoke(self, context, event):
        _fechar()
        rj._aplicar_tema()
        self.chave = object()
        estado.update(chave=self.chave, janela=context.window.as_pointer(),
                      passo=self.step if self.step in catalog.STEPS else "app", alvos=[], foco=None, fase=None,
                      job=None,
                      mouse=(event.mouse_x, event.mouse_y), ticks=0,
                      timer=context.window_manager.event_timer_add(0.1, context.window),
                      handle=bpy.types.WindowManager.draw_handler_add(_desenhar, ()))
        context.window_manager.modal_handler_add(self)
        rt._redesenhar()
        return {'RUNNING_MODAL'}

    def cancel(self, context):
        _fechar()

    def modal(self, context, event):
        if estado.get("chave") is not self.chave:
            return {'CANCELLED'}
        if event.type == 'TIMER':
            self.tique()
            return {'PASS_THROUGH'}
        estado["mouse"] = (event.mouse_x, event.mouse_y)
        if estado.get("ocupado"):
            return {'RUNNING_MODAL'}
        if _tecla(context, event):
            rt._redesenhar()
            return {'RUNNING_MODAL'}
        if event.type == 'ESC' and event.value == 'PRESS':
            _fechar()
            return {'CANCELLED'}
        if event.type == 'LEFTMOUSE' and event.value == 'PRESS':
            for r, acao, valor in estado.get("alvos", []):
                if rj._dentro(r, event.mouse_x, event.mouse_y):
                    resultado = self.clicar(context, acao, valor)
                    rt._redesenhar()
                    return resultado
            _focar(None)
        rt._redesenhar()
        return {'RUNNING_MODAL'}  # janela modal: o editor por baixo não recebe nada

    def tique(self):
        ocupado = estado.get("ocupado")
        if ocupado:
            # Espera dois redesenhos para o aviso aparecer: preparar o pacote Web trava o editor.
            ocupado["espera"] -= 1
            if not ocupado["espera"]:
                _chamar(ocupado["op"])
                estado["ocupado"] = None
                estado["job"] = _ocupado()
                msg = _mensagem()
                if estado["job"] is not None:
                    estado["fase"] = "gerando"
                elif msg and msg[0]:
                    # Nem começou: leva ao passo que tem o problema, com a mensagem ali. Sem passo próprio
                    # (arquivo sem salvar), fica na tela Instalar, que já mostra a mensagem.
                    passo = _passo_do_problema()
                    if passo:
                        estado.update(passo=passo, aviso_passo=msg[1])
                    estado["fase"] = None
            rt._redesenhar()
            return
        estado["ticks"] += 1
        if estado.get("fase") == "gerando" and _ocupado() is None:
            msg = _mensagem()
            if not (msg and msg[0]) and _pa()._last_build(bpy.context) is None:
                _pa()._last_message = ('ERROR', _("The APK was not generated; see the log."))
                msg = _mensagem()
            estado["fase"] = "erro" if msg and msg[0] else "pronto"
            if estado["fase"] == "pronto":
                estado["passo"] = "install"
        if _ocupado() is not None or estado.get("fase"):
            rt._redesenhar()  # andamento do Gradle / adb

    def clicar(self, context, acao, valor):
        if estado.get("fase") == "gerando" and acao != "fechar":
            return {'RUNNING_MODAL'}  # o build segue; só fechar a janela vale até ele terminar
        if acao != "foco":
            _focar(None)
        if acao == "fechar":
            _fechar()
            return {'CANCELLED'}
        if acao == "foco":
            _focar(valor)
        elif acao == "idioma":
            rt._escolher_idioma(valor)
            _ferramentas.clear()  # o texto guardado está no idioma antigo
        elif acao in ("passo", "tela"):
            estado.update(passo=valor, fase=None, copiado=False, aviso_passo=None)
            _pa()._last_message = None  # o aviso é do passo anterior
            _ferramentas.clear()  # reabrir Ferramentas procura JDK/SDK de novo (o usuário pode ter instalado)
        elif acao == "prop":
            setattr(_dono(valor[0]), valor[0], valor[1])
        elif acao == "pasta":
            rd._abrir(_pa()._output_dir(context))
        elif acao == "construir":
            estado.update(fase=None, copiado=False, job=None, aviso_passo=None,
                         ocupado={"op": "range_android_build", "espera": 2})
        elif acao == "instalar":
            estado.update(passo="install", fase=None)
            _chamar("range_android_install")
        elif acao == "copiar_log":
            job = estado.get("job")
            msg = _mensagem()
            context.window_manager.clipboard = "\n".join((job.lines if job else []) + [msg[1] if msg else ""])
            estado["copiado"] = True
        elif acao == "op":
            if valor[0] == "range_android_build":
                estado.update(fase=None, copiado=False, job=None, aviso_passo=None,
                             ocupado={"op": valor[0], "espera": 2})
            else:
                _chamar(valor[0])
        elif acao == "escolher":
            passo = estado["passo"]
            _fechar()
            bpy.ops.wm.export_android_choose('INVOKE_DEFAULT', prop=valor, step=passo)
            return {'FINISHED'}
        elif acao == "salvar_como":
            _fechar()
            bpy.ops.wm.save_as_mainfile('INVOKE_DEFAULT')
            return {'FINISHED'}
        return {'RUNNING_MODAL'}


class WM_OT_export_android_choose(Operator):
    """Choose a file or folder for the Android export"""
    bl_idname = "wm.export_android_choose"
    bl_label = "Choose"
    bl_options = {'INTERNAL'}

    prop: StringProperty(options={'HIDDEN', 'SKIP_SAVE'})
    step: StringProperty(default="app", options={'HIDDEN', 'SKIP_SAVE'})
    filepath: StringProperty(subtype='FILE_PATH', options={'SKIP_SAVE'})
    directory: StringProperty(subtype='DIR_PATH', options={'SKIP_SAVE'})
    filter_folder: bpy.props.BoolProperty(default=True, options={'HIDDEN', 'SKIP_SAVE'})
    filter_image: bpy.props.BoolProperty(options={'HIDDEN', 'SKIP_SAVE'})

    def invoke(self, context, event):
        self.filter_image = self.prop == "icon"
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        pasta = self.prop in ("output_directory", "jdk_directory", "sdk_directory")
        caminho = self.directory if pasta else self.filepath
        if caminho:
            try:
                # A chave fica fora do projeto: caminho absoluto; o resto acompanha o .range.
                if bpy.data.filepath and self.prop != "keystore":
                    caminho = bpy.path.relpath(caminho)
            except ValueError:
                pass  # outro disco no Windows: fica absoluto
            setattr(context.scene.range_android, self.prop, caminho)
        bpy.ops.wm.export_to_android('INVOKE_DEFAULT', step=self.step)
        return {'FINISHED'}

    def cancel(self, context):
        bpy.ops.wm.export_to_android('INVOKE_DEFAULT', step=self.step)


@bpy.app.handlers.persistent
def _fechar_ao_abrir(*args):
    _fechar()  # o modal morre com o arquivo antigo; o desenho não pode ficar
    _ferramentas.clear()
    _pa()._last_message = None


classes = (WM_OT_export_to_android, WM_OT_export_android_choose)


def register():
    for cls in classes:
        bpy.utils.register_class(cls)
    bpy.app.handlers.load_pre.append(_fechar_ao_abrir)


def unregister():
    _fechar()
    if _fechar_ao_abrir in bpy.app.handlers.load_pre:
        bpy.app.handlers.load_pre.remove(_fechar_ao_abrir)
    for cls in reversed(classes):
        bpy.utils.unregister_class(cls)
