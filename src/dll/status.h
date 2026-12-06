#pragma once
// DredMod status types (also the frame index in sprite mgfx_status)
enum {
    ST_TRANSFORM, ST_BIND, ST_PARALYZE, ST_TIMESTOP, ST_CURSE, ST_BLESS, ST_EROSION, ST_SONIC, ST_DEVILWINGS, ST_ANGELWINGS, ST_CHARGE, ST_SLOW, ST_NOHEAL, ST_RESTRICT, ST_PAINLESS,   // charge: display only (Starlight Breaker gathering)
    ST_COUNT
};
// slow: time factor = power (lower = slower); noheal: healing x0; restrict: Divine Buster +25% (Restrict Lock)
void StatusApply(int type, void* target, void* src, int frames, double power);
bool StatusHas(void* target, int type);
void StatusClear(void* target, int type);
void StatusCleanse(void* target);
double StatusDamageMul(void* target);
double StatusHealMul(void* target);
void StatusTick();
int StatusList(void* target, int* types, float* frac, int max);
int StatusListFrames(void* target, int* types, int* frames, int* total, int max);
bool StatusAny();
void StatusResetAll();
double StatusPower(void* target, int type);
