//! The scene, the edit list, and the HTML editor they are exchanged through.
//!
//! Two halves:
//!  * [`build_scene`] reads a forge and extracts every placed entity, with its name, id and position.
//!  * [`apply_edits`] takes a list of moves and writes a repacked forge.
//!
//! Between them sits [`render_html`], which produces a self-contained interactive page: a top-down
//! view of the map where entities can be selected and dragged, exporting an edit list that
//! `apply_edits` consumes. The page is a single file with no external requests, so the editor works
//! offline and nothing leaves the machine.

use std::collections::BTreeMap;
use std::path::Path;

use serde::{Deserialize, Serialize};

use crate::entity::{self, EntityTransform};
use crate::error::{Error, Result};
use crate::layout::EntryRecord;
use crate::query;

/// One placed entity, as exchanged with the editor.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SceneEntity {
    /// The datafile it lives in.
    pub datafile: String,
    /// Resource id, as `0x`-prefixed 16-digit hex (kept a string so no consumer can lose precision).
    pub resource_id: String,
    /// The entity's name.
    pub name: String,
    /// World position, metres.
    pub x: f32,
    /// World position, metres.
    pub y: f32,
    /// World position, metres.
    pub z: f32,
}

/// One requested move.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Move {
    /// The datafile the entity lives in.
    pub datafile: String,
    /// Resource id as hex.
    pub resource_id: String,
    /// The entity's name, for reporting.
    #[serde(default)]
    pub name: String,
    /// New world position.
    pub x: f32,
    /// New world position.
    pub y: f32,
    /// New world position.
    pub z: f32,
}

/// A whole edit session.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct EditList {
    /// Which forge the edits were authored against.
    #[serde(default)]
    pub forge: String,
    /// The moves.
    pub moves: Vec<Move>,
}

/// Format a resource id the way the edit list carries it.
pub fn hex_id(v: u64) -> String {
    format!("0x{v:016X}")
}

/// Parse an id in any of the forms the editor might emit.
pub fn parse_hex_id(s: &str) -> Option<u64> {
    let t = s.trim();
    let t = t.strip_prefix("0x").or_else(|| t.strip_prefix("0X")).unwrap_or(t);
    u64::from_str_radix(t, 16).ok()
}

/// Rebuild a resource's serialized fields with a new translation, preserving everything else.
///
/// The hierarchy tag that precedes the matrix is preserved: dropping it would make the result one
/// byte short and silently push the writer onto its full-rebuild path.
pub fn with_translation(data: &[u8], t: &EntityTransform, to: [f32; 3]) -> Result<Vec<u8>> {
    let off = t.offset_in_data;
    if off + 64 > data.len() {
        return Err(Error::Layout {
            what: "with_translation",
            offset: off as u64,
            detail: format!("matrix at {off} does not fit in {} bytes", data.len()),
        });
    }
    let mut out = Vec::with_capacity(data.len());
    out.extend_from_slice(&data[..off]);
    out.extend_from_slice(&t.with_translation(to).to_bytes());
    out.extend_from_slice(&data[off + 64..]);
    Ok(out)
}

/// Extract every placed entity from a forge.
///
/// `only_datafile` restricts the scan to one entry, which matters because a world forge is over a
/// gigabyte and decoding all of it takes minutes. `max` caps the number returned.
pub fn build_scene(
    forge: &Path,
    only_datafile: Option<&str>,
    max: Option<usize>,
) -> Result<Vec<SceneEntity>> {
    let entries = query::load_entries(forge)?.entries;
    let selected: Vec<&EntryRecord> = match only_datafile {
        Some(name) => entries.iter().filter(|e| e.info.name == name).collect(),
        None => entries.iter().collect(),
    };

    let mut out = Vec::new();
    for e in selected {
        // A datafile that will not decode is skipped rather than aborting the whole scene; the
        // editor should still open.
        let Ok(resources) = query::read_entry_resources(forge, e) else {
            continue;
        };
        for r in &resources {
            if r.class != entity::ENTITY_CLASS {
                continue;
            }
            let Ok(Some(t)) = entity::parse_transform(r.data()) else {
                continue;
            };
            if t.is_identity() {
                continue; // not positioned by its own matrix (CLAIMS.md C48)
            }
            let p = t.translation();
            out.push(SceneEntity {
                datafile: e.info.name.clone(),
                resource_id: hex_id(r.id),
                name: r.name.clone(),
                x: p[0],
                y: p[1],
                z: p[2],
            });
            if let Some(m) = max {
                if out.len() >= m {
                    return Ok(out);
                }
            }
        }
    }
    Ok(out)
}

