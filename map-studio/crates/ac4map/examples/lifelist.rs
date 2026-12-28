//! The in-game map creator's People / Ships list: one example of each kind of life the forge's cells bring that can be
//! copied in its own cell (`life_kind` + `life_problem`), plus the ship models.
//! args: forge, out.txt -> "kind\tdatafile\thexid\tname\tx y z" lines; ships as "ship\t<cell>\t<id>\t<model>\t..." per model.
use ac4map::{datafile::Datafile, entity, modmap::{life_kind, life_problem, SHIP_MODELS, GRID_CELL_DATA_BLOCK}, query};
use std::collections::BTreeMap;
fn main() {
    let a: Vec<String> = std::env::args().skip(1).collect();
    let f = std::path::PathBuf::from(&a[0]);
    let mut fam: BTreeMap<String, String> = BTreeMap::new();
    let mut ship: Option<String> = None;
    let mut quest: Option<String> = None;   // the pickup Map Studio turns into quest items (world.rs: first that fits)
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| e.info.type_hash == GRID_CELL_DATA_BLOCK && e.info.name.starts_with("Cell")) {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.body.len() > 13) {
            let Some(k) = life_kind(r) else { continue };
            if quest.is_none() && k == "pickup" && life_problem(&d, r) == (None, false) && ac4map::quest::fit_pickup(&mut r.body.clone(), 1, &[], 0).is_ok() {
                quest = Some(format!("{}\t{:X}", e.info.name, r.id));
            }
            let (bad, own) = life_problem(&d, r);
            if bad.is_some() || own { continue }
            let Ok(Some(t)) = entity::parse_transform(&r.body[13..]) else { continue };
            let p = t.translation();
            let fm = r.name.trim_end_matches(|c: char| c.is_ascii_digit()).trim_end_matches('_').to_string();
            if fm.is_empty() || ["SQ", "AVT", "ASC"].iter().any(|s| fm.starts_with(s)) { continue }
            let line = format!("{k}\t{}\t{:X}\t{}\t{:.2} {:.2} {:.2}", e.info.name, r.id, fm, p[0], p[1], p[2]);
            // As Map Studio (world.rs): a plain Spanish schooner spawner stands in for every warship; only the model differs.
            if k == "ship" { if ship.is_none() && fm == "NAV_SCH_SFleet_Rank01" { ship = Some(format!("{}\t{:X}", e.info.name, r.id)); } continue }
            fam.entry(format!("{k}:{fm}")).or_insert(line);
        }
    }
    // The ship models this world keeps ready (build tags of the map's main record, class 0xFBB63E47).
    let mut ready = std::collections::HashSet::new();
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xFBB6_3E47) {
        if let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) { ready.extend(ac4map::modmap::build_tags(&d.records[0].body).into_iter().map(|t| t.1)); }
    }
    let mut out: Vec<String> = fam.into_values().collect();
    if let Some(s) = ship { for m in SHIP_MODELS.iter().filter(|m| ready.contains(&m.1)) { out.push(format!("ship\t{s}\t{}\t0 0 0", m.0)); } }
    // Quest items: one line per look this map has (Map Studio /api/quests: LOOKS whose file is in the forge).
    if let Some(q) = quest {
        let ids: std::collections::HashSet<u64> = query::load_entries(&f).unwrap().entries.iter().map(|e| e.file_id).collect();
        for l in ac4map::quest::LOOKS.iter().filter(|l| ids.contains(&l.0)) { out.push(format!("quest\t{q}\t{}\t{:X}", l.1, l.0)); }
    }
    std::fs::write(&a[1], out.join("\n") + "\n").unwrap();
    println!("{} lines -> {}", out.len(), a[1]);
}
