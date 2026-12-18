//! Guard and animal families of a map: their tags, how many name files of their own, and which loaders list the tag.
//! args: forge, forge(s) whose world loaders to look in
use ac4map::{datafile::Datafile, entity::ENTITY_CLASS, modmap, query};
use std::collections::BTreeMap;
fn tags(b: &[u8]) -> Vec<u32> {
    let k = 0xB332_698Eu32.to_le_bytes();
    (0..b.len().saturating_sub(7)).filter(|&o| b[o..o + 4] == k).map(|o| u32::from_le_bytes(b[o + 4..o + 8].try_into().unwrap())).filter(|t| *t != 0).collect()
}
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let mut load: Vec<(String, Vec<u32>)> = vec![];
    for p in &a[2..] {
        let p = std::path::Path::new(p);
        for e in query::load_entries(p).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xFBB6_3E47) {
            let Ok(d) = Datafile::parse(&query::read_entry_bytes(p, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
            load.extend(d.records.iter().filter(|r| r.name.starts_with("Loader_")).map(|r| (format!("{}:{}", p.file_stem().unwrap().to_str().unwrap().trim_start_matches("DataPC_"), &r.name[7..]), tags(&r.body))));
        }
    }
    let f = std::path::Path::new(&a[1]);
    let mut fam: BTreeMap<String, (usize, usize, Vec<u32>, &str)> = BTreeMap::new();
    for e in query::load_entries(f).unwrap().entries.iter().filter(|e| e.info.name.starts_with("Cell") && e.info.name.ends_with("_DataBlock") && !e.info.name.contains("LongRange")) {
        let Ok(b) = query::read_entry_bytes(f, e.offset, e.size_on_disk as u32) else { continue };
        let Ok(d) = Datafile::parse(&b) else { continue };
        for r in d.records.iter().filter(|r| r.class == ENTITY_CLASS) {
            let Some(k @ ("guard" | "animal")) = modmap::life_kind(r) else { continue };
            let n = r.name.trim_end_matches(|c: char| c.is_ascii_digit()).trim_end_matches('_').to_string();
            let x = fam.entry(n).or_insert((0, 0, vec![], k));
            x.0 += 1;
            x.1 += !modmap::files_of(&d, r).unwrap().is_empty() as usize;
            for t in tags(&r.body) { if !x.2.contains(&t) { x.2.push(t) } }
        }
    }
    for (n, x) in fam {
        let l: Vec<String> = x.2.iter().map(|t| format!("{t:08x}[{}]", load.iter().filter(|l| l.1.contains(t)).map(|l| l.0.as_str()).collect::<Vec<_>>().join(","))).collect();
        println!("{}\t{}\t{} with files {}\t{}", x.3, n, x.0, x.1, l.join(" "));
    }
}
