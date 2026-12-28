// AC4 Outfit Studio viewer. The recolour math in RECOLOR_GLSL and applyLayers() mirrors
// src/recolor.rs; keep the three in step.
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';

const $ = (s) => document.querySelector(s);
const MAX_LAYERS = 4;

// ------------------------------------------------------------------ api
async function api(path, body) {
  const r = await fetch(path, body === undefined ? {} : { method: 'POST', body: JSON.stringify(body) });
  const ct = r.headers.get('Content-Type') || '';
  const v = ct.includes('json') ? await r.json() : await r.arrayBuffer();
  if (!r.ok) throw new Error(v.error || `HTTP ${r.status}`);
  return v;
}
function setStatus(t, err) {
  const s = $('#status');
  s.textContent = t || '';
  s.classList.toggle('err', !!err);
}

// ------------------------------------------------------------------ recolour (mirror of recolor.rs)
const fract = (x) => x - Math.floor(x);
const clamp01 = (x) => Math.min(1, Math.max(0, x));
function rgb2hsv([r, g, b]) {
  const mx = Math.max(r, g, b), mn = Math.min(r, g, b), d = mx - mn;
  let h = 0;
  if (d > 1e-6) {
    if (mx === r) h = (((g - b) / d) % 6 + 6) % 6;
    else if (mx === g) h = (b - r) / d + 2;
    else h = (r - g) / d + 4;
    h /= 6;
  }
  return [h, mx > 1e-6 ? d / mx : 0, mx];
}
function hsv2rgb([h, s, v]) {
  h = fract(h) * 6;
  const f = (n) => { const k = (n + h) % 6; return v - v * s * Math.max(0, Math.min(k, 4 - k, 1)); };
  return [f(5), f(3), f(1)];
}
const ycc = (c) => { const y = 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]; return [y, (c[2] - y) * 0.564, (c[0] - y) * 0.713]; };
const smooth = (a, b, x) => { const t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); };
function applyLayers(layers, c) {
  let out = c.slice();
  for (const l of layers) {
    let w;
    if (l.mode === 'range') {
      const a = ycc(out), b = ycc(l.src);
      const d = Math.hypot((a[0] - b[0]) * 0.35, a[1] - b[1], a[2] - b[2]);
      w = 1 - smooth(l.tolerance, l.tolerance + Math.max(l.softness, 1e-4), d);
    } else w = 1;
    w *= clamp01(l.strength);
    if (w <= 0) continue;
    const hs = rgb2hsv(l.src), hd = rgb2hsv(l.dst), h = rgb2hsv(out);
    const dh = fract(h[0] - hs[0] + 0.5) - 0.5;
    const keep = smooth(0.12, 0.45, h[1]) * smooth(0.12, 0.45, hs[1]);
    const r = hsv2rgb([hd[0] + dh * keep, clamp01(h[1] + hd[1] - hs[1]), clamp01(h[2] * (hd[2] / Math.max(hs[2], 0.02)))]);
    out = out.map((o, i) => o + (r[i] - o) * w);
  }
  return out;
}

const RECOLOR_GLSL = /* glsl */ `
uniform int uCount;
uniform float uMode[${MAX_LAYERS}];
uniform vec3 uSrc[${MAX_LAYERS}];
uniform vec3 uDst[${MAX_LAYERS}];
uniform float uTol[${MAX_LAYERS}];
uniform float uSoft[${MAX_LAYERS}];
uniform float uStr[${MAX_LAYERS}];
uniform float uHi;
uniform float uHair;
uniform vec3 uTint;
vec3 rc_rgb2hsv(vec3 c) {
  float mx = max(c.r, max(c.g, c.b)), mn = min(c.r, min(c.g, c.b)), d = mx - mn, h = 0.0;
  if (d > 1e-6) {
    if (mx == c.r) h = mod((c.g - c.b) / d, 6.0);
    else if (mx == c.g) h = (c.b - c.r) / d + 2.0;
    else h = (c.r - c.g) / d + 4.0;
    h /= 6.0;
  }
  return vec3(h, mx > 1e-6 ? d / mx : 0.0, mx);
}
vec3 rc_hsv2rgb(vec3 c) {
  float h = fract(c.x) * 6.0;
  vec3 k = mod(vec3(5.0, 3.0, 1.0) + h, 6.0);
  return c.z - c.z * c.y * max(min(min(k, 4.0 - k), 1.0), 0.0);
}
vec3 rc_ycc(vec3 c) { float y = dot(c, vec3(0.299, 0.587, 0.114)); return vec3(y, (c.b - y) * 0.564, (c.r - y) * 0.713); }
vec3 rc_apply(vec3 c) {
  for (int i = 0; i < ${MAX_LAYERS}; i++) {
    if (i >= uCount) break;
    float w = 1.0;
    if (uMode[i] > 0.5) {
      vec3 a = rc_ycc(c), b = rc_ycc(uSrc[i]);
      vec3 dd = a - b; dd.x *= 0.35;
      w = 1.0 - smoothstep(uTol[i], uTol[i] + max(uSoft[i], 1e-4), length(dd));
    }
    w *= clamp(uStr[i], 0.0, 1.0);
    if (w <= 0.0) continue;
    vec3 hs = rc_rgb2hsv(uSrc[i]), hd = rc_rgb2hsv(uDst[i]), h = rc_rgb2hsv(c);
    float dh = fract(h.x - hs.x + 0.5) - 0.5;
    float keep = smoothstep(0.12, 0.45, h.y) * smoothstep(0.12, 0.45, hs.y);
    vec3 r = rc_hsv2rgb(vec3(hd.x + dh * keep, clamp(h.y + hd.y - hs.y, 0.0, 1.0), clamp(h.z * (hd.z / max(hs.z, 0.02)), 0.0, 1.0)));
    c = mix(c, r, w);
  }
  return c;
}
vec3 rc_lin(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c)); }
`;

