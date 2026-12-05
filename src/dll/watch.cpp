// Debug: PAGE_GUARD watcher logging unique EIPs that touch a memory range.
#include "gml.h"
#include <set>
static uintptr_t s_lo, s_hi, s_page; static SIZE_T s_len;
static std::set<uintptr_t> s_seen; static volatile LONG s_active;
static LONG CALLBACK Veh(EXCEPTION_POINTERS* e) {
    DWORD code = e->ExceptionRecord->ExceptionCode;
    if (code == STATUS_GUARD_PAGE_VIOLATION && s_active) {
        uintptr_t addr = e->ExceptionRecord->ExceptionInformation[1];
        if (addr >= s_lo && addr < s_hi) {
            uintptr_t eip = e->ContextRecord->Eip - g_base + 0x400000;
            if (s_seen.insert(eip).second && s_seen.size() < 200) Log("WATCH eip=%08x addr+%x", (unsigned)eip, (unsigned)(addr - s_lo));
        }
        e->ContextRecord->EFlags |= 0x100; // single step to re-arm
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (code == STATUS_SINGLE_STEP && s_active) {
        DWORD old; VirtualProtect((void*)s_page, s_len, PAGE_READWRITE | PAGE_GUARD, &old);
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
void WatchRange(void* p, size_t n) {
    s_lo = (uintptr_t)p; s_hi = s_lo + n;
    s_page = s_lo & ~0xFFF; s_len = ((s_hi + 0xFFF) & ~0xFFF) - s_page;
    AddVectoredExceptionHandler(1, Veh);
    s_active = 1;
    DWORD old; VirtualProtect((void*)s_page, s_len, PAGE_READWRITE | PAGE_GUARD, &old);
    Log("watching %p..%p", p, (void*)s_hi);
}
