//! Files of a map that are not places or plain art. args: forge
use ac4map::query;
fn main() { let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap()); let mut m = std::collections::BTreeMap::new(); for e in query::load_entries(&f).unwrap().entries { let k = m.entry(e.info.type_hash).or_insert((0, 0u64, vec![])); k.0 += 1; k.1 += e.size_on_disk as u64; if k.2.len() < 4 { k.2.push(e.info.name.clone()); } } for (k, v) in m { println!("{k:08X} {} files {} B {:?}", v.0, v.1, v.2); } }
