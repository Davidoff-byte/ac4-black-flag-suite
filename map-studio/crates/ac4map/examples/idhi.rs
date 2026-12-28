//! Upper halves of every object id in a game folder's forges. args: game dir
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() { let mut c: BTreeMap<u32, (usize, String)> = BTreeMap::new(); let (mut bad, mut ok) = (0, 0);
    for f in std::fs::read_dir(std::env::args().nth(1).unwrap()).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "forge")) {
        let Ok(l) = query::load_entries(&f) else { println!("unread {}", f.display()); continue };
        for e in &l.entries { let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { bad += 1; continue }; let Ok(d) = Datafile::parse(&raw) else { bad += 1; continue }; ok += 1;
            for r in &d.records { let x = c.entry((r.id >> 32) as u32).or_insert((0, String::new())); x.0 += 1; if x.1.is_empty() { x.1 = format!("{} {} in {}", r.name, e.info.name, f.file_name().unwrap().to_string_lossy()); } } } }
    println!("files {ok}, not parsed {bad}"); for (k, v) in c { println!("{k:#x} {} {}", v.0, v.1); } }
