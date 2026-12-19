//! The texture references of the ground layers that use a diffuse texture id. args: forge diffuse-id-hex
use ac4map::{datafile::Datafile, query};
use std::collections::BTreeMap;
fn main() {
    let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let want = u64::from_str_radix(a[2].trim_start_matches("0x"), 16).unwrap();
    let es = query::load_entries(&f).unwrap().entries;
    let names: BTreeMap<u64, String> = es.iter().map(|e| (e.file_id, format!("{} [{:08X}]", e.info.name, e.info.type_hash))).collect();
    let layers = [[0xBDusize, 0x202, 0x419], [0xFE, 0x243, 0x3D8], [0x13F, 0x298, 0x397], [0x180, 0x2D9, 0x356]];
    for e in &es { let Ok(raw) = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&raw) else { continue };
        for r in d.records.iter().filter(|r| r.class == 0x85C8_17C3 && r.body.len() == 1061) {
            for l in layers { let id = |o: usize| u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap()); if id(l[1]) != want { continue; }
                println!("material {:#x} in {} (file {:#x}) slot {}", r.id, e.info.name, e.file_id, layers.iter().position(|x| *x == l).unwrap());
                for (k, so) in [0x25Fusize, 0x31D, 0x309, 0x2F5].iter().enumerate() { println!("  scale slot {k} @{so:#x}: {:02x?} f32 {}", &r.body[*so..*so + 4], f32::from_le_bytes(r.body[*so..*so + 4].try_into().unwrap())); }
                for o in l { let b = &r.body[o - 10..o + 8]; println!("  {} | first8 {:#x} {} | id {:#x} {}", b.iter().map(|x| format!("{x:02x}")).collect::<String>(), id(o - 10), names.get(&id(o - 10)).cloned().unwrap_or("?".into()), id(o), names.get(&id(o)).cloned().unwrap_or("?".into())); }
                let fl: Vec<_> = ac4map::modmap::companion_flags(&d.prefetch).unwrap().into_iter().filter(|c| l.iter().any(|&o| id(o) == c.0)).collect(); println!("  companions {:x?}", fl);
                return; } } }
}
