//! Is the companion list always in ascending id order? And the filters' ids? args: forge...
use ac4map::{datafile::Datafile, modmap, query};
fn main() {
    for p in std::env::args().skip(1) {
        let f = std::path::PathBuf::from(&p);
        let (mut n, mut multi, mut bad) = (0, 0, vec![]);
        for e in &query::load_entries(&f).unwrap().entries {
            let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
            let Ok(c) = modmap::companions(&d.prefetch) else { continue };
            n += 1;
            if c.len() > 1 { multi += 1; if c.windows(2).any(|w| w[0] >= w[1]) { bad.push(e.info.name.clone()); } }
        }
        println!("{p}: {n} files, {multi} with 2+ companions, {} not ascending {:?}", bad.len(), &bad[..bad.len().min(5)]);
    }
}
