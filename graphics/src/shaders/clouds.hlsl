// Ray-marched volumetric clouds and sky. Replaces the pixel shader of the game's sky dome material (MSC_Sky_01).
//  CSBase / CSDetail  build the 3D noise once.
//  CSGrad             the game's painted skies (t0 and the sunrise, sunset and storm layers) with their painted clouds
//                     filtered out: the blue of the sky is in those pictures, not in the colour ramp.
//  CSMarch            marches clouds into a sky map (hemisphere, direction -> texel), one pixel of every 8x8 block in
//                     half of the map per frame, so the cost does not depend on the screen resolution. A map is one moment in time: wind and
//                     eye stand still for its 128 frames. The dome shows the last two finished maps, both moved on to where
//                     their clouds are now, and fades from one to the other, so drift is smooth and nothing smears.
//  main               the sky dome: the game's own gradient (time of day, weather tint) + sun halo + the cloud map.
// CP_Mode 0 = the game's exact maths (tools/oracle_sky.cpp proves it), 1 = ours. World is metres, z up.

cbuffer Globals : register(b0) { float4 G[131]; };   // the game's $Globals: 3-5 layered sky, 6 time, 7 horizon blend, 8 sun colour, 9 sun direction, 12 sun/moon position, 40 eye
cbuffer Clouds : register(b13) {
    float4 cA;   // coverage, density, base height, thickness
    float4 cB;   // size, origin x, y (eye + wind, metres, when this map was begun), detail
    float4 cC;   // sun strength, ambient strength, sun halo, haze
    uint4 cD;    // frame, map size, steps, light steps
    float4 cE;   // weight of the new cycle (1 = drop the old map), fade between the two shown maps, evolution (m), high thin clouds
    float4 cF;   // first row of this frame's part of the map
    float4 cG;   // origin now minus origin of the older (xy) and newer (zw) shown map
};
static const float PI = 3.14159265, RE = 6371000.0;

// hemisphere <-> square (octahedral), reaching about 3.4 degrees below the horizon
static const float DIP = 0.06;
float2 DirToUv(float3 d) { d.z = max(d.z + DIP, 0); d /= abs(d.x) + abs(d.y) + d.z; return float2(d.x + d.y, d.x - d.y) * 0.5 + 0.5; }
float3 UvToDir(float2 uv) { float2 p = uv * 2 - 1; float2 q = float2(p.x + p.y, p.x - p.y) * 0.5; float3 d = float3(q, 1 - abs(q.x) - abs(q.y));
    // d is parallel to (dir + (0,0,DIP)): find the length that makes dir a unit vector
    float a = dot(d, d), b = -DIP * d.z, c = DIP * DIP - 1; float k = (-b + sqrt(b * b - a * c)) / a; return d * k - float3(0, 0, DIP); }

#ifdef CS_NOISE
RWTexture3D<unorm float4> uNoise : register(u0);
uint Hu(uint3 p) { p = p * uint3(1597334673u, 3812015801u, 2798796415u); uint h = p.x ^ p.y ^ p.z; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; return h ^ (h >> 16); }
float3 H3(int3 p, int per) { uint3 q = (uint3)((p % per + per) % per); uint a = Hu(q), b = a * 747796405u + 2891336453u, c = b * 747796405u + 2891336453u; return float3(a >> 8, b >> 8, c >> 8) / 16777216.0; }
float Worley(float3 p, int per) { p *= per; int3 i = (int3)floor(p); float3 f = p - i; float m = 9;
    for (int z = -1; z <= 1; z++) for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) { float3 o = float3(x, y, z); float3 r = o + H3(i + (int3)o, per) - f; m = min(m, dot(r, r)); } return saturate(1 - sqrt(m)); }
