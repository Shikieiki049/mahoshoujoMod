// DredMod debug-only: GML call tracer. Hooks every script/event in the script table (that is not hooked
// already) and keeps a stack of the names currently running, so a GML runtime error can be attributed to
// the exact script. Enabled only by the autotest command "trace 1" (debug builds of a run, never by default).
#include "gml.h"
#include "MinHook.h"
#include <utility>
#include <string.h>
#include <stdio.h>

extern void* ScriptByIndex(int i, const char** name);
typedef void (__cdecl* EventFn)(void* self, void* other);
enum { kMax = 4000 };
static void* s_orig[kMax];
static const char* s_name[kMax];
static const char* s_stack[256];
static int s_depth;

template <int I> static RValue* __cdecl TrScript(void* s, void* o, RValue* r, int c, RValue** a) {
    if (s_depth < 256) s_stack[s_depth] = s_name[I];
    s_depth++;
    RValue* x = ((GmlScript)s_orig[I])(s, o, r, c, a);
    s_depth--;
    return x;
}
template <int I> static void __cdecl TrEvent(void* s, void* o) {
    if (s_depth < 256) s_stack[s_depth] = s_name[I];
    s_depth++;
    ((EventFn)s_orig[I])(s, o);
    s_depth--;
}
template <int... I> static constexpr void* const* ScriptTable(std::integer_sequence<int, I...>) {
    static void* const t[] = {(void*)&TrScript<I>...}; return t;
}
template <int... I> static constexpr void* const* EventTable(std::integer_sequence<int, I...>) {
    static void* const t[] = {(void*)&TrEvent<I>...}; return t;
}

// for events hooked elsewhere (the tracer cannot hook them twice)
void TracePush(const char* n) { if (s_depth < 256) s_stack[s_depth] = n - 4 + 4; s_depth++; }
void TracePop() { if (s_depth > 0) s_depth--; }
void TraceDump() {
    if (!s_depth) return;
    char b[1500]; int m = snprintf(b, sizeof b, "GML TRACE (depth %d):", s_depth);
    for (int i = 0; i < s_depth && i < 256 && m < 1400; i++) m += snprintf(b + m, sizeof b - m, " > %s", s_stack[i] ? (strncmp(s_stack[i], "gml_", 4) ? s_stack[i] : s_stack[i] + 4) : "?");
    Log("%s", b);
}
void TraceInit() {
    static bool done; if (done) return; done = true;
    void* const* ts = ScriptTable(std::make_integer_sequence<int, kMax>{});
    void* const* te = EventTable(std::make_integer_sequence<int, kMax>{});
    int n = 0, skip = 0;
    for (int i = 0; i < kMax; i++) {
        const char* nm = nullptr; void* fn = ScriptByIndex(i, &nm);
        if (!fn) break;
        s_name[i] = nm;
        bool ev = strncmp(nm, "gml_Object_", 11) == 0;
        if (MH_CreateHook(fn, ev ? te[i] : ts[i], &s_orig[i]) != MH_OK) { skip++; continue; }
        n++;
    }
    MH_EnableHook(MH_ALL_HOOKS);
    Log("TRACE: %d scripts traced (%d already hooked)", n, skip);
}
