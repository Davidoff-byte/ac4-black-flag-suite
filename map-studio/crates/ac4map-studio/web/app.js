// AC4 Map Studio page. World data is Z-up metres, as in the game; `root` turns it for three.js.
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { Land, EMPTY } from '/land.js';
import { quests as makeQuests, EXTRA } from '/quests.js';

const $ = (s) => document.querySelector(s);
async function api(path, body) {
  const r = await fetch(path, body === undefined ? {} : { method: 'POST', body: JSON.stringify(body) });
  const v = (r.headers.get('Content-Type') || '').includes('json') ? await r.json() : await r.arrayBuffer();
  if (!r.ok) throw new Error(v.error || `error ${r.status}`);
  return v;
}
// Messages float over the view: news goes after 6 s, an error stays until clicked.
let sayTimer = 0;
function say(t, err) {
  const st = $('#status'); clearTimeout(sayTimer);
  st.textContent = t || ''; st.classList.toggle('err', !!err); st.hidden = !t;
  if (t && !err) sayTimer = setTimeout(() => { st.hidden = true; }, 6000);
}
$('#status').onclick = () => { $('#status').hidden = true; };
// A load that a newer one replaced stops quietly.
class Stale extends Error {}
const guard = (f) => async (...a) => { try { await f(...a); } catch (e) { if (!(e instanceof Stale)) say(e.message, true); } };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
// While a map opens or builds, the header's controls wait.
let cpReady = true;
function lock(on) { for (const c of document.querySelectorAll('header button, header select, header input')) c.disabled = on || (c.id === 'remove' && !inGame()) || (c.id === 'install' && !cpReady); }
const nice = (n) => n.replace(/^(GEN|CIT|HAV|KIN|CAR|NAV)_/, '').replace(/_?\d+[A-Za-z]?(_\d+)?$/, '').replace(/_/g, ' ').replace(/([a-z])([A-Z])/g, '$1 $2').trim() || n;
// What the spawner objects are called on the page.
const KINDS = { prop: 'Props', weapon: 'Weapons', water: 'Water', building: 'Buildings', guard: 'Guards', animal: 'Animals', people: 'People', birds: 'Birds and fish', loot: 'Treasure', thing: 'Powder kegs', ship: 'Ships', boat: 'Travel boats', quest: 'Quest items' };
const COLOURS = { start: 0x35c9d8, guard: 0xd8452e, animal: 0x8a5a2b, people: 0x3f7fd0, birds: 0xe8e8e8, thing: 0xb02a1a, ship: 0xf2a33a, quest: 0xffe08a };
/// "HAV_House_668_02A_2" -> what kind of building it is.
const BIG = { CAT: 'Cathedral', BAS: 'Church with bell tower', CHU: 'Church', Church: 'Church with tower', CAS: 'Castle', RAM: 'City wall', GOV: 'Governor’s house' };
// Objects that get a list of their own.
const WEAPONS = /CHR_W_|Gun_?Rack|GunCrate|MusketCrate|_Cannon|CannonBall|WeaponCargo|Armory|Gunpowder|PowderReserve/i, WATER = /Water(?!Wheel|Entrance)|WaterPlane|_River_|Lagoon|Fountain/i;
const listOf = (p) => p.kind !== 'prop' ? p.kind : WEAPONS.test(p.name) ? 'weapon' : WATER.test(p.name) && !/Stairs|Ruins_Column|BundleEarth/.test(p.name) ? 'water' : 'prop';
function house(n) {
  const w = n.split('_'); if (w.at(-2) === 'whole') return BIG[w[1]] || nice(w[1]);
  return (n.match(/Ware ?HouseExt|Barrack|Port ?Shack|Pig ?Shed|Church/) || []).map((x) => ({ WareHouseExt: 'Warehouse annex', Barrack: 'Barracks', PortShack: 'Port shack', PigShed: 'Pig shed', Church: 'Chapel' })[x])[0]
    || (/WareHouse/i.test(n) ? 'Warehouse' : /Corner/.test(n) ? 'Corner house' : /HouseCourt|HouseExt/.test(n) ? 'House annex' : /_R_House/.test(n) ? 'Rich house' : /_P_House/.test(n) ? 'Poor house' : /House/.test(n) ? 'Town house' : nice(n.replace(/_\d+$/, '')));
}
function label(it) {
  const k = it.kind, n = it.name.replace(/_MapStudio.*$/, '').replace(/_NG$/, '');
  if (k === 'quest' || k === 'start') return it.name;
  if (/CHR_W_/.test(n)) return nice(n.replace(/^.*CHR_W_/, '')) + ' to pick up';
  if (k === 'building') { const b = props.find((p) => p.kind === k && p.name === n); return house(n) + (b ? ` ${b.size.slice(0, 2).map(Math.round).join(' × ')} m` : ''); }
  if (k === 'boat') return it.place ? `Boat to ${it.place}` : 'Rowboat that takes you to another map';
  if (k === 'animal') return nice(n.replace('SimpleSpawner_', '')).replace(' Enclosed', ' (stays in a pen)');
  if (k === 'guard') {
    const side = /Spanish/.test(n) ? 'Spanish' : /British|English/.test(n) ? 'British' : /Pirate/.test(n) ? 'Pirate' : '';
    const who = n.replace(/^.*-Spawn_?/, '').replace(/(_\d+)+$/, '').replace(/_/g, ' ').replace(/([a-z])([A-Z])/g, '$1 $2').replace(/^Normal /, '').trim();
    return `${side} ${/GuardPost/.test(n) ? 'guard post' : 'patrol'}: ${who || 'mixed'}`.trim();
  }
  if (k === 'people') return nice(n.replace(/^(GEN|CIT|AC3|HAV|KIN)_/, '')).replace(/\b(CWL|SOC|ACGA|GEN|SPE|SSC|CON|NAV|BOS)\b ?/g, '').trim() || nice(n);
  if (k === 'birds') return nice(n).replace(/^Bulk (Amb |Bird )?/, '');
  if (k === 'thing') return 'Powder keg';
  if (k === 'loot') return 'Treasure chest';
  if (k === 'ship') {
    const type = { SCH: 'Schooner', BRG: 'Brig', GUN: 'Gunboat', FRG: 'Frigate', MOW: 'Man o’ war', FSH: 'Fishing boat' }[(n.match(/_(SCH|BRG|GUN|FRG|MOW|FSH)/) || [])[1]];
    const side = /SFleet/.test(n) ? 'Spanish ' : /BFleet/.test(n) ? 'British ' : '', rank = (n.match(/Rank0?(\d)/) || [])[1];
    return type ? `${side}${side ? type.toLowerCase() : type}${rank > 1 ? `, strength ${rank}` : ''}` : nice(n.replace(/^NAV_/, ''));
  }
  return nice(n);
}

// ---------------------------------------------------------------- state
let maps = [], map = null, cells = [], byName = new Map(), props = [];
// The document: everything the user changed. key = item id (retail) or "new<k>" (copy).
// { key, kind: 'move'|'add'|'hide', cell, src, srcCell, name, m: number[16] }
// A quest item is an 'add' with quest: { uid, name, word, goal, look, finish }. goals: id -> reales for having all its items.
// A boat has travel (where to: 'own:<map>' or a place of the game) and place (its name in the menu).
// A guard can have route: { points: [x, y, z, seconds], round } and mark, the number quests know him by.
let arrivals = [], extra = EXTRA(), tale = null, aiming = null; // the map's own quests and sky, what draws them (quests.js), and what a click on the map is for
let doc = new Map(), counter = 0, goals = new Map(), quests = { looks: [], words: [] };
const past = [], future = [];
const objects = new Map(); // key -> THREE.Group
const loaded = new Map(); // cell name -> Promise
let selected = null, placing = null;

// The ground: what it looks like now, and what the user changed about it (never altered, only replaced).
let land = null, terrain = EMPTY, shownTerrain = EMPTY;
const snap = () => ({ s: JSON.stringify([[...doc.values()], [...goals], extra]), t: terrain });
const same = (a, b) => a.s === b.s && a.t === b.t;
let before = null;
function begin() { before = snap(); }
function commit() {
  if (before !== null && !same(before, snap())) { past.push(before); if (past.length > 200) past.shift(); future.length = 0; }
  before = null; drawChanges();
}
function restore(to) {
  terrain = to.t; if (land && shownTerrain !== terrain) { land.load(terrain); shownTerrain = terrain; moveWalk(); }
  const [d, g0, x0] = JSON.parse(to.s); extra = x0 || EXTRA(); doc = new Map(d.map((e) => [e.key, e])); goals = new Map(g0);
  // only what came or went is built or taken away: with hundreds of plants, rebuilding all of them blinked and slowed
  for (const [k, g] of [...objects]) if (g.userData.added) { const e = doc.get(k); if (!e || e.kind !== 'add' || g.userData.src !== srcKey(e)) { root.remove(g); objects.delete(k); } }
  for (const g of objects.values()) applyDoc(g);
  for (const e of doc.values()) if (e.kind === 'add' && !objects.has(e.key)) spawn(e).catch((x) => say(x.message, true));
  select(selected); drawChanges();
}
function undo() { if (past.length) { future.push(snap()); restore(past.pop()); } }
function redo() { if (future.length) { past.push(snap()); restore(future.pop()); } }

// ---------------------------------------------------------------- scene
const canvas = $('#view');
const renderer = new THREE.WebGLRenderer({ canvas, antialias: true });
renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
const scene = new THREE.Scene();
scene.background = new THREE.Color(0x9fc1cc);
scene.fog = new THREE.Fog(0x9fc1cc, 150, 420);
const camera = new THREE.PerspectiveCamera(55, 1, 0.2, 900);
const orbit = new OrbitControls(camera, canvas);
orbit.enableDamping = true; orbit.dampingFactor = 0.15; orbit.maxPolarAngle = Math.PI * 0.495; orbit.maxDistance = 250;
scene.add(new THREE.HemisphereLight(0xe4f1ff, 0x7a6a50, 1.9));
const sun = new THREE.DirectionalLight(0xfff0d0, 2.2); sun.position.set(60, 120, 40); scene.add(sun);
const root = new THREE.Group(); root.rotation.x = -Math.PI / 2; root.updateMatrixWorld(true); scene.add(root);
const sea = new THREE.Mesh(new THREE.PlaneGeometry(6000, 6000), new THREE.MeshLambertMaterial({ color: 0x2f7f86, transparent: true, opacity: 0.85 }));
root.add(sea);
const box = new THREE.Box3Helper(new THREE.Box3(), 0xffc94d); box.visible = false; scene.add(box);
new ResizeObserver(() => {
  const w = canvas.clientWidth, h = canvas.clientHeight; if (!w || !h) return;
  renderer.setSize(w, h, false); camera.aspect = w / h; camera.updateProjectionMatrix();
}).observe(canvas.parentElement);
const toWorld = (x, y, z) => new THREE.Vector3(x, z, -y);
const toGame = (v) => [v.x, -v.z, v.y];

