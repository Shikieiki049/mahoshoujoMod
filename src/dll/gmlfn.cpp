// DredMod: calls into a few GameMaker built-in functions (drawing, GUI size, screenshots).
// GMS 1.4 built-ins are __cdecl void f(RValue* result, CInstance* self, CInstance* other, int argc, RValue* args)
// (args is an array of RValue, not pointers). Every address is checked against its first bytes; on a
// mismatch that function is simply unavailable and the callers skip drawing (fail safe).
#include "gml.h"
#include <string.h>
#include <string>
void* PlayerInst();

typedef void (__cdecl* BuiltinFn)(RValue* res, void* self, void* other, int argc, RValue* args);
struct Builtin { const char* name; uintptr_t rva; unsigned char sig[6]; BuiltinFn fn; };
enum { B_SCREEN_SAVE, B_TEXT_TC, B_GUI_W, B_GUI_H, B_HALIGN, B_VALIGN, B_RECT_C, B_ALPHA, B_EXISTS, B_SET_FONT, B_FONT_EXISTS, B_FONT_FONTNAME, B_FONT_SIZE, B_FONT_NAME, B_INST_CREATE, B_INST_DESTROY, B_ASSET_INDEX, B_SPRITE_EXT, B_BLENDMODE, B_MOUSE_GX, B_MOUSE_GY, B_VMOUSE_X, B_VMOUSE_Y, B_MOUSE_PRESSED, B_KEY_PRESSED, B_KEY_CLEAR, B_MOUSE_CLEAR, B_KEY_CHECK, B_MOUSE_CHECK, B_COUNT };
static Builtin s_b[B_COUNT] = {
    {"screen_save", 0xB59240, {0x83,0xec,0x18,0x8b,0x44,0x24}},
    {"draw_text_transformed_colour", 0xB5B510, {0x51,0x56,0x8b,0x74,0x24,0x1c}},
    {"display_get_gui_width", 0xBD7C40, {0xf2,0x0f,0x2a,0x05,0x44,0x96}},
    {"display_get_gui_height", 0xBD7C80, {0xf2,0x0f,0x2a,0x05,0x48,0x96}},
    {"draw_set_halign", 0xB5B060, {0x8b,0x44,0x24,0x14,0x6a,0x00}},
    {"draw_set_valign", 0xB5B090, {0x8b,0x44,0x24,0x14,0x6a,0x00}},
    {"draw_rectangle_colour", 0xB5A110, {0x56,0x8b,0x74,0x24,0x18,0x6a}},
    {"draw_set_alpha", 0xB59500, {0x8b,0x44,0x24,0x14,0x6a,0x00}},
    {"instance_exists", 0xB56A30, {0x8b,0x44,0x24,0x14,0x56,0x8b}},
    {"draw_set_font", 0xB5B030, {0x8b,0x44,0x24,0x14,0x6a,0x00}},
    {"font_exists", 0xC88C60, {0x8b,0x44,0x24,0x14,0x0f,0x57}},
    {"font_get_fontname", 0xC88CD0, {0x8b,0x44,0x24,0x14,0x56,0x33}},
    {"font_get_size", 0xC88D10, {0x8b,0x44,0x24,0x14,0x56,0x33}},
    {"font_get_name", 0xC88CA0, {0x8b,0x44,0x24,0x14,0x6a,0x00}},
    {"instance_create", 0xB54DD0, {0x56,0x8b,0x74,0x24,0x18,0x6a}},
    {"instance_destroy", 0xB55050, {0x56,0x8b,0x74,0x24,0x14,0x83}},
    {"asset_get_index", 0xC8AA40, {0x8b,0x44,0x24,0x04,0x8b,0x4c}},
    {"draw_sprite_ext", 0xB5BAC0, {0x8b,0x54,0x24,0x08,0x83,0xec}},
    {"gpu_set_blendmode", 0xC67050, {0x83,0x7c,0x24,0x10,0x01,0x8b}},
    {"device_mouse_x_to_gui", 0xBD8ED0, {0x8b,0x44,0x24,0x14,0x6a,0x00}},
    {"device_mouse_y_to_gui", 0xBD8FA0, {0x8b,0x44,0x24,0x14,0x6a,0x00}},
    {"window_view_mouse_get_x", 0xB59180, {0x8b,0x44,0x24,0x14,0x56,0x8b}},
    {"window_view_mouse_get_y", 0xB591B0, {0x8b,0x44,0x24,0x14,0x56,0x8b}},
    {"mouse_check_button_pressed", 0xC6EB70, {0x8b,0x44,0x24,0x14,0x6a,0x00}},
    {"keyboard_check_pressed", 0xB7DE10, {0x8b,0x44,0x24,0x14,0x0f,0x57}},
    {"keyboard_clear", 0xB7DF70, {0xe8,0xfb,0x70,0x00,0x00,0x8b}},
    {"mouse_clear", 0xB7DF90, {0xe8,0xdb,0x70,0x00,0x00,0x8b}},
    {"keyboard_check", 0xB7E060, {0x8b,0x44,0x24,0x14,0x56,0x8b}},
    {"mouse_check_button", 0xC6EB40, {0x8b,0x44,0x24,0x14,0x6a,0x00}},
};

