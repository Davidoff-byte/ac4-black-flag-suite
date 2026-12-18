//! Every file of a small world, with its records. args: forge
use ac4map::{datafile::Datafile, query};
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    for e in &query::load_entries(&f).unwrap().entries {
        let raw = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap();
        let d = Datafile::parse(&raw);
        let what = d.map(|d| { let mut m = std::collections::BTreeMap::new(); for r in &d.records { *m.entry(format!("{:08X}", r.class)).or_insert(0) += 1; } format!("{} recs {m:?}", d.records.len()) }).unwrap_or_else(|e| format!("- {e}"));
        println!("{:#x} {:08X} {} {} {}", e.file_id, e.info.type_hash, e.size_on_disk, e.info.name, what.chars().take(260).collect::<String>());
    }
}
