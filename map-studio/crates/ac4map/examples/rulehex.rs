//! Hex of the TagRules record named NAME in a forge's world/TagRules entries. args: forge NAME [from] [len]
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]);
    let from: usize = a.get(3).map(|s| usize::from_str_radix(s, 16).unwrap()).unwrap_or(0); let len: usize = a.get(4).map(|s| usize::from_str_radix(s, 16).unwrap()).unwrap_or(0x800);
    for e in query::load_entries(&f).unwrap().entries.iter() { if e.info.type_hash != 0xFBB6_3E47 && e.info.type_hash != 0x0207_1BC3 { continue }
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        if let Some(r) = d.records.iter().find(|r| r.name == a[2]) { println!("{} {:#x} len {:#x} in {}", r.name, r.id, r.body.len(), e.info.name); let b = &r.body[from.min(r.body.len())..(from + len).min(r.body.len())];
            for (i, c) in b.chunks(32).enumerate() { println!("{:06x} {}", from + i * 32, c.iter().map(|x| format!("{x:02x}")).collect::<Vec<_>>().join("")); } return; } } }
