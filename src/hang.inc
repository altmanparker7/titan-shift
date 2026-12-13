// NOTES 74: players report the game freezing as the lightning strikes (Nexus, 1.1.1 / 1.1.2); it does not happen on the machine the mod is
// made on. So (1) a watcher writes down where the game's threads stand when its window stops answering (module + offset only), and (2) a
// transformation that never finished is remembered: from then on the plain one is used (g_plain, strike.inc).
static DWORD g_workTid = 0; static HANDLE g_watchThread = nullptr;
static void AddrText(uintptr_t a, char* out, size_t n) {
    HMODULE m = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)a, &m) && m) {
        char f[MAX_PATH] = ""; GetModuleFileNameA(m, f, sizeof(f)); const char* b = strrchr(f, '\\');
        _snprintf_s(out, n, _TRUNCATE, "%s+%llx", b ? b + 1 : f, (unsigned long long)(a - (uintptr_t)m));
    } else _snprintf_s(out, n, _TRUNCATE, "?%llx", (unsigned long long)a);
}
static bool AfterCall(uintptr_t a) {                        // is this an address a call would return to
    __try {
        MEMORY_BASIC_INFORMATION mi; if (!VirtualQuery((void*)a, &mi, sizeof(mi)) || mi.Type != MEM_IMAGE) return false;
        if (!(mi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) || a - (uintptr_t)mi.BaseAddress < 8) return false;
        const uint8_t* p = (const uint8_t*)a;
        return p[-5] == 0xE8 || (p[-2] == 0xFF && (p[-1] & 0x38) == 0x10) || (p[-3] == 0xFF && (p[-2] & 0x38) == 0x10)
            || (p[-4] == 0xFF && (p[-3] & 0x38) == 0x10) || (p[-6] == 0xFF && (p[-5] & 0x38) == 0x10) || (p[-7] == 0xFF && (p[-6] & 0x38) == 0x10);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// The thread is held only while its registers and the top of its stack are copied: nothing in that time may take a lock (the held thread could own it).
static void DumpThread(DWORD tid, const char* who) {
    HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, tid); if (!h) return;
    static uint8_t copy[0x10000]; size_t got = 0; CONTEXT c = {}; c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
    if (SuspendThread(h) != (DWORD)-1) {
        MEMORY_BASIC_INFORMATION mi;
        if (GetThreadContext(h, &c) && VirtualQuery((void*)c.Rsp, &mi, sizeof(mi)) && mi.State == MEM_COMMIT) {
            got = (std::min)(sizeof(copy), (size_t)((uintptr_t)mi.BaseAddress + mi.RegionSize - c.Rsp));
            __try { memcpy(copy, (const void*)c.Rsp, got); } __except (EXCEPTION_EXECUTE_HANDLER) { got = 0; }
        }
        ResumeThread(h);
    }
    CloseHandle(h);
    char at[96] = "?"; if (c.Rip) AddrText((uintptr_t)c.Rip, at, sizeof(at)); Log("hang: the %s thread (%lu) is at %s; called from:", who, tid, at);
    char line[800] = ""; int n = 0, all = 0;
    for (size_t i = 0; i + 8 <= got && all < 40; i += 8) {
        const uintptr_t a = *(const uintptr_t*)(copy + i); if (a < 0x10000 || !AfterCall(a)) continue;
        char t[96]; AddrText(a, t, sizeof(t)); strcat_s(line, " "); strcat_s(line, t); all++; if (++n == 8) { Log("hang:  %s", line); line[0] = 0; n = 0; }
    }
    if (n) Log("hang:  %s", line);
}
static void HangReport(const char* why) {
    DWORD pid = 0; const DWORD wtid = g_gameWnd ? GetWindowThreadProcessId(g_gameWnd, &pid) : 0;
    Log("hang: %s (transforming %ld, a Titan %ld, the mod's step on the game thread %ld, effect %ld, that thread last ran %lu ms ago)",
        why, (long)g_tfBusy, (long)g_transformed, (long)g_noteStep, (long)g_noteArg, g_beatAt ? GetTickCount() - g_beatAt : 0);
    if (wtid) DumpThread(wtid, "window");
    if (g_gameTid && g_gameTid != wtid) DumpThread(g_gameTid, "game step");
    if (g_workTid && g_tfBusy) DumpThread(g_workTid, "mod");
}
static DWORD WINAPI WatchThread(LPVOID) {
    int reports = 0; bool was = false; DWORD usedAt = 0;
    while (!g_panelQuitReq) {
        Sleep(500); const DWORD now = GetTickCount();
        __try {
            if (!g_gameWnd || !IsWindow(g_gameWnd)) { g_gameWnd = nullptr; EnumWindows(EnumWnd, 0); }
            const bool shut = g_gameWnd && IsHungAppWindow(g_gameWnd);
            const bool still = !shut && g_tfBusy && g_beatAt && now - g_beatAt > 8000 && GameHasFocus();   // the window answers but the game's step stands
            if (g_tfBusy || g_transformed) usedAt = now | 1;
            if ((shut || still) && !was && usedAt && now - usedAt < 120000 && reports < 3) { reports++; HangReport(shut ? "the game's window stopped answering" : "the game stands still"); }
            was = shut || still;
            if (g_markDue && !g_tfBusy && !was && (LONG)(now - g_markDue) >= 0) { DeleteFileA(DataPath("TitanShift.transforming")); g_markDue = 0; }
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
    return 0;
}
static bool ByThisVersion(const char* path) {               // both marker files carry the version that wrote them
    FILE* f = nullptr; char b[400] = {}; if (fopen_s(&f, path, "rb") || !f) return false; fread(b, 1, sizeof(b) - 1, f); fclose(f); return strstr(b, kVersion) != nullptr;
}
static void PlainCheck() {                                  // at the start: did the last transformation ever finish?
    const char* mark = DataPath("TitanShift.transforming"); const char* flag = DataPath("TitanShift.plain");
    if (GetFileAttributesA(mark) != INVALID_FILE_ATTRIBUTES) {
        FILE* f = nullptr;
        if (ByThisVersion(mark) && !fopen_s(&f, flag, "wb") && f) { fprintf(f, "Titan Shift %s wrote this because a transformation froze or closed the game.\r\nWhile this file is here: no hand bite, no camera scene, no lightning.\r\nDelete it to get the full transformation back.\r\n", kVersion); fclose(f); }
        DeleteFileA(mark); Log("safe mode: the last transformation never finished (the game froze or closed during it)");
    }
    // A switch set by an older version is dropped: what froze there may be fixed, so the full transformation is tried again.
    if (GetFileAttributesA(flag) != INVALID_FILE_ATTRIBUTES && !ByThisVersion(flag) && DeleteFileA(flag)) Log("safe mode: off again, it was set by an older version of the mod");
    const bool kept = GetFileAttributesA(flag) != INVALID_FILE_ATTRIBUTES; if (kept) g_plain = 1;
    if (g_plain) { g_thumb = 0; g_sceneOn = 0; Log("safe mode: the plain transformation (no hand bite, camera scene or lightning)%s", kept ? "; delete TitanShift.plain to get the full one back" : ", as set in TitanShift.ini"); }
}