// ------------------------------------------------------------------ three.js scene
const canvas = $('#view');
const renderer = new THREE.WebGLRenderer({ canvas, antialias: true, alpha: true });
renderer.setPixelRatio(window.devicePixelRatio);
renderer.outputColorSpace = THREE.SRGBColorSpace;
renderer.toneMapping = THREE.ACESFilmicToneMapping;
renderer.toneMappingExposure = 1.05;
const scene = new THREE.Scene();
const camera = new THREE.PerspectiveCamera(30, 1, 0.05, 100);
const controls = new OrbitControls(camera, canvas);
controls.enableDamping = true;
controls.dampingFactor = 0.12;

scene.add(new THREE.HemisphereLight(0xdde6ff, 0x3a2e22, 1.1));
const key = new THREE.DirectionalLight(0xfff1dd, 2.4);
key.position.set(2.5, 4, 3);
scene.add(key);
const rim = new THREE.DirectionalLight(0x9fb8ff, 1.4);
rim.position.set(-3, 2.5, -3);
scene.add(rim);
const fill = new THREE.DirectionalLight(0xffffff, 0.5);
fill.position.set(0, 1, 4);
scene.add(fill);
const floor = new THREE.Mesh(new THREE.CircleGeometry(0.9, 64), new THREE.MeshBasicMaterial({ color: 0x000000, transparent: true, opacity: 0.25 }));
floor.rotation.x = -Math.PI / 2;
scene.add(floor);

// Native data is Z-up.
const root = new THREE.Group();
root.rotation.x = -Math.PI / 2;
scene.add(root);

function resize() {
  const w = canvas.clientWidth, h = canvas.clientHeight;
  if (!w || !h) return;
  renderer.setSize(w, h, false);
  camera.aspect = w / h;
  camera.updateProjectionMatrix();
  if (!userMoved) frame();
}
let userMoved = false;
controls.addEventListener('start', () => { userMoved = true; });
new ResizeObserver(resize).observe(canvas);

let t0 = performance.now();
let selectedAt = -10;
renderer.setAnimationLoop(() => {
  controls.update();
  const t = (performance.now() - t0) / 1000;
  // Brief flash on the selected material, then the true colours.
  const flash = Math.max(0, 1 - (t - selectedAt) / 0.7);
  for (const m of matCache.values()) m.uniforms.uHi.value = m.selected ? 0.45 * flash * flash : 0;
  renderer.render(scene, camera);
});

function frame() {
  const box = new THREE.Box3();
  root.updateMatrixWorld(true); // new parts have no world matrix until the next render
  root.traverse((o) => { if (o.isMesh && o.visible) box.expandByObject(o); });
  if (box.isEmpty()) return;
  const c = box.getCenter(new THREE.Vector3()), s = box.getSize(new THREE.Vector3());
  floor.position.set(c.x, box.min.y + 0.002, c.z);
  const d = Math.max(s.y, s.x) / (2 * Math.tan((camera.fov * Math.PI) / 360)) * 1.25;
  controls.target.copy(c);
  camera.position.set(c.x + d * 0.35, c.y + s.y * 0.08, c.z + d);
  camera.near = d / 100; camera.far = d * 20;
  camera.updateProjectionMatrix();
}

// ------------------------------------------------------------------ data caches
const meshCache = new Map();   // mesh id -> Promise<[BufferGeometry]>
const texCache = new Map();    // tex id -> Promise<{tex, img: ImageData}>
const outfitCache = new Map(); // outfit name -> Promise<OutfitView>
const matCache = new Map();    // material id -> {mat, uniforms, selected}
const matInfo = new Map();     // material id -> MaterialView (all loaded outfits)

function getOutfit(name) {
  if (!outfitCache.has(name)) {
    const p = api('/api/outfit?name=' + encodeURIComponent(name)).then((v) => {
      for (const [id, m] of Object.entries(v.materials)) matInfo.set(id, m);
      return v;
    });
    p.catch(() => outfitCache.delete(name));
    outfitCache.set(name, p);
  }
  return outfitCache.get(name);
}

