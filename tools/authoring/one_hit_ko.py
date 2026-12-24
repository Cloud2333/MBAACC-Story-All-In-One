"""MBAA.exe 外部一击必杀测试工具 (支持 P1 / P2 / 双方1血 一键切换，仅改内存)."""
import ctypes
import ctypes.wintypes as wt
import msvcrt
import struct
import time

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

PROCESS_VM_READ = 0x0010
PROCESS_VM_WRITE = 0x0020
PROCESS_VM_OPERATION = 0x0008
PROCESS_QUERY_INFORMATION = 0x0400
TH32CS_SNAPPROCESS = 0x00000002
TH32CS_SNAPMODULE = 0x00000008
TH32CS_SNAPMODULE32 = 0x00000010
INVALID_HANDLE_VALUE = ctypes.c_void_p(-1).value
MAX_PATH = 260
MAX_MODULE_NAME32 = 255

# MBAA.exe (Steam) verified RVAs from disassembly (0x47b490..0x47b5c3)
RVA_P1_BASE = 0x1BC370
RVA_P2_BASE = 0x1BCE6C
RVA_P3_BASE = 0x1BD968  # P1 tag partner (e.g. Hisui & Kohaku)
RVA_P4_BASE = 0x1BE464  # P2 tag partner
RVA_MAX_HP = 0x1C5108
OFF_HP = 0xBC
OFF_RED_HP = 0xC0

P1_SLOTS = (RVA_P1_BASE, RVA_P3_BASE)
P2_SLOTS = (RVA_P2_BASE, RVA_P4_BASE)
SIDE_MODES = ("P2", "P1", "BOTH")
SIDE_LABELS = {
    "P1": "我是P1(秒P2)",
    "P2": "我是P2(秒P1)",
    "BOTH": "双方都1血",
}


class PROCESSENTRY32W(ctypes.Structure):
    _fields_ = [
        ("dwSize", wt.DWORD),
        ("cntUsage", wt.DWORD),
        ("th32ProcessID", wt.DWORD),
        ("th32DefaultHeapID", ctypes.POINTER(ctypes.c_ulong)),
        ("th32ModuleID", wt.DWORD),
        ("cntThreads", wt.DWORD),
        ("th32ParentProcessID", wt.DWORD),
        ("pcPriClassBase", wt.LONG),
        ("dwFlags", wt.DWORD),
        ("szExeFile", wt.WCHAR * MAX_PATH),
    ]


class MODULEENTRY32W(ctypes.Structure):
    _fields_ = [
        ("dwSize", wt.DWORD),
        ("th32ModuleID", wt.DWORD),
        ("th32ProcessID", wt.DWORD),
        ("GlblcntUsage", wt.DWORD),
        ("ProccntUsage", wt.DWORD),
        ("modBaseAddr", ctypes.c_void_p),
        ("modBaseSize", wt.DWORD),
        ("hModule", wt.HMODULE),
        ("szModule", wt.WCHAR * (MAX_MODULE_NAME32 + 1)),
        ("szExePath", wt.WCHAR * MAX_PATH),
    ]


kernel32.CreateToolhelp32Snapshot.argtypes = [wt.DWORD, wt.DWORD]
kernel32.CreateToolhelp32Snapshot.restype = wt.HANDLE
kernel32.Process32FirstW.argtypes = [wt.HANDLE, ctypes.POINTER(PROCESSENTRY32W)]
kernel32.Process32FirstW.restype = wt.BOOL
kernel32.Process32NextW.argtypes = [wt.HANDLE, ctypes.POINTER(PROCESSENTRY32W)]
kernel32.Process32NextW.restype = wt.BOOL
kernel32.Module32FirstW.argtypes = [wt.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
kernel32.Module32FirstW.restype = wt.BOOL
kernel32.Module32NextW.argtypes = [wt.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
kernel32.Module32NextW.restype = wt.BOOL
kernel32.OpenProcess.argtypes = [wt.DWORD, wt.BOOL, wt.DWORD]
kernel32.OpenProcess.restype = wt.HANDLE
kernel32.CloseHandle.argtypes = [wt.HANDLE]
kernel32.CloseHandle.restype = wt.BOOL
kernel32.ReadProcessMemory.argtypes = [
    wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)
]
kernel32.ReadProcessMemory.restype = wt.BOOL
kernel32.WriteProcessMemory.argtypes = [
    wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)
]
kernel32.WriteProcessMemory.restype = wt.BOOL
kernel32.GetExitCodeProcess.argtypes = [wt.HANDLE, ctypes.POINTER(wt.DWORD)]
kernel32.GetExitCodeProcess.restype = wt.BOOL


