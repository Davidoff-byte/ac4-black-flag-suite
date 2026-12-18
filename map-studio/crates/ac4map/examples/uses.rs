//! Records that hold an object of a class. args: game dir, class hex, [forge filter]
use ac4map::{datafile::Datafile, query}; use std::collections::BTreeMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let c = u32::from_str_radix(&a[2], 16).unwrap().to_le_bytes(); let mut n: BTreeMap<(String, u32), Vec<String>> = BTreeMap::new();
    for f in std::fs::read_dir(&a[1]).unwrap().flatten().map(|f| f.path()).filter(|p| { let s = p.file_name().unwrap().to_string_lossy().to_string(); s.ends_with(".forge") && !s.starts_with('_') && a.get(3).is_none_or(|x| s.contains(x.as_str())) }) { let fname = f.file_name().unwrap().to_string_lossy().replace("DataPC_", "").replace(".forge", "");
        for e in query::load_entries(&f).unwrap().entries { let Ok(b) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
            for r in d.records.iter().filter(|r| r.class != 0xA2B7E917 && r.class != 0x415D9568) { let k = r.body.windows(4).filter(|w| *w == c).count(); if k > 0 || r.class == u32::from_le_bytes(c) { n.entry((fname.clone(), r.class)).or_default().push(format!("{} {:#x} [{}] {} B x{k}", r.name, r.id, e.info.name, r.body.len())); } } } }
    for ((f, c), v) in n { println!("{f} {c:08X}: {}", v.len()); for x in v.iter().take(12) { println!("    {x}"); } } }
