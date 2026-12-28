//! Which forges hold these ids, with name, size and content hash. args: dir id...
use ac4map::{hashes::crc32, query};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let ids: Vec<u64> = a[2..].iter().map(|s| s.parse().unwrap()).collect();
    for f in std::fs::read_dir(&a[1]).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "forge")) {
        for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| ids.contains(&e.file_id)) {
            let b = query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap();
            let _ = crc32("");
            let h = b.iter().fold(0xcbf29ce484222325u64, |h, &c| (h ^ c as u64).wrapping_mul(0x100000001b3));
            println!("{} {} {} {} {:08x} {h:x}", e.file_id, e.info.name, f.file_name().unwrap().to_string_lossy(), b.len(), e.info.type_hash);
        }
    }
}
