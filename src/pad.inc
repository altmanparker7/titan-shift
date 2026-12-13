// Controllers (NOTES 50). The game keeps one object per controller (list at exe+0x3f69c90, next at +0x38) and brings every make into one layout itself: XInput pads (Xbox) directly, DualShock 4 / DualSense through
// DirectInput and a mapping function per product id. FUN_140bb2f20 reads one controller; the hook takes a copy right behind it and, while the player is a Titan, blanks what would move the Scout.
// Object: +0x10 DirectInput device (0 = XInput), +0x28 product id (low word 054c = Sony), +0x15c connected, sticks (int, -128..127, up = negative): +0x160 left x, +0x164 left y, +0x168 right x, +0x174 right y,
// bytes from +0x190: X/square, Y/triangle, A/cross, B/circle, LB, RB, LT, RT, L3, R3, back, start; +0x1a5: up, right, down, left. +0x288 XInput slot, +0x28c / +0x28e motor speeds, +0x2a0 mapping function.
enum : uint32_t { PB_X = 1, PB_Y = 2, PB_A = 4, PB_B = 8, PB_LB = 16, PB_RB = 32, PB_LT = 64, PB_RT = 128, PB_L3 = 256, PB_R3 = 512, PB_BACK = 1024, PB_START = 2048, PB_UP = 1u << 12, PB_RIGHT = 1u << 13, PB_DOWN = 1u << 14, PB_LEFT = 1u << 15 };
struct PadIn { float lx, ly; uint32_t b; DWORD t; int fam; };        // fam 1 Xbox, 2 PlayStation
static PadIn g_pad = {}; static void* volatile g_padOf = nullptr; static volatile LONG g_padEdge = 0, g_padUi = 0, g_padOn = 1, g_padSim = 0, g_padPolls = 0, g_padShut = 0;      // g_padUi: family of the last used device, 0 = keyboard
static bool OdmShut(); static bool GameHasFocus();
static bool PadLive() { return g_padOn && g_pad.fam && GetTickCount() - g_pad.t < 300 && (g_padSim || GameHasFocus()); }
static uint32_t PadDown() { return PadLive() ? g_pad.b : 0u; }
static uint32_t PadOf(int vk) {                                       // which button does the job of this key while he is a Titan
    switch (vk) { case VK_LBUTTON: return PB_X; case VK_RBUTTON: return PB_Y; case 'Q': return PB_LB; case 'E': return PB_RB; case 'R': return PB_B; case 'F': return PB_RT; case 'C': return PB_DOWN; case 'X': return PB_UP; case VK_SPACE: return PB_A; case '1': return PB_LEFT; case '2': return PB_RIGHT;
        case '3': return PB_LT | PB_X; case '4': return PB_LT | PB_Y; case '5': return PB_LT | PB_B; case '6': return PB_LT | PB_LB; case '7': return PB_LT | PB_RB; case '8': return PB_LT | PB_RT; case '9': return PB_LT | PB_UP; case '0': return PB_LT | PB_DOWN; } return 0;
}
static bool PadHit(uint32_t pad, int vk) { const uint32_t m = PadOf(vk); return m && ((m & PB_LT) ? (pad & m) == m : (pad & m) && !(pad & PB_LT)); }      // left trigger held: the second set of moves
static const char* PadName(uint32_t b, int fam) {                     // \1 .. \4: square, triangle, circle, cross (drawn as shapes)
    const bool ps = fam == 2;
    switch (b) { case PB_X: return ps ? "\1" : "X"; case PB_Y: return ps ? "\2" : "Y"; case PB_B: return ps ? "\3" : "B"; case PB_A: return ps ? "\4" : "A"; case PB_LB: return ps ? "L1" : "LB"; case PB_RB: return ps ? "R1" : "RB"; case PB_LT: return ps ? "L2" : "LT"; case PB_RT: return ps ? "R2" : "RT"; case PB_UP: return "D-UP"; case PB_DOWN: return "D-DOWN"; case PB_LEFT: return "D-LEFT"; case PB_RIGHT: return "D-RIGHT"; }
    if ((b & PB_LT) && (b & ~PB_LT)) { static char t[24][12]; static int k = 0; k = (k + 1) % 24; _snprintf_s(t[k], sizeof(t[k]), _TRUNCATE, "%s+%s", ps ? "L2" : "LT", PadName(b & ~PB_LT, fam)); return t[k]; } return "?";
}
// The reader the game really uses (NOTES 50): a class with its vtable at exe+0x3bfa948, slot 1 = update (FUN_14028cb30). +0x128 kind: 0 XInput, 1 DirectInput (PlayStation), 2 Steam Input; +0x360 connected; sticks (int, -128..127,
// up = negative) +0x248 +0x24c left, +0x250 +0x25c right, worked out again as floats at +0x3e8.. and +0x408..; 16 button bytes at +0x278, how long each has been held / let go at +0x368 and one update earlier at +0x3a8.
static const uint32_t kPadBit[16] = { PB_BACK, PB_START, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_Y, PB_A, PB_X, PB_B, PB_LB, PB_RB, PB_LT, PB_RT, PB_L3, PB_R3 };
static void PadBlank(uint8_t* p, uint32_t mask) { for (int i = 0; i < 16; i++) if (kPadBit[i] & mask) { p[0x278 + i] = 0; *(float*)(p + 0x368 + i * 4) = -3.4028235e38f; *(float*)(p + 0x3a8 + i * 4) = -3.4028235e38f; } }
// A soldier's own L3 (the game changes the skill set with it) reaches the game again. The mod only needs L3 as the first half of its chords (L3 + R3 transforms,
// L3 + cross left / right picks the Titan), so L3 is held back while it might become one: a plain press is handed to the game when it is let go, a long hold after half a second.
static float g_padDt = 0.f, g_l3Time = 0.f; static bool g_l3Held = false, g_l3Chord = false; static int g_l3Tap = 0;
static void PadL3(uint8_t* p, uint32_t b) {
    if (b & PB_L3) {
        if (!g_l3Held) { g_l3Held = true; g_l3Chord = false; g_l3Time = 0.f; }
        g_l3Time += g_padDt; if (b & (PB_R3 | PB_LEFT | PB_RIGHT)) g_l3Chord = true;
        if (g_l3Chord) PadBlank(p, PB_L3 | PB_LEFT | PB_RIGHT); else if (g_l3Time < 0.5f) PadBlank(p, PB_L3);
        return;
    }
    if (g_l3Held) { g_l3Held = false; if (!g_l3Chord && g_l3Time < 0.5f) g_l3Tap = 3; }
    if (g_l3Tap > 0) {                                  // the press the game did not see: two frames down, then up, with the game's own "held for / let go for" clocks
        const int i = 14; const float d = g_padDt > 0.f ? g_padDt : 0.016f; g_l3Tap--;
        p[0x278 + i] = g_l3Tap > 0 ? 1 : 0;
        *(float*)(p + 0x368 + i * 4) = g_l3Tap == 2 ? 0.f : g_l3Tap == 1 ? d : -0.f;
        *(float*)(p + 0x3a8 + i * 4) = g_l3Tap == 2 ? -3.4028235e38f : g_l3Tap == 1 ? 0.f : d;
    }
}
static void PadTake(uint8_t* p) {                                     // right after the game has read this controller
    g_padPolls++; if (!p[0x360]) { if (g_padOf == p) { g_padOf = nullptr; g_pad.b = 0; g_pad.lx = g_pad.ly = 0.f; } return; }
    uint32_t b = 0; for (int i = 0; i < 16; i++) if (p[0x278 + i]) b |= kPadBit[i];
    const float x = (std::max)(-1.f, (std::min)(1.f, *(int*)(p + 0x248) / 122.f)), y = (std::max)(-1.f, (std::min)(1.f, -*(int*)(p + 0x24c) / 122.f)); const bool busy = b || x * x + y * y > 0.09f;
    if (busy && g_padOf != p) { g_padOf = p; g_pad.b = 0; static int told = 0; if (told++ < 6) Log("pad: controller in use, kind %d (0 Xbox, 1 PlayStation, 2 Steam)", (int)p[0x128]); }
    if (g_padOf == p) {
        const uint32_t fresh = b & ~g_pad.b; if (fresh) InterlockedOr(&g_padEdge, (LONG)fresh);
        g_pad.lx = x; g_pad.ly = y; g_pad.b = b; g_pad.fam = p[0x128] == 1 ? 2 : 1; g_pad.t = GetTickCount(); if (busy) g_padUi = g_pad.fam;
    }
    if (!g_padOn) return;
    if (OdmShut()) { PadBlank(p, ~(uint32_t)(PB_BACK | PB_START)); *(int*)(p + 0x248) = *(int*)(p + 0x24c) = 0; memset(p + 0x3e8, 0, 16); memset(p + 0x408, 0, 16); *(float*)(p + 0x358) = *(float*)(p + 0x35c) = 0.f; *(float*)(p + 0x428) = *(float*)(p + 0x42c) = -3.4028235e38f; g_padShut++; }      // menu buttons and the right stick (camera) stay
    else if (g_padOf == p) PadL3(p, b);                // only the controller in use, so a second idle one does not look like a release
    if (OdmShut()) { g_l3Held = false; g_l3Tap = 0; }
}
static float FormH(); static uint8_t* volatile g_rumbled = nullptr;
static void PadFake(uint8_t* p);
typedef uint64_t (*PadFn)(uint8_t* pad, float dt);
static const uintptr_t kRvaPadSlot = 0x3bfa950, kRvaPadUpd = 0x28cb30, kRvaXGet = 0x355f828; static PadFn g_padOrig = nullptr; static bool g_padHooked = false;
static uint64_t PadHook(uint8_t* p, float dt) {
    __try {
        if (g_padOn && p[0x128] != 1) {                               // rumble with the mod's own camera shake (steps, blows, the strike)
            const float k = g_follow && g_shake > 1.f ? (std::min)(1.f, g_shake / (0.016f * (std::max)(300.f, FormH()))) : 0.f; uint16_t* m = (uint16_t*)(p + 0x44);
            if (k > 0.04f) { m[0] = (uint16_t)(62000.f * k); m[1] = (uint16_t)(30000.f * k * k); g_rumbled = p; } else if (g_rumbled == p) { m[0] = m[1] = 0; g_rumbled = nullptr; }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    const uint64_t r = g_padOrig(p, dt);
    g_padDt = dt > 0.f && dt < 0.2f ? dt : 0.016f;
    __try { static int seen = 0; if (seen < 3) { seen++; Log("pad: the game reads a controller, kind %d (0 Xbox, 1 PlayStation, 2 Steam), connected %d", (int)p[0x128], (int)p[0x360]); } if (g_padSim) PadFake(p); PadTake(p); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return r;
}
static bool PadSlot(bool on) {
    uintptr_t* s = (uintptr_t*)(g_base + kRvaPadSlot); const uintptr_t mine = (uintptr_t)&PadHook, theirs = g_base + kRvaPadUpd; if (*s != (on ? theirs : mine)) return false; DWORD old = 0; if (!VirtualProtect(s, 8, PAGE_READWRITE, &old)) return false;
    g_padOrig = (PadFn)theirs; InterlockedExchange64((volatile LONG64*)s, (LONG64)(on ? mine : theirs)); VirtualProtect(s, 8, old, &old); return true;
}
// Movement from the keyboard or the left stick: half way walks, pushed through runs.
static bool MoveIn(float* F, float* R, bool* run) {
    *F = *R = 0.f; *run = false; if (!GameHasFocus() && !g_padSim) return false;
    if (GameHasFocus()) { *F = ((GetAsyncKeyState(LayoutVk('W')) & 0x8000) ? 1.f : 0.f) - ((GetAsyncKeyState(LayoutVk('S')) & 0x8000) ? 1.f : 0.f); *R = ((GetAsyncKeyState(LayoutVk('D')) & 0x8000) ? 1.f : 0.f) - ((GetAsyncKeyState(LayoutVk('A')) & 0x8000) ? 1.f : 0.f); *run = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0; }
    if (*F != 0.f || *R != 0.f) { g_padUi = 0; return true; }
    static bool through = false; if (!PadLive()) { through = false; return false; }
    const float m = sqrtf(g_pad.lx * g_pad.lx + g_pad.ly * g_pad.ly); if (m < 0.30f) { through = false; return false; }
    through = m > (through ? 0.74f : 0.88f); *F = g_pad.ly; *R = g_pad.lx; *run = through || *run; return true;
}
// ---- a pretended Xbox pad for tests without one (script "padsim 0|1", "pad <XInput buttons hex, 10000 = LT, 20000 = RT> <ms>", "padstick <x -100..100> <y -100..100> <ms>"): the import the game reads XInput through
// is answered by the mod, so the game finds, opens and reads the pad exactly as it would a real one.
static uint32_t g_simB = 0; static float g_simX = 0.f, g_simY = 0.f; static DWORD g_simBEnd = 0, g_simSEnd = 0; static uintptr_t g_simKeep = 0; static volatile LONG g_simAsk = 0;
static DWORD WINAPI SimGetState(DWORD slot, uint8_t* st) {
    if (slot != 0) return 1167; static DWORD pk = 0; g_simAsk++; memset(st, 0, 16); *(DWORD*)st = ++pk; const DWORD now = GetTickCount();
    if ((LONG)(g_simBEnd - now) > 0) { *(uint16_t*)(st + 4) = (uint16_t)g_simB; st[6] = (g_simB & 0x10000) ? 255 : 0; st[7] = (g_simB & 0x20000) ? 255 : 0; }
    if ((LONG)(g_simSEnd - now) > 0) { *(int16_t*)(st + 8) = (int16_t)(g_simX * 327.f); *(int16_t*)(st + 10) = (int16_t)(g_simY * 327.f); }
    return 0;
}
static void PadFake(uint8_t* p) {                                     // tests only: the pretended controller speaks through the same object as the real one
    const DWORD now = GetTickCount(); const uint32_t b = (LONG)(g_simBEnd - now) > 0 ? g_simB : 0; const bool st = (LONG)(g_simSEnd - now) > 0; p[0x360] = 1;
    for (int i = 0; i < 16; i++) p[0x278 + i] = (b & kPadBit[i]) ? 1 : 0;
    *(int*)(p + 0x248) = st ? (int)(g_simX * 1.27f) : 0; *(int*)(p + 0x24c) = st ? (int)(-g_simY * 1.27f) : 0;
}
static void SimOn(bool on) {
    if (on == (g_padSim != 0)) return; g_padSim = on; Log("pad: pretended controller %s, game has read its controller %ld times", on ? "plugged in" : "gone", g_padPolls);
}