def find_mbaa_pid() -> int | None:
    snap = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)
    if snap == INVALID_HANDLE_VALUE:
        return None
    try:
        pe = PROCESSENTRY32W()
        pe.dwSize = ctypes.sizeof(pe)
        if kernel32.Process32FirstW(snap, ctypes.byref(pe)):
            while True:
                if pe.szExeFile.lower() == "mbaa.exe":
                    return int(pe.th32ProcessID)
                if not kernel32.Process32NextW(snap, ctypes.byref(pe)):
                    break
    finally:
        kernel32.CloseHandle(snap)
    return None


def find_module_base(pid: int, name: str = "mbaa.exe") -> int | None:
    snap = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid)
    if snap == INVALID_HANDLE_VALUE:
        return None
    try:
        me = MODULEENTRY32W()
        me.dwSize = ctypes.sizeof(me)
        if kernel32.Module32FirstW(snap, ctypes.byref(me)):
            while True:
                if me.szModule.lower() == name.lower():
                    return int(me.modBaseAddr)
                if not kernel32.Module32NextW(snap, ctypes.byref(me)):
                    break
    finally:
        kernel32.CloseHandle(snap)
    return None


def read_bytes(handle: int, addr: int, size: int) -> bytes | None:
    buf = ctypes.create_string_buffer(size)
    read = ctypes.c_size_t(0)
    if not kernel32.ReadProcessMemory(handle, ctypes.c_void_p(addr), buf, size, ctypes.byref(read)):
        return None
    return buf.raw[: read.value]


def write_i32(handle: int, addr: int, value: int) -> bool:
    data = struct.pack("<i", value)
    written = ctypes.c_size_t(0)
    return bool(
        kernel32.WriteProcessMemory(handle, ctypes.c_void_p(addr), data, 4, ctypes.byref(written))
        and written.value == 4
    )


def read_i32(handle: int, addr: int) -> int | None:
    raw = read_bytes(handle, addr, 4)
    if not raw or len(raw) != 4:
        return None
    return struct.unpack("<i", raw)[0]


def read_u8(handle: int, addr: int) -> int | None:
    raw = read_bytes(handle, addr, 1)
    if not raw:
        return None
    return raw[0]


def is_alive(handle: int) -> bool:
    code = wt.DWORD(0)
    if not kernel32.GetExitCodeProcess(handle, ctypes.byref(code)):
        return False
    return code.value == 259  # STILL_ACTIVE


def print_banner(side: str, ohko: bool, my_god: bool, attached_pid: int | None):
    state = f"已挂载 MBAA.exe (PID={attached_pid})" if attached_pid else "等待 MBAA.exe 启动..."
    god_text = "关(双方1血)" if side == "BOTH" else ("开" if my_god else "关")
    print("\r" + " " * 105 + "\r", end="")
    print(
        f"[{state}]  [S]{SIDE_LABELS[side]}  [1]一击必杀:{'开' if ohko else '关'}  "
        f"[2]我方锁满血:{god_text}  [K]秒杀  [Q]退出",
        end="",
        flush=True,
    )


