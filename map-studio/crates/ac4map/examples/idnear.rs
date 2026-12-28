//! Entries whose id is within +-N of given ids. args: forge n id...
use ac4map::query;
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let n: u64 = a[2].parse().unwrap(); let es = query::load_entries(&f).unwrap().entries;
    for s in &a[3..] { let id = u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap(); println!("== {id:#x}");
        for e in es.iter().filter(|e| e.file_id + n >= id && e.file_id <= id + n) { println!("  {:#x} {:08X} {} {}", e.file_id, e.info.type_hash, e.info.name, e.size_on_disk); } } }
