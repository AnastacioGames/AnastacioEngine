# Standalone Player output in the editor's console.
#
# On Windows the player (GPG_Ghost.cpp) sends stdout/stderr to range_runtime.log.txt in the temp
# folder and hides its own console, so print() and the engine messages never reach a console.
# Embedded Player runs inside the editor and prints straight to the editor's console. This module
# makes Start (Standalone) behave the same: while the player runs, the new lines of its log are
# copied to the console the editor already has open (Window > Toggle System Console).

import os
import subprocess
import sys
import tempfile
import time

LOG_NAME = "range_runtime.log.txt"


def candidate_dirs(session_dir=""):
    """Folders where the player may create its log: the base of the editor's temp session
    folder first (same BKE_tempdir_base logic), then the usual temp variables."""
    dirs = []
    if session_dir:
        dirs.append(os.path.dirname(os.path.normpath(session_dir)))
    for name in ("TEMP", "TMP", "TMPDIR"):
        if os.environ.get(name):
            dirs.append(os.environ[name])
    dirs.append(tempfile.gettempdir())
    out = []
    for d in dirs:
        d = os.path.normpath(d)
        if d not in out and os.path.isdir(d):
            out.append(d)
    return out


def _stat(path):
    try:
        st = os.stat(path)
        return (st.st_mtime_ns, st.st_size)
    except OSError:
        return None


class _Tail:
    """Reads what the player appends to its log, one complete line at a time."""

    def __init__(self, dirs):
        self.snapshot = {d: _stat(os.path.join(d, LOG_NAME)) for d in dirs}
        self.path = None
        self.pos = 0
        self.partial = b""

    def _find(self):
        for d, before in self.snapshot.items():
            now = _stat(os.path.join(d, LOG_NAME))
            # New file, or an old one the new run truncated and rewrote.
            if now is not None and now != before:
                self.path = os.path.join(d, LOG_NAME)
                self.pos = 0
                return

    def read(self, final=False):
        if self.path is None:
            self._find()
            if self.path is None:
                return ""
        try:
            size = os.path.getsize(self.path)
            if size < self.pos:  # truncated again
                self.pos = 0
                self.partial = b""
            if size == self.pos and not (final and self.partial):
                return ""
            with open(self.path, "rb") as f:
                f.seek(self.pos)
                data = f.read()
        except OSError:
            return ""
        self.pos += len(data)
        data = self.partial + data
        if final:
            self.partial = b""
            chunk = data
        else:
            cut = data.rfind(b"\n") + 1
            chunk, self.partial = data[:cut], data[cut:]
        # The player writes CRLF on Windows; the console adds its own CR.
        return chunk.decode("utf-8", "replace").replace("\r\n", "\n")


def run_player(args, env=None, session_dir="", write=None, poll=0.1, force=False):
    """Runs the player and waits for it. On Windows, copies its log to the editor's console while
    it runs. Elsewhere the player already shares the editor's stdout, so it is a plain call.
    Returns the exit code."""
    if not (force or sys.platform == "win32"):
        return subprocess.call(args, env=env)

    if write is None:
        def write(text):
            sys.stdout.write(text)
            sys.stdout.flush()

    tail = _Tail(candidate_dirs(session_dir))
    proc = subprocess.Popen(args, env=env)
    started = False
    while True:
        finished = proc.poll() is not None
        text = tail.read(final=finished)
        if text:
            if not started:
                write("--- Standalone Player output (%s) ---\n" % tail.path)
                started = True
            write(text if text.endswith("\n") else text + "\n")
        if finished:
            break
        time.sleep(poll)
    if started:
        write("--- Standalone Player closed (exit code %s) ---\n" % proc.returncode)
    return proc.returncode