function getMesh(id) {
  if (!meshCache.has(id)) {
    meshCache.set(id, api('/api/mesh?id=' + id).then((buf) => {
      const dv = new DataView(buf);
      let o = 0;
      const u32 = () => { const v = dv.getUint32(o, true); o += 4; return v; };
      const f32s = (n) => { const a = new Float32Array(buf.slice(o, o + n * 4)); o += n * 4; return a; };
      const n = u32(), out = [];
      for (let i = 0; i < n; i++) {
        const nv = u32(), ni = u32();
        const g = new THREE.BufferGeometry();
        g.setAttribute('position', new THREE.BufferAttribute(f32s(nv * 3), 3));
        g.setAttribute('normal', new THREE.BufferAttribute(f32s(nv * 3), 3));
        g.setAttribute('uv', new THREE.BufferAttribute(f32s(nv * 2), 2));
        o += nv * 16; // tangents: not used by the preview
        const idx = new Uint32Array(buf.slice(o, o + ni * 4)); o += ni * 4;
        g.setIndex(new THREE.BufferAttribute(idx, 1));
        g.computeBoundingSphere();
        out.push(g);
      }
      return out;
    }));
  }
  return meshCache.get(id);
}

function getTex(id) {
  if (!texCache.has(id)) {
    texCache.set(id, (async () => {
      const buf = await api(`/api/tex?id=${id}&max=1024`);
      const bmp = await createImageBitmap(new Blob([buf], { type: 'image/png' }), { colorSpaceConversion: 'none', premultiplyAlpha: 'none' });
      const c = document.createElement('canvas');
      c.width = bmp.width; c.height = bmp.height;
      const ctx = c.getContext('2d', { willReadFrequently: true });
      ctx.drawImage(bmp, 0, 0);
      const img = ctx.getImageData(0, 0, c.width, c.height);
      const tex = new THREE.Texture(bmp);
      tex.colorSpace = THREE.NoColorSpace; // raw sRGB values: the shader recolours then linearises
      tex.flipY = false;
      tex.wrapS = tex.wrapT = THREE.RepeatWrapping;
      tex.anisotropy = 8;
      tex.needsUpdate = true;
      return { tex, img };
    })());
  }
  return texCache.get(id);
}

function sampleTex(img, uv) {
  let u = fract(uv.x), v = fract(uv.y);
  const x = Math.min(img.width - 1, Math.floor(u * img.width)), y = Math.min(img.height - 1, Math.floor(v * img.height));
  let r = 0, g = 0, b = 0, n = 0;
  for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
    const xx = (x + dx + img.width) % img.width, yy = (y + dy + img.height) % img.height;
    const i = (yy * img.width + xx) * 4;
    r += img.data[i]; g += img.data[i + 1]; b += img.data[i + 2]; n++;
  }
  return [r / n / 255, g / n / 255, b / n / 255];
}

function makeMaterial(mid) {
  if (matCache.has(mid)) return matCache.get(mid);
  const info = matInfo.get(mid);
  const uniforms = {
    uCount: { value: 0 },
    uMode: { value: new Array(MAX_LAYERS).fill(0) },
    uSrc: { value: Array.from({ length: MAX_LAYERS }, () => new THREE.Vector3()) },
    uDst: { value: Array.from({ length: MAX_LAYERS }, () => new THREE.Vector3()) },
    uTol: { value: new Array(MAX_LAYERS).fill(0.12) },
    uSoft: { value: new Array(MAX_LAYERS).fill(0.08) },
    uStr: { value: new Array(MAX_LAYERS).fill(1) },
    uHi: { value: 0 },
    uHair: { value: info && /^CHR_Hair/i.test(info.template) ? 1 : 0 },
    uTint: { value: new THREE.Vector3(1, 1, 1) },
  };
  const mat = new THREE.MeshStandardMaterial({ color: 0xbbbbbb, roughness: 0.78, metalness: 0.0 });
  if (info) {
    mat.side = info.two_sided ? THREE.DoubleSide : THREE.FrontSide;
    if (info.alpha_test) mat.alphaTest = 0.5;
  }
  mat.onBeforeCompile = (sh) => {
    Object.assign(sh.uniforms, uniforms);
    sh.fragmentShader = RECOLOR_GLSL + sh.fragmentShader.replace(
      '#include <map_fragment>',
      `#ifdef USE_MAP
        vec4 sampledDiffuseColor = texture2D( map, vMapUv );
        if (uHair > 0.5) {
          // Hair maps are masks, not colour (preview approximation: G = strand coverage).
          float cov = sampledDiffuseColor.g;
          if (cov < 0.4) discard;
          sampledDiffuseColor = vec4(rc_lin(uTint) * (0.25 + 0.75 * cov) * (0.6 + 0.4 * sampledDiffuseColor.r), 1.0);
        } else {
          sampledDiffuseColor.rgb = rc_lin( rc_apply( sampledDiffuseColor.rgb ) ) * uTint;
        }
        diffuseColor *= sampledDiffuseColor;
      #endif
      diffuseColor.rgb = mix( diffuseColor.rgb, vec3(1.0, 0.75, 0.3), uHi );`);
  };
  const entry = { mat, uniforms, selected: false, img: null };
  matCache.set(mid, entry);
  if (info && info.diffuse) {
    getTex(info.diffuse).then(({ tex, img }) => {
      mat.map = tex; mat.color.set(0xffffff); entry.img = img; mat.needsUpdate = true;
    }).catch((e) => console.warn('texture', info.diffuse, e));
  }
  syncUniforms(mid);
  return entry;
}

