//! Every place in a datafile that mentions an entity's id or one of its embedded ids; then a hex dump of two siblings' differences.
use ac4map::{datafile::Datafile, hashes::Dictionary, modmap::embedded_ids, paths, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let e = es.iter().find(|e| e.info.name == a[2]).unwrap();
    let d = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    let dict = Dictionary::load(&paths::hashes_hl()).unwrap();
    let mut ext: std::collections::HashSet<u64> = es.iter().map(|e| e.file_id).collect();
    ext.extend(d.records.iter().map(|r| r.id));
    for id in &a[3..] {
        let id = u64::from_str_radix(id.trim_start_matches("0x"), 16).unwrap();
        let r = d.find(id).unwrap();
        println!("== {} {id:#x} body {}", r.name, r.body.len());
        let mut ids: Vec<u64> = vec![id];
        ids.extend(embedded_ids(&r.body, id, &ext, &dict));
        for i in &ids {
            let at = r.body.windows(8).position(|w| w == i.to_le_bytes()).unwrap();
            let c = u32::from_le_bytes(r.body[at + 8..at + 12].try_into().unwrap());
            println!("  id {i:#x} at {at} class {c:#x} {:?}", dict.lookup(c));
            for o in &d.records {
                for (k, w) in o.body.windows(8).enumerate() {
                    if w == i.to_le_bytes() && !(o.id == id) { println!("     in {:#x} {:#x} {} @{k} of {}", o.id, o.class, o.name, o.body.len()); }
                }
            }
        }
        // external references
        for (k, w) in r.body.windows(8).enumerate() {
            let v = u64::from_le_bytes(w.try_into().unwrap());
            if v != id && ext.contains(&v) && v > 0xFFFFFF { let n = d.find(v).map(|r| format!("{:#x} {}", r.class, r.name)).or(es.iter().find(|e| e.file_id == v).map(|e| e.info.name.clone())); println!("  ref @{k} {v:#x} {n:?}"); }
        }
        println!("  head {:02x?}", &r.body[..120]);
    }
    for h in [0x5730d30eu32, 0x66733e6d, 0xbfd416ec, 0x44f7c7a6, 0x4eacd7bb, 0xac2bbf68, 0x415d9568, 0xf29157b2, 0x51dc6b80, 0xb22b3e61] { println!("{h:#x} {:?}", dict.lookup(h)); }
}
