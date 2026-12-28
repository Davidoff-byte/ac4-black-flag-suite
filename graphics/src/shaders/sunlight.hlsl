// Sunlight rework: replaces the two passes that light everything solid under the sun.
//  PASS_A  "lighting start" (32 game shaders): rgb = ambient * SSAO, a = how much sun reaches the pixel (shadows).
//  PASS_C  torches, lamps and spotlights (10 game shaders), drawn once per light into the light accumulation.
//  PASS_B  "deferred sun"   (13 game shaders): sun BRDF * shadow + albedo * ambient + baked lightmaps.
// SL_Mode 0 = the game's own maths, transcribed from its bytecode (tools/oracle_sunlight.cpp proves it).
// SL_Mode 1 = ours. Variant defines (HAS_*) mirror the game's permutations; names are the game's.
cbuffer Globals : register(b0) { float4 G[160]; }
cbuffer Shadows : register(b1) { float4 S[20]; }

SamplerState sDepth : register(s2); SamplerState sPoint : register(s3); SamplerState sLinear : register(s4);
SamplerState sCloud : register(s6);
struct In { float4 pos : SV_Position; float4 uv : TEXCOORD0; float3 ray : TEXCOORD1; float3 eye : TEXCOORD2; };

float LinZ(float d) { return G[20].w / (d + G[20].z); }

#ifdef PASS_A
Texture2D tNormal : register(t1); Texture2D tDepth : register(t2); Texture2D tSSAO : register(t3);
Texture2D tWAO : register(t4); Texture2D tCloud : register(t6); Texture2D tPart : register(t7);
Texture2D tSHr : register(t8); Texture2D tSHg : register(t9); Texture2D tSHb : register(t10);
TextureCube tSHw : register(t11); Texture2D tGround : register(t12); TextureCube tAmb : register(t13);
Texture2D tShadow : register(t15);
SamplerState sPart : register(s7); SamplerState sSHw : register(s11); SamplerState sAmb : register(s13);
#if HAS_MASK
SamplerState sMask : register(s15);
#else
SamplerComparisonState sCmp : register(s15);
#endif

// ---- shadow cascades (atlas laid out along x), selection copied from the game ----
struct Casc { float3 p; float off; float3 scale; bool ok; };
Casc GetCasc(int i, float3 lp) {
    Casc c; float4 o, s; float lim;
    if (i == 0)      { o = S[4]; s = S[6];  lim = S[14].x; }
    else if (i == 1) { o = S[3]; s = S[5];  lim = S[14].y; }
    else if (i == 2) { o = S[7]; s = S[8];  lim = S[14].z; }
    else             { o = S[9]; s = S[10]; lim = S[14].w; }
    c.p = lp * s.xyz + o.xyz; c.off = o.w; c.scale = s.xyz;
    c.ok = abs(c.p.x) < lim && abs(c.p.y) < lim;
    return c;
}
#if !HAS_MASK
static const float GA = 2.39996323;
// Contact-hardening filter: penumbra width follows the distance between the blocker and the receiver, in metres.
float Pcss(Casc c, float zGradLen, float2 uGradLen, float zSign) {
    float2 texel = S[2].xy;
    float2 uv = float2((c.p.x + 0.5) * S[6].w + c.off, c.p.y + 0.5);
    float ref = c.p.z + 0.5;
    float2 uvPerM = uGradLen * abs(c.scale.xy) * float2(S[6].w, 1);     // atlas uv per metre
    float zPerM = max(zGradLen * abs(c.scale.z), 1e-9);                  // shadow depth per metre
    // atlas tile of this cascade: taps must not leak into the neighbouring cascade
    float2 lo = float2(c.off, 0) + texel, hi = float2(c.off + S[6].w, 1) - texel;
    float2 tanSun = SL_SunSize * 0.0174533;                               // metres of blur per metre of blocker distance
    float2 search = clamp(uvPerM * tanSun * SL_BlockerRange, texel * 2, texel * 10);
    float sum = 0, n = 0;
    [loop] for (int i = 0; i < 16; i++) {
        float r = sqrt((i + 0.5) / 16), a = i * GA; float2 d; sincos(a, d.y, d.x);
        float z = tShadow.SampleLevel(sPoint, clamp(uv + d * r * search, lo, hi), 0).x;
        float gap = (ref - z) * zSign;                                    // > 0: z is nearer to the sun than we are
        if (gap > zPerM * 0.02) { sum += gap; n += 1; }
    }
    if (n < 0.5) return tShadow.SampleCmpLevelZero(sCmp, clamp(uv, lo, hi), ref).x;
    float dist = sum / n / zPerM;
    float2 rad = clamp(uvPerM * tanSun * dist * 0.5, texel * SL_MinBlur, texel * SL_MaxBlur);
    float s = 0;
    [loop] for (int k = 0; k < 32; k++) {
        float r = sqrt((k + 0.5) / 32), a = k * GA; float2 d; sincos(a, d.y, d.x);
        s += tShadow.SampleCmpLevelZero(sCmp, clamp(uv + d * r * rad, lo, hi), ref).x;
    }
    return s / 32;
}
#ifndef BIAS_T
#define BIAS_T 1.0
#endif
float SunShadow(float3 P, float3 N, float3 L) {
    // step off the surface along its normal so a small filter does not self-shadow
    float slope = 1 - saturate(dot(N, L));
    float3 Q = P;
    float3 lp = float3(dot(float4(Q, 1), S[16]), dot(float4(Q, 1), S[17]), dot(float4(Q, 1), S[18]));
    Casc c[4]; int cur = 0, nxt = 0; [unroll] for (int i = 0; i < 4; i++) c[i] = GetCasc(i, lp);
    if (c[1].ok) { cur = 1; nxt = 0; } if (c[2].ok) { cur = 2; nxt = 1; } if (c[3].ok) { cur = 3; nxt = 2; }
    float zLen = length(S[18].xyz); float2 uLen = float2(length(S[16].xyz), length(S[17].xyz));
    // The step is about a texel and never more than NormalBias: a fixed 2 cm climbs through a hood or a hat brim.
    float3 nl = float3(dot(N, S[16].xyz), dot(N, S[17].xyz), dot(N, S[18].xyz)) * (0.4 + slope);
    [unroll] for (int m = 0; m < 4; m++) {
        float texM = S[2].y / max(uLen.y * abs(c[m].scale.y), 1e-9);      // metres per shadow-map texel in this cascade
        c[m].p += nl * min(SL_NormalBias, texM * BIAS_T + 0.001) * c[m].scale;
    }
    float zs = dot(S[18].xyz, L) * c[cur].scale.z < 0 ? 1 : -1;
    float s = Pcss(c[cur], zLen, uLen, zs);
    float lim = cur == 1 ? S[14].y : cur == 2 ? S[14].z : S[14].w;
    float2 e = saturate(1 - 10 * (lim - abs(c[cur].p.xy)));
    float f = max(e.x, e.y);
    if (cur > 0 && c[nxt].ok && f > 0) s = lerp(s, Pcss(c[nxt], zLen, uLen, zs), f);
    return s;
}
#endif