float Grad(int3 p, float3 f, int per) { return dot(normalize(H3(p, per) * 2 - 1 + 1e-4), f); }
float Perlin(float3 p, int per) { p *= per; int3 i = (int3)floor(p); float3 f = p - i, u = f * f * f * (f * (f * 6 - 15) + 10); float r = 0;
    for (int z = 0; z <= 1; z++) for (int y = 0; y <= 1; y++) for (int x = 0; x <= 1; x++) { float3 o = float3(x, y, z); float3 w = lerp(1 - u, u, o); r += w.x * w.y * w.z * Grad(i + (int3)o, f - o, per); } return r; }
[numthreads(8, 8, 8)] void main(uint3 id : SV_DispatchThreadID) {
    float3 n; uNoise.GetDimensions(n.x, n.y, n.z); float3 p = (id + 0.5) / n;
#if CS_NOISE == 1
    float pf = 0, a = 1, s = 0; for (int o = 0; o < 4; o++) { pf += a * Perlin(p, 4 << o); s += a; a *= 0.55; } pf = saturate(pf / s * 0.9 + 0.5);
    float w1 = Worley(p, 4), w2 = Worley(p, 8), w3 = Worley(p, 16), w4 = Worley(p, 32);
    float wf = w1 * 0.625 + w2 * 0.25 + w3 * 0.125;
    uNoise[id] = float4(saturate((pf - (wf - 1)) / (2 - wf) * 0.75 + wf * 0.35 - 0.1), wf, w2 * 0.625 + w3 * 0.25 + w4 * 0.125, saturate(pf));
#else
    uNoise[id] = float4(Worley(p, 2) * 0.625 + Worley(p, 4) * 0.25 + Worley(p, 8) * 0.125, 0, 0, 1);
#endif
}
#endif

// Filtered skies: 4 cells of 128x64 on top of each other (day, storm, sunrise, sunset), one texel of wrap at each side
float2 GradUv(float2 uv, int cell) { return float2((frac(uv.x) * 126 + 1) / 128, (cell + clamp(uv.y, 0.5 / 64, 63.5 / 64)) * 0.25); }
#ifdef CS_GRAD
Texture2D tSky[4] : register(t0); SamplerState sWrap : register(s0); RWTexture2D<float4> uGrad : register(u0);
[numthreads(8, 8, 1)] void main(uint3 id : SV_DispatchThreadID) {
    uint cell = cD.x & 3; float2 uv = float2((id.x + 0.5 - 1) / 126, (id.y + 0.5) / 64); float3 s = 0; float w = 0; bool day = cell == 0;
    for (int y = -2; y <= 2; y++) for (int x = -12; x <= 12; x++) {
        float2 o = float2(x * (day ? 0.022 : 0.005), y * (day ? 0.006 : 0.012)); float2 q = float2(uv.x + o.x, clamp(uv.y + o.y, 0.002, 0.998));
        float3 c = cell == 0 ? tSky[0].SampleLevel(sWrap, q, 0).xyz : cell == 1 ? tSky[1].SampleLevel(sWrap, q, 0).xyz : cell == 2 ? tSky[2].SampleLevel(sWrap, q, 0).xyz : tSky[3].SampleLevel(sWrap, q, 0).xyz;
        float k = exp(-(x * x / 80.0 + y * y / 3.0)) * (day ? exp((c.z - c.x) * 9) : 1); s += c * k; w += k; }     // clear sky counts more than painted cloud
    uGrad[uint2(id.x, id.y + cell * 64)] = float4(s / w, 1);
}
#endif

