//! Records of the game's settings file (DataPC.forge file 0x800) that hold any of the given tags, or whose name has PART. args: forge taghex,... [PART]
use ac4map::{datafile::Datafile, quest};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]);
    let tags: Vec<u32> = a[2].split(',').map(|s| u32::from_str_radix(s, 16).unwrap()).collect();
    let d = Datafile::parse(&quest::read(&f, 0x800).unwrap().1).unwrap(); println!("{} records", d.records.len());
    for r in &d.records { let hits: Vec<String> = tags.iter().filter(|t| r.body.windows(4).any(|w| w == t.to_le_bytes())).map(|t| format!("{t:08X}")).collect();
        if !hits.is_empty() || a.get(3).map_or(false, |p| r.name.contains(p.as_str())) { println!("{:#x} {:08X} '{}' {} B {:?}", r.id, r.class, r.name, r.body.len(), hits); } } }
