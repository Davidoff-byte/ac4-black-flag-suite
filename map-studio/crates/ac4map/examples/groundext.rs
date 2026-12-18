//! Where a map's hilly ground is and where its ground tiles stand (the land a brush can shape and show). args: forge
use ac4map::{datafile::Datafile, ground, query};
fn main() {
    let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap();
    let files: Vec<Datafile> = l.entries.iter().filter(|e| e.info.name.starts_with("Cell") || e.info.name.contains("_Terrain_")).filter_map(|e| Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).ok()?).ok()).collect();
    let solid: Vec<_> = files.iter().flat_map(|f| &f.records).filter(|r| ground::is_solid(r)).collect();
    println!("solid ground records: {}", solid.len());
    if let Some(r) = solid.first() { let g = ground::Ground::read(&r.body).unwrap();
    let (xs, ys): (Vec<i32>, Vec<i32>) = g.squares.keys().map(|s| (s.0, s.1)).unzip();
    println!("squares {} x {}..{} y {}..{} (m: x {}..{} y {}..{})", g.squares.len(), xs.iter().min().unwrap(), xs.iter().max().unwrap(), ys.iter().min().unwrap(), ys.iter().max().unwrap(),
        2 * xs.iter().min().unwrap(), 2 * xs.iter().max().unwrap(), 2 * ys.iter().min().unwrap(), 2 * ys.iter().max().unwrap()); }
    let mut sizes = std::collections::BTreeMap::new();
    let (mut x0, mut x1, mut y0, mut y1) = (f32::MAX, f32::MIN, f32::MAX, f32::MIN);
    for r in files.iter().flat_map(|f| &f.records).filter(|r| ground::tile_size(&r.name).is_some() && r.class == ac4map::entity::ENTITY_CLASS) {
        let s = ground::tile_size(&r.name).unwrap(); *sizes.entry(s as i32).or_insert(0) += 1;
        if let Ok(q) = ground::position(&r.body) { x0 = x0.min(q[0] - s / 2.0); x1 = x1.max(q[0] + s / 2.0); y0 = y0.min(q[1] - s / 2.0); y1 = y1.max(q[1] + s / 2.0); }
    }
    println!("tiles {sizes:?} cover x {x0}..{x1} y {y0}..{y1}");
}
