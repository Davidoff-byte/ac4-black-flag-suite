//! Hex of entity records by name (first file that has them). args: forge name...
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap();
    let mut left: Vec<String> = a[2..].to_vec();
    for e in l.entries.iter().filter(|e| e.info.name.starts_with("Cell") || e.info.name.starts_with("COZ_Terrain")) {
        let Ok(b) = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
        for r in &d.records { if let Some(i) = left.iter().position(|n| *n == r.name) { left.remove(i);
            println!("== {} in {} class {:08X} {} bytes", r.name, e.info.name, r.class, r.body.len());
            for (k, c) in r.body.chunks(32).enumerate() { if k * 32 >= 0x100 && r.class != 0x0984415E { break; } println!("{:04x}: {}", k * 32, c.iter().map(|b| format!("{b:02x}")).collect::<Vec<_>>().join(" ")); } } }
        if left.is_empty() { break; } } }
