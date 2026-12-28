//! Ground tiles of a built map against its solid ground: corners that stand far off the ground under them. args: forge x0 y0 x1 y1
use ac4map::{datafile::Datafile, ground, query, terrain};
use std::collections::HashMap;
fn main() {
    let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let b: Vec<f32> = a[2..6].iter().map(|s| s.parse().unwrap()).collect();
    let l = query::load_entries(p).unwrap();
    let files: Vec<Datafile> = l.entries.iter().filter(|e| e.info.name.starts_with("Cell") || e.info.name.contains("_Terrain_")).filter_map(|e| Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).ok()?).ok()).collect();
    let g = ground::Ground::read(&files.iter().flat_map(|f| &f.records).find(|r| ground::is_solid(r)).unwrap().body).unwrap();
    let mut at: HashMap<String, [f32; 3]> = HashMap::new();
    for r in files.iter().flat_map(|f| &f.records).filter(|r| r.class == ac4map::entity::ENTITY_CLASS && ground::tile_size(&r.name).is_some()) { if let Ok(q) = ground::position(&r.body) { at.insert(r.name.clone(), q); } }
    let mut bad = 0; let mut seen = 0;
    for r in files.iter().flat_map(|f| &f.records).filter(|r| r.class == terrain::TERRAIN_CHUNK_MESH) {
        let Some(o) = at.get(&r.name) else { continue }; let s = ground::tile_size(&r.name).unwrap();
        if o[0] + s / 2.0 < b[0] || o[0] - s / 2.0 > b[2] || o[1] + s / 2.0 < b[1] || o[1] - s / 2.0 > b[3] { continue; }
        let Ok((pos, _)) = terrain::tile(&r.body) else { println!("{} unreadable", r.name); continue };
        if std::env::var("LIST").is_ok() { let zs: Vec<f32> = pos.iter().map(|q| o[2] + q[2]).collect(); println!("{} at {:?} size {s}: {} points, z {:.1}..{:.1}", r.name, o, pos.len(), zs.iter().cloned().fold(f32::MAX, f32::min), zs.iter().cloned().fold(f32::MIN, f32::max)); }
        seen += 1; let mut worst = (0.0f32, [0.0f32; 3]);
        for q in &pos { let w = [o[0] + q[0], o[1] + q[1], o[2] + q[2]]; if let Some(h) = g.height(w[0], w[1]) { let d = (h - w[2]).abs(); if d > worst.0 { worst = (d, w); } } }
        if worst.0 > 3.0 { bad += 1; println!("{} at {:?} size {s}: corner {:?} is {:.1} m off the ground", r.name, o, worst.1, worst.0); }
    }
    println!("{seen} tiles in the box, {bad} with corners off the ground");
}
