// AC4Gfx replacement for the game's final colour (composite) pass.
// Original (VA 0x1EBD978, ps_4_0, decompiled in data/dis_0x1ebd978.txt):
//   c = saturate(FrameBuffer + Combine);  u = c*PreLutScale + PreLutOffset;
//   c = (curveR(u.x), curveG(u.y), curveB(u.z));  c = saturate(ColourControl * float4(c,1));  [Assassin filter]
// Params come from AC4Gfx.ini [Tonemap] as TM_* defines; the C++ side also sets TM_FBFLOAT / TM_OUTSRGB from the
// formats it logs on the first draw. Edit + save this file while the game runs: it is recompiled live.
//
// TM_Mode: 0 = exact game path (use with Ctrl+T to prove the swap changes nothing)
//          1 = ACES (fitted)   2 = AgX   3 = Reinhard on luminance (gentle, keeps hue)
#ifndef TM_Mode
#define TM_Mode 1
#endif
#ifndef TM_Blacks
#define TM_Blacks 0.01      // black point: display-linear level pushed to pure black (0 = off)
#endif
#ifndef TM_PostOn
#define TM_PostOn 0          // 1 = final-image extras below are active (C++ sets it when any is away from neutral)
#endif
#ifndef TM_BloomOn
#define TM_BloomOn 0
#endif
#ifndef TM_Bloom
#define TM_Bloom 1.0         // multiplier on the bloom/glow layer (CombineTexture)
#endif
#ifndef TM_Sharpen
#define TM_Sharpen 0.0
#endif
#ifndef TM_Vignette
#define TM_Vignette 0.0
#endif
#ifndef TM_Temperature
#define TM_Temperature 0.0   // -1 cool .. +1 warm
#endif
#ifndef TM_Tint
#define TM_Tint 0.0          // -1 green .. +1 magenta
#endif
#ifndef TM_Vibrance
#define TM_Vibrance 0.0
#endif
#ifndef TM_Lift
#define TM_Lift 0.0          // raises (+) or crushes (-) the shadows
#endif
#ifndef TM_Gain
#define TM_Gain 1.0          // highlights multiplier
#endif
#ifndef TM_FBFLOAT
#define TM_FBFLOAT 0
#endif
#ifndef TM_OUTSRGB
#define TM_OUTSRGB 0
#endif

cbuffer Globals : register(b0) { float4 c[186]; };
// c[128].xyz PreLutScale, c[129].xyz PreLutOffset, c[132].x AssassinFilterEnabled (bool),
// c[133].x DesaturateIntensity, c[134] TintOpacity, c[183..185] ColourControl rows

Texture2D FrameBuffer : register(t0);  SamplerState sFB : register(s0);
#if HAS_COMBINE
Texture2D CombineTex  : register(t4);  SamplerState sCB : register(s4);
#endif
Texture2D CurveR : register(t5); SamplerState sR : register(s5);
Texture2D CurveG : register(t6); SamplerState sG : register(s6);
Texture2D CurveB : register(t7); SamplerState sB : register(s7);

float3 GameCurves(float3 x) {
    float3 u = x * c[128].xyz + c[129].xyz;
    return float3(CurveR.SampleLevel(sR, float2(u.x, 0.5), 0).x,
                  CurveG.SampleLevel(sG, float2(u.y, 0.5), 0).x,
                  CurveB.SampleLevel(sB, float2(u.z, 0.5), 0).x);
}
float3 ColourControl(float3 x) {
    float4 v = float4(x, 1);
    return saturate(float3(dot(v, c[183]), dot(v, c[184]), dot(v, c[185])));
}
float3 AssassinFilter(float3 r1) {           // exact copy of the original branch
    if (asuint(c[132].x) == 0) return r1;
    float l = dot(r1, float3(0.2125, 0.7154, 0.0721));
    float3 d = lerp(r1, l.xxx, c[133].x);
    float3 t = c[134].xyz;
    float3 lo = 2 * r1 * (d * t);
    float3 hi = 1 - 2 * (1 - r1) * (1 - d * t);
    float3 o = r1 < 0.5 ? lo : hi;
    return lerp(r1, o, c[134].w);
}

