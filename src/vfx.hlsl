// The light of the transformation, drawn into the game's own finished picture just before it is shown (NOTES 56). Compiled by mod\shaders.cmd into vfx_*.h.
// Reference: the player's video of Bertholdt's transformation in the previous game - golden glow, white-hot arcs with a red rim, embers, white flash, rays through black-red-yellow-white, the Titan dark in front of a burnt-out sky.
#define RS "CBV(b0), DescriptorTable(SRV(t0, numDescriptors = 2, flags = DESCRIPTORS_VOLATILE | DATA_VOLATILE)), StaticSampler(s0, filter = FILTER_MIN_MAG_LINEAR_MIP_POINT, addressU = TEXTURE_ADDRESS_CLAMP, addressV = TEXTURE_ADDRESS_CLAMP), RootFlags(ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT)"
cbuffer C : register(b0) {
    row_major float4x4 VP;
    float4 Ctr;      // centre of the light on the screen (0..1), width / height, time
    float4 A;        // burst 0..1, gain, length of the rays, white 0..1
    float4 B;        // glow 0..1, its radius in screen heights, backlight 0..1, how far the bright parts burn out
    float4 G;        // colour of the glow, cloud 0..1
    float4 Eye, Rx, Uy, Fz;      // camera for the cloud: place, right and up across the half picture, forward
    float4 K;        // cloud: foot of it, height of the Titan (cm)
    float4 L;        // cloud: its age, seed; how much of the glow lies over dark things; -
    float4 D;        // explosion: radius of the ball of light (cm), how solid it is, crimson sky 0..1, how far it has burnt away 0..1
};
Texture2D Sc : register(t0); Texture2D Cl : register(t1); SamplerState Sm : register(s0);

float H3(float3 p) { p = frac(p * float3(.1031, .1030, .0973)); p += dot(p, p.yxz + 33.33); return frac((p.x + p.y) * p.z); }
float N3(float3 p) { float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(lerp(H3(i), H3(i + float3(1, 0, 0)), f.x), lerp(H3(i + float3(0, 1, 0)), H3(i + float3(1, 1, 0)), f.x), f.y), lerp(lerp(H3(i + float3(0, 0, 1)), H3(i + float3(1, 0, 1)), f.x), lerp(H3(i + float3(0, 1, 1)), H3(i + 1), f.x), f.y), f.z); }
float Fbm(float3 p) { float s = 0, a = .5; for (int i = 0; i < 4; i++) { s += a * N3(p); p = p * 2.03 + 7.1; a *= .5; } return s; }
float Lum(float3 c) { return dot(c, float3(.30, .56, .14)); }
float Ign(float2 p) { return frac(52.9829189 * frac(dot(p, float2(.06711056, .00583715)))); }

// ---- bolts, embers, spikes, haze: real places in the world
struct GI { float3 p : P; float2 uv : T; float4 c : C; float k : K; };
struct GO { float4 p : SV_Position; float2 uv : T; float4 c : C; nointerpolation float k : K; };
[RootSignature(RS)] GO vsG(GI i) { GO o; o.p = mul(float4(i.p, 1), VP); o.uv = i.uv; o.c = i.c; o.k = i.k; return o; }
[RootSignature(RS)] float4 psG(GO i) : SV_Target {
    const float a = i.c.a; float3 c = i.c.rgb;
    if (i.k < .5) {                                              // a bolt: white-hot core, coloured rim
        const float u = abs(i.uv.x), s = u * u, e = (1 - s) * (1 - s); const float core = smoothstep(.36, .17, u), mid = exp(-s * 8), rim = exp(-s * 4.2) * e;
        return float4((core * 1.1 + mid * lerp(c, 1, .16) * .75 + rim * c * .80) * a, saturate(core + mid * .55 + rim * .60) * a);
    }
    const float r2 = dot(i.uv, i.uv);
    if (i.k < 1.5) return float4(c * max(0, exp(-r2 * 4.6) - .010) * a, 0);                                                        // soft light
    if (i.k < 2.5) { const float e = max(0, 1 - r2); return float4((lerp(c, float3(1, .95, .75), e * e * e) * e * 1.5) * a, 0); }      // ember
    if (i.k > 6.5) { const float s = max(abs(i.uv.x), abs(i.uv.y)); return float4(c * .10 * a, smoothstep(1, .55, s) * a); }          // dark splinter
    if (i.k > 5.5) { const float u = i.uv.x * i.uv.x, e = (1 - u) * (1 - u); return float4(lerp(c, float3(1, .86, .55), .55 * e * e * e) * e * a, e * .25 * a); }          // glowing band without an end
    if (i.k > 4.5) { const float u = abs(i.uv.x), e = 1 - u * u, v = i.uv.y; return float4(lerp(c, 1, .35 * e * e * e) * e * e * (1 - v) * a, e * e * .35 * a * (1 - v)); }      // trail: no white core
    if (i.k < 3.5) { const float u = abs(i.uv.x), v = i.uv.y; return float4(lerp(c, float3(1, 1, .72), (1 - v) * .25 * (1 - u)) * smoothstep(1, .30, u) * (1 - v * v) * smoothstep(0, .12, v) * a, 0); }      // spike of light
    const float r = sqrt(r2), an = atan2(i.uv.y, i.uv.x);             // haze torn into streaks that run outwards
    const float n = N3(float3(cos(an) * 5 + 9, sin(an) * 5 + 9, r * 2.2 - Ctr.w * 2.6)) * .6 + N3(float3(cos(an) * 14, sin(an) * 14, r * 3.5 - Ctr.w * 4)) * .4;
    return float4(c * saturate(1 - r) * exp(-r2 * 2.2) * smoothstep(.02, .20, r) * (.35 + 1.1 * n) * a, 0);
}

