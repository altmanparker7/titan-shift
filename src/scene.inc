// The short camera scene of a transformation (NOTES 53). Stage 1: close to the Scout's face and hand. 2: cut to a low wide view of the place where the Titan will stand. 3: the view travels round him, every form in its own way.
// 4: it turns on behind him into the normal camera. The camera block is written whole (view, its copy, view*projection); the game's own block is kept aside, so steering and the normal camera never see any of this.
struct ScenePath { int type; float a0, a1, d0, d1, e0, e1, l0, l1, secs; };      // angle from his face in degrees, distance / eye height / look-at height in heights of the form, length
static const ScenePath kScene[] = {
    { 0,   30.f, -14.f, 1.95f, 1.55f, 0.08f, 0.34f, 0.50f, 0.80f, 3.0f },            // anybody else, Eren
    { 710, 38.f,  18.f, 1.75f, 1.40f, 0.06f, 0.16f, 0.45f, 0.72f, 2.7f },            // Armored: low and heavy
    { 700, 16.f, -10.f, 3.35f, 2.45f, 0.06f, 0.10f, 0.66f, 0.76f, 6.8f },            // Colossus: far enough away for the whole explosion, slowly
    { 720, -42.f, -8.f, 1.90f, 1.50f, 0.28f, 0.62f, 0.55f, 0.82f, 2.8f },            // Female
    { 730, 55.f,  16.f, 2.05f, 1.65f, 0.08f, 0.42f, 0.50f, 0.78f, 3.0f },            // Beast
    { 750, 32.f, -22.f, 2.50f, 2.00f, 0.15f, 0.50f, 0.45f, 0.70f, 2.2f }, { 790, -35.f, 20.f, 2.50f, 2.00f, 0.15f, 0.45f, 0.45f, 0.70f, 2.2f },      // Ymir, Jaw: small and quick
    { 760, 62.f,  30.f, 2.60f, 2.20f, 0.20f, 0.50f, 0.40f, 0.60f, 2.4f }, { 780, -28.f, 6.f, 2.00f, 1.50f, 0.14f, 0.58f, 0.50f, 0.82f, 3.1f },       // Cart, War Hammer
};
static volatile LONG g_scene = 0, g_sceneOn = 1; static uint8_t* volatile g_sceneOf = nullptr; static volatile float g_sceneH = 1500.f; static const ScenePath* g_scenePath = kScene; static double g_sceneT = 0.0; static float g_sceneAt[3] = {}, g_sceneF[2] = { 0.f, 1.f }, g_sceneLast[4] = {};
static volatile float g_sceneTurn = 0.f; static float g_sceneEye[3] = {}, g_sceneGnd = 0.f, g_sceneLift = 0.f; static volatile LONG g_sceneGndOk = 0;      // the ground below the camera, measured on the game's thread (SceneTick)
static double SceneNow() { LARGE_INTEGER q, f; QueryPerformanceCounter(&q); QueryPerformanceFrequency(&f); return (double)q.QuadPart / (double)f.QuadPart; }
static bool SceneTake(uint8_t* c) { __try { if (*(uintptr_t*)(c + 0x8d0) != g_base + kRvaComponentVt) return false; memcpy(g_sceneAt, c + 0x60, 12); const float x = *(float*)(c + 0x70), z = *(float*)(c + 0x78), l = sqrtf(x * x + z * z); if (l > 0.1f) { g_sceneF[0] = x / l; g_sceneF[1] = z / l; } return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static void SceneGo(int stage, uint8_t* who, int type, float height) {
    if (!g_sceneOn || !who || !SceneTake(who)) { g_scene = 0; return; }
    const ScenePath* p = kScene; for (const ScenePath& k : kScene) if (k.type == type) p = &k; g_scenePath = p; g_sceneOf = who; g_sceneH = height; g_sceneT = SceneNow(); if (stage < 3) { g_sceneGndOk = 0; g_sceneLift = 0.f; } InterlockedExchange(&g_scene, stage);
}
static void SceneEnd() { g_scene = 0; }
static void SceneCam(float* out, const float* eye, const float* at) {     // any place, any direction, the block's own conventions (its handedness is read from the matrix that is there)
    float* v = out + 12; float f[3] = { at[0] - eye[0], at[1] - eye[1], at[2] - eye[2] }; const float fl = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); if (fl < 1.f) return; for (float& x : f) x /= fl;
    const float g[3] = { out[4] - out[0], out[5] - out[1], out[6] - out[2] }; const float zs = g[0] * v[2] + g[1] * v[6] + g[2] * v[10] >= 0.f ? 1.f : -1.f;
    float r[3] = { f[2], 0.f, -f[0] }; const float rl = sqrtf(r[0] * r[0] + r[2] * r[2]); if (rl < 0.02f) return; r[0] /= rl; r[2] /= rl; const float rs = v[0] * g[2] - v[8] * g[0] >= 0.f ? 1.f : -1.f;
    const float u[3] = { f[1] * r[2], f[2] * r[0] - f[0] * r[2], -f[1] * r[0] };       // forward x right
    for (int i = 0; i < 3; i++) { v[i * 4] = r[i] * rs; v[i * 4 + 1] = u[i]; v[i * 4 + 2] = f[i] * zs; }
    for (int c = 0; c < 3; c++) v[12 + c] = -(eye[0] * v[c] + eye[1] * v[4 + c] + eye[2] * v[8 + c]);
    memcpy(out + 0x70 / 4, v, 64); const float* P = out + 0xb0 / 4; float* M = out + 0xf0 / 4;
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) M[i * 4 + j] = v[i * 4] * P[j] + v[i * 4 + 1] * P[4 + j] + v[i * 4 + 2] * P[8 + j] + v[i * 4 + 3] * P[12 + j];
    memcpy(out, eye, 12); memcpy(out + 4, at, 12);
}
static float SceneEase(float x) { x = (std::max)(0.f, (std::min)(1.f, x)); return x * x * (3.f - 2.f * x); }
static void ScenePlace(float ang, float dist, float eh, float lh, float* eye, float* at) {     // polar, round g_sceneAt, 0 degrees = in front of his face
    const float a = ang * 0.0174533f, c = cosf(a), s = sinf(a), x = g_sceneF[0] * c + g_sceneF[1] * s, z = g_sceneF[1] * c - g_sceneF[0] * s;
    eye[0] = g_sceneAt[0] + x * dist; eye[1] = g_sceneAt[1] + eh; eye[2] = g_sceneAt[2] + z * dist; at[0] = g_sceneAt[0]; at[1] = g_sceneAt[1] + lh; at[2] = g_sceneAt[2];
}
static void SceneView(const float* game, float* out) {                     // game: the block as the game made it; out: the same after the normal Titan camera
    const LONG st = g_scene; if (!st) return;
    __try {
        const float t = (float)(SceneNow() - g_sceneT), H = g_sceneH; const ScenePath& p = *g_scenePath; float eye[3], at[3], b[0x140 / 4]; if (t > 14.f) { g_scene = 0; return; } memcpy(b, game, sizeof(b));
        const float fl = sqrtf((b[4] - b[0]) * (b[4] - b[0]) + (b[5] - b[1]) * (b[5] - b[1]) + (b[6] - b[2]) * (b[6] - b[2])); if (!(fl > 1.f && fl < 100000.f)) return;
        if (st == 1) {                                                // the Scout, from in front and a little to the side; slowly closer
            SceneTake(g_sceneOf); const float k = SceneEase(t / 1.0f); ScenePlace(33.f - 9.f * k, 205.f - 75.f * k, 158.f - 4.f * k, 149.f + 6.f * k, eye, at); SceneCam(b, eye, at); memcpy(out, b, sizeof(b)); return;
        }
        const uint8_t* e = g_follow; float ang, dist, eh, lh;
        if (st == 2) {                                               // the human in the middle of the light, seen from the grass, against the sky; the shaking grows with the light
            SceneTake(g_sceneOf); const float k = (std::min)(1.f, t / 1.8f), ph = (float)fmod(SceneNow(), 1000.0), sh = 1.f + 5.f * k * k; ScenePlace(p.a0 + g_sceneTurn - 7.f * k, 900.f + 130.f * k, 42.f, 168.f, eye, at); eye[0] += sh * sinf(ph * 47.f + 1.3f); eye[1] += sh * sinf(ph * 61.f); at[1] += sh * 1.4f * sinf(ph * 59.f);
            memcpy(g_sceneEye, eye, 12); if (g_sceneGndOk) eye[1] = (std::max)(eye[1], (std::min)(g_sceneGnd + 40.f, g_sceneAt[1] + 320.f)); SceneCam(b, eye, at); memcpy(out, b, sizeof(b)); return;
        }
        else {
            const float was[3] = { g_sceneAt[0], g_sceneAt[1], g_sceneAt[2] }, fw[2] = { g_sceneF[0], g_sceneF[1] }; if (!e || !SceneTake((uint8_t*)e)) { g_scene = 0; return; } g_sceneF[0] = fw[0]; g_sceneF[1] = fw[1];
            if (st == 3) { const float dx = g_sceneAt[0] - was[0], dz = g_sceneAt[2] - was[2]; g_sceneLast[3] += sqrtf(dx * dx + dz * dz); }      // the way he has gone: whoever walks off has seen enough
            const float k = SceneEase(t / p.secs); ang = p.a0 + g_sceneTurn + (p.a1 - p.a0) * k; dist = p.d0 + (p.d1 - p.d0) * k; eh = p.e0 + (p.e1 - p.e0) * k; lh = p.l0 + (p.l1 - p.l0) * k;
            if (st == 3 && (t >= p.secs || g_sceneLast[3] > 0.35f * H)) { g_sceneLast[0] = ang; g_sceneLast[1] = dist; g_sceneLast[2] = eh; g_sceneT = SceneNow(); InterlockedExchange(&g_scene, 4); }
            else if (st == 4) {                                       // round him into the normal camera
                const float q = SceneEase(t / 1.25f), ex = out[0] - g_sceneAt[0], ez = out[2] - g_sceneAt[2]; if (q >= 1.f) { g_scene = 0; return; }
                float a1 = atan2f(ex * g_sceneF[1] - ez * g_sceneF[0], ex * g_sceneF[0] + ez * g_sceneF[1]) * 57.29578f; const float a0 = g_sceneLast[0]; while (a1 - a0 > 180.f) a1 -= 360.f; while (a1 - a0 < -180.f) a1 += 360.f;
                ang = a0 + (a1 - a0) * q; dist = g_sceneLast[1] + (sqrtf(ex * ex + ez * ez) / H - g_sceneLast[1]) * q; eh = g_sceneLast[2] + ((out[1] - g_sceneAt[1]) / H - g_sceneLast[2]) * q; lh = p.l1 + ((out[5] - g_sceneAt[1]) / H - p.l1) * q;
            }
        }
        ScenePlace(ang, dist * H, eh * H, lh * H, eye, at);
        if (g_shake > 0.5f && GameShakes()) { const float ph = (float)fmod(SceneNow(), 1000.0), s = g_shake * 0.8f; eye[0] += s * 0.7f * sinf(ph * 47.f + 1.3f); eye[1] += s * sinf(ph * 59.f); at[1] += s * sinf(ph * 59.f); at[0] += s * 0.7f * sinf(ph * 47.f + 1.3f); }
        memcpy(g_sceneEye, eye, 12); float foot = g_sceneAt[1];
        if (g_sceneGndOk) { const float want = (std::max)(0.f, g_sceneGnd + (std::max)(150.f, 0.05f * H) - eye[1]); g_sceneLift = g_sceneLift <= 0.f && t < 0.1f ? want : g_sceneLift + (want - g_sceneLift) * 0.12f; foot = (std::min)((std::max)(foot, g_sceneGnd), eye[1] + g_sceneLift - 60.f); }
        eye[1] += st == 4 ? g_sceneLift * (1.f - SceneEase(t / 1.25f)) : g_sceneLift;
        SceneCam(b, eye, at); ClipNear(b, foot, H, dist * H); memcpy(out, b, sizeof(b));
    } __except (EXCEPTION_EXECUTE_HANDLER) { g_scene = 0; }
}
