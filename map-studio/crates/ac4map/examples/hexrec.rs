use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::Path::new(&a[1]);
    let es = query::load_entries(f).unwrap().entries;
    let e = es.iter().find(|e| e.info.name == a[2]).unwrap();
    let d = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    let r = d.find(u64::from_str_radix(a[3].trim_start_matches("0x"), 16).unwrap()).unwrap();
    std::fs::write(&a[4], &r.body).unwrap();
}
