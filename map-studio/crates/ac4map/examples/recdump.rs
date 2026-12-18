//! Hex of part of one record. args: forge file-name record-name from len [out.bin]
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap(); let e = l.entries.iter().find(|e| e.info.name == a[2]).expect("no file");
    let d = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    let r = d.records.iter().find(|r| r.name == a[3]).expect("no record"); let from = usize::from_str_radix(a[4].trim_start_matches("0x"), 16).unwrap(); let len: usize = a[5].parse().unwrap();
    println!("{} {:X} class {:08X} {} bytes", r.name, r.id, r.class, r.body.len());
    if let Some(f) = a.get(6) { std::fs::write(f, &r.body).unwrap(); }
    for (k, c) in r.body[from..(from + len).min(r.body.len())].chunks(32).enumerate() { println!("{:05x}: {}", from + k * 32, c.iter().map(|b| format!("{b:02x}")).collect::<Vec<_>>().join(" ")); } }
