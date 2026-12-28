//! Do two built maps hold the same files with the same bytes? Order and build time may differ. args: forge forge
use ac4map::query;
use std::collections::BTreeMap;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let get = |p: &str| -> BTreeMap<u64, (String, u32, Vec<u8>)> {
        let p = std::path::Path::new(p);
        query::load_entries(p).unwrap().entries.iter().map(|e| (e.file_id, (e.info.name.clone(), e.info.type_hash, query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()))).collect()
    };
    let (x, y) = (get(&a[1]), get(&a[2]));
    let diff: Vec<_> = x.keys().chain(y.keys()).filter(|k| x.get(k) != y.get(k)).collect();
    println!("{} and {} files, {} different", x.len(), y.len(), diff.len());
    for k in diff.iter().take(10) { println!("  {k:x} {:?} {:?}", x.get(k).map(|v| (&v.0, v.2.len())), y.get(k).map(|v| (&v.0, v.2.len()))); }
    if !diff.is_empty() { std::process::exit(1) }
}
