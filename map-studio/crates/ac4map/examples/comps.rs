//! Class names found in an entity body, in order, with offsets. args: forge datafile record-name-prefix
use ac4map::{datafile::Datafile, hashes::Dictionary, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let p = std::path::PathBuf::from(&a[1]);
    let dict = Dictionary::load(&ac4map::paths::hashes_hl()).unwrap();
    for e in query::load_entries(&p).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68 && e.info.name == a[2]) {
        let b = query::read_entry_bytes(&p, e.offset, e.size_on_disk as u32).unwrap();
        let d = Datafile::parse(&b).unwrap();
        println!("{} records", d.records.len());
        for r in d.records.iter().filter(|r| r.name.starts_with(&a[3])) {
            println!("== {} id {:x} class {:08x} body {} extra {}", r.name, r.id, r.class, r.body.len(), r.table_extra.len());
            let mut o = 0;
            while o + 4 <= r.body.len() {
                let h = u32::from_le_bytes(r.body[o..o + 4].try_into().unwrap());
                if h > 0xFFFFF { if let Some(s) = dict.lookup(h) { print!("{o}:{s}  "); o += 4; continue } }
                o += 1;
            }
            println!();
        }
    }
}