/// Parse an edit list.
pub fn parse_edit_list(s: &str) -> Result<EditList> {
    serde_json::from_str(s).map_err(|e| Error::Layout {
        what: "edit list",
        offset: 0,
        detail: e.to_string(),
    })
}

/// What applying an edit list did.
#[derive(Debug, Clone, Default)]
pub struct ApplyReport {
    /// Moves applied.
    pub moves_applied: usize,
    /// Datafiles that had to be rewritten.
    pub datafiles_touched: usize,
    /// Moves whose entity could not be found.
    pub not_found: Vec<String>,
    /// Moves whose new position equalled the old one.
    pub unchanged: usize,
}

/// Apply an edit list and write the resulting forge.
///
/// Moves are grouped by datafile so a datafile containing several moved entities is rebuilt once —
/// patching them one at a time would rebuild from the original bytes and keep only the last.
pub fn apply_edits(
    forge: &Path,
    list: &EditList,
    out: &Path,
) -> Result<(ApplyReport, crate::write::WriteReport)> {
    let entries = query::load_entries(forge)?.entries;

    let mut by_datafile: BTreeMap<String, Vec<&Move>> = BTreeMap::new();
    for m in &list.moves {
        by_datafile.entry(m.datafile.clone()).or_default().push(m);
    }

    let mut writer = crate::write::ForgeWriter::open(forge)?;
    let mut report = ApplyReport::default();

    for (datafile, moves) in &by_datafile {
        let Some(entry) = entries.iter().find(|e| &e.info.name == datafile) else {
            for m in moves {
                report.not_found.push(format!("{datafile}:{} no such datafile", m.name));
            }
            continue;
        };

        // Decode once; every move in this datafile is resolved against this set.
        let resources = query::read_entry_resources(forge, entry)?;

        let mut edits: Vec<(u64, Vec<u8>)> = Vec::with_capacity(moves.len());
        for m in moves {
            let Some(id) = parse_hex_id(&m.resource_id) else {
                report.not_found.push(format!("{}: bad id {:?}", m.name, m.resource_id));
                continue;
            };
            let Some(r) = resources.iter().find(|r| r.id == id) else {
                report.not_found.push(format!("{}: 0x{id:X} not in {datafile}", m.name));
                continue;
            };
            let Ok(Some(t)) = entity::parse_transform(r.data()) else {
                report.not_found.push(format!("{}: 0x{id:X} has no transform", m.name));
                continue;
            };
            let before = t.translation();
            if (before[0] - m.x).abs() < 1e-4
                && (before[1] - m.y).abs() < 1e-4
                && (before[2] - m.z).abs() < 1e-4
            {
                report.unchanged += 1;
                continue;
            }
            edits.push((id, with_translation(r.data(), &t, [m.x, m.y, m.z])?));
        }

        if edits.is_empty() {
            continue;
        }
        writer.replace_resources_data(entry.global_index as usize, &edits)?;
        report.datafiles_touched += 1;
        report.moves_applied += edits.len();
    }

    let write = writer.write_to(out)?;
    Ok((report, write))
}

