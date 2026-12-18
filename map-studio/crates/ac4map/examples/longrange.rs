//! LongRange cells: number, spread of their objects; and every layer-free ship object. args: forge
use ac4map::{datafile::Datafile, entity, modmap, query};
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let mut best = vec![];
    let mut all = vec![];
    for e in &query::load_entries(&f).unwrap().entries {
        let Some(n) = e.info.name.strip_suffix("_LongRange_DataBlock").and_then(|s| s.strip_prefix("Cell")).and_then(|s| s.parse::<i64>().ok()) else { continue };
        let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        let mut p = vec![];
        for r in d.records.iter().filter(|r| r.class == 0x0984_415E) {
            let Some(t) = entity::parse_transform(&r.body[13..]).ok().flatten() else { continue };
            let q = t.translation(); if q[0] == 0.0 { continue; }
            p.push((q[0], q[1]));
            if r.table_extra.is_empty() && ["NAV_SCH", "NAV_FSH", "NAV_BRG", "NAV_GUN", "NAV_FRG", "NAV_MOW", "NAV_Abandoned", "NAV_Patrol", "Whal", "Convoy"].iter().any(|s| r.name.starts_with(s)) {
                all.push(format!("{} {:#x} {} {:.0?} body {}", e.info.name, r.id, r.name, q, r.body.len()));
            }
        }
        if !p.is_empty() { best.push((n, p)); }
    }
    let tot: usize = best.iter().map(|b| b.1.len()).sum();
    println!("{} long range cells with objects, numbers {:?}..{:?}", best.len(), best.iter().map(|b| b.0).min(), best.iter().map(|b| b.0).max());
    for w in [4i64, 8, 16, 32, 64] { for s in [128f32, 256.0, 512.0, 1024.0] {
        let hit: usize = best.iter().map(|(n, p)| p.iter().filter(|q| ((q.1 / s).floor() as i64 + w / 2) * w + (q.0 / s).floor() as i64 + w / 2 == *n).count()).sum();
        if hit * 4 > tot { println!("grid {w} x {s} m: {hit} of {tot}"); }
    } }
    for a in all { println!("{a}"); }
}
