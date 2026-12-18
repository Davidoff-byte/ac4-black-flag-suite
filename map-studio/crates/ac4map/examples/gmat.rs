//! Objects that store their position a second time: how many of those the builder recognises. args: forge
use ac4map::{datafile::Datafile, entity, modmap, query};
use std::collections::BTreeMap;
fn main() {
    let f = std::path::PathBuf::from(std::env::args().nth(1).unwrap());
    let (mut ok, mut n) = (0, 0);
    let mut miss: BTreeMap<String, usize> = BTreeMap::new();
    for e in &query::load_entries(&f).unwrap().entries {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.class == 0x0984_415E) {
            let Some(t) = entity::parse_transform(&r.body[13..]).ok().flatten() else { continue };
            let p = t.translation();
            if p[0].abs() < 1.0 || p[1].abs() < 1.0 { continue; }
            let found = modmap::stored_matrices(&r.body);
            let at: Vec<usize> = (78..r.body.len().saturating_sub(4)).filter(|&o| r.body[o..o + 4] == p[0].to_le_bytes()).collect();
            if at.is_empty() { continue; }
            n += 1;
            if at.iter().all(|&o| found.contains(&(o.wrapping_sub(12)))) { ok += 1 } else {
                let fam = r.name.trim_end_matches(|c: char| c.is_ascii_digit() || c == '_').to_string();
                *miss.entry(format!("{fam} {:?} found {}", at.iter().map(|o| r.body.len() - o).collect::<Vec<_>>(), found.len())).or_default() += 1;
            }
        }
    }
    println!("stored a second time: {n}, all copies recognised: {ok}");
    let mut v: Vec<_> = miss.into_iter().collect(); v.sort_by_key(|x| std::cmp::Reverse(x.1));
    for x in v.iter().take(25) { println!("{:5} {}", x.1, x.0); }
}