// ---- the picture itself: rays, burnt-out sky, white
struct PO { float4 p : SV_Position; float2 uv : T; nointerpolation float avg : V; };
[RootSignature(RS)] PO vsP(uint id : SV_VertexID) {
    PO o; o.uv = float2((id << 1) & 2, id & 2); o.p = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    float s = 0; for (int y = 0; y < 6; y++) for (int x = 0; x < 8; x++) s += Lum(Sc.SampleLevel(Sm, float2((x + .5) / 8, (y + .5) / 6), 0).rgb); o.avg = max(s / 48, .035); return o;
}
float3 Ramp(float x) { const float3 y = max(x - float3(.06, .12, .20), 0); return 1 - exp(-float3(y.x * 3.4, pow(y.y, 1.7) * 2.1, pow(y.z, 2.6) * 1.35)); }      // black, deep red, orange, cream, white, like something that glows hotter and hotter (straight steps gave hard red and yellow bands)
[RootSignature(RS)] float4 psP(PO i) : SV_Target {
    const float2 asp = float2(Ctr.z, 1); const float3 o = Sc.SampleLevel(Sm, i.uv, 0).rgb; const float2 d = (i.uv - Ctr.xy) * asp; const float r = length(d), m = smoothstep(.42, 1.06, Lum(o) / i.avg); float3 col = o;
    if (B.z > .001) {                                             // light from behind: what was bright burns out, what was dark (the body) stays dark
        const float f = B.w * (.45 + .9 * exp(-r * 1.1)); const float3 k = o * lerp(.40, 1 + f, m) * lerp(1, float3(1.10, 1.0, .78), m); col = lerp(col, k + float3(.95, .74, .34) * .16 * f * m * m, B.z);
    }
    if (B.x > .001) {                                             // the glow round the body
        const float q = r / max(B.y, .002), s = q * q; const float3 l = exp(-s * 5.2) * float3(1.3, 1.22, .95) + exp(-s * 1.9) * G.rgb * float3(.95, .80, .35) + exp(-s * .62) * G.rgb * float3(.78, .38, .08);
        col = 1 - (1 - saturate(col)) * (1 - saturate(l * B.x * lerp(L.z, 1, m)));
    }
    if (D.z > .001) {                                             // the Colossal Titan's explosion as the game itself shows it (player's video, Liberio): everything sinks into crimson, a ball of light stands on the ground. Lengths in its radii
        const float2 nd = float2(i.uv.x * 2 - 1, 1 - i.uv.y * 2); const float3 dir = normalize(Fz.xyz + Rx.xyz * nd.x + Uy.xyz * nd.y), q = (Eye.xyz - K.xyz) / D.x; const float md = -dot(q, dir); const float3 cp = q + dir * md; const float b = md > 0 ? length(cp) : length(q) + 1;
        const bool dn = dir.y < -1e-4; const float tg = dn ? -q.y / dir.y : 1e4; const float2 gp = (q + dir * min(tg, 60)).xz; const float gr = length(gp), far_ = smoothstep(-.36, .12, dir.y);
        const float ts = md - sqrt(max(1 - b * b, 0)), front = md > 0 ? saturate(.5 + (tg - ts) * 9) : 0, o1 = max(b - 1, 0);                 // front: the ball is nearer than the ground
        const float rim = D.y * (1 - D.w) * (1 - D.w) * exp(-max(1 - b, 0) * 9 * smoothstep(0, .3, D.w));                                  // the hot edge goes out with the ball
        const float3 sky = float3(.50, .055, .14) * exp(-o1 * .36) + float3(.06, .006, .018) * (smoothstep(2.66, 2.46, b) + smoothstep(4.20, 3.85, b)), hot = (float3(1.0, .20, .13) * .85 * exp(-o1 * 6.5) + float3(1.0, .55, .22) * .55 * exp(-o1 * 22)) * rim;
        col = lerp(col, col * lerp(lerp(float3(.62, .30, .34), float3(.86, .58, .56), D.w), float3(.40, .14, .19), far_), D.z);
        const float3 lit = (o * 1.5 + .05) * float3(1.0, .34, .30) * exp(-max(gr - 1, 0) * .75) * (1 - far_);
        col = 1 - (1 - saturate(col + lit * D.z * lerp(.35, 1, D.y))) * (1 - saturate(sky * D.z * lerp(.10, 1, max(far_, front * lerp(1, .12, D.w))))) * (1 - saturate(hot * D.z * lerp(.06, 1, front)));
        const float3 vx = normalize(Rx.xyz), vy = normalize(Uy.xyz); const float an = atan2(dot(cp, vy), dot(cp, vx)), n0 = Fbm(float3(cos(an) * 2.3, sin(an) * 2.3, b * 1.9 - Ctr.w * .16) + L.y);
        col *= 1 - .72 * D.z * smoothstep(.50, .62, n0) * smoothstep(1.04, 1.22, b) * smoothstep(2.1, 1.45, b) * saturate(D.y * 2) * max(far_, front);      // torn dark cloud in front of the glow
        if (b < 1.06 && D.y > .001) {
            const float3 sp = q + dir * max(ts, 0); const float n1 = Fbm(sp * float3(2.6, 3.4, 2.6) + float3(0, -Ctr.w * .22, 0) + L.y + 11), n2 = Fbm(sp * 5.3 + float3(0, -Ctr.w * .4, 0) + L.y + 40), e = smoothstep(.74, 1.0, b), hy = max(sp.y, 0);
            float3 dc = lerp(float3(1.0, .98, .84), float3(1.0, .60, .30), e * e); const float pk = (1 - smoothstep(.16, .78, length(float2(b * .72, hy * .95)) + (n1 - .5) * .55));
            dc = lerp(dc, float3(1.0, .20, .46), pk * .92); dc = lerp(dc, float3(1.0, .93, .86), smoothstep(.50, .68, n2) * .55 * pk); dc = lerp(dc, float3(1.0, .72, .50), smoothstep(.52, .70, n1) * .28 * (1 - pk));
            const float left = saturate((n1 * .75 + n2 * .35 + (1 - b) * .25 + .30 - D.w * 1.45) * 3.2), dark = lerp(1, lerp(.10, 1, m), saturate(D.w * 2.4)); const float a = smoothstep(1.035, .94, b) * front * left * D.y * dark;
            col = lerp(col, dc, a); col = 1 - (1 - saturate(col)) * (1 - saturate(float3(.85, .34, .30) * (1 - D.w) * D.w * 2.2 * D.y * front * smoothstep(1.05, .5, b) * lerp(.25, 1, m)));
        }
    }
    if (G.w > .001) { const float4 c = Cl.SampleLevel(Sm, i.uv, 0); col = col * (1 - c.a * G.w) + c.rgb * G.w; }
    if (A.x > .001) {                                             // rays: the bright parts of the picture drawn out from the light; the body throws dark shafts
        const float n = Ign(i.p.xy); float R = 0, W = 0, w = 1;
        for (int j = 0; j < 40; j++) {
            const float2 u = lerp(i.uv, Ctr.xy, (j + n) / 40 * A.z); const float2 e = (u - Ctr.xy) * asp; const float v = smoothstep(.40, 1.0, Lum(Sc.SampleLevel(Sm, u, 0).rgb) / i.avg);
            R += w * (.10 + .90 * v) / (1 + dot(e, e) * 7); W += w; w *= .975;
        }
        const float an = atan2(d.y, d.x), st = N3(float3(cos(an) * 11 + 3, sin(an) * 11 + 5, Ctr.w * 1.7)) * .6 + N3(float3(cos(an) * 37, sin(an) * 37, Ctr.w * 3)) * .4;
        R = R / W * (.50 + 1.05 * st) + exp(-r * r * 9) * .6; col = lerp(col, 1, A.x) * lerp(1, Ramp(R * A.y), saturate(A.x * 1.7));
    }
    col = lerp(col, 1, A.w); return float4(saturate(col), 1);
}

