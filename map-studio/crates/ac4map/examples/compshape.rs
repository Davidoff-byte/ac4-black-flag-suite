//! Shape of the companion files a mod carries, by type: records, ids equal to the file id, how often the id occurs, nested companions. args: mod-forge
use ac4map::{datafile::{count_u64, Datafile}, hashes::Dictionary, modmap, query};
use std::collections::BTreeMap;
fn main() {
    let m = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let dict = Dictionary::load(&ac4map::paths::hashes_hl()).unwrap();
    let mut n: BTreeMap<String, (usize, String)> = BTreeMap::new();
    for e in &query::load_entries(&m).unwrap().entries {
        let b = query::read_entry_bytes(&m, e.offset, e.size_on_disk as u32).unwrap();
        let k = match Datafile::parse(&b) {
            Ok(d) if e.info.type_hash != modmap::GRID_CELL_DATA_BLOCK => format!("records {} first-id-is-file {} classes {:?} id-count {} nested {} extra {} roundtrip {}", d.records.len(), d.records[0].id == e.file_id, d.records.iter().map(|r| dict.lookup(r.class).unwrap_or("?").to_string()).collect::<Vec<_>>(), d.records.iter().map(|r| count_u64(&r.body, e.file_id)).sum::<usize>(), modmap::companions(&d.prefetch).unwrap().len(), d.records.iter().map(|r| r.table_extra.len()).sum::<usize>(), { let s = Datafile::parse(&d.serialize()).unwrap(); s.records.iter().zip(&d.records).all(|(a, b)| a.id == b.id && a.body == b.body) }),
            Ok(_) => continue,
            Err(x) => format!("ERR {x}"),
        };
        let x = n.entry(format!("{} {k}", dict.lookup(e.info.type_hash).unwrap_or("?"))).or_default();
        x.0 += 1; x.1 = e.info.name.clone();
    }
    for (k, (c, s)) in n { println!("{c:4} {k} | {s}") }
}
