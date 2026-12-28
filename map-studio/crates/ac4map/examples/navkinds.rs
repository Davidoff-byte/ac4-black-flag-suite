//! Ship placements by base name: strategy class, condition, patrol route named, cell kind. args: forge
use ac4map::{datafile::Datafile, hashes::crc32, modmap::life_kind, query};
use std::collections::BTreeMap;
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let h = |s: &str| crc32(s).to_le_bytes();
    let mut n: BTreeMap<String, (usize, String)> = BTreeMap::new();
    for e in query::load_entries(&f).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xAC2B_BF68) {
        let d = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()).unwrap();
        for r in d.records.iter().filter(|r| life_kind(r) == Some("ship")) {
            let at = |s: &str| r.body.windows(4).position(|w| w == h(s));
            let w = |o: usize| f32::from_le_bytes(r.body[o..o + 4].try_into().unwrap());
            let strat = if let Some(o) = at("SphereStrategyParams") { format!("sphere {} {}", w(o + 8), w(o + 12)) } else if at("BlobStrategyParams").is_some() { "blob".into() } else { "other".into() };
            let cond = at("DistanceCondition").map(|o| format!("dist {} {} mode {}", w(o + 4), w(o + 8), r.body[o + 12])).unwrap_or_default();
            let sel = at("PatrolPathSelector").map(|o| format!("sel {}", r.body[o + 4])).unwrap_or_default();
            let x = n.entry(format!("{} | {strat} | {cond} | {sel}", r.name.trim_end_matches(|c: char| c.is_ascii_digit()).trim_end_matches('_'))).or_default();
            x.0 += 1; x.1 = e.info.name.clone();
        }
    }
    for (k, (c, s)) in n { println!("{c:3} {k} | {s}") }
}
