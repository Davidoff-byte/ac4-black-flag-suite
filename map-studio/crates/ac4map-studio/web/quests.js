// Quests of a map of your own: the list, the steps, and what they point at on the map. Also where guards walk, and the sky.
import * as THREE from 'three';

const DO = { go: 'Go to a place', collect: 'Find quest items', kill: 'Kill someone', wait: 'Wait' };
const FIRST = { go: 'Go to the marker', collect: 'Find what is hidden here', kill: 'Kill the target', wait: 'Wait here' };
const WEATHER = { sunny: 'Sunny', fog: 'Fog', rain: 'Rain', storm: 'Storm' };
export const MOST = 14; // quests on one map (mission.rs)
export const EXTRA = () => ({ missions: [], sky: {} });

function h(tag, props, ...kids) {
  const { title, hidden, ...p } = props || {}, e = Object.assign(document.createElement(tag), p);
  if (title) { e.title = title; if (tag === 'button') e.setAttribute('aria-label', title); } if (hidden) e.hidden = true;
  e.append(...kids.filter((k) => k !== null && k !== undefined && k !== false)); return e;
}
const pickList = (options, value, set) => h('select', { onchange: (ev) => set(ev.target.value) }, ...options.map(([v, t]) => new Option(t, v, false, String(v) === String(value ?? ''))));

