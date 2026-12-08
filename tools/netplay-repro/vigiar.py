"""Hardware write watchpoint on guest arena bytes of a running game; prints the guest call chain of every writer.
Usage: python vigiar.py <pid> <seconds> <out.txt> <arena offset hex> [... up to 4]"""
import bisect
import ctypes as C
import struct
import sys
import time
from ctypes import wintypes as W

pid, seconds, out = int(sys.argv[1]), float(sys.argv[2]), sys.argv[3]
offsets = [int(a, 16) for a in sys.argv[4:8]]
k = C.WinDLL('kernel32', use_last_error=True)
k.OpenProcess.restype = k.OpenThread.restype = W.HANDLE
k.ReadProcessMemory.argtypes = [W.HANDLE, C.c_void_p, C.c_void_p, C.c_size_t, C.c_void_p]
process = k.OpenProcess(0x1F0FFF, False, pid)


def read(address, size):
    buf = C.create_string_buffer(size)
    return buf.raw if k.ReadProcessMemory(process, address, buf, size, None) else None


guest = next(n << 32 for n in range(1, 64) if read((n << 32) + 0x82000000, 2) == b'MZ')
arena = struct.unpack('>I', read(guest + 0x83E0A1D4, 4))[0]
fighters = struct.unpack('>I', read(guest + 0x83E0A1D8, 4))[0]
watch = [guest + o if o >= 0x80000000 else guest + arena + (0x1000 if arena >= 0xE0000000 else 0) + o for o in offsets]  # Windows 4 KB shift of 0xE0000000+


class Module(C.Structure):
    _fields_ = [('size', W.DWORD), ('mid', W.DWORD), ('pid', W.DWORD), ('g', W.DWORD), ('p', W.DWORD),
                ('base', C.c_void_p), ('length', W.DWORD), ('handle', W.HMODULE), ('name', C.c_char * 256),
                ('path', C.c_char * 260)]


k.CreateToolhelp32Snapshot.restype = W.HANDLE
snap = k.CreateToolhelp32Snapshot(0x18, pid)
module = Module(size=C.sizeof(Module))
k.Module32First(snap, C.byref(module))  # the first module is the executable
low, high = module.base, module.base + module.length
image = bytearray(module.length)
for at in range(0, module.length, 0x1000):
    page = read(low + at, 0x1000)
    if page:
        image[at:at + 0x1000] = page
functions = {}  # host entry -> guest address, from the (guest, host) mapping tables in the executable
for at in range(0, len(image) - 16, 8):
    g, h = struct.unpack_from('<QQ', image, at)
    if 0x82000000 <= g < 0x84000000 and g % 4 == 0 and low <= h < high:
        functions[h] = g
starts = sorted(functions)


def name(address):
    i = bisect.bisect_right(starts, address) - 1
    return f'{functions[starts[i]]:08X}' if i >= 0 and address - starts[i] < 0x8000 else None


context_raw = C.create_string_buffer(1232 + 16)
context = (C.c_char * 1232).from_address((C.addressof(context_raw) + 15) & ~15)
threads = {}


def get_context(tid):
    C.memset(context, 0, 1232)
    struct.pack_into('<I', context, 0x30, 0x100011)  # control + debug registers
    return k.GetThreadContext(threads[tid], context)


def arm(tid, on=True):
    if not get_context(tid):
        return
    dr7 = 0
    for i, address in enumerate(watch):
        struct.pack_into('<Q', context, 0x48 + 8 * i, address if on else 0)
        if on:
            dr7 |= (1 << (2 * i)) | (0b0001 << (16 + 4 * i))  # local enable, write, 1 byte
    struct.pack_into('<QQ', context, 0x68, 0, dr7)
    k.SetThreadContext(threads[tid], context)


chains, last, event = {}, {}, C.create_string_buffer(176)
assert k.DebugActiveProcess(pid), C.get_last_error()
k.DebugSetProcessKillOnExit(False)
end = time.time() + seconds
log = open(out, 'w')
print(f'guest={guest:#x} arena={arena:08X} fighters={fighters:08X} funcoes={len(starts)}', file=log, flush=True)
while time.time() < end:
    if not k.WaitForDebugEvent(event, 200):
        continue
    code, _, tid = struct.unpack_from('<III', event.raw, 0)
    status = 0x00010002  # DBG_CONTINUE
    if code in (2, 3):  # thread / process created: remember and arm
        threads[tid] = k.OpenThread(0x1F03FF, False, tid)
        arm(tid)
    elif code == 4:
        threads.pop(tid, None)
    elif code == 5:
        k.ContinueDebugEvent(pid, tid, status)
        break
    elif code == 1:
        exception = struct.unpack_from('<I', event.raw, 16)[0]
        if exception == 0x80000004 and tid in threads and get_context(tid):
            dr6 = struct.unpack_from('<Q', context, 0x68)[0] & 0xF
            rsp, rip = struct.unpack_from('<Q', context, 0x98)[0], struct.unpack_from('<Q', context, 0xF8)[0]
            if dr6:
                stack = read(rsp, 0x600) or b''
                chain = [name(rip) if low <= rip < high else f'fora:{rip:x}']
                for (value,) in struct.iter_unpack('<Q', stack[:len(stack) // 8 * 8]):
                    if low <= value < high and (n := name(value)) and n != chain[-1]:
                        chain.append(n)
                key = ' <- '.join(str(c) for c in chain[:7])
                hit = next(i for i in range(len(watch)) if dr6 >> i & 1)
                value = read(watch[hit] - 3, 4)
                if value != last.get(hit):  # every change of the watched word, with the raw instruction address
                    last[hit] = value
                    print(f'+{offsets[hit]:05X} valor={value.hex()} rip={rip - low:x} {key}', file=log, flush=True)
                chains[key] = chains.get(key, 0) + 1
                struct.pack_into('<Q', context, 0x68, 0)
                k.SetThreadContext(threads[tid], context)
        elif exception != 0x80000003:
            status = 0x80010001  # not ours: let the game's own handlers have it
    k.ContinueDebugEvent(pid, tid, status)
for tid in list(threads):
    k.SuspendThread(threads[tid])
    arm(tid, False)
    k.ResumeThread(threads[tid])
k.DebugActiveProcessStop(pid)
for key, count in sorted(chains.items(), key=lambda c: -c[1]):
    print(f'{count:6d} {key}', file=log)


