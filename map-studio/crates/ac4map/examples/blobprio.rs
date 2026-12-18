//! The bytes after every `BlobStrategyParams` hash, counted, with sample names. args: forge...
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() {
    let h = 1753754828u32.to_le_bytes();
    for f in std::env::args().skip(1) {
        let p = std::path::PathBuf::from(&f);
        let mut n: BTreeMap<String, (usize, Vec<String>)> = BTreeMap::new();
        for e in query::load_entries(&p).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68) {
            let Ok(b) = query::read_entry_bytes(&p, e.offset, e.size_on_disk as u32) else { continue };
            for r in &Datafile::parse(&b).unwrap().records {
                if let Some(o) = r.body.windows(4).position(|w| w == h) {
                    let k = r.body[o + 4..(o + 17).min(r.body.len())].iter().map(|b| format!("{b:02x}")).collect::<String>();
                    let x = n.entry(k).or_default();
                    x.0 += 1;
                    if x.1.len() < 7 { x.1.push(r.name.clone()) }
                }
            }
        }
        println!("== {f}");
        for (k, (c, v)) in n { println!("{k} {c} {}", v.join(" ")) }
    }
}
