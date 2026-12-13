// aot3probe - external READ-ONLY inspector for AOT3.exe.
// Opens the game with VM_READ + QUERY_INFORMATION only: it cannot write to, hook,
// or call into the game, so it cannot crash it.
//
//   aot3probe <pid> movers [seconds]          find classes whose instances move in the world
//   aot3probe <pid> inst <vtRva> <off> [sec]  list instances of one class with position + movement
//   aot3probe <pid> dump <addr> [len]         annotated memory dump
//   aot3probe <pid> refs <addr>               find pointers to an address
//   aot3probe <pid> track <addr> [n] [ms]     sample a float3 over time
// Read-only inspector of the running game. Build: cl /EHsc /O2 aot3probe.cpp
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <intrin.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

static HANDLE g_proc = nullptr;
static uintptr_t g_base = 0;
static size_t g_size = 0;
static std::vector<uint8_t> g_image;
static uint32_t g_textLo, g_textHi, g_rdataLo, g_rdataHi;

// Player-following node found in the earlier session (singleton class, float3 at +0xA0).
static const uint32_t kPlayerNodeVt = 0x35C8918;
static const uint32_t kPlayerNodePos = 0xA0;

static bool Read(uintptr_t a, void* out, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(g_proc, (LPCVOID)a, out, n, &got) && got == n;
}

static bool Attach(DWORD pid) {
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!g_proc) { printf("OpenProcess failed %lu\n", GetLastError()); return false; }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) { printf("module snapshot failed %lu\n", GetLastError()); return false; }
    MODULEENTRY32 me{}; me.dwSize = sizeof(me);
    for (BOOL ok = Module32First(snap, &me); ok; ok = Module32Next(snap, &me)) {
        if (_stricmp(me.szModule, "AOT3.exe") == 0) { g_base = (uintptr_t)me.modBaseAddr; g_size = me.modBaseSize; break; }
    }
    CloseHandle(snap);
    if (!g_base) { printf("pid %lu is not AOT3.exe\n", pid); return false; }
    g_image.assign(g_size, 0);
    for (size_t off = 0; off < g_size; off += 0x1000)
        Read(g_base + off, &g_image[off], std::min<size_t>(0x1000, g_size - off));
    auto dos = (IMAGE_DOS_HEADER*)g_image.data();
    auto nt = (IMAGE_NT_HEADERS64*)(g_image.data() + dos->e_lfanew);
    auto sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++) {
        if (!strncmp((char*)sec->Name, ".text", 5)) { g_textLo = sec->VirtualAddress; g_textHi = g_textLo + sec->Misc.VirtualSize; }
        if (!strncmp((char*)sec->Name, ".rdata", 6)) { g_rdataLo = sec->VirtualAddress; g_rdataHi = g_rdataLo + sec->Misc.VirtualSize; }
    }
    return true;
}

static bool IsVtable(uint64_t v) {
    if (v < g_base + g_rdataLo || v > g_base + g_rdataHi - 8 || (v & 7)) return false;  // no v+8: it can wrap
    uint64_t slot0; memcpy(&slot0, &g_image[v - g_base], 8);
    return slot0 >= g_base + g_textLo && slot0 < g_base + g_textHi;
}

struct Region { uintptr_t base; size_t size; };

static std::vector<Region> Regions() {
    std::vector<Region> out;
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t a = 0x10000;
    while (VirtualQueryEx(g_proc, (LPCVOID)a, &mbi, sizeof(mbi)) == sizeof(mbi)) {
        // exact PAGE_READWRITE skips guard, no-cache and write-combined (GPU) pages
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE)
            out.push_back({ (uintptr_t)mbi.BaseAddress, mbi.RegionSize });
        a = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
    }
    return out;
}

// Walk all private RW memory in chunks; fn(chunkBase, data, usable, readable).
template <class F> static void ForChunks(size_t overlap, F fn) {
    const size_t CHUNK = 8u << 20;
    std::vector<uint8_t> buf(CHUNK + overlap);
    for (const Region& r : Regions()) {
        for (size_t off = 0; off < r.size; off += CHUNK) {
            size_t want = std::min(CHUNK + overlap, r.size - off);
            if (!Read(r.base + off, buf.data(), want)) continue;
            fn(r.base + off, buf.data(), std::min(CHUNK, want), want);
        }
    }
}

static bool Plausible(const float* f) {
    for (int i = 0; i < 3; i++) if (!std::isfinite(f[i])) return false;
    float ax = fabsf(f[0]), ay = fabsf(f[1]), az = fabsf(f[2]);
    return ax > 500.f && ax < 2e6f && az > 500.f && az < 2e6f && ay < 1e5f && (ay == 0.f || ay > 0.01f);
}

