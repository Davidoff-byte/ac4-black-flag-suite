//! Which 32 m ground tiles a map has, as a picture in text (# = tile). args: forge
use ac4map::{datafile::Datafile, ground, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap();
    let files: Vec<Datafile> = l.entries.iter().filter(|e| e.info.name.starts_with("Cell") || e.info.name.contains("_Terrain_")).filter_map(|e| Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).ok()?).ok()).collect();
    let mut set = std::collections::BTreeMap::new();
    for (fi, f) in files.iter().enumerate() { for r in f.records.iter().filter(|r| r.class == ac4map::entity::ENTITY_CLASS) { if let Some(s) = ground::tile_size(&r.name) { if let Ok(q) = ground::position(&r.body) { set.entry(s as i32).or_insert_with(std::collections::BTreeSet::new).insert(((q[0] / s).floor() as i32, (q[1] / s).floor() as i32)); if s == 32.0 && set[&32].len() < 3 { println!("tile {} in file #{fi} {} records", r.name, f.records.len()); } } } } }
    for (s, t) in &set { println!("size {s}: {} tiles", t.len()); if *s == 32 { for y in (-12..12).rev() { let row: String = (-8..12).map(|x| if t.contains(&(x, y)) { '#' } else { '.' }).collect(); println!("{:5} {row}", y * 32); } } } }
