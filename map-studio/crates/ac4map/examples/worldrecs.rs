//! World datafile records and the cells of a map. args: forge...
use ac4map::{datafile::Datafile, query};
fn main() {
    for f in std::env::args().skip(1).map(std::path::PathBuf::from) {
        let es = query::load_entries(&f).unwrap().entries;
        let w = es.iter().find(|e| e.info.type_hash == 0xFBB6_3E47).unwrap();
        let d = Datafile::parse(&query::read_entry_bytes(&f, w.offset, w.size_on_disk as u32).unwrap()).unwrap();
        let cells: Vec<_> = es.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68).collect();
        println!("== {} entries {} cells {} (Cell* {}) prefetch {} B", f.display(), es.len(), cells.len(), cells.iter().filter(|e| e.info.name.starts_with("Cell")).count(), d.prefetch.len());
        for r in &d.records {
            let named: Vec<_> = es.iter().filter(|e| ac4map::datafile::count_u64(&r.body, e.file_id) > 0).collect();
            println!("  {:08X} {} {:#x} {} B names {} files {:?}", r.class, r.name, r.id, r.body.len(), named.len(), named.iter().take(4).map(|e| e.info.name.clone()).collect::<Vec<_>>());
        }
        println!("  cells: {}", cells.iter().map(|e| format!("{}:{}", e.info.name, e.size_on_disk)).take(60).collect::<Vec<_>>().join(" "));
    }
}
