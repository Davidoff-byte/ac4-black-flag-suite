//! Which files list an id among their companions. args: forge, id...
use ac4map::{datafile::Datafile, modmap, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::PathBuf::from(&a[1]);
    let ids: Vec<u64> = a[2..].iter().map(|s| u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap()).collect();
    let mut n = vec![vec![]; ids.len()];
    for e in &query::load_entries(&f).unwrap().entries {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for (i, _) in modmap::companion_flags(&d.prefetch).unwrap_or_default() { if let Some(k) = ids.iter().position(|x| *x == i) { n[k].push(e.info.name.clone()); } }
    }
    for (i, v) in ids.iter().zip(n) { println!("{i:#x}: listed by {} {:?}", v.len(), &v[..v.len().min(6)]); }
}
