//! Which files inside one forge hold any of several ids. args: forge, id...
use ac4map::{datafile::Datafile, query};
use std::collections::HashMap;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let ids: Vec<u64> = a[2..].iter().map(|s| u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap()).collect();
    let p = std::path::PathBuf::from(&a[1]);
    let es = query::load_entries(&p).unwrap().entries;
    let mut n: HashMap<u64, Vec<String>> = HashMap::new();
    let mut bad = 0;
    for x in &es {
        let Ok(b) = query::read_entry_bytes(&p, x.offset, x.size_on_disk as u32) else { bad += 1; continue };
        let Ok(d) = Datafile::parse(&b) else { bad += 1; continue };
        for r in &d.records { if ids.contains(&r.id) { n.entry(r.id).or_default().push(format!("{} ({:#x})", x.info.name, x.info.type_hash)); } }
    }
    println!("{}: {} files, {bad} unreadable", a[1], es.len());
    for i in ids { let v = n.get(&i).cloned().unwrap_or_default(); println!("  {i:#x}: {} files {:?}", v.len(), &v[..v.len().min(4)]); }
}
