//! Why a cell's objects aren't drawn. args: game dir, map, cell, name part
use ac4map::bf_assets::{entity::{decode_entity, Library}, mesh::{near_mesh_id, LOD_SELECTOR}, scene, Install};
fn main() { let a: Vec<String> = std::env::args().collect(); let n = format!("DataPC_{}", a[2]);
    let i: &'static Install = Box::leak(Box::new(Install::open(std::path::Path::new(&a[1]), &[n.as_str(), "DataPC", "DataPC_extra", "DataPC_extra_chr"]).unwrap())); let mut l = Library::new(i);
    let s = scene::load_cell_with(&mut l, i, &a[3], None).unwrap();
    for k in s.skipped.iter().filter(|k| k.name.contains(&a[4])) { println!("{:#x} {} {:?}", k.id, k.name, k.skip); }
    for d in s.diagnostics.iter().filter(|d| d.contains(&a[4])).take(9) { println!("{d}"); }
    for id in s.skipped.iter().filter(|k| k.name.contains(&a[4])).take(2).map(|k| k.id).collect::<Vec<_>>() { let e = decode_entity(l.get(id).unwrap()).unwrap(); for v in &e.visuals { println!("visual {:#x} {:?} active {}", v.object, l.class_of(v.object).map(|c| format!("{c:08X}")), v.active); if l.class_of(v.object) == Some(LOD_SELECTOR) { let m = near_mesh_id(l.get(v.object).unwrap()); println!("{m:x?} {:?}", m.clone().ok().map(|m| l.mesh(m).map(|_| ()))); } } } }
