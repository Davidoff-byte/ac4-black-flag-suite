//! Characters from another map on a map of its own.
//!
//! Every world keeps "Loader_..." records (TagRules) that name the character templates it holds in memory, and lists
//! those templates among its files. A spawner only works for a template that is loaded (docs/evidence/
//! life-on-own-maps-2026-12-16.md). Cozumel's has the guards and pirates; Havana's has the farm and house animals.
//!
//! Record: `u8 1, u64 id, u32 class, u64 0, u32 n, n x {u64 id, u32 class, u64 0, u32 BuildTag, u32 tag, u8 1, u8 3,
//! u64 template, u8 0, u64 template, u8 1, u8 0}, 10 bytes`. Other shapes occur; only this one is read.
use crate::datafile::{Datafile, Record};
use crate::modmap::{add_companion, companion_flags};
use std::collections::{BTreeMap, HashSet};

const TAG_RULES: u32 = 0x0207_1BC3;
const BUILD_TAG: u32 = 0xB332_698E;
const HEAD: usize = 25;
const ONE: usize = 49;
const TAIL: usize = 10;
/// "Retagger-SpawnRules-Animals" in the game's settings: every tag an animal's spawner can ask for.
pub(crate) const ANIMAL_RULES: u64 = 0x6_64A0_9E39;

/// The character tags a record names.
pub(crate) fn tags(body: &[u8]) -> HashSet<u32> {
    let k = BUILD_TAG.to_le_bytes();
    (0..body.len().saturating_sub(7)).filter(|&o| body[o..o + 4] == k).map(|o| u32::from_le_bytes(body[o + 4..o + 8].try_into().unwrap())).filter(|t| *t != 0).collect()
}

fn entries(b: &[u8]) -> Option<Vec<&[u8]>> {
    if b.len() < HEAD + TAIL {
        return None;
    }
    let n = u32::from_le_bytes(b[21..25].try_into().unwrap()) as usize;
    (b.len() == HEAD + n * ONE + TAIL).then(|| b[HEAD..HEAD + n * ONE].chunks(ONE).collect())
}

fn entry_tag(e: &[u8]) -> u32 {
    u32::from_le_bytes(e[24..28].try_into().unwrap())
}

fn template(e: &[u8]) -> u64 {
    u64::from_le_bytes(e[30..38].try_into().unwrap())
}

/// Who comes along from another map.
#[derive(Clone, Copy, PartialEq)]
pub(crate) enum Guests {
    /// Animals and townspeople.
    Life,
    /// The British and Spanish warships and the fishing boat.
    Ships,
}

/// Make `to` load the guests `from` loads, under new ids from `own`. Returns how many came along.
///
/// A map with no "_Animals" / "_Characters" loader (the Caribbean Sea: its townspeople and crews are in loaders named by
/// faction, "Loader_Character_GamePlay_...", and "..._Extras_LoadOnDemand") gives the entries of any character loader whose
/// tag one of the placed spawners asks for (`need`).
pub(crate) fn animals(to: &mut Datafile, from: &Datafile, who: Guests, need: &HashSet<u32>, mut own: impl FnMut() -> u64) -> Result<usize, String> {
    let is = |r: &Record| r.class == TAG_RULES && r.name.starts_with("Loader_") && (r.name.ends_with("_Animals") || r.name.ends_with("_Characters"));
    let ships = |r: &Record| r.class == TAG_RULES && ["Loader_Ship_Gameplay_Enemy_British", "Loader_Ship_Gameplay_Enemy_Spanish", "Loader_Ship_Civilian"].contains(&r.name.as_str());
    let mut want = from.records.iter().filter(|r| if who == Guests::Ships { ships(r) } else { is(r) }).filter_map(|r| entries(&r.body)).flatten().map(|e| e.to_vec()).collect::<Vec<_>>();
    if want.is_empty() && who == Guests::Life {
        let any = |r: &Record| r.class == TAG_RULES && r.name.starts_with("Loader_") && !r.name.starts_with("Loader_Ship") && r.name != "Loader_DEBUG";
        want = from.records.iter().filter(|r| any(r)).filter_map(|r| entries(&r.body)).flatten().filter(|e| need.contains(&entry_tag(e))).map(|e| e.to_vec()).collect();
        let mut seen = HashSet::new();
        want.retain(|e| seen.insert(template(e)));
    }
    if want.is_empty() {
        // The Caribbean Sea's townspeople are crowd life (their tags sit in its "WorldTagRules_Crowdlife..." rules, not in a
        // loader): nothing to bring. The save still builds; their spawners stand there empty.
        return Ok(0);
    }
    let flags: BTreeMap<u64, u8> = companion_flags(&from.prefetch)?.into_iter().collect();
    let mut listed: HashSet<u64> = companion_flags(&to.prefetch)?.into_iter().map(|f| f.0).collect();
    let r = to.records.iter_mut().find(|r| is(r) && entries(&r.body).is_some()).ok_or("this map has no list of animals I can add to")?;
    let have: HashSet<u64> = entries(&r.body).unwrap().into_iter().map(template).collect();
    let mut n = 0;
    for mut e in want {
        let id = template(&e);
        // Nassau's "Loader_Nassau_Characters" names templates its world does not list among its files (2026-12-18):
        // those stay home, the rest come along.
        if have.contains(&id) || id == 0 || !listed.contains(&id) && !flags.contains_key(&id) {
            continue;
        }
        e[..8].copy_from_slice(&own().to_le_bytes());
        let at = r.body.len() - TAIL;
        r.body.splice(at..at, e);
        n += 1;
        if listed.insert(id) {
            let flag = *flags.get(&id).ok_or("an animal the other map does not list")?;
            add_companion(&mut to.prefetch, id, flag)?;
        }
    }
    let all = entries_len(&r.body) as u32;
    r.body[21..25].copy_from_slice(&all.to_le_bytes());
    Ok(n)
}

fn entries_len(b: &[u8]) -> usize {
    (b.len() - HEAD - TAIL) / ONE
}

#[cfg(test)]
mod tests {
    use super::*;

    fn loader(ids: &[u64]) -> Vec<u8> {
        let mut b = vec![0u8; 21];
        b.extend((ids.len() as u32).to_le_bytes());
        for i in ids {
            let mut e = vec![9u8; ONE];
            e[30..38].copy_from_slice(&i.to_le_bytes());
            b.extend(e);
        }
        b.extend([0; TAIL]);
        b
    }

    #[test]
    fn lists() {
        let b = loader(&[5, 6]);
        assert_eq!(entries(&b).unwrap().into_iter().map(template).collect::<Vec<_>>(), [5, 6]);
        assert_eq!(entries_len(&b), 2);
        assert!(entries(&loader(&[])).unwrap().is_empty());
        assert!(entries(&b[1..]).is_none());
    }
}
