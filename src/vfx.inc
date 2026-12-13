// Draws the light of a transformation into the game's own back buffer, right before the picture is shown (NOTES 56). Bolts, embers and haze are placed in the world (cm) and seen through the game's camera of that frame; then the picture
// itself is worked on: glow behind the body, rays, burnt-out sky, white flash. Nothing is kept from frame to frame: everything follows from the time and a seed. Needs: <d3d12.h>, <vector>, <math.h>, Log().
#include "vfx_vsG.h"
#include "vfx_psG.h"
#include "vfx_vsP.h"
#include "vfx_psP.h"
#include "vfx_psN.h"
struct VfxV { float p[3], u, v, c[4], k; };
struct VfxCb { float vp[16], ctr[4], a[4], b[4], g[4], eye[4], rx[4], uy[4], fz[4], k[4], l[4], d[4]; };
struct VfxHue { int type; float rim[3], glow[3], haze[3]; };
static volatile LONG g_vfxBars = 0;      // the game's black bars are up (arrival roar): nothing is drawn over them
static const VfxHue kVfxHue[] = {
    { 0,   { 1.f, 0.30f, 0.10f }, { 1.f, 0.74f, 0.16f }, { 1.f, 0.42f, 0.07f } },            // everybody: gold, the bolts with a red rim
    { 780, { 1.f, 0.52f, 0.34f }, { 1.f, 0.88f, 0.58f }, { 1.f, 0.66f, 0.34f } },            // War Hammer: paler, like the body it makes
    { 700, { 1.f, 0.26f, 0.05f }, { 1.f, 0.68f, 0.12f }, { 1.f, 0.38f, 0.05f } },            // Colossus: the hottest
};
// What is going on. stage 1 = the light round the human, 2 = the flash goes white and waits for the Titan, 3 = the Titan stands there, 4 = changing back
static volatile LONG g_vfxStage = 0, g_vfxOn = 1, g_vfxBad = 0, g_vfxQ = 0;      // g_vfxQ: the queue the picture is presented on is known
 static double g_vfxT[5] = {}; static float g_vfxTall = 1500.f; static const VfxHue* g_vfxHue = kVfxHue; static volatile LONG g_vfxNuke = 0; static uint32_t g_vfxSeed = 1;
static float g_vfxBlock[2][0x140 / 4 + 4]; static volatile LONG g_vfxCamI = -1; static float g_vfxPos[3] = {};
static double VfxNow() { LARGE_INTEGER q, f; QueryPerformanceCounter(&q); QueryPerformanceFrequency(&f); return (double)q.QuadPart / (double)f.QuadPart; }
static double (*g_vfxClock)() = &VfxNow;
static void VfxCam(const float* block, const float* pos) { const LONG i = (g_vfxCamI + 1) & 1; memcpy(g_vfxBlock[i], block, 0x140); memcpy(&g_vfxBlock[i][0x140 / 4], pos, 12); MemoryBarrier(); g_vfxCamI = i; }
static void VfxGo(int stage, float tall, int type) {                       // tall: height of the Titan in cm
    if (!g_vfxOn || g_vfxBad) return; const double n = g_vfxClock(); if (stage == 1 || stage == 4) { g_vfxSeed = (uint32_t)(n * 1000.0) * 2654435761u | 1u; g_vfxNuke = 0; }
    g_vfxTall = tall; g_vfxHue = kVfxHue; for (const VfxHue& h : kVfxHue) if (h.type == type) g_vfxHue = &h; g_vfxT[stage] = n; InterlockedExchange(&g_vfxStage, stage);
}
static void VfxEnd() { g_vfxStage = 0; }

