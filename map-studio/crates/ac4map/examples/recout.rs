//! Write one record's body (and list its datafile's records). args: forge, entry id, record id, out
use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect(); let h = |s: &str| u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap();
    let f = std::path::PathBuf::from(&a[0]); let es = query::load_entries(&f).unwrap().entries; let e = es.iter().find(|e| e.file_id == h(&a[1])).unwrap();
    let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    if a.len() > 3 { std::fs::write(&a[3], &d.find(h(&a[2])).unwrap().body).unwrap(); } else { for r in &d.records { println!("{:08X} {} {:#x} {} B", r.class, r.name, r.id, r.body.len()); } }
}
