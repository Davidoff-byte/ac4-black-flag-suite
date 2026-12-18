//! Records holding the BuildTag class and one of the given tag values. args: forge tag-hex...
use ac4map::{datafile::Datafile, hashes::crc32, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::PathBuf::from(&a[1]);
    let tags: Vec<[u8; 4]> = a[2..].iter().map(|t| u32::from_str_radix(t, 16).unwrap().to_le_bytes()).collect();
    let bt = crc32("BuildTag").to_le_bytes();
    for e in &query::load_entries(&f).unwrap().entries {
        let Ok(b) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&b) else { continue };
        for r in &d.records {
            if r.body.len() < 8 { continue }
            let mut n = vec![0usize; tags.len()]; let mut all = 0;
            for i in 0..r.body.len() - 8 {
                if r.body[i..i + 4] == bt { all += 1; for (k, t) in tags.iter().enumerate() { if r.body[i + 4..i + 8] == *t { n[k] += 1 } } }
            }
            if n.iter().any(|&x| x > 0) { println!("{:08X} {:60} {:50} tags {all} hits {n:?}", r.class, r.name, e.info.name) }
        }
    }
}
