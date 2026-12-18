//! Which Domino scripts placed objects run: script id, how many objects, their names, whether a copy could stand alone.
//! args: forge
use ac4map::{datafile::Datafile, hashes::crc32, modmap::{copy_problem, GRID_CELL_DATA_BLOCK}, query};
use std::collections::{BTreeMap, BTreeSet, HashSet};
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let es = query::load_entries(&f).unwrap().entries;
    let names: BTreeMap<u64, String> = es.iter().map(|e| (e.file_id, e.info.name.clone())).collect();
    let h = crc32("AIScriptInstance").to_le_bytes();
    let mut m: BTreeMap<u64, (usize, usize, BTreeSet<String>)> = BTreeMap::new(); let mut seen = HashSet::new();
    for e in es.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK) {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.class == ac4map::entity::ENTITY_CLASS && seen.insert(r.id)) {
            for o in (0..r.body.len().saturating_sub(16)).filter(|&o| r.body[o..o + 4] == h) {
                // after the hash: u8 0, u8 1, {u8, u64} script reference
                let id = u64::from_le_bytes(r.body[o + 7..o + 15].try_into().unwrap());
                let x = m.entry(id).or_default(); x.0 += 1;
                if copy_problem(&d, r).0.is_none() { x.1 += 1 }
                x.2.insert(r.name.trim_end_matches(|c: char| c.is_ascii_digit() || c == '_').to_string());
            }
        }
    }
    let mut v: Vec<_> = m.into_iter().collect(); v.sort_by_key(|x| std::cmp::Reverse(x.1 .0));
    for (id, (n, ok, s)) in v { println!("{n:4} copyable {ok:4} {id:012X} {:40} {}", names.get(&id).map_or("", |s| s), s.iter().take(5).cloned().collect::<Vec<_>>().join(", ")) }
}
