//! Companion files of texture entries by id. args: forge id...
use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]);
    let es = query::load_entries(&f).unwrap().entries;
    for s in &a[2..] { let id = u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap();
        let e = es.iter().find(|e| e.file_id == id).unwrap();
        let raw = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap(); let d = Datafile::parse(&raw).unwrap();
        println!("{} {:08X} size {} records {}", e.info.name, e.info.type_hash, raw.len(), d.records.len());
        for (c, fl) in ac4map::modmap::companion_flags(&d.prefetch).unwrap() { let n = es.iter().find(|e| e.file_id == c).map(|e| format!("{} {:08X}", e.info.name, e.info.type_hash)).unwrap_or("?".into()); println!("   dep {c:#x} flag {fl} {n}"); } }
}
