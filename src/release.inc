// The released file is a dinput8.dll next to AOT3.exe (or TitanShift.asi for a mod loader). The game loads it by itself; it hands the one
// function the game wants on to Windows' own dinput8.dll. Development builds are injected and use none of the waiting below.
static HMODULE RealDinput() {                      // always Windows' own file, never another mod's and never this one
    static HMODULE m = nullptr; if (m) return m;
    char p[MAX_PATH]; const UINT n = GetSystemDirectoryA(p, MAX_PATH); if (!n || n > MAX_PATH - 16) return nullptr;
    strcat_s(p, "\\dinput8.dll"); m = LoadLibraryA(p); return m;
}

#ifdef TITAN_RELEASE
#pragma comment(linker, "/export:DirectInput8Create=ProxyDirectInput8Create")
extern "C" HRESULT WINAPI ProxyDirectInput8Create(HINSTANCE inst, DWORD ver, const GUID* iid, void** out, void* outer) {
    typedef HRESULT (WINAPI* Fn)(HINSTANCE, DWORD, const GUID*, void**, void*);
    static Fn fn = nullptr; if (!fn) if (HMODULE m = RealDinput()) fn = (Fn)GetProcAddress(m, "DirectInput8Create");
    return fn ? fn(inst, ver, iid, out, outer) : E_FAIL;
}

// The addresses in this mod belong to one build of AOT3.exe. Any other build: do nothing at all.
static const DWORD kGameStamp = 0x6b06aa53, kGameSize = 0x0435c000;

static BOOL CALLBACK FindMainWindow(HWND w, LPARAM out) {
    DWORD pid = 0; GetWindowThreadProcessId(w, &pid); RECT r;
    if (pid != GetCurrentProcessId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER) || !GetWindowRect(w, &r) || r.right - r.left < 300 || r.bottom - r.top < 200) return TRUE;
    *(HWND*)out = w; return FALSE;
}

static bool ReleaseGate() {
    const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)g_base; const IMAGE_NT_HEADERS64* nt = (const IMAGE_NT_HEADERS64*)(g_base + dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != kGameStamp || nt->OptionalHeader.SizeOfImage != kGameSize) {
        Log("this is not the game version the mod was made for (build %08lx / %08lx, made for %08lx / %08lx). The mod stays off, the game runs as always.",
            nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage, kGameStamp, kGameSize);
        return false;
    }
    char nm[64]; _snprintf_s(nm, sizeof(nm), _TRUNCATE, "Local\\TitanShift_%lu", GetCurrentProcessId());
    CreateMutexA(nullptr, FALSE, nm); if (GetLastError() == ERROR_ALREADY_EXISTS) { Log("the mod is in the game folder twice. This second copy stays off."); return false; }
    Log("game version is right, waiting for the game to start");
    HWND w = nullptr; while (!w) { Sleep(500); EnumWindows(FindMainWindow, (LPARAM)&w); }
    for (;;) {                                     // the game needs about 25 s from its start until everything the mod connects to is there
        FILETIME c, e, k, u, n; if (!GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) { Sleep(25000); break; } GetSystemTimeAsFileTime(&n);
        const uint64_t age = ((((uint64_t)n.dwHighDateTime << 32) | n.dwLowDateTime) - (((uint64_t)c.dwHighDateTime << 32) | c.dwLowDateTime)) / 10000;
        if (age > 26000) break; Sleep(250);
    }
    return true;
}
#else
static bool ReleaseGate() { return true; }
#endif
