//! For materials whose layer uses a diffuse id: is the layer's set (8 bytes before) a record in the same file? args: forge diffuse-id
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let want = u64::from_str_radix(&a[2], 16).unwrap(); let es = query::load_entries(&f).unwrap().entries;
    let l = [0x202usize, 0x243, 0x298, 0x2D9]; let (mut local, mut not) = (0, 0);
    for e in &es { let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in d.records.iter().filter(|r| r.class == 0x85C8_17C3 && r.body.len() == 1061) { for &o in &l { let id = |o: usize| u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap()); if id(o) != want { continue; }
            let set = id(o - 10); if d.records.iter().any(|x| x.id == set && x.class == 0xD70E6670) { local += 1; } else { not += 1; if not < 4 { println!("not local: material {:#x} in {} set {set:#x}", r.id, e.info.name); } } } } }
    println!("local {local} not {not}"); }