#ifdef CS_MARCH
Texture3D<float4> tBase : register(t0); Texture3D<float4> tDetail : register(t1); Texture2D tLut : register(t2); Texture2D tGrad : register(t3);
SamplerState sWrap : register(s0); SamplerState sClamp : register(s1);
RWTexture2D<float4> uSky : register(u0); RWTexture2D<float> uDist : register(u1);
float Remap(float v, float a, float b) { return saturate((v - a) / max(b - a, 1e-4)); }
float Storm() { return saturate(G[3].w); }
float Alt(float3 p) { return length(p + float3(0, 0, RE)) - RE; }
// 0..1 height inside the layer; density per metre
float Density(float3 p, float h, int fine) {
    float size = cB.x; float3 q = float3(p.xy + h * 400 * float2(0.8, 0.6), p.z);
    float w = tBase.SampleLevel(sWrap, float3(q.xy / (size * 7), 0.37), 0).w;                   // weather: where groups of clouds stand
    float w2 = tBase.SampleLevel(sWrap, float3(q.yx / (size * 2.6), 0.71), 0).w;
    float st = Storm(), cov = saturate(cA.x + st * 0.5 + (w - 0.5) * 1.5 + (w2 - 0.5) * 0.9);
    float top = lerp(0.3, 1, saturate(w * 1.5 - 0.2 + st));                                      // flat small clouds and tall ones
    float shape = saturate(h / 0.05) * saturate((top - h) / (top * 0.75));
    float4 b = tBase.SampleLevel(sWrap, (q + float3(0, 0, cE.z)) / size, 0);
    float d = Remap(b.x * lerp(0.7, 1, shape), 1 - cov * 0.78, 1) * saturate(shape * 1.6);
    if (d <= 0) return 0;
    if (fine > 0) {   // cauliflower: rounded lumps cut out at three scales, the small ones only near the surface
        float3 u = q + float3(0, 0, cE.z * 2) + (b.yzw - 0.5) * size * 0.11;                    // bent by the big shape, so lumps do not repeat
        float a1 = tDetail.SampleLevel(sWrap, u / (size * 0.21), 0).x, a2 = fine > 1 ? tDetail.SampleLevel(sWrap, u.yzx / (size * 0.052), 0).x : 0.45;
        float e = (1 - b.z) * 0.3 + (1 - a1) * 0.45 + (1 - a2) * 0.25; e = saturate((e - 0.33) * 2.1);
        d = Remap(d, e * cB.w * 0.55 * saturate(1.2 - d), 1);
    }
    return saturate(d * 6) * cA.y * lerp(0.7, 1.4, h);
}
float Hg(float c, float g) { float k = 1 + g * g - 2 * g * c; return (1 - g * g) / (4 * PI * k * sqrt(k)); }
float2 Shell(float3 o, float3 d, float r) { float b = d.z * (o.z + RE) + dot(o.xy, d.xy), c = dot(o.xy, o.xy) + (o.z + RE) * (o.z + RE) - r * r, k = b * b - c; if (k < 0) return -1; k = sqrt(k); return float2(-b - k, -b + k); }
[numthreads(8, 8, 1)] void main(uint3 id : SV_DispatchThreadID) {
    uint g = cD.x & 63, f = ((g & 1) << 2 | (g & 4) >> 1 | (g & 16) >> 4) | ((g & 2) << 1 | (g & 8) >> 2 | (g & 32) >> 5) << 3, cyc = cD.x >> 6; uint2 px = uint2(id.x, id.y + (uint)cF.x) * 8 + uint2(f & 7, f >> 3);
    float3 d = UvToDir((px + 0.5) / cD.y), o = float3(G[40].xy, max(G[40].z, 0));
    float3 L = normalize(G[9].xyz + float3(0, 0, 1e-5)); if (dot(G[12].xyz, G[12].xyz) > 0.5) L = normalize(G[12].xyz);
    o = float3(0, 0, o.z);                                                                    // stay near the origin for precision, add the eye to the noise
    float2 a = Shell(o, d, RE + cA.z), b = Shell(o, d, RE + cA.z + cA.w); float t0 = max(a.y, 0), t1 = b.y; if (o.z > cA.z) { t0 = 0; }
    // the sky as the dome shows it, overhead and near the horizon: painted day + ramp, sunrise / sunset, storm
    float hb = G[7].x * G[129].x, ra = saturate(hb), rb = saturate(-hb); float3 sk[2]; { for (int q = 0; q < 2; q++) { float v = q ? 0.12 : 0.8; float3 day = 0, lay = 0, sto = 0;
        for (int k = 0; k < 4; k++) { float2 u = float2(k * 0.25, v); day += tGrad.SampleLevel(sClamp, GradUv(u, 0), 0).xyz * 0.25; sto += tGrad.SampleLevel(sClamp, GradUv(u, 1), 0).xyz * 0.25; lay += (tGrad.SampleLevel(sClamp, GradUv(u, 2), 0).xyz * ra + tGrad.SampleLevel(sClamp, GradUv(u, 3), 0).xyz * rb) * 0.25; }
        day = max(tLut.SampleLevel(sClamp, float2(G[6].y, v), 0).xyz + 2 * (day - 0.5) * G[4].w, 0.02) * G[3].xyz; sk[q] = lerp(lerp(day, lay, (ra + rb) * 0.85), sto, Storm()); } }
    float3 zen = sk[0], hor = sk[1];
    if (t1 <= t0 || t0 > 90000 || d.z < -0.03) { uSky[px] = float4(0, 0, 0, 1); uDist[px] = 30000; return; }
    t1 = min(t1, t0 + 12000);
    float jit = frac(52.9829189 * frac(dot(float2(px), float2(0.06711056, 0.00583715))) + cyc * 0.61803399);
    float cs = dot(d, L); float3 sun = G[8].xyz * cC.x * saturate((L.z + 0.06) * 8);
    float3 amb = (lerp(hor, zen, 0.3) * 0.62 + dot(G[8].xyz, 0.333) * saturate(L.z * 2 + 0.05) * 0.2 * (1 - 0.6 * Storm()) + 0.02) * cC.y;   // blue from above, white from the sunlit sea and the clouds around
    int N = (int)cD.z; float big = clamp((t1 - t0) / N, 40, 230), t = t0 + big * jit, tEnd = 0, T = 1, tw = 0, ts = 0, od = 0; int miss = 99, lit = 0; float3 S = 0;
    // four scattering octaves: light that bounced inside the cloud is dimmer, spreads further and has no direction
    float ph[4]; { float g = 1; for (int i = 0; i < 4; i++) { ph[i] = lerp(Hg(cs, 0.6 * g), Hg(cs, -0.2 * g), 0.5); g *= 0.5; } }
    // long steps through clear air, short ones (about two map texels wide) from just before a cloud until it is left
    [loop] for (int i = 0; i < N * 4 && t < t1 && T > 0.01; i++) {
        float3 p = o + d * t; float h = (Alt(p) - cA.z) / cA.w, fs = clamp(t * 0.007, 10, 90) * lerp(3, 1, T) * (1 + miss * 0.35 * (miss < 9) + i * 0.012); float3 w = float3(p.xy + cB.yz, p.z);
        if (miss > 3 && t > tEnd) { if (h < 0 || h > 1 || Density(w, h, 0) <= 0) { t += big; continue; } tEnd = t; t = max(t - big, t0) + fs * jit; miss = 0; continue; }
        float s = h < 0 || h > 1 ? 0 : Density(w, h, 2); if (s <= 0) { miss++; t += fs; continue; } miss = 0;
        if (!(lit++ & 1)) { od = 0; float lt = 0, ls = 20;
        [loop] for (int k = 0; k < (int)cD.w; k++) { lt += ls; float3 q = p + L * (lt - ls * 0.5); float hq = (Alt(q) - cA.z) / cA.w; if (hq > 1 || hq < 0) break; od += Density(float3(q.xy + cB.yz, q.z), hq, k < 2 ? 2 : k < 4 ? 1 : 0) * ls; ls *= 2.3; } }
        float3 e = 0; float am = 1, ex = 1; for (int j = 0; j < 4; j++) { e += am * ph[j] * exp(-od * ex); am *= 0.72; ex *= 0.25; }
        float open = exp(-s * 25);                                                                 // crevices see less sky
        float3 li = sun * e * PI * (1 - 0.45 * exp(-od * 2 - s * 60)) * 1.25 + amb * lerp(0.62, 1.05, h) * lerp(0.8, 1.15, open);
        float tr = exp(-s * fs); S += T * (1 - tr) * li; tw += T * (1 - tr); ts += T * (1 - tr) * t; T *= tr; t += fs;
    }
    // distant clouds sink into the haze of the horizon
    float dist = tw > 1e-4 ? ts / tw : t0, hz = 1 - exp(-dist / 45000 * cC.w); S = lerp(S, hor * tw, hz); 
    float m = max(S.x, max(S.y, S.z)) / max(tw, 0.02); if (m > 0.6) S *= (0.6 + 0.36 * (1 - exp((0.6 - m) / 0.36))) / m;   // the game's target clips at 1: keep shape in the brightest tops
    // high thin clouds behind: ice drawn out by the wind
    if (cE.w > 0 && T > 0.01 && d.z > 0.02) { float tc = Shell(o, d, RE + 8000).y; float2 c = (o + d * tc).xy + cB.yz; c = float2(c.x * 0.8 + c.y * 0.6, c.y * 0.8 - c.x * 0.6);
        float2 wp = tBase.SampleLevel(sWrap, float3(c / 26000, 0.2), 0).yw - 0.5; c += wp * 5000;
        float fib = tBase.SampleLevel(sWrap, float3(c.x / 30000, c.y / 6500, 0.55), 0).w * 0.55 + tBase.SampleLevel(sWrap, float3(c.x / 9000, c.y / 1700, 0.15), 0).w * 0.3 + tBase.SampleLevel(sWrap, float3(c.x / 3000, c.y / 500, 0.85), 0).w * 0.15;
        float area = tBase.SampleLevel(sWrap, float3(c / 70000, 0.9), 0).w; float a2 = saturate((fib - 0.46) * 3.2) * saturate((area - 0.42) * 5) * 0.55 * cE.w * saturate((d.z - 0.02) / 0.15);
        float3 cc = min(G[8].xyz * cC.x * saturate((L.z + 0.1) * 8) * (0.36 + 0.5 * Hg(cs, 0.7)) + amb * 0.6, 0.95); S += T * a2 * cc; if (tw < 0.02 && a2 > 0) dist = tc; T *= 1 - a2; }
    float edge = saturate((d.z + 0.005) / 0.03); uSky[px] = float4(S * edge, lerp(1, T, edge)); uDist[px] = min(dist, 60000);
}
#endif

