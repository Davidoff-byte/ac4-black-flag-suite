//! Datablock file ids per forge: "<short>\t<entry name>\t<file id hex>". args: forge...
use ac4map::query;
fn main() { for f in std::env::args().skip(1) { let p = std::path::Path::new(&f);
    let short = p.file_stem().unwrap().to_string_lossy().trim_start_matches("DataPC_").trim_start_matches("DataPC").to_string();
    for e in query::load_entries(p).unwrap().entries.iter() { if e.info.name.contains("DataBlock") { println!("{}\t{}\t{:X}", short, e.info.name, e.file_id); } } } }