static std::vector<uintptr_t> Instances(uint32_t vtRva) {
    std::vector<uintptr_t> out;
    uint64_t want = g_base + vtRva;
    ForChunks(8, [&](uintptr_t cb, const uint8_t* d, size_t usable, size_t) {
        for (size_t i = 0; i + 8 <= usable; i += 8)
            if (*(const uint64_t*)(d + i) == want) out.push_back(cb + i);
    });
    return out;
}

// Re-reader with a small block cache (records arrive sorted by address).
struct Cache {
    uintptr_t lo = 0; size_t len = 0; std::vector<uint8_t> buf = std::vector<uint8_t>(0x10000);
    bool Get(uintptr_t a, void* out, size_t n) {
        if (a < lo || a + n > lo + len) {
            lo = a & ~(uintptr_t)0xFFF; len = buf.size();
            if (!Read(lo, buf.data(), len)) { len = 0; return Read(a, out, n); }
            if (a + n > lo + len) return Read(a, out, n);
        }
        memcpy(out, &buf[a - lo], n);
        return true;
    }
};

static float Dist(const float* a, const float* b) {
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

struct Rec { uintptr_t obj; uint32_t vt; uint32_t off; float p[3]; };

struct Group {
    uint32_t total = 0, moved = 0, nearPlayer = 0;
    std::vector<float> deltas;
    std::vector<Rec> samples;
    float mn[3] = { 1e9f, 1e9f, 1e9f }, mx[3] = { -1e9f, -1e9f, -1e9f };
};

static int Movers(float seconds) {
    const size_t SPAN = 0x400;
    const size_t CAP = 30000000;
    std::vector<Rec> recs; recs.reserve(4000000);
    std::vector<uintptr_t> playerNodes;
    uint64_t scanned = 0;
    DWORD t0 = GetTickCount();
    ForChunks(SPAN, [&](uintptr_t cb, const uint8_t* d, size_t usable, size_t readable) {
        scanned += usable;
        for (size_t i = 0; i + 8 <= usable; i += 8) {
            uint64_t v = *(const uint64_t*)(d + i);
            if (!IsVtable(v)) continue;
            uint32_t vt = (uint32_t)(v - g_base);
            if (vt == kPlayerNodeVt) playerNodes.push_back(cb + i);
            for (size_t o = 8; o + 12 <= SPAN && i + o + 12 <= readable; o += 4) {
                const float* f = (const float*)(d + i + o);
                if (!Plausible(f) || recs.size() >= CAP) continue;
                recs.push_back({ cb + i, vt, (uint32_t)o, { f[0], f[1], f[2] } });
            }
        }
    });
    printf("scanned %llu MB in %lu ms, %zu candidate positions%s\n", (unsigned long long)(scanned >> 20),
           GetTickCount() - t0, recs.size(), recs.size() >= CAP ? " (CAPPED)" : "");

    float player[3] = { 0, 0, 0 };
    bool havePlayer = false;
    for (uintptr_t n : playerNodes) {
        float p[3];
        if (Read(n + kPlayerNodePos, p, sizeof(p)) && Plausible(p)) {
            printf("player node 0x%llx pos=(%.0f, %.0f, %.0f)\n", (unsigned long long)n, p[0], p[1], p[2]);
            if (!havePlayer) { memcpy(player, p, sizeof(p)); havePlayer = true; }
        }
    }
    if (!havePlayer) printf("player node not found (not in a mission?)\n");

    Sleep((DWORD)(seconds * 1000));
    std::unordered_map<uint64_t, Group> groups;
    Cache cache;
    for (const Rec& r : recs) {
        float p[3]; uint64_t head = 0;
        if (!cache.Get(r.obj, &head, 8) || head != g_base + r.vt) continue;
        if (!cache.Get(r.obj + r.off, p, sizeof(p)) || !Plausible(p)) continue;
        Group& g = groups[((uint64_t)r.vt << 32) | r.off];
        g.total++;
        if (havePlayer && fabsf(r.p[0] - player[0]) < 150 && fabsf(r.p[2] - player[2]) < 150 && fabsf(r.p[1] - player[1]) < 300)
            g.nearPlayer++;
        float d = Dist(r.p, p);
        if (d < 15.f || d > 3000.f * seconds) continue;
        g.moved++;
        if (g.deltas.size() < 2000) g.deltas.push_back(d);
        for (int k = 0; k < 3; k++) { g.mn[k] = std::min(g.mn[k], p[k]); g.mx[k] = std::max(g.mx[k], p[k]); }
        if (g.samples.size() < 3) g.samples.push_back({ r.obj, r.vt, r.off, { p[0], p[1], p[2] } });
    }

    std::vector<std::pair<uint64_t, Group*>> v;
    for (auto& kv : groups) if (kv.second.moved >= 3) {
        float sx = kv.second.mx[0] - kv.second.mn[0], sz = kv.second.mx[2] - kv.second.mn[2];
        if (sqrtf(sx * sx + sz * sz) > 2000.f) v.push_back({ kv.first, &kv.second });  // spread across the map
    }
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second->moved > b.second->moved; });
    printf("\n== moving groups spread over >20 m (%zu) ==\n", v.size());
    for (size_t i = 0; i < v.size() && i < 60; i++) {
        Group& g = *v[i].second;
        std::sort(g.deltas.begin(), g.deltas.end());
        printf("vt=0x%07x off=0x%03x moved=%-5u total=%-6u medDelta=%.0f", (uint32_t)(v[i].first >> 32),
               (uint32_t)v[i].first, g.moved, g.total, g.deltas[g.deltas.size() / 2]);
        for (const Rec& s : g.samples) printf("  [0x%llx (%.0f,%.0f,%.0f)]", (unsigned long long)s.obj, s.p[0], s.p[1], s.p[2]);
        printf("\n");
    }

    std::vector<std::pair<uint64_t, Group*>> np;
    for (auto& kv : groups) if (kv.second.nearPlayer) np.push_back({ kv.first, &kv.second });
    std::sort(np.begin(), np.end(), [](auto& a, auto& b) { return a.second->total > b.second->total; });
    printf("\n== groups holding the player's position (%zu), by instance count ==\n", np.size());
    for (size_t i = 0; i < np.size() && i < 50; i++) {
        Group& g = *np[i].second;
        printf("vt=0x%07x off=0x%03x total=%-6u atPlayer=%-3u moved=%u\n", (uint32_t)(np[i].first >> 32),
               (uint32_t)np[i].first, g.total, g.nearPlayer, g.moved);
    }
    return 0;
}

