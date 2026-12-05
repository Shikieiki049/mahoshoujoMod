// DredMod: crash breadcrumbs. abort() in the runner ends in __fastfail (no exception handler sees it), so its
// entry is hooked; access violations and C++ exceptions are caught first-chance by a vectored handler.
// Each logs a stack scan: exe code addresses as static VAs (0x400000-based, for yydis) and DLL code as
// "dll+RVA" (symbolise with build/d3dx9_43.map or llvm-addr2line on the unstripped build).
#include "gml.h"
#include "MinHook.h"
#include <stdio.h>

#include <dbghelp.h>
#include <string>
static uintptr_t s_dllLo, s_dllHi;
static volatile DWORD s_lastExc;   // tick of the last logged exception
extern std::string g_modDir;
static void StackLog(const char* tag, uintptr_t* sp) {
    char b[1400]; int m = snprintf(b, sizeof b, "CRASH %s stack:", tag); int n = 0;
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery(sp, &mi, sizeof mi)) return;
    uintptr_t* top = (uintptr_t*)((char*)mi.BaseAddress + mi.RegionSize);
    for (uintptr_t* p = sp; p < top && n < 48 && m < 1350; p++) {
        uintptr_t v = *p;
        if (v > g_base + 0x1000 && v < g_base + 0xE00000) { m += snprintf(b + m, sizeof b - m, " %x", (unsigned)(v - g_base + 0x400000)); n++; }
        else if (v > s_dllLo + 0x1000 && v < s_dllHi) { m += snprintf(b + m, sizeof b - m, " dll+%x", (unsigned)(v - s_dllLo)); n++; }
    }
    Log("%s", b);
}

static bool WriteDump(const char* file) {
    std::string f = g_modDir + file;
    HANDLE h = CreateFileA(f.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    BOOL ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), h, MiniDumpWithIndirectlyReferencedMemory, nullptr, nullptr, nullptr);
    CloseHandle(h); return ok != FALSE;
}
typedef void (__cdecl* AbortFn)();
static AbortFn o_Abort;
static void __cdecl h_Abort() {
    Log("CRASH: abort() called (unhandled C++ exception / runtime abort)");
    Log("CRASH: abort dump %s", WriteDump("abort_crash.dmp") ? "written (DredMod\abort_crash.dmp)" : "failed");
    StackLog("abort", (uintptr_t*)__builtin_frame_address(0));
    o_Abort();
}

static LONG CALLBACK CrashVeh(EXCEPTION_POINTERS* e) {
    DWORD code = e->ExceptionRecord->ExceptionCode;
    // every error-severity code (access violation, divide by zero, illegal instruction, stack overflow, in-page
    // error...) and C++ exceptions; informational codes (thread names, debug strings) are skipped
    if (code < 0xC0000000 && code != 0xE06D7363) return EXCEPTION_CONTINUE_SEARCH;
    static volatile LONG logs;
    if (InterlockedIncrement(&logs) > 12) return EXCEPTION_CONTINUE_SEARCH;
    s_lastExc = GetTickCount();
    uintptr_t eip = e->ContextRecord->Eip;
    char where[48];
    if (eip >= g_base && eip < g_base + 0xE00000) snprintf(where, sizeof where, "exe %x", (unsigned)(eip - g_base + 0x400000));
    else if (eip >= s_dllLo && eip < s_dllHi) snprintf(where, sizeof where, "dll+%x", (unsigned)(eip - s_dllLo));
    else snprintf(where, sizeof where, "%p", (void*)eip);
    Log("CRASH: exception %08lx at %s (first chance; addr %p)", code, where,
        e->ExceptionRecord->NumberParameters > 1 ? (void*)e->ExceptionRecord->ExceptionInformation[1] : nullptr);
    StackLog("exc", (uintptr_t*)e->ContextRecord->Esp);
    return EXCEPTION_CONTINUE_SEARCH;
}

// a run that just vanished (no exception logged, no WER dump) went out through ExitProcess/TerminateProcess:
// log who called it
typedef VOID (WINAPI* ExitProcessFn)(UINT);
static ExitProcessFn o_ExitProcess;
// an exit within 10 s of a logged exception is the runner bailing out of a crash: keep a minidump of it
static void ExitDump(const char* tag) {
    if (!s_lastExc || GetTickCount() - s_lastExc > 10000) return;
    std::string f = g_modDir + "exit_crash.dmp";
    HANDLE h = CreateFileA(f.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    BOOL ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), h, MiniDumpWithIndirectlyReferencedMemory, nullptr, nullptr, nullptr);
    CloseHandle(h); Log("EXIT: %s after an exception -> %s %s", tag, f.c_str(), ok ? "written" : "failed");
}
static VOID WINAPI h_ExitProcess(UINT code) {
    Log("EXIT: ExitProcess(%u)", code);
    StackLog("exit", (uintptr_t*)__builtin_frame_address(0));
    ExitDump("ExitProcess");
    o_ExitProcess(code);
}
typedef BOOL (WINAPI* TerminateProcessFn)(HANDLE, UINT);
static TerminateProcessFn o_TerminateProcess;
static BOOL WINAPI h_TerminateProcess(HANDLE h, UINT code) {
    if (h == GetCurrentProcess() || GetProcessId(h) == GetCurrentProcessId()) {
        Log("EXIT: TerminateProcess(self, %u)", code);
        StackLog("term", (uintptr_t*)__builtin_frame_address(0));
        ExitDump("TerminateProcess");
    }
    return o_TerminateProcess(h, code);
}

void CrashInit() {
    HMODULE me = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&CrashInit, &me);
    if (me) {
        IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)((char*)me + ((IMAGE_DOS_HEADER*)me)->e_lfanew);
        s_dllLo = (uintptr_t)me; s_dllHi = s_dllLo + nt->OptionalHeader.SizeOfImage;
    }
    AddVectoredExceptionHandler(0, CrashVeh);
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    void* ep = k32 ? (void*)GetProcAddress(k32, "ExitProcess") : nullptr;
    void* tp = k32 ? (void*)GetProcAddress(k32, "TerminateProcess") : nullptr;
    int ex = 0;
    if (ep && MH_CreateHook(ep, (void*)h_ExitProcess, (void**)&o_ExitProcess) == MH_OK && MH_EnableHook(ep) == MH_OK) ex++;
    if (tp && MH_CreateHook(tp, (void*)h_TerminateProcess, (void**)&o_TerminateProcess) == MH_OK && MH_EnableHook(tp) == MH_OK) ex++;
    Log("CRASH: %d/2 exit hooks", ex);   // last in the chain: after the runner's own handlers had their look
    // abort(): call _get_abort_behavior-like helper; test; je; push 0x16; call raise
    void* t = (void*)(g_base + 0xD6FE48);
    const unsigned char* b = (const unsigned char*)t;
    if (b[0] == 0xE8 && b[5] == 0x85 && b[6] == 0xC0 && b[7] == 0x74 && b[9] == 0x6A && b[10] == 0x16 &&
        MH_CreateHook(t, (void*)h_Abort, (void**)&o_Abort) == MH_OK && MH_EnableHook(t) == MH_OK) Log("CRASH: abort hook ok");
    else Log("CRASH: abort hook unavailable");
}