const keys = new Set();
let last = performance.now(), miniAt = '';
renderer.setAnimationLoop(() => {
  const now = performance.now(), dt = Math.min(0.1, (now - last) / 1000); last = now;
  const f = new THREE.Vector3(); camera.getWorldDirection(f); f.y = 0; f.normalize();
  const r = new THREE.Vector3(-f.z, 0, f.x), go = new THREE.Vector3();
  if (keys.has('w')) go.add(f); if (keys.has('s')) go.sub(f); if (keys.has('d')) go.add(r); if (keys.has('a')) go.sub(r);
  if (go.lengthSq()) { go.setLength(dt * Math.max(8, orbit.getDistance())); camera.position.add(go); orbit.target.add(go); }
  orbit.update(); renderer.render(scene, camera);
  sea.position.set(orbit.target.x, -orbit.target.z, 0);
  const [x, y] = toGame(orbit.target), at = `${Math.round(x / 4)},${Math.round(y / 4)}`;
  if (brush.on && brush.at) useBrush(dt);
  if (map && at !== miniAt) { miniAt = at; drawMini(); around(x, y); }
});

// ---------------------------------------------------------------- data
const geos = new Map(), mats = new Map();
const mapId = () => { if (!map) throw new Stale(); return map.id; }; // no map while another one opens
function geometry(id, from = mapId()) {
  const k = `${from} ${id}`;
  if (!geos.has(k)) geos.set(k, api(`/api/mesh?map=${from}&id=${id}`).then((b) => {
    const d = new DataView(b), n = d.getUint32(0, true), out = []; let o = 4;
    for (let i = 0; i < n; i++) {
      const v = d.getUint32(o, true), k = d.getUint32(o + 4, true); o += 8;
      const g = new THREE.BufferGeometry(), f = (c) => { const a = new Float32Array(b, o, v * c); o += v * c * 4; return new THREE.BufferAttribute(a, c); };
      g.setAttribute('position', f(3)); g.setAttribute('normal', f(3)); g.setAttribute('uv', f(2));
      g.setIndex(new THREE.BufferAttribute(new Uint32Array(b, o, k), 1)); o += k * 4;
      g.computeBoundingSphere(); g.computeBoundingBox(); out.push(g);
    }
    return out;
  }).catch(() => { geos.delete(k); return []; })); // tried again next time (the server may have been busy)
  return geos.get(k);
}
const loader = new THREE.TextureLoader();
// solid: ground, whose colour maps keep something else than see-through in their alpha.
function material(id, solid, from = mapId()) {
  const k = `${from} ${id}${solid ? ' solid' : ''}`;
  if (!mats.has(k)) {
    const m = new THREE.MeshLambertMaterial({ color: solid ? 0x8a8a58 : 0xa89f8c, side: THREE.DoubleSide, alphaTest: solid ? 0 : 0.4 });
    mats.set(k, m);
    if (id) loader.load(`/api/mat?v=2&map=${from}&id=${id}`, (t) => {
      t.flipY = false; t.wrapS = t.wrapT = THREE.RepeatWrapping; t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4;
      m.map = t; m.color.set(0xffffff); m.needsUpdate = true;
    }, undefined, () => {});
  }
  return mats.get(k);
}
const markerMat = {}, routeMat = new THREE.MeshBasicMaterial({ color: 0xffd23f, depthTest: false, transparent: true, fog: false });
function sizeOf(g) {
  g.updateMatrixWorld(true);
  return g.children.reduce((b, c) => (c.userData.route ? b : b.expandByObject(c)), new THREE.Box3());
}
/// A pin with a pointer: where it starts and which way it faces (the game's forward is +Y).
function marker(g, item) {
  const c = COLOURS[item.kind] || 0xffffff;
  const m = markerMat[c] ||= new THREE.MeshLambertMaterial({ color: c, emissive: c, emissiveIntensity: 0.35 });
  const part = (geo, x, y, z, rx) => { const q = new THREE.Mesh(geo, m); q.position.set(x, y, z); q.rotation.x = rx; q.userData.owner = g; g.add(q); };
  if (item.kind === 'quest') { // the light hovers over its spot
    part(new THREE.SphereGeometry(0.22, 16, 12), 0, 0, 1, 0); part(new THREE.CylinderGeometry(0.02, 0.02, 0.8, 6), 0, 0, 0.4, Math.PI / 2); return;
  }
  if (item.kind === 'ship') { // a hull about the size of a schooner, bow forward
    part(new THREE.BoxGeometry(6, 22, 3), 0, 0, 1.5, 0); part(new THREE.ConeGeometry(3, 8, 4), 0, 15, 1.5, 0); part(new THREE.CylinderGeometry(0.3, 0.3, 20, 8), 0, 0, 12, Math.PI / 2);
  }
  const tall = item.kind === 'animal' || item.kind === 'thing' || item.kind === 'birds' ? 0.45 : 1;
  if (item.kind !== 'ship') part(new THREE.CapsuleGeometry(0.28 * Math.sqrt(tall), 1.25 * tall, 4, 12), 0, 0, 0.95 * tall, Math.PI / 2);
  if (item.kind !== 'ship') part(new THREE.ConeGeometry(0.16, 0.45, 10), 0, 0.5, 0.95 * tall, 0);
  if (!item.route || !item.route.length) return;
  // The walk: a line on top of everything, with a ball at each stop. Not part of the thing's size.
  const way = new THREE.Group(); way.userData.route = true;
  const at = item.route.map((p) => new THREE.Vector3(p[0], p[1], p[2] + 0.15));
  way.add(new THREE.Line(new THREE.BufferGeometry().setFromPoints([new THREE.Vector3(0, 0, 0.15), ...at]), new THREE.LineBasicMaterial({ color: 0xffd23f, depthTest: false, transparent: true, fog: false })));
  for (const p of at) { const q = new THREE.Mesh(new THREE.SphereGeometry(item.kind === 'ship' ? 4 : 0.14, 10, 8), routeMat); q.position.copy(p); way.add(q); }
  way.children.forEach((c) => { c.renderOrder = 10; }); g.add(way);
}
// The game draws water with a shader of its own; here it is simply blue.
const pondMat = new THREE.MeshLambertMaterial({ color: 0x3d8f97, transparent: true, opacity: 0.85, side: THREE.DoubleSide });
const isPond = (n) => WATER.test(n) && !/Stairs|Ruins_Column|Fountain|BundleEarth/.test(n);
async function model(item) {
  const g = new THREE.Group(); g.matrixAutoUpdate = false;
  g.userData = { item };
  if (!item.parts.length) { marker(g, item); return g; }
  await Promise.all(item.parts.map(async (p) => {
    for (const [i, geo] of (await geometry(p.mesh, item.from)).entries()) {
      const m = new THREE.Mesh(geo, isPond(item.name) ? pondMat : material(p.mats[i] || p.mats[0] || '', /_Chunk/.test(item.name), item.from));
      m.matrixAutoUpdate = false; m.matrix.fromArray(p.m); m.userData.owner = g; g.add(m);
    }
  }));
  return g;
}
function setMatrix(g, m) { g.matrix.fromArray(m); g.updateMatrixWorld(true); }
function applyDoc(g) {
  const e = doc.get(g.userData.key);
  g.visible = !(e && e.kind === 'hide');
  setMatrix(g, e && e.m ? e.m : g.userData.item.m);
  for (const c of g.children) if (c.userData.route) c.visible = !(e && e.route); // his own walk is drawn by quests.js
}
let pending = 0;
function busy(d) { pending += d; $('#busy').hidden = !pending; $('#busy').textContent = `Loading ${pending} place${pending === 1 ? '' : 's'}…`; }
function loadCell(name) {
  if (map.land) return;
  if (!loaded.has(name)) {
    const forMap = map;
    busy(1);
    loaded.set(name, api(`/api/cell?map=${map.id}&name=${name}${map.land ? `&land=${map.land}` : ''}`).then((items) => Promise.all(items.filter((i) => i.parts.length || COLOURS[i.kind]).map(async (item) => {
      const g = await model(item);
      if (map !== forMap) return;
      g.userData.key = item.id; g.userData.cell = name;
      objects.set(item.id, g); root.add(g); applyDoc(g);
    }))).catch((e) => { if (map === forMap) loaded.delete(name); if (!(e instanceof Stale)) say(`${name}: ${e.message}`, true); }).finally(() => busy(-1)));
  }
  return loaded.get(name);
}
// Where characters can stand: the game's own walkable ground, shown while one is being placed or is selected.
const WALKS = new Set(['guard', 'animal', 'people']);
const ground = new THREE.Group(), walk = new Map(); ground.visible = false; root.add(ground);
const walkMat = new THREE.MeshBasicMaterial({ color: 0x35d07f, transparent: true, opacity: 0.3, side: THREE.DoubleSide, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 });
function loadWalk(name) {
  if (walk.has(name) || map.land) return; // a map of your own: `moveWalk`
  const forMap = map; walk.set(name, null);
  api(`/api/walk?map=${map.id}&name=${name}`).then((b) => {
    if (map !== forMap || !b.byteLength) return;
    const p = new Float32Array(b), geo = new THREE.BufferGeometry(); geo.setAttribute('position', new THREE.BufferAttribute(p, 3));
    const m = new THREE.Mesh(geo, walkMat); m.position.z = 0.06; m.frustumCulled = false; ground.add(m); walk.set(name, p); if (selected) showSel();
  }).catch(() => walk.delete(name));
}
// On your own land one can walk wherever it isn't too steep or too deep (walkland.rs).
function moveWalk() {
  if (!land) return; const t = land.walkable(); walk.clear(); for (const c of cells) walk.set(c.name, EMPTYWALK);
  for (const c of ground.children) c.geometry.dispose(); ground.clear();
  const geo = new THREE.BufferGeometry(); geo.setAttribute('position', new THREE.BufferAttribute(t, 3)); const m = new THREE.Mesh(geo, walkMat); m.position.z = 0.06; m.frustumCulled = false; ground.add(m); if (selected) showSel();
}
const EMPTYWALK = new Float32Array(0);
const A = new THREE.Vector3(), B = new THREE.Vector3(), C = new THREE.Vector3(), P = new THREE.Vector3(), Q = new THREE.Vector3(), T = new THREE.Triangle();
// Height of the walkable ground at a spot, or null. The game looks 0.6 m around and 0.5 m up and down;
// one animal appeared 0.92 m outside, so 1 m here keeps the warning from crying wolf.
function standing(x, y, z, up = 0.5, reach = 1) {
  if (land) {
    const ok = [[0, 0], ...[0, 1, 2, 3, 4, 5, 6, 7].map((k) => [Math.cos(k * Math.PI / 4) * reach * 0.9, Math.sin(k * Math.PI / 4) * reach * 0.9])].map(([a, b]) => land.stand(x + a, y + b)).find((h) => h !== null && Math.abs(h - z) <= up);
    return ok ?? null;
  }
  let best = reach, at = null; P.set(x, y, 0);
  for (const t of walk.values()) {
    if (!t) continue;
    for (let i = 0; i < t.length; i += 9) {
      if (Math.min(t[i], t[i + 3], t[i + 6]) > x + 1 || Math.max(t[i], t[i + 3], t[i + 6]) < x - 1 || Math.min(t[i + 1], t[i + 4], t[i + 7]) > y + 1 || Math.max(t[i + 1], t[i + 4], t[i + 7]) < y - 1) continue;
      T.set(A.set(t[i], t[i + 1], 0), B.set(t[i + 3], t[i + 4], 0), C.set(t[i + 6], t[i + 7], 0)); if (T.getArea() < 1e-6) continue;
      T.closestPointToPoint(P, Q); const d = Q.distanceTo(P); if (d > best) continue;
      T.getBarycoord(Q, Q); const h = Q.x * t[i + 2] + Q.y * t[i + 5] + Q.z * t[i + 8];
      if (Math.abs(h - z) <= up && (d < best || at === null || Math.abs(h - z) < Math.abs(at - z))) { best = d; at = h; }
    }
  }
  return at;
}
// A group's people each have a spot of their own around the middle; the game looks 0.6 m around each.
function stranded(it, m) {
  if (!WALKS.has(it.kind)) return false;
  const at = it.stands && it.stands.length ? it.stands.map(([a, b]) => [m[12] + a * m[0] + b * m[4], m[13] + a * m[1] + b * m[5]]) : [[m[12], m[13]]];
  const bad = at.filter(([x, y]) => walk.get(cellAt(x, y)) && standing(x, y, m[14], 0.5, it.stands && it.stands.length ? 0.6 : 1) === null).length;
  return bad && (bad === at.length ? 'all' : 'some');
}
function around(x, y) {
  const R = map.size * 2.2, far = (c) => Math.hypot(c.x - x, c.y - y);
  cells.filter((c) => far(c) < R).sort((a, b) => far(a) - far(b)).forEach((c) => { loadCell(c.name); loadWalk(c.name); });
}
// Place file for a position: the game's own grid rule, else the nearest place that has a file.
let longCells = new Set();
const biggest = () => cells.reduce((a, b) => (a.name > b.name ? a : b)).name;
function cellAt(x, y, what) {
  if (what === 'ship' && land) return biggest(); // always loaded
  if (what === 'ship') { // ships: 16 a row, 1024 m
    const n = `Cell${String((Math.floor(y / 1024) + 8) * 16 + Math.floor(x / 1024) + 8).padStart(5, '0')}_LongRange_DataBlock`;
    if (!longCells.has(n)) throw new Error('Ships can’t be placed here: the game has no sea file for this spot.');
    return n;
  }
  const c = Math.floor(x / map.size) + map.grid / 2, r = Math.floor(y / map.size) + map.grid / 2;
  const n = `Cell${String(r * map.grid + c).padStart(5, '0')}_DataBlock`;
  if (byName.has(n)) return n;
  const far = (q) => Math.hypot(q.x - x, q.y - y);
  const small = cells.filter((q) => parseInt(q.name.slice(4), 10) < map.grid * map.grid);
  return small.reduce((a, b) => (far(a) <= far(b) ? a : b)).name;
}
const sources = new Map(); // "cell id" -> Promise<item>
function source(cell, id, look, from) {
  const k = look || `${from || ''} ${cell} ${id}`;
  if (!sources.has(k)) sources.set(k, api(look ? `/api/look?map=${map.id}&id=${look}` : `/api/prop?map=${from || map.id}&cell=${cell}&id=${id}`).then((i) => ({ ...i, from }), (e) => { sources.delete(k); throw e; }));
  return sources.get(k);
}
const srcKey = (e) => `${e.from || ''} ${e.srcCell} ${e.src} ${(e.quest && e.quest.look) || ''}`;
async function spawn(e) {
  const g = await model(await source(e.srcCell, e.src, e.quest && e.quest.look, e.from));
  if (!doc.has(e.key) || objects.has(e.key)) return objects.get(e.key);
  g.userData.key = e.key; g.userData.added = true; g.userData.src = srcKey(e);
  objects.set(e.key, g); root.add(g); applyDoc(g);
  if (selected === e.key) showSel();
  return g;
}

