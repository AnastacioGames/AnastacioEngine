# Servidor local do pacote Web para "Abrir no navegador" e "Testar no celular". Sem bpy: roda numa
# thread daemon do proprio editor (morre com ele, sem processo orfao). Por padrao so responde nesta
# maquina; no modo LAN responde a rede local e entrega apenas os arquivos do pacote.

import contextlib
import functools
import http.server
import io
import ipaddress
import json
import os
import socket
import sys
import threading
import urllib.parse

from .i18n import _

_SERVER = None  # (_Server, directory)

LAN_PORT = 8765  # fixa quando livre: o save do navegador e separado por endereco e porta
# Nunca saem pela rede, mesmo estando no manifesto (serve.py guarda um caminho desta maquina).
PRIVATE_FILES = ("serve.py", "HOSTING.md")


class _Handler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        ".wasm": "application/wasm",
        ".js": "text/javascript",
        ".data": "application/octet-stream",
        ".range": "application/octet-stream",
    }

    timeout = 30  # conexao parada nao segura thread nem arquivo para sempre

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()

    def log_message(self, *args):
        pass

    def handle_one_request(self):
        try:
            super().handle_one_request()
        except (ConnectionError, socket.timeout):  # celular fechou a aba no meio do download
            self.close_connection = True

    def send_head(self):
        # O arquivo vai inteiro para a memoria e e fechado antes do envio: no Windows um arquivo aberto
        # (celular baixando devagar) impediria o export de trocar a pasta.
        with self.server.files:
            if self.server.paused:
                self.send_error(503, "Exporting; reload in a moment")
                return None
            f = self._lan_head() if self.server.lan else super().send_head()
            if f is None:
                return None
            with f:
                return io.BytesIO(f.read() if self.command != "HEAD" else b"")

    def _lan_head(self):
        # LAN: sem listagem de pasta nem redirecionamento; so o que o pacote declara.
        name = urllib.parse.unquote(self.path.split("?")[0].split("#")[0])[1:] or "index.html"
        path = _public_file(self.directory, name)
        if path is None:
            self.send_error(404)
            return None
        try:
            f = open(path, "rb")
        except OSError:
            self.send_error(404)
            return None
        self.send_response(200)
        self.send_header("Content-Type", self.guess_type(path))
        self.send_header("Content-Length", str(os.fstat(f.fileno()).st_size))
        self.end_headers()
        if name == "index.html" and self.command == "GET":
            self.server.clients.add(self.client_address[0])
        return f


def _public_file(root, name):
    """Caminho do arquivo `name` se o pacote o publica; senao None. Manifesto ilegivel nega tudo."""
    try:
        with io.open(os.path.join(root, "manifest.json"), encoding="utf-8") as f:
            allowed = set(json.load(f)["files"])
    except (OSError, ValueError, KeyError, TypeError):
        return None
    allowed.update(("index.html", "manifest.json", "SHA256SUMS.txt"))
    # Comparacao exata com a lista: "..", barra invertida e caminho absoluto nao existem nela.
    if name not in allowed or name in PRIVATE_FILES:
        return None
    parts = name.split("/")
    if any(p in ("", ".", "..") or "\\" in p or ":" in p for p in parts):
        return None
    root = os.path.realpath(root)
    path = os.path.realpath(os.path.join(root, *parts))
    if not path.startswith(os.path.join(root, "")) or not os.path.isfile(path):
        return None  # link ou juncao apontando para fora do pacote
    return path


class _Server(http.server.ThreadingHTTPServer):
    daemon_threads = True
    # No Windows, SO_REUSEADDR deixa dois programas na mesma porta; la a porta e exclusiva.
    allow_reuse_address = sys.platform != "win32"

    def __init__(self, address, handler, lan):
        self.lan = lan
        self.paused = False
        self.clients = set()  # enderecos que abriram a pagina pela rede
        self.addresses = []
        self.files = threading.Lock()  # segurado enquanto um arquivo do pacote esta aberto
        super().__init__(address, handler)

    def server_bind(self):
        if hasattr(socket, "SO_EXCLUSIVEADDRUSE"):
            self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        super().server_bind()


def lan_addresses():
    """IPv4 privados desta maquina; o da rota padrao vem primeiro."""
    found = []
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.connect(("10.255.255.255", 1))  # UDP: nada e enviado, so escolhe a interface
            found.append(s.getsockname()[0])
    except OSError:
        pass
    try:
        found += [i[4][0] for i in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET)]
    except OSError:
        pass
    result = []
    for text in found:
        ip = ipaddress.ip_address(text)
        if ip.is_private and not (ip.is_loopback or ip.is_link_local or ip.is_unspecified) and text not in result:
            result.append(text)
    return result


def package_problem(package_dir, source_file=None):
    """Motivo pelo qual o pacote nao pode ser servido/esta velho, ou None."""
    if not os.path.isfile(os.path.join(package_dir, "index.html")):
        return _("Package not found at %s. Click Export Web first.") % package_dir
    manifest = os.path.join(package_dir, "manifest.json")
    if source_file and os.path.isfile(source_file) and os.path.isfile(manifest) \
            and os.path.getmtime(source_file) > os.path.getmtime(manifest):
        return _("The package is older than the saved .range. Click Export Web first.")
    return None


def start(package_dir, lan=False):
    """Serve package_dir e devolve a URL deste computador. Reusa o servidor se ja serve a mesma pasta
    (um servidor LAN tambem atende localhost, entao nao e derrubado por "Abrir no navegador")."""
    global _SERVER
    package_dir = os.path.abspath(package_dir)
    if _SERVER is not None and _SERVER[1] == package_dir and (_SERVER[0].lan or not lan):
        return url()
    stop()
    handler = functools.partial(_Handler, directory=package_dir)
    if lan:
        try:
            server = _Server(("0.0.0.0", LAN_PORT), handler, True)
        except OSError:
            server = _Server(("0.0.0.0", 0), handler, True)
        server.addresses = lan_addresses()
    else:
        server = _Server(("127.0.0.1", 0), handler, False)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    _SERVER = (server, package_dir)
    return url()


def is_lan():
    return _SERVER is not None and _SERVER[0].lan


def lan_urls():
    """Enderecos para digitar no celular; vazio fora do modo LAN ou sem rede."""
    if not is_lan():
        return []
    server = _SERVER[0]
    return ["http://%s:%d/" % (ip, server.server_address[1]) for ip in server.addresses]


def lan_client_count():
    """Aparelhos (enderecos) da rede que abriram a pagina, sem contar este computador."""
    if not is_lan():
        return 0
    server = _SERVER[0]
    return len({c for c in list(server.clients) if not c.startswith("127.") and c not in server.addresses})


@contextlib.contextmanager
def paused():
    """Enquanto um export troca a pasta: espera as leituras terminarem e responde 503."""
    server = _SERVER[0] if _SERVER is not None else None
    if server is None:
        yield
        return
    with server.files:
        server.paused = True
    try:
        yield
    finally:
        server.paused = False


def url():
    if _SERVER is None:
        return None
    return "http://localhost:%d/" % _SERVER[0].server_address[1]


def stop():
    global _SERVER
    if _SERVER is None:
        return False
    server = _SERVER[0]
    _SERVER = None
    server.shutdown()
    server.server_close()
    return True
