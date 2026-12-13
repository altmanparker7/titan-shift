// Where the mod keeps its files. Nothing here is a fixed path of one PC.
//   released file (TITAN_RELEASE): <folder of AOT3.exe>\TitanShift\ ; if that folder cannot be written, %LOCALAPPDATA%\TitanShift\
//   development build:             the folder above the DLL (mod\out\x.dll -> mod\)
static const char* kVersion = "1.1.3";
#ifdef TITAN_RELEASE
static const bool  kDevTools = false;             // no test keys (F6 - F9), no named events, no script
static const char* kLogName  = "TitanShift.log";
#else
static const bool  kDevTools = true;
static const char* kLogName  = "aot3titan.log";
#endif

static char g_dataDir[MAX_PATH] = "";             // ends with a backslash

static const char* DataPath(const char* name) {   // the text stays valid for the next 15 calls
    static char buf[16][MAX_PATH + 40]; static volatile LONG at = 0;
    char* b = buf[(uint32_t)InterlockedIncrement(&at) & 15];
    _snprintf_s(b, MAX_PATH + 40, _TRUNCATE, "%s%s", g_dataDir, name);
    return b;
}

static void CutName(char* p) { char* e = strrchr(p, '\\'); if (e) e[1] = 0; }   // "C:\a\b.dll" -> "C:\a\"

static HANDLE DevEvent(const char* name) { return kDevTools ? CreateEventA(nullptr, FALSE, FALSE, name) : nullptr; }

// Where the data folder is. Normally <folder of AOT3.exe>\TitanShift\. The mod-loader file (TitanShift.asi) sits in a folder of the loader (...\AOT3mods\plugins\), and a player may have put the TitanShift folder
// (TitanShift.ini, pace.bin, README) next to the loader's folders instead; if one of the mod's own files is in <dllDir>TitanShift\ or <parent of dllDir>TitanShift\, that folder is the data folder. exeDir, dllDir: with a trailing backslash.
static bool PathHasOwn(const char* dir) {
    static const char* const files[3] = { "TitanShift.ini", "pace.bin", "README.txt" }; char p[MAX_PATH + 40];
    for (const char* f : files) { _snprintf_s(p, sizeof(p), _TRUNCATE, "%s%s", dir, f); if (GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) return true; }
    return false;
}
static void PickDataDir(const char* exeDir, const char* dllDir, char* out) {
    _snprintf_s(out, MAX_PATH, _TRUNCATE, "%sTitanShift\\", exeDir);
    if (!dllDir || !dllDir[0] || !_stricmp(dllDir, exeDir)) return;                                   // the file beside the exe (dinput8.dll): nothing to look for
    char up[MAX_PATH]; _snprintf_s(up, sizeof(up), _TRUNCATE, "%s", dllDir); const size_t n = strlen(up); if (n > 1 && up[n - 1] == '\\') { up[n - 1] = 0; char* e = strrchr(up, '\\'); if (e) e[1] = 0; }
    char cand[2][MAX_PATH]; _snprintf_s(cand[0], MAX_PATH, _TRUNCATE, "%sTitanShift\\", up); _snprintf_s(cand[1], MAX_PATH, _TRUNCATE, "%sTitanShift\\", dllDir);
    for (int i = 0; i < 2; i++) if (_stricmp(cand[i], out) && PathHasOwn(cand[i])) { strcpy_s(out, MAX_PATH, cand[i]); return; }
}

static void PathsInit(HMODULE self) {
#ifdef TITAN_RELEASE
    { char ex[MAX_PATH] = "", dl[MAX_PATH] = ""; GetModuleFileNameA(nullptr, ex, MAX_PATH); CutName(ex); if (self) { GetModuleFileNameA(self, dl, MAX_PATH); CutName(dl); } PickDataDir(ex, dl, g_dataDir); }
    CreateDirectoryA(g_dataDir, nullptr);
    HANDLE t = CreateFileA(DataPath("write.tmp"), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (t != INVALID_HANDLE_VALUE) CloseHandle(t);
    else {
        char up[MAX_PATH] = ""; const DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", up, MAX_PATH);
        if (n && n < MAX_PATH - 20) { _snprintf_s(g_dataDir, MAX_PATH, _TRUNCATE, "%s\\TitanShift\\", up); CreateDirectoryA(g_dataDir, nullptr); }
    }
    MoveFileExA(DataPath("TitanShift.log"), DataPath("TitanShift.previous.log"), MOVEFILE_REPLACE_EXISTING);   // one log per game start, and the one before it
#else
    GetModuleFileNameA(self, g_dataDir, MAX_PATH); CutName(g_dataDir);
    const size_t n = strlen(g_dataDir); if (n > 1) { g_dataDir[n - 1] = 0; CutName(g_dataDir); }
#endif
}
