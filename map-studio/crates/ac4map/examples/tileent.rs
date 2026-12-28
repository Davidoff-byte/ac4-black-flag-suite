//! One ground tile: its entity (where, what ids it names) and the mesh record of the same name. args: forge chunk-name
use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap();
    let mut ids = std::collections::HashMap::new();
    let files: Vec<(String, Datafile)> = l.entries.iter().filter(|e| e.info.name.starts_with("Cell") || e.info.name.starts_with("COZ_Terrain")).filter_map(|e| Some((e.info.name.clone(), Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).ok()?).ok()?))).collect();
    for (f, d) in &files { for r in &d.records { ids.insert(r.id, (f.clone(), r.name.clone(), r.class)); } }
    for (f, d) in &files { for r in d.records.iter().filter(|r| r.name == a[2]) {
        println!("{f}: id {:X} class {:08X} {} bytes", r.id, r.class, r.body.len());
        // every 8-byte value that is the id of a known record
        for o in 0..r.body.len().saturating_sub(8) { let v = u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap()); if v > 0xFFFFFF { if let Some(x) = ids.get(&v) { println!("   +{o:#x} -> {v:X} {:?}", x); } } }
    } }
    println!("{} files", files.len());
}