def main():
    print("==================================================================")
    print("  MBAACC 快速测试外置工具 - 一击必杀模式 (支持 P1 / P2 / 双方1血)")
    print("==================================================================")
    print("  按键说明:")
    print("    [S] 切换我方位置: 我是P2(秒P1) -> 我是P1(秒P2) -> 双方都1血")
    print("    [1] 开关 一击必杀 (敌方血量自动压至 1，任意攻击一击倒)")
    print("    [2] 开关 我方锁满血 (我方不掉血，方便快速推进剧情)")
    print("    [K] 立刻秒杀当前回合敌方 (敌方血量直接清零)")
    print("    [Q] 退出脚本")
    print("==================================================================")

    side_idx = 0  # 默认 我是P2(秒P1)，按 S 可随时切换为 我是P1 或 双方都1血
    ohko = True
    my_god = True
    handle = None
    pid = None
    base = None
    last_draw = 0.0

    try:
        while True:
            instant_kill = False
            while msvcrt.kbhit():
                ch = msvcrt.getwch().lower()
                if ch == "s":
                    side_idx = (side_idx + 1) % len(SIDE_MODES)
                    last_draw = 0.0
                elif ch == "1":
                    ohko = not ohko
                    last_draw = 0.0
                elif ch == "2":
                    my_god = not my_god
                    last_draw = 0.0
                elif ch == "k":
                    instant_kill = True
                elif ch == "q":
                    print("\n已退出一击必杀模式。")
                    return

            if handle is not None and not is_alive(handle):
                kernel32.CloseHandle(handle)
                handle = None
                pid = None
                base = None
                last_draw = 0.0

            if handle is None:
                found_pid = find_mbaa_pid()
                if found_pid:
                    h = kernel32.OpenProcess(
                        PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION,
                        False,
                        found_pid,
                    )
                    if h:
                        b = find_module_base(found_pid, "MBAA.exe")
                        if b:
                            handle = h
                            pid = found_pid
                            base = b
                            last_draw = 0.0
                        else:
                            kernel32.CloseHandle(h)

            side = SIDE_MODES[side_idx]
            if handle is not None and base is not None:
                max_hp = read_i32(handle, base + RVA_MAX_HP)
                if max_hp is None or not (1000 <= max_hp <= 30000):
                    max_hp = 11400

                if side == "P1":
                    my_slots, enemy_slots = P1_SLOTS, P2_SLOTS
                elif side == "P2":
                    my_slots, enemy_slots = P2_SLOTS, P1_SLOTS
                else:
                    my_slots, enemy_slots = (), P1_SLOTS + P2_SLOTS

                if ohko or instant_kill:
                    target_hp = 0 if instant_kill else 1
                    for slot_rva in enemy_slots:
                        active = read_u8(handle, base + slot_rva)
                        if active:
                            hp = read_i32(handle, base + slot_rva + OFF_HP)
                            if hp is not None and (
                                (instant_kill and hp > 0) or (not instant_kill and 1 < hp <= 30000)
                            ):
                                write_i32(handle, base + slot_rva + OFF_HP, target_hp)
                                write_i32(handle, base + slot_rva + OFF_RED_HP, target_hp)

                if my_god and my_slots:
                    for slot_rva in my_slots:
                        active = read_u8(handle, base + slot_rva)
                        if active:
                            hp = read_i32(handle, base + slot_rva + OFF_HP)
                            if hp is not None and 0 < hp < max_hp:
                                write_i32(handle, base + slot_rva + OFF_HP, max_hp)
                                write_i32(handle, base + slot_rva + OFF_RED_HP, max_hp)

            now = time.monotonic()
            if now - last_draw >= 0.5:
                print_banner(side, ohko, my_god, pid)
                last_draw = now

            time.sleep(0.03)
    except KeyboardInterrupt:
        print("\n已退出一击必杀模式。")
    finally:
        if handle is not None:
            kernel32.CloseHandle(handle)


if __name__ == "__main__":
    main()