static int Inst(uint32_t vt, uint32_t off, float seconds) {
    std::vector<uintptr_t> objs = Instances(vt);
    std::vector<float> first(objs.size() * 3, 0.f);
    for (size_t i = 0; i < objs.size(); i++) Read(objs[i] + off, &first[i * 3], 12);
    Sleep((DWORD)(seconds * 1000));
    printf("%zu instances of vt 0x%x\n", objs.size(), vt);
    size_t shown = 0, valid = 0, moving = 0;
    for (size_t i = 0; i < objs.size(); i++) {
        float p[3];
        if (!Read(objs[i] + off, p, 12) || !Plausible(p)) continue;  // world positions only
        float d = Dist(&first[i * 3], p);
        valid++;
        if (d >= 15.f) moving++;
        if (shown++ < 250)
            printf("0x%llx (%.0f, %.0f, %.0f) moved=%.0f\n", (unsigned long long)objs[i], p[0], p[1], p[2], d);
    }
    printf("%zu with a world position, %zu moving\n", valid, moving);
    return 0;
}

// One row per instance that has a world position at posOff; extra fields given as
// hex offsets, prefixed f (float), u (u32) or p (pointer -> target's vtable).
static int Table(uint32_t vt, uint32_t posOff, int nf, char** fields) {
    for (uintptr_t o : Instances(vt)) {
        float p[3];
        if (!Read(o + posOff, p, 12) || !Plausible(p)) continue;
        printf("0x%llx (%.0f,%.0f,%.0f)", (unsigned long long)o, p[0], p[1], p[2]);
        for (int i = 0; i < nf; i++) {
            char kind = fields[i][0];
            uint32_t off = (uint32_t)strtoul(fields[i] + 1, nullptr, 16);
            uint64_t q = 0;
            Read(o + off, &q, kind == 'p' ? 8 : 4);
            if (kind == 'f') { float f; memcpy(&f, &q, 4); printf("  %s=%.1f", fields[i], f); }
            else if (kind == 'p') {
                uint64_t head = 0;
                if (q > 0x10000 && Read((uintptr_t)q, &head, 8) && IsVtable(head))
                    printf("  %s=0x%llx(vt %llx)", fields[i], (unsigned long long)q, (unsigned long long)(head - g_base));
                else printf("  %s=0x%llx", fields[i], (unsigned long long)q);
            } else printf("  %s=%llu", fields[i], (unsigned long long)q);
        }
        printf("\n");
    }
    return 0;
}

