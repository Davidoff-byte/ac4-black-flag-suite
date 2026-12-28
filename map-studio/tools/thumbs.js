// Renders one picture per catalog row with Map Studio's own mesh/material API (run on the studio page, port 8748).
import * as THREE from 'three';
const S = 'http://127.0.0.1:8749', N = 192;
const api = async (p) => { const r = await fetch(p); if (!r.ok) throw new Error(p); return (r.headers.get('Content-Type') || '').includes('json') ? r.json() : r.arrayBuffer(); };
const canvas = document.createElement('canvas'); canvas.width = canvas.height = N;
const renderer = new THREE.WebGLRenderer({ canvas, antialias: true, alpha: true, preserveDrawingBuffer: true });
renderer.setClearColor(0x000000, 0);
const scene = new THREE.Scene();
scene.add(new THREE.HemisphereLight(0xe4f1ff, 0x7a6a50, 1.9));
const sun = new THREE.DirectionalLight(0xfff0d0, 2.4); sun.position.set(-40, 80, 60); scene.add(sun);
const camera = new THREE.PerspectiveCamera(30, 1, 0.05, 5000);
const loader = new THREE.TextureLoader();
const tex = (url) => new Promise((ok) => loader.load(url, ok, undefined, () => ok(null)));
async function geos(from, id) {
  const b = await api(`/api/mesh?map=${from}&id=${id}`), d = new DataView(b), n = d.getUint32(0, true), out = []; let o = 4;
  for (let i = 0; i < n; i++) {
    const v = d.getUint32(o, true), k = d.getUint32(o + 4, true); o += 8;
    const g = new THREE.BufferGeometry(), f = (c) => { const a = new Float32Array(b, o, v * c); o += v * c * 4; return new THREE.BufferAttribute(a, c); };
    g.setAttribute('position', f(3)); g.setAttribute('normal', f(3)); g.setAttribute('uv', f(2));
    g.setIndex(new THREE.BufferAttribute(new Uint32Array(b, o, k), 1)); o += k * 4; out.push(g);
  }
  return out;
}
async function one(kind, from, cell, id, name, look) {
  // a quest item's picture is of its look (the spawner itself has no model): saved under the look's id
  const item = await api(look ? `/api/look?map=${from}&id=0x${look}` : `/api/prop?map=${from}&cell=${cell}&id=0x${id}`); if (look) id = look;
  const g = new THREE.Group(); g.rotation.x = -Math.PI / 2;
  for (const p of item.parts) {
    const gs = await geos(from, p.mesh).catch(() => []);
    for (const [i, geo] of gs.entries()) {
      const mid = p.mats[i] || p.mats[0] || '';
      const m = new THREE.MeshLambertMaterial({ color: 0xa89f8c, side: THREE.DoubleSide, alphaTest: 0.4 });
      if (mid) { const t = await tex(`/api/mat?v=2&map=${from}&id=${mid}`); if (t) { t.flipY = false; t.wrapS = t.wrapT = THREE.RepeatWrapping; t.colorSpace = THREE.SRGBColorSpace; m.map = t; m.color.set(0xffffff); } }
      const mesh = new THREE.Mesh(geo, m); mesh.matrixAutoUpdate = false; mesh.matrix.fromArray(p.m); g.add(mesh);
    }
  }
  if (!g.children.length) return false;
  scene.add(g); g.updateMatrixWorld(true);
  const box = new THREE.Box3().setFromObject(g), c = box.getCenter(new THREE.Vector3()), r = box.getBoundingSphere(new THREE.Sphere()).radius || 1;
  const dir = new THREE.Vector3(1, 0.75, 1.15).normalize(), dist = r / Math.sin(THREE.MathUtils.degToRad(15)) * 1.02;
  camera.position.copy(c).addScaledVector(dir, dist); camera.near = dist / 100; camera.far = dist * 4; camera.updateProjectionMatrix(); camera.lookAt(c);
  renderer.render(scene, camera);
  await fetch(S, { method: 'POST', mode: 'no-cors', headers: { 'Content-Type': 'text/plain' }, body: `${id} ${canvas.toDataURL('image/png')}` });
  scene.remove(g); g.traverse((o) => { if (o.geometry) o.geometry.dispose(); if (o.material) { o.material.map?.dispose(); o.material.dispose(); } });
  return true;
}
export async function run(limit = 1e9) {
  const have = new Set((await (await fetch(`${S}/have`)).text()).split('\n'));
  const rows = (await (await fetch(`${S}/catalog.txt`)).text()).split('\n').filter(Boolean).map((l) => l.split('\t')).filter((r) => !have.has(r[3]));
  let ok = 0, bad = 0;
  window.thumbState = { total: rows.length, ok, bad };
  for (const r of rows.slice(0, limit)) {
    try { (await one(r[0], r[1] || 'CaribbeanSea', r[2], r[3], r[4])) ? ok++ : bad++; } catch (e) { bad++; }
    window.thumbState = { total: rows.length, ok, bad, last: r[4] };
  }
  return window.thumbState;
}