// Short ray march through the depth buffer toward the sun: grounds feet, props, trim and stones that the
// shadow map is too coarse to resolve. World -> pixel comes from the interpolated view ray's own derivatives.
float ContactShadow(float3 P, float3 N, float3 L, float3 ray, float3 eye, float2 uv, float z, float3 rx, float3 ry) {
    if (SL_Contact <= 0 || z > SL_ContactRange) return 1;
    float3 n = cross(rx, ry), a = cross(ry, n), b = cross(rx, n);
    float rn = dot(ray, n), ra = dot(rx, a), rb = dot(ry, b);
    float2 px = abs(ddx(uv)) + abs(ddy(uv));
    float len = SL_ContactLength * (1 + z * 0.02);
    float3 o = P + N * (0.004 + z * 0.0012);
    const int STEPS = 20; float occ = 0;
    [loop] for (int i = 0; i < STEPS; i++) {
        float t = (i + 0.5) / STEPS;
        float3 q = o + L * len * t - eye;
        float k = dot(q, n) / rn; if (k <= 0) break;
        float3 dr = q / k - ray;
        float2 suv = uv + float2(dot(dr, a) / ra, dot(dr, b) / rb) * px;
        if (any(suv < 0) || any(suv > G[18].zw + G[18].xy)) break;
        float sz = LinZ(tDepth.SampleLevel(sPoint, suv, 0).x);
        float gap = k - sz;                                                // > 0: something is in front of the ray
        // soft at both ends of the thickness window: thin things would otherwise leave comb patterns
        float eps = 0.003 + z * 0.0008, th = SL_ContactThickness * (0.5 + z * 0.05);
        occ = max(occ, saturate((gap - eps) / (eps * 2)) * saturate((th - gap) / (th * 0.5)) * saturate((1 - t) * 1.6));
    }
    float fade = saturate((SL_ContactRange - z) / (SL_ContactRange * 0.3));
    return 1 - occ * SL_Contact * fade;
}

