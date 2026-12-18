//! Follow ids out of one file's records through the whole forge, material side only. args: forge, file id hex
use ac4map::{datafile::Datafile, query}; use std::collections::{BTreeMap, BTreeSet};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]); let l = query::load_entries(f).unwrap().entries; let want = u64::from_str_radix(&a[2], 16).unwrap();
    let mut at: BTreeMap<u64, Vec<(String, u64, u32, String, Vec<u8>)>> = BTreeMap::new();
    for e in &l { let Ok(b) = query::read_entry_bytes(f, e.offset, e.size_on_disk as u32) else { continue }; let Ok(d) = Datafile::parse(&b) else { continue }; for r in d.records { at.entry(r.id).or_default().push((e.info.name.clone(), e.file_id, r.class, r.name, if r.class == 0xA2B7E917 { vec![] } else { r.body })); } }
    let mut seen = BTreeSet::new(); let mut q = vec![(want, 0usize)];
    while let Some((id, dep)) = q.pop() { if !seen.insert(id) || dep > 4 { continue } let Some(v) = at.get(&id) else { continue }; let pad = "  ".repeat(dep);
        let files: BTreeSet<_> = v.iter().map(|x| format!("{}({} B {:08x})", x.0, x.4.len(), x.4.iter().fold(0u32, |h, b| h.wrapping_mul(31).wrapping_add(*b as u32)))).collect();
        println!("{pad}{id:#x} {:08X} {} in {}: {}", v[0].2, v[0].3, files.len(), files.iter().take(5).cloned().collect::<Vec<_>>().join(", "));
        if [0xBCFB3C7Au32, 0x0984415E].contains(&v[0].2) { continue }
        for o in 0..v[0].4.len().saturating_sub(7) { let n = u64::from_le_bytes(v[0].4[o..o + 8].try_into().unwrap()); if n >> 32 > 0 && n >> 32 < 64 && !seen.contains(&n) { if at.get(&n).is_some_and(|v| [0x85C817C3u32, 0xD70E6670, 0xBCFB3C7A, 0xA2B7E917].contains(&v[0].2) || v[0].2 == 0x989DC6B2) { q.push((n, dep + 1)) } else if dep > 0 && n as u32 > 0x1000000 && n & 0xFF != 0 && (n >> 32) < 16 && !at.contains_key(&n) { println!("{pad}  refers to {n:#x}, not in this forge") } } } } }
