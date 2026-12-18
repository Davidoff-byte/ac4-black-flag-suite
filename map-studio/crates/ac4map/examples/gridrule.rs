//! Cell number <-> position: col = n % W, row = n / W, x in [(col - W/2) * 32, +32). Tries widths; also why scene.rs skips entities.
use ac4map::{bf_assets::{scene, Install}, datafile::Datafile, entity, modmap::GRID_CELL_DATA_BLOCK, query};
use std::collections::BTreeMap;
fn main() {
    let dir = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    for map in ["Havana", "Kingston", "CaribbeanSea"] {
        let f = dir.join(format!("DataPC_{map}.forge"));
        let mut pts: Vec<(u32, f32, f32)> = vec![];
        let (mut lo, mut hi) = (u32::MAX, 0);
        for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK) {
            let Some(n) = e.info.name.strip_prefix("Cell").and_then(|s| s.strip_suffix("_DataBlock")).and_then(|s| s.parse::<u32>().ok()) else { continue };
            lo = lo.min(n); hi = hi.max(n);
            let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
            for r in d.records.iter().filter(|r| r.class == 0x0984_415E && r.body.len() > 13) {
                if let Ok(Some(t)) = entity::parse_transform(&r.body[13..]) { if !t.is_identity() { pts.push((n, t.translation()[0], t.translation()[1])); } }
            }
        }
        println!("{map}: cells {lo}..{hi}, {} objects", pts.len());
        let mut best: Vec<(f32, i32, f32)> = vec![];
        for w in [16, 32, 64, 128, 256] { for s in [16.0f32, 32.0, 64.0, 128.0] {
            let lvl: Vec<_> = pts.iter().filter(|p| (p.0 as i32) < w * w).collect(); if lvl.is_empty() { continue; }
            let ok = lvl.iter().filter(|p| { let c = (p.1 / s).floor() as i32 + w / 2; let r = (p.2 / s).floor() as i32 + w / 2; r * w + c == p.0 as i32 }).count();
            best.push((ok as f32 / lvl.len() as f32, w, s));
        } }
        best.sort_by(|a, b| b.0.total_cmp(&a.0));
        for b in &best[..3] { println!("  width {} size {}: {:.1}% of level-0 objects", b.1, b.2, b.0 * 100.0); }
    }
    let i = Install::open(&dir, &["DataPC_Havana", "DataPC", "DataPC_extra", "DataPC_extra_chr"]).unwrap();
    let mut why: BTreeMap<String, (usize, String)> = BTreeMap::new();
    for c in ["Cell00435_DataBlock", "Cell00434_DataBlock", "Cell00433_DataBlock"] {
        let s = scene::load_cell(&i, c, None).unwrap();
        println!("{c}: {} placed, {} skipped", s.placed.len(), s.skipped.len());
        for k in s.skipped { let w = why.entry(k.skip.reason()).or_default(); w.0 += 1; w.1 = k.name; }
    }
    for (k, v) in why { println!("  {} x {k} ({})", v.0, v.1); }
}