// ---------------------------------------------------------------- editing
const matrixOf = (key) => [...objects.get(key).matrix.elements];
// What the plant brush puts down, each with the room it keeps. They stand on the ground with their roots below it.
const PLANTS = {
  palms: ['Palms', 6, ['GEN_Palm_01_NG', 'GEN_Palm_02_NG', 'GEN_Palm_03_NG', 'GEN_Palm_07_NG', 'GEN_PalmRoyal_01_NG', 'GEN_Palm_Inclined_02A_NG']],
  trees: ['Trees', 9, ['GEN_SmallTree_01A_NG', 'GEN_Tree_4V8V_01A_NG', 'GEN_Tree_8V_2s_01A_NG', 'GEN_Tree_Mango_Med_01_NG', 'SEL_TreeAccacia_01A', 'COZ_NativeTree_01A']],
  jungle: ['Jungle', 8, ['SEL_Jungle_ThinTree_10v_01A', 'SEL_Jungle_Tree_8v12v_01A_NG', 'GEN_Tree_Jatoba_01_NG', 'SEL_Jungle_Tree_Mangrove_Small_01A', 'GEN_Tree_Liana_02A_NG', 'SEL_Jungle_Tree_01A']],
  bushes: ['Bushes', 2.5, ['SEL_Jungle_Fern_01A_NG', 'SEL_Jungle_Plant_Clusters_01A_NG', 'SEL_Jungle_Plant_Leaves_01A_NG', 'SEL_Jungle_Plant_Leaves_02A_NG', 'SEL_Jungle_Small_Vegetation_01A_NG', 'SEL_Jungle_Umbrella_01A_NG']],
  rocks: ['Rocks', 7, ['GEN_Rock_Small_01', 'GEN_Rock_Small_02', 'GEN_Rock_Small_03', 'GEN_Rock_Small_04', 'GEN_RockSand_02', 'GEN_Rock_Flat_02']],
  none: ['Take away', 0, []],
};
const MOST = 600; // plants on one map; more has not been tried in the game
const grown = (e) => !!e && !!e.group && Object.values(PLANTS).some((p) => p[0] === e.part);
const built = (e) => !!e && !!e.group && !grown(e);
/// The parts of the building something belongs to, itself included.
function mates(key) { const g = built(doc.get(key)) && doc.get(key).group; return g ? [...doc.values()].filter((e) => e.group === g).map((e) => e.key) : [key]; }
/// Moves something, and the rest of its building the same way.
function edit(key, m) {
  const all = mates(key).filter((k) => k !== key && objects.has(k));
  if (all.length) {
    const by = new THREE.Matrix4().fromArray(m).multiply(new THREE.Matrix4().fromArray(matrixOf(key)).invert());
    for (const k of all) put(k, [...by.clone().multiply(new THREE.Matrix4().fromArray(matrixOf(k))).elements]);
  }
  put(key, m); showSel();
}
function put(key, m) {
  const g = objects.get(key), e = doc.get(key);
  if (e && e.route) { // his walk comes along
    const x = m[12] - e.m[12], y = m[13] - e.m[13], z = m[14] - e.m[14];
    e.route = { ...e.route, points: e.route.points.map(([a, b, c, t], i) => [a + x, b + y, i && land && e.what !== 'ship' ? land.height(a + x, b + y) ?? c + z : c + z, t]) };
  }
  if (e) { e.m = m; if (e.kind === 'add' && !e.own) e.cell = cellAt(m[12], m[13], e.what); }
  else doc.set(key, { key, kind: 'move', cell: g.userData.cell, name: g.userData.item.name, what: g.userData.item.kind, m });
  setMatrix(g, m); if (e && e.route && tale) tale.flags();
}
function shift(key, x, y, z) { const m = matrixOf(key); m[12] = x; m[13] = y; m[14] = z; edit(key, m); }
const heading = (m) => Math.round(THREE.MathUtils.radToDeg(Math.atan2(m[1], m[0])));
function turn(key, by) {
  const m = new THREE.Matrix4().fromArray(matrixOf(key)), e = m.elements, p = [e[12], e[13], e[14]];
  e[12] = e[13] = e[14] = 0;
  m.premultiply(new THREE.Matrix4().makeRotationZ(THREE.MathUtils.degToRad(by)));
  const team = mates(key);
  if (team.length > 1) { // a building turns around its own middle
    const b = new THREE.Box3(); for (const k of team) if (objects.has(k)) b.union(sizeOf(objects.get(k)));
    const [x, y] = toGame(b.getCenter(new THREE.Vector3())), t = THREE.MathUtils.degToRad(by), [u, v] = [p[0] - x, p[1] - y]; p[0] = x + u * Math.cos(t) - v * Math.sin(t); p[1] = y + u * Math.sin(t) + v * Math.cos(t);
  }
  [e[12], e[13], e[14]] = p; edit(key, [...e]);
}
// Ids stay with an item or goal for good: a save remembers them. So a new one never takes the number of one just deleted.
function fresh(used, top) { let n; do n = 1 + Math.floor(Math.random() * top); while (used.includes(n)); return n; }
const items = () => [...doc.values()].filter((e) => e.quest);
const inGoal = (id) => items().filter((e) => e.quest.goal === id);
function newGoal() { const id = fresh([...goals.keys()], 255); goals.set(id, 500); return id; }
function newQuest(prop) {
  const like = selected && doc.get(selected), last = items().at(-1);
  const goal = prop.quest ? prop.quest.goal : like && like.quest ? like.quest.goal : last ? last.quest.goal : newGoal();
  return { uid: fresh(items().map((e) => e.quest.uid), 0x1FFF), name: prop.quest ? prop.quest.name : prop.name, word: prop.quest ? prop.quest.word : 'piece of art', goal, look: prop.look, finish: false };
}
const here = () => `own:Map${$('#name').value.replace(/[^A-Za-z0-9]/g, '').replace(/^Map/, '')}`;
const goals4boat = () => arrivals.filter((a) => a.own ? !(map.land && a.key === here()) : a.name !== map.title);
function newBoat(prop) {
  const like = prop.travel && prop, to = like || goals4boat().find((a) => a.own === !map.land) || goals4boat()[0];
  return like ? { travel: like.travel, place: like.place } : { travel: to.key, place: to.name };
}
async function add(prop, m) {
  if (prop.kind === 'building') {
    const group = fresh([...doc.values()].map((e) => e.group), 0x7FFFFFFF), at = new THREE.Matrix4().fromArray(m);
    const all = prop.pieces.map((p) => {
      const key = `new${++counter}`, w = [...at.clone().multiply(new THREE.Matrix4().fromArray(p.m)).elements];
      doc.set(key, { key, kind: 'add', cell: cellAt(w[12], w[13]), srcCell: p.cell, src: p.id, from: prop.from, own: false, name: p.name, what: 'prop', m: w, group, part: prop.name }); return key;
    });
    await Promise.all(all.map((k) => spawn(doc.get(k)))); return all[0];
  }
  const key = `new${++counter}`, own = !!prop.own;
  doc.set(key, { key, kind: 'add', cell: own ? prop.cell : cellAt(m[12], m[13], prop.kind), srcCell: prop.cell, src: prop.id, from: prop.from, ship: prop.ship, own, name: prop.name, what: prop.kind, m, quest: prop.kind === 'quest' ? newQuest(prop) : undefined, ...(prop.kind === 'boat' ? newBoat(prop) : {}), ...(prop.kind === 'ship' && land ? { route: tale.course(m) } : {}) });
  await spawn(doc.get(key)); return key;
}
function remove(key) {
  for (const k of mates(key)) if (k !== key) removeOne(k);
  removeOne(key);
}
function removeOne(key) {
  const g = objects.get(key); if (!g || key === 'start') return;
  if (g.userData.added) { root.remove(g); objects.delete(key); doc.delete(key); } else {
    doc.set(key, { key, kind: 'hide', cell: g.userData.cell, name: g.userData.item.name, what: g.userData.item.kind }); g.visible = false;
  }
  if (selected === key) select(null);
}
function reset(key) {
  for (const k of mates(key)) if (k !== key) resetOne(k);
  resetOne(key);
}
function resetOne(key) {
  const g = objects.get(key); doc.delete(key);
  if (g && g.userData.added) { root.remove(g); objects.delete(key); if (selected === key) select(null); } else if (g) { applyDoc(g); showSel(); }
}
const ray = new THREE.Raycaster(), AFLOAT = -0.6; // how deep the game's own rowboats lie in the water
const shown = (skip) => [...objects.values()].filter((g) => g.visible && !(skip instanceof Set ? skip.has(g) : g === skip));
/// A pond's surface lies on the ground it is put on: dig a shallow bed under it and sink it a little.
function pondBed(s, m) {
  const w = s.max.x - s.min.x, d = s.max.z - s.min.z, z = land.height(m[12], m[13]);
  if (z === null || s.max.y - s.min.y > 0.3 || w > 70) return; // a fountain, a waterfall, a whole river
  const [x, y] = toGame(s.getCenter(new THREE.Vector3())); brush.H = land.H.slice(); brush.S = land.S.slice();
  land.basin(x, y, z, w * 0.42, d * 0.42, 0.9); setTerrain(land.save()); m[14] = z - 0.25;
}
function dropDown(key) {
  const us = new Set(mates(key).map((k) => objects.get(k))), g = objects.get(key), b = sizeOf(g); for (const o of us) if (o) b.union(sizeOf(o)); const c = b.getCenter(new THREE.Vector3());
  ray.set(new THREE.Vector3(c.x, b.max.y + 0.5, c.z), new THREE.Vector3(0, -1, 0));
  const h = ray.intersectObjects(shown(us), true).find((x) => x.object.userData.owner && !COLOURS[x.object.userData.owner.userData.item.kind]);
  if (g.userData.item.kind === 'boat' && b.max.y > 0 && (!h || h.point.y < 0)) { const m = matrixOf(key); shift(key, m[12], m[13], AFLOAT); return; }
  if (!h) { say('Nothing below it to land on.', true); return; }
  const m = matrixOf(key); shift(key, m[12], m[13], m[14] + h.point.y - b.min.y);
}
function pick(ev, skip) {
  const r = canvas.getBoundingClientRect();
  ray.setFromCamera(new THREE.Vector2(((ev.clientX - r.left) / r.width) * 2 - 1, 1 - ((ev.clientY - r.top) / r.height) * 2), camera);
  const k = skip && skip.userData.item && skip.userData.item.kind, wet = k === 'ship' || k === 'boat' ? ray.intersectObject(sea)[0] : null;
  if (k === 'ship') return wet;
  const own = skip && skip.userData.key, h = ray.intersectObjects(shown(own ? new Set(mates(own).map((k) => objects.get(k))) : skip), true).find((h) => h.object.userData.owner);
  return wet && !(h && h.distance < wet.distance) ? { ...wet, afloat: true } : h;
}

