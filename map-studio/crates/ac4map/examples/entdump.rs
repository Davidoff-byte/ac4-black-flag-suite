//! An entity record of a cell file and the ids it names (files of the forge / records of the same file). args: forge cellname id
use ac4map::{datafile::Datafile, query};
use std::collections::HashMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let id = u64::from_str_radix(&a[3], 16).unwrap();
    let es = query::load_entries(&f).unwrap().entries; let names: HashMap<u64, String> = es.iter().map(|e| (e.file_id, format!("{} [{:08X}]", e.info.name, e.info.type_hash))).collect();
    let e = es.iter().find(|e| e.info.name == a[2]).unwrap(); let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    let recs: HashMap<u64, (u32, String)> = d.records.iter().map(|r| (r.id, (r.class, r.name.clone()))).collect();
    let r = d.records.iter().find(|r| r.id == id).unwrap(); println!("record {:#x} class {:08X} name '{}' len {}", r.id, r.class, r.name, r.body.len());
    let b = &r.body; let mut o = 0; while o + 8 <= b.len() { let v = u64::from_le_bytes(b[o..o+8].try_into().unwrap());
        if v > 0xFFFF_FFFF && v < 0x1_0000_0000_00 { if let Some(n) = names.get(&v) { println!("  @{o:#x} file {v:#x} {n}"); o += 8; continue; } if let Some((c, n)) = recs.get(&v) { println!("  @{o:#x} rec {v:#x} class {c:08X} '{n}'"); o += 8; continue; } }
        o += 1; }
    // classes of 4-byte hashes that look like class ids
    let mut cl = std::collections::BTreeMap::new(); for o in 0..b.len().saturating_sub(3) { let v = u32::from_le_bytes(b[o..o+4].try_into().unwrap()); if b.get(o.wrapping_sub(1)) == Some(&0) || o == 0 { *cl.entry(v).or_insert(0) += 1; } }
    let _ = cl; }