// Which classes store the same coordinates as the active characters?
static int Owners() {
    const uint32_t kMotionVt = 0x3b209b8;
    const size_t SPAN = 0x800;
    std::vector<Rec> recs; recs.reserve(6000000);
    std::vector<uintptr_t> chars;
    ForChunks(SPAN, [&](uintptr_t cb, const uint8_t* d, size_t usable, size_t readable) {
        for (size_t i = 0; i + 8 <= usable; i += 8) {
            uint64_t v = *(const uint64_t*)(d + i);
            if (!IsVtable(v)) continue;
            uint32_t vt = (uint32_t)(v - g_base);
            if (vt == kMotionVt) {
                if (i + 0x3c <= readable && Plausible((const float*)(d + i + 0x30))) chars.push_back(cb + i);
                continue;
            }
            for (size_t o = 8; o + 12 <= SPAN && i + o + 12 <= readable; o += 4) {
                const float* f = (const float*)(d + i + o);
                if (Plausible(f) && recs.size() < 30000000) recs.push_back({ cb + i, vt, (uint32_t)o, { f[0], f[1], f[2] } });
            }
        }
    });
    struct Target { float p[3]; float height; };
    std::vector<Target> t;
    for (uintptr_t c : chars) {
        Target x{};
        if (Read(c + 0x30, x.p, 12) && Plausible(x.p) && Read(c + 0x2fc, &x.height, 4) && t.size() < 64) t.push_back(x);
    }
    int titans = 0;
    for (auto& x : t) titans += x.height >= 300.f;
    printf("%zu active characters (%d titan-sized), %zu candidate fields\n", t.size(), titans, recs.size());

    struct Hit { uint64_t mask = 0; uint32_t total = 0; uintptr_t example = 0; };
    std::unordered_map<uint64_t, Hit> hits;
    Cache cache;
    for (const Rec& r : recs) {
        float p[3]; uint64_t head = 0;
        if (!cache.Get(r.obj, &head, 8) || head != g_base + r.vt) continue;
        if (!cache.Get(r.obj + r.off, p, 12) || !Plausible(p)) continue;
        Hit& h = hits[((uint64_t)r.vt << 32) | r.off];
        h.total++;
        for (size_t k = 0; k < t.size(); k++) {
            if (fabsf(p[0] - t[k].p[0]) < 120 && fabsf(p[2] - t[k].p[2]) < 120 && fabsf(p[1] - t[k].p[1]) < 1500) {
                if (!(h.mask >> k & 1)) h.example = r.obj;
                h.mask |= 1ull << k;
            }
        }
    }
    uint64_t titanMask = 0;
    for (size_t k = 0; k < t.size(); k++) if (t[k].height >= 300.f) titanMask |= 1ull << k;
    struct Row { uint64_t key; int nt, nh; uint32_t total; uintptr_t ex; };
    std::vector<Row> rows;
    for (auto& kv : hits) {
        int nt = (int)__popcnt64(kv.second.mask & titanMask), nh = (int)__popcnt64(kv.second.mask & ~titanMask);
        if (nt >= 5) rows.push_back({ kv.first, nt, nh, kv.second.total, kv.second.example });
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        return a.nt != b.nt ? a.nt > b.nt : a.total < b.total; });
    for (size_t i = 0; i < rows.size() && i < 70; i++)
        printf("vt=0x%07x off=0x%03x titans=%-2d others=%-2d population=%-6u e.g. 0x%llx\n", (uint32_t)(rows[i].key >> 32),
               (uint32_t)rows[i].key, rows[i].nt, rows[i].nh, rows[i].total, (unsigned long long)rows[i].ex);
    return 0;
}

