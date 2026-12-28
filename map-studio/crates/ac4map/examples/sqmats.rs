//! Near tiles by 64 m square: the material each names (does a square share one?). args: forge
use ac4map::{datafile::Datafile, ground, query, terrain};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]); let l = query::load_entries(p).unwrap();
    let files: Vec<Datafile> = l.entries.iter().filter(|e| e.info.name.starts_with("Cell") || e.info.name.contains("_Terrain_")).filter_map(|e| Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).ok()?).ok()).collect();
    let mut at = std::collections::HashMap::new();
    for r in files.iter().flat_map(|f| &f.records).filter(|r| r.class == ac4map::entity::ENTITY_CLASS && ground::tile_size(&r.name) == Some(32.0)) { if let Ok(q) = ground::position(&r.body) { at.insert(r.name.clone(), q); } }
    let mut sq: std::collections::BTreeMap<(i32, i32), std::collections::BTreeMap<u64, Vec<String>>> = Default::default();
    let mut seen = std::collections::HashSet::new();
    for r in files.iter().flat_map(|f| &f.records).filter(|r| r.class == terrain::TERRAIN_CHUNK_MESH && ground::tile_size(&r.name) == Some(32.0)) {
        if !seen.insert(r.name.clone()) { continue } let Some(q) = at.get(&r.name) else { continue };
        let m = u64::from_le_bytes(r.body[r.body.len() - (122 - 0x1F)..][..8].try_into().unwrap());
        sq.entry(((q[0] / 64.0).floor() as i32, (q[1] / 64.0).floor() as i32)).or_default().entry(m).or_default().push(format!("{}@{},{}", r.name.rsplit('_').next().unwrap(), q[0], q[1])); }
    let multi = sq.values().filter(|m| m.len() > 1).count();
    for (k, m) in &sq { println!("{k:?}: {}", m.iter().map(|(id, v)| format!("{id:X} [{}]", v.join(" "))).collect::<Vec<_>>().join(" | ")); }
    println!("{} squares, {multi} with more than one material", sq.len()); }
