//! First bytes of texture records by id, and which entries list an id as companion. args: forge id...
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let es = query::load_entries(&f).unwrap().entries;
    for s in &a[2..] { let id = u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap();
        if let Some(e) = es.iter().find(|e| e.file_id == id) { let raw = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap(); let d = Datafile::parse(&raw).unwrap(); let r = &d.records[0];
            println!("{} rec id {:#x} class {:08X} body[0..24] {}", e.info.name, r.id, r.class, r.body[..24].iter().map(|x| format!("{x:02x}")).collect::<String>()); }
        let mut n = 0; for e in &es { if e.info.type_hash == 0xA2B7E917 { continue; } let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
            if let Some(c) = ac4map::modmap::companion_flags(&d.prefetch).unwrap().iter().find(|c| c.0 == id) { n += 1; if n < 3 { println!("   listed by {} flag {}", e.info.name, c.1); } } }
        println!("   {id:#x}: listed by {n}"); } }
