#pragma once
#include "yyc.h"

void Log(const char* fmt, ...);
extern bool g_debugMode;   // DredMod\debug.txt exists: verbose test logging
#define DLog(...) do { if (g_debugMode) Log(__VA_ARGS__); } while (0)
void* FindScript(const char* name);
RValue* GlobalSlot(int slot);
extern uintptr_t g_base;

bool GmlInitHelpers();                     // verifies runtime helper signatures
RValue* ArrElem(RValue* var, int index);   // lvalue element (index = row*32000 + col), copy-on-write safe
void SetStr(RValue* dst, const char* s);
void FreeValue(RValue* v);   // releases a string/array we created
void SetReal(RValue* dst, double d);
void CopyValue(RValue* dst, const RValue* src);

// global 2D array helpers: G<slot>[row, col]
RValue* GArr(int slot, int row, int col);
void GSetStr(int slot, int row, int col, const char* s);
void GSetReal(int slot, int row, int col, double d);
const RValue* GGet(int slot, int row, int col);  // read-only, nullptr if absent
double GGetReal(int slot, int row, int col, double def = 0);
// sfx.cpp: our own sound effects (gain 0..1, pitch ratio, random pitch spread)
void SfxPlay(const char* name, double gain = 1, double pitch = 1, double vary = 0);
void SfxCast(int ability);
const char* GGetStr(int slot, int row, int col);
