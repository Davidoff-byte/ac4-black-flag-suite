//! Placed objects that hold a collectable coordinator: concrete kind, what stops a copy, the 64-bit ids the record names that
//! exist elsewhere. args: forge
use ac4map::{datafile::Datafile, hashes::crc32, modmap::{copy_problem, GRID_CELL_DATA_BLOCK}, query};
use std::collections::{BTreeMap, HashSet};
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let kinds = ["GcLCollectableNavalSupplyDrop", "GcLCollectablePage", "GcLCollectableSpawned", "GcLCollectableChest", "GcLCollectableDomino", "GcLCollectableSpawnedInteractable", "GcLCollectable"];
    let mut m: BTreeMap<(String, String), (usize, String, &str, String, usize)> = BTreeMap::new(); let mut seen = HashSet::new();
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK) {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.class == ac4map::entity::ENTITY_CLASS && seen.insert(r.id)) {
            let k: Vec<_> = kinds.iter().filter(|k| { let h = crc32(k).to_le_bytes(); r.body.windows(4).any(|w| w == h) }).map(|k| k.trim_start_matches("GcLCollectable")).collect();
            if k.is_empty() { continue }
            let n = r.name.trim_end_matches(|c: char| c.is_ascii_digit() || c == '_').to_string();
            m.entry((k.join("+"), n)).or_insert((0, e.info.name.clone(), copy_problem(&d, r).0.unwrap_or("ok"), format!("{:012X}", r.id), r.body.len())).0 += 1;
        }
    }
    for ((k, n), (c, cell, p, id, len)) in m { println!("{c:4} {k:22} {n:56} {p:34} {cell} {id} {len}") }
}
