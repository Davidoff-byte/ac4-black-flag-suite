//! Records whose name or id matches. args: forge text...
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]);
    for e in query::load_entries(f).unwrap().entries.iter() { let Ok(b) = query::read_entry_bytes(f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
        for r in &d.records { if a[2..].iter().any(|w| r.name.contains(w.as_str()) || format!("{:x}", r.id) == *w) { println!("{:x} {:08X} {} {} B in {} {:x}", r.id, r.class, r.name, r.body.len(), e.info.name, e.file_id); } } } }
