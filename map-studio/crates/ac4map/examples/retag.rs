//! Retag rules (TagRuleRetag 0xF8114A9A pieces) of the settings file whose first tag is IN: the tags each one lists. args: forge taghex,...
use ac4map::{datafile::Datafile, quest};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::PathBuf::from(&a[1]);
    let d = Datafile::parse(&quest::read(&f, 0x800).unwrap().1).unwrap(); let rk = 0xF811_4A9Au32.to_le_bytes(); let bt = 0xB332_698Eu32.to_le_bytes();
    let all = a[2] == "all"; let wants: Vec<u32> = if all { vec![0] } else { a[2].split(',').map(|s| u32::from_str_radix(s, 16).unwrap()).collect() };
    for want in wants {
        for r in d.records.iter().filter(|r| r.class == 0x0207_1BC3) { let b = &r.body; let starts: Vec<usize> = (0..b.len().saturating_sub(3)).filter(|&o| b[o..o+4] == rk).collect();
            for (i, &s) in starts.iter().enumerate() { let e = starts.get(i + 1).copied().unwrap_or(b.len()); let p = &b[s..e];
                let tags: Vec<u32> = (0..p.len().saturating_sub(7)).filter(|&o| p[o..o+4] == bt).map(|o| u32::from_le_bytes(p[o+4..o+8].try_into().unwrap())).collect();
                if !tags.is_empty() && (all && r.name.contains("Civilian") || tags.first() == Some(&want)) { println!("{:08X} in '{}': {:08X?}", tags[0], r.name, &tags[1..]); } } } } }
