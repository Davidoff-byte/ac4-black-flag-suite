//! Dump a datafile's forge info record, prefetch block, and per-record table extras.
use ac4map::{datafile::Datafile, query};
use std::path::Path;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let e = es.iter().find(|e| e.info.name == a[2]).unwrap();
    println!("{:?}", e);
    let d = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    println!("prefetch {} bytes: {:02x?}", d.prefetch.len(), &d.prefetch[..d.prefetch.len().min(400)]);
    for (i, r) in d.records.iter().enumerate() {
        println!("{i} {:#x} class {:#010x} {} name_raw {:#x} body {} prefix {:02x?} extra {:?}", r.id, r.class, r.name, r.name_len_raw, r.body.len(), &r.prefix[..r.prefix.len().min(60)], r.table_extra);
    }
}
