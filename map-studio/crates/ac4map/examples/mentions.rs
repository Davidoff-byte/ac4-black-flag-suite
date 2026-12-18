//! Every record (any file of the forge) whose bytes hold one of these 8-byte ids (hex), and where. args: forge id...
use ac4map::{datafile::Datafile, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let ids: Vec<[u8; 8]> = a[2..].iter().map(|s| u64::from_str_radix(s, 16).unwrap().to_le_bytes()).collect();
    for e in query::load_entries(p).unwrap().entries.iter() { let Ok(b) = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&b) else { if ids.iter().any(|i| b.windows(8).any(|w| w == i)) { println!("{} (raw)", e.info.name); } continue };
        for r in &d.records { for (k, i) in ids.iter().enumerate() { for (o, _) in r.body.windows(8).enumerate().filter(|(_, w)| w == i) { println!("{} | {} {:08X} {} B +{o:#x} <- {}", e.info.name, r.name, r.class, r.body.len(), a[2 + k]); } } } } }
