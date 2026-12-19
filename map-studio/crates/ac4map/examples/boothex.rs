//! Hex of a settings-file record (DataPC.forge 0x800) by id, 49-byte rows. args: forge idhex
use ac4map::{datafile::Datafile, quest};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]); let id = u64::from_str_radix(&a[2], 16).unwrap();
    let d = Datafile::parse(&quest::read(&f, 0x800).unwrap().1).unwrap(); let r = d.records.iter().find(|r| r.id == id).unwrap(); println!("'{}' {} B", r.name, r.body.len());
    for (i, c) in r.body.chunks(32).enumerate() { println!("{:05x} {}", i * 32, c.iter().map(|x| format!("{x:02x}")).collect::<Vec<_>>().join("")); } }
