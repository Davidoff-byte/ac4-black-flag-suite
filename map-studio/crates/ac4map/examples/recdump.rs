//! Hex dump of the records named NAME in a forge's files. args: forge NAME [all]
use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]);
    for e in query::load_entries(&f).unwrap().entries {
        if a.get(3).is_none() && e.info.type_hash != 0xFBB6_3E47 { continue; }
        let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in d.records.iter().filter(|r| r.name == a[2]) {
            println!("{} | {:08X} {} {:#x} {} B", e.info.name, r.class, r.name, r.id, r.body.len());
            for (i, c) in r.body.chunks(32).enumerate() { println!("{:04x}: {}", i * 32, c.iter().map(|b| format!("{b:02x}")).collect::<Vec<_>>().join(" ")); }
            return;
        }
    }
}