// ---- the mushroom cloud of the Colossal Titan's explosion, walked through in small steps; heights in heights of the Titan
float Smin(float a, float b, float k) { const float h = saturate(.5 + .5 * (b - a) / k); return lerp(b, a, h) - k * h * (1 - h); }
void Shape(float t, out float yc, out float Rc, out float rc) { const float g = 1 - exp(-t * .75); yc = .62 + 1.42 * g + .030 * t; Rc = .16 + .42 * g + .024 * t; rc = .32 + .22 * g + .016 * t; }
float Den(float3 p, float t, out float heat) {
    float yc, Rc, rc; Shape(t, yc, Rc, rc); const float rr = length(p.xz), an = atan2(p.z, p.x);
    const float2 q = float2(rr - Rc, (p.y - yc) * 1.02); float cap = length(q) - rc; cap = Smin(cap, length(float3(p.x, (p.y - yc - .16) * 1.05, p.z)) - Rc * 1.25 - .05, .14);
    const float rs = .235 + .16 * smoothstep(yc - .75, yc - .05, p.y) + .22 * exp(-p.y * 3.5) + .03 * sin(p.y * 9 - t * 2.4); const float stem = max(rr - rs, max(p.y - yc, -p.y));
    const float sk = length(float2(rr - (.35 + .95 * (1 - exp(-t * 1.1)) + .05 * t), (p.y - .07) * 1.3)) - (.10 + .03 * t);
    const float d = Smin(Smin(cap, stem, .16), sk, .10);
    const float ro = -q.x / (length(q) + .06);                       // the cap rolls: up in the middle, out, down at the rim
    const float3 np = float3(cos(an) * rr, p.y - t * .30, sin(an) * rr) * 3.1 + float3(0, ro * .45 - t * .40, 0) * saturate(1 - cap * 4);
    const float n = Fbm(np + L.y), big = N3(np * .62 + L.y + 31) - .5, wear = .030 * max(0, t - 2.5); heat = saturate(-d * 2.6 + n * .55); return saturate((-d + (n - .47) * (.50 + .045 * t) + big * .16 - wear) * (9 - .45 * t));
}
float3 Fire(float h) { return float3(1.25, 1.12, .80) * smoothstep(.62, .95, h) + float3(1.0, .66, .16) * smoothstep(.28, .72, h) + float3(.75, .22, .03) * smoothstep(.02, .42, h); }
[RootSignature(RS)] float4 psN(PO i) : SV_Target {
    const float2 nd = float2(i.uv.x * 2 - 1, 1 - i.uv.y * 2); const float3 dir = normalize(Fz.xyz + Rx.xyz * nd.x + Uy.xyz * nd.y), ro = (Eye.xyz - K.xyz) / K.w; const float t = L.x;
    float3 lo = float3(-2.1, -.05, -2.1), hi = float3(2.1, 3.4, 2.1); const float3 iv = 1 / (dir + sign(dir) * 1e-5 + 1e-9), a = (lo - ro) * iv, b = (hi - ro) * iv, mn = min(a, b), mx = max(a, b); const float t0 = max(max(mn.x, max(mn.y, mn.z)), .02), t1 = min(mx.x, min(mx.y, mx.z));
    if (t1 <= t0) return 0; const int N = 72; const float st = (t1 - t0) / N; float s = t0 + st * Ign(i.p.xy); float3 c = 0; float T = 1; const float cool = exp(-t * .30), age = smoothstep(1.2, 6, t);
    for (int k = 0; k < N && T > .02; k++, s += st) {
        const float3 p = ro + dir * s; float h; float d = Den(p, t, h); if (d < .004) continue;
        d *= lerp(1, lerp(.13, 1, smoothstep(.62, 1.12, p.y)) * lerp(.35, 1, smoothstep(.02, .30, p.y)), smoothstep(.4, 1.5, t));       // round the body it thins out: he is to be seen; on the ground the game's own dust takes over
        float h2; const float up = Den(p + float3(.04, .15, -.05), t, h2); const float sh = saturate(.66 + .55 * (1 - up)) ; float yc, Rc, rc; Shape(t, yc, Rc, rc);
        const float3 smoke = lerp(float3(1.0, .86, .58), float3(.74, .68, .62), age) * sh + float3(.55, .26, .06) * cool * saturate(1.1 - abs(p.y - yc));
        const float3 e = smoke * .62 + Fire(h * (.45 + .75 * cool)) * lerp(1.15, .0, smoothstep(.5, 5.5, t)); const float al = 1 - exp(-d * st * lerp(15, 7, age)); c += T * al * e; T *= 1 - al;
    }
    return float4(c, 1 - T);
}
