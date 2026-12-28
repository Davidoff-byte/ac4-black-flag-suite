//! LOD levels of one placed object. args: game_dir map cell hexid
use ac4map::bf_assets::{entity::Library, mesh::{decode_lod_selector, LOD_SELECTOR, MESH}, Install};
use ac4map::{datafile::Datafile, query};
fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    let game = std::path::PathBuf::from(&a[0]);
    let name = format!("DataPC_{}", a[1]);
    let inst = Install::open(&game, &[name.as_str(), "DataPC", "DataPC_extra", "DataPC_extra_chr"]).unwrap();
    let mut lib = Library::new(&inst);
    let forge = game.join(format!("{name}.forge"));
    let e = query::load_entries(&forge).unwrap().entries.into_iter().find(|e| e.info.name == a[2]).unwrap();
    let d = Datafile::parse(&query::read_entry_bytes(&forge, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
    let id = u64::from_str_radix(&a[3], 16).unwrap();
    let r = d.find(id).unwrap();
    println!("{} body {} B", r.name, r.body.len());
    let cls = LOD_SELECTOR.to_le_bytes();
    for o in 0..r.body.len().saturating_sub(3) { if r.body[o..o + 4] == cls { println!("  inline LODSelector class at {o:#x}; next bytes {:02X?}", &r.body[o + 4..(o + 60).min(r.body.len())]); } }
    let mut seen = std::collections::BTreeSet::new();
    for o in 0..r.body.len().saturating_sub(7) {
        let x = u64::from_le_bytes(r.body[o..o + 8].try_into().unwrap());
        if x < 0x1_0000_0000 || !seen.insert(x) { continue; }
        let inside = d.find(x).map(|q| q.class);
        let c = lib.class_of(x);
        if c.is_none() && inside.is_none() { continue; }
        println!("  @{o:#x} {x:#x} lib {:?} cell {:?}", c.map(|c| format!("{c:08X}")), inside.map(|c| format!("{c:08X}")));
        let res = if c == Some(LOD_SELECTOR) { Some(lib.get(x).unwrap().clone()) } else if inside == Some(LOD_SELECTOR) { let q = d.find(x).unwrap(); Some(ac4map::bf_assets::container::Resource { id: q.id, class: q.class, name: q.name.clone(), body: q.body.clone() }) } else { None };
        if let Some(res) = res {
            println!("     head {:02X?}", &res.body[..16.min(res.body.len())]);
            for l in decode_lod_selector(&res).unwrap() { println!("     level {:?} switch {} zone {} class {:?}", l.object.map(|o| format!("{o:#x}")), l.switch_distance, l.transition_zone, l.object.and_then(|o| lib.class_of(o)).map(|c| if c == MESH { "Mesh".into() } else { format!("{c:08X}") })); }
        }
    }
}
