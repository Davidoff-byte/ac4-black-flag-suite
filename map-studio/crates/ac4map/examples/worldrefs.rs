//! Which settings-file Retagger records (by id) a world's records name. args: forge
use ac4map::{datafile::Datafile, quest, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]);
    let boot = Datafile::parse(&quest::read(&f.with_file_name("DataPC.forge"), 0x800).unwrap().1).unwrap();
    let rules: Vec<(u64, String)> = boot.records.iter().filter(|r| r.class == 0x0207_1BC3).map(|r| (r.id, r.name.clone())).collect();
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xFBB6_3E47) { let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in &d.records { for (id, n) in &rules { if r.body.windows(8).any(|w| w == id.to_le_bytes()) { println!("{} / {:08X} '{}' -> {:#x} {}", e.info.name, r.class, r.name, id, n); } } } } }
