// Thin wrappers over YYC runtime helpers located by RVA + prologue signature.
#include "gml.h"
#include <string.h>

typedef RValue* (__cdecl* ArrLvalFn)(RValue* var, int index);
typedef void (__cdecl* SetStringFn)(RValue* dst, const char* s);
typedef void (__cdecl* FreeRValueFn)(RValue* v);

static ArrLvalFn s_arr;
static SetStringFn s_setstr;
static FreeRValueFn s_free;

struct Sig { uintptr_t rva; const char* bytes; int len; };
static bool Check(uintptr_t rva, const unsigned char* sig, int n) {
    return memcmp((void*)(g_base + rva), sig, n) == 0;
}

bool GmlInitHelpers() {
    static const unsigned char sArr[] = {0x83,0xec,0x0c,0x8b,0x44,0x24,0x14,0x53,0x55,0x56,0x57,0x68,0x00,0x7d,0x00,0x00};
    static const unsigned char sStr[] = {0x6a,0xff,0x68};
    static const unsigned char sStr2[] = {0x64,0xa1,0x00,0x00,0x00,0x00,0x50,0x51,0x53};
    static const unsigned char sFree[] = {0x55,0x89,0xe5,0x53,0x57,0x56,0x83,0xec,0x0c,0x8b,0x75,0x08};
    bool ok = Check(0xB1B950, sArr, sizeof sArr) && Check(0xB2DB80, sStr, sizeof sStr) &&
              Check(0xB2DB87, sStr2, sizeof sStr2) && Check(0x3E10, sFree, sizeof sFree);
    if (!ok) { Log("runtime helper signatures mismatch -> features disabled"); return false; }
    s_arr = (ArrLvalFn)(g_base + 0xB1B950);
    s_setstr = (SetStringFn)(g_base + 0xB2DB80);
    s_free = (FreeRValueFn)(g_base + 0x3E10);
    return true;
}

RValue* ArrElem(RValue* var, int index) { return s_arr(var, index); }
void FreeValue(RValue* v) { int k = v->kind & 0xFFFFFF; if (k == VALUE_STRING || k == VALUE_ARRAY || k == VALUE_PTR) s_free(v); v->kind = VALUE_REAL; v->real = 0; }
void SetStr(RValue* dst, const char* s) { s_setstr(dst, s); }
void SetReal(RValue* dst, double d) {
    int k = dst->kind & 0xFFFFFF;
    if (k == VALUE_STRING || k == VALUE_ARRAY || k == VALUE_PTR) s_free(dst);
    dst->real = d; dst->flags = 0; dst->kind = VALUE_REAL;
}
void CopyValue(RValue* dst, const RValue* src) {
    int k = src->kind & 0xFFFFFF;
    if (k == VALUE_STRING) SetStr(dst, src->str && src->str->str ? src->str->str : "");
    else if (k == VALUE_REAL || k == VALUE_BOOL) SetReal(dst, src->real);
    else if (k == VALUE_INT32) SetReal(dst, src->i32);
    else if (k == VALUE_INT64) SetReal(dst, (double)src->i64);
}

RValue* GArr(int slot, int row, int col) {
    RValue* v = GlobalSlot(slot);
    return v ? ArrElem(v, row * 32000 + col) : nullptr;
}
void GSetStr(int slot, int row, int col, const char* s) { if (RValue* e = GArr(slot, row, col)) SetStr(e, s); }
void GSetReal(int slot, int row, int col, double d) { if (RValue* e = GArr(slot, row, col)) SetReal(e, d); }

const RValue* GGet(int slot, int row, int col) {
    RValue* v = GlobalSlot(slot);
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) return nullptr;
    RefArray* a = v->arr;
    if (row < 0 || row >= a->numRows) return nullptr;
    ArrayRow* r = &a->rows[row];
    if (col < 0 || col >= r->length) return nullptr;
    return &r->arr[col];
}
double GGetReal(int slot, int row, int col, double def) {
    const RValue* e = GGet(slot, row, col);
    if (!e) return def;
    int k = e->kind & 0xFFFFFF;
    if (k == VALUE_REAL || k == VALUE_BOOL) return e->real;
    if (k == VALUE_INT32) return e->i32;
    return def;
}
const char* GGetStr(int slot, int row, int col) {
    const RValue* e = GGet(slot, row, col);
    if (!e || (e->kind & 0xFFFFFF) != VALUE_STRING || !e->str) return nullptr;
    return e->str->str;
}

RValue* InstVar(void* inst, int slot) {
    if (!inst) return nullptr;
    void** vt = *(void***)inst;
    return ((GetVarRefFn)vt[1])(inst, slot);
}
