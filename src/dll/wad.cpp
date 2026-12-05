// Redirect the embedded data.win (FORM in .data) to DredMod\data.win loaded on the heap.
#include "gml.h"
#include <stdio.h>
#include <string>
static const uintptr_t RVA_LOADER_IMM = 0xB16B98;  // mov dword [eax], imm32 (WAD pointer)
static const uintptr_t RVA_WAD_DESC = 0xEDA0A4;    // { uint32 size; void* ptr; }
static const uintptr_t VA_FORM = 0x012DDC14, IMAGE_BASE = 0x400000;
static const uint32_t ORIG_SIZE = 0x6B9BDC;

bool RedirectWad(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) { Log("no %s -> using embedded data.win", path.c_str()); return false; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    void* buf = VirtualAlloc(nullptr, n + 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    bool ok = buf && fread(buf, 1, n, f) == (size_t)n; fclose(f);
    if (!ok || memcmp(buf, "FORM", 4) != 0 || *(uint32_t*)((char*)buf + 4) + 8 != (uint32_t)n) {
        Log("mod data.win invalid -> embedded"); return false;
    }
    uintptr_t form = VA_FORM - IMAGE_BASE + g_base;
    uint32_t* imm = (uint32_t*)(g_base + RVA_LOADER_IMM);
    uint32_t* desc = (uint32_t*)(g_base + RVA_WAD_DESC);
    if (*imm != form || desc[0] != ORIG_SIZE || desc[1] != form) {
        Log("WAD signature mismatch (imm=%08x size=%08x ptr=%08x) -> embedded", *imm, desc[0], desc[1]);
        return false;
    }
    DWORD old;
    VirtualProtect(imm, 4, PAGE_EXECUTE_READWRITE, &old); *imm = (uint32_t)(uintptr_t)buf; VirtualProtect(imm, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), imm, 4);
    desc[0] = (uint32_t)n; desc[1] = (uint32_t)(uintptr_t)buf;
    Log("data.win redirected to %s (%ld bytes)", path.c_str(), n);
    return true;
}
