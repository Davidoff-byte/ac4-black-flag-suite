//! What a built map holds under ids of the game's own (not renamed), by class: files and records. args: mod forge
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let mut files: BTreeMap<u32, Vec<String>> = BTreeMap::new();
    let mut recs: BTreeMap<u32, (usize, BTreeMap<String, u64>)> = BTreeMap::new();
    for e in query::load_entries(&f).unwrap().entries {
        if !(0x2A..=0x2F).contains(&(e.file_id >> 32)) { files.entry(e.info.type_hash).or_default().push(format!("{}:{:x}", e.info.name, e.file_id)); }
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.id > u32::MAX as u64 && !(0x2A..=0x2F).contains(&(r.id >> 32))) {
            let x = recs.entry(r.class).or_default();
            x.0 += 1;
            x.1.insert(r.name.clone(), r.id);
        }
    }
    for (c, v) in files { println!("files {c:08x}: {} {:?}", v.len(), &v[..v.len().min(3)]); }
    for (c, (n, v)) in recs { println!("records {c:08x} {}: {n}, {} names {:?}", "", v.len(), v.iter().take(4).collect::<Vec<_>>()); }
}
