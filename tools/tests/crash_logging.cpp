// x86 fixture. Only disposable test children execute a real invalid store.
#include "platform/crash.h"
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <new>
#include <string>
#ifdef _DEBUG
#include <crtdbg.h>
#endif
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"%d %s\n",__LINE__,#x); std::exit(1); } } while(false)

static volatile DWORD faultAddress = 0x28;
__declspec(noinline) static void fault() {
    *reinterpret_cast<volatile DWORD*>(faultAddress) = 1;
}
using Trigger = void(__cdecl*)();

#ifdef CRASH_TEST_DLL
extern "C" __declspec(dllexport) Trigger __cdecl installProbe(const wchar_t* directory) {
    CHECK(wcscpy_s(modDirectory, directory) == 0);
    ensureThreadStackGuarantee();
    installCrashLogging();
    CHECK(g_overflowHandler && g_localCount == 2);
    mbaa::diagnostics::snapshotScene(20, 2);
    mbaa::diagnostics::cssSite = 0x07EC0A;
    gameImage = reinterpret_cast<BYTE*>(1); // No handler may dereference this.
    return fault;
}
#else
namespace {
using namespace mbaa::diagnostics;
unsigned forwarded{};
std::atomic<bool> g_countAlloc{false};
std::atomic<unsigned> allocations{0};
LONG WINAPI previous(EXCEPTION_POINTERS*) {
    ++forwarded;
    return EXCEPTION_CONTINUE_SEARCH;
}
LONG WINAPI finishChild(EXCEPTION_POINTERS*) {
    return EXCEPTION_EXECUTE_HANDLER;
}
#ifdef _DEBUG
int __cdecl countHeap(int op, void*, size_t, int, long, const unsigned char*, int) {
    if (op == _HOOK_ALLOC || op == _HOOK_REALLOC) {
        allocations.fetch_add(1u, std::memory_order_relaxed);
    }
    return 1;
}
#endif
struct HeapCountScope {
#ifdef _DEBUG
    _CRT_ALLOC_HOOK oldHook{};
#endif
    HeapCountScope() noexcept {
        allocations.store(0u, std::memory_order_relaxed);
        g_countAlloc.store(true, std::memory_order_release);
#ifdef _DEBUG
        oldHook = _CrtSetAllocHook(countHeap);
#endif
    }
    ~HeapCountScope() noexcept {
#ifdef _DEBUG
        _CrtSetAllocHook(oldHook);
#endif
        g_countAlloc.store(false, std::memory_order_release);
    }
};
} // namespace

void* operator new(std::size_t size) {
    if (g_countAlloc.load(std::memory_order_acquire)) {
        allocations.fetch_add(1u, std::memory_order_relaxed);
    }
    void* p = std::malloc(size ? size : 1u);
    if (!p) throw std::bad_alloc();
    return p;
}
void* operator new[](std::size_t size) {
    return ::operator new(size);
}
void operator delete(void* p) noexcept {
    std::free(p);
}
void operator delete[](void* p) noexcept {
    std::free(p);
}
void operator delete(void* p, std::size_t) noexcept {
    std::free(p);
}
void operator delete[](void* p, std::size_t) noexcept {
    std::free(p);
}

