"""Amostrador de pilha da thread principal (Windows x64, sem administrador, usa o PDB).

    python amostrar_pilha.py saida.txt espera_s duracao_s programa.exe [args...]

Suspende a thread a cada ~2 ms, anda a pilha com StackWalk64 e conta, por funcao,
o tempo proprio (topo da pilha) e o total (funcao em qualquer ponto da pilha).
"""
import collections
import ctypes as C
import ctypes.wintypes as W
import os
import subprocess
import sys
import time

out, wait, dur = sys.argv[1], float(sys.argv[2]), float(sys.argv[3])
cmd = sys.argv[4:]

k32 = C.WinDLL('kernel32', use_last_error=True)
dbg = C.WinDLL('dbghelp', use_last_error=True)


class THREADENTRY32(C.Structure):
    _fields_ = [('dwSize', W.DWORD), ('cntUsage', W.DWORD), ('th32ThreadID', W.DWORD),
                ('th32OwnerProcessID', W.DWORD), ('tpBasePri', W.LONG), ('tpDeltaPri', W.LONG),
                ('dwFlags', W.DWORD)]


class ADDRESS64(C.Structure):
    _fields_ = [('Offset', C.c_uint64), ('Segment', W.WORD), ('Mode', C.c_int)]


class STACKFRAME64(C.Structure):
    _fields_ = [('AddrPC', ADDRESS64), ('AddrReturn', ADDRESS64), ('AddrFrame', ADDRESS64),
                ('AddrStack', ADDRESS64), ('AddrBStore', ADDRESS64), ('FuncTableEntry', C.c_void_p),
                ('Params', C.c_uint64 * 4), ('Far', W.BOOL), ('Virtual', W.BOOL),
                ('Reserved', C.c_uint64 * 3), ('KdHelp', C.c_uint64 * 32)]


class SYMBOL_INFO(C.Structure):
    _fields_ = [('SizeOfStruct', W.ULONG), ('TypeIndex', W.ULONG), ('Reserved', C.c_uint64 * 2),
                ('Index', W.ULONG), ('Size', W.ULONG), ('ModBase', C.c_uint64), ('Flags', W.ULONG),
                ('Value', C.c_uint64), ('Address', C.c_uint64), ('Register', W.ULONG),
                ('Scope', W.ULONG), ('Tag', W.ULONG), ('NameLen', W.ULONG), ('MaxNameLen', W.ULONG),
                ('Name', C.c_char * 512)]


class MODULEINFO64(C.Structure):
    _fields_ = [('SizeOfStruct', W.DWORD), ('BaseOfImage', C.c_uint64), ('ImageSize', W.DWORD),
                ('TimeDateStamp', W.DWORD), ('CheckSum', W.DWORD), ('NumSyms', W.DWORD),
                ('SymType', C.c_int), ('ModuleName', C.c_char * 32), ('rest', C.c_char * 4096)]


k32.OpenThread.restype = W.HANDLE
k32.CreateToolhelp32Snapshot.restype = W.HANDLE
for f in (k32.SuspendThread, k32.ResumeThread):
    f.argtypes = [W.HANDLE]
k32.GetThreadContext.argtypes = [W.HANDLE, C.c_void_p]
FTA = C.cast(dbg.SymFunctionTableAccess64, C.c_void_p)
GMB = C.cast(dbg.SymGetModuleBase64, C.c_void_p)
dbg.StackWalk64.argtypes = [W.DWORD, W.HANDLE, W.HANDLE, C.c_void_p, C.c_void_p, C.c_void_p,
                            C.c_void_p, C.c_void_p, C.c_void_p]
dbg.SymInitialize.argtypes = [W.HANDLE, C.c_char_p, W.BOOL]
dbg.SymFromAddr.argtypes = [W.HANDLE, C.c_uint64, C.c_void_p, C.c_void_p]
dbg.SymGetModuleInfo64.argtypes = [W.HANDLE, C.c_uint64, C.c_void_p]
dbg.SymGetModuleBase64.argtypes = [W.HANDLE, C.c_uint64]
dbg.SymGetModuleBase64.restype = C.c_uint64

