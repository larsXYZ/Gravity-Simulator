"""catch.py <pid> <dump folder>: attaches as a debugger to one of my own hidden games, writes a minidump at the first
second-chance exception or fatal callback exception, and prints the exceptions seen. Detaches never kills the game."""
import ctypes, sys, os
from ctypes import wintypes as w
k = ctypes.WinDLL("kernel32", use_last_error=True); d = ctypes.WinDLL("dbghelp", use_last_error=True)
class REC(ctypes.Structure):
    _fields_ = [("code", w.DWORD), ("flags", w.DWORD), ("nested", ctypes.c_void_p), ("address", ctypes.c_void_p), ("n", w.DWORD), ("info", ctypes.c_uint64 * 15)]
class EXC(ctypes.Structure): _fields_ = [("rec", REC), ("first", w.DWORD)]
class U(ctypes.Union): _fields_ = [("exc", EXC), ("exit", w.DWORD), ("file", w.HANDLE), ("raw", ctypes.c_byte * 160)]
class EV(ctypes.Structure): _fields_ = [("code", w.DWORD), ("pid", w.DWORD), ("tid", w.DWORD), ("u", U)]
class MEI(ctypes.Structure): _pack_ = 4; _fields_ = [("tid", w.DWORD), ("ptrs", ctypes.c_void_p), ("client", w.BOOL)]
k.OpenProcess.restype = k.CreateFileW.restype = k.OpenThread.restype = w.HANDLE
k.CreateFileW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, ctypes.c_void_p, w.DWORD, w.DWORD, w.HANDLE]
d.MiniDumpWriteDump.argtypes = [w.HANDLE, w.DWORD, w.HANDLE, w.DWORD, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p]
k.CloseHandle.argtypes = [w.HANDLE]
pid, folder = int(sys.argv[1]), sys.argv[2]
process = k.OpenProcess(0x1F0FFF, False, pid)
def dump(tag, tid):
    path = os.path.join(folder, f"{pid}_{tag}_t{tid}.dmp")
    f = k.CreateFileW(path, 0x40000000, 0, None, 2, 0x80, None)
    ok = d.MiniDumpWriteDump(process, pid, f, 0x1000 | 0x4 | 0x40, None, None, None); k.CloseHandle(f); print("DUMP", ok, path, flush=True)
if not k.DebugActiveProcess(pid): sys.exit(f"attach failed {ctypes.get_last_error()}")
k.DebugSetProcessKillOnExit(False)
print("attached", flush=True)
import time; t0 = time.time(); mods = {}; main = 0; attached = False
ev = EV(); seen = {}
while k.WaitForDebugEvent(ctypes.byref(ev), 0xFFFFFFFF):
    status = 0x00010002
    if ev.code == 1:
        r = ev.u.exc.rec; code = r.code
        if code in (0x80000003,): pass
        else:
            status = 0x80010001
            key = (hex(code), hex(r.address or 0), ev.u.exc.first)
            seen[key] = seen.get(key, 0) + 1
            if seen[key] == 1: print("EXC", key, "thread", ev.tid, [hex(r.info[i]) for i in range(min(r.n, 4))], flush=True)
            if (not ev.u.exc.first or code in (0xC000041D, 0xC0000005, 0xC0000374, 0xC00000FD, 0xC0000409)) and sum(seen.values()) < 40: dump(hex(code) + ("" if ev.u.exc.first else "_second"), ev.tid)
    elif ev.code in (3, 6) and ev.u.file:
        b = ctypes.create_unicode_buffer(400); k.GetFinalPathNameByHandleW(w.HANDLE(ev.u.file), b, 400, 0); n = b.value[4:]
        base = ctypes.cast(ctypes.addressof(ev.u) + 8, ctypes.POINTER(ctypes.c_uint64))[0]; mods[base] = n
        if attached and ev.code == 6: print(f"LOAD {time.time()-t0:.2f} s thread {ev.tid} main {ev.tid == main} {n}", flush=True)
        k.CloseHandle(ev.u.file)
    elif ev.code == 7: print(f"UNLOAD {time.time()-t0:.2f} s thread {ev.tid} main {ev.tid == main}", mods.get(ctypes.cast(ctypes.addressof(ev.u), ctypes.POINTER(ctypes.c_uint64))[0]), flush=True)
    if ev.code == 3: main = ev.tid
    if ev.code == 1 and ev.u.exc.rec.code == 0x80000003: attached = True
    elif ev.code == 5:
        print("EXIT", hex(ev.u.exit), flush=True); k.ContinueDebugEvent(ev.pid, ev.tid, status); break
    k.ContinueDebugEvent(ev.pid, ev.tid, status)
