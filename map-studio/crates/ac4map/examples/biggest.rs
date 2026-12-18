//! Sizes of a forge's entries by type, and the biggest entries. args: forge
use ac4map::query;
fn main() { let a: Vec<String> = std::env::args().collect(); let p = std::path::Path::new(&a[1]);
    let l = query::load_entries(p).unwrap(); let mut by = std::collections::BTreeMap::new();
    for e in &l.entries { let x = by.entry(e.info.type_hash).or_insert((0u64, 0u32, String::new())); x.0 += e.size_on_disk as u64; x.1 += 1; if x.2.is_empty() { x.2 = e.info.name.clone(); } }
    let mut v: Vec<_> = by.into_iter().collect(); v.sort_by_key(|x| std::cmp::Reverse(x.1 .0));
    for (t, (b, n, ex)) in v.iter().take(12) { println!("{t:08X} {:>6} MB {n:>6} files  e.g. {ex}", b >> 20); }
    let mut es: Vec<_> = l.entries.iter().collect(); es.sort_by_key(|e| std::cmp::Reverse(e.size_on_disk));
    for e in es.iter().take(15) { println!("{:>6} MB {:08X} {}", e.size_on_disk >> 20, e.info.type_hash, e.info.name); } }
