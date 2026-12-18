//! Does every cell's prefetch block parse to its last byte? Prints the first bytes of those that do not.
use ac4map::{datafile::Datafile, modmap::*, query};
fn main() {
    for forge in std::env::args().skip(1) {
        let f = std::path::Path::new(&forge);
        let (mut ok, mut bad) = (0, 0);
        for e in query::load_entries(f).unwrap().entries.iter() {
            let Ok(d) = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
            match companion_flags(&d.prefetch) { Ok(_) => ok += 1, Err(x) => { bad += 1; if bad <= 4 { println!("{} {} B {x}\n  {:02x?}", e.info.name, d.prefetch.len(), &d.prefetch[..d.prefetch.len().min(130)]); } } }
        }
        println!("{forge}: {ok} parse, {bad} do not");
    }
}