void GmlFnInit() {
    int ok = 0;
    for (auto& b : s_b) {
        void* p = (void*)(g_base + b.rva);
        if (memcmp(p, b.sig, sizeof b.sig) == 0) { b.fn = (BuiltinFn)p; ok++; }
        else { unsigned char* q = (unsigned char*)p;
            Log("GMLFN: %s signature mismatch (%02x %02x %02x %02x %02x %02x) -> unavailable", b.name, q[0], q[1], q[2], q[3], q[4], q[5]); }
    }
    Log("GMLFN: %d/%d built-ins ok", ok, (int)B_COUNT);
}
bool GmlDrawAvailable() { return s_b[B_TEXT_TC].fn && s_b[B_RECT_C].fn && s_b[B_ALPHA].fn && s_b[B_GUI_W].fn && s_b[B_GUI_H].fn; }

static RValue Num(double d) { RValue v = {}; v.kind = VALUE_REAL; v.real = d; return v; }
static double Call(int id, int argc, RValue* args) {
    RValue res = {};
    if (!s_b[id].fn) return 0;
    s_b[id].fn(&res, nullptr, nullptr, argc, args);
    return (res.kind & 0xFFFFFF) == VALUE_REAL ? res.real : 0;
}

double GuiWidth() { return Call(B_GUI_W, 0, nullptr); }
double GuiHeight() { return Call(B_GUI_H, 0, nullptr); }
// The GUI area actually visible: with display_set_gui_maximise (flag 0x19fd640) display_get_gui_width returns the
// window size while everything drawn is scaled by the maximise factor (floats 0x1999654 / 0x1999658).
static bool SaneScale(float f) { return f > 0.05f && f < 50.f; }
// The world matrix while Draw GUI End runs: the game's own HUD scales the whole GUI with it (x3.33 on a
// 3840 x 2400 screen) and everything drawn after it inherits that. The engine keeps its matrices as 16
// floats at the address in "add esi, imm32" of its internal GetMatrix (rva 0xC5E290); checked before use.
static const float* WorldMatrix() {
    static const float* m; static int state;   // 0 unknown, 1 ok, -1 unavailable
    if (state == 0) {
        const unsigned char* q = (const unsigned char*)(g_base + 0xC5E290);
        static const unsigned char sig[] = {0x56,0x8b,0x74,0x24,0x08,0x57,0x8b,0x7c,0x24,0x10,0xc1,0xe6,0x06,0x81,0xc6};
        if (memcmp(q, sig, sizeof sig) == 0) { uintptr_t va = *(const unsigned*)(q + sizeof sig); m = (const float*)va; state = 1; }   // the loader already relocated the immediate
        else { state = -1; Log("GUI: GetMatrix signature mismatch -> world matrix ignored"); }
    }
    return state == 1 ? m : nullptr;
}
// Our drawing (in Draw GUI End) goes through matrix_world, matrix_view and matrix_projection as the game left
// them. On a 3840 x 2400 screen the game's view is x3 with an offset (-1920, -1080) under a centred 3840 x 2400
// ortho projection, so the visible area is about x 0..1280, y -40..760 in our coordinates while
// display_get_gui_width says 3840. Mapping clip space (-1..1) back through the three gives the real area.
struct Axis { double a, b; };   // clip = coord * a + b
static bool GuiAxes(Axis* ax, Axis* ay) {
    const float* m = WorldMatrix(); if (!m) return false;
    const float *v = m, *p = m + 16, *w = m + 32;
    // only scale + translation (no rotation / shear): anything else -> unknown, fall back
    if (v[1] || v[4] || p[1] || p[4] || w[1] || w[4]) return false;
    double xa = w[0] * v[0] * p[0], xb = (w[12] * v[0] + v[12]) * p[0] + p[12];
    double ya = w[5] * v[5] * p[5], yb = (w[13] * v[5] + v[13]) * p[5] + p[13];
    if (!(xa > 1e-6 || xa < -1e-6) || !(ya > 1e-6 || ya < -1e-6)) return false;
    ax->a = xa; ax->b = xb; ay->a = ya; ay->b = yb; return true;
}
// visible GUI rectangle in our drawing coordinates
void GuiVisibleRect(double* x0, double* y0, double* w, double* h) {
    Axis ax, ay;
    double gw = GuiWidth(), gh = GuiHeight();
    if (GuiAxes(&ax, &ay)) {
        double l = (-1 - ax.b) / ax.a, r = (1 - ax.b) / ax.a, t = (1 - ay.b) / ay.a, bt = (-1 - ay.b) / ay.a;   // clip y +1 = top
        *x0 = l < r ? l : r; *w = l < r ? r - l : l - r; *y0 = t < bt ? t : bt; *h = t < bt ? bt - t : t - bt;
    } else { *x0 = *y0 = 0; *w = gw; *h = gh; }
    static double lx, ly, lw, lh;
    if (*x0 != lx || *y0 != ly || *w != lw || *h != lh) { lx = *x0; ly = *y0; lw = *w; lh = *h;
        Log("GUI: visible %.0f,%.0f %.0f x %.0f (gui %.0f x %.0f%s)", *x0, *y0, *w, *h, gw, gh, GuiAxes(&ax, &ay) ? "" : ", matrices unknown"); }
}
void GuiVisibleSize(double* w, double* h) { double x0, y0; GuiVisibleRect(&x0, &y0, w, h); }
// mouse in our drawing coordinates: device_mouse_*_to_gui already gives them (checked full screen at
// 3840 x 2400: the game's own cursor sprite is drawn at the same coordinates; no further mapping)
bool MouseGui(double* x, double* y) {
    if (!s_b[B_MOUSE_GX].fn || !s_b[B_MOUSE_GY].fn) return false;
    RValue d = Num(0); *x = Call(B_MOUSE_GX, 1, &d); RValue e = Num(0); *y = Call(B_MOUSE_GY, 1, &e);
    return true;
}
// mouse in room pixels (view 0)
bool MouseRoom(double* x, double* y) {
    if (!s_b[B_VMOUSE_X].fn || !s_b[B_VMOUSE_Y].fn) return false;
    RValue d = Num(0); *x = Call(B_VMOUSE_X, 1, &d); RValue e = Num(0); *y = Call(B_VMOUSE_Y, 1, &e);
    return true;
}
void DrawAlpha(double a) { RValue v = Num(a); Call(B_ALPHA, 1, &v); }
void DrawAlign(int h, int v) { RValue a = Num(h), b = Num(v); Call(B_HALIGN, 1, &a); Call(B_VALIGN, 1, &b); }
void DrawRect(double x1, double y1, double x2, double y2, int col, bool outline) {
    RValue a[9] = {Num(x1), Num(y1), Num(x2), Num(y2), Num(col), Num(col), Num(col), Num(col), Num(outline ? 1 : 0)};
    Call(B_RECT_C, 9, a);
}
void DrawText(double x, double y, const char* s, double scale, int col, double alpha) {
    RValue a[10] = {Num(x), Num(y), {}, Num(scale), Num(scale), Num(0), Num(col), Num(col), Num(col), Num(col)};
    RValue al = Num(alpha);
    SetStr(&a[2], s);
    RValue args[11]; memcpy(args, a, sizeof a); args[10] = al;
    Call(B_TEXT_TC, 11, args);
    FreeValue(&args[2]);
}
// input (game thread only): GameMaker's own key / mouse state, so posted test input counts as well
bool InputAvailable() { return s_b[B_MOUSE_PRESSED].fn && s_b[B_KEY_PRESSED].fn && s_b[B_KEY_CLEAR].fn && s_b[B_MOUSE_CLEAR].fn; }
bool KeyPressed(int vk) { RValue a = Num(vk); return Call(B_KEY_PRESSED, 1, &a) != 0; }
bool KeyDown(int vk) { RValue a = Num(vk); return Call(B_KEY_CHECK, 1, &a) != 0; }
void KeyClear(int vk) { RValue a = Num(vk); Call(B_KEY_CLEAR, 1, &a); }
bool MouseDown(int btn) { if (!s_b[B_MOUSE_CHECK].fn) return false; RValue a = Num(btn); return Call(B_MOUSE_CHECK, 1, &a) != 0; }
bool MousePressed(int btn) { RValue a = Num(btn); return Call(B_MOUSE_PRESSED, 1, &a) != 0; }   // 1 left, 2 right
void MouseClear(int btn) { RValue a = Num(btn); Call(B_MOUSE_CLEAR, 1, &a); }
// -1 = cannot tell (built-in unavailable)
int InstanceExists(int id) { if (!s_b[B_EXISTS].fn) return -1; RValue a = Num(id); return Call(B_EXISTS, 1, &a) != 0; }
bool ScreenSave(const char* path) {
    if (!s_b[B_SCREEN_SAVE].fn) return false;
    RValue a = {}; SetStr(&a, path);
    Call(B_SCREEN_SAVE, 1, &a);
    FreeValue(&a);
    return true;
}