// Size of each object (object frame, Z up): "HEXID r zmin zmax" to MapCreator/radii.txt, for the in-game picture preview.
export async function radii() {
  const rows = (await (await fetch(`${S}/catalog.txt`)).text()).split('\n').filter(Boolean).map((l) => l.split('\t'));
  let ok = 0, bad = 0;
  for (const r of rows) {
    try {
      const from = r[1] || 'CaribbeanSea', item = await api(`/api/prop?map=${from}&cell=${r[2]}&id=0x${r[3]}`);
      const box = new THREE.Box3();
      for (const p of item.parts) for (const geo of await geos(from, p.mesh).catch(() => [])) { geo.computeBoundingBox(); const b = geo.boundingBox.clone().applyMatrix4(new THREE.Matrix4().fromArray(p.m)); box.union(b); geo.dispose(); }
      if (box.isEmpty()) { bad++; continue; }
      const r0 = box.getBoundingSphere(new THREE.Sphere()).radius;
      await fetch(`${S}/radius`, { method: 'POST', mode: 'no-cors', headers: { 'Content-Type': 'text/plain' }, body: `${r[3]} ${r0.toFixed(3)} ${box.min.z.toFixed(3)} ${box.max.z.toFixed(3)}` });
      ok++;
    } catch (e) { bad++; }
    window.radState = { ok, bad, total: rows.length };
  }
  return window.radState;
}

// Full box for the given catalog ids: "HEXID xmin xmax ymin ymax zmin zmax" to MapCreator/boxes.txt.
export async function boxes(ids) {
  const rows = (await (await fetch(`${S}/catalog.txt`)).text()).split('\n').filter(Boolean).map((l) => l.split('\t')).filter((r) => ids.includes(r[3]));
  let ok = 0;
  for (const r of rows) {
    try {
      const from = r[1] || 'CaribbeanSea', item = await api(`/api/prop?map=${from}&cell=${r[2]}&id=0x${r[3]}`);
      const box = new THREE.Box3();
      for (const p of item.parts) for (const geo of await geos(from, p.mesh).catch(() => [])) { geo.computeBoundingBox(); box.union(geo.boundingBox.clone().applyMatrix4(new THREE.Matrix4().fromArray(p.m))); geo.dispose(); }
      if (box.isEmpty()) continue;
      const f = (v) => v.toFixed(2);
      await fetch(`${S}/box`, { method: 'POST', mode: 'no-cors', headers: { 'Content-Type': 'text/plain' }, body: `${r[3]} ${f(box.min.x)} ${f(box.max.x)} ${f(box.min.y)} ${f(box.max.y)} ${f(box.min.z)} ${f(box.max.z)}` });
      ok++;
    } catch (e) {}
  }
  return ok;
}

// Gray silhouettes for the in-game preview: each catalog object's biggest triangles (at most 1500, object frame, Z up)
// to MapCreator/sil/<HEXID>.bin as u32 count + count x 9 f32.
export async function sils(skip = []) {
  const rows = (await (await fetch(`${S}/catalog.txt`)).text()).split('\n').filter(Boolean).map((l) => l.split('\t')).filter((r) => !skip.includes(r[3]));
  let ok = 0, bad = 0;
  for (const r of rows) {
    try {
      const from = r[1] || 'CaribbeanSea', item = await api(`/api/prop?map=${from}&cell=${r[2]}&id=0x${r[3]}`);
      const tris = [];
      for (const p of item.parts) {
        const m = new THREE.Matrix4().fromArray(p.m), a = new THREE.Vector3(), b = new THREE.Vector3(), c = new THREE.Vector3();
        for (const geo of await geos(from, p.mesh).catch(() => [])) {
          const pos = geo.getAttribute('position'), idx = geo.getIndex();
          for (let i = 0; i + 2 < idx.count; i += 3) {
            a.fromBufferAttribute(pos, idx.getX(i)).applyMatrix4(m); b.fromBufferAttribute(pos, idx.getX(i + 1)).applyMatrix4(m); c.fromBufferAttribute(pos, idx.getX(i + 2)).applyMatrix4(m);
            const area = new THREE.Vector3().subVectors(b, a).cross(new THREE.Vector3().subVectors(c, a)).length();
            tris.push([area, a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z]);
          }
          geo.dispose();
        }
      }
      if (!tris.length) { bad++; continue; }
      tris.sort((x, y) => y[0] - x[0]);
      const keep = tris.slice(0, 1500), buf = new ArrayBuffer(4 + keep.length * 36), dv = new DataView(buf);
      dv.setUint32(0, keep.length, true);
      keep.forEach((t, i) => { for (let k = 0; k < 9; k++) dv.setFloat32(4 + i * 36 + k * 4, t[k + 1], true); });
      let bin = ''; const u8 = new Uint8Array(buf); for (let i = 0; i < u8.length; i += 8192) bin += String.fromCharCode.apply(null, u8.subarray(i, i + 8192));
      await fetch(`${S}/sil`, { method: 'POST', mode: 'no-cors', headers: { 'Content-Type': 'text/plain' }, body: `${r[3]} ${btoa(bin)}` });
      ok++;
    } catch (e) { bad++; }
    window.silState = { ok, bad, total: rows.length };
  }
  return window.silState;
}