function syncUniforms(mid) {
  const e = matCache.get(mid);
  if (!e) return;
  const ed = project.materials[mid];
  const layers = ed ? ed.layers.slice(0, MAX_LAYERS) : [];
  const u = e.uniforms;
  u.uCount.value = layers.length;
  layers.forEach((l, i) => {
    u.uMode.value[i] = l.mode === 'range' ? 1 : 0;
    u.uSrc.value[i].fromArray(l.src);
    u.uDst.value[i].fromArray(l.dst);
    u.uTol.value[i] = l.tolerance;
    u.uSoft.value[i] = l.softness;
    u.uStr.value[i] = l.strength;
  });
  const info = matInfo.get(mid);
  const tintKey = info && info.params.find((p) => /^(Hair Color|Skin Color)$/.test(p.name));
  const tv = tintKey ? (ed?.params[tintKey.key] || tintKey.value) : [1, 1, 1];
  u.uTint.value.set(tv[0], tv[1], tv[2]);
  const shine = ed ? ed.shine : 1;
  e.mat.roughness = Math.min(1, Math.max(0.2, 0.78 - 0.3 * (shine - 1)));
}

// ------------------------------------------------------------------ project state
let project = newProject('');
let baseView = null;
let selected = null; // material id
let pickMode = null; // layer index waiting for an eyedropper click
const partObjects = []; // {group, key, origin: 'base'|'add', outfit, part}

function newProject(base) {
  return { name: '', base_outfit: base, adds: [], removes: [], materials: {}, new_slot: true, slot_title: '', slot_desc: '' };
}
function matEdit(mid, create) {
  if (!project.materials[mid] && create) project.materials[mid] = { layers: [], params: {}, shine: 1 };
  return project.materials[mid];
}
function pruneEdit(mid) {
  const e = project.materials[mid];
  if (e && !e.layers.length && !Object.keys(e.params).length && Math.abs(e.shine - 1) < 1e-3) delete project.materials[mid];
}

async function buildPart(part, origin, outfit) {
  const g = new THREE.Group();
  g.matrixAutoUpdate = false;
  g.matrix.fromArray(part.transform);
  g.userData = { part, origin, outfit };
  const geos = await getMesh(part.mesh);
  geos.forEach((geo, i) => {
    const mid = part.materials[Math.min(i, part.materials.length - 1)];
    const m = new THREE.Mesh(geo, makeMaterial(mid).mat);
    m.userData = { mid, part, origin, outfit };
    g.add(m);
  });
  return g;
}

let loadGen = 0;
async function loadBase(name, keepProject) {
  const gen = ++loadGen;
  setStatus('Loading ' + name + '…');
  for (const o of partObjects) root.remove(o.group);
  partObjects.length = 0;
  if (!keepProject) project = newProject(name);
  project.base_outfit = name;
  selected = null;
  showMaterial();
  try {
    baseView = await getOutfit(name);
    if (gen !== loadGen) return;
    for (const p of baseView.parts) {
      const g = await buildPart(p, 'base', name);
      if (gen !== loadGen) return; // a newer load started
      root.add(g);
      partObjects.push({ group: g, key: p.key, origin: 'base', outfit: name, part: p });
    }
    for (const a of project.adds) {
      await addPieceObject(a, gen);
      if (gen !== loadGen) return;
    }
    applyVisibility();
    userMoved = false;
    frame();
    renderParts();
    setStatus(baseView.warnings.length ? `${baseView.warnings.length} warnings (see console)` : '');
    if (baseView.warnings.length) console.warn(baseView.warnings);
  } catch (e) {
    setStatus(e.message, true);
  }
}

async function addPieceObject(a, gen = loadGen) {
  const v = await getOutfit(a.outfit);
  const p = v.parts.find((q) => q.key === a.key);
  if (!p) { setStatus(`piece ${a.key} not in ${a.outfit}`, true); return; }
  const g = await buildPart(p, 'add', a.outfit);
  if (gen !== loadGen) return;
  root.add(g);
  partObjects.push({ group: g, key: p.key, origin: 'add', outfit: a.outfit, part: p });
}

function applyVisibility() {
  const alt = $('#showAlt').checked;
  for (const o of partObjects) {
    const removed = o.origin === 'base' && project.removes.includes(o.key);
    o.group.visible = !removed && (o.origin === 'add' || o.part.active || alt);
  }
}

// ------------------------------------------------------------------ parts lists
function partLabel(p) {
  return (p.name || p.key).replace(/^CHR_P_Edward_?Kenway_?/i, '').replace(/^CHR_P_/, '') || p.key;
}