void DrawSetFont(int id) { if (id < 0) return; RValue a = Num(id); Call(B_SET_FONT, 1, &a); }
static std::string CallStr(int id, int font) {
    if (!s_b[id].fn) return "";
    RValue a = Num(font), res = {}; s_b[id].fn(&res, nullptr, nullptr, 1, &a);
    std::string out = ((res.kind & 0xFFFFFF) == VALUE_STRING && res.str && res.str->str) ? res.str->str : "";
    FreeValue(&res); return out;
}
void LogFonts() {
    for (int i = 0; i < 64; i++) {
        RValue a = Num(i);
        if (Call(B_FONT_EXISTS, 1, &a) == 0) continue;
        Log("FONT %d: %s / %s size %g", i, CallStr(B_FONT_NAME, i).c_str(), CallStr(B_FONT_FONTNAME, i).c_str(), Call(B_FONT_SIZE, 1, &a));
    }
}
// font for our HUD text: the game adds its CJK font at runtime (font_add -> "__newfontN"); take the smallest
// of those for non-ASCII text, else the game's default "Font" (0). -1 = leave the current font.
int HudFont(bool cjk) {
    static int cached = -2, cachedCjk = -1; static unsigned tick;
    if (cached != -2 && cachedCjk == (int)cjk && (++tick % 300)) return cached;
    int best = -1; double bestSize = 1e9;
    if (s_b[B_FONT_EXISTS].fn && s_b[B_FONT_NAME].fn) {
        for (int i = 0; i < 64; i++) {
            RValue a = Num(i);
            if (Call(B_FONT_EXISTS, 1, &a) == 0) continue;
            std::string n = CallStr(B_FONT_NAME, i);
            if (!cjk) { if (n == "Font") { best = i; break; } continue; }
            double sz = Call(B_FONT_SIZE, 1, &a);
            if (n.compare(0, 9, "__newfont") == 0 && sz > 0 && sz < bestSize) { best = i; bestSize = sz; }
        }
    }
    cached = best; cachedCjk = cjk; tick = 1;
    return best;
}