namespace {
bool externalAV() {
    __try {
        const ULONG_PTR args[]{0, 0x28};
        RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 2, args);
        return false;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        return true;
    }
}
std::string readFile(const wchar_t* name) {
    std::ifstream f(name, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
size_t occurrences(const std::string& text, const char* tag) {
    size_t n = 0;
    for (auto pos = text.find(tag); pos != std::string::npos; pos = text.find(tag, pos + 1)) ++n;
    return n;
}
bool isDirectory(const wchar_t* path) noexcept {
    const DWORD attrs = GetFileAttributesW(path);
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0u;
}

int child(const std::wstring& exe, const wchar_t* mode, const wchar_t* path) {
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    SetUnhandledExceptionFilter(finishChild);
    CHECK(exe.size() > 4);
    const auto dll = exe.substr(0, exe.size() - 4) + L"_mod.dll";
    const auto module = LoadLibraryW(dll.c_str());
    CHECK(module);
    const auto install = reinterpret_cast<Trigger(__cdecl*)(const wchar_t*)>(
        GetProcAddress(module, "installProbe"));
    CHECK(install);
    const auto inMod = install((std::wstring(path) + L"\\").c_str());
    if (wcscmp(mode, L"fatal")) SetUnhandledExceptionFilter(finishChild);
    if (!wcscmp(mode, L"mod")) inMod();
    fault();
    return 1;
}

void runChild(const wchar_t* exe, const wchar_t* mode) {
    const auto path = std::wstring(modDirectory) + mode;
    const bool blocked = !wcscmp(mode, L"blocked");
    CHECK(CreateDirectoryW(path.c_str(), nullptr));
    if (blocked) {
        CHECK(CreateDirectoryW((path + L"\\crash.log").c_str(), nullptr));
        CHECK(CreateDirectoryW((path + L"\\hook.log").c_str(), nullptr));
    }
    auto cmd = std::wstring(L"\"") + exe + L"\" " + mode + L" \"" + path + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    CHECK(CreateProcessW(exe, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                         nullptr, &si, &pi));
    CloseHandle(pi.hThread);
    const auto wait = WaitForSingleObject(pi.hProcess, 15000);
    if (wait == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
    }
    DWORD status{};
    CHECK(GetExitCodeProcess(pi.hProcess, &status));
    CloseHandle(pi.hProcess);
    std::printf("child %ls exit=%08lX\n", mode, status);
    CHECK(wait == WAIT_OBJECT_0 && status == EXCEPTION_ACCESS_VIOLATION);
    if (blocked) {
        for (auto file : {L"\\crash.log", L"\\hook.log"}) {
            CHECK(isDirectory((path + file).c_str()));
        }
        return;
    }
    const auto log = readFile((path + L"\\crash.log").c_str());
    CHECK(occurrences(log, "[first_chance_av] 0xC0000005") == 1);
    CHECK(log.find("write=0x00000028") != std::string::npos);
    CHECK(log.find(!wcscmp(mode, L"mod") ? "_mod.dll+0x" : ".exe+0x") != std::string::npos);
    CHECK(log.find("ed=2 screen=20 online_phase=0 css_site=0x0007EC0A") != std::string::npos);
    const bool fatal = !wcscmp(mode, L"fatal");
    CHECK(occurrences(log, "[crash] 0xC0000005") == unsigned(fatal));
    CHECK(occurrences(log, "stack_scan") == unsigned(fatal));
    CHECK(log.size() >= 2 && log.substr(log.size() - 2) == "\r\n");
}

void synthetic() {
    snapshotScene(20, 2);
    gameImage = reinterpret_cast<BYTE*>(1);
    phase=6; cssSite=0x07EC0A; cssSeat=2; port=1;
    SetUnhandledExceptionFilter(previous);
    ensureThreadStackGuarantee();
    installCrashLogging();
    installCrashLogging();
    CHECK(g_overflowHandler && g_previousFilter==previous && g_localCount==1);
    auto startup=readFile(g_crashHookPath);
    CHECK(occurrences(startup, "installed veh=1 previous_filter=0x")==1);
    CHECK(externalAV() && !forwarded);
    try { throw 42; } catch (int value) { CHECK(value==42); }

    CONTEXT ctx{};
    RtlCaptureContext(&ctx);
    ctx.Eax=1;ctx.Ebx=2;ctx.Ecx=3;ctx.Edx=4;ctx.Esi=5;ctx.Edi=6;
    EXCEPTION_RECORD ex{};
    ex.NumberParameters=2;
    ex.ExceptionInformation[1]=0x28;
    EXCEPTION_POINTERS ep{&ex,&ctx};
    ctx.Eip=DWORD(&fault);
    for (DWORD code : {0xE06D7363u,0x40010006u,0x8876086Cu,0x000006BAu,0x80000003u}) {
        ex.ExceptionCode=code;
        CHECK(onStackOverflow(&ep)==EXCEPTION_CONTINUE_SEARCH);
    }
    ex.ExceptionCode=EXCEPTION_ACCESS_VIOLATION;
    ctx.Eip=DWORD(GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"Sleep"));
    CHECK(ctx.Eip && !crashModule(ctx.Eip,g_localCount));
    CHECK(onStackOverflow(&ep)==EXCEPTION_CONTINUE_SEARCH);
    CHECK(GetFileAttributesW(g_crashLogPath)==INVALID_FILE_ATTRIBUTES);
    CHECK(readFile(g_crashHookPath)==startup);

    ctx.Eip=DWORD(&fault);
    ex.ExceptionAddress=reinterpret_cast<void*>(ctx.Eip);
    {
        HeapCountScope heapGuard;
        for (unsigned i=0;i<12;++i) {
            ex.ExceptionInformation[1]=0x28+i/2;
            ctx.Eip=DWORD(&fault)+(i%2);
            for (unsigned j=0;j<3;++j) CHECK(onStackOverflow(&ep)==EXCEPTION_CONTINUE_SEARCH);
        }
        ctx.Eip=DWORD(&fault);
        ex.ExceptionInformation[1]=0x28;
        for (unsigned op : {0u,1u,8u}) {
            ex.ExceptionInformation[0]=op;
            CHECK(onUnhandledCrash(&ep)==EXCEPTION_CONTINUE_SEARCH);
            rollback=1; site=0x109b6a; frame=314; silent=1; speculative=1;
            ctx.Ebp=0xffffffff;
        }
        ex.ExceptionCode=EXCEPTION_ILLEGAL_INSTRUCTION;
        CHECK(onUnhandledCrash(&ep)==EXCEPTION_CONTINUE_SEARCH);
        ex.ExceptionCode=EXCEPTION_STACK_OVERFLOW;
        CHECK(onStackOverflow(&ep)==EXCEPTION_CONTINUE_SEARCH);
        CHECK(onUnhandledCrash(&ep)==EXCEPTION_CONTINUE_SEARCH);
    }
    CHECK(allocations.load() == 0u && forwarded==5);
    const auto log=readFile(g_crashLogPath);
    CHECK(occurrences(log,"[first_chance_av]")==8 && occurrences(log,"read=0x0000002B")==2);
    CHECK(log.find("read=0x0000002C")==std::string::npos);
    CHECK(occurrences(log,"stack_scan")==4 && occurrences(log,"ebp_chain")==4);
    const auto overflow=log.find("[crash] 0xC00000FD");
    CHECK(overflow!=std::string::npos && log.substr(overflow).find("stack_scan")==std::string::npos);
    CHECK(occurrences(log,"0xC00000FD")==1 && log.size()>=2 && log.substr(log.size()-2)=="\r\n");
    const auto firstFatal=log.find("[crash] 0xC0000005");
    CHECK(firstFatal<overflow && readFile(g_crashHookPath)==startup+log.substr(firstFatal,overflow-firstFatal));
    for (const char* s: {"read=0x00000028","write=0x00000028","execute=0x00000028",
                         "0xC000001D","ed=2 screen=20 online_phase=6 css_site=0x0007EC0A",
                         "css_seat=2 local_port=1 rollback_active=0",
                         "rollback_active=1 rollback_site=0x00109B6A step=314 silent=1 speculative=1",
                         ".exe+0x","esp=0x","ebp=0x","eax=0x00000001","ebx=0x00000002",
                         "ecx=0x00000003","edx=0x00000004","esi=0x00000005","edi=0x00000006"})
        CHECK(log.find(s)!=std::string::npos);
    clearOnline();
    CHECK(!phase && !cssSite && !cssSeat && !port && !rollback && !site && !frame && !silent &&
          !speculative && screen==20 && storyEdition==2);
    CrashBuf full{};
    full.put(std::string(5000,'x').c_str());
    full.hex32(42);
    full.dec(42);
    full.finish();
    CHECK(full.len==sizeof(full.data) && !memcmp(full.data+full.len-2,"\r\n",2));
    CHECK(SetUnhandledExceptionFilter(previous)==onUnhandledCrash);
    CHECK(RemoveVectoredExceptionHandler(g_overflowHandler));
    std::puts("PASS filter chain, 8 unique local AVs, external AV/C++ silence, compact overflow, CRLF and snapshots");
}

FILETIME offsetFileTime(const FILETIME& base, uint64_t delta, bool subtract) noexcept {
    const uint64_t value = (static_cast<uint64_t>(base.dwHighDateTime) << 32) |
                           static_cast<uint64_t>(base.dwLowDateTime);
    const uint64_t shifted = subtract ? (value - delta) : (value + delta);
    FILETIME out{};
    out.dwLowDateTime = static_cast<DWORD>(shifted & 0xFFFFFFFFull);
    out.dwHighDateTime = static_cast<DWORD>(shifted >> 32);
    return out;
}

void writeTextFile(const wchar_t* path, const std::string& content) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    CHECK(out.good());
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    CHECK(out.good());
}

