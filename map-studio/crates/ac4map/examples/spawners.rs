//! Every entity whose name contains a word: id, cell, position. args: forge, word
use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let p = std::path::Path::new(&a[1]);
    for e in &query::load_entries(p).unwrap().entries {
        if e.info.type_hash != 0xAC2B_BF68 { continue }
        let d = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        for r in d.records.iter().filter(|r| r.class == 0x0984_415E && r.name.contains(&a[2])) {
            let f = |o: usize| f32::from_le_bytes(r.body[o..o + 4].try_into().unwrap());
            println!("{} {:#x} {} {:.1} {:.1} {:.1}", r.name, r.id, e.info.name, f(62), f(66), f(70));
        }
    }
}