float4 main(In i) : SV_Target {
    float2 uv = i.uv.xy / i.uv.w * G[18].xy + G[18].zw;
    float z = LinZ(tDepth.SampleLevel(sDepth, uv, 0).x);
    float3 P = i.ray * z + i.eye;
    float3 rx = ddx(i.ray), ry = ddy(i.ray);
    float3 N = (tNormal.Sample(sPoint, uv).xyz - 0.5) * 2;
    float ssao = tSSAO.Sample(sLinear, uv).x;
    float ao = 1;
#if HAS_WAO
    if (S[15].y != 0) {
        float3 q = N * G[144].xxy + P;
        float h = tWAO.SampleLevel(sLinear, q.xy * G[158].zw + G[158].xy, 0).x;
        ao = saturate((q.z + G[145].x - (h * G[145].z + G[145].w)) / G[145].x);
        ao = max(ao * ao, G[145].y);
    }
#endif
    float3 cube = tAmb.SampleLevel(sAmb, N, 0).xyz;
#if SL_Mode != 0
    ao = pow(ao, SL_BakedAO);
#endif
    float3 amb = ao * cube;
#if HAS_IRR
    if (S[15].z != 0) {
        float2 g = (P.xy + G[143].xy) * G[143].zw;
        float k = saturate(P.z * G[130].z + (G[130].x * tGround.Sample(sLinear, g).x + G[130].y));
        float4 r = (tSHr.Sample(sLinear, g) - G[129].x) * k + G[129].x;
        float4 gg = (tSHg.Sample(sLinear, g) - G[129].y) * k + G[129].y;
        float4 b = (tSHb.Sample(sLinear, g) - G[129].z) * k + G[129].z;
        float4 w = tSHw.SampleLevel(sSHw, N, 0);
        amb += float3(dot(w, r), dot(w, gg), dot(w, b)) * (SL_Mode == 0 ? 1 : SL_BakedSky);
    }
#endif
    float3 V = P - G[40].xyz;
    float distFade = saturate(dot(V, V) * S[13].x + S[13].y);
    float s = 1;
#if SL_Mode == 0
#if HAS_MASK
    s = saturate(tShadow.SampleLevel(sMask, uv, 0).x + distFade);
#else
    s = 1;
#endif
#else
    // The light's axis is the depth axis of the shadow projection; the sun/moon is always the upward end of it.
    float3 L = normalize(S[18].xyz); L *= L.z < 0 ? -1 : 1;
    float3 Nn = N / max(length(N), 1e-4);
#if HAS_MASK
    s = tShadow.SampleLevel(sMask, uv, 0).x;
#else
    s = distFade < 1 ? SunShadow(P, Nn, L) : 1;
#endif
    s = saturate(s + distFade);
    if (s > 0 && dot(Nn, L) > 0) s = min(s, ContactShadow(P, Nn, L, i.ray, i.eye, uv, z, rx, ry));
    ssao = pow(saturate(ssao), SL_AOPower);
#endif
#if HAS_CLOUD
    s *= saturate(saturate(tCloud.SampleLevel(sCloud, P.xy * S[0].xy + S[0].zw, 0).x - S[1].y) + S[1].x);
#endif
#if HAS_PART
    s = min(s, tPart.SampleLevel(sPart, uv, 0).x);
#endif
    return float4(amb * ssao, s);
}
#endif

#ifdef PASS_B
Texture2D tAlbedo : register(t0); Texture2D tNormal : register(t1); Texture2D tDepth : register(t2);
Texture2D tAcc : register(t3); TextureCube tRefl : register(t5); Texture2D tCloud : register(t6);
Texture2D tLmI : register(t7); Texture2D tLmD : register(t12); Texture2D tAmb : register(t13);
SamplerState sRefl : register(s5); SamplerState sLmI : register(s7); SamplerState sLmD : register(s12); SamplerState sAmb : register(s13);

float GamePow(float gloss) { return exp2(gloss * 8.479969); }
float GameSpec(float3 N, float3 H, float p) { return exp2(log2(saturate(dot(N, H))) * p) * ((p * 2 - 2) * 0.125) * 0.06; }
#if SL_Mode != 0
// GGX + Schlick Fresnel + height-correlated Smith, scaled by pi to match the game's light units.
float Ggx(float3 N, float3 V, float3 L, float p) {
    float3 H = normalize(V + L); float nl = saturate(dot(N, L)), nv = saturate(dot(N, V)) + 1e-3, nh = saturate(dot(N, H)), lh = saturate(dot(L, H));
    float a2 = 2 / (p + 2); a2 = max(a2, 0.002);
    float d = nh * nh * (a2 - 1) + 1; float D = a2 / (d * d);
    float vis = 0.5 / (nl * sqrt(nv * nv * (1 - a2) + a2) + nv * sqrt(nl * nl * (1 - a2) + a2) + 1e-4);
    float F = 0.04 + 0.96 * pow(1 - lh, 5);
    return D * vis * F * SL_Specular;
}
#endif