void setLastWriteTime(const wchar_t* path, const FILETIME& ft) {
    HANDLE file = CreateFileW(path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    CHECK(file != INVALID_HANDLE_VALUE);
    CHECK(SetFileTime(file, nullptr, nullptr, &ft) != FALSE);
    CloseHandle(file);
}

void logRetention() {
    using namespace mbaa::log;

    // 1. isExpired boundary and unsigned underflow checks.
    FILETIME nowUtc{};
    GetSystemTimeAsFileTime(&nowUtc);
    const FILETIME futureFt = offsetFileTime(nowUtc, 10ull * 10000000ull, false);
    const FILETIME justFreshFt = offsetFileTime(nowUtc, kMaxAgeFileTime - 1ull, true);
    const FILETIME exactLimitFt = offsetFileTime(nowUtc, kMaxAgeFileTime, true);
    const FILETIME expiredFt = offsetFileTime(nowUtc, kMaxAgeFileTime + 3600ull * 10000000ull, true);
    CHECK(!isExpired(futureFt, nowUtc));
    CHECK(!isExpired(nowUtc, nowUtc));
    CHECK(!isExpired(justFreshFt, nowUtc));
    CHECK(isExpired(exactLimitFt, nowUtc));
    CHECK(isExpired(expiredFt, nowUtc));
    CHECK(!isExpired(expiredFt, nowUtc, 0u));

    // 2. maintainFile: missing, directory, expired, fresh small, oversized tail-trim and no-newline reset.
    const auto dir = std::wstring(modDirectory) + L"retention";
    CHECK(CreateDirectoryW(dir.c_str(), nullptr));
    CHECK(!maintainFile((dir + L"\\missing.log").c_str(), 1024u));

    const auto subDir = dir + L"\\subdir";
    CHECK(CreateDirectoryW(subDir.c_str(), nullptr));
    CHECK(!maintainFile(subDir.c_str(), 1u));
    CHECK(isDirectory(subDir.c_str()));

    const auto expiredPath = dir + L"\\expired.log";
    writeTextFile(expiredPath.c_str(), "stale entry\r\n");
    setLastWriteTime(expiredPath.c_str(), expiredFt);
    CHECK(maintainFile(expiredPath.c_str(), 4096u));
    CHECK(GetFileAttributesW(expiredPath.c_str()) == INVALID_FILE_ATTRIBUTES);

    const auto freshPath = dir + L"\\fresh.log";
    writeTextFile(freshPath.c_str(), "fresh entry\r\n");
    CHECK(!maintainFile(freshPath.c_str(), 4096u));
    CHECK(readFile(freshPath.c_str()) == "fresh entry\r\n");

    const auto oversizedPath = dir + L"\\oversized.log";
    std::string lines;
    lines.reserve(200u * 30u);
    for (unsigned i = 0; i < 200u; ++i) {
        char row[32];
        const int n = std::snprintf(row, sizeof(row), "line_%04u_payload_0123456789\r\n", i);
        CHECK(n == 30);
        lines.append(row, static_cast<size_t>(n));
    }
    writeTextFile(oversizedPath.c_str(), lines);
    CHECK(maintainFile(oversizedPath.c_str(), 4096u));
    const auto trimmed = readFile(oversizedPath.c_str());
    CHECK(!trimmed.empty() && trimmed.size() < 4096u && trimmed.size() <= 2048u);
    CHECK(trimmed.compare(0, 5, "line_") == 0);
    CHECK(trimmed.size() >= 30u &&
          trimmed.compare(trimmed.size() - 30u, 30u, "line_0199_payload_0123456789\r\n") == 0);

    const auto noNewlinePath = dir + L"\\no_newline.log";
    writeTextFile(noNewlinePath.c_str(), std::string(5000u, 'X'));
    CHECK(maintainFile(noNewlinePath.c_str(), 4096u));
    CHECK(readFile(noNewlinePath.c_str()).size() < 4096u);

    // 3. maintainAll: normalizes missing trailing slash, sweeps top-level *.log.old/*.log.bak only, never touches Saves/.
    const auto allDir = dir + L"\\all";
    const auto savesDir = allDir + L"\\Saves";
    CHECK(CreateDirectoryW(allDir.c_str(), nullptr));
    CHECK(CreateDirectoryW(savesDir.c_str(), nullptr));
    const auto allHook = allDir + L"\\hook.log";
    const auto allCrash = allDir + L"\\crash.log";
    const auto allTelemetry = allDir + L"\\rollback_telemetry.log";
    const auto staleOld = allDir + L"\\stale.log.old";
    const auto staleBak = allDir + L"\\stale.log.bak";
    const auto recentOld = allDir + L"\\recent.log.old";
    const auto savesOld = savesDir + L"\\old.log.old";

    writeTextFile(allHook.c_str(), "expired hook\r\n");
    setLastWriteTime(allHook.c_str(), expiredFt);
    writeTextFile(allCrash.c_str(), "fresh crash\r\n");
    std::string telemetryLines;
    const std::string telemetryRow = "{\"event\":\"lobby_rtt\",\"ping_ms\":12}\n";
    telemetryLines.reserve(kTelemetryLogMaxBytes + 4096u);
    while (telemetryLines.size() < kTelemetryLogMaxBytes + 2048u) {
        telemetryLines += telemetryRow;
    }
    writeTextFile(allTelemetry.c_str(), telemetryLines);
    writeTextFile(staleOld.c_str(), "old\r\n");
    setLastWriteTime(staleOld.c_str(), expiredFt);
    writeTextFile(staleBak.c_str(), "bak\r\n");
    setLastWriteTime(staleBak.c_str(), expiredFt);
    writeTextFile(recentOld.c_str(), "keep\r\n");
    writeTextFile(savesOld.c_str(), "save\r\n");
    setLastWriteTime(savesOld.c_str(), expiredFt);

    maintainAll(allDir.c_str());
    CHECK(GetFileAttributesW(allHook.c_str()) == INVALID_FILE_ATTRIBUTES);
    CHECK(readFile(allCrash.c_str()) == "fresh crash\r\n");
    const auto keptTelemetry = readFile(allTelemetry.c_str());
    CHECK(!keptTelemetry.empty() && keptTelemetry.size() < kTelemetryLogMaxBytes);
    CHECK(keptTelemetry.compare(0, telemetryRow.size(), telemetryRow) == 0);
    CHECK(GetFileAttributesW(staleOld.c_str()) == INVALID_FILE_ATTRIBUTES);
    CHECK(GetFileAttributesW(staleBak.c_str()) == INVALID_FILE_ATTRIBUTES);
    CHECK(readFile(recentOld.c_str()) == "keep\r\n");
    CHECK(readFile(savesOld.c_str()) == "save\r\n");

    // 4. appendBoundedNoHeap: caps crash.log strictly under maxBytes with zero heap allocations.
    char entries[20][100];
    for (unsigned i = 0; i < 20u; ++i) {
        std::memset(entries[i], 'x', sizeof(entries[i]));
        const int prefix = std::snprintf(entries[i], sizeof(entries[i]), "entry_%02u_", i);
        CHECK(prefix == 9);
        entries[i][9] = 'x';
        entries[i][98] = '\r';
        entries[i][99] = '\n';
    }
    const auto capPath = dir + L"\\cap_crash.log";
    constexpr DWORD kSmallCap = 1024u;
    {
        HeapCountScope heapGuard;
        for (unsigned i = 0; i < 20u; ++i) {
            CHECK(appendBoundedNoHeap(capPath.c_str(), entries[i],
                                      static_cast<DWORD>(sizeof(entries[i])), kSmallCap));
        }
    }
    CHECK(allocations.load() == 0u);
    const auto capLog = readFile(capPath.c_str());
    CHECK(capLog.size() == 1000u && capLog.size() < kSmallCap);
    CHECK(capLog.find("entry_00_") == std::string::npos);
    CHECK(capLog.find("entry_10_") == 0u);
    CHECK(capLog.find("entry_19_") == 900u);
    CHECK(appendBoundedNoHeap(capPath.c_str(), entries[0],
                              static_cast<DWORD>(sizeof(entries[0])), kSmallCap));
    const auto wrappedLog = readFile(capPath.c_str());
    CHECK(wrappedLog.size() == 100u && wrappedLog.size() < kSmallCap);
    CHECK(wrappedLog.compare(0, 9, "entry_00_") == 0);
    CHECK(!appendBoundedNoHeap(subDir.c_str(), entries[0],
                               static_cast<DWORD>(sizeof(entries[0])), kSmallCap));
    CHECK(isDirectory(subDir.c_str()));

    // 5. logLine(): stays bounded under kHookLogMaxBytes and resets expired hook.log.
    wchar_t savedModDir[MAX_PATH]{};
    CHECK(wcscpy_s(savedModDir, modDirectory) == 0);
    const auto hookDir = dir + L"\\hook_bound\\";
    CHECK(CreateDirectoryW(hookDir.c_str(), nullptr));
    CHECK(wcscpy_s(modDirectory, hookDir.c_str()) == 0);
    std::string bigLine(4096u, 'a');
    bigLine[4094] = '\r';
    bigLine[4095] = '\n';
    for (unsigned i = 0; i < 80u; ++i) {
        char tag[16];
        const int n = std::snprintf(tag, sizeof(tag), "hook_%03u_", i);
        CHECK(n == 9);
        std::memcpy(bigLine.data(), tag, 9u);
        logLine(bigLine.c_str());
    }
    const auto hookPath = hookDir + L"hook.log";
    const auto hookLog = readFile(hookPath.c_str());
    CHECK(!hookLog.empty() && hookLog.size() < kHookLogMaxBytes);
    CHECK(hookLog.find("hook_000_") == std::string::npos);
    CHECK(hookLog.find("hook_079_") != std::string::npos);
    CHECK(hookLog.compare(0, 5, "hook_") == 0);
    setLastWriteTime(hookPath.c_str(), expiredFt);
    logLine("fresh_after_expiry\r\n");
    CHECK(readFile(hookPath.c_str()) == "fresh_after_expiry\r\n");
    CHECK(wcscpy_s(modDirectory, savedModDir) == 0);

    // 6. Exact capacity boundary: maxBytes - 1 + 91 must trim and stay <= maxBytes;
    //    maxBytes - 1 + 1 must fit without trimming.
    {
        constexpr DWORD kCap = 2048u;
        const auto exactPath = dir + L"\\exact_cap.log";
        std::string seed;
        while (seed.size() + 32u <= kCap - 1u) {
            seed += "seed_line_01234567890123456789\r\n";
        }
        seed.append((kCap - 1u) - seed.size(), 'z');
        CHECK(seed.size() == kCap - 1u);
        writeTextFile(exactPath.c_str(), seed);

        CHECK(appendBounded(exactPath.c_str(), "\n", 1u, kCap));
        CHECK(readFile(exactPath.c_str()).size() == kCap);

        const std::string rec91 =
            "{\"event\":\"abort_rx\",\"seat\":0,\"value\":0,\"revision\":0,\"frame\":0,"
            "\"rb_count\":0,\"peak_depth\":0}\n";
        CHECK(rec91.size() == 91u);
        writeTextFile(exactPath.c_str(), seed);
        CHECK(appendBounded(exactPath.c_str(), rec91.data(), static_cast<DWORD>(rec91.size()),
                            kCap));
        const auto after = readFile(exactPath.c_str());
        CHECK(after.size() <= kCap);
        CHECK(after.size() >= rec91.size() &&
              after.compare(after.size() - rec91.size(), rec91.size(), rec91) == 0);
    }

    // 7. Exclusive write sharing conflict: concurrent writer blocks appendBounded,
    //    appendBoundedNoHeap, and maintainFile immediately without corrupting the file.
    {
        const auto busyPath = dir + L"\\busy.log";
        const std::string initial(2048u, 'B');
        writeTextFile(busyPath.c_str(), initial);
        HANDLE lock = CreateFileW(busyPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        CHECK(lock != INVALID_HANDLE_VALUE);
        CHECK(!appendBounded(busyPath.c_str(), "race\r\n", 6u, 4096u));
        CHECK(!appendBoundedNoHeap(busyPath.c_str(), "race\r\n", 6u, 4096u));
        CHECK(!maintainFile(busyPath.c_str(), 1024u));
        CloseHandle(lock);
        CHECK(readFile(busyPath.c_str()) == initial);
        CHECK(appendBoundedNoHeap(busyPath.c_str(), "ok\r\n", 4u, 4096u));
        CHECK(readFile(busyPath.c_str()).size() == initial.size() + 4u);
    }

    // 8. Trim I/O error preservation: blocked temp file or failing stream write NEVER wipes
    //    the original log and NEVER appends unchecked past maxBytes.
    {
        const auto ioPath = dir + L"\\io_preserve.log";
        const auto blockedTmp = ioPath + L".tmp";
        std::string orig;
        for (unsigned i = 0; i < 100u; ++i) {
            orig += "preserve_this_valid_history_row\n";
        }
        CHECK(orig.size() == 3200u);
        writeTextFile(ioPath.c_str(), orig);
        CHECK(CreateDirectoryW(blockedTmp.c_str(), nullptr));
        CHECK(!maintainFile(ioPath.c_str(), 2048u));
        CHECK(readFile(ioPath.c_str()) == orig);
        CHECK(!appendBounded(ioPath.c_str(), "overflow\n", 9u, 2048u));
        CHECK(readFile(ioPath.c_str()) == orig);
        CHECK(RemoveDirectoryW(blockedTmp.c_str()) != FALSE);

        // Direct stream write failure against an invalid destination handle.
        HANDLE src = CreateFileW(ioPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                 OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        CHECK(src != INVALID_HANDLE_VALUE);
        CHECK(!detail::trimStreamToFile(src, orig.size(), 1024u, INVALID_HANDLE_VALUE, nullptr, 0u));
        CloseHandle(src);
        CHECK(readFile(ioPath.c_str()) == orig);

        // Once the temp obstruction is removed, normal temp-file trim succeeds cleanly.
        CHECK(maintainFile(ioPath.c_str(), 2048u));
        const auto okTrim = readFile(ioPath.c_str());
        CHECK(!okTrim.empty() && okTrim.size() <= 1024u &&
              okTrim.compare(0, 32u, "preserve_this_valid_history_row\n") == 0);

        // Expired reset preserves original if temp commit is obstructed; VEH overflow stays
        // self-contained without needing a sibling temp file.
        const auto expPreserve = dir + L"\\exp_preserve.log";
        const auto expBlockedTmp = expPreserve + L".tmp";
        const std::string expOrig = "do_not_zero_on_expired_commit_failure\r\n";
        writeTextFile(expPreserve.c_str(), expOrig);
        setLastWriteTime(expPreserve.c_str(), expiredFt);
        CHECK(CreateDirectoryW(expBlockedTmp.c_str(), nullptr));
        CHECK(!appendBounded(expPreserve.c_str(), "new\r\n", 5u, 4096u));
        CHECK(readFile(expPreserve.c_str()) == expOrig);
        CHECK(RemoveDirectoryW(expBlockedTmp.c_str()) != FALSE);
        CHECK(appendBoundedNoHeap(expPreserve.c_str(), "overflow_crash\r\n", 16u, 16u));
        CHECK(readFile(expPreserve.c_str()) == "overflow_crash\r\n");
    }

    // 9. Commit-gate serialization: holding the per-file gate blocks VEH immediately without
    //    overwriting or racing a commit window, while crash.log remains unblocked by hook.log.
    {
        const auto gateDir = dir + L"\\gate";
        CHECK(CreateDirectoryW(gateDir.c_str(), nullptr));
        const auto gateHook = gateDir + L"\\hook.log";
        const auto gateCrash = gateDir + L"\\crash.log";
        writeTextFile(gateHook.c_str(), "before_gate\r\n");
        const size_t hookSlot = detail::slotIndexForPath(gateHook.c_str());
        CHECK(InterlockedCompareExchange(&detail::g_slots[hookSlot].gate, 1, 0) == 0);
        CHECK(!appendBoundedNoHeap(gateHook.c_str(), "raced\r\n", 7u, 4096u));
        CHECK(appendBoundedNoHeap(gateCrash.c_str(), "crash_ok\r\n", 10u, 4096u));
        InterlockedExchange(&detail::g_slots[hookSlot].gate, 0);
        CHECK(readFile(gateHook.c_str()) == "before_gate\r\n");
        CHECK(readFile(gateCrash.c_str()) == "crash_ok\r\n");
    }

    // 10. Expired *.log.tmp sweep, non-disk guard, junctioned mod folder compatibility,
    //     and leaf file symlink refusal.
    {
        const auto staleTmp = allDir + L"\\stale.log.tmp";
        writeTextFile(staleTmp.c_str(), "leftover\n");
        setLastWriteTime(staleTmp.c_str(), expiredFt);
        maintainAll(allDir.c_str());
        CHECK(GetFileAttributesW(staleTmp.c_str()) == INVALID_FILE_ATTRIBUTES);

        HANDLE nul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (nul != INVALID_HANDLE_VALUE) {
            CHECK(!detail::isRegularFileHandle(nul));
            CloseHandle(nul);
        }

        // Players frequently relocate Steam/mod folders via NTFS junctions (mklink /J);
        // logging inside a junctioned parent folder must work normally.
        const auto jTargetDir = dir + L"\\junction_target";
        const auto jLinkDir = dir + L"\\junction_parent";
        CHECK(CreateDirectoryW(jTargetDir.c_str(), nullptr));
        {
            std::wstring cmd = L"cmd.exe /c mklink /J \"" + jLinkDir + L"\" \"" + jTargetDir + L"\"";
            STARTUPINFOW si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            CHECK(CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                                 nullptr, nullptr, &si, &pi));
            const DWORD waited = WaitForSingleObject(pi.hProcess, 5000);
            DWORD exitCode = 1;
            CHECK(waited == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &exitCode) &&
                  exitCode == 0u);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
        const DWORD jAttrs = GetFileAttributesW(jLinkDir.c_str());
        CHECK(jAttrs != INVALID_FILE_ATTRIBUTES && (jAttrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0u);
        const auto jHook = jLinkDir + L"\\hook.log";
        CHECK(appendBounded(jHook.c_str(), "junction_ok\r\n", 13u, 4096u));
        CHECK(readFile((jTargetDir + L"\\hook.log").c_str()) == "junction_ok\r\n");
        CHECK(appendBoundedNoHeap(jHook.c_str(), "veh_ok\r\n", 8u, 4096u));
        CHECK(readFile((jTargetDir + L"\\hook.log").c_str()) == "junction_ok\r\nveh_ok\r\n");
        CHECK(maintainFile(jHook.c_str(), 20u));
        CHECK(readFile((jTargetDir + L"\\hook.log").c_str()) == "veh_ok\r\n");
        CHECK(RemoveDirectoryW(jLinkDir.c_str()) != FALSE);

        // Leaf file symlink refusal (when unprivileged symlinks are allowed).
        const auto targetPath = dir + L"\\outside_target.txt";
        const std::string sentinel = "DO_NOT_MODIFY_TARGET_OUTSIDE_LOG_DIR_0123456789\r\n";
        writeTextFile(targetPath.c_str(), sentinel);
        const auto linkPath = dir + L"\\symlink_hook.log";
        constexpr DWORD kSymFlag = 0x2u; // SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE
        if (CreateSymbolicLinkW(linkPath.c_str(), targetPath.c_str(), kSymFlag) != FALSE) {
            CHECK(!maintainFile(linkPath.c_str(), 16u));
            CHECK(!appendBounded(linkPath.c_str(), "bad\r\n", 5u, 16u));
            CHECK(!appendBoundedNoHeap(linkPath.c_str(), "bad\r\n", 5u, 16u));
            CHECK(readFile(targetPath.c_str()) == sentinel);
            DeleteFileW(linkPath.c_str());
        }
    }

    std::puts("PASS log retention (7-day expiry, size bounds, Saves isolation, commit gate, temp-trim preservation, junction compat)");
}
}
int wmain(int argc, wchar_t** argv) {
    wchar_t exe[MAX_PATH]{}, temp[MAX_PATH]{};
    const DWORD exeLen = GetModuleFileNameW(nullptr,exe,MAX_PATH);
    CHECK(exeLen && exeLen < MAX_PATH);
    if (argc==3) return child(exe,argv[1],argv[2]);
    const DWORD tempLen = GetTempPathW(MAX_PATH,temp);
    CHECK(tempLen && tempLen < MAX_PATH);
    CHECK(swprintf_s(modDirectory,L"%sfatal_%lu_%llu\\",temp,GetCurrentProcessId(),GetTickCount64())>0);
    CHECK(CreateDirectoryW(modDirectory,nullptr));
    std::printf("logs=%ls\n",modDirectory);
    for (auto mode : {L"fatal",L"replaced",L"mod",L"blocked"}) runChild(exe,mode);
    synthetic();
    logRetention();
    std::error_code cleanupEc;
    std::filesystem::remove_all(modDirectory, cleanupEc);
    return 0;
}
#endif