function renderParts() {
  const ul = $('#parts');
  ul.innerHTML = '';
  for (const o of partObjects) {
    const li = document.createElement('li');
    const removed = o.origin === 'base' && project.removes.includes(o.key);
    li.className = (removed ? 'off ' : '') + (o.origin === 'base' && !o.part.active ? 'alt ' : '') + (o.part.materials.includes(selected) ? 'sel' : '');
    const cb = document.createElement('input');
    cb.type = 'checkbox';
    cb.checked = !removed;
    cb.title = o.origin === 'add' ? 'Remove this added piece' : 'Keep this piece';
    cb.onclick = (ev) => {
      ev.stopPropagation();
      if (o.origin === 'add') {
        project.adds = project.adds.filter((a) => !(a.key === o.key && a.outfit === o.outfit));
        root.remove(o.group);
        partObjects.splice(partObjects.indexOf(o), 1);
      } else if (cb.checked) project.removes = project.removes.filter((k) => k !== o.key);
      else project.removes.push(o.key);
      applyVisibility();
      renderParts();
    };
    const nm = document.createElement('span');
    nm.className = 'nm';
    nm.textContent = partLabel(o.part);
    nm.title = `${o.part.name}\nkey ${o.key}\nmesh ${o.part.mesh}\n${o.part.path}`;
    li.append(cb, nm);
    if (o.origin === 'add') { const t = document.createElement('span'); t.className = 'tag add'; t.textContent = 'added'; li.append(t); }
    else if (!o.part.active) { const t = document.createElement('span'); t.className = 'tag'; t.textContent = 'alt'; t.title = 'Inactive alternative (e.g. hood down). Shown with "Show hood-down / alternates".'; li.append(t); }
    li.onclick = () => selectMaterial(o.part.materials[0]);
    ul.append(li);
  }
}

async function renderSourceParts() {
  const name = $('#srcOutfit').value;
  const ul = $('#srcParts');
  ul.innerHTML = '<li class="hint">Loading…</li>';
  try {
    const v = await getOutfit(name);
    ul.innerHTML = '';
    for (const p of v.parts) {
      const li = document.createElement('li');
      const nm = document.createElement('span');
      nm.className = 'nm';
      nm.textContent = partLabel(p) + (p.active ? '' : ' (alt)');
      nm.title = `${p.name}\nkey ${p.key}`;
      const b = document.createElement('button');
      b.className = 'small';
      const added = project.adds.some((a) => a.key === p.key && a.outfit === name);
      b.textContent = added ? 'Added' : '+ Add';
      b.disabled = added || name === project.base_outfit;
      b.title = name === project.base_outfit ? 'Already part of the base outfit' : 'Add this piece to the outfit';
      b.onclick = async () => {
        const a = { outfit: name, key: p.key };
        project.adds.push(a);
        await addPieceObject(a);
        applyVisibility();
        renderParts();
        renderSourceParts();
      };
      li.append(nm, b);
      ul.append(li);
    }
  } catch (e) {
    ul.innerHTML = `<li class="err">${e.message}</li>`;
  }
}

// ------------------------------------------------------------------ selection + picking
const ray = new THREE.Raycaster();
const ndc = new THREE.Vector2();
function hit(ev) {
  const r = canvas.getBoundingClientRect();
  ndc.set(((ev.clientX - r.left) / r.width) * 2 - 1, -((ev.clientY - r.top) / r.height) * 2 + 1);
  ray.setFromCamera(ndc, camera);
  const vis = [];
  root.traverse((o) => { if (o.isMesh) { let p = o, v = true; while (p) { if (!p.visible) v = false; p = p.parent; } if (v) vis.push(o); } });
  return ray.intersectObjects(vis, false)[0];
}

let down = null;
canvas.addEventListener('pointerdown', (e) => { down = [e.clientX, e.clientY]; });
canvas.addEventListener('pointerup', (e) => {
  if (!down || Math.hypot(e.clientX - down[0], e.clientY - down[1]) > 4) return;
  const h = hit(e);
  if (pickMode !== null) {
    if (h) samplePick(h);
    return;
  }
  if (h) selectMaterial(h.object.userData.mid);
});
canvas.addEventListener('pointermove', (e) => {
  if (e.buttons) return;
  const h = hit(e);
  $('#hover').textContent = h ? `${partLabel(h.object.userData.part)} · ${matInfo.get(h.object.userData.mid)?.name || h.object.userData.mid}` : '';
  canvas.style.cursor = h ? (pickMode !== null ? 'crosshair' : 'pointer') : '';
});
window.addEventListener('keydown', (e) => { if (e.key === 'Escape') setPick(null); });

function setPick(i) {
  pickMode = i;
  $('#pickHint').classList.toggle('hidden', i === null);
}

function samplePick(h) {
  const mid = h.object.userData.mid;
  if (mid !== selected) {
    setStatus(`That is ${matInfo.get(mid)?.name || mid}: sample on ${matInfo.get(selected)?.name || selected} (the selected material)`, true);
    return;
  }
  const e = matCache.get(mid);
  if (!e.img || !h.uv) { setStatus('texture not loaded yet', true); return; }
  const ed = matEdit(mid, true);
  const raw = sampleTex(e.img, h.uv);
  const before = applyLayers(ed.layers.slice(0, pickMode), raw); // what this layer sees
  ed.layers[pickMode].src = before;
  setPick(null);
  setStatus('');
  syncUniforms(mid);
  renderLayers();
}

function selectMaterial(mid) {
  for (const e of matCache.values()) e.selected = false;
  selected = mid;
  if (matCache.has(mid)) matCache.get(mid).selected = true;
  selectedAt = (performance.now() - t0) / 1000;
  setPick(null);
  showMaterial();
  renderParts();
}