struct VRnd { uint32_t s; explicit VRnd(uint32_t k) { s = k * 2654435761u ^ g_vfxSeed; s ^= s >> 15; s *= 2246822519u; s ^= s >> 13; s |= 1u; (*this)(); } float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >> 8) / 16777216.f; } float operator()(float a, float b) { return a + (b - a) * (*this)(); } };
static float VSm(float a, float b, float x) { float t = (x - a) / (b - a); t = t < 0.f ? 0.f : t > 1.f ? 1.f : t; return t * t * (3.f - 2.f * t); }
struct V3 { float x, y, z; }; static V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; } static V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; } static V3 operator*(V3 a, float k) { return { a.x * k, a.y * k, a.z * k }; }
static float VDot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; } static V3 VCross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; } static float VLen(V3 a) { return sqrtf(VDot(a, a)); } static V3 VNorm(V3 a) { const float l = VLen(a); return l > 1e-5f ? a * (1.f / l) : V3{ 0, 1, 0 }; }
static V3 VDir(VRnd& r, float lo, float hi) { const float y = r(lo, hi), a = r(0.f, 6.28318f), c = sqrtf((std::max)(0.f, 1.f - y * y)); return { cosf(a) * c, y, sinf(a) * c }; }
static std::vector<VfxV> g_vv, g_vl; static std::vector<VfxV>* g_vo = &g_vv;      // g_vl: what is nearer than the ball of the explosion, drawn after the picture has been worked on
static V3 g_vEye, g_vR, g_vU, g_vF; static const size_t kVfxMax = 90000;
static void VQuad(V3 a, V3 b, V3 c, V3 d, float u0, float u1, float v0, float v1, const float* col, float al, float k) {      // a,b at v0; c,d at v1
    if (g_vv.size() + g_vl.size() + 6 > kVfxMax) return; const VfxV q[4] = { { { a.x, a.y, a.z }, u0, v0, { col[0], col[1], col[2], al }, k }, { { b.x, b.y, b.z }, u1, v0, { col[0], col[1], col[2], al }, k }, { { c.x, c.y, c.z }, u0, v1, { col[0], col[1], col[2], al }, k }, { { d.x, d.y, d.z }, u1, v1, { col[0], col[1], col[2], al }, k } };
    for (int i : { 0, 1, 2, 2, 1, 3 }) g_vo->push_back(q[i]);
}
static void VSprite(V3 p, float r, const float* col, float al, float k) { const V3 x = g_vR * r, y = g_vU * r; VQuad(p - x - y, p + x - y, p - x + y, p + x + y, -1, 1, -1, 1, col, al, k); }
static void VRibbon(const V3* p, int n, float w0, float w1, const float* col, float al, float kind = 0.f) {      // w: half width of the whole bolt with its rim
    V3 s0 = {}, s1; for (int i = 0; i < n; i++) {
        const V3 t = p[i + 1 < n ? i + 1 : i] - p[i ? i - 1 : 0]; const V3 e = g_vEye - p[i]; s1 = VNorm(VCross(t, e)) * (std::min)(w0 + (w1 - w0) * i / (n - 1), 0.0155f * VLen(e));      // what comes at the camera does not grow into a beam
        if (i && VDot(s1, s0) < 0.f) s1 = s1 * -1.f;
        if (i) VQuad(p[i - 1] - s0, p[i - 1] + s0, p[i] - s1, p[i] + s1, -1, 1, (i - 1.f) / (n - 1), (float)i / (n - 1), col, al, kind); s0 = s1;
    }
}
// A bolt from a to b: the coarse bends belong to it while it lives, the fine ones change about twenty times a second, so it crawls. bow: how far it swings out sideways.
static void VBolt(uint32_t seed, uint32_t fine, V3 a, V3 b, float w, float al, float rough, float bow, const float* col, int depth) {
    V3 p[33]; p[0] = a; p[32] = b; const float len = VLen(b - a); if (len < 1.f) return; VRnd rc(seed), rf(seed ^ fine); const V3 side = VNorm(VCross(b - a, VDir(rc, -1.f, 1.f)));
    for (int st = 16, lv = 0; st >= 1; st >>= 1, lv++) for (int i = st; i < 32; i += st * 2) { VRnd& r = lv < 3 ? rc : rf; const float amp = len * rough * powf(0.56f, (float)lv); p[i] = (p[i - st] + p[i + st]) * 0.5f + VDir(r, -1.f, 1.f) * (amp * r(0.25f, 1.f)); }
    if (bow != 0.f) for (int i = 1; i < 32; i++) p[i] = p[i] + side * (bow * len * sinf(i * 0.0981748f));
    VRibbon(p, 33, w, w * 0.45f, col, al);
    if (depth > 0) for (int i = 0; i < 1 + depth; i++) { const int at = 5 + (int)(rc() * 22.f); const V3 d = VNorm(VNorm(p[at + 2] - p[at - 2]) + VDir(rc, -1.f, 1.f) * 0.85f); VBolt(seed * 31u + i * 7u + 1u, fine, p[at], p[at] + d * (len * rc(0.14f, 0.42f)), w * 0.50f, al * 0.85f, rough * 1.1f, 0.f, col, depth - 1); }
}
static void VEmbers(uint32_t seed, int n, V3 c, float t, float last, float spread, float speed, float size, float life, float fall, const float* col, float al) {      // every ember is born again until `last`
    for (int i = 0; i < n; i++) {
        VRnd r(seed + i * 5u); const float lf = life * r(0.45f, 1.f), off = r(0.f, lf), k = floorf((t + off) / lf), b = k * lf - off, s = t - b; if (b < 0.f || b > last) continue; VRnd q(seed + i * 5u + (uint32_t)k * 7919u + 3u);
        const V3 d = VDir(q, -0.55f, 0.95f); const float v0 = speed * q(0.25f, 1.f), dr = 2.2f, e = expf(-dr * s); V3 p = c + d * (spread * q() + v0 * (1.f - e) / dr); p.y -= 0.5f * fall * s * s; const V3 v = d * (v0 * e) - V3{ 0, fall * s, 0 };
        const float f = 1.f - s / lf, z = size * q(0.5f, 1.4f); const V3 x = VNorm(v) * (z + VLen(v) * 0.011f), y = VNorm(VCross(v, g_vEye - p)) * z; VQuad(p - x - y, p - x + y, p + x - y, p + x + y, -1, 1, -1, 1, col, al * f, 2.f);
    }
}
static void VSpikes(uint32_t seed, int n, V3 c, float t, float r0, float len, float w, const float* ca, const float* cb, float al) {
    for (int i = 0; i < n; i++) { const float lf = 0.15f + 0.012f * (i % 9), ph = i * 0.0371f, k = floorf((t + ph) / lf), s = (t + ph) / lf - k; VRnd r(seed + i * 11u + (uint32_t)k * 6151u); const float a = r(0.f, 6.28318f); const V3 d = g_vR * cosf(a) + g_vU * sinf(a), q = g_vU * cosf(a) - g_vR * sinf(a);
        const float l = len * r(0.35f, 1.f) * (0.4f + 0.6f * s), h = w * r(0.4f, 1.f); const V3 a0 = c + d * (r0 + l * 0.4f * s), a1 = a0 + d * l; VQuad(a0 - q * h, a0 + q * h, a1 - q * (h * 0.12f), a1 + q * (h * 0.12f), -1, 1, 0, 1, i & 1 ? ca : cb, al * (1.f - s * s), 3.f); }
}
// ---- the Colossal Titan's explosion, after the player's video of the one in Liberio: a beam from the sky with rings round it, golden lightning that closes like an onion, bands of light that race outwards over the ground
static void VRing(uint32_t seed, V3 c, float r, float wob, float w, float al, const float* col, float gaps, int side) {      // flat ring; side 0: all of it, 1: only the half towards the camera, 2: only the other half; gaps 0..1: breaks into pieces
    const V3 e = VNorm(V3{ g_vEye.x - c.x, 0.f, g_vEye.z - c.z }); VRnd rr(seed); const float p1 = rr(0.f, 6.28f), p2 = rr(0.f, 6.28f), p3 = rr(0.f, 6.28f); V3 p[9]; const int N = 12;
    for (int k = 0; k < N; k++) {
        const float a0 = 6.2831853f * k / N; const V3 m = { cosf(a0 + 3.14159f / N), 0.f, sinf(a0 + 3.14159f / N) }; if (side && (VDot(m, e) > 0.f) != (side == 1)) continue;
        for (int j = 0; j < 9; j++) { const float a = a0 + 6.2831853f / N * j / 8.f, q = r * (1.f + wob * (0.6f * sinf(a * 2.f + p1) + 0.4f * sinf(a * 5.f + p2))); p[j] = c + V3{ cosf(a) * q, r * wob * (0.55f * sinf(a * 3.f + p3) + 0.25f * sinf(a * 7.f + p1)), sinf(a) * q }; }
        if (gaps <= 0.f) VRibbon(p, 9, w, w, col, al, 6.f); else for (int j = 0; j < 8; j++) if (rr() > gaps) { const V3 d = (p[j + 1] - p[j]) * (0.5f * (1.f - 0.7f * gaps) * rr(0.3f, 1.f)), m2 = (p[j] + p[j + 1]) * 0.5f; const V3 s[2] = { m2 - d, m2 + d }; VRibbon(s, 2, w, w, col, al, 6.f); }
    }
}
static void VBeam(V3 foot, float high, float w, float al, const float* rim, const float* haze) { const V3 p[5] = { foot, foot + V3{ 0, high * 0.1f, 0 }, foot + V3{ 0, high * 0.3f, 0 }, foot + V3{ 0, high * 0.6f, 0 }, foot + V3{ 0, high, 0 } }; VRibbon(p, 5, w * 4.6f, w * 4.6f, haze, al * 0.5f, 6.f); VRibbon(p, 5, w, w, rim, al); }
static void VOnion(uint32_t seed, uint32_t fine, V3 foot, float R, float high, float w, float al, const float* col) {      // one bolt from the ground out and up to the point where they all meet
    V3 p[33]; VRnd r(seed), f(seed ^ fine); const float a = r(0.f, 6.2831853f), tw = r(-0.5f, 0.5f), q = r(0.65f, 1.15f), top = r(0.62f, 1.f); float ox = 0.f, oz = 0.f;
    for (int i = 0; i < 33; i++) { const float s = i / 32.f, b = R * q * (0.35f + 0.65f * sinf(3.1416f * powf(0.12f + 0.88f * s, 0.75f))) * (1.f - 0.55f * s * s), an = a + tw * s; ox = ox * 0.80f + r(-1.f, 1.f) * R * 0.060f; oz = oz * 0.80f + r(-1.f, 1.f) * R * 0.060f; const float j = R * 0.030f; p[i] = foot + V3{ cosf(an) * b + ox + f(-j, j), high * top * s + f(-j, j), sinf(an) * b + oz + f(-j, j) }; }
    VRibbon(p, 33, w, w * 0.5f, col, al); for (int i = 0; i < 3; i++) { const int at = 5 + (int)(r() * 22.f); const V3 d = VNorm(VNorm(p[at + 2] - p[at - 2]) + VDir(r, -0.6f, 1.f) * 0.9f); VBolt(seed * 31u + i * 7u + 1u, fine, p[at], p[at] + d * (high * r(0.12f, 0.34f)), w * 0.5f, al * 0.8f, 0.15f, 0.f, col, 0); }
}
// Everything that is in the world and the numbers for the picture, for this moment. false: over.
static bool VfxBuild(VfxCb& cb, float aspect) {
    const LONG st = g_vfxStage, ci = g_vfxCamI; if (!st || ci < 0) return false; const double now = g_vfxClock(); const float* B = g_vfxBlock[ci]; const float* P = B + 0xb0 / 4; const float* M = B + 0xf0 / 4; const float* W = B + 0x140 / 4; const float* v = B + 0x30 / 4; memset(&cb, 0, sizeof(cb)); g_vv.clear(); g_vl.clear(); g_vo = &g_vv;
    memcpy(cb.vp, M, 64); g_vEye = { B[0], B[1], B[2] }; g_vF = VNorm(V3{ B[4], B[5], B[6] } - g_vEye); g_vR = { v[0], v[4], v[8] }; g_vU = { v[1], v[5], v[9] };
    const V3 at = { W[0], W[1], W[2] }; const VfxHue& hu = *g_vfxHue; const float T = g_vfxTall, U = 170.f; const float tw = (float)(now - g_vfxT[2]); static const float yel[3] = { 1.f, 0.86f, 0.12f }; float t; V3 c; const uint32_t sd = g_vfxSeed;
    const bool col_ = hu.type == 700; static const float gold[3] = { 1.f, 0.60f, 0.10f }, fire[3] = { 1.f, 0.36f, 0.08f }, emb[3] = { 1.f, 0.34f, 0.12f };
    auto Fine = [&](float f) { return (uint32_t)(f * 21.f) * 40503u + 1u; };
    float gk = 0.f, gr = 1.f, hz = 0.f; cb.l[2] = 0.30f;
    if (st <= 2) {                                                      // ---- the human in the middle of it
        t = (float)(now - g_vfxT[1]); if (t > 9.f || (st == 2 && tw > 4.5f)) { g_vfxStage = 0; return false; } c = at + V3{ 0, 108.f, 0 };
        if (col_) {                                                     // the beam strikes first; the lightning takes over when it thins out
            g_vo = &g_vl; const V3 ft = at + V3{ 0, 5.f, 0 }; const float bw = t < 0.50f ? 1.f : (std::max)(0.05f, 1.f - (t - 0.50f) / 0.16f), ba = VSm(0.f, 0.04f, t) * (1.f - VSm(0.90f, 1.15f, t)); VRnd fb((uint32_t)(t * 30.f) + 77u); if (ba > 0.f) VBeam(ft, 60000.f, U * 0.62f * bw * fb(0.88f, 1.08f), ba, fire, hu.rim);
            for (int i = 0; i < 4; i++) { const float b0 = 0.06f + 0.11f * i, s = (t - b0) / 0.62f; if (s <= 0.f || s >= 1.f) continue; VRing(sd + 820u + i, ft + V3{ 0, U * (7.5f - 1.9f * i) * (1.f - 0.25f * s), 0 }, U * (1.5f + 3.4f * sqrtf(s)), 0.015f, U * 0.060f * (1.f - 0.5f * s), 1.f - s * s, fire, (std::max)(0.f, s * 1.35f - 0.45f), 0); }
            const float on = VSm(0.50f, 0.62f, t); if (on > 0.f) for (int i = 0; i < 9; i++) { VRnd r0(sd + 840u + i * 3u); const float lf = r0(0.13f, 0.24f), ph = r0(0.f, lf), ks = floorf((t + ph) / lf), s = (t + ph) / lf - ks, g = 0.55f + 0.75f * VSm(0.5f, 1.6f, t); VOnion(sd + 860u + i * 13u + (uint32_t)ks * 4099u, Fine(t), ft, U * 2.3f * g, U * 6.0f * g, U * 0.17f, (1.f - 0.65f * s * s) * on, gold); }
            const float rs = (t - 0.60f) / 0.75f; if (rs > 0.f && rs < 1.f) for (int i = 0; i < 4; i++) VRing(sd + 880u + i, ft + V3{ 0, U * (0.35f + 0.16f * i), 0 }, U * (1.f + (19.f + 2.f * i) * (1.f - (1.f - rs) * (1.f - rs))), 0.030f, U * 0.11f, (1.f - rs) * 0.95f, fire, 0.f, 0);
            g_vo = &g_vv; cb.d[0] = U * 1.5f; cb.d[2] = 0.85f * VSm(0.45f, 1.1f, t); cb.k[0] = at.x; cb.k[1] = at.y; cb.k[2] = at.z; cb.k[3] = T;
        }
        const float grow = VSm(0.05f, 1.35f, t) * (col_ ? VSm(0.45f, 1.0f, t) : 1.f), pop = VSm(0.f, 0.05f, t), k = VSm(0.06f, 0.30f, t) * (col_ ? VSm(0.40f, 0.7f, t) : 1.f); VRnd fl((uint32_t)(t * 27.f) + 900u); gk = pop * fl(0.90f, 1.f); gr = U * (0.95f + 0.95f * grow + 0.45f * expf(-t / 0.09f)); hz = k * (0.25f + 0.75f * grow);
        VSprite(c, U * (3.4f + 6.8f * grow), hu.haze, 0.78f * hz, 4.f);
        VSpikes(sd + 71u, (int)(15.f * VSm(0.35f, 1.1f, t)), c, t, U * 0.55f, U * (1.0f + 2.6f * grow), U * 0.12f, yel, hu.haze, 0.55f * VSm(0.35f, 0.8f, t));
        for (int i = 0; i < 4; i++) { const float b = 0.50f + 0.16f * i; if (t < b) continue; VRnd r(sd + 300u + i); const V3 d = VDir(r, 0.25f, 0.9f), e = VDir(r, -0.2f, 0.4f); const float l = U * 7.5f * VSm(b, b + 0.28f, t); V3 p[17]; for (int j = 0; j < 17; j++) { const float q = j / 16.f; p[j] = c + d * (l * q) + e * (l * 0.34f * q * q); } VRibbon(p, 17, U * 0.075f, U * 0.035f, hu.rim, 0.95f, 5.f); }      // red trails that curve away
        const int n = 3 + (int)(17.f * grow); for (int i = 0; i < n; i++) {
            VRnd r0(sd + i * 13u); const float lf = r0(0.09f, 0.21f), ph = r0(0.f, lf), ks = floorf((t + ph) / lf), s = (t + ph) / lf - ks; if (t < 0.07f) break; const uint32_t sb = sd + i * 13u + (uint32_t)ks * 4099u; VRnd r(sb); V3 d = VDir(r, -0.50f, 0.50f); d.y *= 0.8f; const float len = U * (1.1f + 5.6f * grow) * r(0.45f, 1.f), a = (1.f - 0.65f * s * s) * k, w = U * 0.165f * r(0.5f, 1.3f);
            if (i % 5 == 4) { const V3 p0 = c + d * (len * 0.45f), p1 = c + VNorm(d + VDir(r, -1.f, 1.f) * 0.55f) * (len * 0.95f); VBolt(sb + 1u, Fine(t), p0, p1, w * 0.85f, a, 0.12f, r(0.35f, 0.7f), hu.rim, 1); VBolt(sb + 2u, Fine(t), p0, p1, w * 0.7f, a, 0.12f, -r(0.15f, 0.5f), hu.rim, 0); }      // closed loops away from him
            else VBolt(sb + 1u, Fine(t), c + d * (U * 0.42f), c + d * len, w, a, 0.15f, r(-0.22f, 0.22f), hu.rim, i % 3 ? 0 : 1);
        }
        VEmbers(sd + 5000u, (int)(120.f + 780.f * grow), c, t, 9.f, U * 0.6f, U * (6.f + 14.f * grow), U * 0.016f, 0.95f, U * 1.2f, hu.haze, 1.f);
        if (st == 2) { cb.a[0] = VSm(0.f, 0.04f, tw); cb.a[1] = 1.2f + 16.f * VSm(0.f, 0.10f, tw); cb.a[2] = 0.95f; cb.a[3] = VSm(0.05f, 0.14f, tw); }
    } else {                                                            // ---- the Titan
        t = (float)(now - g_vfxT[st]); const bool nuke = g_vfxNuke != 0 && st == 3; if (t > (nuke ? 12.f : 4.2f)) { g_vfxStage = 0; return false; } c = at + V3{ 0, T * 0.60f, 0 }; const V3 te = VNorm(V3{ g_vEye.x - c.x, 0.f, g_vEye.z - c.z });
        const float big = st == 3 ? 1.f : 0.45f, end = st == 3 ? 3.5f : 1.5f, run = 1.f - VSm(0.45f * end, end, t);
        if (st == 3) {
            const float hold = nuke ? 0.50f : 0.22f; cb.a[3] = 1.f - VSm(hold, hold + (nuke ? 0.75f : 0.45f), t); cb.a[0] = 1.f - VSm(hold + 0.55f, hold + 1.25f, t); cb.a[1] = 13.f + (2.1f - 13.f) * VSm(hold * 0.5f, hold + 0.85f, t); cb.a[2] = 0.95f - 0.35f * VSm(hold, hold + 1.2f, t);
            cb.b[2] = 1.f - VSm(hold + 1.1f, hold + (nuke ? 4.5f : 3.1f), t); cb.b[3] = 0.6f + 3.2f * (1.f - VSm(hold + 0.6f, hold + 2.4f, t)); gk = 0.75f * (1.f - VSm(0.9f, 2.4f, t)); gr = T * 0.55f; cb.l[2] = 0.07f; hz = 0.75f * (1.f - VSm(0.8f, 3.0f, t));
            if (t < 1.6f) for (int i = 0; i < 11; i++) { VRnd r0(sd + 40000u + i * 13u); const float lf = r0(0.12f, 0.26f), ph = r0(0.f, lf), ks = floorf((t + ph) / lf), s = (t + ph) / lf - ks; const uint32_t sb = sd + 41000u + i * 13u + (uint32_t)ks * 4099u; VRnd r(sb); const V3 d = VDir(r, -0.30f, 0.80f); VBolt(sb + 1u, Fine(t), c + d * (T * 0.25f), c + d * (T * r(0.8f, 1.7f)), T * 0.030f * r(0.6f, 1.3f), (1.f - 0.65f * s * s) * (1.f - VSm(0.9f, 1.6f, t)), 0.12f, r(-0.2f, 0.2f), hu.rim, i % 3 ? 1 : 2); }
        } else { gk = 0.55f * (1.f - VSm(0.25f, 1.1f, t)); gr = T * 0.45f; hz = 0.5f * (1.f - VSm(0.3f, 1.2f, t)); }
        VSprite(c, T * 1.5f, hu.haze, 0.55f * hz, 4.f);
        const int n = (int)(13.f * big * run + 0.5f); for (int i = 0; i < n; i++) {                 // arcs that crawl over the side of him that is seen
            VRnd r0(sd + 60000u + i * 17u); const float lf = r0(0.08f, 0.20f), ph = r0(0.f, lf), ks = floorf((t + ph) / lf), s = (t + ph) / lf - ks; const uint32_t sb = sd + 61000u + i * 17u + (uint32_t)ks * 2917u; VRnd r(sb); if (r() > 0.35f + 0.65f * run) continue; V3 q[2];
            float y0 = r(0.06f, 0.95f), an = r(-1.25f, 1.25f); for (int j = 0; j < 2; j++) { const float y = j ? (std::max)(0.02f, (std::min)(1.0f, y0 + r(-0.30f, 0.30f))) : y0, b = j ? an + r(-0.9f, 0.9f) : an, w = T * (0.10f + 0.13f * sinf(3.1416f * (std::min)(1.f, y * 1.15f))), cs = cosf(b), sn = sinf(b); q[j] = at + V3{ (te.x * cs + te.z * sn) * w, T * y, (te.z * cs - te.x * sn) * w }; }
            VBolt(sb + 1u, Fine(t), q[0], q[1], T * 0.0125f * r(0.8f, 1.6f), (1.f - 0.6f * s * s) * (0.35f + 0.65f * run), 0.16f, r(-0.3f, 0.3f), hu.glow, 1);
        }
        VEmbers(sd + 7000u, (int)(300.f * big), c, t, st == 3 ? 2.4f : 0.5f, T * 0.35f, T * 1.5f, T * 0.0048f, 1.5f, T * 0.35f, hu.haze, 1.f);
        if (nuke) {                                                     // the ball of light: it swells over him, stands there, burns away and leaves him in front of a crimson sky
            const V3 ft = { at.x, at.y, at.z }; const float dist = VLen(g_vEye - ft), R = (std::min)(T * 1.10f, dist * 0.60f) * (0.74f + 0.26f * (1.f - expf(-2.0f * t))); const float burn = VSm(2.5f, 5.6f, t), sky = 1.f - VSm(5.0f, 9.0f, t);
            cb.d[0] = R; cb.d[1] = 1.f - VSm(4.6f, 6.0f, t); cb.d[2] = sky; cb.d[3] = burn; cb.a[0] = 0.f; cb.a[3] = 1.f - VSm(0.12f, 0.62f, t); cb.b[0] = 0.f; gk = 0.f; cb.b[2] = 0.f;
            for (int i = 0; i < 6; i++) { const float s = (t - 0.10f - 0.07f * i) / (1.9f + 0.1f * i); if (s <= 0.f || s >= 1.f) continue; const float rr = R * (0.9f + (4.6f + 0.35f * (i % 3)) * (1.f - powf(1.f - s, 2.2f))), al = (1.f - s) * (1.f - s * 0.4f); for (int h = 1; h <= 2; h++) { const float al2 = h == 1 ? al * (1.f - VSm(0.45f, 0.85f, rr / (std::max)(1.f, dist))) : al; if (al2 <= 0.f) continue; g_vo = h == 1 ? &g_vl : &g_vv; VRing(sd + 900u + i, ft + V3{ 0, T * (0.10f + 0.035f * i), 0 }, rr, 0.035f, T * 0.016f, al2, i & 1 ? hu.glow : fire, (std::max)(0.f, s * 1.5f - 0.8f), h); } }
            g_vo = &g_vl; const float on = 1.f - VSm(0.9f, 1.7f, t); if (on > 0.f) for (int i = 0; i < 11; i++) { VRnd r0(sd + 940u + i * 3u); const float lf = r0(0.12f, 0.24f), ph = r0(0.f, lf), ks = floorf((t + ph) / lf), s = (t + ph) / lf - ks; VOnion(sd + 960u + i * 13u + (uint32_t)ks * 4099u, Fine(t), ft, R * 1.12f, R * 1.75f, T * 0.022f, (1.f - 0.65f * s * s) * on, gold); }
            VEmbers(sd + 7700u, 420, ft + V3{ 0, R * 0.4f, 0 }, t, 7.5f, R * 1.1f, T * 1.1f, T * 0.0042f, 2.6f, -T * 0.05f, emb, 1.f - VSm(6.f, 9.f, t));
            for (int i = 0; i < 70; i++) { VRnd r(sd + 8800u + i * 7u); const float a = r(0.f, 6.2831853f) + t * r(-0.10f, 0.10f), y = r(0.05f, 1.f), q = R * r(1.02f, 1.5f), z = T * 0.007f * r(0.4f, 1.6f), ro = t * r(-2.5f, 2.5f), al = 0.9f * VSm(0.5f, 1.2f, t) * (1.f - VSm(4.5f, 6.5f, t)), cr = sqrtf((std::max)(0.f, 1.f - y * y * 0.8f)); const V3 p = ft + V3{ cosf(a) * q * cr, q * y + T * 0.03f * t, sinf(a) * q * cr }, x = (g_vR * cosf(ro) + g_vU * sinf(ro)) * z, w = (g_vU * cosf(ro) - g_vR * sinf(ro)) * (z * r(0.3f, 1.f)); static const float dk[3] = { 0.5f, 0.2f, 0.2f }; VQuad(p - x - w, p + x - w, p - x + w, p + x + w, -1, 1, -1, 1, dk, al, 7.f); }
            g_vo = &g_vv;
        }
        if (nuke) { cb.g[3] = 0.f; cb.k[0] = at.x; cb.k[1] = at.y; cb.k[2] = at.z; cb.k[3] = T; cb.l[0] = t; cb.l[1] = (sd & 255) * 0.37f; }
    }
    const float w = c.x * M[3] + c.y * M[7] + c.z * M[11] + M[15]; if (w > 30.f) { cb.ctr[0] = 0.5f + 0.5f * (c.x * M[0] + c.y * M[4] + c.z * M[8] + M[12]) / w; cb.ctr[1] = 0.5f - 0.5f * (c.x * M[1] + c.y * M[5] + c.z * M[9] + M[13]) / w; cb.b[1] = gr * fabsf(P[5]) * 0.5f / w; cb.b[0] = gk; } else { cb.ctr[0] = cb.ctr[1] = 0.5f; cb.b[1] = 1.f; g_vv.clear(); g_vl.clear(); }
    cb.ctr[2] = aspect; cb.ctr[3] = t; memcpy(cb.g, hu.glow, 12); const V3 x = g_vR * (1.f / P[0]), y = g_vU * (1.f / P[5]); const V3* src[4] = { &g_vEye, &x, &y, &g_vF }; float* dst[4] = { cb.eye, cb.rx, cb.uy, cb.fz }; for (int i = 0; i < 4; i++) memcpy(dst[i], src[i], 12);
    return true;
}

