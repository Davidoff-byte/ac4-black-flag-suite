//! Records inside a mod forge's files that keep an id of the game. args: mod forge, game dir
use ac4map::{datafile::Datafile, query};
use std::collections::{BTreeMap, BTreeSet};
fn main() { let a: Vec<String> = std::env::args().collect(); let m = std::path::Path::new(&a[1]); let mut mine: BTreeMap<u64, (String, u32, u64, Vec<u8>, bool)> = BTreeMap::new();
    for e in query::load_entries(m).unwrap().entries { let raw = query::read_entry_bytes(m, e.offset, e.size_on_disk as u32).unwrap(); let Ok(d) = Datafile::parse(&raw) else { continue };
        for (n, r) in d.records.iter().enumerate() { if !(0x2A..=0x2D).contains(&(r.id >> 32)) && r.id > 0xFFFF_FFFF { mine.insert(r.id, (r.name.clone(), r.class, e.file_id, r.body.clone(), n == 0)); } } }
    println!("{} records with game ids", mine.len()); let mut seen = BTreeSet::new(); let mut k: BTreeMap<(u32, bool), (usize, String)> = BTreeMap::new();
    for f in std::fs::read_dir(&a[2]).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "forge")) { let fname = f.file_name().unwrap().to_string_lossy().to_string();
        for e in query::load_entries(&f).unwrap().entries { let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
            for (n, r) in d.records.iter().enumerate() { let Some(x) = mine.get(&r.id) else { continue }; if x.3 == r.body || !seen.insert((r.id, fname.clone())) { continue }
                let c = k.entry((x.1, x.4)).or_insert((0, String::new())); c.0 += 1; if c.0 <= 6 { c.1 += &format!("\n    {:#x} {} in mine {:#x} ({} B) differs in {fname} {} record {n} ({} B)", r.id, x.0, x.2, x.3.len(), e.info.name, r.body.len()); } } } }
    for ((c, first), v) in k { println!("class {c:08X} main record {first}: {} differing{}", v.0, v.1); } }
