//! Per map: which placed pickups `quest::fit_pickup` accepts, and which of its objects the map has. args: forge...
use ac4map::{datafile::Datafile, entity, modmap, query, quest};
fn main() {
    for f in std::env::args().skip(1).map(std::path::PathBuf::from) {
        let es = query::load_entries(&f).unwrap().entries;
        let (mut ok, mut all) = (vec![], 0);
        for e in es.iter().filter(|e| e.info.type_hash == modmap::GRID_CELL_DATA_BLOCK && e.info.name.starts_with("Cell")) {
            let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
            for r in d.records[1..].iter().filter(|r| modmap::life_kind(r) == Some("pickup")) {
                all += 1;
                if quest::fit_pickup(&mut r.body.clone(), 1, &[], 0).is_ok() {
                    ok.push(format!("{} {:#x} {} body {} light {} layer {} {:?} {:?}", e.info.name, r.id, r.name, r.body.len(), ac4map::datafile::count_u64(&r.body, quest::LIGHT), !r.table_extra.is_empty(), modmap::life_problem(&d, r), entity::parse_transform(&r.body[13..]).ok().flatten().map(|t| t.translation())));
                }
            }
        }
        println!("{}: {all} pickups, {} fit", f.display(), ok.len());
        ok.iter().take(6).for_each(|s| println!("  {s}"));
        for (id, n) in quest::LOOKS {
            if let Some(e) = es.iter().find(|e| e.file_id == *id) {
                let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
                println!("  {n}: {:?} records {:?}", quest::looks(*id, &d).map(|v| format!("{:#x}", v[1].1)), d.records.iter().map(|r| format!("{:08X}", r.class)).collect::<Vec<_>>());
            }
        }
    }
}