// asset index by name (objects, sprites...), -1 if missing
int AssetIndex(const char* name) {
    if (!s_b[B_ASSET_INDEX].fn) return -1;
    RValue a = {}; SetStr(&a, name);
    double r = Call(B_ASSET_INDEX, 1, &a);
    FreeValue(&a);
    return (int)r;
}
// instance_create(x, y, obj) run as `self` (its Create event sees self as `other`); returns the id or -1
int InstanceCreate(void* self, double x, double y, int obj) {
    if (!s_b[B_INST_CREATE].fn || obj < 0) return -1;
    RValue a[3] = {Num(x), Num(y), Num(obj)}, res = {};
    s_b[B_INST_CREATE].fn(&res, self, self, 3, a);
    return (res.kind & 0xFFFFFF) == VALUE_REAL ? (int)res.real : -1;
}
void InstanceDestroy(void* inst) {
    if (!s_b[B_INST_DESTROY].fn || !inst) return;
    RValue res = {};
    s_b[B_INST_DESTROY].fn(&res, inst, inst, 0, nullptr);
}

bool DrawSpriteAvailable() { return s_b[B_SPRITE_EXT].fn && s_b[B_BLENDMODE].fn && s_b[B_ALPHA].fn; }
void DrawSpriteExt(void* self, int spr, int sub, double x, double y, double xs, double ys, double rot, int col, double alpha) {
    if (!s_b[B_SPRITE_EXT].fn || spr < 0) return;
    RValue a[9] = {Num(spr), Num(sub), Num(x), Num(y), Num(xs), Num(ys), Num(rot), Num(col), Num(alpha)}, res = {};
    s_b[B_SPRITE_EXT].fn(&res, self, self, 9, a);
}
void BlendMode(int mode) {   // 0 bm_normal, 1 bm_add
    if (!s_b[B_BLENDMODE].fn) return;
    RValue a = Num(mode), res = {};
    s_b[B_BLENDMODE].fn(&res, nullptr, nullptr, 1, &a);
}

