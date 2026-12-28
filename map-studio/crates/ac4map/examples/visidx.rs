//! The i32 16 bytes before an entity's BoundingVolume hash (runtime Entity+0x6C): -1 or an index. args: forge [entity ids to print]
use ac4map::{datafile::Datafile, query};
use std::collections::{BTreeMap, HashSet};
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let f = std::path::PathBuf::from(&a[1]);
    let show: HashSet<u64> = a[2..].iter().map(|s| u64::from_str_radix(s.trim_start_matches("0x"), 16).unwrap()).collect();
    let h = 0x4AEC_3476u32.to_le_bytes();
    let (mut none, mut idx, mut odd, mut dupcells, mut cells, mut max) = (0, 0, 0, 0, 0, 0);
    let mut one = BTreeMap::new();
    let mut all: BTreeMap<i32, usize> = BTreeMap::new();
    for e in &query::load_entries(&f).unwrap().entries {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(&f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        let mut seen = vec![];
        for r in d.records.iter().filter(|r| r.class == 0x0984_415E) {
            let at: Vec<usize> = (16..r.body.len().saturating_sub(4)).filter(|&o| r.body[o..o + 4] == h).collect();
            if at.len() != 1 { odd += 1; continue; }
            let v = i32::from_le_bytes(r.body[at[0] - 16..at[0] - 12].try_into().unwrap());
            let w = f32::from_le_bytes(r.body[at[0] - 12..at[0] - 8].try_into().unwrap());
            *one.entry(format!("{w}")).or_insert(0) += 1;
            if show.contains(&r.id) { println!("  {v:6} {} ({})", r.name, e.info.name); }
            if v == -1 { none += 1 } else { idx += 1; max = max.max(v); seen.push(v); *all.entry(v).or_default() += 1; }
        }
        if !seen.is_empty() { cells += 1; let n = seen.len(); seen.sort(); seen.dedup(); if seen.len() != n { dupcells += 1; } }
    }
    let mut o: Vec<_> = one.into_iter().collect(); o.sort_by_key(|x| std::cmp::Reverse(x.1)); o.truncate(5);
    println!("{}: -1 on {none}, index on {idx} (max {max}, {} distinct), {odd} without one bounds; {cells} files with indices, {dupcells} of them repeat one; next float {o:?}", a[1], all.len());
}