// ------------------------------------------------------------------ material panel
const toHex = (c) => '#' + c.map((v) => Math.round(clamp01(v) * 255).toString(16).padStart(2, '0')).join('');
const fromHex = (s) => { const m = /^#?([0-9a-f]{6})$/i.exec(s.trim()); return m ? [0, 2, 4].map((i) => parseInt(m[1].substr(i, 2), 16) / 255) : null; };

function showMaterial() {
  const info = selected && matInfo.get(selected);
  $('#noSel').classList.toggle('hidden', !!info);
  $('#sel').classList.toggle('hidden', !info);
  if (!info) return;
  $('#matName').textContent = info.name || selected;
  const users = partObjects.filter((o) => o.part.materials.includes(selected)).map((o) => partLabel(o.part));
  $('#matMeta').innerHTML = `Used by: ${[...new Set(users)].join(', ') || '—'}<br>Template: ${info.template || '—'}<br>id ${selected}`;
  const hair = /^CHR_Hair/i.test(info.template);
  $('#colourHint').textContent = hair
    ? 'Hair textures are masks, not colour: change Hair Color / Hair Color 2 under Material values instead.'
    : info.diffuse
    ? 'Recolours the diffuse texture, keeping its shading and detail. Every piece using this material changes.'
    : 'This material has no diffuse texture, so it cannot be recoloured.';
  $('#addLayer').disabled = !info.diffuse || hair;
  $('#shineSec').classList.toggle('hidden', !info.specular);
  const ed = matEdit(selected, false);
  $('#shine').value = ed ? ed.shine : 1;
  $('#shineOut').textContent = (+$('#shine').value).toFixed(2);
  renderLayers();
  renderParams();
}

function renderLayers() {
  const box = $('#layers');
  box.innerHTML = '';
  const ed = matEdit(selected, false);
  if (!ed) return;
  ed.layers.forEach((l, i) => box.append(layerUI(l, i)));
  $('#addLayer').disabled = ed.layers.length >= MAX_LAYERS || !matInfo.get(selected)?.diffuse || /^CHR_Hair/i.test(matInfo.get(selected)?.template);
}

function drawWheel(cv, sel) {
  const ctx = cv.getContext('2d');
  const W = cv.width, R = W / 2;
  const img = ctx.createImageData(W, W);
  for (let y = 0; y < W; y++) for (let x = 0; x < W; x++) {
    const dx = x - R + 0.5, dy = y - R + 0.5, d = Math.hypot(dx, dy) / R;
    const i = (y * W + x) * 4;
    if (d > 1) { img.data[i + 3] = 0; continue; }
    const h = (Math.atan2(dy, dx) / (2 * Math.PI) + 1) % 1;
    const c = hsv2rgb([h, d, sel[2]]);
    img.data[i] = c[0] * 255; img.data[i + 1] = c[1] * 255; img.data[i + 2] = c[2] * 255;
    img.data[i + 3] = d > 0.985 ? (1 - d) / 0.015 * 255 : 255;
  }
  ctx.putImageData(img, 0, 0);
  const a = sel[0] * 2 * Math.PI, px = R + Math.cos(a) * sel[1] * R, py = R + Math.sin(a) * sel[1] * R;
  ctx.lineWidth = 2.5;
  ctx.strokeStyle = sel[2] > 0.55 ? '#000' : '#fff';
  ctx.beginPath(); ctx.arc(px, py, 7, 0, 7); ctx.stroke();
}

function layerUI(l, i) {
  const el = $('#layerTpl').content.firstElementChild.cloneNode(true);
  const q = (s) => el.querySelector(s);
  const changed = () => { syncUniforms(selected); refresh(); };
  const refresh = () => {
    el.querySelectorAll('.range-only').forEach((n) => n.classList.toggle('hidden', l.mode !== 'range'));
    q('.swatch.src').style.background = toHex(l.src);
    q('.swatch.dst').style.background = toHex(l.dst);
    if (document.activeElement !== q('.hex')) q('.hex').value = toHex(l.dst);
    const hsv = rgb2hsv(l.dst);
    q('.val').value = hsv[2];
    drawWheel(q('.wheel'), hsv);
    for (const [c, k] of [['.tol', 'tolerance'], ['.soft', 'softness'], ['.str', 'strength']]) {
      q(c).value = l[k];
      q(c).nextElementSibling.textContent = (+l[k]).toFixed(2);
    }
  };
  q('.mode').value = l.mode;
  q('.mode').onchange = () => {
    l.mode = q('.mode').value;
    if (l.mode === 'all') { const m = matInfo.get(selected)?.mean; if (m) l.src = m.slice(); }
    changed();
  };
  q('.del').onclick = () => { matEdit(selected).layers.splice(i, 1); pruneEdit(selected); syncUniforms(selected); renderLayers(); };
  q('.pick').onclick = () => setPick(pickMode === i ? null : i);
  const wheel = q('.wheel');
  const wheelAt = (ev) => {
    const r = wheel.getBoundingClientRect();
    const dx = (ev.clientX - r.left) / r.width * 2 - 1, dy = (ev.clientY - r.top) / r.height * 2 - 1;
    const hsv = rgb2hsv(l.dst);
    const v = hsv[2] < 0.02 ? 0.5 : hsv[2];
    l.dst = hsv2rgb([(Math.atan2(dy, dx) / (2 * Math.PI) + 1) % 1, Math.min(1, Math.hypot(dx, dy)), v]);
    changed();
  };
  wheel.addEventListener('pointerdown', (ev) => { wheel.setPointerCapture(ev.pointerId); wheelAt(ev); });
  wheel.addEventListener('pointermove', (ev) => { if (ev.buttons) wheelAt(ev); });
  q('.val').oninput = () => { const hsv = rgb2hsv(l.dst); hsv[2] = +q('.val').value; l.dst = hsv2rgb(hsv); changed(); };
  q('.hex').onchange = () => { const c = fromHex(q('.hex').value); if (c) { l.dst = c; changed(); } };
  q('.tol').oninput = () => { l.tolerance = +q('.tol').value; changed(); };
  q('.soft').oninput = () => { l.softness = +q('.soft').value; changed(); };
  q('.str').oninput = () => { l.strength = +q('.str').value; changed(); };
  refresh();
  return el;
}

$('#addLayer').onclick = () => {
  const info = matInfo.get(selected);
  if (!info) return;
  const ed = matEdit(selected, true);
  const mean = info.mean || [0.5, 0.5, 0.5];
  const first = ed.layers.length === 0;
  ed.layers.push({ mode: first ? 'all' : 'range', src: mean.slice(), dst: mean.slice(), tolerance: 0.12, softness: 0.08, strength: 1 });
  syncUniforms(selected);
  renderLayers();
  if (!first) setPick(ed.layers.length - 1);
};

$('#shine').oninput = () => {
  const ed = matEdit(selected, true);
  ed.shine = +$('#shine').value;
  $('#shineOut').textContent = ed.shine.toFixed(2);
  pruneEdit(selected);
  syncUniforms(selected);
};

$('#resetMat').onclick = () => { delete project.materials[selected]; syncUniforms(selected); showMaterial(); };

function renderParams() {
  const box = $('#params');
  box.innerHTML = '';
  const info = matInfo.get(selected);
  if (!info.params.length) { box.innerHTML = '<p class="hint">No numeric values in this material.</p>'; return; }
  const p0 = document.createElement('p');
  p0.className = 'hint';
  p0.textContent = 'Written into the material on export. The preview shows Hair Color and Skin Color (approximately); check the rest in game.';
  box.append(p0);
  for (const p of info.params) {
    const cur = () => matEdit(selected, false)?.params[p.key] || p.value;
    const set = (v) => {
      const ed = matEdit(selected, true);
      if (v.every((x, i) => Math.abs(x - p.value[i]) < 1e-6)) delete ed.params[p.key]; else ed.params[p.key] = v;
      pruneEdit(selected);
      syncUniforms(selected);
      row.classList.toggle('edited', !!matEdit(selected, false)?.params[p.key]);
    };
    const row = document.createElement('div');
    row.className = 'param';
    row.innerHTML = `<div class="pn"><span>${p.name.startsWith('0x') || /^[0-9a-f]{8}$/.test(p.name) ? 'Unnamed value' : p.name}</span><span class="k">${p.key}</span></div>`;
    if (p.color) {
      const cr = document.createElement('div');
      cr.className = 'colorrow';
      const ci = document.createElement('input');
      ci.type = 'color';
      ci.value = toHex(cur().slice(0, 3));
      ci.oninput = () => { const c = fromHex(ci.value); const v = cur().slice(); v[0] = c[0]; v[1] = c[1]; v[2] = c[2]; set(v); vec.querySelectorAll('input').forEach((x, i) => (x.value = v[i].toFixed(3))); };
      cr.append(ci);
      row.append(cr);
    }
    if (p.n === 1) {
      const sr = document.createElement('div');
      sr.className = 'slider-row';
      const max = Math.max(2, Math.abs(p.value[0]) * 3);
      sr.innerHTML = `<span>Value</span><input type="range" min="${Math.min(0, p.value[0])}" max="${max}" step="0.001"><output></output>`;
      const r = sr.querySelector('input'), o = sr.querySelector('output');
      r.value = cur()[0]; o.textContent = (+r.value).toFixed(3);
      r.oninput = () => { set([+r.value]); o.textContent = (+r.value).toFixed(3); };
      row.append(sr);
    }
    const vec = document.createElement('div');
    vec.className = 'vec';
    if (p.n > 1) {
      cur().forEach((x, i) => {
        const inp = document.createElement('input');
        inp.type = 'number'; inp.step = '0.01'; inp.value = x.toFixed(3);
        inp.onchange = () => { const v = cur().slice(); v[i] = +inp.value; set(v); };
        vec.append(inp);
      });
      row.append(vec);
    }
    box.append(row);
  }
}

// ------------------------------------------------------------------ top bar
function modName() {
  return $('#modname').value.replace(/[^A-Za-z0-9]/g, '');
}

function modal(html) {
  $('#modalContent').innerHTML = html;
  $('#modal').classList.remove('hidden');
}
$('#modalClose').onclick = () => $('#modal').classList.add('hidden');

const esc = (s) => String(s).replace(/[&<>]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;' })[c]);

function readFields() {
  project.name = modName();
  project.new_slot = $('#newslot').checked;
  project.slot_title = $('#slottitle').value.trim();
  project.slot_desc = $('#slotdesc').value.trim();
}

$('#save').onclick = async () => {
  readFields();
  if (!project.name) { setStatus('Name the mod first', true); $('#modname').focus(); return; }
  try {
    const r = await api('/api/save', project);
    setStatus('Saved ' + r.saved);
    loadProjectList();
  } catch (e) { setStatus(e.message, true); }
};

$('#export').onclick = async () => {
  readFields();
  if (!project.name) { setStatus('Name the mod first', true); $('#modname').focus(); return; }
  setStatus('Exporting…');
  $('#export').disabled = true;
  try {
    const r = await api('/api/export', project);
    const checks = r.checks.map(([t, ok]) => `<div class="check"><span class="${ok ? 'y' : 'n'}">${ok ? '✓' : '✗'}</span><span>${esc(t)}</span></div>`).join('');
    modal(`<h2>${r.ok ? 'Exported' : 'Export finished with failed checks'}</h2>
      <p class="hint">${esc(r.forge)}<br>${(r.bytes / 1048576).toFixed(1)} MB · ${project.new_slot ? 'new slot' : 'overrides'} ${r.datafiles.map(esc).join(', ')}</p>
      <h3>Checks (the mod re-read through the game-data reader)</h3>${checks}
      ${r.notes.length ? '<h3>Notes</h3><pre>' + r.notes.map(esc).join('\n') + '</pre>' : ''}
      <p class="hint">Install copies it to the Community Patches game folder's Mods folder. The game must be closed.</p>`);
    setStatus(r.ok ? 'Exported' : 'Export: some checks failed', !r.ok);
    await api('/api/save', project).catch(() => {});
  } catch (e) {
    setStatus(e.message, true);
    modal(`<h2>Export failed</h2><pre class="err">${esc(e.message)}</pre>`);
  } finally {
    $('#export').disabled = false;
  }
};

$('#install').onclick = async () => {
  const n = modName();
  if (!n) { setStatus('Name the mod first', true); return; }
  const st = await api('/api/status');
  if (st.game_running) { setStatus('AC4 is running: close it before installing', true); return; }
  if (!st.modpackages) { setStatus('No Community Patches ModPackages in ' + st.install_target, true); return; }
  if (!confirm(`Copy the exported "${n}" into\n${st.install_target}\\Mods\\${n} ?\n\nAn existing copy there is backed up first.`)) return;
  try {
    const r = await api('/api/install', { name: n });
    setStatus('Installed to ' + r.installed + (r.backup ? ' (old copy backed up)' : ''));
  } catch (e) { setStatus(e.message, true); }
};

async function loadProjectList() {
  const v = await api('/api/projects').catch(() => []);
  const s = $('#projects');
  s.innerHTML = '<option value="">Open project…</option>' + v.map((n) => `<option>${esc(n)}</option>`).join('');
}
$('#projects').onchange = async () => {
  const n = $('#projects').value;
  if (!n) return;
  try {
    const p = await api('/api/project?name=' + encodeURIComponent(n));
    project = Object.assign(newProject(p.base_outfit), p);
    for (const ed of Object.values(project.materials)) { ed.layers ||= []; ed.params ||= {}; ed.shine ??= 1; }
    $('#modname').value = p.name;
    $('#newslot').checked = !!p.new_slot;
    $('#slottitle').value = p.slot_title || '';
    $('#slotdesc').value = p.slot_desc || '';
    $('#base').value = p.base_outfit;
    for (const mid of matCache.keys()) syncUniforms(mid);
    await loadBase(p.base_outfit, true);
    for (const mid of matCache.keys()) syncUniforms(mid);
    renderSourceParts();
  } catch (e) { setStatus(e.message, true); }
  $('#projects').value = '';
};

$('#base').onchange = () => {
  if ((project.adds.length || Object.keys(project.materials).length || project.removes.length) && !confirm('Switch outfit? Unsaved changes to this one are dropped.')) {
    $('#base').value = project.base_outfit;
    return;
  }
  loadBase($('#base').value, false).then(renderSourceParts);
};
$('#srcOutfit').onchange = renderSourceParts;
$('#showAlt').onchange = applyVisibility;
$('#resetView').onclick = () => { userMoved = false; frame(); };

// ------------------------------------------------------------------ start
(async () => {
  try {
    const outfits = await api('/api/outfits');
    const opts = outfits.map((n) => `<option value="${esc(n)}">${esc(n.replace(/^CHR_P_EdwardKenway_?/, '') || n)}</option>`).join('');
    $('#base').innerHTML = opts;
    $('#srcOutfit').innerHTML = opts;
    const def = outfits.find((n) => /TemplarArmor$/.test(n)) || outfits[0];
    $('#base').value = def;
    $('#srcOutfit').value = outfits.find((n) => /EdwardKenway$|_Default$/.test(n)) || outfits[0];
    loadProjectList();
    await loadBase(def, false);
    renderSourceParts();
  } catch (e) {
    setStatus(e.message, true);
  }
})();

window.studio = { project: () => project, selectMaterial, partObjects, camera, controls, renderer, scene };
