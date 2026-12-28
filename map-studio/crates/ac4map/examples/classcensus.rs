//! Records of a forge by class (dictionary names), with an example name and total bytes. args: forge
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let dict = ac4map::hashes::Dictionary::load(std::path::Path::new(r"D:\AC4-RE\ac4tweaker\hashes\Hashes.hl")).unwrap();
    let mut m: std::collections::BTreeMap<u32, (usize, usize, String, String)> = Default::default();
    for e in query::load_entries(p).unwrap().entries.iter() { let Ok(b) = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
        for r in &d.records { let s = m.entry(r.class).or_insert((0, 0, r.name.clone(), e.info.name.clone())); s.0 += 1; s.1 += r.body.len(); } }
    for (c, s) in m { println!("{c:08X} {:<40} {:>6} {:>10} {} | {}", dict.lookup(c).unwrap_or("?"), s.0, s.1, s.2, s.3); } }
