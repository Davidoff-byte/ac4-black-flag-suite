//! Ambient life and place sounds that can be copied alone: name id cell verdict. args: forge from sub1 [sub2...]
use ac4map::{datafile::Datafile, query, modmap};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]);
    for e in query::load_entries(f).unwrap().entries.iter() {
        let Ok(b) = query::read_entry_bytes(f, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&b) else { continue };
        let cell = d.records.first().map(|q| q.name.clone()).unwrap_or_default();
        for r in d.records.iter().filter(|r| r.class == 0x0984415E && a[3..].iter().any(|s| r.name.contains(s.as_str()))) {
            let (p, _) = modmap::decor_problem(&d, r);
            println!("{}\t{}\t{}\t{:X}\t{}", a[2], cell, r.name, r.id, p.unwrap_or("ok"));
        } } }
