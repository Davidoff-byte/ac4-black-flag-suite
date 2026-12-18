//! Every distinct u32 in a record's body that looks like a hash (dumped for resolving). args: forge name-substring
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]);
    for e in query::load_entries(f).unwrap().entries.iter() {
        let Ok(b) = query::read_entry_bytes(f, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&b) else { continue };
        for r in d.records.iter().filter(|r| r.name.contains(&a[2])) {
            println!("== {} class {:08X} {} B type {:08X}", r.name, r.class, r.body.len(), e.info.type_hash);
            let mut seen = std::collections::BTreeSet::new();
            for i in 0..r.body.len().saturating_sub(3) { let v = u32::from_le_bytes(r.body[i..i+4].try_into().unwrap()); if v > 0x01000000 && (v & 0x7F800000) != 0x3F800000 && seen.insert(v) {} }
            println!("{}", seen.iter().map(|v| format!("{v:08X}")).collect::<Vec<_>>().join(" "));
        } } }