#ifdef PS_SKY
Texture2D t0 : register(t0); Texture2D t1 : register(t1); Texture2D t2 : register(t2); Texture2D t3 : register(t3); Texture2D t4 : register(t4); Texture2D t5 : register(t5);
SamplerState s0 : register(s0); SamplerState s1 : register(s1); SamplerState s2 : register(s2); SamplerState s3 : register(s3); SamplerState s4 : register(s4); SamplerState s5 : register(s5);
Texture2D t14 : register(t14); SamplerState s14 : register(s14); Texture2D tPrev : register(t20); Texture2D tCur : register(t21); Texture2D tDistPrev : register(t22); Texture2D tDistCur : register(t23); Texture2D tGrad : register(t24); SamplerState sClouds : register(s13);
struct In { float4 pos : SV_Position; float4 u : TEXCOORD0; float4 p : TEXCOORD1; float4 c : COLOR0;
#if OUT4
    float4 a : TEXCOORD2; float4 b : TEXCOORD3; float4 n : TEXCOORD4; float3 m : TEXCOORD5;
#endif
};
struct Out { float4 o0 : SV_Target0;
#if OUT4
    float4 o1 : SV_Target1; float4 o2 : SV_Target2; float2 o3 : SV_Target3;
#endif
};
float4 Clouds(Texture2D m, Texture2D ds, float3 d, float2 shift) {   // a map as it looks now: every cloud moved by the wind since, at its own distance
    float t = min((cA.z + 0.2 * cA.w) / max(d.z, 0.02), 60000); [unroll] for (int k = 0; k < 2; k++) t = ds.SampleLevel(sClouds, DirToUv(normalize(d * t + float3(shift, 0))), 0).x;
    float2 uv = DirToUv(normalize(d * t + float3(shift, 0))); float e = 0.5 / 3072;                 // four taps take the last grain out of the edges
    return (m.SampleLevel(sClouds, uv + float2(e, e), 0) + m.SampleLevel(sClouds, uv + float2(-e, e), 0) + m.SampleLevel(sClouds, uv + float2(e, -e), 0) + m.SampleLevel(sClouds, uv - e, 0)) * 0.25; }