#if HAS_DEPTH && HAS_AMB
// One real bounce of sunlight. The G-buffer is a list of small lit surfaces: each one in view sends
// albedo * sun * shadow * N.L to this pixel through the disc-to-disc form factor. Light from surfaces that are
// off screen or hidden is missing, and nothing blocks the light on its way.
float3 Bounce(float3 P, float3 N, float3 L, float3 sun, float3 ray, float3 eye, float2 uv, float z, float2 pix) {
    float3 rx = ddx(ray), ry = ddy(ray); float2 ux = ddx(uv), uy = ddy(uv);
    if (SL_Bounce + SL_TorchBounce <= 0 || z > SL_BounceRange) return 0;
    float3 ru = rx / ux.x, rv = ry / uy.y;                                  // view ray per unit of uv
    float jac = abs(dot(ray, cross(ru, rv)));
    float2 perUv = float2(length(ru), length(rv));
    float2 rad = min(SL_BounceRadius * (1 + z * 0.03) / z, perUv.y * 1.0) / perUv;
    // The four pixels of a 2x2 block take every fourth tap of one shared spiral; main() averages the block.
    float2 blk = floor(pix * 0.5), in2 = floor(pix) - blk * 2; float k4 = in2.x + in2.y * 2;
    float rot = frac(52.9829189 * frac(dot(blk, float2(0.06711056, 0.00583715))));
    const int N_TAPS = max((int)SL_BounceTaps, 4); float cap = 0.3 * max(24.0 / N_TAPS, 1); float3 sum = 0;   // same total cap at any count
    [loop] for (int i = 0; i < N_TAPS; i++) {
        float j = i * 4 + k4, t = (j + frac(rot + 0.5)) / (N_TAPS * 4), a = j * 2.39996323 + rot * 6.2831853; float2 d; sincos(a, d.y, d.x);
        float2 q = uv + d * rad * (t * sqrt(t));                             // denser near the pixel
        if (any(q < G[18].zw) || any(q > G[18].zw + G[18].xy)) continue;
        float vis = tAmb.SampleLevel(sPoint, q, 0).w; float3 src = 0;
#if ADD_ACC
        src = tAcc.SampleLevel(sPoint, q, 0).xyz * SL_TorchBounce;           // what torches, lamps and glowing things already put there
#endif
        bool glow = dot(src, 1) > 0.003; if (vis < 0.01 && !glow) continue;
        float3 Nq = normalize(tNormal.SampleLevel(sPoint, q, 0).xyz * 2 - 1);
        float lq = saturate(dot(Nq, L)) * vis; if (lq <= 0 && !glow) continue;   // no light on it: nothing to give
        float zq = LinZ(tDepth.SampleLevel(sDepth, q, 0).x);
        float3 rq = ray + ru * (q.x - uv.x) + rv * (q.y - uv.y);
        float3 D = rq * zq + eye - P; float d2 = dot(D, D); float3 w = D * rsqrt(max(d2, 1e-8));
        float cr = saturate(dot(N, w)), cs = saturate(-dot(Nq, w));
        float uvArea = 6.2831853 * 1.5 * rad.x * rad.y * t * t / N_TAPS;     // screen area this tap stands for
        float area = uvArea * zq * zq * jac / max(abs(dot(Nq, rq)), 0.08);   // the same patch in square metres
        float ff = min(cr * cs * area / (3.14159265 * d2 + area * 0.3 * min(N_TAPS / 24.0, 1) + 1e-6), cap);     // 1e-6: a tap can land on this very pixel; the cap stops single bright dots
        if (ff > 0) sum += (tAlbedo.SampleLevel(sPoint, q, 0).xyz * lq * sun * SL_Bounce + src) * ff;
    }
    return sum * (saturate((SL_BounceRange - z) / (SL_BounceRange * 0.3)));
}
#endif