// Titan object: base B, 0x3b1c728 component at B+0x8D0 (whose +0x190 points back to B).
static int Titans() {
    float player[3] = { 0, 0, 0 };
    for (uintptr_t n : Instances(kPlayerNodeVt)) {
        float p[3];
        if (Read(n + kPlayerNodePos, p, 12) && Plausible(p)) { memcpy(player, p, 12); break; }
    }
    struct T { uintptr_t b; float pos[3], face[3], height, dist, moved; uintptr_t ctl; uint32_t c8; };
    std::vector<T> v;
    for (uintptr_t comp : Instances(0x3b1c728)) {
        uintptr_t b = comp - 0x8d0;
        T t{}; t.b = b;
        if (!Read(b + 0x60, t.pos, 12) || !Plausible(t.pos)) continue;
        if (!Read(b + 0x30, &t.height, 4) || !(t.height > 100.f && t.height < 6000.f)) continue;  // titan-sized
        Read(b + 0x70, t.face, 12);
        Read(b + 0xb00, &t.ctl, 8); Read(b + 0xc8, &t.c8, 4);
        t.dist = Dist(t.pos, player) / 100.f;
        v.push_back(t);
    }
    Sleep(2000);
    for (T& t : v) { float p[3]; if (Read(t.b + 0x60, p, 12)) t.moved = Dist(p, t.pos); }
    std::sort(v.begin(), v.end(), [](const T& a, const T& b) { return a.dist < b.dist; });
    int active = 0;
    for (const T& t : v) active += t.ctl != 0;
    printf("player node (%.0f, %.0f, %.0f); %zu titans, %d animated\n", player[0], player[1], player[2], v.size(), active);
    for (const T& t : v) {
        uint64_t flags = 0; uint8_t faction = 0; uint16_t kind = 0; uint32_t maxHp = 0;
        Read(t.b + 0x90, &flags, 8); Read(t.b + 0x20b, &faction, 1); Read(t.b + 0x46, &kind, 2); Read(t.b + 0xd0, &maxHp, 4);
        printf("0x%llx dist=%6.0fm h=%5.1fm pos=(%.0f,%.0f,%.0f) face=(%.2f,%.2f) moved=%4.0f c8=%u maxhp=%u team=%u kind=%u flags=%llx %s",
               (unsigned long long)t.b, t.dist, t.height / 100.f, t.pos[0], t.pos[1], t.pos[2],
               t.face[0], t.face[2], t.moved, t.c8, maxHp, faction, kind, (unsigned long long)flags, t.ctl ? "ANIMATED" : "dormant");
        if (t.ctl) {
            uintptr_t rec = 0; float m[3] = {};
            if (Read(t.ctl + 0x2f8, &rec, 8) && rec && Read(rec + 0x30, m, 12))
                printf(" anim@(%.0f,%.0f,%.0f)", m[0], m[1], m[2]);
        }
        printf("\n");
    }
    return 0;
}

// Every place holding a (stationary) character's exact X and Z.
static int Copies(uintptr_t b) {
    float p[3];
    if (!Read(b + 0x60, p, 12) || !Plausible(p)) { printf("no position at 0x%llx\n", (unsigned long long)b); return 1; }
    printf("position (%.2f, %.2f, %.2f)\n", p[0], p[1], p[2]);
    uint32_t x, z; memcpy(&x, &p[0], 4); memcpy(&z, &p[2], 4);
    int n = 0, nd = 0;
    ForChunks(0x20, [&](uintptr_t cb, const uint8_t* d, size_t usable, size_t readable) {
        for (size_t i = 0; i < usable && i + 24 <= readable; i += 4) {
            // double-precision (physics) and metre-unit copies
            double dx, dz; memcpy(&dx, d + i, 8); memcpy(&dz, d + i + 16, 8);
            if (fabs(dx - p[0]) < 2.0 && fabs(dz - p[2]) < 2.0 && nd++ < 40)
                printf("DOUBLE 0x%llx (%.2f, %.2f)\n", (unsigned long long)(cb + i), dx, dz);
            float mx, mz; memcpy(&mx, d + i, 4); memcpy(&mz, d + i + 8, 4);
            if (fabsf(mx - p[0] / 100.f) < 0.02f && fabsf(mz - p[2] / 100.f) < 0.02f && nd++ < 40)
                printf("METRES 0x%llx (%.3f, %.3f)\n", (unsigned long long)(cb + i), mx, mz);
            if (*(const uint32_t*)(d + i) != x || *(const uint32_t*)(d + i + 8) != z) continue;
            float y = *(const float*)(d + i + 4);
            uint32_t vt = 0; size_t back = 0;
            for (size_t k = 8; k <= 0x1000 && k <= i; k += 4) {
                if ((cb + i - k) & 7) continue;
                uint64_t q = *(const uint64_t*)(d + i - k);
                if (IsVtable(q)) { vt = (uint32_t)(q - g_base); back = k; break; }
            }
            if (n++ < 200)
                printf("0x%llx y=%.1f dy=%.1f  after vt=0x%x +0x%zx%s\n", (unsigned long long)(cb + i), y, y - p[1], vt, back,
                       (cb + i >= b && cb + i < b + 0xE50) ? "  [own object]" : "");
        }
    });
    printf("%d copies\n", n);
    return 0;
}

