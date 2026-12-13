// The game's own effects in the 3D world (NOTES 50). FUN_1433ec190(out handle, effect number 0..1499, owner handle, -, 1 = no replacement rules) starts one; the table behind it (index exe+0x3f23660, rows of 0x34:
// +4 size x y z, +0x20 resource) is the game's own effect list. The running effect: +0x18 active, +0x1c serial, +0x70 matrix (three axes, then the place in cm), +0xc8 / +0xd0 bone matrices and bone it hangs on (0 = world).
// FUN_1432fb310(manager, handle) ends it. Only on the game's thread (spawner tick).
struct EffH { int serial; uint32_t ix; };
typedef EffH* (*EffPlayFn)(EffH* out, uint64_t id, uint64_t* owner, void* z, char plain); typedef void (*EffStopFn)(uint8_t* mgr, EffH* h);
static const uintptr_t kRvaEffPlay = 0x33ec190, kRvaEffStop = 0x32fb310, kRvaGm = 0x3f675d8;
static uint8_t* EffMgr() {
    __try { uint8_t* gm = *(uint8_t**)(g_base + kRvaGm); if (!gm) return nullptr; const uint64_t n = *(uint64_t*)(gm + 0x16628); uint8_t* a = *(uint8_t**)(gm + 0x16638); if (!n || n > 64 || !a || !a[n * 0x10 - 7]) return nullptr;
        uint8_t* e = *(uint8_t**)(a + n * 0x10 - 0x10); if (!e) return nullptr; uint8_t** p = *(uint8_t***)(e + 0x10); return p && *p ? *(uint8_t**)(*p + 0x70) : nullptr; } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; }
}
static uint8_t* EffObj(const EffH& h) {
    __try { uint8_t* m = EffMgr(); if (!m || !h.serial || h.ix >= 0x400) return nullptr; uint8_t* a = *(uint8_t**)(m + 8); if (!a || a[0x50b4]) return nullptr; uint8_t** l = *(uint8_t***)(a + 0x28); if (!l) return nullptr; uint8_t* o = l[h.ix]; return o && o[0x18] && *(int*)(o + 0x1c) == h.serial ? o : nullptr; } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; }
}
static volatile DWORD g_gameTid = 0; static volatile LONG g_hangTest = 0; static volatile LONG g_noteStep = 0, g_noteArg = 0; static volatile DWORD g_beatAt = 0;   // what the mod is doing on the game's thread, and when that thread last ran it (for freeze reports)
static EffH EffPlay(int id) { EffH h = { 0, 0xffffffffu }; uint64_t own = 0xffffffff00000000ull; __try { ((EffPlayFn)(g_base + kRvaEffPlay))(&h, (uint64_t)id, &own, nullptr, 1); } __except (EXCEPTION_EXECUTE_HANDLER) { h.serial = 0; } return h; }
static void EffStop(EffH h) { __try { uint8_t* m = EffMgr(); if (m && EffObj(h)) ((EffStopFn)(g_base + kRvaEffStop))(m, &h); } __except (EXCEPTION_EXECUTE_HANDLER) {} }
struct EffReq { int id; float p[3], yaw, mul; DWORD at, life; };
struct EffRun { EffH h; DWORD end; int id; };
static EffReq g_effQ[64]; static volatile LONG g_effIn = 0; static LONG g_effOut = 0; static EffRun g_effRun[96]; static volatile LONG g_effScanA = -1, g_effScanB = 0, g_effStopAll = 0;
static void EffAsk(int id, float x, float y, float z, float yaw, float mul, DWORD delay, DWORD life) { const LONG i = g_effIn; if (i - g_effOut >= 64) return; g_effQ[i & 63] = { id, { x, y, z }, yaw, mul, GetTickCount() + delay, life }; InterlockedIncrement(&g_effIn); }
// Effects that do not belong to this map are brought in the way the game's characters do it (NOTES 59): every effect needs one of 2000 packs (row +0x20); FUN_1434dbc80(*(gm+998h), pack) asks for it, the game's loader fetches it
// in the background, FUN_1434dbd40 says when it is there, FUN_1405e6f00 gives it back.
static const uintptr_t kRvaEffTab = 0x3f23660, kRvaPackAsk = 0x34dbc80, kRvaPackReady = 0x34dbd40, kRvaPackDrop = 0x5e6f00; typedef char (*PackFn)(void* mgr, uint16_t pack);
static uint16_t g_packs[64]; static int g_packN = 0; static volatile LONG g_effNeedA = -1, g_effNeedB = 0;
static int EffPack(int id) {
    __try { uint8_t* gm = *(uint8_t**)(g_base + kRvaGm); if (!gm || id < 0) return -1; uint8_t* t = *(uint8_t**)(gm + 0xa40 + (uint64_t)*(uint16_t*)(g_base + kRvaEffTab) * 8); if (!t || (uint64_t)id >= *(uint64_t*)(t + 0x10)) return -1;
        uint8_t* r = *(uint8_t**)(t + 0x20); if (!r) return -1; const uint16_t p = *(uint16_t*)(r + (size_t)id * 0x34 + 0x20); return p < 2000 ? p : -1; } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
static void* PackMgr() { __try { uint8_t* gm = *(uint8_t**)(g_base + kRvaGm); return gm ? *(void**)(gm + 0x998) : nullptr; } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; } }
static bool PackReady(int p) { __try { void* m = PackMgr(); return m && p >= 0 && ((PackFn)(g_base + kRvaPackReady))(m, (uint16_t)p); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static bool EffNeed(int id) {                               // game thread; true: the effect can be started now. Otherwise it is on its way (or there is none)
    const int p = EffPack(id); if (p < 0) return false; if (PackReady(p)) return true; for (int i = 0; i < g_packN; i++) if (g_packs[i] == p) return false; if (g_packN >= 64) return false;
    __try { ((PackFn)(g_base + kRvaPackAsk))(PackMgr(), (uint16_t)p); g_packs[g_packN++] = (uint16_t)p; } __except (EXCEPTION_EXECUTE_HANDLER) { Log("effect %d: asking for pack %d faulted", id, p); } return false;
}
static void PacksDrop() { void* m = PackMgr(); for (int i = 0; m && i < g_packN; i++) __try { ((PackFn)(g_base + kRvaPackDrop))(m, g_packs[i]); } __except (EXCEPTION_EXECUTE_HANDLER) {} g_packN = 0; }
static void EffTick() {                                     // game thread, every spawner tick
    const DWORD now = GetTickCount(); static std::vector<EffReq> wait;
    while (g_effOut < g_effIn) { wait.push_back(g_effQ[g_effOut & 63]); g_effOut++; }
    if (InterlockedExchange(&g_effStopAll, 0)) { wait.clear(); for (EffRun& r : g_effRun) if (r.h.serial) { EffStop(r.h); r.h.serial = 0; } }
    for (size_t i = 0; i < wait.size();) {
        const EffReq q = wait[i]; if ((LONG)(now - q.at) < 0) { i++; continue; } if (!EffNeed(q.id) && EffPack(q.id) >= 0 && now - q.at < 6000) { i++; continue; } wait.erase(wait.begin() + i);
        g_noteArg = q.id; const EffH h = EffPlay(q.id); g_noteArg = 0; uint8_t* o = EffObj(h); if (!o) { Log("effect %d: not available here (pack %d)", q.id, EffPack(q.id)); continue; } if (kDevTools && now - q.at > 50) Log("effect %d: its pack came after %lu ms", q.id, now - q.at);
        __try { float* m = (float*)(o + 0x70); const float c = cosf(q.yaw), s = sinf(q.yaw); for (int r = 0; r < 3; r++) { const float x = m[r * 4] * q.mul, y = m[r * 4 + 1] * q.mul, z = m[r * 4 + 2] * q.mul; m[r * 4] = x * c + z * s; m[r * 4 + 1] = y; m[r * 4 + 2] = z * c - x * s; } m[12] = q.p[0]; m[13] = q.p[1]; m[14] = q.p[2]; } __except (EXCEPTION_EXECUTE_HANDLER) {}
        for (EffRun& r : g_effRun) if (!r.h.serial || !EffObj(r.h)) { r = { h, now + q.life, q.id }; break; }
    }
    for (EffRun& r : g_effRun) if (r.h.serial && (LONG)(now - r.end) >= 0) { EffStop(r.h); r.h.serial = 0; }
    if (g_effNeedA == -2) { PacksDrop(); g_effNeedA = -1; } if (g_effNeedA >= 0) { for (int k = 0; k < 4 && g_effNeedA < g_effNeedB; k++) EffNeed((int)g_effNeedA++); if (g_effNeedA >= g_effNeedB) { g_effNeedA = -1; Log("effneed: %d packs of my own asked for", g_packN); } }
    if (g_effScanA >= 0) {                                    // script "effscan <from> <to>": which numbers can be started right now
        static char line[900]; static int n = 0; if (!n) line[0] = 0;
        for (int k = 0; k < 8 && g_effScanA < g_effScanB; k++) { const int id = (int)g_effScanA; g_effScanA++; const EffH h = EffPlay(id); if (!EffObj(h)) continue; EffStop(h); char t[12]; _snprintf_s(t, sizeof(t), _TRUNCATE, " %d", id); strcat_s(line, t); if (++n == 100) { Log("effscan:%s", line); n = 0; line[0] = 0; } }
        if (g_effScanA >= g_effScanB) { if (n) Log("effscan:%s", line); n = 0; line[0] = 0; g_effScanA = -1; Log("effscan: done"); }
    }
}
