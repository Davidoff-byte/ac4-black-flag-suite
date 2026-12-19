//! Entries of a forge in index order: whether file ids ascend. args: forge
use ac4map::query;
fn main() { let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap()); let es = query::load_entries(&f).unwrap().entries;
    let mut bad = 0; for w in es.windows(2) { if w[0].file_id >= w[1].file_id { bad += 1; if bad < 6 { println!("order {:#x} {} -> {:#x} {}", w[0].file_id, w[0].info.name, w[1].file_id, w[1].info.name); } } }
    println!("{} entries, {} out of order; max id {:#x}", es.len(), bad, es.iter().map(|e| e.file_id).max().unwrap());
    for e in es.iter().filter(|e| e.file_id >> 32 == 8 || e.info.name.starts_with("PRI_")) { println!("  {:#x} {}", e.file_id, e.info.name); } }
