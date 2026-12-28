//! Hex of a record (by id) inside a forge entry of a type. args: forge typehex idhex [from] [len]
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let t = u32::from_str_radix(&a[2], 16).unwrap(); let id = u64::from_str_radix(&a[3], 16).unwrap();
    let from: usize = a.get(4).map(|s| usize::from_str_radix(s, 16).unwrap()).unwrap_or(0); let len: usize = a.get(5).map(|s| usize::from_str_radix(s, 16).unwrap()).unwrap_or(0x200);
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| e.info.type_hash == t) { let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        if let Some(r) = d.records.iter().find(|r| r.id == id) { println!("{} len {:#x} class {:08X}", r.name, r.body.len(), r.class); let b = &r.body[from.min(r.body.len())..(from + len).min(r.body.len())];
            for (i, c) in b.chunks(32).enumerate() { println!("{:06x} {}  {}", from + i * 32, c.iter().map(|x| format!("{x:02x}")).collect::<Vec<_>>().join(""), c.iter().map(|&x| if (32..127).contains(&x) { x as char } else { '.' }).collect::<String>()); } return; } } }
