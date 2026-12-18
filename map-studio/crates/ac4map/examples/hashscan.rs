//! Known names (AC4Tweaker dictionary) in the records of one forge file, filtered by a word. args: forge file-name word
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap(); let e = l.entries.iter().find(|e| e.info.name == a[2]).expect("no file");
    let d = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    let dict = ac4map::hashes::Dictionary::load(std::path::Path::new(r"D:\AC4-RE\ac4tweaker\hashes\Hashes.hl")).unwrap();
    let w = a[3].to_lowercase();
    for r in &d.records { let mut seen = std::collections::BTreeSet::new();
        for o in 0..r.body.len().saturating_sub(3) { let h = u32::from_le_bytes(r.body[o..o + 4].try_into().unwrap()); if h > 0xFFFFF { if let Some(n) = dict.lookup(h) { if n.to_lowercase().contains(&w) && seen.insert(n.to_string()) { println!("{} ({:08X}, {} bytes) +{o:#x} {n}", r.name, r.class, r.body.len()); } } } } } }
