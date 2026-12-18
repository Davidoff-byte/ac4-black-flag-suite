//! A forge file's records and the files it lists. args: forge file-name...
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap();
    let names: std::collections::HashMap<u64, String> = l.entries.iter().map(|e| (e.file_id, format!("{} ({:08X})", e.info.name, e.info.type_hash))).collect();
    for n in &a[2..] { let Some(e) = l.entries.iter().find(|e| e.info.name == *n) else { println!("{n}: none"); continue };
        let d = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        println!("== {n} id {:X}", e.file_id);
        for r in &d.records { println!("  rec {:X} {:08X} {:>7} {}", r.id, r.class, r.body.len(), r.name); }
        for (id, f) in ac4map::modmap::companion_flags(&d.prefetch).unwrap() { println!("  file {id:X} flag {f} {}", names.get(&id).cloned().unwrap_or_default()); } } }
