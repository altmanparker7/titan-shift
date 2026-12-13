// The game's own sounds (NOTES 59). FUN_1433d8fc0(number, place, who) starts any sound whose bank is in memory: the place block (0x60 bytes, empty one at exe+0x3f2d190) begins with the position in cm. Each Titan has his own
// bank; the game's loader brings it together with his moves. FUN_1433ebb80(bank 0..213) makes sure a bank is there; it waits for the disk, so never on the game's thread.
static const uintptr_t kRvaSndPlay = 0x33d8fc0, kRvaSndDef = 0x3f2d190, kRvaSndBank = 0x33ebb80;
typedef uint32_t (*SndPlayFn)(uint32_t h, const float* place, uint32_t who); typedef bool (*SndBankFn)(uint8_t n);
struct SndReq { uint32_t h; float p[3], vol, pit; DWORD at; };      // place block: +28h loudness (1), +2Ch pitch (0)
static SndReq g_sndQ[32]; static volatile LONG g_sndIn = 0; static LONG g_sndOut = 0;
static void SndAsk(uint32_t h, float x, float y, float z, DWORD delay, float vol = 1.f, float pit = 0.f) { const LONG i = g_sndIn; if (!h || i - g_sndOut >= 32) return; g_sndQ[i & 31] = { h, { x, y, z }, vol, pit, GetTickCount() + delay }; InterlockedIncrement(&g_sndIn); }
static void SndTick() {                                     // game thread, every spawner tick
    static std::vector<SndReq> wait; const DWORD now = GetTickCount(); while (g_sndOut < g_sndIn) { wait.push_back(g_sndQ[g_sndOut & 31]); g_sndOut++; }
    for (size_t i = 0; i < wait.size();) {
        const SndReq q = wait[i]; if ((LONG)(now - q.at) < 0) { i++; continue; } wait.erase(wait.begin() + i); uint32_t r = 0;
        __try { alignas(16) float b[24]; memcpy(b, (void*)(g_base + kRvaSndDef), sizeof(b)); memcpy(b, q.p, 12); b[10] = q.vol; b[11] = q.pit; r = ((SndPlayFn)(g_base + kRvaSndPlay))(q.h, b, 0); } __except (EXCEPTION_EXECUTE_HANDLER) { Log("sound %08x: fault", q.h); }
        if (kDevTools) Log("sound %08x (loudness %.2f, pitch %.2f): %s", q.h, q.vol, q.pit, r ? "playing" : "not available");
    }
}
static void SndBank(int n) { if (n < 0 || n >= 214) return; bool ok = false; __try { ok = ((SndBankFn)(g_base + kRvaSndBank))((uint8_t)n); } __except (EXCEPTION_EXECUTE_HANDLER) {} Log("sound bank %d: %s", n, ok ? "in memory" : "not available"); }      // worker thread only
