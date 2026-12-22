// The ground of a map of your own: a grid of heights every 2 m, the squares between them, and what they are painted with.
// Same rules as the builder (ground.rs and paint.rs), so what you see here is what the game gets.
import * as THREE from 'three';

const STEP = 2, PER = 2, RISING = 2, HOLE = 3, TILE = 4;
const SCALE = [0.35, 0.35, 0.15, 0.15, 0.55, 0.3, 0.3, 0.3]; // repeats a metre of the island's own kinds, in the game's order; the kinds other maps lend: 0.3
export const EMPTY = Object.freeze({ heights: [], holes: [], fills: [], paint: [] });
export const LOW = -30, HIGH = 90;
/// Lakes and rivers: how deep they get, in metres above the sea, and how steep their banks are. Edward can't get out
/// of the water over a bank much steeper than this (in game 2026-12-16).
const BED = -4, BANK = 0.55;

export class Land {
  constructor(buffer, kinds, pictures, plain = []) { // plain: a colour for a kind without a picture
    this.N = kinds.length; // the server says how many kinds of ground there are
    const d = new DataView(buffer), w = d.getInt32(8, true), h = d.getInt32(12, true), n = w * h;
    Object.assign(this, { x0: d.getInt32(0, true), y0: d.getInt32(4, true), w, h, kinds });
    this.H0 = new Float32Array(buffer, 16, n); this.S0 = new Uint8Array(buffer, 16 + 4 * n, n);
    this.pw = (w - 1) * STEP * PER; this.ph = (h - 1) * STEP * PER; this.W0 = new Uint8Array(buffer, 16 + 5 * n);
    const tex = () => { const t = new THREE.DataTexture(new Uint8Array(this.pw * this.ph * 4), this.pw, this.ph); t.magFilter = t.minFilter = THREE.LinearFilter; return t; };
    this.masks = Array.from({ length: Math.ceil(this.N / 4) }, tex); this.tiles = this.picture(pictures, plain);
    this.geo = new THREE.BufferGeometry(); const p = new Float32Array(n * 3);
    for (let i = 0; i < n; i++) { p[3 * i] = (this.x0 + i % w) * STEP; p[3 * i + 1] = (this.y0 + Math.floor(i / w)) * STEP; }
    this.geo.setAttribute('position', new THREE.BufferAttribute(p, 3)); this.geo.setAttribute('normal', new THREE.BufferAttribute(new Float32Array(n * 3), 3));
    this.geo.setIndex(new THREE.BufferAttribute(new Uint32Array(n * 6), 1));
    this.geo.boundingSphere = new THREE.Sphere(new THREE.Vector3((this.x0 + w / 2) * STEP, (this.y0 + h / 2) * STEP, 0), Math.hypot(w, h) * STEP); this.geo.boundingBox = null;
    this.mesh = new THREE.Mesh(this.geo, this.material()); this.mesh.frustumCulled = false;
    this.load(EMPTY);
  }
  picture(pictures, plain) {
    const N = this.N, S = 256, a = new Uint8Array(S * S * 4 * N), c = new OffscreenCanvas(S, S).getContext('2d', { willReadFrequently: true });
    pictures.forEach((p, k) => { c.clearRect(0, 0, S, S); if (p) c.drawImage(p, 0, 0, S, S); const b = c.getImageData(0, 0, S, S).data; for (let i = 0; i < b.length; i += 4) { a.set(p ? [b[i], b[i + 1], b[i + 2], 255] : [...(plain[k] || [128, 120, 90]), 255], k * S * S * 4 + i); } });
    const t = new THREE.DataArrayTexture(a, S, S, N);
    Object.assign(t, { wrapS: THREE.RepeatWrapping, wrapT: THREE.RepeatWrapping, magFilter: THREE.LinearFilter, minFilter: THREE.LinearMipmapLinearFilter, generateMipmaps: true, colorSpace: THREE.SRGBColorSpace, anisotropy: 4, needsUpdate: true });
    return t;
  }
  material() {
    const m = new THREE.MeshLambertMaterial({ side: THREE.DoubleSide });
    m.onBeforeCompile = (s) => {
      Object.assign(s.uniforms, { ...Object.fromEntries(this.masks.map((t, m) => [`mix${m}`, { value: t }])), kindsOf: { value: this.tiles }, lowAt: { value: new THREE.Vector2(this.x0 * STEP, this.y0 * STEP) }, wide: { value: new THREE.Vector2(this.pw / PER, this.ph / PER) } });
      s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec2 vAt;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvAt = position.xy;');
      s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>\nvarying vec2 vAt; uniform sampler2D ${this.masks.map((t, m) => `mix${m}`).join(', ')}; uniform mediump sampler2DArray kindsOf; uniform vec2 lowAt, wide;`)
        .replace('#include <map_fragment>', `vec2 q = (vAt - lowAt) / wide; vec4 ${this.masks.map((t, m) => `w${m} = texture2D(mix${m}, q)`).join(', ')}; vec3 c = vec3(0.0);
          ${this.kinds.map((_, k) => `c += w${k >> 2}.${'xyzw'[k % 4]} * texture(kindsOf, vec3(vAt * ${SCALE[k] ?? 0.3}, ${k}.0)).rgb;`).join('\n')}
          float all = ${this.masks.map((t, m) => `dot(w${m}, vec4(1.0))`).join(' + ')}; diffuseColor.rgb *= all > 0.02 ? c / all : vec3(0.35, 0.3, 0.2);`);
    };
    return m;
  }

  // ---- the shape
  load(t) {
    this.H = this.H0.slice(); this.S = this.S0.slice(); this.dabs = [];
    for (const [x, y, z] of t.heights || []) { const i = this.at(x, y); if (i >= 0) this.H[i] = z; }
    for (const [x, y] of t.holes || []) { const i = this.at(x, y); if (i >= 0) this.S[i] &= TILE; }
    for (const [x, y] of t.fills || []) { const i = this.at(x, y); if (i >= 0 && !(this.S[i] & HOLE)) this.S[i] |= (x + y) & 1 ? 1 : RISING; }
    this.W = this.W0.slice(); for (const d of t.paint || []) this.dab(d);
    this.squares(); this.heights(); this.colours();
  }
  /// What differs from the ground the map starts with.
  save() {
    const t = { heights: [], holes: [], fills: [], paint: this.dabs.slice() };
    for (let i = 0; i < this.H.length; i++) {
      const x = this.x0 + i % this.w, y = this.y0 + Math.floor(i / this.w);
      if (!Number.isNaN(this.H[i]) && this.H[i] !== this.H0[i]) t.heights.push([x, y, Math.round(this.H[i] * 1000) / 1000]);
      const a = this.S0[i] & HOLE, b = this.S[i] & HOLE; if (a && !b) t.holes.push([x, y]); if (b && !a) t.fills.push([x, y]);
    }
    return t;
  }
  at(x, y) { const i = x - this.x0, j = y - this.y0; return i < 0 || j < 0 || i >= this.w || j >= this.h ? -1 : j * this.w + i; }
  height(x, y, H = this.H, S = this.S) {
    const gx = Math.floor(x / STEP), gy = Math.floor(y / STEP), i = this.at(gx, gy); if (i < 0 || !(S[i] & HOLE)) return null;
    const u = x / STEP - gx, v = y / STEP - gy, a = H[i], b = H[i + 1], c = H[i + this.w], d = H[i + this.w + 1];
    if ((S[i] & HOLE) === RISING) return u >= v ? a + (b - a) * u + (d - b) * v : a + (d - c) * u + (c - a) * v;
    return u + v <= 1 ? a + (b - a) * u + (c - a) * v : d + (c - d) * (1 - u) + (b - d) * (1 - v);
  }
  /// Height at a spot where somebody can stand, else null: not steeper than 55 degrees, not deeper than 1.3 m.
  stand(x, y) {
    const z = this.height(x, y); if (z === null || z < -1.3) return null;
    const a = this.height(x + 0.2, y) ?? z, b = this.height(x, y + 0.2) ?? z; return Math.hypot(a - z, b - z) / 0.2 > 1.43 ? null : z;
  }
  walkable() {
    const out = [], p = this.geo.attributes.position.array, ix = this.geo.index.array, n = this.geo.drawRange.count;
    for (let o = 0; o < n; o += 3) {
      const [a, b, c] = [ix[o] * 3, ix[o + 1] * 3, ix[o + 2] * 3], ux = p[b] - p[a], uy = p[b + 1] - p[a + 1], uz = p[b + 2] - p[a + 2], vx = p[c] - p[a], vy = p[c + 1] - p[a + 1], vz = p[c + 2] - p[a + 2];
      const x = uy * vz - uz * vy, y = uz * vx - ux * vz, z = ux * vy - uy * vx; if (z / Math.hypot(x, y, z) < 0.574 || Math.min(p[a + 2], p[b + 2], p[c + 2]) < -1.3) continue;
      out.push(p[a], p[a + 1], p[a + 2], p[b], p[b + 1], p[b + 2], p[c], p[c + 1], p[c + 2]);
    }
    return new Float32Array(out);
  }
  squares() {
    const ix = this.geo.index.array, w = this.w; let o = 0;
    for (let i = 0; i < this.S.length; i++) {
      const k = this.S[i] & HOLE; if (!k) continue;
      ix.set(k === RISING ? [i, i + 1, i + w + 1, i, i + w + 1, i + w] : [i, i + 1, i + w, i + 1, i + w + 1, i + w], o); o += 6;
    }
    this.geo.setDrawRange(0, o); this.geo.index.needsUpdate = true;
  }
  heights() {
    const p = this.geo.attributes.position, n = this.geo.attributes.normal, { H, S, w, h } = this;
    const z = (i, j, e) => { const k = i < 0 || j < 0 || i >= w || j >= h ? NaN : H[j * w + i]; return Number.isNaN(k) ? e : k; };
    for (let j = 0, i = 0; j < h; j++) for (let q = 0; q < w; q++, i++) {
      const e = Number.isNaN(H[i]) ? 0 : H[i]; p.array[3 * i + 2] = e;
      const x = (z(q - 1, j, e) - z(q + 1, j, e)) / 4, y = (z(q, j - 1, e) - z(q, j + 1, e)) / 4, l = Math.hypot(x, y, 1);
      n.array[3 * i] = x / l; n.array[3 * i + 1] = y / l; n.array[3 * i + 2] = 1 / l;
    }
    p.needsUpdate = n.needsUpdate = true; void S;
  }
  colours() {
    this.masks.forEach((t, m) => { const a = t.image.data, { W, N } = this, q = Math.min(4, N - 4 * m); for (let i = 0, o = 4 * m; i < a.length; i += 4, o += N) for (let c = 0; c < q; c++) a[i + c] = W[o + c]; t.needsUpdate = true; });
  }

  // ---- the brushes. x, y: the middle in metres, r: how far it reaches, s: strength 0..1, dt: seconds held
  inside(x, y, r, f) {
    for (let j = Math.ceil((y - r) / STEP); j <= (y + r) / STEP; j++) for (let i = Math.ceil((x - r) / STEP); i <= (x + r) / STEP; i++) {
      const k = this.at(i, j), d = Math.hypot(i * STEP - x, j * STEP - y) / r; if (k >= 0 && d <= 1) f(k, 0.5 + 0.5 * Math.cos(Math.PI * d), i, j);
    }
  }
  shape(tool, x, y, r, s, dt, level) {
    const H = this.H, w = this.w, set = [];
    this.inside(x, y, r, (k, f) => {
      const z = H[k]; if (Number.isNaN(z)) return; let to = z;
      if (tool === 'raise') to = z + f * s * 14 * dt; else if (tool === 'lower') to = z - f * s * 14 * dt;
      else if (tool === 'flatten') to = z + (level - z) * Math.min(1, f * s * 10 * dt);
      else if (tool === 'smooth') {
        let a = 0, n = 0; for (const o of [-1, 1, -w, w, -w - 1, -w + 1, w - 1, w + 1]) { const q = H[k + o]; if (q !== undefined && !Number.isNaN(q)) { a += q; n++; } }
        if (n) to = z + (a / n - z) * Math.min(1, f * s * 12 * dt);
      }
      set.push([k, Math.min(HIGH, Math.max(LOW, to))]);
    });
    for (const [k, z] of set) H[k] = z;
    this.heights();
  }
  /// Water r metres around x, y: dug to below the sea, with banks that rise until they meet the land.
  water(x, y, r) {
    let top = 0; this.inside(x, y, r, (k) => { top = Math.max(top, this.H[k] || 0); }); const all = r + (top + 10) / BANK;
    this.inside(x, y, all, (k, f, i, j) => {
      const to = Math.max(BED, (Math.hypot(i * STEP - x, j * STEP - y) - r) * BANK); if (this.H[k] > to) this.H[k] = to;
    });
    this.heights();
  }
  /// A basin for a pond: level, `deep` below z, out to the ellipse a by b.
  basin(x, y, z, a, b, deep) {
    this.inside(x, y, Math.max(a, b), (k, f, i, j) => { if (Math.hypot((i * STEP - x) / a, (j * STEP - y) / b) < 1 && !Number.isNaN(this.H[k])) this.H[k] = Math.min(this.H[k], z - deep); }); this.heights();
  }
  /// Land where there is none, level with what is around it.
  fill(x, y, r) {
    const { H, S, w } = this, want = new Set();
    this.inside(x, y, r, (k, f, i, j) => { if (S[k] & TILE && !(S[k] & HOLE) && i - this.x0 < w - 1 && j - this.y0 < this.h - 1) { S[k] |= (i + j) & 1 ? 1 : RISING; [k, k + 1, k + w, k + w + 1].forEach((q) => { if (Number.isNaN(H[q])) want.add(q); }); } });
    while (want.size) { // from the rim inwards
      const got = [];
      for (const k of want) { let a = 0, n = 0; for (const o of [-1, 1, -w, w]) { const q = H[k + o]; if (q !== undefined && !Number.isNaN(q)) { a += q; n++; } } if (n) got.push([k, a / n]); }
      if (!got.length) { for (const k of want) H[k] = 1; break; }
      for (const [k, z] of got) { H[k] = z; want.delete(k); }
    }
    this.squares(); this.heights();
  }
  cut(x, y, r) {
    this.inside(x, y, r, (k) => { this.S[k] &= TILE; }); this.squares();
  }
  dab(d) {
    this.dabs.push(d); const { W, pw, ph, N } = this, k = this.kinds.indexOf(d.kind), X = this.x0 * STEP, Y = this.y0 * STEP;
    const lo = (c, l) => Math.max(0, Math.floor((c - d.radius - l) * PER)), hi = (c, l, m) => Math.min(m - 1, Math.ceil((c + d.radius - l) * PER));
    for (let j = lo(d.y, Y); j <= hi(d.y, Y, ph); j++) for (let i = lo(d.x, X); i <= hi(d.x, X, pw); i++) {
      const far = Math.hypot(X + (i + 0.5) / PER - d.x, Y + (j + 0.5) / PER - d.y) / d.radius, s = Math.min(1, Math.max(0, 2 * (1 - far))), by = s * s * (3 - 2 * s) * d.strength; if (!by) continue;
      const o = (j * pw + i) * N; for (let q = 0; q < N; q++) W[o + q] = W[o + q] * (1 - by) + (q === k ? 255 * by : 0);
    }
  }
  /// A low island over all the land there can be, sandy at the rim: somewhere to start from.
  flat() {
    const { S, H, w, h } = this, far = new Float32Array(w * h).fill(1e9), inner = (k) => [k, k - 1, k - w, k - w - 1].every((q) => S[q] & TILE);
    for (let k = 0; k < far.length; k++) { const i = k % w, j = Math.floor(k / w); if (!i || !j || i === w - 1 || j === h - 1 || !inner(k)) far[k] = 0; }
    const relax = (k, o, d) => { const q = far[k + o]; if (q !== undefined && q + d < far[k]) far[k] = q + d; };
    for (let k = 0; k < far.length; k++) { relax(k, -1, 2); relax(k, -w, 2); relax(k, -w - 1, 2.83); relax(k, -w + 1, 2.83); }
    for (let k = far.length - 1; k >= 0; k--) { relax(k, 1, 2); relax(k, w, 2); relax(k, w + 1, 2.83); relax(k, w - 1, 2.83); }
    const t = { heights: [], holes: [], fills: [], paint: [{ x: 64, y: -32, radius: 900, strength: 1, kind: 'sand' }] };
    for (let k = 0; k < far.length; k++) {
      const x = this.x0 + k % w, y = this.y0 + Math.floor(k / w), s = Math.min(1, far[k] / 44), z = -7 + 10.5 * s * s * (3 - 2 * s);
      if (far[k] > 0 || [k, k - 1, k - w, k - w - 1].some((q) => S[q] & TILE)) t.heights.push([x, y, Math.round(z * 1000) / 1000]);
      if (S[k] & TILE && !(S[k] & HOLE)) t.fills.push([x, y]);
      if (far[k] > 46 && x % 6 === 0 && y % 6 === 0) t.paint.push({ x: x * STEP, y: y * STEP, radius: 14, strength: 1, kind: 'moss' });
    }
    void H; return t;
  }
}
