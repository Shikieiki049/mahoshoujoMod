// DredMod: character creation "class" stat column for the Magical Girl.
// Menu Draw_73 hard-codes that column per stat row (e.g. ENG row: class 102 -> +1, class 101 -> +2), so a mod
// class always shows +0. The ENG row's merge point (after both checks, VA 0xc03488) is redirected to a cave
// that runs the replaced instruction, then sets the row value to the Magical Girl's start ENG bonus when
// global.PlayerClass (the RValue at [esp+0x3fc]) is our class. Byte-checked; on mismatch the menu stays vanilla.
#include "gml.h"
#include <string.h>

extern "C" {
double g_ssMgClass = -1, g_ssMgEng = 3;
uintptr_t g_ssBack, g_ssFree;
}
// The cave runs inside Menu Draw_73's frame: esp offsets are that function's.
__attribute__((naked)) static void EngRowCave() {
    asm volatile(
        ".intel_syntax noprefix\n"
        "mov dword ptr [esp + 0xa670], 0x149\n"          // replaced instruction
        "mov eax, dword ptr [esp + 0x3fc]\n"
        "test eax, eax\n"
        "jz 1f\n"
        "cmp dword ptr [eax + 0xc], 0\n"                 // VALUE_REAL only
        "jne 1f\n"
        "movsd xmm0, qword ptr [eax]\n"
        "ucomisd xmm0, qword ptr [_g_ssMgClass]\n"
        "jp 1f\n"
        "jne 1f\n"
        "mov eax, dword ptr [esp + 0xa534]\n"            // free the old row value like the game does
        "add eax, 0xffffff\n"
        "test eax, 0xfffffc\n"
        "jne 2f\n"
        "lea eax, [esp + 0xa528]\n"
        "mov dword ptr [esp], eax\n"
        "call dword ptr [_g_ssFree]\n"
        "2:\n"
        "movsd xmm0, qword ptr [_g_ssMgEng]\n"
        "mov dword ptr [esp + 0xa534], 0\n"
        "movsd qword ptr [esp + 0xa528], xmm0\n"
        "1:\n"
        "jmp dword ptr [_g_ssBack]\n"
        ".att_syntax prefix\n");
}

void StartStatsInit(int mgClass, int startEng) {
    g_ssMgClass = mgClass; g_ssMgEng = startEng;
    unsigned char* site = (unsigned char*)(g_base + (0xc03488 - 0x400000));
    static const unsigned char want[11] = {0xc7, 0x84, 0x24, 0x70, 0xa6, 0x00, 0x00, 0x49, 0x01, 0x00, 0x00};
    static const unsigned char after[7] = {0x8b, 0x84, 0x24, 0xfc, 0x03, 0x00, 0x00};
    if (memcmp(site, want, 11) != 0 || memcmp(site + 11, after, 7) != 0) { Log("STARTSTATS: unexpected bytes -> creation screen shows +0"); return; }
    g_ssBack = (uintptr_t)site + 11;
    g_ssFree = g_base + (0x403e10 - 0x400000);
    DWORD old;
    VirtualProtect(site, 11, PAGE_EXECUTE_READWRITE, &old);
    site[0] = 0xE9; int32_t rel = (int32_t)((uintptr_t)&EngRowCave - ((uintptr_t)site + 5)); memcpy(site + 1, &rel, 4);
    memset(site + 5, 0x90, 6);
    VirtualProtect(site, 11, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 11);
    Log("STARTSTATS: creation screen ENG +%d for class %d", startEng, mgClass);
}