#if SL_Mode != 0 && HAS_LMD
float BakedShadow(float3 P, float3 N, float3 toLamp, float3 ray, float3 eye, float2 uv, float z, float2 pix, bool on) {
    float3 rx = ddx(ray), ry = ddy(ray); float2 ux = ddx(uv), uy = ddy(uv);
    float d = length(toLamp), len = min(d - 0.35, SL_TorchShadowLength); if (!on || SL_BakedShadow <= 0 || len <= 0.02) return 1;
    float3 n = cross(rx, ry), a = cross(ry, n), b = cross(rx, n); float rn = dot(ray, n), ra = dot(rx, a), rb = dot(ry, b);
    float3 o = P + N * (0.01 + z * 0.002) - eye, dir = toLamp / d * len;
    float j = frac(52.9829189 * frac(dot(pix, float2(0.06711056, 0.00583715)))); const int STEPS = 20; float occ = 0;
    [loop] for (int i = 0; i < STEPS; i++) {
        float t = (i + j) / STEPS; t *= t; float3 q = o + dir * t; float k = dot(q, n) / rn; if (k < 0.05) break;
        float3 dr = q / k - ray; float2 suv = uv + ux * (dot(dr, a) / ra) + uy * (dot(dr, b) / rb);
        if (any(suv < G[18].zw) || any(suv > G[18].zw + G[18].xy)) break;
        float gap = k - LinZ(tDepth.SampleLevel(sPoint, suv, 0).x);
        float eps = 0.004 + z * 0.002 + len * t * 0.02, th = 0.35 + z * 0.02;
        occ = max(occ, saturate((gap - eps) / eps) * saturate((th - gap) / (th * 0.4)));
    }
    return 1 - occ * SL_BakedShadow;
}
#endif

