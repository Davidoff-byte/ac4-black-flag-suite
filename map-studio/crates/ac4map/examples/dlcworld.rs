//! What the Freedom Cry pack and boot records say about its worlds. args: game dir
use ac4map::{datafile::Datafile, query};
fn main() {
    let g = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let mut worlds = vec![];
    for dir in [g.clone(), g.join("dlc_10")] { for f in std::fs::read_dir(&dir).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "forge")) {
        for e in query::load_entries(&f).unwrap().entries { if e.info.type_hash == 0xFBB6_3E47 { println!("WORLD {} {:#x} {} {} B", f.display(), e.file_id, e.info.name, e.size_on_disk); worlds.push((e.file_id, e.info.name.clone())); } } } }
    for f in std::fs::read_dir(g.join("dlc_10")).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "forge")) {
        for e in query::load_entries(&f).unwrap().entries {
            if e.info.type_hash == 0xAC2B_BF68 || e.info.type_hash == 0xFBB6_3E47 { continue; }
            let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue };
            if e.file_id == 16 || e.file_id == 0xE_A8B7_68F5 { std::fs::write(format!("work/q/dlc-{:x}.bin", e.file_id), &raw).unwrap(); }
            let Ok(d) = Datafile::parse(&raw) else { continue };
            for r in &d.records {
                if r.class == 0x66733E6D { continue }
                let hit: Vec<String> = (0..r.body.len().saturating_sub(7)).filter_map(|o| { let v = u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap()); worlds.iter().find(|w| w.0 == v).map(|w| format!("{}@{o:#x}", w.1)) }).collect();
                if !hit.is_empty() || e.file_id == 0xE_A8B7_68F5 { println!("{} | {} {:#x} | {:08X} {} {:#x} {} B: {}", f.file_name().unwrap().to_string_lossy(), e.info.name, e.file_id, r.class, r.name, r.id, r.body.len(), hit.iter().take(12).cloned().collect::<Vec<_>>().join(",")); }
                if e.file_id == 0xE_A8B7_68F5 { std::fs::write("work/q/pack-body.bin", &r.body).unwrap(); }
            }
        }
    }
}
