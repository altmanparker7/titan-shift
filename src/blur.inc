// The game's own speed blur over the whole picture (NOTES 52): bool FUN_141446b00(picture pass, float strength, falloff, decay, int samples), asked once per picture; strength 0 switches it off ("EnableRadialBlur").
// The Armored Titan's run asks for it for as long as he runs, as a boss effect seen from the Scout's side. The jump at its start multiplies the strength with `mul`: 0 while the player is a Titan, 1 otherwise.
// (First try, build 141: the same value in FUN_14139a680 - that picture route is not in use in this game.)
static const uintptr_t kRvaBlur = 0x1446b00; struct BlurGate { volatile float mul, seen; volatile LONG n; }; static BlurGate* g_blur = nullptr; static bool g_blurHooked = false; static LONG64 g_blurOrigQ = 0; static volatile LONG g_blurKeep = 0;
static void BlurInstall(uint8_t* at) {                                // at: 0x80 free bytes in the page near the exe
    static const uint8_t e[8] = { 0xF3, 0x0F, 0x11, 0x5C, 0x24, 0x20, 0xF3, 0x0F }; const uintptr_t s = g_base + kRvaBlur; BlurGate* g = (BlurGate*)(at + 0x60); g->mul = 1.f; g->seen = 0.f; g->n = 0;
    Asm a = { at }; a.b({ 0x48, 0xB8 }); a.q(g);                                                  // mov rax,gate
    a.b({ 0xF3, 0x0F, 0x11, 0x48, 0x04, 0xF0, 0xFF, 0x40, 0x08, 0xF3, 0x0F, 0x59, 0x08 }); for (int i = 0; i < 6; i++) *a.p++ = e[i];       // movss [rax+4],xmm1 ; lock inc dword [rax+8] ; mulss xmm1,[rax] ; the moved instruction
    a.b({ 0xFF, 0x25, 0, 0, 0, 0 }); a.q((const void*)(s + 6)); FlushInstructionCache(GetCurrentProcess(), at, 0x80);
    if (memcmp((const void*)s, e, 8) || (s & 7)) Log("blur gate NOT installed: unexpected code at exe+0x%llx", (unsigned long long)kRvaBlur); else g_blurHooked = PatchJmp(s, at, &g_blurOrigQ);
    g_blur = g; Log("gates: the game's speed blur %s", g_blurHooked ? "is off while you are a Titan" : "stays");
}
static void BlurTick() { if (g_blur) g_blur->mul = g_transformed && !g_blurKeep ? 0.f : 1.f; }
static void BlurRemove() { if (g_blur) g_blur->mul = 1.f; if (g_blurHooked) UnpatchJmp(g_base + kRvaBlur, g_blurOrigQ); g_blurHooked = false; g_blur = nullptr; }