float4 main(In i) : SV_Target {
    float2 uv = i.uv.xy / i.uv.w * G[18].xy + G[18].zw;
    float4 nt = tNormal.Sample(sPoint, uv);
    float3 Nr = nt.xyz * 2 - 1; float3 N = normalize(Nr); float trans = nt.w * 2;
    float4 alb = tAlbedo.Sample(sPoint, uv); float4 acc = tAcc.Sample(sPoint, uv);
    
#if HAS_SUN
    float3 L = G[130].xyz, sun = G[131].xyz;
#else
    float3 L = float3(0, 0, 1), sun = 0;
#endif
    float gloss = acc.w;
#if HAS_DEPTH
    float z = LinZ(tDepth.SampleLevel(sDepth, uv, 0).x);
#if HAS_SUN
    float3 ray = i.ray, eye = i.eye;
#else
    // indoors the game skips the sun and rebuilds the position from the view matrix
    float3 pv = float3((i.uv.xy / i.uv.w + G[21].xy) * G[20].xy, 1), eye = float3(G[22].w, G[23].w, G[24].w);
    float3 ray = float3(dot(pv, G[22].xyz), dot(pv, G[23].xyz), dot(pv, G[24].xyz));
#endif
#if HAS_SUN
    float3 P = ray * z + eye;
#else
    float4 pz = float4(pv.xy * z, z, 1); float3 P = float3(dot(pz, G[22]), dot(pz, G[23]), dot(pz, G[24]));
#endif
    float3 E = G[40].xyz - P; float ed = length(E); float3 V = E / ed;
#endif
    float3 base = alb.xyz;
#if HAS_REFL
    // rain: puddles darken the surface, raise gloss and add the sky reflection
    float k = -P.z * saturate(dot(V, N)) + G[143].w;
    float a = max(saturate(dot(k.xx, alb.ww)), alb.w) * 2 - 1;
    float wet = saturate(a + G[143].z) * saturate(N.z * 0.5 + a + 0.5);
    float t = (1 - gloss) * wet;
    gloss = saturate(gloss * t * 1.5 + gloss);
    float3 R = 2 * dot(V, N) * N - V;
    base = base * (1 - t * 0.5) + 2 * tRefl.SampleLevel(sRefl, normalize(R.xzy), (1 - gloss) * 6).xyz - 1;
#endif
    float ndl = dot(L, Nr);
    float wrap = max(trans * (0.3 - ndl), 0) + saturate(ndl);              // trans > 0: leaves and cloth let light through
    float p = GamePow(gloss);
    float3 diff = base * sun, amb = 0; float spec = 0, sh = 1;
#if HAS_AMB
    float4 at = tAmb.Sample(sAmb, uv); amb = saturate(base * at.xyz); sh = at.w;
#endif
#if HAS_SUNLM
    // roofed places: the baked map says how much sun gets in from above
    {   float4 d = tLmI.SampleLevel(sLmI, (N.xy * G[156].x + P.xy) * G[158].zw + G[158].xy, 0);
        float zz = abs(d.w * G[155].x + G[155].y - P.z + N.z * G[156].y) * G[155].z, up = saturate(N.z);
        sh *= max(1 - zz * zz, 0) * G[157].w * d.x * up * up; }
#endif
#if SL_Mode == 0
#if HAS_DEPTH
    spec = GameSpec(N, normalize(V + L), p) * saturate(ndl);
#endif
    float3 o = diff * sh * wrap + amb + spec * sun * sh;
#else
    float3 Ln = normalize(L);
#if HAS_DEPTH
    spec = Ggx(N, V, Ln, p) * saturate(ndl);
#endif
    float3 key = (diff * wrap + spec * sun) * sh * SL_SunIntensity;
    // Fill: skylight is cooler than the sun and falls away in the shade, so shadows keep colour but gain weight.
    float3 fill = amb * SL_Ambient * lerp(float3(1, 1, 1), float3(0.97, 0.995, 1.035), SL_CoolFill * (HAS_SUN ? 1 - sh * saturate(ndl) : 0.5));
    float3 o = key + fill;
#if HAS_DEPTH && HAS_AMB
    float3 bn = Bounce(P, N, Ln, HAS_SUNLM ? 0 : sun * SL_SunIntensity, ray, eye, uv, z, i.pos.xy);
    // average the 2x2 pixel block (each has its own tap rotation) unless it straddles an edge
    float3 dN = abs(ddx_fine(N)) + abs(ddy_fine(N)); float dP = abs(dot(ddx_fine(P), N)) + abs(dot(ddy_fine(P), N));
    float2 odd = frac(floor(i.pos.xy) * 0.5) * 4 - 1;                       // -1 on even pixels, +1 on odd ones
    bool same = dot(dN, 1) < 0.2 && dP < 0.02 * (1 + z * 0.1);
    float3 bx = bn - 0.5 * odd.x * ddx_fine(bn), by = bx - 0.5 * odd.y * ddy_fine(bx);
    o += base * (same ? max(by, 0) : bn);
#endif
#endif
#if HAS_DEPTH && (HAS_LMD || HAS_LMI)
    float3 lm = 0;
#if HAS_LMD
    {   float4 d = tLmD.SampleLevel(sLmD, P.xy * G[158].zw + G[158].xy, 0);
        float3 Ld = float3((d.xy * 2 - 1) * G[155].w, d.z * G[155].x + G[155].y - P.z);
        float zz = Ld.z; Ld = normalize(Ld);
        float f = saturate((1 - (zz * G[155].z) * (zz * G[155].z)) * d.w);
        float3 c = f * G[157].xyz; float nl = saturate(dot(N, Ld));
#if SL_Mode == 0
        lm += c * nl * base + c * (GameSpec(N, normalize(V + Ld), p) * nl);
#else
        // The map stores where the baked lamp is, so it can cast live shadows and glints like a real one.
        c *= SL_BakedLight * lerp(1, float3(1.12, 0.99, 0.76), SL_TorchWarmth * saturate((c.r - c.b) / max(c.r, 1e-4) * 2));
        float bs = 1; float3 full = float3((d.xy * 2 - 1) * G[155].w, zz);
        float2 odd = frac(floor(i.pos.xy) * 0.5) * 4 - 1; float dP = abs(dot(ddx_fine(P), N)) + abs(dot(ddy_fine(P), N));
        bs = BakedShadow(P, N, full, ray, eye, uv, z, i.pos.xy, dot(c, 1) * nl > 1e-4);
        float bx = bs - 0.5 * odd.x * ddx_fine(bs), by = bx - 0.5 * odd.y * ddy_fine(bx); if (dP < 0.02 * (1 + z * 0.1)) bs = saturate(by);
        lm += c * nl * bs * (base + Ggx(N, V, Ld, p) * SL_TorchSpecular / max(SL_Specular, 0.01));
#endif
    }
#endif
#if HAS_LMI
    {   float4 d = tLmI.SampleLevel(sLmI, (N.xy * G[156].x + P.xy) * G[158].zw + G[158].xy, 0);
        float zz = abs(d.w * G[155].x + G[155].y - P.z + N.z * G[156].y) * G[155].z;
        float form = 1;
#if SL_Mode != 0
        // The baked glow is flat: the same from every side. Lean it toward the side where the map gets brighter.
        float2 sz; tLmI.GetDimensions(sz.x, sz.y); float2 luv = (N.xy * G[156].x + P.xy) * G[158].zw + G[158].xy, st = 1.5 / sz;
        float x1 = dot(tLmI.SampleLevel(sLmI, luv + float2(st.x, 0), 0).xyz, 1), x0 = dot(tLmI.SampleLevel(sLmI, luv - float2(st.x, 0), 0).xyz, 1);
        float y1 = dot(tLmI.SampleLevel(sLmI, luv + float2(0, st.y), 0).xyz, 1), y0 = dot(tLmI.SampleLevel(sLmI, luv - float2(0, st.y), 0).xyz, 1);
        float2 g = float2(x1 - x0, y1 - y0) / (x1 + x0 + y1 + y0 + 1e-3) * 4 * sign(G[158].zw);
        form = 1 + clamp(dot(N.xy, g) * SL_BakedShape, -0.6, 0.6); form *= SL_BakedGlow;
#endif
        lm += max(1 - zz * zz, 0) * G[157].w * d.xyz * base * form;
    }
#endif
    o += lm;
#endif
#if HAS_CLOUD
    // caustics/weather glow the game adds on upward faces near the camera
    {   float c = saturate(saturate(tCloud.SampleLevel(sCloud, P.xy * S[0].xy + S[0].zw, 0).x - S[1].y) + S[1].x);
        float u = saturate(N.z); o += c * G[142].xyz * (u * u) * (1 - saturate(ed * G[142].w)) * sh; }
#endif
#if ADD_ACC
    o += acc.xyz;
#endif
#if SL_Mode != 0
    // The game's light buffer is 8-bit and cuts off at 1. Warm sunlight loses its red there first and turns cold,
    // so bright values are eased toward 1 with their colour kept.
    float top = max(o.x, max(o.y, o.z)); if (top > 0.85) o *= (0.85 + 0.15 * (1 - exp(-(top - 0.85) / 0.15))) / top;
#endif
    return float4(o, HAS_REFL ? gloss : acc.w);
}
#endif

