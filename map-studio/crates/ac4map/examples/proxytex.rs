//! The ProxyTextures record (class 8DEEB8AD) of a forge: header, stride and the entries around given ids. args: forge [id]
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let es = query::load_entries(&f).unwrap().entries;
    let names: BTreeMap<u64, String> = es.iter().map(|e| (e.file_id, e.info.name.clone())).collect();
    for e in &es { let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in d.records.iter().filter(|r| r.class == 0x8DEE_B8AD) { let b = &r.body;
            println!("{} rec {:#x} len {}", e.info.name, r.id, b.len());
            println!("head {}", b[..64].iter().map(|x| format!("{x:02x}")).collect::<String>());
            let pos: Vec<usize> = (0..b.len()-7).filter(|&o| { let v = u64::from_le_bytes(b[o..o+8].try_into().unwrap()); v > 0xFFFF_FFFF && v < 0x100_0000_0000 && names.contains_key(&v) }).collect();
            println!("{} known ids; first offsets {:?}", pos.len(), &pos[..pos.len().min(12)]);
            for &o in pos.iter().take(8) { let v = u64::from_le_bytes(b[o..o+8].try_into().unwrap()); println!("  @{o:#x} {v:#x} {} | {}", names[&v], b[o.saturating_sub(8)..(o+24).min(b.len())].iter().map(|x| format!("{x:02x}")).collect::<String>()); }
            if let Some(s) = a.get(2) { let id = u64::from_str_radix(s, 16).unwrap().to_le_bytes(); for o in (0..b.len()-7).filter(|&o| b[o..o+8] == id) { println!("  want @{o:#x} | {}", b[o.saturating_sub(16)..(o+32).min(b.len())].iter().map(|x| format!("{x:02x}")).collect::<String>()); } }
            return; } } }