proc = subprocess.Popen(cmd)
time.sleep(wait)
hp = W.HANDLE(int(proc._handle))

# thread principal = a primeira do processo na lista
snap = k32.CreateToolhelp32Snapshot(4, 0)
te = THREADENTRY32()
te.dwSize = C.sizeof(te)
tid = None
ok = k32.Thread32First(W.HANDLE(snap), C.byref(te))
while ok:
    if te.th32OwnerProcessID == proc.pid:
        tid = te.th32ThreadID
        break
    ok = k32.Thread32Next(W.HANDLE(snap), C.byref(te))
ht = k32.OpenThread(0x1FFFFF, False, tid)

dbg.SymSetOptions(0x2 | 0x4)  # UNDNAME | DEFERRED_LOADS
if not dbg.SymInitialize(hp, os.path.dirname(os.path.abspath(cmd[0])).encode('mbcs'), True):
    raise SystemExit('SymInitialize falhou %d' % C.get_last_error())

raw = C.create_string_buffer(1232 + 16)
ctx = (C.addressof(raw) + 15) & ~15
samples = []
end = time.time() + dur
while time.time() < end and proc.poll() is None:
    time.sleep(0.002)
    if k32.SuspendThread(ht) == 0xFFFFFFFF:
        break
    C.memset(ctx, 0, 1232)
    C.c_uint32.from_address(ctx + 0x30).value = 0x10000B  # CONTEXT_FULL
    stack = []
    if k32.GetThreadContext(ht, ctx):
        sf = STACKFRAME64()
        for field, off in (('AddrPC', 0xF8), ('AddrStack', 0x98), ('AddrFrame', 0xA0)):
            a = getattr(sf, field)
            a.Offset = C.c_uint64.from_address(ctx + off).value
            a.Mode = 3
        while len(stack) < 40 and dbg.StackWalk64(0x8664, hp, ht, C.byref(sf), ctx, None, FTA, GMB, None):
            if not sf.AddrPC.Offset:
                break
            stack.append(sf.AddrPC.Offset)
    k32.ResumeThread(ht)
    if stack:
        samples.append(stack)

cache = {}


def name(addr):
    if addr not in cache:
        mi = MODULEINFO64()
        mi.SizeOfStruct = 1680
        mod = '?'
        base = dbg.SymGetModuleBase64(hp, addr)
        for size in (1680, 3256, 1672):
            mi.SizeOfStruct = size
            if base and dbg.SymGetModuleInfo64(hp, base, C.byref(mi)):
                mod = mi.ModuleName.decode('mbcs')
                break
        si = SYMBOL_INFO()
        si.SizeOfStruct = 88
        si.MaxNameLen = 511
        disp = C.c_uint64()
        sym = '?'
        if dbg.SymFromAddr(hp, addr, C.byref(disp), C.byref(si)):
            sym = si.Name.decode('mbcs', 'replace')
        cache[addr] = mod + '!' + sym
    return cache[addr]


self_t, total = collections.Counter(), collections.Counter()
stacks = collections.Counter()
for s in samples:
    names = [name(a) for a in s]
    self_t[names[0]] += 1
    total.update(set(names))
    stacks[' <- '.join(names[:7])] += 1

n = max(len(samples), 1)
with open(out, 'w', encoding='utf-8') as f:
    f.write('amostras=%d\n\n== proprio\n' % len(samples))
    for k, v in self_t.most_common(40):
        f.write('%5.1f%% %s\n' % (100.0 * v / n, k))
    f.write('\n== total\n')
    for k, v in total.most_common(70):
        f.write('%5.1f%% %s\n' % (100.0 * v / n, k))
    f.write('\n== pilhas\n')
    for k, v in stacks.most_common(30):
        f.write('%5.1f%% %s\n' % (100.0 * v / n, k))

try:
    proc.wait(60)
except subprocess.TimeoutExpired:
    proc.kill()
print('amostras', len(samples))