#ifdef PASS_C
Texture2D tAlbedo : register(t0); Texture2D tNormal : register(t1); Texture2D tDepth : register(t2); Texture2D tAcc : register(t3);
Texture2D tCookie : register(t9); Texture2D tPShadow : register(t11); Texture2D tNoise : register(t14);
SamplerState sCookie : register(s9); SamplerState sPShadow : register(s11); SamplerState sNoise : register(s14);
#if LIGHT_SPOT
static const float4 LPos = G[132], LCol = G[133];                             // xyz + radius squared; colour + falloff scale
#else
static const float4 LPos = G[128], LCol = G[129];
#endif

#if HAS_PSHADOW
float ProjShadow(float2 q, float ref, float2 pix) {                          // the game's 16-tap rotated disc
    static const float4 K[8] = { {0.541755, -0.286857, -1.351325, -1.481807}, {1.044665, -0.378277, 0.085285, -0.567544}, {0.423478, 1.544053, 0.990938, -1.166829},
        {1.927134, 1.555011, -0.038785, 0.957045}, {-1.772642, -0.915326, -0.035067, 0.835350}, {-1.392839, -0.166904, -0.903295, 0.204590},
        {0.912372, -0.041926, 1.637838, 1.650586}, {-0.977075, -1.745379, 1.710768, 0.945010} };
    float2 uv = float2(q.x / trunc(S[2].w / S[2].z) + G[140].x, 1 - q.y) + S[2].zw * 0.5;
    float2 n = (tNoise.Sample(sNoise, pix / 64).yx - 0.5) * S[11].x; float s = 0;
    [loop] for (int i = 0; i < 8; i++) {
        float2 x = n.y * K[i].zw - n.x * K[i].xy, y = n.y * K[i].xy + n.x * K[i].zw;
        s += tPShadow.SampleLevel(sPShadow, uv + float2(x.x, y.x) * S[2].zw, 0).x < ref ? 0 : 1;
        s += tPShadow.SampleLevel(sPShadow, uv + float2(x.y, y.y) * S[2].zw, 0).x < ref ? 0 : 1;
    }
    return s / 16;
}
#endif

#if SL_Mode != 0
float Ggx(float3 N, float3 V, float3 L, float p) {
    float3 H = normalize(V + L); float nl = saturate(dot(N, L)), nv = saturate(dot(N, V)) + 1e-3, nh = saturate(dot(N, H)), lh = saturate(dot(L, H));
    float a2 = max(2 / (p + 2), 0.004); float d = nh * nh * (a2 - 1) + 1;
    float vis = 0.5 / (nl * sqrt(nv * nv * (1 - a2) + a2) + nv * sqrt(nl * nl * (1 - a2) + a2) + 1e-4);
    return a2 / (d * d) * vis * (0.04 + 0.96 * pow(1 - lh, 5));
}
// The game gives torches no shadows at all. This walks from the surface toward the flame through the depth buffer.
float TorchShadow(float3 P, float3 N, float3 Lp, float d, float z, float2 pix) {
    if (SL_TorchShadow <= 0) return 1;
    float3x3 M = float3x3(G[22].xyz, G[23].xyz, G[24].xyz); float3 T = float3(G[22].w, G[23].w, G[24].w);
    float len = min(d - 0.35, SL_TorchShadowLength); if (len <= 0.02) return 1;   // the last bit is the torch itself
    float3 a = mul(P + N * (0.01 + z * 0.002) - T, M), b = mul((Lp - P) / d * len, M);   // view space, z = depth
    float j = frac(52.9829189 * frac(dot(pix, float2(0.06711056, 0.00583715)))); const int STEPS = 20; float occ = 0;
    [loop] for (int i = 0; i < STEPS; i++) {
        float t = (i + j) / STEPS; t *= t; float3 v = a + b * t; if (v.z < 0.05) break;   // finer steps near the surface
        float2 uv = v.xy / v.z / G[20].xy - G[21].xy; if (any(uv < 0) || any(uv > 1)) break;
        float gap = v.z - LinZ(tDepth.SampleLevel(sPoint, uv * G[18].xy + G[18].zw, 0).x);
        float eps = 0.004 + z * 0.002 + len * t * 0.02, th = 0.35 + z * 0.02;
        occ = max(occ, saturate((gap - eps) / eps) * saturate((th - gap) / (th * 0.4)));
    }
    return 1 - occ * SL_TorchShadow;
}
#endif

