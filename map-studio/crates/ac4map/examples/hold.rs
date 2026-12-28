//! Records of a datafile that hold an id, with the bytes around it. args: forge, datafile, id...
use ac4map::{datafile::Datafile, hashes::Dictionary, paths, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let dict = Dictionary::load(&paths::hashes_hl()).unwrap();
    let p = std::path::Path::new(&a[1]);
    let es = query::load_entries(p).unwrap().entries;
    let e = es.iter().find(|e| e.info.name == a[2]).unwrap();
    let d = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    for s in &a[3..] {
        let id = u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap();
        for r in &d.records {
            for o in (0..r.body.len().saturating_sub(7)).filter(|&o| r.body[o..o + 8] == id.to_le_bytes()) {
                let (x, y) = (o.saturating_sub(40), (o + 72).min(r.body.len()));
                println!("{s} in {} {:#x} class {} at {o} of {}: {} [{}]", r.name, r.id, dict.lookup(r.class).map_or(format!("{:#x}", r.class), |s| s.to_string()), r.body.len(), r.body[x..o].iter().map(|b| format!("{b:02x}")).collect::<String>(), r.body[o..y].iter().map(|b| format!("{b:02x}")).collect::<String>());
            }
        }
    }
}