// Same character expressed relative to a shifted world origin (physics space).
static int Local(uintptr_t b, float ox, float oz) {
    float p[3];
    if (!Read(b + 0x60, p, 12) || !Plausible(p)) { printf("no position\n"); return 1; }
    float x = p[0] - ox, z = p[2] - oz;
    printf("local (%.2f, %.2f, %.2f)\n", x, p[1], z);
    int n = 0;
    ForChunks(0x10, [&](uintptr_t cb, const uint8_t* d, size_t usable, size_t readable) {
        for (size_t i = 0; i < usable && i + 12 <= readable; i += 4) {
            float f[3]; memcpy(f, d + i, 12);
            if (!(fabsf(f[0] - x) < 1.5f && fabsf(f[2] - z) < 1.5f && fabsf(f[1] - p[1]) < 2500.f)) continue;
            uint32_t vt = 0; size_t back = 0;
            for (size_t k = 8; k <= 0x1000 && k <= i; k += 4) {
                if ((cb + i - k) & 7) continue;
                uint64_t q = *(const uint64_t*)(d + i - k);
                if (IsVtable(q)) { vt = (uint32_t)(q - g_base); back = k; break; }
            }
            if (n++ < 600) printf("0x%llx (%.1f,%.1f,%.1f) dy=%.1f after vt=0x%x +0x%zx\n", (unsigned long long)(cb + i),
                                 f[0], f[1], f[2], f[1] - p[1], vt, back);
        }
    });
    printf("%d local-space copies\n", n);
    return 0;
}

// Find the game's character pointer array and what points at it.
static int Registry() {
    std::vector<uintptr_t> chars;
    for (uintptr_t comp : Instances(0x3b1c728)) chars.push_back(comp - 0x8d0);
    std::sort(chars.begin(), chars.end());
    printf("%zu character objects, first 0x%llx last 0x%llx\n", chars.size(),
           (unsigned long long)chars.front(), (unsigned long long)chars.back());
    auto isChar = [&](uint64_t q) { return std::binary_search(chars.begin(), chars.end(), (uintptr_t)q); };
    std::vector<std::pair<uintptr_t, int>> arrays;
    ForChunks(0x100, [&](uintptr_t cb, const uint8_t* d, size_t usable, size_t) {
        for (size_t i = 0; i + 8 <= usable;) {
            if (!isChar(*(const uint64_t*)(d + i))) { i += 8; continue; }
            size_t j = i; int n = 0, gap = 0;
            while (j + 8 <= usable && gap < 8) {
                uint64_t q = *(const uint64_t*)(d + j);
                if (isChar(q)) { n++; gap = 0; } else if (q == 0) gap++; else break;
                j += 8;
            }
            if (n >= 20) arrays.push_back({ cb + i, n });
            i = j > i ? j : i + 8;
        }
    });
    for (auto& a : arrays) {
        uint64_t atCap = 0; Read(a.first + 0xaf0, &atCap, 8);
        printf("array 0x%llx entries=%d  [start+0xaf0]=0x%llx\n", (unsigned long long)a.first, a.second, (unsigned long long)atCap);
    }
    // who points at (or just before) each array: module globals and heap fields
    std::vector<uint8_t> data(g_size);
    for (size_t off = g_rdataHi; off + 0x1000 <= g_size; off += 0x1000) Read(g_base + off, &data[off], 0x1000);
    for (auto& a : arrays) {
        for (size_t off = g_rdataHi; off + 8 <= g_size; off += 8) {
            uint64_t q; memcpy(&q, &data[off], 8);
            if (q <= a.first && a.first - q <= 0x40) printf("  module+0x%zx -> array-0x%llx\n", off, (unsigned long long)(a.first - q));
        }
    }
    ForChunks(8, [&](uintptr_t cb, const uint8_t* d, size_t usable, size_t) {
        for (size_t i = 0; i + 8 <= usable; i += 8) {
            uint64_t q = *(const uint64_t*)(d + i);
            for (auto& a : arrays)
                if (q <= a.first && a.first - q <= 0x40) {
                    printf("  heap 0x%llx -> array-0x%llx\n", (unsigned long long)(cb + i), (unsigned long long)(a.first - q));
                }
        }
    });
    return 0;
}

