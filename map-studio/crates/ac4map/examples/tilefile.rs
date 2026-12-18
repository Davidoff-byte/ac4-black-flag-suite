//! The datafile that holds a ground tile: its records, and who mentions the file. args: forge tile-entity-name
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap();
    let files: Vec<(&ac4map::layout::EntryRecord, Datafile)> = l.entries.iter().filter(|e| e.info.name.starts_with("Cell") || e.info.name.contains("_Terrain_") || e.info.name.contains("Coz")).filter_map(|e| Some((e, Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).ok()?).ok()?))).collect();
    let Some((e, d)) = files.iter().find(|(_, d)| d.records.iter().any(|r| r.name == a[2])) else { println!("not found"); return };
    println!("file {} id {:X} type {:08X}, {} prefetch bytes", e.info.name, e.file_id, e.info.type_hash, d.prefetch.len());
    for r in &d.records { println!("  {:X} {:08X} {:>6} {}", r.id, r.class, r.body.len(), r.name); }
    for (e2, d2) in &files { for r in &d2.records { if r.body.windows(8).any(|w| u64::from_le_bytes(w.try_into().unwrap()) == e.file_id) { println!("mentioned by {} / {} {:08X}", e2.info.name, r.name, r.class); } } if d2.prefetch.windows(8).any(|w| u64::from_le_bytes(w.try_into().unwrap()) == e.file_id) { println!("in prefetch of {}", e2.info.name); } }
}
