//! Which entry holds a record of a given id, and its class/size; also entries of that file id. args: forge id
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let id = u64::from_str_radix(a[2].trim_start_matches("0x"), 16).unwrap();
    let es = query::load_entries(&f).unwrap().entries;
    if let Some(e) = es.iter().find(|e| e.file_id == id) { println!("file {} {:08X}", e.info.name, e.info.type_hash); }
    for e in &es { let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in d.records.iter().filter(|r| r.id == id) { println!("record in {} class {:08X} len {} body {}", e.info.name, r.class, r.body.len(), r.body.iter().take(48).map(|x| format!("{x:02x}")).collect::<String>()); return; } }
    println!("none"); }