// Quest items: one picture per look listed in life.txt ("quest\tcell\tid\tname\tlook"), saved as pics/<LOOK>.png.
export async function looks(from = 'CaribbeanSea') {
  const have = new Set((await (await fetch(`${S}/have`)).text()).split('\n'));
  const rows = (await (await fetch(`${S}/life.txt`)).text()).split('\n').map((l) => l.split('\t')).filter((r) => r[0] === 'quest' && r[4] && !have.has(r[4].trim()));
  let ok = 0, bad = 0;
  for (const r of rows) { try { (await one('quest', from, r[1], r[2], r[3], r[4].trim())) ? ok++ : bad++; } catch (e) { bad++; } }
  return { total: rows.length, ok, bad };
}

// Whole buildings (tools/mkbuildings.py): one picture each, put together from the pieces the game will place. Served as /buildings.json.
export async function buildings(from = 0, to = 1e9) {
  const list = (await (await fetch(`${S}/buildings.json`)).json()).slice(from, to), have = new Set((await (await fetch(`${S}/have`)).text()).split('\n'));
  const props = new Map(), meshes = new Map(), mats = new Map(); let ok = 0; const bad = [];
  const material = (map, mid) => { const k = `${map} ${mid}`; if (!mats.has(k)) mats.set(k, (async () => {
    const m = new THREE.MeshLambertMaterial({ color: 0xa89f8c, side: THREE.DoubleSide, alphaTest: 0.4 }), t = mid ? await tex(`/api/mat?v=2&map=${map}&id=${mid}`) : null;
    if (t) { t.flipY = false; t.wrapS = t.wrapT = THREE.RepeatWrapping; t.colorSpace = THREE.SRGBColorSpace; m.map = t; m.color.set(0xffffff); } return m; })()); return mats.get(k); };
  for (const b of list) {
    if (have.has(b.id)) { ok++; continue; }
    try {
      const g = new THREE.Group(); g.rotation.x = -Math.PI / 2; let missing = 0;
      for (const q of b.parts) {
        const k = `${q.from} ${q.id}`; if (!props.has(k)) props.set(k, api(`/api/prop?map=${q.from}&cell=${q.cell}&id=0x${q.id}`).catch(() => null));
        const item = await props.get(k); if (!item || !item.parts.length) { missing++; continue; }
        const at = new THREE.Matrix4().fromArray(q.m);
        for (const p of item.parts) { const mk = `${q.from} ${p.mesh}`; if (!meshes.has(mk)) meshes.set(mk, geos(q.from, p.mesh).catch(() => []));
          for (const [i, geo] of (await meshes.get(mk)).entries()) { const mesh = new THREE.Mesh(geo, await material(q.from, p.mats[i] || p.mats[0] || '')); mesh.matrixAutoUpdate = false; mesh.matrix.multiplyMatrices(at, new THREE.Matrix4().fromArray(p.m)); g.add(mesh); } }
      }
      if (!g.children.length || missing) bad.push(`${b.name}: ${missing} parts without a picture`);
      if (g.children.length) {
        scene.add(g); g.updateMatrixWorld(true);
        const box = new THREE.Box3().setFromObject(g), c = box.getCenter(new THREE.Vector3()), r = box.getBoundingSphere(new THREE.Sphere()).radius || 1, dist = r / Math.sin(THREE.MathUtils.degToRad(15)) * 0.9;
        const shoot = async (x, z, name) => { camera.position.copy(c).addScaledVector(new THREE.Vector3(x, 0.6, z).normalize(), dist); camera.near = dist / 100; camera.far = dist * 4; camera.updateProjectionMatrix(); camera.lookAt(c); renderer.render(scene, camera);
          await fetch(S, { method: 'POST', mode: 'no-cors', headers: { 'Content-Type': 'text/plain' }, body: `${name} ${canvas.toDataURL('image/png')}` }); };
        await shoot(1, 1.15, b.id); await shoot(-1, -1.15, `${b.id}B`); scene.remove(g); ok++;   // B: from behind, to check it by eye
      }
    } catch (e) { bad.push(`${b.name}: ${e.message}`); }
    window.bldState = { ok, bad, total: list.length, last: b.name };
  }
  return window.bldState = { ok, bad, total: list.length, done: true };
}
