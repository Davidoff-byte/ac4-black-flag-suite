//! Region and ocean records of a forge: which file holds them, size, and floats that look like places. args: forge
use ac4map::{datafile::Datafile, hashes::Dictionary, query};
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let dict = Dictionary::load(std::path::Path::new(r"D:\AC4-RE\ac4tweaker\hashes\Hashes.hl")).ok();
    let nm = |h: u32| dict.as_ref().and_then(|d| d.lookup(h).map(|s| s.to_string())).unwrap_or(format!("{h:08X}"));
    for e in query::load_entries(p).unwrap().entries.iter() { let Ok(b) = query::read_entry_bytes(p, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue };
        for r in &d.records { let c = nm(r.class); let n = format!("{} {c}", r.name).to_lowercase();
            if [0x5B8B_9990, 0xF02F_BD93].contains(&r.class) || ["ocean", "water", "shallow", "foam", "region", "topolog", "sea_"].iter().any(|w| n.contains(w)) { println!("{} | {} | {:X} {c} {} B", e.info.name, r.name, r.id, r.body.len()); } } } }
