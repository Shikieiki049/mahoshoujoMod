// Minimal GMS 1.4 YYC runtime structures, reverse engineered from Dredgers.exe (2024-07-13 build).
#pragma once
#include <windows.h>
#include <stdint.h>

enum { VALUE_REAL = 0, VALUE_STRING = 1, VALUE_ARRAY = 2, VALUE_PTR = 3, VALUE_VEC3 = 4,
       VALUE_UNDEFINED = 5, VALUE_OBJECT = 6, VALUE_INT32 = 7, VALUE_INT64 = 10, VALUE_BOOL = 13 };

struct RefString { const char* str; int refcount; int size; };
struct RValue;
struct ArrayRow { int length; RValue* arr; };
struct RefArray { int refcount; ArrayRow* rows; RValue* owner; int visited; int numRows; };

struct RValue {
    union { double real; int64_t i64; int32_t i32; RefString* str; RefArray* arr; void* ptr; };
    int flags;
    int kind;
};
static_assert(sizeof(RValue) == 16, "RValue size");

// gml_Script_X(self, other, result, argc, args) — cdecl
typedef RValue* (__cdecl* GmlScript)(void* self, void* other, RValue* result, int argc, RValue** args);
// global instance: vtable[1] = RValue* GetYYVarRef(int slot) (thiscall)
typedef RValue* (__thiscall* GetVarRefFn)(void* self, int slot);
