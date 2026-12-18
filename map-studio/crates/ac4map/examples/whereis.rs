//! Which forge holds an id: as a file of its own or inside another file (embedded; reads every forge named).
use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let id = u64::from_str_radix(a[2].trim_start_matches("0x"), 16).unwrap();
    for e in std::fs::read_dir(&a[1]).unwrap().flatten() {
        let p = e.path(); if p.extension().is_none_or(|x| x != "forge") { continue; }
        let es = query::load_entries(&p).unwrap().entries;
        if let Some(x) = es.iter().find(|x| x.file_id == id) { println!("{} file {}", p.file_name().unwrap().to_string_lossy(), x.info.name); }
        if a.get(3).is_some_and(|s| p.to_string_lossy().contains(s.as_str())) {
            let mut n = 0;
            for x in &es { if let Ok(d) = Datafile::parse(&query::read_entry_bytes(&p, x.offset, x.size_on_disk as u32).unwrap()) { if let Some(r) = d.find(id) { n += 1; if n < 4 { println!("  inside {} as {} class {:#x} {} B", x.info.name, r.name, r.class, r.body.len()); } } } }
            println!("  {n} files embed it");
        }
    }
}
