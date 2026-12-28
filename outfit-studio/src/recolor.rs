//! Texture recolour. The same math runs in the viewer's shader (web/app.js `RECOLOR_GLSL`);
//! keep the two in step.
//!
//! A layer maps a source colour to a target colour in HSV, keeping the texture's own
//! shading: hue is set to the target's (plus the texel's own offset from the source where
//! both are saturated), saturation shifted by (target - source),
//! value scaled by target / source. `range` layers weight each texel by its distance to the
//! source colour in YCbCr (luma weighted 0.35), so only similar colours change.
//! Values are sRGB-encoded 0..1 (the texture's stored values).

use serde::{Deserialize, Serialize};

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct Layer {
    /// "all" or "range".
    pub mode: String,
    pub src: [f32; 3],
    pub dst: [f32; 3],
    #[serde(default = "d_tol")]
    pub tolerance: f32,
    #[serde(default = "d_soft")]
    pub softness: f32,
    #[serde(default = "d_one")]
    pub strength: f32,
}
fn d_tol() -> f32 {
    0.12
}
fn d_soft() -> f32 {
    0.08
}
fn d_one() -> f32 {
    1.0
}

pub fn rgb2hsv(c: [f32; 3]) -> [f32; 3] {
    let (r, g, b) = (c[0], c[1], c[2]);
    let mx = r.max(g).max(b);
    let mn = r.min(g).min(b);
    let d = mx - mn;
    let mut h = 0.0;
    if d > 1e-6 {
        h = if mx == r {
            ((g - b) / d).rem_euclid(6.0)
        } else if mx == g {
            (b - r) / d + 2.0
        } else {
            (r - g) / d + 4.0
        } / 6.0;
    }
    let s = if mx > 1e-6 { d / mx } else { 0.0 };
    [h, s, mx]
}

pub fn hsv2rgb(c: [f32; 3]) -> [f32; 3] {
    let (h, s, v) = (c[0].rem_euclid(1.0) * 6.0, c[1], c[2]);
    let f = |n: f32| {
        let k = (n + h).rem_euclid(6.0);
        v - v * s * (k.min(4.0 - k).min(1.0)).max(0.0)
    };
    [f(5.0), f(3.0), f(1.0)]
}

fn ycc(c: [f32; 3]) -> [f32; 3] {
    let y = 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2];
    [y, (c[2] - y) * 0.564, (c[0] - y) * 0.713]
}

fn smoothstep(a: f32, b: f32, x: f32) -> f32 {
    let t = ((x - a) / (b - a)).clamp(0.0, 1.0);
    t * t * (3.0 - 2.0 * t)
}

pub fn apply(layers: &[Layer], c: [f32; 3]) -> [f32; 3] {
    let mut out = c;
    for l in layers {
        let w = if l.mode == "range" {
            let (a, b) = (ycc(out), ycc(l.src));
            let d = (((a[0] - b[0]) * 0.35).powi(2) + (a[1] - b[1]).powi(2) + (a[2] - b[2]).powi(2)).sqrt();
            1.0 - smoothstep(l.tolerance, l.tolerance + l.softness.max(1e-4), d)
        } else {
            1.0
        } * l.strength.clamp(0.0, 1.0);
        if w <= 0.0 {
            continue;
        }
        let hs = rgb2hsv(l.src);
        let hd = rgb2hsv(l.dst);
        let h = rgb2hsv(out);
        // Hue offset from the source, wrapped to [-0.5, 0.5]; only where both the texel and
        // the source carry real colour (grey texels have no stable hue).
        let dh = (h[0] - hs[0] + 0.5).rem_euclid(1.0) - 0.5;
        let keep = smoothstep(0.12, 0.45, h[1]) * smoothstep(0.12, 0.45, hs[1]);
        let n = [
            hd[0] + dh * keep,
            (h[1] + (hd[1] - hs[1])).clamp(0.0, 1.0),
            (h[2] * (hd[2] / hs[2].max(0.02))).clamp(0.0, 1.0),
        ];
        let r = hsv2rgb(n);
        out = [out[0] + (r[0] - out[0]) * w, out[1] + (r[1] - out[1]) * w, out[2] + (r[2] - out[2]) * w];
    }
    out
}

/// Recolour an RGBA8 image in place.
pub fn apply_rgba(layers: &[Layer], rgba: &mut [u8]) {
    if layers.is_empty() {
        return;
    }
    for p in rgba.chunks_exact_mut(4) {
        let c = apply(layers, [p[0] as f32 / 255.0, p[1] as f32 / 255.0, p[2] as f32 / 255.0]);
        for i in 0..3 {
            p[i] = (c[i] * 255.0 + 0.5).clamp(0.0, 255.0) as u8;
        }
    }
}

/// Multiply RGB by `k` (specular map "shine" scale).
pub fn scale_rgba(k: f32, rgba: &mut [u8]) {
    for p in rgba.chunks_exact_mut(4) {
        for i in 0..3 {
            p[i] = (p[i] as f32 * k + 0.5).clamp(0.0, 255.0) as u8;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn hsv_roundtrip() {
        for c in [[0.2, 0.5, 0.9], [1.0, 0.0, 0.0], [0.3, 0.3, 0.3], [0.9, 0.8, 0.1]] {
            let r = hsv2rgb(rgb2hsv(c));
            for i in 0..3 {
                assert!((r[i] - c[i]).abs() < 1e-4, "{c:?} -> {r:?}");
            }
        }
    }
    #[test]
    fn source_maps_to_target() {
        let l = Layer { mode: "range".into(), src: [0.6, 0.15, 0.1], dst: [0.1, 0.3, 0.7], tolerance: 0.1, softness: 0.05, strength: 1.0 };
        let r = apply(&[l], [0.6, 0.15, 0.1]);
        for i in 0..3 {
            assert!((r[i] - [0.1, 0.3, 0.7][i]).abs() < 1e-3, "{r:?}");
        }
    }
}
