//! Records of a class in entries of a type: name, length, the file/record ids they name, and tags. args: forge typehex classhex [max]
use ac4map::{datafile::Datafile, query};
use std::collections::HashMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let t = u32::from_str_radix(&a[2], 16).unwrap(); let c = u32::from_str_radix(&a[3], 16).unwrap(); let max: usize = a.get(4).map(|s| s.parse().unwrap()).unwrap_or(3);
    let es = query::load_entries(&f).unwrap().entries; let names: HashMap<u64, String> = es.iter().map(|e| (e.file_id, format!("{} [{:08X}]", e.info.name, e.info.type_hash))).collect();
    let mut n = 0;
    for e in es.iter().filter(|e| e.info.type_hash == t) { let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        let recs: HashMap<u64, (u32, String)> = d.records.iter().map(|r| (r.id, (r.class, r.name.clone()))).collect();
        for r in d.records.iter().filter(|r| r.class == c) { n += 1; if n > max { return; }
            println!("== {} '{}' {:#x} len {} in {}", n, r.name, r.id, r.body.len(), e.info.name);
            let b = &r.body; let mut o = 9; let mut shown = 0; while o + 8 <= b.len() && shown < 60 { let v = u64::from_le_bytes(b[o..o+8].try_into().unwrap());
                if v > 0xFFFF_FFFF && v < 0x1_0000_0000_00 { if let Some(nm) = names.get(&v) { println!("  @{o:#x} file {v:#x} {nm}"); o += 8; shown += 1; continue; } if let Some((cc, nm)) = recs.get(&v) { println!("  @{o:#x} rec {v:#x} class {cc:08X} '{nm}'"); o += 8; shown += 1; continue; } }
                o += 1; } } } }
