//! Collision materials (class 0x74F7311D, "ACGA_*"): id, name, body size, first datafile seen in. args: forge
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let mut seen: BTreeMap<u64, (String, usize, String, usize)> = BTreeMap::new();
    for e in &query::load_entries(&f).unwrap().entries {
        let Ok(b) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&b) else { continue };
        for r in d.records.iter().filter(|r| r.class == 0x74F7_311D) {
            seen.entry(r.id).or_insert((r.name.clone(), r.body.len(), e.info.name.clone(), 0)).3 += 1;
        }
    }
    for (id, (n, sz, file, c)) in seen { println!("{id:X} {n} body {sz} in {c} files, e.g. {file}"); }
}