// ---------------------------------------------------------------- selection
function select(key) { selected = key && objects.has(key) ? key : null; showSel(); }
function showSel() {
  const g = selected && objects.get(selected);
  ground.visible = !!(placing && WALKS.has(placing.prop.kind)) || !!g && WALKS.has(g.userData.item.kind);
  $('#sel').hidden = !g; box.visible = !!g && g.visible && selected !== 'ground';
  if (!g) return;
  const it = g.userData.item, m = g.matrix.elements, e = doc.get(selected), team = mates(selected);
  box.box.copy(sizeOf(g)); for (const k of team) if (objects.has(k)) box.box.union(sizeOf(objects.get(k))); box.updateMatrixWorld(true);
  $('#apart').hidden = !built(e);
  $('#selname').textContent = label(built(e) ? { kind: 'building', name: e.part } : e && e.quest ? { kind: 'quest', name: e.quest.name || it.name } : e && e.ship ? { ...it, name: e.ship } : e && e.travel ? { ...it, place: e.place } : it); $('#selname').title = it.name;
  $('#selnote').textContent = !it.edit ? map.land ? 'The ground of your map. Change it with “Shape the land”.' : 'The game fixes this one in place, so it can’t be changed.' : e && e.kind === 'add' ? 'Added by you' : selected === 'start' ? 'Your map starts here, facing the way the pointer shows.' : e ? 'Changed by you' : 'Part of the game’s map';
  const off = e && e.kind !== 'hide' && stranded(it, m);
  $('#stand').hidden = !off; $('#stand').textContent = off === 'some' ? 'There’s no ground for everyone in this group, so some won’t appear. Move or turn it until this goes away.' : 'Nobody can stand here, so it won’t appear in the game. Move it onto the green ground.';
  for (const [i, k] of [[12, '#px'], [13, '#py'], [14, '#pz']]) if (document.activeElement !== $(k)) $(k).value = m[i].toFixed(2);
  $('#rz').value = heading(m); $('#rzv').textContent = `${heading(m)}°`;
  for (const k of ['#px', '#py', '#pz', '#rz', '#drop', '#del']) $(k).disabled = !it.edit;
  $('#copy').disabled = !it.copy; if (selected === 'start') $('#del').disabled = true;
  drawQuest(e && e.quest); drawBoat(e && e.travel ? e : null); tale.drawWalk(e, it);
  $('#copy').title = it.copy ? '' : 'This one can’t be copied yet';
}
// The quest item's own settings, and what its goal asks for, in words.
const R = (n) => `${n} R`;
function drawQuest(q) {
  $('#quest').hidden = !q; if (!q) return;
  const set = (k, v) => { if (document.activeElement !== $(k)) $(k).value = v; };
  set('#qname', q.name);
  $('#qword').replaceChildren(...quests.words.map((w) => new Option(w ? `“${w}”` : 'Nothing', w, false, w === q.word)));
  $('#qgoal').replaceChildren(...[...goals.keys()].filter((id) => id === q.goal || inGoal(id).length).map((id, i) => new Option(`Goal ${i + 1}`, id, false, id === q.goal)), new Option('A new goal', 'new'));
  const all = inGoal(q.goal), others = all.filter((e) => e.quest !== q), spot = all.find((e) => e.quest.finish), pay = goals.get(q.goal);
  set('#qpay', pay); $('#qfinish').checked = q.finish; $('#qfinish').disabled = !q.finish && (!!spot || !others.length);
  const n = all.length - (spot ? 1 : 0), find = n === 1 ? 'Find the item' : `Find all ${n} items`, then = pay ? `to get ${R(pay)}` : 'for no money';
  $('#qsum').textContent = spot ? `${find}, then go to “${spot.quest.name}” ${then}.` : `${find} ${then}.`;
}
function quest(f) {
  return () => { const e = selected && doc.get(selected); if (!e || !e.quest) return; begin(); f(e); commit(); showSel(); };
}
function drawBoat(e) {
  $('#boat').hidden = !e; if (!e) return;
  const all = goals4boat(), opt = (a) => new Option(a.name, a.key, false, a.key === e.travel), group = (t, l) => { const g = document.createElement('optgroup'); g.label = t; g.append(...l.map(opt)); return g; };
  if (!all.some((a) => a.key === e.travel)) all.unshift({ key: e.travel, name: e.place, own: e.travel.startsWith('own:') });
  $('#bto').replaceChildren(...[['Your own maps', all.filter((a) => a.own)], ['The game’s maps', all.filter((a) => !a.own)]].filter((x) => x[1].length).map((x) => group(...x)));
  if (document.activeElement !== $('#bname')) $('#bname').value = e.place;
  $('#bsum').textContent = `In the game: stand next to it, press the button, and it asks “travel to ${e.place}?”`;
}
function boat(f) {
  return () => { const e = selected && doc.get(selected); if (!e || !e.travel) return; begin(); f(e); commit(); showSel(); };
}
function drawChanges() {
  const ul = $('#changes'), done = new Set(), list = [...doc.values()].filter((e) => !e.group || !done.has(e.group) && done.add(e.group)); ul.replaceChildren();
  $('#count').textContent = list.length ? `(${list.length})` : '';
  for (const e of list.reverse()) {
    const li = document.createElement('li'), b = document.createElement('button'), x = document.createElement('button');
    b.className = 'go'; b.textContent = `${{ add: 'Added', move: 'Moved', hide: 'Deleted' }[e.kind]} ${grown(e) ? `${e.part.toLowerCase()}, ${[...doc.values()].filter((x) => x.group === e.group).length} in all` : label({ name: e.group ? e.part : e.quest && e.quest.name || e.name, kind: e.group ? 'building' : e.what, place: e.place })}`;
    b.onclick = () => { const g = objects.get(e.key), m = e.m || (g && g.userData.item.m); if (m) go(m[12], m[13], m[14], true); select(e.kind === 'hide' ? null : e.key); };
    x.className = 'x'; x.textContent = '×'; x.title = 'Undo this change'; x.setAttribute('aria-label', x.title);
    x.onclick = () => { begin(); if (grown(e)) for (const k of [...doc.values()].filter((x) => x.group === e.group).map((x) => x.key)) resetOne(k); else reset(e.key); commit(); };
    li.append(b, x); ul.append(li);
  }
  if (terrain !== EMPTY) {
    const li = document.createElement('li'), b = document.createElement('button'), x = document.createElement('button');
    b.className = 'go'; b.textContent = 'Shaped the land'; b.onclick = () => { const [q] = terrain.heights.length ? terrain.heights : terrain.paint.map((d) => [d.x / 2, d.y / 2]); if (q) go(q[0] * 2, q[1] * 2, land.height(q[0] * 2, q[1] * 2) ?? 0); };
    x.className = 'x'; x.textContent = '×'; x.title = 'Put the land back as it was'; x.setAttribute('aria-label', x.title);
    x.onclick = () => { begin(); brush.H = land.H.slice(); brush.S = land.S.slice(); land.load(EMPTY); setTerrain(EMPTY); commit(); };
    li.append(b, x); ul.append(li);
  }
  tale.draw();
  if (!doc.size && terrain === EMPTY) { const li = document.createElement('li'); li.className = 'hint'; li.textContent = 'Nothing changed yet.'; ul.append(li); }
  $('#undo').disabled = !past.length; $('#redo').disabled = !future.length;
}