/// c: what the page shares with this file (app.js).
export function quests(c) {
  const $ = (s) => document.querySelector(s), box = $('#qlist'), form = $('#qedit');
  let open = null, quiet = false;
  const all = () => c.extra().missions, current = () => all().find((q) => q.uid === open);
  const guards = () => [...c.doc().values()].filter((e) => e.kind === 'add' && e.what === 'guard');
  const items = () => [...c.doc().values()].filter((e) => e.quest);
  /// A change to the quests: one step to undo. `still`: a field keeps what was typed, so nothing is drawn anew.
  function change(f, still) { c.begin(); f(); quiet = !!still; c.commit(); quiet = false; flags(); }

  // ------------------------------------------------------------ on the map
  const marks = new THREE.Group(); c.root.add(marks);
  const line = new THREE.LineBasicMaterial({ color: 0xffd23f, depthTest: false, transparent: true, fog: false }), ball = new THREE.MeshBasicMaterial({ color: 0xffd23f, depthTest: false, transparent: true, fog: false });
  const signs = new Map(), dot = new THREE.SphereGeometry(0.14, 10, 8);
  function sign(text, x, y, z, red) {
    const k = text + red;
    if (!signs.has(k)) {
      const cv = h('canvas', { width: 64, height: 64 }), g = cv.getContext('2d'); g.fillStyle = red ? '#d8452e' : '#ffd23f'; g.beginPath(); g.arc(32, 32, 30, 0, 7); g.fill();
      g.fillStyle = red ? '#fff' : '#1a1509'; g.font = '600 36px "Segoe UI",sans-serif'; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText(text, 32, 34);
      signs.set(k, new THREE.SpriteMaterial({ map: new THREE.CanvasTexture(cv), depthTest: false, sizeAttenuation: false, fog: false }));
    }
    const s = new THREE.Sprite(signs.get(k)); s.position.set(x, y, z); s.scale.setScalar(0.045); s.renderOrder = 12; marks.add(s);
  }
  function path(points, round) {
    const l = new (round ? THREE.LineLoop : THREE.Line)(new THREE.BufferGeometry().setFromPoints(points), line); l.renderOrder = 10; l.frustumCulled = false; marks.add(l);
  }
  const near = (x, y, z) => new THREE.Vector3(x, y, (c.height(x, y) ?? z) + 0.15);
  function flags() {
    for (const o of marks.children) if (o.geometry && o.geometry !== dot && !o.isSprite) o.geometry.dispose(); marks.clear();
    for (const e of [...c.doc().values()].filter((x) => x.kind === 'add' && x.route)) {
      path(e.route.points.map((p) => new THREE.Vector3(p[0], p[1], p[2] + 0.15)), e.route.round);
      for (const p of e.route.points) { const b = new THREE.Mesh(dot, ball); b.position.set(p[0], p[1], p[2] + 0.15); b.renderOrder = 10; marks.add(b); }
    }
    const q = current(); if (!q) return;
    q.steps.forEach((s, i) => {
      const n = String(i + 1);
      if (s.do === 'go' && s.at) {
        const [x, y, z] = s.at; path(Array.from({ length: 64 }, (_, k) => near(x + s.radius * Math.cos(k * Math.PI / 32), y + s.radius * Math.sin(k * Math.PI / 32), z)), true);
        path([new THREE.Vector3(x, y, z), new THREE.Vector3(x, y, z + 3)]); sign(n, x, y, z + 3.4, false);
      }
      const on = s.do === 'kill' ? guards().filter((e) => s.marks.includes(e.mark)) : s.do === 'collect' ? items().filter((e) => s.items.includes(e.quest.uid)) : [];
      for (const e of on) sign(n, e.m[12], e.m[13], e.m[14] + 2.6, s.do === 'kill');
    });
  }
  const spot = (text, done) => c.aim(text, (ev) => { const p = c.ground(ev); if (p) done(p.map((v) => Math.round(v * 100) / 100)); });

  // ------------------------------------------------------------ the form
  const num = (value, set, more) => h('input', { type: 'number', value: value ?? '', ...more, onchange: (ev) => { const v = ev.target.value.trim() === '' ? undefined : Math.min(+(more.max ?? 1e6), Math.max(+(more.min ?? 0), +ev.target.value)); ev.target.value = v ?? ''; change(() => set(v), true); } });
  const text = (value, set, more) => h('input', { value, maxLength: 120, ...more, onchange: (ev) => change(() => set(ev.target.value.trim()), true) });
  function step(q, s, i) {
    const move = (by) => change(() => { q.steps.splice(i, 1); q.steps.splice(i + by, 0, s); });
    const kind = pickList(Object.entries(DO), s.do, (v) => change(() => {
      const t = s.text === FIRST[s.do] ? FIRST[v] : s.text; for (const k of ['at', 'radius', 'seconds', 'items', 'marks', 'who']) delete s[k];
      Object.assign(s, { do: v, text: t }, { go: { radius: 5 }, wait: { seconds: 30 }, collect: { items: [] }, kill: { marks: [], who: '' } }[v]);
    }));
    let body;
    if (s.do === 'go') body = [h('div', { className: 'row' },
      h('button', { textContent: s.at ? 'Pick another place' : 'Pick the place', className: s.at ? '' : 'main', onclick: () => spot('Click where Edward has to go · Esc to stop', (p) => { change(() => { s.at = p; }); c.stop(); }) }),
      s.at && h('button', { textContent: 'Show', onclick: () => c.go(...s.at, true) })),
      h('label', {}, 'How close, metres', num(s.radius, (v) => { s.radius = v ?? 5; }, { min: 1, max: 200, step: 1 }))];
    else if (s.do === 'wait') body = [h('label', {}, 'Seconds', num(s.seconds, (v) => { s.seconds = v ?? 30; }, { min: 1, max: 3600, step: 1 }))];
    else if (s.do === 'collect') {
      const l = items(); body = [l.length ? h('div', { className: 'ticks' }, ...l.map((e) => h('label', { className: 'check' }, h('input', { type: 'checkbox', checked: s.items.includes(e.quest.uid), onchange: (ev) => change(() => {
        s.items = ev.target.checked ? [...s.items, e.quest.uid] : s.items.filter((u) => u !== e.quest.uid); if (ev.target.checked) c.inQuest(e.quest);
      }) }), e.quest.name))) : h('p', { className: 'hint', textContent: 'Add quest items to the map first, then tick them here.' })];
    } else {
      const n = guards().filter((e) => s.marks.includes(e.mark)).length;
      body = [h('button', { textContent: n ? `${n} picked. Change` : 'Pick who', className: n ? '' : 'main', onclick: () => c.aim('Click the guards to kill, again to let one go · Esc when done', (ev) => {
        const e = c.thing(ev); if (!e || e.kind !== 'add' || e.what !== 'guard') { c.say('Only guards you added can be a target.', true); return; }
        change(() => { if (!e.mark) e.mark = c.fresh(guards().map((x) => x.mark), 999); s.marks = s.marks.includes(e.mark) ? s.marks.filter((m) => m !== e.mark) : [...s.marks, e.mark]; });
      }) }), h('label', {}, 'Name over their heads', text(s.who || '', (v) => { s.who = v; }, { maxLength: 40, placeholder: 'kill' }))];
    }
    const sky = s.sky || {}, set = (k, v) => { s.sky = { ...s.sky }; if (v === undefined || v === '') delete s.sky[k]; else s.sky[k] = v; if (!Object.keys(s.sky).length) delete s.sky; };
    const more = h('details', { open: !!(s.limit || s.unseen || s.sky) }, h('summary', { textContent: 'Make it harder, change the sky' }),
      h('label', {}, 'Time limit, seconds', num(s.limit, (v) => { if (v) s.limit = v; else delete s.limit; }, { min: 5, max: 3600, placeholder: 'none' })),
      h('label', { className: 'check' }, h('input', { type: 'checkbox', checked: !!s.unseen, onchange: (ev) => change(() => { if (ev.target.checked) s.unseen = true; else delete s.unseen; }, true) }), 'Being seen ends the quest'),
      h('div', { className: 'two' }, h('label', {}, 'Weather', pickList([['', 'As it is'], ...Object.entries(WEATHER)], sky.weather, (v) => change(() => set('weather', v), true))),
        h('label', {}, 'Hour', num(sky.hour, (v) => set('hour', v), { min: 0, max: 24, step: 0.5, placeholder: 'as it is' }))));
    return h('li', { className: 'step' },
      h('div', { className: 'top' }, h('b', { textContent: i + 1 }), kind,
        h('button', { className: 'x', textContent: '↑', title: 'Earlier', disabled: !i, onclick: () => move(-1) }), h('button', { className: 'x', textContent: '×', title: 'Delete this step', onclick: () => change(() => q.steps.splice(i, 1)) })),
      h('label', {}, 'What the game tells the player', text(s.text, (v) => { s.text = v; }, {})), ...body, more);
  }
  function draw() {
    $('#quests').hidden = !c.own(); if (!c.own()) { open = null; flags(); return; }
    if (!current()) open = null;
    if (!quiet) {
      const add = () => change(() => {
        const uid = c.fresh(all().map((q) => q.uid + 1), MOST) - 1, last = all().at(-1);
        all().push({ uid, name: `Quest ${all().length + 1}`, about: '', reward: 500, ...(last ? { after: last.uid } : {}), steps: [] }); open = uid;
      });
      box.replaceChildren(...all().map((q) => h('li', {}, h('button', { className: 'go', textContent: q.name || 'No name', ariaExpanded: q.uid === open, onclick: () => { open = open === q.uid ? null : q.uid; c.stop(); draw(); } }),
        h('button', { className: 'x', textContent: '×', title: 'Delete this quest', onclick: () => change(() => { for (const o of all()) if (o.after === q.uid) { if (q.after === undefined) delete o.after; else o.after = q.after; } c.extra().missions = all().filter((o) => o !== q); }) }))),
      h('li', {}, h('button', { textContent: 'New quest', disabled: all().length >= MOST, onclick: add })));
      const q = current(); form.hidden = !q;
      if (q) {
        const follows = (a) => { for (let n = 0; a && n < MOST; n++) { if (a.uid === q.uid) return true; a = all().find((o) => o.uid === a.after); } return false; };
        form.replaceChildren(h('label', {}, 'Name', text(q.name, (v) => { q.name = v; box.children[all().indexOf(q)].firstChild.textContent = v || 'No name'; }, { maxLength: 40 })),
          h('label', {}, 'What it is about', text(q.about || '', (v) => { q.about = v; }, { maxLength: 200 })),
          h('div', { className: 'two' }, h('label', {}, 'Starts', pickList([['', 'On arrival'], ...all().filter((o) => !follows(o)).map((o) => [o.uid, `After ${o.name}`])], q.after, (v) => change(() => { if (v === '') delete q.after; else q.after = +v; }, true))),
            h('label', {}, 'Reward, R', num(q.reward, (v) => { q.reward = Math.round(v ?? 0); }, { min: 0, max: 100000, step: 50 }))),
          h('ol', {}, ...q.steps.map((s, i) => step(q, s, i))),
          h('button', { textContent: 'Add a step', onclick: () => change(() => q.steps.push({ do: 'go', text: FIRST.go, radius: 5 })) }));
      }
    }
    const no = problem(); $('#qbad').hidden = !no; $('#qbad').textContent = no || '';
    drawSky(); flags();
  }
  /// Why a quest can't be played yet, or nothing.
  function problem() {
    for (const q of out()) {
      const at = (i) => `“${q.name}”, step ${i + 1}: `;
      if (!q.name) return 'A quest has no name yet.';
      if (!q.steps.length) return `“${q.name}” has no steps yet.`;
      for (const [i, s] of q.steps.entries()) {
        if (s.do === 'go' && !s.at) return `${at(i)}pick the place.`;
        if (s.do === 'kill' && !s.marks.length) return `${at(i)}pick who has to die.`;
        if (s.do === 'collect' && !s.items.length) return `${at(i)}pick what to find.`;
      }
    }
    return null;
  }
  /// The quests as they are saved: without what is no longer on the map.
  function out() {
    const g = new Set(guards().map((e) => e.mark)), it = new Set(items().map((e) => e.quest.uid));
    return all().map((q) => ({ ...q, steps: q.steps.map((s) => (s.do === 'kill' ? { ...s, marks: s.marks.filter((m) => g.has(m)) } : s.do === 'collect' ? { ...s, items: s.items.filter((u) => it.has(u)) } : s)) }));
  }

  // ------------------------------------------------------------ the sky of the whole map
  const skySet = (k, v) => change(() => { const s = c.extra().sky; if (v === undefined || v === '' || v === false) delete s[k]; else s[k] = v; }, true);
  $('#sweather').replaceChildren(new Option('Changes by itself', ''), ...Object.entries(WEATHER).map(([k, t]) => new Option(`Always ${t.toLowerCase()}`, k)));
  $('#sweather').onchange = (ev) => skySet('weather', ev.target.value);
  for (const [id, k, most] of [['#shour', 'hour', 24], ['#ssea', 'sea', 12]]) $(id).onchange = (ev) => { const v = ev.target.value.trim(); skySet(k, v === '' || !Number.isFinite(+v) ? undefined : Math.min(most, Math.max(0, +v))); drawSky(); };
  $('#sstill').onchange = (ev) => skySet('still', ev.target.checked);
  function drawSky() { const s = c.extra().sky; $('#sky').hidden = !c.own(); $('#sweather').value = s.weather || ''; $('#shour').value = s.hour ?? ''; $('#ssea').value = s.sea ?? ''; $('#sstill').checked = !!s.still; }

  // ------------------------------------------------------------ where a guard walks
  let who = null;
  const way = (f) => () => { const e = who && c.doc().get(who); if (e) f(e); };
  function drawWalk(e, item) {
    who = e && c.own() && e.kind === 'add' && (e.what === 'ship' || e.what === 'guard' && item.route && item.route.length) ? e.key : null;
    $('#walk').hidden = !who; if (!who) return;
    const r = e.route; const sails = e.what === 'ship'; $('#wclear').hidden = !r || sails; $('#wmore').hidden = !r; $('#wstill').hidden = sails;
    $('#wdraw').textContent = sails ? 'Draw its course' : r ? 'Draw it again' : 'Draw where he walks';
    $('#wsum').textContent = sails ? (r ? `Sails round a course with ${r.points.length} points.` : 'No room to sail here. Draw a course, or move it to open water.') : r ? `Your own walk with ${r.points.length} stops.` : 'Walks the way he does in the game.';
    if (r) { $('#wround').checked = r.round; if (document.activeElement !== $('#wstand')) $('#wstand').value = r.points[0][3]; }
  }
  // Ships don't look out for land that isn't in the base map: in the game they sailed straight over an island. So a course
  // keeps `OFF` metres away from anything shallower than `DEEP`.
  const OFF = 30, DEEP = -5;
  const deep = (x, y) => [[0, 0], [OFF, 0], [-OFF, 0], [0, OFF], [0, -OFF]].every(([a, b]) => { const h = c.height(x + a, y + b); return h === null || h === undefined || h <= DEEP; });
  function clear(a, b) {
    const n = Math.max(1, Math.ceil(Math.hypot(b[0] - a[0], b[1] - a[1]) / 10));
    for (let i = 0; i <= n; i++) if (!deep(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n)) return false;
    return true;
  }
  // A round course for a ship that was just put down: the widest one that fits, the way it is pointing if it can.
  function course(m) {
    const way = Math.atan2(m[5], m[4]);
    for (const r of [150, 110, 80]) for (let k = 0; k < 12; k++) {
      const a = way + (k % 2 ? 1 : -1) * Math.ceil(k / 2) * Math.PI / 6, mid = [m[12] + Math.cos(a) * r, m[13] + Math.sin(a) * r];
      const p = [...Array(6)].map((_, i) => { const t = a + Math.PI + i * Math.PI / 3; return [mid[0] + Math.cos(t) * r, mid[1] + Math.sin(t) * r, m[14], 0].map((v) => Math.round(v * 10) / 10); });
      if (p.every((q, i) => clear(q, p[(i + 1) % 6]))) return { points: p, round: true };
    }
    return undefined;
  }
  $('#wdraw').onclick = way((e) => {
    const points = [[e.m[12], e.m[13], e.m[14], e.route ? e.route.points[0][3] : 0]], sails = e.what === 'ship', round = sails || (e.route ? e.route.round : false);
    c.aim(sails ? 'Click each place it sails to, in order. It goes round and round · Esc when done' : 'Click each place he walks to, in order · Esc when done', (ev) => {
      const p = sails ? c.afloat(ev) : c.ground(ev);
      if (sails && (!p || !clear(points.at(-1), p))) { c.say('There is land or shallow water in the way. Keep well off the shore.', true); return; }
      if (!sails && (!p || c.standing(p) === null)) { c.say('He can’t walk there. Stay on the green ground.', true); return; }
      if (points.length >= 64) { c.say('That’s the most stops one walk can have.', true); return; }
      c.say(''); points.push([...p.map((v) => Math.round(v * 100) / 100), points[0][3]]);
      c.begin(); e = c.doc().get(e.key); if (!e) { c.stop(); return; } e.route = { points: points.map((x) => [...x]), round }; c.commit(); c.shown(e.key); flags();
    }, true);
  });
  $('#wclear').onclick = way((e) => { change(() => { delete e.route; }); c.shown(e.key); });
  $('#wround').onchange = way((e) => change(() => { e.route.round = $('#wround').checked; }));
  $('#wstand').onchange = way((e) => change(() => { const v = Math.min(600, Math.max(0, +$('#wstand').value || 0)); for (const p of e.route.points) p[3] = v; }));

  return { draw, drawWalk, course, flags, out, problem, open: (uid) => { open = uid; draw(); } };
}