// ---- instance iteration (the runner's own iterator, as used by instance_exists / with) ----
// ctor(it, id, self, other, 0): id = instance id, object index, or -3 (all); cur(it) -> CInstance* or 0; adv(it)
typedef void (__thiscall* ItCtor)(void* it, int id, void* self, void* other, int flag);
typedef void* (__thiscall* ItCur)(void* it);
typedef void (__thiscall* ItAdv)(void* it);
static ItCtor s_itCtor; static ItCur s_itCur; static ItAdv s_itAdv; static int s_itState;   // 0 unchecked, 1 ok, -1 off
static bool ItInit() {
    if (s_itState) return s_itState > 0;
    static const unsigned char c[6] = {0x8b,0x44,0x24,0x04,0x56,0x8b}, u[6] = {0x55,0x56,0x8b,0xf1,0x8b,0x6e}, a[6] = {0x8b,0x51,0x18,0x8d,0x42,0x02};
    unsigned char* pc = (unsigned char*)(g_base + 0xC333A0); unsigned char* pu = (unsigned char*)(g_base + 0xC33460); unsigned char* pa = (unsigned char*)(g_base + 0xC32B50);
    if (memcmp(pc, c, 6) || memcmp(pu, u, 6) || memcmp(pa, a, 6)) { s_itState = -1; Log("GMLFN: instance iterator signature mismatch -> unavailable"); return false; }
    s_itCtor = (ItCtor)pc; s_itCur = (ItCur)pu; s_itAdv = (ItAdv)pa; s_itState = 1;
    return true;
}
// calls fn for every active instance matching id; returns the count (-1: unavailable)
int ForInstances(int id, void (*fn)(void* inst, void* ctx), void* ctx) {
    if (!ItInit()) return -1;
    alignas(8) unsigned char it[96] = {};
    s_itCtor(it, id, nullptr, nullptr, 0);
    int n = 0;
    for (int guard = 0; guard < 20000; guard++) {
        void* p = s_itCur(it);
        if (!p) break;
        if (!*((unsigned char*)p + 0x68) && !*((unsigned char*)p + 0x69)) { fn(p, ctx); n++; }
        s_itAdv(it);
    }
    return n;
}
void* FindInstance(int id) {
    void* found = nullptr;
    if (ForInstances(id, [](void* p, void* c) { if (!*(void**)c) *(void**)c = p; }, &found) < 0) return nullptr;
    return found;
}

// autotest 'mousegui': raw device_mouse_*_to_gui and our mapped position
void MouseGuiLog() {
    if (!s_b[B_MOUSE_GX].fn || !s_b[B_MOUSE_GY].fn) { Log("AT: mousegui: unavailable"); return; }
    RValue d = Num(0); double rx = Call(B_MOUSE_GX, 1, &d); RValue e = Num(0); double ry = Call(B_MOUSE_GY, 1, &e);
    double mx, my; MouseGui(&mx, &my); double x0, y0, w, h; GuiVisibleRect(&x0, &y0, &w, &h);
    double tx = -1, ty = -1; void* pl = PlayerInst();
    { GmlScript fx = (GmlScript)FindScript("gml_Script_getTrueMouseX"), fy = (GmlScript)FindScript("gml_Script_getTrueMouseY"); RValue r1 = {}, r2 = {};
      if (fx) { RValue* r = fx(pl, pl, &r1, 0, nullptr); if (r && (r->kind & 0xFFFFFF) == VALUE_REAL) tx = r->real; }
      if (fy) { RValue* r = fy(pl, pl, &r2, 0, nullptr); if (r && (r->kind & 0xFFFFFF) == VALUE_REAL) ty = r->real; } }
    Log("AT: mousegui true %.1f,%.1f", tx, ty);
    Log("AT: mousegui raw %.1f,%.1f -> ours %.1f,%.1f (gui %.0fx%.0f, visible %.0f,%.0f %.0fx%.0f)", rx, ry, mx, my, GuiWidth(), GuiHeight(), x0, y0, w, h);
}
