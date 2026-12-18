use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let e = es.iter().find(|e| e.info.name == a[2]).unwrap();
    let d = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    for r in d.records.iter().filter(|r| r.class == 0x0984415E) {
        if let Ok(Some(t)) = ac4map::entity::parse_transform(&r.body[13..]) { println!("{:#x} {} {:?}", r.id, r.name, t); }
    }
}
