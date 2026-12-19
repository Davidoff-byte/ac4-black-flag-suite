//! Compare two texture records (bodies after the id): header bytes and where data differ. args: forgeA idA forgeB idB
use ac4map::{datafile::Datafile, query};
fn rec(f: &str, id: &str) -> Vec<u8> { let f = std::path::PathBuf::from(f); let id = u64::from_str_radix(id, 16).unwrap(); let es = query::load_entries(&f).unwrap().entries; let e = es.iter().find(|e| e.file_id == id).unwrap();
    Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap().records[0].body.clone() }
fn main() { let a: Vec<String> = std::env::args().collect(); let x = rec(&a[1], &a[2]); let y = rec(&a[3], &a[4]);
    println!("len {} {}", x.len(), y.len()); println!("A {}", x[9..120].iter().map(|b| format!("{b:02x}")).collect::<String>()); println!("B {}", y[9..120].iter().map(|b| format!("{b:02x}")).collect::<String>());
    let d: Vec<usize> = (9..x.len().min(y.len())).filter(|&i| x[i] != y[i]).collect(); println!("{} bytes differ, first {:?}", d.len(), &d[..d.len().min(10)]); }
