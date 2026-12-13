// The body the player leaves behind when he changes back (NOTES 59). It goes down the game's own way - every form's motion bank has death states, reached through transition category 29 - lies there
// steaming and fades away slowly; only then it is taken away. All of it runs inside the body's own update, on the game's thread, and stands still while the game is paused.
struct Corpse { uint8_t* volatile ch; uint16_t type; int group, nDead, nFx; uint32_t dead[16]; float H, age, down, fx, al; bool killed, told; DWORD seen; uint32_t first; };
static Corpse g_corpse[3]; static volatile LONG g_corpseOn = 1, g_corpseLie = 4500, g_corpseFade = 6000, g_corpsePick = 0;      // ms he lies there, ms he takes to fade, clip to prefer (0 = automatic)
static bool IsCorpse(const uint8_t* c) { if (c) for (const Corpse& k : g_corpse) if (k.ch == c) return true; return false; }
static void CorpseForget() { for (Corpse& k : g_corpse) k.ch = nullptr; }                // a new mission: the old bodies are gone with the old one
static bool IsDeadState(const Corpse& k, uint32_t id) { for (int i = 0; i < k.nDead; i++) if (k.dead[i] == id) return true; return false; }
static void DeadAdd(Corpse& k, uint32_t id) { if (!IsDeadState(k, id) && k.nDead < 16) k.dead[k.nDead++] = id; }
static void DeadStates(Corpse& k) {                           // every state of the bank that category 29 leads to, and what follows those by itself
    size_t n = 0; uint8_t* b = BankNodes(k.group, &n); if (!b) return;
    __try {
        for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i < n; i++) {
            uint8_t* nd = b + i * 0x140; if (pass && !IsDeadState(k, *(uint32_t*)nd)) continue; uint8_t* l = *(uint8_t**)(nd + 0xd0); if (!l) continue;
            uint8_t** p = *(uint8_t***)(l + 8); uint8_t** e = *(uint8_t***)(l + 0x10); if (!p || e < p || e - p > 5000) continue;
            for (; p != e; ++p) { uint8_t* t = *p; uint8_t* tg = t ? *(uint8_t**)(t + 0xd8) : nullptr; if (tg && *(uint16_t*)(t + 0xe8) == (pass ? 0xffff : 29)) DeadAdd(k, *(uint32_t*)tg); }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
static void CorpseAsk(uint8_t* slot0, int pick) {             // asks for the death state, the way the game's own AI asks for a move
    uint8_t* node = *(uint8_t**)slot0; uint8_t* l = node ? *(uint8_t**)(node + 0xd0) : nullptr; if (!l) return;
    uint8_t** p = *(uint8_t***)(l + 8); uint8_t** e = *(uint8_t***)(l + 0x10); if (!p || e < p || e - p > 5000) return; uint64_t best = 0; int bestW = 0;
    for (; p != e; ++p) {
        uint8_t* t = *p; uint8_t* tg = t ? *(uint8_t**)(t + 0xd8) : nullptr; if (!tg || *(uint16_t*)(t + 0xe8) != 29 || (*(uint64_t*)(t + 0x20) & kEndOnly) || *(float*)(t + 0x14) > 0.f) continue;
        const int clip = *(int*)(tg + 4); int w = clip == pick ? 100 : clip == 5070 ? 30 : clip == 5080 ? 20 : clip >= 100000 ? 10 : 5; if (*(uint16_t*)(t + 0xb8) == 0xffff) w++;
        if (w > bestW) { bestW = w; best = (uint64_t)t; }
    }
    if (best) *(uint64_t*)(slot0 + 0x98) = best;
}
static bool CorpseStart(uint8_t* e, float H, int type, int group) {          // worker thread, right after the player has stepped out
    if (!g_corpseOn || !e) return false;
    Corpse* f = nullptr; for (Corpse& k : g_corpse) if (!k.ch) { f = &k; break; }
    if (!f) { f = &g_corpse[0]; for (Corpse& k : g_corpse) if (k.age > f->age) f = &k; RequestDespawn(f->ch); f->ch = nullptr; }
    Corpse& k = *f; k.type = (uint16_t)type; k.group = group; k.nDead = k.nFx = 0; k.H = H; k.age = k.fx = 0.f; k.down = -1.f; k.al = 1.f; k.killed = k.told = false; k.seen = GetTickCount(); k.first = 0;
    DeadStates(k); InterlockedExchangePointer((void* volatile*)&k.ch, e); Log("body: left behind (type %d, group %d, %d death states)", type, group, k.nDead); return true;
}
static void CorpseFadeAt(uint8_t* ctl, float al) {            // opacity of the body: the game's own fade factor (see HideVisual)
    uint8_t* vis = *(uint8_t**)(ctl + 0x308); if (!vis || *(uintptr_t*)vis != g_base + kRvaVisualVt || *(uint8_t**)(vis + 8) != ctl) return;
    uint8_t* inst = *(uint8_t**)(vis + 0x40); uint8_t* rec = inst ? *(uint8_t**)(inst + 0x190) : nullptr; if ((uintptr_t)rec < 0x10000000000ull || (uintptr_t)rec > 0x7ff000000000ull) return;
    *(float*)(rec + 0x28) = al; *(float*)(rec + 0x2c) = 0.f; *(float*)(rec + 0x30) = 0.f;
}
static void CorpseTick(uint8_t* ch, bool late) {              // before and after the body's own update
    for (Corpse& k : g_corpse) {
        if (k.ch != ch) continue;
        __try {
            if (*(uint16_t*)(ch + 0x44) != k.type) { k.ch = nullptr; return; }           // the place in memory belongs to somebody else by now
            uint8_t* ctl = *(uint8_t**)(ch + 0xb00); const bool ok = ctl && *(uintptr_t*)ctl == g_base + kRvaControllerVt;
            if (late) { if (ok && k.al < 1.f) CorpseFadeAt(ctl, k.al); return; }
            const DWORD now = GetTickCount(); const float dt = (std::min)((DWORD)100, now - k.seen) * 0.001f; k.seen = now; k.age += dt;
            if (ok) {
                uint8_t* comp = *(uint8_t**)(ctl + 0x2d0); uint8_t* slot0 = comp ? comp + 0x20 : nullptr; uint8_t* nd = slot0 ? *(uint8_t**)slot0 : nullptr; const uint32_t id = nd ? *(uint32_t*)nd : 0; const bool dead = IsDeadState(k, id);
                if (!k.killed) { k.killed = true; const bool s = Slay(ch); Log("body: the game's own death %s", s ? "asked for" : "is not allowed for him, only the fall"); }
                if (!dead && slot0 && k.age < 25.f) CorpseAsk(slot0, (int)g_corpsePick);
                if (dead && k.down < 0.f) { k.down = k.age; k.first = id; Log("body: goes down after %.2f s (state %u, clip %d)", k.age, id, *(int*)(nd + 4)); }
                else if (k.down < 0.f && k.age > 5.f) { k.down = k.age; Log("body: no death state came within 5 s (state %u, clip %d), fading him where he stands", id, nd ? *(int*)(nd + 4) : 0); }
                const float lie = k.down < 0.f ? 0.f : (k.age - k.down) * 1000.f - g_corpseLie, s = lie / (float)(std::max)(500L, (LONG)g_corpseFade);
                k.al = s <= 0.f ? 1.f : s >= 1.f ? 0.f : 1.f - s * s * (3.f - 2.f * s);
                if (k.age >= k.fx && s < 0.75f && EffMgr()) {       // steam rises from his own limbs, wherever they lie
                    static const int kSteam[3] = { 1031, 1033, 1034 }; const float S = k.H / 2200.f; float p[3];
                    k.fx = k.age + (s > 0.f ? 0.20f : 0.32f); for (int i = 0; i < 6; i++) if (BoneAt(ctl, (int)StR(0.f, 49.9f), p)) { EffAsk(kSteam[k.nFx % 3], p[0], p[1], p[2], StR(0.f, 6.28f), StR(0.55f, 0.95f) * S, 0, 4200); break; }
                    if (k.down >= 0.f && k.nFx % 6 == 5 && BoneAt(ctl, (int)StR(0.f, 49.9f), p)) EffAsk(1083, p[0], p[1], p[2], StR(0.f, 6.28f), 0.45f * S, 0, 5000);
                    k.nFx++;
                }
            }
            if (k.al <= 0.f || k.age > 30.f) { RequestDespawn(ch); Log("body: gone after %.1f s", k.age); k.ch = nullptr; }
        } __except (EXCEPTION_EXECUTE_HANDLER) { k.ch = nullptr; }
        return;
    }
}