// ---------------------------------------------------------------- the land
const TOOLS = { raise: ['Raise', 'Hold to pull the ground up.'], lower: ['Lower', 'Hold to push the ground down. Below the sea it becomes water.'], smooth: ['Smooth', 'Hold to take the edges off.'], water: ['Lake or river', 'Click for a lake, drag for a river. It is dug to below the sea, so it fills by itself and you can swim in it. The ring shows the water; the banks need room around it.'], flatten: ['Flatten', 'Makes everything as high as where you start the drag.'], plant: ['Plants', 'Drag to plant. Strength is how close together. “Take away” removes what this brush put down.'], paint: ['Paint', 'Drag to paint. Each 64 m square of the map can show four kinds.'], fill: ['Add land', 'Fills holes, level with what is around them.'], cut: ['Cut', 'Takes the ground away. Below is only the sea.'] };
const PAINTS = { dirt: 'Dirt', mud: 'Mud', moss: 'Grass', rock: 'Rocky', leaves: 'Leaves', sand: 'Sand', roughsand: 'Dry sand', wetsand: 'Wet sand',
  eroded: 'Red soil', pleaves: 'Forest', psand: 'Fine sand', pwetsand: 'Wet fine sand', swampmoss: 'Swamp', moss2: 'Moss', lawn: 'Lawn', gravel: 'Gravel', jungleleaves: 'Jungle', cliff: 'Cliff', darkrock: 'Dark rock' };
// What a kind of ground looks like where its picture can't be read.
const PLAIN = { dirt: [190, 150, 100], mud: [130, 100, 70], moss: [120, 190, 90], rock: [185, 185, 180], leaves: [170, 120, 60], sand: [235, 215, 160], roughsand: [210, 190, 140], wetsand: [170, 150, 110], eroded: [185, 110, 70], pleaves: [200, 140, 70], psand: [225, 200, 150], pwetsand: [160, 140, 105], swampmoss: [95, 120, 60], moss2: [110, 150, 70], lawn: [100, 170, 70], gravel: [165, 155, 140], jungleleaves: [140, 105, 60], cliff: [150, 140, 125], darkrock: [90, 85, 80] };
const brush = { tool: null, kind: 'moss', plant: 'palms', group: 0, on: false, at: null, level: 0, last: null };
const ring = new THREE.LineLoop(new THREE.BufferGeometry().setAttribute('position', new THREE.BufferAttribute(new Float32Array(64 * 3), 3)), new THREE.LineBasicMaterial({ color: 0xffd23f, depthTest: false, transparent: true, fog: false }));
ring.visible = false; ring.renderOrder = 10; ring.frustumCulled = false; root.add(ring);
const size = () => +$('#bsize').value, strength = () => +$('#bstr').value / 100;
function pickTool(t) {
  brush.tool = brush.tool === t ? null : t; brush.on = false; if (brush.tool) { stopPlacing(); select(null); }
  for (const b of $('#tools').children) b.setAttribute('aria-pressed', b.dataset.k === brush.tool);
  $('#paints').hidden = brush.tool !== 'paint'; $('#plants').hidden = brush.tool !== 'plant'; ring.visible = false;
  $('#toolhint').textContent = brush.tool ? `${TOOLS[brush.tool][1]} Wheel button to look, Esc to stop.` : 'Pick a brush, then drag over the ground.';
  orbit.mouseButtons = { LEFT: brush.tool ? null : THREE.MOUSE.ROTATE, MIDDLE: brush.tool ? THREE.MOUSE.ROTATE : THREE.MOUSE.DOLLY, RIGHT: THREE.MOUSE.PAN };
}
/// Where the mouse points on the ground, or on the sea where there is none.
function groundAt(ev) {
  const r = canvas.getBoundingClientRect(); ray.setFromCamera(new THREE.Vector2(((ev.clientX - r.left) / r.width) * 2 - 1, 1 - ((ev.clientY - r.top) / r.height) * 2), camera);
  const a = ray.intersectObject(land.mesh)[0], b = ray.intersectObject(sea)[0], h = a && (!b || a.distance < b.distance + 60) ? a : b; return h && toGame(h.point);
}
function drawRing() {
  const [x, y] = brush.at, p = ring.geometry.attributes.position, r = size();
  for (let i = 0; i < 64; i++) { const a = x + r * Math.cos(i * Math.PI / 32), b = y + r * Math.sin(i * Math.PI / 32); p.setXYZ(i, a, b, Math.max(0, land.height(a, b) ?? 0) + 0.1); }
  p.needsUpdate = true; ring.visible = true;
}
/// Plants in the ring, where there is dry ground that isn't too steep, and room between them.
function sow(x, y) {
  const [name, room, list] = PLANTS[brush.plant], near = (a, b, r) => Math.hypot(a[0] - b[0], a[1] - b[1]) < r;
  if (!list.length) { for (const e of [...doc.values()]) if (grown(e) && near([e.m[12], e.m[13]], [x, y], size())) resetOne(e.key); return; }
  const from = list.map((n) => props.find((p) => p.name === n && !p.own && p.kind === 'prop')).filter(Boolean), gap = room * (1.6 - strength());
  const all = [...doc.values()].filter((e) => e.m && e.kind === 'add' && e.what !== 'ship'), start = objects.get('start').matrix.elements;
  // Bushes may stand under trees; two things of the same kind keep their room, and nothing grows into what was placed by hand.
  const taken = all.map((e) => [e.m[12], e.m[13], grown(e) ? (e.part === name ? gap : Math.min(gap, 2)) : Math.max(2.5, gap / 2)]); taken.push([start[12], start[13], 5]);
  let left = MOST - all.filter(grown).length;
  for (let i = 0; i < 40 && from.length; i++) {
    const t = Math.random() * 2 * Math.PI, d = size() * Math.sqrt(Math.random()), a = x + d * Math.cos(t), b = y + d * Math.sin(t), z = land.height(a, b);
    if (z === null || z < 0.6 || Math.max(...[[2, 0], [-2, 0], [0, 2], [0, -2]].map(([u, v]) => Math.abs((land.height(a + u, b + v) ?? -9) - z))) > 1.6 || taken.some((q) => near(q, [a, b], q[2]))) continue;
    if (left-- <= 0) { say(`That’s ${MOST} plants, the most one map can have.`, true); return; }
    const p = from[Math.floor(Math.random() * from.length)], w = Math.random() * 2 * Math.PI, key = `new${++counter}`, n = (v) => Math.round(v * 1000) / 1000;
    doc.set(key, { key, kind: 'add', cell: cellAt(a, b), srcCell: p.cell, src: p.id, from: p.from, own: false, name: p.name, what: 'prop', m: [n(Math.cos(w)), n(Math.sin(w)), 0, 0, n(-Math.sin(w)), n(Math.cos(w)), 0, 0, 0, 0, 1, 0, n(a), n(b), n(z), 1], group: brush.group, part: name });
    taken.push([a, b, gap]); guard(spawn)(doc.get(key));
  }
}
function useBrush(dt) {
  const [x, y] = brush.at, t = brush.tool, far = !brush.last || Math.hypot(x - brush.last[0], y - brush.last[1]);
  if (t === 'paint') { if (far === true || far > size() / 4) { brush.last = [x, y]; land.dab({ x: Math.round(x * 100) / 100, y: Math.round(y * 100) / 100, radius: size(), strength: strength(), kind: brush.kind }); land.colours(); } }
  else if (t === 'plant') { if (far === true || far > size() / 3) { brush.last = [x, y]; sow(x, y); } }
  else if (t === 'water') { if (far === true || far > 1) { brush.last = [x, y]; land.water(x, y, size()); } }
  else if (t === 'fill' || t === 'cut') { if (far === true || far > 0.5) { brush.last = [x, y]; land[t](x, y, size()); } }
  else land.shape(t, x, y, size(), strength(), dt, brush.level);
  drawRing();
}
tale = makeQuests({
  root, doc: () => doc, extra: () => extra, own: () => !!(map && map.land), begin, commit, say, go, fresh, aim, stop: () => { stopPlacing(); showSel(); }, shown: (key) => { applyDoc(objects.get(key)); if (selected === key) showSel(); },
  height: (x, y) => (land ? land.height(x, y) : null), standing: ([x, y, z]) => standing(x, y, z, 1),
  afloat: (ev) => { const h = pick(ev, { userData: { item: { kind: 'ship' } } }); return h && toGame(h.point); },
  ground: (ev) => { if (land) return groundAt(ev); const h = pick(ev); return h && toGame(h.point); },
  thing: (ev) => { const h = pick(ev); return h && doc.get(h.object.userData.owner.userData.key); },
  // Found for a quest: the quest pays, so the item's own goal doesn't, unless it has other things in it.
  inQuest: (q) => { if (inGoal(q.goal).length === 1) goals.set(q.goal, 0); },
});
/// Takes over the new shape, and what stood on the ground goes up or down with it.
function setTerrain(t) {
  const H = brush.H || land.H0, S = brush.S || land.S0, at = [...doc.values()].filter((e) => e.m && e.kind !== 'hide' && e.what !== 'ship');
  const start = objects.get('start'); if (start && !doc.has('start')) at.push({ key: 'start', m: [...start.matrix.elements] });
  terrain = shownTerrain = t;
  for (const { key, m } of at) {
    const a = land.height(m[12], m[13], H, S), b = land.height(m[12], m[13]); if (a === null || b === null || Math.abs(a - b) < 0.005 || m[14] < a - 3) continue;
    const n = [...m]; n[14] += b - a; if (objects.has(key)) edit(key, n); else { const e = doc.get(key); e.m = n; }
  }
  moveWalk();
}
function endBrush() {
  if (!brush.on) return; brush.on = false; if (brush.tool !== 'plant') setTerrain(land.save()); commit();
}
for (const [k, [t]] of Object.entries(TOOLS)) { const b = document.createElement('button'); b.textContent = t; b.dataset.k = k; b.setAttribute('aria-pressed', 'false'); b.onclick = () => { pickTool(k); b.blur(); }; $('#tools').append(b); }
$('#plants').replaceChildren(...Object.entries(PLANTS).map(([k, [t]]) => { const q = document.createElement('button'); q.textContent = t; q.setAttribute('aria-pressed', k === brush.plant); q.onclick = () => { brush.plant = k; for (const o of $('#plants').children) o.setAttribute('aria-pressed', o === q); q.blur(); }; return q; }));
for (const k of ['#bsize', '#bstr']) { const f = () => { $(`${k}v`).textContent = k === '#bsize' ? `${size() * 2} m across` : `${$(k).value}%`; if (brush.at && brush.tool) drawRing(); }; $(k).oninput = f; f(); }
async function openLand() {
  const kinds = await api('/api/kinds'), picture = (k) => fetch(`/api/mat?v=2&map=${map.id}&id=${k.tex}`).then((r) => r.blob()).then((b) => createImageBitmap(b, { premultiplyAlpha: 'none' })).catch(() => null);
  const [b, ...p] = await Promise.all([api(`/api/ground?map=${map.id}`), ...kinds.map(picture)]);
  land = new Land(b, kinds.map((k) => k.key), p, kinds.map((k) => PLAIN[k.key]));
  const g = new THREE.Group(); g.matrixAutoUpdate = false; g.userData = { key: 'ground', item: { id: 'ground', name: 'The ground', kind: 'prop', edit: false, copy: false, m: new THREE.Matrix4().elements, parts: [] } };
  land.mesh.userData.owner = g; g.add(land.mesh); objects.set('ground', g); root.add(g); moveWalk();
  $('#paints').replaceChildren(...kinds.map((k) => { const q = document.createElement('button'); q.textContent = q.title = PAINTS[k.key] || k.key; if (PLAIN[k.key]) q.style.backgroundColor = `rgb(${PLAIN[k.key]})`; q.style.backgroundImage = `url(/api/mat?v=2&map=${map.id}&id=${k.tex})`; q.setAttribute('aria-pressed', k.key === brush.kind); q.onclick = () => { brush.kind = k.key; for (const o of $('#paints').children) o.setAttribute('aria-pressed', o === q); q.blur(); }; return q; }));
}