float3 Gr(float2 uv, int cell) { return tGrad.SampleLevel(sClouds, GradUv(uv, cell), 0).xyz; }
Out main(In i) {
#if DISSOLVE
    if (t14.Sample(s14, (i.pos.xy * G[19].xy + G[19].zw) * 20).w * G[41].x + G[41].y < 0) discard;
#endif
    float2 uv = i.u.xy; float y = uv.y * 32, k = floor(y);
    float3 col = lerp(t1.Sample(s1, float2(G[6].y, k * 0.03125)).xyz, t1.Sample(s1, float2(G[6].y, k * 0.03125 + 0.03125)).xyz, y - k);
    float3 d = i.p.xyz / length(i.p); float sd = saturate(dot(d, G[12].xyz)); float alpha = ALPHA ? i.c.w : 0;
#if CP_Mode == 0
    float2 u2 = float2(uv.x + G[128].x, uv.y); float3 storm = t2.Sample(s2, u2).xyz;
    col += 2 * (t0.Sample(s0, u2).xyz - 0.5) * G[4].w;
    col = col.y + G[5].w * (col - col.y);
    float hb = G[7].x * G[129].x, a = saturate(hb), b = saturate(-hb); float3 tint = col * G[3].xyz;
    float3 lay = t5.Sample(s5, uv).xyz * b + t4.Sample(s4, uv + G[130].xy).xyz * a;
    col = lerp(tint, lay, i.c.x * b + i.c.y * a);
    col = lerp(col, storm, G[3].w);
    col += G[5].xyz * t3.Sample(s3, float2(sd, 0)).x;
#else
    // the high thin cloud layer is a second mesh with the same material and a 1-colour storm texture: ours replaces both
    float2 sz; t2.GetDimensions(sz.x, sz.y); if (sz.x < 64) discard;
    d = normalize(i.p.xyz); sd = saturate(dot(d, G[12].xyz));
    // the game's own maths from here, on the filtered skies
    float2 u2 = float2(uv.x + G[128].x, uv.y); col += 2 * (Gr(u2, 0) - 0.5) * G[4].w; col = col.y + G[5].w * (col - col.y);
    float hb = G[7].x * G[129].x, a = saturate(hb), b = saturate(-hb); float3 tint = col * G[3].xyz, lay = Gr(uv, 3) * b + Gr(uv + G[130].xy, 2) * a;
    col = lerp(tint, lay, i.c.x * b + i.c.y * a);
    col = lerp(col, Gr(u2, 1), G[3].w);
    col += G[5].xyz * t3.Sample(s3, float2(sd, 0)).x * cC.z;
    float4 c = lerp(Clouds(tPrev, tDistPrev, d, cG.xy), Clouds(tCur, tDistCur, d, cG.zw), cE.y);
    col = saturate(col) * c.w + c.xyz + (frac(52.9829189 * frac(dot(i.pos.xy, float2(0.06711056, 0.00583715)))) - 0.5) / 255;   // half a step of dither: no bands in the blue
#endif
    Out o; o.o0 = float4(col + G[123].xyz, alpha);
#if OUT4
    o.o1 = float4(saturate(normalize(i.n.xyz) * 0.5 + 0.5), alpha); o.o2 = float4(col, alpha);
    float2 q = i.pos.xy * G[19].xy + G[19].zw; o.o3 = saturate((q * float2(2, -2) + float2(-1, 1) - i.m.xy / i.m.z) * 4 + 0.498);
#endif
    return o;
}
#endif