/// Render a self-contained interactive editor page for a scene.
///
/// Top-down view: X to the right, Y up, Z shown as height. Entities can be selected, dragged and
/// nudged; the page exports the edit list that [`apply_edits`] consumes. Everything is inline — no
/// network access, no external assets.
pub fn render_html(forge_label: &str, entities: &[SceneEntity]) -> String {
    let data = serde_json::to_string(entities).unwrap_or_else(|_| "[]".into());
    let label = forge_label.replace('<', "&lt;").replace('>', "&gt;");

    format!(
        r##"<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<title>AC4MAP — {label}</title>
<style>
 :root {{ color-scheme: dark; }}
 html,body {{ margin:0; height:100%; background:#11151c; color:#dfe6f0;
   font:13px/1.4 ui-monospace,Consolas,monospace; }}
 #wrap {{ display:flex; height:100%; }}
 #cv {{ flex:1; display:block; cursor:crosshair; }}
 #side {{ width:330px; border-left:1px solid #2a3442; padding:10px; overflow:auto; }}
 h1 {{ font-size:14px; margin:0 0 6px; color:#7fd1ff; }}
 .k {{ color:#8da0b5; }}
 button {{ background:#1d2836; color:#dfe6f0; border:1px solid #33465e;
   border-radius:4px; padding:4px 8px; cursor:pointer; margin:2px 2px 2px 0; }}
 button:hover {{ background:#26364a; }}
 #moves {{ max-height:38vh; overflow:auto; border:1px solid #2a3442; margin:6px 0; }}
 .mv {{ padding:3px 6px; border-bottom:1px solid #1d2632; }}
 .sel {{ background:#2d3f57; }}
 textarea {{ width:100%; height:150px; background:#0c1016; color:#cfe3ff;
   border:1px solid #2a3442; font:11px ui-monospace,monospace; }}
</style></head><body>
<div id="wrap">
  <canvas id="cv"></canvas>
  <div id="side">
    <h1>AC4MAP editor</h1>
    <div class="k">forge</div><div>{label}</div>
    <div class="k" style="margin-top:6px">entities <span id="n"></span></div>
    <div class="k" style="margin-top:6px">selected</div><div id="sel">—</div>
    <div style="margin-top:6px">
      <button id="bCenter">fit</button>
      <button id="bNudge">nudge</button>
      <button id="bReset">reset</button>
    </div>
    <div class="k" style="margin-top:8px">moves <span id="nm">0</span></div>
    <div id="moves"></div>
    <div class="k">edit list (paste into <code>ac4map apply</code>)</div>
    <textarea id="out" readonly></textarea>
    <button id="bCopy">copy</button>
    <button id="bDownload">download</button>
  </div>
</div>
<script>
const E = {data};
const cv = document.getElementById('cv'), ctx = cv.getContext('2d');
let W=0,H=0, scale=1, ox=0, oy=0;
let sel=-1, drag=null;
const moves = new Map();

function resize() {{
  W = cv.width = cv.clientWidth; H = cv.height = cv.clientHeight;
  if (!isFinite(scale) || scale<=0) scale = 1;
  draw();
}}
window.addEventListener('resize', resize);

function fit() {{
  if (!E.length) return;
  let xs=E.map(e=>e.x), ys=E.map(e=>e.y);
  const minx=Math.min(...xs), maxx=Math.max(...xs), miny=Math.min(...ys), maxy=Math.max(...ys);
  const w=Math.max(maxx-minx,1), h=Math.max(maxy-miny,1);
  scale = Math.min(W/(w*1.15), H/(h*1.15));
  ox = W/2 - ((minx+maxx)/2)*scale;
  oy = H/2 + ((miny+maxy)/2)*scale;
  draw();
}}
function w2s(x,y) {{ return [ox + x*scale, oy - y*scale]; }}
function s2w(px,py) {{ return [(px-ox)/scale, (oy-py)/scale]; }}

function pos(i) {{
  const m = moves.get(i);
  return m ? [m.x,m.y] : [E[i].x,E[i].y];
}}

function draw() {{
  ctx.fillStyle='#11151c'; ctx.fillRect(0,0,W,H);
  // 50 m grid
  ctx.strokeStyle='#1a2230'; ctx.lineWidth=1; ctx.beginPath();
  const step=50;
  const x0=Math.floor(s2w(0,H)[0]/step)*step, x1=s2w(W,0)[0];
  for(let x=x0;x<x1;x+=step){{ const [sx]=w2s(x,0); ctx.moveTo(sx,0); ctx.lineTo(sx,H); }}
  const y0=Math.floor(s2w(0,H)[1]/step)*step, y1=s2w(0,0)[1];
  for(let y=y0;y<y1;y+=step){{ const [,sy]=w2s(0,y); ctx.moveTo(0,sy); ctx.lineTo(W,sy); }}
  ctx.stroke();
  // origin
  const [zx,zy]=w2s(0,0);
  ctx.strokeStyle='#33465e'; ctx.beginPath();
  ctx.moveTo(zx-8,zy); ctx.lineTo(zx+8,zy); ctx.moveTo(zx,zy-8); ctx.lineTo(zx,zy+8); ctx.stroke();

  // entities
  for (let i=0;i<E.length;i++) {{
    const [x,y]=pos(i); const [sx,sy]=w2s(x,y);
    if (sx<-20||sx>W+20||sy<-20||sy>H+20) continue;
    const moved = moves.has(i);
    ctx.fillStyle = moved ? '#ffd166' : (i===sel ? '#7fd1ff' : '#5b7ea3');
    ctx.beginPath(); ctx.arc(sx,sy, i===sel?5:3, 0, 6.2832); ctx.fill();
  }}
  if (sel>=0) {{
    const [x,y]=pos(sel); const [sx,sy]=w2s(x,y);
    ctx.strokeStyle='#7fd1ff'; ctx.lineWidth=2;
    ctx.beginPath(); ctx.arc(sx,sy,9,0,6.2832); ctx.stroke();
    ctx.fillStyle='#dfe6f0';
    ctx.fillText(E[sel].name, sx+12, sy-8);
  }}
}}

function pick(px,py) {{
  let best=-1, bd=12*12;
  for (let i=0;i<E.length;i++) {{
    const [x,y]=pos(i); const [sx,sy]=w2s(x,y);
    const d=(sx-px)*(sx-px)+(sy-py)*(sy-py);
    if (d<bd) {{ bd=d; best=i; }}
  }}
  return best;
}}

cv.addEventListener('mousedown', ev => {{
  const r=cv.getBoundingClientRect(), px=ev.clientX-r.left, py=ev.clientY-r.top;
  const hit=pick(px,py);
  if (hit>=0) {{
    sel=hit; drag={{i:hit}};
    const [wx,wy]=s2w(px,py); drag.dx=pos(hit)[0]-wx; drag.dy=pos(hit)[1]-wy;
    showSel(); draw();
  }}
}});
cv.addEventListener('mousemove', ev => {{
  if (!drag) return;
  const r=cv.getBoundingClientRect(), px=ev.clientX-r.left, py=ev.clientY-r.top;
  const [wx,wy]=s2w(px,py);
  const x=wx+drag.dx, y=wy+drag.dy;
  const cur=moves.get(drag.i) || {{...E[drag.i]}};
  cur.x=x; cur.y=y; moves.set(drag.i, {{x:x, y:y, z:cur.z, datafile:E[drag.i].datafile, resource_id:E[drag.i].resource_id, name:E[drag.i].name}});
  refresh(); draw();
}});
window.addEventListener('mouseup', () => {{ drag=null; }});

cv.addEventListener('wheel', ev => {{
  ev.preventDefault();
  const r=cv.getBoundingClientRect(), px=ev.clientX-r.left, py=ev.clientY-r.top;
  const [wx,wy]=s2w(px,py);
  scale *= ev.deltaY<0 ? 1.15 : 1/1.15;
  ox = px - wx*scale; oy = py + wy*scale;
  draw();
}}, {{passive:false}});

function nudge(dz) {{
  if (sel<0) return;
  const cur=moves.get(sel) || {{...E[sel]}};
  moves.set(sel, {{x:cur.x, y:cur.y, z:(cur.z||0)+dz, datafile:E[sel].datafile, resource_id:E[sel].resource_id, name:E[sel].name}});
  refresh(); draw();
}}

function showSel() {{
  if (sel<0) {{ document.getElementById('sel').textContent = '—'; return; }}
  const p = pos(sel), o = E[sel];
  const m = moves.get(sel);
  const z = m ? m.z : o.z;
  document.getElementById('sel').textContent =
    o.name + '  (' + p[0].toFixed(1) + ', ' + p[1].toFixed(1) + ') z=' + z.toFixed(1);
}}

function refresh() {{
  document.getElementById('n').textContent = E.length;
  document.getElementById('nm').textContent = moves.size;
  const list=document.getElementById('moves'); list.innerHTML='';
  let i=0;
  for (const [k,v] of moves) {{
    const d=document.createElement('div');
    d.className='mv'+(k===sel?' sel':'');
    const o=E[k];
    d.textContent = o.name + '  (' + o.x.toFixed(1) + ',' + o.y.toFixed(1) + ') → (' + v.x.toFixed(1) + ',' + v.y.toFixed(1) + ')';
    d.onclick = () => {{ sel=k; showSel(); draw(); refresh(); }};
    list.appendChild(d); i++;
  }}
  const out = {{ forge: {labeljson}, moves: Array.from(moves.values()).map(m => ({{
    datafile: m.datafile, resource_id: m.resource_id, name: m.name,
    x: +m.x.toFixed(4), y: +m.y.toFixed(4), z: +(m.z||0).toFixed(4)
  }})) }};
  document.getElementById('out').value = JSON.stringify(out, null, 1);
}}

document.getElementById('bCenter').onclick = fit;
document.getElementById('bNudge').onclick = () => nudge(1);
document.getElementById('bReset').onclick = () => {{ moves.clear(); refresh(); draw(); }};
document.getElementById('bCopy').onclick = () => {{
  const t=document.getElementById('out'); t.select(); document.execCommand('copy');
}};
document.getElementById('bDownload').onclick = () => {{
  const b=new Blob([document.getElementById('out').value],{{type:'application/json'}});
  const a=document.createElement('a'); a.href=URL.createObjectURL(b);
  a.download='ac4map-edits.json'; a.click();
}};

resize(); fit(); refresh();
</script></body></html>
"##,
        label = label,
        labeljson = serde_json::to_string(forge_label).unwrap_or_else(|_| "\"\"".into()),
        data = data,
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ids_round_trip() {
        let v = 0x0000_0006_4E12_AA74u64;
        assert_eq!(parse_hex_id(&hex_id(v)), Some(v));
        assert_eq!(parse_hex_id("0x10"), Some(16));
        assert_eq!(parse_hex_id("nothex"), None);
    }

    #[test]
    fn with_translation_preserves_length_and_the_leading_tag() {
        let mut d = vec![3u8];
        for v in [
            1f32, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 2.0, 3.0, 1.0,
        ] {
            d.extend_from_slice(&v.to_le_bytes());
        }
        d.extend_from_slice(&[7u8; 9]); // pretend component data

        let t = entity::parse_transform(&d).unwrap().unwrap();
        let out = with_translation(&d, &t, [9.0, 8.0, 7.0]).unwrap();

        assert_eq!(out.len(), d.len(), "length must be preserved");
        assert_eq!(out[0], 3, "hierarchy tag must survive");
        assert_eq!(&out[65..], &[7u8; 9], "trailing data must survive");

        let t2 = entity::parse_transform(&out).unwrap().unwrap();
        assert_eq!(t2.translation(), [9.0, 8.0, 7.0]);
    }
}