// ---------------------------------------------------------------- mouse and keys
let drag = null, down = null;
// Capture phase, so a drag on the selected prop starts before the camera control sees the press.
canvas.addEventListener('pointerdown', (ev) => {
  if (ev.button !== 0) return;
  if (brush.tool) {
    brush.at = groundAt(ev); if (!brush.at) return;
    begin(); brush.on = true; brush.last = null; brush.group = fresh([...doc.values()].map((e) => e.group), 0x7FFFFFFF); brush.H = land.H.slice(); brush.S = land.S.slice(); brush.level = land.height(brush.at[0], brush.at[1]) ?? 0; canvas.setPointerCapture(ev.pointerId); useBrush(0.03); return;
  }
  down = [ev.clientX, ev.clientY];
  if (placing || aiming) return;
  const h = pick(ev), g = h && h.object.userData.owner;
  if (g && g.userData.key === selected && g.userData.item.edit) {
    const m = matrixOf(selected), p = toWorld(m[12], m[13], m[14]);
    drag = { start: ev.clientY, z: m[14], g, x: ev.clientX, moved: false, low: g.userData.item.kind === 'ship' || g.userData.item.kind === 'quest' && !g.userData.item.parts.length ? 0 : p.y - sizeOf(g).min.y };
    orbit.enabled = false; begin(); canvas.setPointerCapture(ev.pointerId);
  }
}, true);
canvas.addEventListener('pointermove', (ev) => {
  if (brush.tool) { const p = ev.buttons & 6 ? null : groundAt(ev); if (p) { brush.at = p; if (!brush.on) drawRing(); else if (/paint|plant|fill|cut/.test(brush.tool)) useBrush(0); } return; }
  if (placing && placing.g) {
    const h = pick(ev, placing.g); placing.g.visible = !!h;
    if (h) { const m = [...placing.base]; [m[12], m[13], m[14]] = toGame(h.point); m[14] += h.afloat ? AFLOAT : placing.low; settle(placing.prop.kind, m); setMatrix(placing.g, m); hint(stranded(placing.g.userData.item || placing.prop, m)); }
    return;
  }
  if (!drag) return;
  if (!drag.moved && Math.hypot(ev.clientX - drag.x, ev.clientY - drag.start) < 4) return;
  drag.moved = true;
  const m = matrixOf(selected);
  if (ev.shiftKey) {
    const d = camera.position.distanceTo(toWorld(m[12], m[13], m[14]));
    shift(selected, m[12], m[13], drag.z + ((drag.start - ev.clientY) * d) / 700);
  } else {
    const h = pick(ev, drag.g); // slides over whatever is under the mouse, so props stack
    if (h) { const [x, y, z] = toGame(h.point); const n = matrixOf(selected); n[12] = x; n[13] = y; n[14] = z + (h.afloat ? AFLOAT : drag.low); settle(drag.g.userData.item.kind, n); edit(selected, n); drag.z = n[14]; drag.start = ev.clientY; }
  }
});
addEventListener('pointerup', guard(async (ev) => {
  if (brush.on) { endBrush(); return; }
  if (drag) { drag = null; down = null; orbit.enabled = true; commit(); return; }
  if (ev.target !== canvas || ev.button !== 0 || !down) return;
  const still = Math.hypot(ev.clientX - down[0], ev.clientY - down[1]) < 4; down = null;
  if (!still) return;
  if (aiming) { aiming(ev); return; }
  if (placing) {
    if (!placing.g || !placing.g.visible) return;
    const p = placing, m = [...p.g.matrix.elements], bed = land && listOf(p.prop) === 'water' && sizeOf(p.g); // before it leaves the scene
    if (!ev.shiftKey) stopPlacing();
    begin(); if (bed) pondBed(bed, m); const k = await add(p.prop, m); commit(); if (!ev.shiftKey) select(k);
    return;
  }
  const h = pick(ev), k = h ? h.object.userData.owner.userData.key : null; select(k === 'ground' ? null : k); // the ground is shaped with the brushes
}));
// Puts feet on the walkable ground when it is close to where the mouse points.
function settle(kind, m) { if (WALKS.has(kind)) { const h = standing(m[12], m[13], m[14], 1); if (h !== null) m[14] = h; } }
function hint(off) {
  $('#placing').classList.toggle('off', off);
  $('#placing').textContent = off === 'some' ? 'No ground here for everyone in this group. Some won’t appear.' : off ? 'Nobody can stand here, so it won’t appear. Use the green ground.' : `Click to place ${label(placing.prop)} · Shift-click for several · Esc to stop`;
}
function aim(text, f, green) {
  stopPlacing(); if (brush.tool) pickTool(brush.tool);
  aiming = f; $('#placing').hidden = false; $('#placing').classList.remove('off'); $('#placing').textContent = text; ground.visible = !!green;
}
function stopPlacing() {
  aiming = null;
  if (placing && placing.g) root.remove(placing.g);
  placing = null; $('#placing').hidden = true; ground.visible = false;
  for (const b of document.querySelectorAll('#props .on')) b.classList.remove('on');
}
/// A building to carry around under the mouse.
async function whole(prop) {
  const g = new THREE.Group(); g.matrixAutoUpdate = false; g.userData = { item: { kind: 'building', name: prop.name, parts: [] } };
  await Promise.all(prop.pieces.map(async (p) => { const q = await model(await source(p.cell, p.id, undefined, prop.from)); setMatrix(q, p.m); q.traverse((c) => { if (c.userData.owner) c.userData.owner = g; }); g.add(q); })); return g;
}
async function startPlacing(prop, base) {
  if (brush.tool) pickTool(brush.tool);
  stopPlacing(); select(null);
  const mine = placing = { prop };
  $('#placing').hidden = false; hint(false); ground.visible = WALKS.has(prop.kind);
  const slow = setTimeout(() => { if (placing === mine) say(`Getting it from ${(maps.find((x) => x.id === prop.from) || { title: prop.from || 'the game' }).title}. The first thing from a map takes up to half a minute…`); }, 700);
  const it = prop.kind === 'building' ? { m: new THREE.Matrix4().elements, kind: 'building', name: prop.name, parts: [] } : await source(prop.cell, prop.id, prop.look, prop.from), g = prop.kind === 'building' ? await whole(prop) : await model(it);
  clearTimeout(slow); if (/^Getting it/.test($('#status').textContent)) say('');
  if (placing !== mine) return;
  if (!g.children.length) { stopPlacing(); throw new Error('This prop has no model to show.'); }
  mine.base = base || it.m; setMatrix(g, mine.base); root.add(g); g.updateMatrixWorld(true);
  mine.low = it.kind === 'building' || it.kind === 'ship' || it.kind === 'quest' && !it.parts.length ? 0 : mine.base[14] - sizeOf(g).min.y; g.visible = false; mine.g = g;
}
const copySelected = guard(async () => {
  const g = objects.get(selected); if (!g || !g.userData.item.copy) return;
  const e = doc.get(selected), it = g.userData.item;
  if (built(e)) { // the same building once more, turned the same way
    const base = matrixOf(selected), back = new THREE.Matrix4().fromArray(base).invert();
    await startPlacing({ kind: 'building', name: e.part, from: e.from, pieces: mates(selected).map((k) => ({ id: doc.get(k).src, cell: doc.get(k).srcCell, name: doc.get(k).name, m: [...back.clone().multiply(new THREE.Matrix4().fromArray(matrixOf(k))).elements] })) }, base); return;
  }
  await startPlacing({ name: e ? e.name : it.name, ship: e && e.ship, from: e && e.from, cell: e && e.srcCell ? e.srcCell : g.userData.cell, id: e && e.src ? e.src : it.id, own: it.own, kind: it.kind, look: e && e.quest ? e.quest.look : undefined, quest: e && e.quest, travel: e && e.travel, place: e && e.place }, matrixOf(selected));
});
addEventListener('keydown', (ev) => {
  const k = ev.key.toLowerCase();
  if (k === 'escape') { if (brush.tool) pickTool(brush.tool); else if (placing || aiming) { stopPlacing(); showSel(); } else select(null); return; }
  // typing, or a button or list in focus: the letters are theirs
  if (/INPUT|SELECT|TEXTAREA|BUTTON|SUMMARY/.test(ev.target.tagName) && !/range|checkbox/.test(ev.target.type) || ev.target.isContentEditable) return;
  if (ev.ctrlKey) { if (k === 'z') { ev.preventDefault(); undo(); } if (k === 'y') { ev.preventDefault(); redo(); } return; }
  if (['w', 'a', 's', 'd'].includes(k)) keys.add(k);
  const g = selected && objects.get(selected); if (!g) return;
  if (k === 'c') copySelected();
  if (!g.userData.item.edit) return;
  if (k === 'q' || k === 'e') { begin(); turn(selected, k === 'q' ? 15 : -15); commit(); }
  if (k === 'delete') { begin(); remove(selected); commit(); }
});
addEventListener('keyup', (ev) => keys.delete(ev.key.toLowerCase()));
// A stroke or drag that loses the mouse (alt-tab, a pen lifted away) ends there, instead of going on by itself.
function letGo() { if (brush.on) endBrush(); if (drag) { drag = null; down = null; orbit.enabled = true; commit(); } }
canvas.addEventListener('pointercancel', letGo); canvas.addEventListener('lostpointercapture', letGo);
addEventListener('blur', () => { keys.clear(); letGo(); });
for (const [id, i] of [['#px', 12], ['#py', 13], ['#pz', 14]]) $(id).onchange = () => {
  const v = parseFloat($(id).value); if (!selected || !Number.isFinite(v)) { showSel(); return; }
  begin(); const m = matrixOf(selected); m[i] = v; edit(selected, m); commit();
};
$('#rz').oninput = () => { if (before === null) begin(); turn(selected, $('#rz').value - heading(objects.get(selected).matrix.elements)); };
$('#rz').onchange = commit;
$('#qname').onchange = quest((e) => { e.quest.name = $('#qname').value.trim() || e.name; });
$('#qword').onchange = quest((e) => { e.quest.word = $('#qword').value; });
$('#qgoal').onchange = quest((e) => { const v = $('#qgoal').value; e.quest.goal = v === 'new' ? newGoal() : +v; e.quest.finish = false; });
$('#qpay').onchange = quest((e) => { const v = Math.round(+$('#qpay').value); if (v >= 0 && v <= 100000) goals.set(e.quest.goal, v); else { $('#qpay').value = goals.get(e.quest.goal); say('A reward is 0 to 100000 R.', true); } });
$('#bto').onchange = boat((e) => { const a = arrivals.find((x) => x.key === $('#bto').value); if (a) { e.travel = a.key; e.place = a.name; } });
$('#bname').onchange = boat((e) => { e.place = $('#bname').value.trim() || e.place; $('#bname').value = e.place; });
$('#qfinish').onchange = quest((e) => { e.quest.finish = $('#qfinish').checked; });
$('#drop').onclick = () => { begin(); dropDown(selected); commit(); };
$('#apart').onclick = () => { const g = doc.get(selected).group; begin(); for (const e of doc.values()) if (e.group === g) { delete e.group; delete e.part; } commit(); showSel(); say('Now every part can be moved on its own.'); };
$('#copy').onclick = copySelected;
$('#del').onclick = () => { begin(); remove(selected); commit(); };
$('#undo').onclick = undo; $('#redo').onclick = redo;

