//! Is a file the same in every forge? args: game dir, ids (hex)...
use ac4map::query;
fn main() { let a: Vec<String> = std::env::args().collect(); for f in std::fs::read_dir(&a[1]).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "forge")) {
    for e in query::load_entries(&f).unwrap().entries { if a[2..].iter().any(|i| u64::from_str_radix(i, 16).unwrap() == e.file_id) { let b = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap(); let h = b.iter().fold(0xcbf29ce484222325u64, |h, x| (h ^ *x as u64).wrapping_mul(0x100000001b3)); println!("{:#x} {} {} B {h:016x} {}", e.file_id, e.info.name, b.len(), f.file_name().unwrap().to_string_lossy()); } } } }
