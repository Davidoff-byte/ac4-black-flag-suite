//! Forge entries and datablock records whose name contains a text. args: forge text [datafile]
use ac4map::{datafile::Datafile, hashes::Dictionary, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let dict = Dictionary::load(&ac4map::paths::hashes_hl()).unwrap();
    let nm = |h: u32| dict.lookup(h).map(|s| s.to_string()).unwrap_or(format!("{h:08x}"));
    let f = std::path::PathBuf::from(&a[1]);
    for e in &query::load_entries(&f).unwrap().entries {
        if e.info.name.contains(&a[2]) { println!("entry #{} id {:x} {} {} size {}", e.global_index, e.file_id, nm(e.info.type_hash), e.info.name, e.size_on_disk) }
        if a.get(3).is_some_and(|d| e.info.name.contains(d.as_str())) {
            let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
            for (i, r) in d.records.iter().enumerate().filter(|(_, r)| r.name.contains(&a[2])) { println!("{} rec {i} id {:x} {} {} body {}", e.info.name, r.id, nm(r.class), r.name, r.body.len()) }
        }
    }
}
