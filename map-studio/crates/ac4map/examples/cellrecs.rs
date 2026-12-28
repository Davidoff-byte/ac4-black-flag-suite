//! Records of named files. args: forge, name...
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().skip(1).collect(); let f = std::path::PathBuf::from(&a[0]);
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| a[1..].contains(&e.info.name)) {
        let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        println!("== {} {:#x} prefetch {} recs {}", e.info.name, e.file_id, d.prefetch.len(), d.records.len());
        for r in &d.records { println!("  {:08X} {} {:#x} {} B extra {} prefix {}", r.class, r.name, r.id, r.body.len(), r.table_extra.len(), r.prefix.len());
            if r.body.len() < 100000 && std::env::var("HEX").is_ok() { println!("    {}", r.body.iter().map(|b| format!("{b:02x}")).collect::<Vec<_>>().join(" ")); } }
    } }