// ---------------------------------------------------------------- mini map and prop list
const mini = $('#mini'), mc = mini.getContext('2d'); let mv = null;
function drawMini() {
  const s = cells.filter((c) => c.n > 2); if (!s.length) return;
  const xs = s.map((c) => c.x), ys = s.map((c) => c.y), pad = map.size;
  const x0 = Math.min(...xs) - pad, x1 = Math.max(...xs) + pad, y0 = Math.min(...ys) - pad, y1 = Math.max(...ys) + pad;
  const k = Math.min(mini.width / (x1 - x0), mini.height / (y1 - y0));
  mv = { k, ox: (mini.width - (x1 - x0) * k) / 2 - x0 * k, oy: (mini.height - (y1 - y0) * k) / 2 + y1 * k };
  mc.clearRect(0, 0, mini.width, mini.height);
  for (const c of s) {
    mc.fillStyle = `rgba(216,186,130,${Math.min(0.95, 0.2 + c.n / 90)})`;
    const w = map.size * k * 0.92; mc.fillRect(mv.ox + c.x * k - w / 2, mv.oy - c.y * k - w / 2, w, w);
  }
  const [x, y] = toGame(orbit.target), d = new THREE.Vector3(); camera.getWorldDirection(d);
  mc.save(); mc.translate(mv.ox + x * k, mv.oy - y * k); mc.rotate(Math.atan2(d.z, d.x));
  mc.fillStyle = '#ff6b4a'; mc.beginPath(); mc.moveTo(13, 0); mc.lineTo(-8, 8); mc.lineTo(-8, -8); mc.fill(); mc.restore();
}
mini.onclick = (ev) => {
  if (!mv) return;
  const r = mini.getBoundingClientRect();
  go(((ev.clientX - r.left) * mini.width / r.width - mv.ox) / mv.k, (mv.oy - (ev.clientY - r.top) * mini.height / r.height) / mv.k);
};
function go(x, y, z, near) {
  const t = toWorld(x, y, z ?? 4), off = near ? new THREE.Vector3(0, 6, 11) : camera.position.clone().sub(orbit.target).setLength(45);
  if (!(off.y > 5)) off.set(20, 25, 30);
  orbit.target.copy(t); camera.position.copy(t).add(off); miniAt = '';
}
function drawProps() {
  const q = $('#find').value.toLowerCase().split(/\s+/).filter(Boolean), list = $('#props'); list.replaceChildren();
  const hit = props.filter((p) => (listOf(p) === kind || kind === 'prop' && p.kind === 'prop' && q.length) && q.every((w) => `${p.name} ${label(p)} ${p.from || ''}`.toLowerCase().includes(w))).sort((a, b) => b.n - a.n);
  if (hit.length > 300) { const d = document.createElement('p'); d.className = 'hint'; d.textContent = `300 of ${hit.length.toLocaleString()} shown. Type to find the rest.`; list.append(d); }
  for (const p of hit.slice(0, 300)) {
    const b = document.createElement('button'), n = document.createElement('small');
    b.textContent = label(p); b.title = p.title ? `${p.title} (${p.name})` : p.name + (p.own ? ' (only in its own place)' : ''); n.textContent = p.home || p.n || ''; b.append(n);
    b.onclick = guard(async () => { const s = startPlacing(p); b.classList.add('on'); b.blur(); await s; }); list.append(b);
  }
  if (!hit.length) { const d = document.createElement('p'); d.className = 'hint'; d.textContent = q.length ? 'Nothing on this map matches that.' : map.land === 'sea' && WALKS.has(kind) ? 'These need ground to walk on. Start a new map from the bare island to use them.' : 'This map has none of these.'; list.append(d); }
}
$('#find').oninput = drawProps;
let kind = 'prop';
for (const [k, t] of Object.entries(KINDS)) {
  const b = document.createElement('button'); b.textContent = t; b.dataset.k = k; b.setAttribute('aria-pressed', k === kind);
  b.onclick = () => { kind = k; stopPlacing(); for (const o of $('#kinds').children) o.setAttribute('aria-pressed', o.dataset.k === k); drawProps(); };
  $('#kinds').append(b);
}
/// Only the kinds this map has, each with how many.
function drawKinds() {
  const n = {}; for (const p of props) n[listOf(p)] = (n[listOf(p)] || 0) + 1;
  for (const b of $('#kinds').children) { const c = n[b.dataset.k] || 0; b.hidden = !c; b.textContent = `${KINDS[b.dataset.k]} ${c}`; }
  if (!n[kind]) { kind = Object.keys(KINDS).find((k) => n[k]) || 'prop'; for (const o of $('#kinds').children) o.setAttribute('aria-pressed', o.dataset.k === kind); }
}

// ---------------------------------------------------------------- files and game
function project() {
  const e = [...doc.values()].filter((x) => x.key !== 'start');
  return { name: $('#name').value.trim(), map: map.id, edits: {
    moves: e.filter((x) => x.kind === 'move').map((x) => ({ datafile: x.cell, resource_id: x.key, name: x.name, matrix: x.m })),
    adds: e.filter((x) => x.kind === 'add').map((x) => ({ datafile: x.srcCell, source_id: x.src, from: x.from, into: x.cell, matrix: x.m, ship: x.ship, quest: x.quest, travel: x.travel, place: x.place, group: x.group, part: x.part, mark: x.mark, route: x.route })),
    hides: e.filter((x) => x.kind === 'hide').map((x) => ({ datafile: x.cell, resource_id: x.key })),
    goals: [...goals].filter(([id]) => inGoal(id).length).map(([id, reward]) => ({ id, reward })),
    own: map.land ? (({ elements: m }) => ({ land: map.land, start: [m[12], m[13], m[14] + 0.3], turn: heading(m), sky: extra.sky }))(objects.get('start').matrix) : undefined,
    missions: map.land ? tale.out() : undefined,
    ground: terrain === EMPTY ? undefined : terrain,
  } };
}
let saved = { s: JSON.stringify([[], [], EXTRA()]), t: EMPTY }, savedName = '';
const unsaved = () => !same(snap(), saved) || $('#name').value.trim() !== savedName;
setInterval(() => { $('#save').textContent = unsaved() ? 'Save •' : 'Save'; $('#save').title = unsaved() ? 'Changes not saved yet' : 'Saved'; }, 700);
// Changes not saved yet are kept in this browser every 20 s, and offered when the page opens again (closed tab, crash, power cut).
const DRAFT = 'ac4map-draft'; let drafted = false;
function keepDraft() {
  if (!map || !$('#build').hidden) return;
  try {
    if (unsaved()) { localStorage.setItem(DRAFT, JSON.stringify({ at: Date.now(), key: openedKey, p: project() })); drafted = true; }
    else if (drafted) { localStorage.removeItem(DRAFT); drafted = false; }
  } catch (e) { console.warn('draft not kept', e); } // too big for the browser's store
}
setInterval(keepDraft, 20000); addEventListener('pagehide', keepDraft);
async function offerDraft() {
  let d = null; try { d = JSON.parse(localStorage.getItem(DRAFT)); } catch { /* damaged */ }
  if (!d || !d.p) return;
  if (!confirm(`“${d.p.name || 'A map without a name'}” had changes that weren’t saved (${new Date(d.at).toLocaleString()}). Bring them back?`)) { localStorage.removeItem(DRAFT); return; }
  await showProject(d.p, d.key); saved = { s: '', t: null }; savedName = ''; drafted = true; say('Your unsaved changes are back. Save to keep them.');
}
// The file a map is saved in, and the mod it goes into the game as: its name, letters A-Z and digits only.
const keyOf = (n) => `Map${n.replace(/[^A-Za-z0-9]/g, '')}`;
let installed = [], openedKey = '';
const inGame = () => !!openedKey && installed.includes(openedKey);
async function refreshGame() { const s = await api('/api/status'); installed = s.installed || []; $('#remove').disabled = !inGame(); $('#remove').title = inGame() ? `Take “${$('#name').value}” out of the game` : 'This map is not in the game'; return s; }
async function listProjects() {
  $('#open').replaceChildren(new Option('Open…', ''), ...(await api('/api/projects')).map((p) => new Option(p.name, p.key)));
}
async function save() {
  try { await api('/api/save', project()); }
  catch (e) {
    const m = /^conflict:(.*)$/s.exec(e.message); if (!m) throw e;
    if (!confirm(`“${m[1]}” is saved under the same file name (names keep only the letters A-Z and digits). Replace it with this map?`)) throw new Error('Not saved. Give this map another name.');
    await api('/api/save?replace=1', project());
  }
  saved = snap(); savedName = $('#name').value.trim(); openedKey = keyOf(savedName); await listProjects(); await refreshGame();
}
$('#save').onclick = guard(async () => { await save(); say('Saved.'); });
// One small file with the edits only: what someone else needs to build the same map from their own game.
$('#share').onclick = guard(async () => {
  await save(); const key = `Map${$('#name').value.replace(/[^A-Za-z0-9]/g, '')}`, s = await api(`/api/share?name=${key}`);
  const a = document.createElement('a'); a.href = URL.createObjectURL(new Blob([JSON.stringify(s)], { type: 'application/json' }));
  a.download = `${key.slice(3)}.ac4map`; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 10000);
  const more = s.maps.slice(1).map((p) => p.name);
  say(`Saved as ${a.download} in your downloads.${more.length ? ` ${more.join(' and ')} came along, because a boat leads there.` : ''} Send it to anyone with Map Studio and the game.`);
});
$('#import').onclick = () => $('#file').click();
$('#file').onchange = guard(async () => {
  const f = $('#file').files[0]; $('#file').value = ''; if (!f) return;
  if (unsaved() && !confirm('Open another map? Changes you haven’t saved are lost.')) return;
  const r = await fetch('/api/import', { method: 'POST', body: f }), keys = await r.json(); if (!r.ok) throw new Error(keys.error);
  await listProjects(); await openProject(keys[0]); const more = keys.slice(1).map((k) => k.slice(3));
  say(`Added ${$('#name').value}. Press “Put in game” to play it.${more.length ? ` A boat leads to ${more.join(' and ')}: open that one and put it in the game too.` : ''}`);
});
async function openProject(n) {
  await showProject(await api(`/api/project?name=${n}`), n); saved = snap(); savedName = $('#name').value.trim(); say(`Opened ${savedName}.`);
}
// p: a saved map or a draft, n: its file. All of it or nothing: half a map under its name would be saved over the whole one.
async function showProject(p, n) {
  try { await fillProject(p); } catch (e) {
    if (e instanceof Stale) throw e;
    $('#name').value = ''; if (map) await openMap(map.which).catch(() => {});
    throw new Error(`“${p.name}” could not be opened (${e.message}). Its saved file is unchanged.`);
  }
  openedKey = n; await refreshGame();
}
async function fillProject(p) {
  $('#name').value = p.name;
  await openMap(p.edits.own ? `${p.map}+${p.edits.own.land}` : p.map); $('#name').value = p.name;
  const at = (x) => x.matrix || [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x.x, x.y, x.z, 1], D = p.edits;
  for (const x of D.moves) doc.set(x.resource_id, { key: x.resource_id, kind: 'move', cell: x.datafile, name: x.name, what: (await source(x.datafile, x.resource_id)).kind, m: at(x) });
  for (const x of D.hides) { const it = await source(x.datafile, x.resource_id); doc.set(x.resource_id, { key: x.resource_id, kind: 'hide', cell: x.datafile, name: it.name, what: it.kind }); }
  if (D.own) {
    const m = new THREE.Matrix4().makeRotationZ(THREE.MathUtils.degToRad(D.own.turn || 0)).setPosition(D.own.start[0], D.own.start[1], D.own.start[2] - 0.3).elements;
    doc.set('start', { key: 'start', kind: 'move', name: START, what: 'start', m: [...m] });
  }
  if (D.ground) terrain = { ...EMPTY, ...D.ground };
  for (const g of D.goals || []) goals.set(g.id, g.reward);
  $('#build').hidden = false; $('#build').textContent = `Opening ${p.name}…`; lock(true);
  // every piece's source asked for at once (one after the other took seconds on a big map)
  const its = await Promise.all(D.adds.map((x) => source(x.datafile, x.source_id, x.quest && x.quest.look, x.from))).finally(() => { $('#build').hidden = true; lock(false); });
  for (const [i, x] of D.adds.entries()) {
    const it = its[i], key = `new${++counter}`;
    doc.set(key, { key, kind: 'add', cell: x.into || x.datafile, srcCell: x.datafile, src: x.source_id, from: x.from, ship: x.ship, own: it.own, name: x.ship || it.name, what: it.kind, m: at(x), quest: x.quest, travel: x.travel, place: x.place, group: x.group, part: x.part, mark: x.mark, route: x.route });
  }
  extra = { missions: D.missions || [], sky: (D.own && D.own.sky) || {} };
  const first = [...doc.values()].find((e) => e.m); if (first) go(first.m[12], first.m[13], first.m[14]);
  restore(snap());
}
$('#open').onchange = guard(async () => {
  const n = $('#open').value; $('#open').value = ''; if (!n) return;
  if (unsaved() && !confirm('Open another map? Changes you haven’t saved are lost.')) return;
  await openProject(n);
});
// Put in game: the build runs on its own on the server (about half a minute); the page shows how long it has taken.
$('#install').onclick = guard(async () => {
  const no = map.land && tale.problem(); if (no) throw new Error(no);
  await save();
  try { await api('/api/install', project()); }
  catch (e) {
    const m = /^room:(.*)$/s.exec(e.message); if (!m && e.message !== 'ingame:') throw e;
    if (!confirm(!m ? 'The game has room for one map of your own, and the one you made with the in-game Map Creator is in it now. Put this one in instead? (The other one is set aside, and comes back when you take this one out.)' : `The game has room for one map of your own, and “${m[1]}” is in it now. Take “${m[1]}” out of the game and put this one in? (“${m[1]}” stays saved here.)`)) return;
    await api('/api/install?replace=1', project());
  }
  const t0 = Date.now(), panel = $('#build'); let b; lock(true); panel.hidden = false;
  try {
    for (;;) {
      panel.textContent = `Building ${$('#name').value || 'your map'}… ${Math.round((Date.now() - t0) / 1000)} s (it takes about half a minute)`;
      await sleep(1000); b = await api('/api/build'); if (!b.running) break;
    }
  } finally { lock(false); panel.hidden = true; }
  console.log(b.log); await refreshGame();
  if (!b.ok) throw new Error(`Building the map failed: ${b.error}`);
  if (b.away.length) return say(`In the game, but the boat’s map “${b.away[0].replace(/^Map/, '')}” isn’t yet. Open that one and put it in the game too, or the boat leads nowhere.`, true);
  say(map.land ? `${$('#name').value} is in the game. Start Black Flag and take the boat to it.` : `In the game. Start Black Flag and go to ${map.title} to see it.`);
});
$('#remove').onclick = guard(async () => {
  if (!inGame()) return;
  const n = savedName || openedKey.replace(/^Map/, '');
  if (!confirm(`Take “${n}” out of the game? It stays saved here, and “Put in game” brings it back.`)) return;
  const r = await api('/api/uninstall', { name: openedKey.replace(/^Map/, '') }); await refreshGame(); say(`${n} is out of the game. It is still saved here.${r.back ? ' The map you made in the game is back in.' : ''}`);
});
$('#quit').onclick = guard(async () => {
  if (unsaved() && !confirm('Close Map Studio? Changes you haven’t saved are lost.')) return;
  await api('/api/quit', {}); removeEventListener('beforeunload', leave); removeEventListener('pagehide', keepDraft); localStorage.removeItem(DRAFT);
  document.body.innerHTML = '<p style="margin:40px;font:16px Georgia,serif;color:#d8a94a">Map Studio is closed. You can close this tab.</p>';
});
function leave(e) { if (unsaved()) e.preventDefault(); }
addEventListener('beforeunload', leave);

