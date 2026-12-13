// Plays any state of the Scout's own motion bank (group 0) on him: the running state's first transition is copied into memory of the mod (never freed: the machine keeps pointing at it) with another target, no window, no conditions.
// "scplay <state> [blend s] [start s]" one state; "scscan <ms>" every state listed in mod\scan.txt, with the smallest distance between the hands and the head in each (looks for the hand bite).
static uint8_t* g_scT = nullptr; static uint8_t* volatile g_scChar = nullptr; static volatile LONG g_scPlay = 0; static float g_scBlend = 0.15f, g_scStart = -1.f;
static uint8_t* ScNode(uint32_t id) { size_t n = 0; uint8_t* b = BankNodes(0, &n); if (!b) return nullptr; for (size_t i = 0; i < n; i++) if (*(uint32_t*)(b + i * 0x140) == id) return b + i * 0x140; return nullptr; }
static bool ScPos(uint8_t* c, float* p) { __try { memcpy(p, c + 0x60, 12); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static uint8_t* ScSlot(uint8_t* ch) { __try { uint8_t* ctl = *(uint8_t**)(ch + 0xb00); if (!ctl || *(uintptr_t*)ctl != g_base + kRvaControllerVt) return nullptr; uint8_t* comp = *(uint8_t**)(ctl + 0x2d0); return comp ? comp + 0x20 : nullptr; } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; } }
static bool ScPlay(uint8_t* ch, uint32_t id, float blend, float start) {
    uint8_t* s = ScSlot(ch); uint8_t* to = ScNode(id); if (!s || !to) return false;
    __try {
        uint8_t* nd = *(uint8_t**)s; if (!nd) return false; uint8_t* l = *(uint8_t**)(nd + 0xd0); if (!l) return false; uint8_t** a = *(uint8_t***)(l + 8); uint8_t** e = *(uint8_t***)(l + 16); if (!a || a == e || !*a) return false;
        if (!g_scT) g_scT = (uint8_t*)VirtualAlloc(nullptr, 0x8000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!g_scT) return false;
        static int turn = 0; uint8_t* t = g_scT + (size_t)(turn++ % 64) * 0x100; memcpy(t, *a, 0xf0);
        *(float*)(t + 0x14) = -1.f; *(float*)(t + 0x18) = -1.f; *(uint64_t*)(t + 0x20) &= ~kEndOnly; *(uint16_t*)(t + 0xb8) = 0xffff; *(float*)(t + 0xc0) = start; *(float*)(t + 0xcc) = blend; *(uint8_t**)(t + 0xd8) = to;
        *(uint64_t*)(s + 0x98) = (uint64_t)t; return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static uint32_t g_ssIds[1600]; static size_t g_ssN = 0;          // plain arrays: __try and objects with a destructor do not mix in one function
struct ScScan { size_t i = 0; DWORD t0 = 0, ms = 900; float best = 1e9f, at = 0, home[3] = {}; int near_ = 0, took = 0, hand = 0; FILE* f = nullptr; bool on = false; };
static ScScan g_ss; static volatile LONG g_ssAsk = 0, g_ssStop = 0, g_ssHead = 8, g_ssL = 26, g_ssR = 27;      // named bones of a human (script scbones): 8 / 9 head, 24 / 25 wrists, 26 / 27 hands
static float ScDist(uint8_t* ctl, int a, int b) { float p[3], q[3]; if (!BoneAt(ctl, a, p) || !BoneAt(ctl, b, q)) return 1e9f; const float x = p[0] - q[0], y = p[1] - q[1], z = p[2] - q[2]; return sqrtf(x * x + y * y + z * z); }
static uint8_t* g_ssHid = nullptr;
static void ScHide(uint8_t* c) {                             // while moves are being looked through, the Titans take the Scout for one of their own (the same switch the transformation uses)
    if (c && !g_ssHid) { SetTeam(c, 1); g_ssHid = c; } else if (!c && g_ssHid) { if (!g_transformed && g_ssHid == g_scChar) SetTeam(g_ssHid, 0); g_ssHid = nullptr; }
}
static void ScTick() {                                       // game thread, every spawner tick
    uint8_t* sc = g_transformed ? nullptr : g_scChar; if (!sc) { ScHide(nullptr); if (g_ss.on) { g_ss.on = false; if (g_ss.f) fclose(g_ss.f); g_ss.f = nullptr; Log("scscan: ended, no Scout"); } return; }
    if (const LONG id = InterlockedExchange(&g_scPlay, 0)) Log("scplay: state %u %s", (uint32_t)id, ScPlay(sc, (uint32_t)id, g_scBlend, g_scStart) ? "asked for" : "NOT possible");
    if (const LONG ms = InterlockedExchange(&g_ssAsk, 0)) {
        ScScan& S = g_ss; if (S.f) fclose(S.f); S = ScScan(); g_ssN = 0; S.ms = (DWORD)ms; FILE* f = nullptr; if (fopen_s(&f, DataPath("scan.txt"), "r") == 0 && f) { unsigned v; while (fscanf_s(f, "%u", &v) == 1) { if (g_ssN < 1600) g_ssIds[g_ssN++] = v; }; fclose(f); }
        fopen_s(&S.f, DataPath("scan_out.txt"), "w"); ScPos(sc, S.home); S.on = g_ssN && S.f; InterlockedExchange(&g_ssStop, 0); if (S.on) ScHide(sc); Log("scscan: %zu states, %ld ms each", g_ssN, ms);
    }
    ScScan& S = g_ss; if (!S.on) { ScHide(nullptr); return; } __try { uint8_t* ctl = *(uint8_t**)(sc + 0xb00); uint8_t* s = ScSlot(sc); if (!s) return; const DWORD now = GetTickCount();
        if (g_ssStop || S.i > g_ssN) { S.on = false; fclose(S.f); S.f = nullptr; Log("scscan: done (%zu)", S.i); return; }
        if (S.t0) {
            uint8_t* nd = *(uint8_t**)s; const bool in = nd && *(uint32_t*)nd == g_ssIds[S.i - 1];
            if (in) { S.took++; const float l = ScDist(ctl, g_ssL, g_ssHead), r = ScDist(ctl, g_ssR, g_ssHead), d = l < r ? l : r; if (d < S.best) { S.best = d; S.at = *(float*)(s + 0x80); S.hand = l < r ? 0 : 1; } if (d < 28.f) S.near_++; }
        }
        if (!S.t0 || now - S.t0 >= S.ms) {
            if (S.t0) { uint8_t* n = ScNode(g_ssIds[S.i - 1]); fprintf(S.f, "%u %d %d %.1f %.2f %d %d\n", g_ssIds[S.i - 1], n ? *(int*)(n + 4) : 0, S.took, S.best, S.at, S.near_, S.hand); if (S.i % 20 == 0) fflush(S.f); }
            if (S.i >= g_ssN) { S.i = g_ssN + 1; return; }
            float p[3]; if (ScPos(sc, p)) { const float d[3] = { S.home[0] - p[0], S.home[1] - p[1], S.home[2] - p[2] }; if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > 300.f * 300.f) ShiftMotion(ctl, d); }
            ScPlay(sc, g_ssIds[S.i], 0.f, -1.f); S.i++; S.t0 = now; S.best = 1e9f; S.at = 0; S.near_ = S.took = S.hand = 0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { S.on = false; Log("scscan: fault at state %zu", S.i); }
}
static void ScBones() {                                      // script "scbones": the 50 named bones of the Scout, relative to his feet
    uint8_t* sc = g_scChar; float p[3]; if (!sc || !ScPos(sc, p)) return; uint8_t* ctl = *(uint8_t**)(sc + 0xb00); char b[1400]; int k = 0; for (int i = 0; i < 50; i++) { float o[3]; if (BoneAt(ctl, i, o)) k += snprintf(b + k, sizeof(b) - k, " %d(%.0f %.0f %.0f)", i, o[0] - p[0], o[1] - p[1], o[2] - p[2]); } Log("scbones:%s", k ? b : " none");
}
static void ScCmd(const char* op, const char* text) {                 // script commands "sc..."
    std::vector<Char> v = Collect(); const Char* p = FindPlayer(v); g_scChar = p ? p->b : nullptr;
    if (!_stricmp(op, "scplay")) { unsigned id = 0; float b = 0.15f, st = -1.f; sscanf_s(text, "%u %f %f", &id, &b, &st); g_scBlend = b; g_scStart = st; InterlockedExchange(&g_scPlay, (LONG)id); }
    else if (!_stricmp(op, "scbones")) ScBones(); else if (!_stricmp(op, "scstop")) InterlockedExchange(&g_ssStop, 1);
    else if (!_stricmp(op, "scscan")) { int ms = 900; sscanf_s(text, "%d", &ms); InterlockedExchange(&g_ssAsk, ms); }
}
