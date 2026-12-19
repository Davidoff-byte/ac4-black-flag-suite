//! Parse ProxyTextures: u8 1, id u64, class u32, count u32, then entries; prints the layout guess check. args: forge
use ac4map::{datafile::Datafile, query};
fn main() { let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap()); let es = query::load_entries(&f).unwrap().entries;
    for e in &es { let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in d.records.iter().filter(|r| r.class == 0x8DEE_B8AD) { let b = &r.body; let u32_ = |o: usize| u32::from_le_bytes(b[o..o+4].try_into().unwrap());
            let n = u32_(13) as usize; println!("{} count {} len {}", e.info.name, n, b.len());
            // find first entry start
            let mut o = 17; while o < 40 && u32_(o) != 0xE9DF284A { o += 1; } println!("first marker at {o}, gap bytes {:02x?}", &b[17..o]);
            let mut k = 0; while k < n { if u32_(o) != 0xE9DF284A { println!("entry {k}: no marker at {o:#x}: {:02x?}", &b[o..o+16]); return; }
                let id = u64::from_le_bytes(b[o+5..o+13].try_into().unwrap()); let s = u32_(o+13) as usize; if k < 3 || k + 2 > n { println!("entry {k} @{o:#x} flag {:02x} id {id:#x} size {s:#x}", b[o+4]); }
                let next = (o + 17 + s..b.len() - 4).find(|&p| u32_(p) == 0xE9DF284A).unwrap_or(b.len()); if k < 4 { println!("   after data {} bytes: {:02x?}", next - (o + 17 + s), &b[o + 17 + s..next.min(o + 17 + s + 64)]); }
                o += 17 + s; while o < b.len() - 4 && u32_(o) != 0xE9DF284A { o += 1; } if o >= b.len() - 4 { o = b.len(); } k += 1; }
            println!("end {o:#x} of {:#x}; tail {:02x?}", b.len(), &b[o.min(b.len())..]); return; } } }
