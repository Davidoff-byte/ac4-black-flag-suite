//! BuildTags (and names) a record holds. args: forge typehex idhex
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let t = u32::from_str_radix(&a[2], 16).unwrap(); let id = u64::from_str_radix(&a[3], 16).unwrap();
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| e.info.type_hash == t) { let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        if let Some(r) = d.records.iter().find(|r| r.id == id) { let b = &r.body; let k = 0xB332_698Eu32.to_le_bytes();
            let tags: Vec<String> = (0..b.len().saturating_sub(7)).filter(|&o| b[o..o+4] == k).map(|o| format!("{:08X}", u32::from_le_bytes(b[o+4..o+8].try_into().unwrap()))).collect();
            let mut strs = vec![]; let mut s = String::new(); for &c in b.iter() { if (32..127).contains(&c) { s.push(c as char) } else { if s.len() >= 5 { strs.push(s.clone()) } s.clear() } }
            println!("{} '{}' in {}: tags {:?} strings {:?}", format!("{:#x}", r.id), r.name, e.info.name, tags, strs); return; } } }
