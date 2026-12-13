// The transformation strike made of the game's own effects, in the world itself (NOTES 53): 1172 = a burst of yellow lightning with branches (about 2.6 m across at size 1, lasts a quarter of a second), 488 = the great white blast with
// its shock wave, 1131 = dark cloud with white lightning inside (from the Colossal Titan's own list), 1082-1085 = thick pale smoke thrown up from the ground, 1031 / 1033 / 1034 = rising steam, 312 = white flare (no longer used: it froze the game on some PCs,
// traced by a player in Nexus bug report 1192091). All found by looking at every number.
// g_plain (NOTES 74): the transformation without hand bite, camera scene and lightning; on after one that never finished (hang.inc) or by PlainTransform=1.
static volatile LONG g_plain = 0; static volatile DWORD g_markDue = 0;
static void TfMarkOn() { g_markDue = 0; HANDLE f = CreateFileA(DataPath("TitanShift.transforming"), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (f != INVALID_HANDLE_VALUE) { DWORD n; WriteFile(f, kVersion, (DWORD)strlen(kVersion), &n, nullptr); CloseHandle(f); } }
static void TfMarkDone() { g_markDue = (GetTickCount() + 8000) | 1; }      // the watcher takes the marker away 8 s later, when the lightning is over too
static float g_stP[3] = {}, g_stF[2] = { 0.f, 1.f }, g_stH = 2200.f;
static bool StrikeAt(uint8_t* c, float H) { __try { if (!c || *(uintptr_t*)(c + 0x8d0) != g_base + kRvaComponentVt) return false; memcpy(g_stP, c + 0x60, 12); g_stF[0] = *(float*)(c + 0x70); g_stF[1] = *(float*)(c + 0x78); g_stH = H; return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static void StBolt(float h, float side, float size, DWORD at) { const float a = StR(0.f, 6.283f); EffAsk(1172, g_stP[0] + cosf(a) * side, g_stP[1] + h, g_stP[2] + sinf(a) * side, StR(0.f, 6.283f), size, at, 700); }
static void StrikeHand(uint8_t* sc) {                          // sparks on the bitten hand
    if (g_plain || !StrikeAt(sc, 170.f)) return; const float l = sqrtf(g_stF[0] * g_stF[0] + g_stF[1] * g_stF[1]) + 1e-3f; g_stP[0] += g_stF[0] / l * 22.f; g_stP[2] += g_stF[1] / l * 22.f; float up = 146.f;
    if (g_armMode && g_armFrames && fabsf(g_armAt[0] - g_stP[0]) < 120.f && fabsf(g_armAt[2] - g_stP[2]) < 120.f) { g_stP[0] = g_armAt[0]; g_stP[2] = g_armAt[2]; up = g_armAt[1] - g_stP[1]; }      // exactly where the teeth are
    for (int i = 0; i < 4; i++) StBolt(up, 5.f, StR(0.22f, 0.4f), (DWORD)(i * 70)); StBolt(120.f, 20.f, 0.7f, 240);
}
static void StrikeLead(uint8_t* sc, float H, int type) {                 // from the first flash until the Titan stands there (the game needs one to two seconds to make him)
    if (g_plain || !StrikeAt(sc, H)) return; const float S = H / 2200.f, x = g_stP[0], y = g_stP[1], z = g_stP[2];
    EffAsk(1172, x, y + 150.f, z, 0.f, 10.f * S, 0, 700); for (int i = 0; i < 6; i++) StBolt(H * (0.12f + 0.52f * i), 0.04f * H, StR(9.f, 12.f) * S, (DWORD)(i * 12));       // the bolt from the sky, all at once
    for (int i = 0; i < 5; i++) StBolt(H * (0.25f + 0.55f * i), 0.06f * H, StR(8.f, 11.f) * S, (DWORD)(170 + i * 14));
    EffAsk(1131, x, y, z, 0.f, 2.2f * S, 60, 5000); EffAsk(1084, x, y, z, 0.f, 0.7f * S, 90, 6000); if (H > 5000.f) EffAsk(488, x, y + 0.2f * H, z, 0.f, 0.8f * S, 260, 7000);
    for (int i = 0; i < 26; i++) StBolt(H * StR(0.05f, i % 3 ? 0.9f : 2.2f), 0.16f * H, StR(4.f, 9.f) * S, (DWORD)(330 + i * 72));
}
static void StrikeBody(uint8_t* e, float H, int type) {                  // he stands there: the last great flash, smoke, steam, and lightning that still runs over him
    if (g_plain || !StrikeAt(e, H)) return; const float S = H / 2200.f, x = g_stP[0], y = g_stP[1], z = g_stP[2], T = 0.68f * H;      // T: his real height
    for (int i = 0; i < 6; i++) StBolt(H * (0.15f + 0.4f * i), 0.08f * H, StR(8.f, 12.f) * S, (DWORD)(i * 15)); EffAsk(1083, x, y, z, 0.f, 1.0f * S, 0, 6000); EffAsk(1085, x, y, z, 2.f, 0.8f * S, 120, 6000);
    const int steam[3] = { 1031, 1033, 1034 }; for (int i = 0; i < 3; i++) EffAsk(steam[i], x + StR(-0.12f, 0.12f) * H, y + T * (0.35f + 0.25f * i), z + StR(-0.12f, 0.12f) * H, StR(0.f, 6.f), 0.8f * S, (DWORD)(200 + 350 * i), 4500);
    for (int i = 0; i < 14; i++) StBolt(T * StR(0.1f, 1.f), 0.14f * H, StR(1.6f, 3.6f) * S, (DWORD)(260 + i * 130));
}
static void StrikeOff(uint8_t* e, float H, bool flash) {       // changing back: the body goes up in steam; the white flash only if it vanishes at once
    if (g_plain || !StrikeAt(e, H)) return; const float S = H / 2200.f, x = g_stP[0], y = g_stP[1], z = g_stP[2], T = 0.68f * H; EffAsk(1083, x, y, z, 0.f, 1.0f * S, 0, 6000); EffAsk(1084, x, y + 0.3f * T, z, 1.f, 0.9f * S, 60, 6000);
    const int steam[3] = { 1031, 1033, 1034 }; for (int i = 0; i < 3; i++) EffAsk(steam[i], x + StR(-0.15f, 0.15f) * H, y + T * (0.2f + 0.3f * i), z + StR(-0.15f, 0.15f) * H, StR(0.f, 6.f), 0.9f * S, (DWORD)(80 * i), 5000); if (flash) for (int i = 0; i < 5; i++) StBolt(T * StR(0.1f, 0.9f), 0.1f * H, StR(2.f, 4.f) * S, (DWORD)(i * 60));
}
// The Colossal Titan's transformation is an explosion (NOTES 55): white flash with shock wave, fire core, a ring of dust running outwards, a stem of smoke that rises and spreads into a cap. Its pressure wave runs 150 m/s up to g_nukeM
// metres and kills the Titans it passes, the game's own way; people are left alone. Built from effects looked at one by one; the whole has NOT been looked at in the game yet.
static volatile LONG g_nukeM = 250; static uint8_t* g_nukeBy = nullptr; static DWORD g_nukeT0 = 0; static float g_nukeP[3] = {}; static int g_nukeN = 0;
static void StrikeNuke(uint8_t* e, float H) {
    if (!StrikeAt(e, H)) return; const float S = H / 2200.f, x = g_stP[0], y = g_stP[1], z = g_stP[2], T = 0.68f * H;
    if (!g_plain) {      // the Titans still die in plain mode, only the sight of it is left out
    EffAsk(488, x, y + 0.15f * T, z, 0.f, 1.5f * S, 0, 8000); EffAsk(488, x, y + 0.5f * T, z, 1.6f, 1.0f * S, 350, 8000);
    for (int i = 0; i < 4; i++) { const float a = i * 1.571f + 0.4f; EffAsk(1090, x + cosf(a) * 0.18f * H, y + T * (0.1f + 0.12f * i), z + sinf(a) * 0.18f * H, a, 1.6f * S, (DWORD)(60 + i * 110), 5000); }
    for (int r = 0; r < 3; r++) for (int i = 0; i < 6; i++) { const float a = i * 1.0472f + r * 0.52f, d = 3500.f + 4500.f * r; EffAsk(i & 1 ? 1083 : 1085, x + cosf(a) * d, y, z + sinf(a) * d, a, (0.55f + 0.15f * r) * S, (DWORD)(120 + 300 * r), 6500); }
    for (int i = 0; i < 6; i++) EffAsk(i & 1 ? 1084 : 1083, x + StR(-0.04f, 0.04f) * H, y + T * (0.35f + 0.33f * i), z + StR(-0.04f, 0.04f) * H, StR(0.f, 6.f), 0.9f * S, (DWORD)(350 + i * 330), 9000);      // the stem
    for (int i = 0; i < 7; i++) { const float a = i * 1.0472f, d = i == 6 ? 0.f : 0.42f * H; EffAsk(1084, x + cosf(a) * d, y + T * (i == 6 ? 2.6f : 2.25f), z + sinf(a) * d, a, 1.3f * S, (DWORD)(2100 + i * 70), 9500); }   // the cap
    for (int i = 0; i < 12; i++) StBolt(T * StR(0.2f, 2.2f), 0.2f * H, StR(4.f, 8.f) * S, (DWORD)(150 + i * 190));
    }
    memcpy(g_nukeP, g_stP, 12); g_nukeN = 0; g_nukeT0 = GetTickCount(); g_nukeBy = e; Log("nuke: the Colossal Titan's explosion, pressure wave up to %ld m", g_nukeM);
}
static void NukeTick(uint8_t* me) {                            // every frame of the form's own update
    if (!g_nukeBy || me != g_nukeBy) return; const float s = (GetTickCount() - g_nukeT0) * 0.001f, lim = g_nukeM * 100.f, r = (std::min)(lim, s * 15000.f);
    if (s < 2.6f) Shake(FormH() * 0.03f * (1.f - s / 2.8f)); else if (s > 4.f) { Log("nuke: %d Titans killed by it", g_nukeN); g_nukeBy = nullptr; return; }
    __try {
        uint8_t* pool = *(uint8_t**)(me + 0xae0); if (!pool) return;
        for (int li = 0; li < 2; li++) {
            uint8_t* l = *(uint8_t**)(pool + 8 * li); if (!l) continue; const uint64_t cnt = *(uint64_t*)(l + 0xaf0); if (cnt > 350) continue;
            for (uint64_t i = 0; i < cnt; i++) {
                uint8_t* c = *(uint8_t**)(l + 8 * i); if (!c || c == me || (*(uint64_t*)(c + 0x90) & 2) || *(uint16_t*)(c + 0x44) < 400 || *(c + 0x20b) != 1) continue;
                uint8_t* ctl = *(uint8_t**)(c + 0xb00); if (!ctl || *(uintptr_t*)ctl != g_base + kRvaControllerVt) continue;
                const float dx = *(float*)(c + 0x60) - g_nukeP[0], dz = *(float*)(c + 0x68) - g_nukeP[2]; if (dx * dx + dz * dz < r * r && SlayByForm(c)) { g_nukeN++; HitShow(c, nullptr, 0, 4.f); }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