// A map of its own: Cozumel's sky and sea, with nothing in it or with only its ground.
const START = 'Edward arrives here';
const NEW = { 'Cozumel+flat': ['New map: flat island', [68, -28, 3.5]], 'Cozumel+sea': ['New map: open sea', [0, 0, 0]], 'Cozumel+island': ['New map: bare island', [68, -28, 13.2]] };
let loadGen = 0;
async function openMap(id) {
  const gen = ++loadGen, live = () => { if (gen !== loadGen) throw new Stale(); };
  say(''); lock(true); $('#build').hidden = false; $('#build').textContent = 'Reading the map…';
  try { await openMapNow(id, live); } catch (e) { if (!(e instanceof Stale)) { $('#map').value = ''; throw new Error(`${e.message} - pick a map again.`); } throw e; }
  finally { if (gen === loadGen) { lock(false); $('#build').hidden = true; } }
}
async function openMapNow(id, live) {
  stopPlacing(); select(null);
  map = null;
  for (const g of objects.values()) root.remove(g);
  for (const c of [objects, loaded, geos, mats, sources, doc, walk]) c.clear(); ground.clear();
  if (brush.tool) pickTool(brush.tool); land = null; terrain = shownTerrain = EMPTY; $('#land').hidden = true;
  past.length = future.length = 0; goals = new Map(); extra = EXTRA(); saved = snap();
  const which = id, flat = id.endsWith('+flat'), [base, own] = id.replace('+flat', '+island').split('+'); id = base;
  // what the map needs, asked for all at once (one after the other took seconds more)
  const [list, props0, arr, q0, ships] = await Promise.all([api(`/api/cells?map=${id}${own ? `&land=${own}` : ''}`), api(`/api/props?map=${id}`), api('/api/arrivals'), api(`/api/quests?map=${id}`), api(`/api/ships?map=${id}`)]);
  live(); props = props0; arrivals = arr;
  const boat = props.filter((p) => p.kind === 'boat').sort((a, b) => b.n - a.n)[0]; props = props.filter((p) => p.kind !== 'boat' || p === boat); // they all look the same
  quests = q0; props.push(...quests.looks.map((l) => ({ kind: 'quest', name: l.name, look: l.id, cell: quests.cell, id: quests.id, n: 0 })));
  longCells = new Set(ships.cells);
  cells = list; byName = new Map(cells.map((c) => [c.name, c]));
  map = { ...maps.find((m) => m.id === id), land: own, which }; $('#map').value = which;
  if (own) {
    // Things that only work in their own place have no place here, and nobody can walk on water.
    $('#build').textContent = 'Reading what other maps lend to yours… (the first time takes up to half a minute)';
    const [guests, houses] = await Promise.all([own !== 'sea' ? api('/api/guests') : [], api('/api/buildings')]); live();
    if (own !== 'sea') { const here = new Set(props.filter((p) => !p.own).map((p) => p.name)); props.push(...guests.filter((p) => !here.has(p.name))); }
    const name = (m) => (maps.find((x) => x.id === m) || { title: m }).title;
    const order = (b) => (/_whole_/.test(b.name) ? '0' : '1') + house(b.name), area = (b) => b.size[0] * b.size[1];
    props.push(...houses.sort((a, b) => order(a).localeCompare(order(b)) || area(b) - area(a)).map((b) => ({ ...b, kind: 'building', home: name(b.from), title: `${b.pieces.length} parts, ${Math.round(b.size[2])} m high`, n: 0 })));
    props = props.filter((p) => !p.own && !(own === 'sea' && WALKS.has(p.kind)));
    const [x, y, z] = NEW[which][1], g = await model({ id: 'start', name: START, kind: 'start', edit: true, copy: false, parts: [], m: [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, z, 1] });
    g.userData.key = 'start'; objects.set('start', g); root.add(g); applyDoc(g);
  }
  if (own === 'island') {
    await openLand(); live(); $('#land').hidden = false;
    if (flat) { const t = land.flat(); land.load(t); setTerrain(t); $('#map').value = which; }
  }
  for (const s of ships.items) { const g = await model(s.item); live(); g.userData.key = s.item.id; g.userData.cell = s.cell; objects.set(s.item.id, g); root.add(g); applyDoc(g); }
  const far = map.size > 64; // open sea: see and zoom further
  scene.fog.near = far ? 500 : 150; scene.fog.far = far ? 1800 : 420; orbit.maxDistance = far ? 900 : 250; camera.far = far ? 3000 : 900; camera.updateProjectionMatrix();
  drawKinds(); drawProps(); drawChanges(); savedName = ''; openedKey = ''; $('#name').value = ''; refreshGame().catch(() => {});
  if (own) go(...NEW[which][1]); else if (id === 'Havana') go(103, -72.8, 3); else { const c = cells.reduce((a, b) => (a.n > b.n ? a : b)); go(c.x, c.y); }
}
$('#map').onchange = guard(async () => {
  if (unsaved() && !confirm('Switch map? Changes you haven’t saved are lost.')) { $('#map').value = map.which; return; }
  await openMap($('#map').value);
});
guard(async () => {
  maps = await api('/api/maps'); $('#map').replaceChildren(...maps.map((m) => new Option(m.title, m.id)), ...Object.entries(NEW).map(([k, v]) => new Option(v[0], k)));
  await listProjects(); await openMap('Havana');
  const s = await refreshGame(); if (!s.ready) { say(`Community Patches isn’t installed in ${s.target}, so maps can’t be put in the game.`, true); cpReady = false; $('#install').disabled = true; $('#install').title = 'Community Patches is needed to put maps in the game'; }
  await offerDraft();
})();
window.studio = { tale: () => tale, extra: () => extra, add, objects, land: () => land, terrain: () => terrain, brush, doc: () => doc, goals: () => goals, props: () => props, project, go, loaded, camera, orbit, select, openProject, standing, walk, ground, startPlacing, pending: () => pending }; // for tests