float3 ACESFitted(float3 x) { return saturate((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14)); }
float3 AgXCurve(float3 v) {                   // AgX base (Wrensch's minimal fit), display-linear out
    const float3x3 inM = float3x3(0.842479062253094, 0.0423282422610123, 0.0423756549057051,
                                  0.0784335999999992, 0.878468636469772, 0.0784336,
                                  0.0792237451477643, 0.0791661274605434, 0.879142973793104);
    const float3x3 outM = float3x3(1.19687900512017, -0.0528968517574562, -0.0529716355144438,
                                   -0.0980208811401368, 1.15190312990417, -0.0980434501171241,
                                   -0.0990297440797205, -0.0989611768448433, 1.15107367264116);
    v = mul(v, inM);
    v = clamp(log2(max(v, 1e-10)), -12.47393, 4.026069);
    v = (v + 12.47393) / 16.49999;
    float3 v2 = v * v, v4 = v2 * v2;
    v = 15.5 * v4 * v2 - 40.14 * v4 * v + 31.96 * v4 - 6.868 * v2 * v + 0.4298 * v2 + 0.1191 * v - 0.00232;
    v = mul(v, outM);
    return pow(saturate(v), 2.2);             // AgX curve output is ~display-encoded; return linear
}
float3 Tonemap(float3 x) {
    const float W = TM_WhitePoint;
#if TM_Mode == 1
    return ACESFitted(x) / ACESFitted(W.xxx);
#elif TM_Mode == 2
    return AgXCurve(x * (16.0 / W));
#else
    float l = dot(x, float3(0.2126, 0.7152, 0.0722));
    float lt = l * (1 + l / (W * W)) / (1 + l);
    return x * (lt / max(l, 1e-6));
#endif
}

// Final-image extras on the display-encoded result (only compiled when TM_PostOn = 1).
float3 Post(float3 r, float2 uv) {
    float l = dot(r, float3(0.2126, 0.7152, 0.0722));
    // white balance: temperature (blue <-> amber) and tint (green <-> magenta), luminance kept
    float3 wb = float3(1 + 0.12 * TM_Temperature, 1 - 0.10 * TM_Tint, 1 - 0.12 * TM_Temperature) * float3(1, 1, 1);
    r *= wb / dot(wb, float3(0.2126, 0.7152, 0.0722));
    // vibrance: saturation boost weighted towards dull colours
    float mx = max(r.x, max(r.y, r.z)), mn = min(r.x, min(r.y, r.z));
    float sat = mx - mn;
    l = dot(r, float3(0.2126, 0.7152, 0.0722));
    r = lerp(l.xxx, r, 1 + TM_Vibrance * (1 - sat));
    // lift / gain
    r = r * TM_Gain + TM_Lift * (1 - r);
    // vignette
    float2 d = (uv - 0.5) * float2(1.0, 0.75);
    r *= 1 - TM_Vignette * smoothstep(0.25, 0.75, length(d) * 1.4);
    return saturate(r);
}

float4 main(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target0 {
    float3 x = FrameBuffer.Sample(sFB, uv).xyz;
#if TM_PostOn
    {   // sharpen: unsharp mask against the 4 neighbours
        float w, h; FrameBuffer.GetDimensions(w, h);
        float2 t = float2(1.0 / w, 1.0 / h);
        float3 n = FrameBuffer.Sample(sFB, uv + float2(t.x, 0)).xyz + FrameBuffer.Sample(sFB, uv - float2(t.x, 0)).xyz
                 + FrameBuffer.Sample(sFB, uv + float2(0, t.y)).xyz + FrameBuffer.Sample(sFB, uv - float2(0, t.y)).xyz;
        x = max(x + TM_Sharpen * (x - 0.25 * n), 0);
    }
#endif
#if HAS_COMBINE
  #if TM_BloomOn
    x += CombineTex.Sample(sCB, uv).xyz * TM_Bloom;
  #else
    x += CombineTex.Sample(sCB, uv).xyz;
  #endif
#endif
#if HAS_COMBINE
    float3 gin = saturate(x);                 // original: add_sat FrameBuffer + Combine
#else
    float3 gin = x;                           // original plain variant has no saturate
#endif
    float3 game = AssassinFilter(ColourControl(GameCurves(gin)));
#if TM_Mode == 0
  #if TM_PostOn
    return float4(Post(game, uv), 0);
  #else
    return float4(game, 0);
  #endif
#else
    float3 lin = TM_FBFLOAT ? max(x, 0) : pow(saturate(x), TM_Gamma);
    lin *= exp2(TM_Exposure);
    {   // contrast on luminance only (per-channel pow also boosted saturation -> "deep-fried")
        float l0 = max(dot(lin, float3(0.2126, 0.7152, 0.0722)), 1e-6);
        float l1 = 0.18 * pow(l0 / 0.18, TM_Contrast);
        lin *= l1 / l0;
    }
    float3 t = Tonemap(lin);
    float lum = dot(t, float3(0.2126, 0.7152, 0.0722));
    t = max(lerp(lum.xxx, t, TM_Saturation), 0);
    {   // black point as a soft toe on luminance (keeps hue, no hard clip)
        float l = max(dot(t, float3(0.2126, 0.7152, 0.0722)), 1e-6);
        float lt = l * l / (l + TM_Blacks);
        lt = lt * (1 + TM_Blacks);        // white stays white
        t = saturate(t * (lt / l));
    }
    float3 enc = TM_OUTSRGB ? t : pow(saturate(t), 1.0 / TM_Gamma);
    float3 r = lerp(enc, GameCurves(gin), TM_LutMix);
    r = lerp(r, ColourControl(r), TM_ColourMix);
#if TM_PostOn
    return float4(Post(AssassinFilter(saturate(r)), uv), 0);
#else
    return float4(AssassinFilter(saturate(r)), 0);
#endif
#endif
}
