//! Ids a mod's files mention that the base map has but the mod doesn't. args: base forge, mod forge
use ac4map::{datafile::Datafile, query};
use std::collections::{BTreeMap, HashMap, HashSet};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let all = |f: &str| { let f = std::path::PathBuf::from(f); query::load_entries(&f).unwrap().entries.iter().filter_map(|e| Some((e.info.name.clone(), e.file_id, Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).ok()?))).collect::<Vec<_>>() };
    let base = all(&a[1]); let m = all(&a[2]);
    let mut b: HashMap<u64, String> = HashMap::new();
    for (n, _, d) in &base { for r in &d.records { b.entry(r.id).or_insert(format!("{:08X} {} in {n}", r.class, r.name)); } }
    let have: HashSet<u64> = m.iter().flat_map(|x| x.2.records.iter().map(|r| r.id)).collect();
    let mut miss: BTreeMap<u64, Vec<String>> = BTreeMap::new();
    for (n, _, d) in &m { for r in &d.records { if r.class == 0xA2B7_E917 { continue; } for w in r.body.windows(8).chain(r.prefix.windows(8)) { let id = u64::from_le_bytes(w.try_into().unwrap()); if id > u32::MAX as u64 && !have.contains(&id) && b.contains_key(&id) { miss.entry(id).or_default().push(format!("{:08X} {} in {n}", r.class, r.name)); } } } }
    println!("{} missing", miss.len());
    for (id, v) in miss { println!("{id:#x} [{}] <- {} x {:?}", b[&id], v.len(), v.iter().take(2).collect::<Vec<_>>()); }
}
