//! What one ground tile is made of: the forge files named _Terrain_, their records, and which ids a tile entity names.
use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap();
    let mut kinds = std::collections::BTreeMap::new();
    for e in l.entries.iter().filter(|e| e.info.name.contains("_Terrain_")) { *kinds.entry(format!("{:08X} {}", e.info.type_hash, e.info.name.split("_Chunk").next().unwrap_or(""))).or_insert(0) += 1; }
    for (k, n) in &kinds { println!("{n:5} {k}"); }
    for e in l.entries.iter().filter(|e| e.info.name.contains("_Terrain_")).take(3) {
        let d = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        println!("== {} ({:08X}) {} records", e.info.name, e.info.type_hash, d.records.len());
        for r in d.records.iter().take(12) { println!("   {:X} class {:08X} {} bytes {}", r.id, r.class, r.body.len(), r.name); }
    }
    // the cell that holds tile entities
    for e in l.entries.iter().filter(|e| e.info.name.starts_with("Cell")) {
        let d = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        let n = d.records.iter().filter(|r| r.name.contains("_Terrain_")).count();
        if n > 0 { println!("{} has {n} terrain records, e.g. {}", e.info.name, d.records.iter().find(|r| r.name.contains("_Terrain_")).unwrap().name); }
    }
}
