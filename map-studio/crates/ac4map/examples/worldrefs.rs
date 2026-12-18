//! Which records of which forge name the world records (and who names those). args: dir
use ac4map::{datafile::Datafile, query};
fn main() {
    let dir = std::env::args().nth(1).unwrap();
    let mut fs: Vec<_> = std::fs::read_dir(dir).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "forge")).collect();
    fs.sort();
    let mut worlds = vec![];
    for f in &fs { for e in query::load_entries(f).unwrap().entries { if e.info.type_hash == 0xFBB6_3E47 { println!("WORLD {} {:#x} {}", f.file_name().unwrap().to_string_lossy(), e.file_id, e.info.name); worlds.push((e.file_id, e.info.name.clone())); } } }
    let ids: std::collections::HashMap<u64, &str> = worlds.iter().map(|w| (w.0, w.1.as_str())).collect();
    for f in &fs {
        let n = f.file_name().unwrap().to_string_lossy().to_string();
        for e in query::load_entries(f).unwrap().entries {
            if e.info.type_hash == 0xFBB6_3E47 { continue; }
            let Ok(raw) = query::read_entry_bytes(f, e.offset, e.size_on_disk as u32) else { continue };
            let Ok(d) = Datafile::parse(&raw) else { continue };
            for r in &d.records {
                let mut hit: Vec<String> = vec![];
                for o in 0..r.body.len().saturating_sub(7) { if let Some(w) = ids.get(&u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap())) { hit.push(format!("{w}@{o:#x}")); } }
                if !hit.is_empty() { println!("{n} | {} {:#x} | {:08X} {} {:#x} {} B: {}", e.info.name, e.file_id, r.class, r.name, r.id, r.body.len(), hit.iter().take(30).cloned().collect::<Vec<_>>().join(",")); }
            }
        }
    }
}