// Module globals (and one level of their fields) that lead to an address.
static int Anchor(uintptr_t target) {
    std::vector<uint8_t> data(g_size);
    for (size_t off = g_rdataHi; off + 0x1000 <= g_size; off += 0x1000) Read(g_base + off, &data[off], 0x1000);
    int direct = 0, via = 0;
    std::vector<uint8_t> obj(0x4000);
    for (size_t off = (g_rdataHi + 7) & ~(size_t)7; off + 8 <= g_size; off += 8) {
        uint64_t q; memcpy(&q, &data[off], 8);
        if (q < 0x10000000000ull || q > 0x7f0000000000ull) continue;
        if (q <= target && target - q < 0x40000) { printf("module+0x%zx -> target-0x%llx\n", off, (unsigned long long)(target - q)); direct++; }
        if (!Read((uintptr_t)q, obj.data(), obj.size())) continue;
        for (size_t f = 0; f + 8 <= obj.size(); f += 8) {
            uint64_t r; memcpy(&r, &obj[f], 8);
            if (r <= target && target - r <= 0x40 && via < 60) {
                printf("module+0x%zx -> +0x%zx -> target-0x%llx\n", off, f, (unsigned long long)(target - r));
                via++;
            }
        }
    }
    printf("%d direct, %d indirect\n", direct, via);
    return 0;
}

static int Dump(uintptr_t a, size_t len) {
    std::vector<uint8_t> b(len);
    if (!Read(a, b.data(), len)) { printf("read failed\n"); return 1; }
    for (size_t i = 0; i + 8 <= len; i += 8) {
        uint64_t q = *(uint64_t*)&b[i];
        float f0 = *(float*)&b[i], f1 = *(float*)&b[i + 4];
        printf("+0x%03zx  %016llx  %14.4g %14.4g", i, (unsigned long long)q, f0, f1);
        if (IsVtable(q)) printf("  vtable 0x%llx", (unsigned long long)(q - g_base));
        else if (q >= g_base && q < g_base + g_size) printf("  module+0x%llx", (unsigned long long)(q - g_base));
        else if (q > 0x10000000000ull && q < 0x800000000000ull) {
            uint64_t head = 0;
            if (Read((uintptr_t)q, &head, 8) && IsVtable(head)) printf("  -> obj vt 0x%llx", (unsigned long long)(head - g_base));
            else printf("  -> heap");
        }
        printf("\n");
    }
    return 0;
}

static int Refs(uintptr_t target) {
    int n = 0;
    ForChunks(8, [&](uintptr_t cb, const uint8_t* d, size_t usable, size_t) {
        for (size_t i = 0; i + 8 <= usable; i += 8) {
            if (*(const uint64_t*)(d + i) != target || n >= 80) continue;
            n++;
            // nearest preceding vtable = likely owning object
            uint32_t vt = 0; size_t back = 0;
            for (size_t k = 8; k <= 0x800 && k <= i; k += 8) {
                uint64_t q = *(const uint64_t*)(d + i - k);
                if (IsVtable(q)) { vt = (uint32_t)(q - g_base); back = k; break; }
            }
            printf("ref at 0x%llx  (owner? vt=0x%x, field +0x%zx)\n", (unsigned long long)(cb + i), vt, back);
        }
    });
    for (size_t off = 0; off + 8 <= g_size; off += 8) {  // module globals
        uint64_t q = 0;
        if (off >= g_rdataHi && Read(g_base + off, &q, 8) && q == target) printf("global at module+0x%zx\n", off);
    }
    printf("%d heap refs\n", n);
    return 0;
}

static int Track(uintptr_t a, int n, int ms) {
    for (int i = 0; i < n; i++) {
        float p[3];
        if (!Read(a, p, 12)) { printf("read failed\n"); return 1; }
        printf("%2d (%.1f, %.1f, %.1f)\n", i, p[0], p[1], p[2]);
        Sleep(ms);
    }
    return 0;
}

// Saves every character on the update list (object + start of its controller)
// for offline comparison. Per entry: u64 address, 0xE50 bytes, u64 controller, 0x400 bytes.
static int Snap(uintptr_t list, const char* path) {
    uint64_t n = 0;
    if (!Read(list + 0xaf0, &n, 8) || n == 0 || n > 350) { printf("no character list at 0x%llx\n", (unsigned long long)list); return 1; }
    FILE* f = nullptr;
    if (fopen_s(&f, path, "wb")) { printf("cannot write %s\n", path); return 1; }
    int saved = 0;
    for (uint64_t i = 0; i < n; i++) {
        uint64_t b = 0, ctl = 0;
        static uint8_t obj[0xe50], con[0x400];
        if (!Read(list + i * 8, &b, 8) || !b || !Read(b, obj, sizeof(obj))) continue;
        memcpy(&ctl, obj + 0xb00, 8);
        if (!ctl || !Read(ctl, con, sizeof(con))) memset(con, 0, sizeof(con));
        fwrite(&b, 8, 1, f); fwrite(obj, sizeof(obj), 1, f);
        fwrite(&ctl, 8, 1, f); fwrite(con, sizeof(con), 1, f);
        saved++;
    }
    fclose(f);
    printf("saved %d of %llu characters\n", saved, (unsigned long long)n);
    return 0;
}