// ---- Direct3D 12: three sets of buffers that take turns, one copy of the picture, one small picture for the cloud
struct VfxGpu {
    ID3D12Device* dev = nullptr; ID3D12RootSignature* rs = nullptr; ID3D12PipelineState *pG = nullptr, *pP = nullptr, *pN = nullptr; ID3D12DescriptorHeap *rtv = nullptr, *srv = nullptr; ID3D12Resource *sc = nullptr, *cl = nullptr; ID3D12GraphicsCommandList* cmd = nullptr; ID3D12Fence* fence = nullptr; HANDLE ev = nullptr; UINT64 val = 0;
    struct Fr { ID3D12CommandAllocator* al = nullptr; ID3D12Resource* up = nullptr; uint8_t* p = nullptr; UINT64 v = 0; } f[3]; UINT w = 0, h = 0, cw = 0, ch = 0, rs0 = 0, ss0 = 0, i = 0; DXGI_FORMAT fmt = DXGI_FORMAT_UNKNOWN; };
static VfxGpu g_vg; static const UINT kVfxCbSize = 1024;
template <class X> static void VRel(X*& x) { if (x) { x->Release(); x = nullptr; } }
static void VfxFree() {
    if (g_vg.fence && g_vg.ev && g_vg.val && g_vg.fence->GetCompletedValue() < g_vg.val) { g_vg.fence->SetEventOnCompletion(g_vg.val, g_vg.ev); WaitForSingleObject(g_vg.ev, 1500); }
    for (auto& f : g_vg.f) { if (f.up) f.up->Unmap(0, nullptr); VRel(f.up); VRel(f.al); } VRel(g_vg.cmd); VRel(g_vg.fence); VRel(g_vg.sc); VRel(g_vg.cl); VRel(g_vg.rtv); VRel(g_vg.srv); VRel(g_vg.pG); VRel(g_vg.pP); VRel(g_vg.pN); VRel(g_vg.rs); if (g_vg.ev) CloseHandle(g_vg.ev); VRel(g_vg.dev); g_vg = VfxGpu();
}
static bool VfxTex(UINT w, UINT h, DXGI_FORMAT fmt, bool rt, D3D12_RESOURCE_STATES st, ID3D12Resource** out) {
    D3D12_HEAP_PROPERTIES hp = {}; hp.Type = D3D12_HEAP_TYPE_DEFAULT; D3D12_RESOURCE_DESC d = {}; d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; d.Width = w; d.Height = h; d.DepthOrArraySize = 1; d.MipLevels = 1; d.Format = fmt; d.SampleDesc.Count = 1; d.Flags = rt ? D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET : D3D12_RESOURCE_FLAG_NONE;
    return SUCCEEDED(g_vg.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, st, nullptr, __uuidof(ID3D12Resource), (void**)out));
}
static bool VfxPso(const void* vs, size_t vn, const void* ps, size_t pn, DXGI_FORMAT fmt, bool geo, ID3D12PipelineState** out) {
    static const D3D12_INPUT_ELEMENT_DESC il[] = { { "P", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }, { "T", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }, { "C", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 20, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }, { "K", 0, DXGI_FORMAT_R32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 } };
    D3D12_GRAPHICS_PIPELINE_STATE_DESC d = {}; d.pRootSignature = g_vg.rs; d.VS = { vs, vn }; d.PS = { ps, pn }; d.SampleMask = UINT_MAX; d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE; d.RasterizerState.DepthClipEnable = FALSE; d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; d.NumRenderTargets = 1; d.RTVFormats[0] = fmt; d.SampleDesc.Count = 1; if (geo) d.InputLayout = { il, 4 };
    D3D12_RENDER_TARGET_BLEND_DESC& b = d.BlendState.RenderTarget[0]; b.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL; b.BlendEnable = geo; b.SrcBlend = D3D12_BLEND_ONE; b.DestBlend = D3D12_BLEND_INV_SRC_ALPHA; b.BlendOp = D3D12_BLEND_OP_ADD; b.SrcBlendAlpha = D3D12_BLEND_ZERO; b.DestBlendAlpha = D3D12_BLEND_ONE; b.BlendOpAlpha = D3D12_BLEND_OP_ADD;      // colour: one over the other, alpha as it was
    return SUCCEEDED(g_vg.dev->CreateGraphicsPipelineState(&d, __uuidof(ID3D12PipelineState), (void**)out));
}
static bool VfxInit(ID3D12Device* dev, UINT w, UINT h, DXGI_FORMAT fmt) {
    if (g_vg.dev == dev && g_vg.w == w && g_vg.h == h && g_vg.fmt == fmt) return true; VfxFree(); VfxGpu& g = g_vg; g.dev = dev; dev->AddRef(); g.w = w; g.h = h; g.fmt = fmt; g.cw = (w + 2) / 3; g.ch = (h + 2) / 3; const DXGI_FORMAT cf = DXGI_FORMAT_R16G16B16A16_FLOAT; bool ok = true;
    ok = ok && SUCCEEDED(dev->CreateRootSignature(0, g_vsP, sizeof(g_vsP), __uuidof(ID3D12RootSignature), (void**)&g.rs));
    ok = ok && VfxPso(g_vsG, sizeof(g_vsG), g_psG, sizeof(g_psG), fmt, true, &g.pG) && VfxPso(g_vsP, sizeof(g_vsP), g_psP, sizeof(g_psP), fmt, false, &g.pP) && VfxPso(g_vsP, sizeof(g_vsP), g_psN, sizeof(g_psN), cf, false, &g.pN);
    ok = ok && VfxTex(w, h, fmt, false, D3D12_RESOURCE_STATE_COPY_DEST, &g.sc) && VfxTex(g.cw, g.ch, cf, true, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, &g.cl);
    D3D12_DESCRIPTOR_HEAP_DESC hd = {}; hd.NumDescriptors = 4; hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV; ok = ok && SUCCEEDED(dev->CreateDescriptorHeap(&hd, __uuidof(ID3D12DescriptorHeap), (void**)&g.rtv)); hd.NumDescriptors = 2; hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV; hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE; ok = ok && SUCCEEDED(dev->CreateDescriptorHeap(&hd, __uuidof(ID3D12DescriptorHeap), (void**)&g.srv));
    if (ok) {
        g.rs0 = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV); g.ss0 = dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV); D3D12_CPU_DESCRIPTOR_HANDLE s = g.srv->GetCPUDescriptorHandleForHeapStart(), r = g.rtv->GetCPUDescriptorHandleForHeapStart();
        dev->CreateShaderResourceView(g.sc, nullptr, s); s.ptr += g.ss0; dev->CreateShaderResourceView(g.cl, nullptr, s); r.ptr += 3 * g.rs0; dev->CreateRenderTargetView(g.cl, nullptr, r);
        D3D12_HEAP_PROPERTIES hp = {}; hp.Type = D3D12_HEAP_TYPE_UPLOAD; D3D12_RESOURCE_DESC d = {}; d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; d.Width = kVfxCbSize + kVfxMax * sizeof(VfxV); d.Height = 1; d.DepthOrArraySize = 1; d.MipLevels = 1; d.SampleDesc.Count = 1; d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR; D3D12_RANGE none = { 0, 0 };
        for (auto& f : g.f) ok = ok && SUCCEEDED(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), (void**)&f.al)) && SUCCEEDED(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource), (void**)&f.up)) && SUCCEEDED(f.up->Map(0, &none, (void**)&f.p));
        ok = ok && SUCCEEDED(dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g.f[0].al, nullptr, __uuidof(ID3D12GraphicsCommandList), (void**)&g.cmd)) && SUCCEEDED(dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), (void**)&g.fence)); if (ok) { g.cmd->Close(); g.ev = CreateEventA(nullptr, FALSE, FALSE, nullptr); ok = g.ev != nullptr; }
    }
    Log("vfx: drawing into the game's picture %ux%u format %d: %s", w, h, (int)fmt, ok ? "ready" : "NOT available"); if (!ok) { VfxFree(); InterlockedExchange(&g_vfxBad, 1); } return ok;
}
// The queue a swap chain presents on. Only that one may WRITE into its buffers: sent through another queue, the list may still run when the buffer is already on the screen, and the whole program is thrown off the graphics card (builds 161 /
// 162; reading, as the test pictures do, does no harm). In the game it is not the queue that renders the world: AMD's frame generator presents on one of its own. The swap chain keeps a pointer to it, in its own memory.
// The object the hooks get may be a wrapper (NVIDIA's Streamline; the real swap chain is its third word): the real one is the one whose vtable lies in dxgi.dll.
static void** VfxRealChain(void* sc) {
    static uint8_t *lo = nullptr, *hi = nullptr; if (!lo) { lo = (uint8_t*)GetModuleHandleA("dxgi.dll"); if (!lo) return nullptr; hi = lo + ((IMAGE_NT_HEADERS*)(lo + ((IMAGE_DOS_HEADER*)lo)->e_lfanew))->OptionalHeader.SizeOfImage; }
    __try { void** w = (void**)sc; auto Dx = [](void* p) { __try { uint8_t* q = *(uint8_t**)p; return q >= lo && q < hi; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } };
        if (Dx(w)) return w; for (int i = 1; i < 8; i++) if ((uintptr_t)w[i] > 0x10000 && !((uintptr_t)w[i] & 7) && (uintptr_t)w[i] < 0x7fffffffffff && Dx(w[i])) return (void**)w[i]; } __except (EXCEPTION_EXECUTE_HANDLER) {} return nullptr;
}
static ID3D12CommandQueue* VfxQueueOf(void* sc, ID3D12CommandQueue* const* seen, int n, void*** where = nullptr) {
    void** w = VfxRealChain(sc); if (!w) return nullptr;
    __try { for (int i = 1; i < 128; i++) for (int k = 0; k < n; k++) if (seen[k] && w[i] == (void*)seen[k]) { if (where) *where = w + i; return seen[k]; } } __except (EXCEPTION_EXECUTE_HANDLER) {} return nullptr;
}
static D3D12_RESOURCE_BARRIER VBar(ID3D12Resource* r, D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b) { D3D12_RESOURCE_BARRIER x = {}; x.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; x.Transition.pResource = r; x.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES; x.Transition.StateBefore = a; x.Transition.StateAfter = b; return x; }
static void VfxDraw(ID3D12Device* dev, ID3D12CommandQueue* q, ID3D12Resource* bb) {      // bb: the back buffer, in the state in which it is presented; left as it was
    const D3D12_RESOURCE_DESC d = bb->GetDesc(); if (!VfxInit(dev, (UINT)d.Width, d.Height, d.Format)) return; VfxGpu& g = g_vg; VfxCb cb; if (!VfxBuild(cb, (float)g.w / (float)g.h)) return;
    g.i = (g.i + 1) % 3; VfxGpu::Fr& f = g.f[g.i]; if (f.v && g.fence->GetCompletedValue() < f.v) { g.fence->SetEventOnCompletion(f.v, g.ev); if (WaitForSingleObject(g.ev, 200) != WAIT_OBJECT_0) return; }
    memcpy(f.p, &cb, sizeof(cb)); const UINT n = (UINT)g_vv.size(), n2 = (UINT)g_vl.size(); if (n) memcpy(f.p + kVfxCbSize, g_vv.data(), n * sizeof(VfxV)); if (n2) memcpy(f.p + kVfxCbSize + n * sizeof(VfxV), g_vl.data(), n2 * sizeof(VfxV)); f.al->Reset(); g.cmd->Reset(f.al, nullptr); ID3D12GraphicsCommandList* c = g.cmd;
    const D3D12_RESOURCE_STATES P = D3D12_RESOURCE_STATE_PRESENT, RT = D3D12_RESOURCE_STATE_RENDER_TARGET, CS = D3D12_RESOURCE_STATE_COPY_SOURCE, CD = D3D12_RESOURCE_STATE_COPY_DEST, SR = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, SA = SR | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE; D3D12_RESOURCE_BARRIER b[2];
    D3D12_CPU_DESCRIPTOR_HANDLE r = g.rtv->GetCPUDescriptorHandleForHeapStart(), rc = r; rc.ptr += 3 * g.rs0; r.ptr += g.i * g.rs0; dev->CreateRenderTargetView(bb, nullptr, r); const D3D12_GPU_VIRTUAL_ADDRESS va = f.up->GetGPUVirtualAddress();
    c->SetGraphicsRootSignature(g.rs); c->SetDescriptorHeaps(1, &g.srv); c->SetGraphicsRootConstantBufferView(0, va); c->SetGraphicsRootDescriptorTable(1, g.srv->GetGPUDescriptorHandleForHeapStart()); c->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    if (cb.g[3] > 0.f) { b[0] = VBar(g.cl, SR, RT); b[1] = VBar(g.sc, CD, SA); c->ResourceBarrier(2, b); const D3D12_VIEWPORT vp = { 0, 0, (float)g.cw, (float)g.ch, 0, 1 }; const D3D12_RECT sr = { 0, 0, (LONG)g.cw, (LONG)g.ch }; c->RSSetViewports(1, &vp); c->RSSetScissorRects(1, &sr); c->OMSetRenderTargets(1, &rc, FALSE, nullptr); c->SetPipelineState(g.pN); c->DrawInstanced(3, 1, 0, 0); b[0] = VBar(g.cl, RT, SR); b[1] = VBar(g.sc, SA, CD); c->ResourceBarrier(2, b); }
    const D3D12_VIEWPORT vp = { 0, 0, (float)g.w, (float)g.h, 0, 1 }; const LONG bar = g_vfxBars ? (LONG)(g.h * 0.0815f) : 0; const D3D12_RECT sr = { 0, bar, (LONG)g.w, (LONG)g.h - bar }; c->RSSetViewports(1, &vp); c->RSSetScissorRects(1, &sr);
    b[0] = VBar(bb, P, RT); c->ResourceBarrier(1, b); c->OMSetRenderTargets(1, &r, FALSE, nullptr);
    if (n + n2) { const D3D12_VERTEX_BUFFER_VIEW vb = { va + kVfxCbSize, (UINT)((n + n2) * sizeof(VfxV)), sizeof(VfxV) }; c->IASetVertexBuffers(0, 1, &vb); }
    if (n) { c->SetPipelineState(g.pG); c->DrawInstanced(n, 1, 0, 0); }
    b[0] = VBar(bb, RT, CS); c->ResourceBarrier(1, b); c->CopyResource(g.sc, bb); b[0] = VBar(bb, CS, RT); b[1] = VBar(g.sc, CD, SA); c->ResourceBarrier(2, b); c->SetPipelineState(g.pP); c->DrawInstanced(3, 1, 0, 0); if (n2) { c->SetPipelineState(g.pG); c->DrawInstanced(n2, 1, n, 0); } b[0] = VBar(bb, RT, P); b[1] = VBar(g.sc, SA, CD); c->ResourceBarrier(2, b);
    if (FAILED(c->Close())) { Log("vfx: the command list was refused, switched off"); InterlockedExchange(&g_vfxBad, 1); return; } ID3D12CommandList* ls[1] = { c }; q->ExecuteCommandLists(1, ls); q->Signal(g.fence, ++g.val); f.v = g.val;
}
