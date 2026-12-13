// Clock, and (test builds only) which queue the game presents its picture on, for the test pictures (NOTES 57)
static double VfxNow() { LARGE_INTEGER q, f; QueryPerformanceCounter(&q); QueryPerformanceFrequency(&f); return (double)q.QuadPart / (double)f.QuadPart; }
static void** VfxRealChain(void* sc) {
    static uint8_t *lo = nullptr, *hi = nullptr; if (!lo) { lo = (uint8_t*)GetModuleHandleA("dxgi.dll"); if (!lo) return nullptr; hi = lo + ((IMAGE_NT_HEADERS*)(lo + ((IMAGE_DOS_HEADER*)lo)->e_lfanew))->OptionalHeader.SizeOfImage; }
    __try { void** w = (void**)sc; auto Dx = [](void* p) { __try { uint8_t* q = *(uint8_t**)p; return q >= lo && q < hi; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } };
        if (Dx(w)) return w; for (int i = 1; i < 8; i++) if ((uintptr_t)w[i] > 0x10000 && !((uintptr_t)w[i] & 7) && (uintptr_t)w[i] < 0x7fffffffffff && Dx(w[i])) return (void**)w[i]; } __except (EXCEPTION_EXECUTE_HANDLER) {} return nullptr;
}
static ID3D12CommandQueue* VfxQueueOf(void* sc, ID3D12CommandQueue* const* seen, int n, void*** where = nullptr) {
    void** w = VfxRealChain(sc); if (!w) return nullptr;
    __try { for (int i = 1; i < 128; i++) for (int k = 0; k < n; k++) if (seen[k] && w[i] == (void*)seen[k]) { if (where) *where = w + i; return seen[k]; } } __except (EXCEPTION_EXECUTE_HANDLER) {} return nullptr;
}