float4 main(In i) : SV_Target {
    float2 t = i.uv.xy / i.uv.w, uv = t * G[18].xy + G[18].zw;
    float z = LinZ(tDepth.SampleLevel(sDepth, uv, 0).x);
    float4 pv = float4((t + G[21].xy) * G[20].xy * z, z, 1);
    float3 P = float3(dot(pv, G[22]), dot(pv, G[23]), dot(pv, G[24]));
    float3 D = LPos.xyz - P; float d2 = dot(D, D); float3 L = D * rsqrt(d2);
    float att = saturate((LPos.w - d2) * LCol.w);
#if LIGHT_SPOT
    att *= saturate((G[135].x - dot(L, G[134].xyz)) * G[135].y);
#endif
    if (att - 0.001 < 0) discard;
    float4 nt = tNormal.Sample(sPoint, uv); float3 Nr = nt.xyz * 2 - 1; float trans = nt.w * 2; float3 N = normalize(Nr);
    float3 base = tAlbedo.Sample(sPoint, uv).xyz; float gloss = tAcc.Sample(sPoint, uv).w;
    float3 tint = 1;
#if HAS_COOKIE || HAS_PSHADOW
    {   float3 Q = P + (HAS_SPEC ? N : Nr) * G[140].y;
        float4 lp = Q.x * G[136] + Q.y * G[137] + Q.z * G[138] + G[139]; float3 q = saturate(lp.xyz / lp.w);
#if HAS_COOKIE
        tint = tCookie.SampleLevel(sCookie, q.xy, 0).xyz;
#endif
#if HAS_PSHADOW
        tint *= ProjShadow(q.xy, saturate(q.z + G[140].z), i.pos.xy);
#endif
    }
#endif
    float ndl = dot(L, Nr), wrap = max(trans * (0.3 - ndl), 0) + saturate(ndl);
    float p = exp2(gloss * 8.479969); float3 V = normalize(G[40].xyz - P);
#if SL_Mode == 0
    float3 o = base * LCol.xyz * att * tint * wrap;
#if HAS_SPEC
    o += exp2(log2(saturate(dot(N, normalize(V + L)))) * p) * saturate(ndl) * ((p * 2 - 2) * 0.125) * LCol.xyz * att * tint * 0.06;
#endif
#else
    // Hot near the flame, long dim tail, same reach as the game's light. Equal to the game's at 40% of the radius.
    float r2 = d2 / max(LPos.w, 1e-4);
    att *= (1 + SL_TorchFalloff * 0.16) / (1 + SL_TorchFalloff * r2) * SL_TorchIntensity;
    float3 c = LCol.xyz; c *= lerp(1, float3(1.12, 0.99, 0.76), SL_TorchWarmth * saturate((c.r - c.b) / max(c.r, 1e-4) * 2));   // only flames, not moonlit or blue lights
    float sh = 1;
    if (wrap > 0) {
        sh = TorchShadow(P, N, LPos.xyz, sqrt(d2), z, i.pos.xy);
        // average the 2x2 block: each pixel walked with a different offset
        float2 odd = frac(floor(i.pos.xy) * 0.5) * 4 - 1; float dP = abs(dot(ddx_fine(P), N)) + abs(dot(ddy_fine(P), N));
        float sx = sh - 0.5 * odd.x * ddx_fine(sh), sy = sx - 0.5 * odd.y * ddy_fine(sx);
        if (dP < 0.02 * (1 + z * 0.1)) sh = saturate(sy);
    }
    float3 o = base * wrap * sh;
#if HAS_SPEC
    o += Ggx(N, V, L, p) * saturate(ndl) * sh * SL_TorchSpecular;
#endif
    o += base * SL_TorchFill * (0.5 + 0.5 * dot(L, N));                       // light already scattered around the flame
    o *= c * att * tint;
#endif
    return float4(o, gloss);
}
#endif