// Finds game text (UTF-8) in memory and shows the strings stored around each hit.
static int Str(int n, char** words) {
    std::vector<std::string> need(words, words + n);
    int shown = 0;
    std::vector<int> per(n, 0);
    ForChunks(256, [&](uintptr_t cb, const uint8_t* d, size_t usable, size_t readable) {
        for (int w = 0; w < n; w++) {
            const std::string& s = need[w];
            const uint8_t* p = d;
            while (per[w] < 6) {
                p = (const uint8_t*)memchr(p, s[0], d + usable - p);
                if (!p) break;
                size_t i = p - d;
                if (i + s.size() <= readable && !memcmp(p, s.data(), s.size())) {
                    size_t from = i > 96 ? i - 96 : 0, to = i + 160 < readable ? i + 160 : readable;
                    std::string text;
                    for (size_t k = from; k < to; k++) {
                        uint8_t ch = d[k];
                        if (ch >= 32 && ch < 127) text += (char)ch;
                        else if (text.empty() || text.back() != '|') text += '|';
                    }
                    printf("%-16s 0x%llx  %s\n", s.c_str(), (unsigned long long)(cb + i), text.c_str());
                    per[w]++; shown++;
                }
                p++;
            }
        }
    });
    printf("%d hits\n", shown);
    return 0;
}

// Report where this tool itself faulted (helps debugging the scanner).
static LONG WINAPI OnCrash(EXCEPTION_POINTERS* e) {
    printf("scanner fault 0x%08lx at self+0x%llx, accessing 0x%llx\n", e->ExceptionRecord->ExceptionCode,
           (unsigned long long)((uintptr_t)e->ExceptionRecord->ExceptionAddress - (uintptr_t)GetModuleHandleA(nullptr)),
           (unsigned long long)e->ExceptionRecord->ExceptionInformation[1]);
    return EXCEPTION_EXECUTE_HANDLER;
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    SetUnhandledExceptionFilter(OnCrash);
    if (argc < 3) { printf("usage: aot3probe <pid> movers|inst|dump|refs|track ...\n"); return 2; }
    if (!Attach((DWORD)strtoul(argv[1], nullptr, 10))) return 1;
    std::string c = argv[2];
    printf("attached: base=0x%llx size=0x%zx regions=%zu\n", (unsigned long long)g_base, g_size, Regions().size());
    auto hex = [&](int i) { return strtoull(argv[i], nullptr, 16); };
    if (c == "movers") return Movers(argc > 3 ? (float)atof(argv[3]) : 4.f);
    if (c == "owners") return Owners();
    if (c == "snap" && argc > 4) return Snap((uintptr_t)hex(3), argv[4]);
    if (c == "str" && argc > 3) return Str(argc - 3, argv + 3);
    if (c == "titans") return Titans();
    if (c == "registry") return Registry();
    if (c == "anchor" && argc > 3) return Anchor((uintptr_t)hex(3));
    if (c == "copies" && argc > 3) return Copies((uintptr_t)hex(3));
    if (c == "local" && argc > 5) return Local((uintptr_t)hex(3), (float)atof(argv[4]), (float)atof(argv[5]));
    if (c == "inst" && argc > 4) return Inst((uint32_t)hex(3), (uint32_t)hex(4), argc > 5 ? (float)atof(argv[5]) : 2.f);
    if (c == "table" && argc > 4) return Table((uint32_t)hex(3), (uint32_t)hex(4), argc - 5, argv + 5);
    if (c == "dump" && argc > 3) return Dump((uintptr_t)hex(3), argc > 4 ? (size_t)hex(4) : 0x100);
    if (c == "refs" && argc > 3) return Refs((uintptr_t)hex(3));
    if (c == "track" && argc > 3) return Track((uintptr_t)hex(3), argc > 4 ? atoi(argv[4]) : 10, argc > 5 ? atoi(argv[5]) : 300);
    printf("unknown command\n");
    return 2;
}
