//! Do these meshes read? args: game dir, map, mesh id...
use ac4map::bf_assets::{entity::Library, Install};
fn main() { let a: Vec<String> = std::env::args().collect(); let n = format!("DataPC_{}", a[2]);
    let i: &'static Install = Box::leak(Box::new(Install::open(std::path::Path::new(&a[1]), &[n.as_str(), "DataPC", "DataPC_extra", "DataPC_extra_chr"]).unwrap())); let mut l = Library::new(i);
    for x in &a[3..] { let id = u64::from_str_radix(x.trim_start_matches("0x"), 16).unwrap(); match l.mesh(id) { Ok(m) => println!("{x} ok {:?} {:?}", m.submeshes.iter().map(|s| (s.positions.len(), format!("{:x}", s.material))).collect::<Vec<_>>(), m.bounds()), Err(e) => println!("{x} {e}") } } }
