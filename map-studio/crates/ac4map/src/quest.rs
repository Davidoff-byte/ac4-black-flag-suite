//! Quest items: an item of the map's own, a pickup that gives it, and "own all of these, get paid" goals.
//!
//! The items and goals live in a content pack the map's forge brings along (its GlobalMetaFile names the pack), next to
//! Freedom Cry's, so no shared game file is replaced. Everything is cut from the user's own game files at build time.
//! In game 2026-12-16: `docs/evidence/quest-item-in-game-2026-12-16.md`.

use std::collections::{BTreeMap, BTreeSet};
use std::path::{Path, PathBuf};

use serde::{Deserialize, Serialize};

use crate::datafile::{Datafile, Record};
use crate::forgeout::OutEntry;
use crate::hashes::crc32;
use crate::query;

/// What a placed pickup gives.
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct QuestItem {
    /// Stays with the item for good: a save remembers the item by it.
    pub uid: u16,
    pub name: String,
    #[serde(default)]
    pub note: String,
    /// The word the game shows on pickup, one of [`WORDS`].
    #[serde(default)]
    pub word: String,
    pub goal: u16,
    /// File id of the object to show, hex; none is the golden light.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub look: Option<String>,
    /// Appears once everything else of its goal is owned.
    #[serde(default)]
    pub finish: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Goal {
    pub id: u16,
    /// Reales for owning every item of the goal.
    pub reward: u32,
}

/// The pickup messages and the item type that brings each (`proof/quest/types.py`, in game 2026-12-16).
pub const WORDS: &[(&str, [u32; 2])] = &[
    ("", [9, 0]),
    ("letter", [9, 20]),
    ("treasure map", [9, 6]),
    ("manuscript", [9, 19]),
    ("plan", [9, 18]),
    ("piece of art", [9, 24]),
    ("warehouse key", [9, 26]),
    ("mayan stone", [9, 22]),
    ("fragment", [9, 17]),
];

/// Objects of one piece the game keeps as files of their own, the way it keeps the light (class 0xF29157B2). Each map
/// has only some of them.
pub const LOOKS: &[(u64, &str)] = &[
    (0x7FC0F130E, "Golden light"),
    (0x891C76689, "Old book"),
    (0x7F1ED567A, "Letter"),
    (0x800804CCF, "Skull"),
    (0x891C76A09, "Coin purse"),
    (0x891C767E5, "Powder pouch"),
    (0x875170B59, "Templar ring"),
    (0x800804BF6, "Pistol"),
    (0x7E297DDF3, "Musket"),
    (0x86B54BDAE, "Machete"),
    (0x7E297C67E, "Harpoon"),
    (0x797BCB4C1, "Onion bottle"),
    (0x797BCB49F, "Beer bottle"),
    (0x797BC9FE4, "Mug"),
    (0x77782CB7C, "Pipe"),
    (0x86B54B17D, "Flute"),
    (0x766D4D2EB, "Fiddle"),
    (0x7E297C538, "Shovel"),
    (0x766D4D302, "Fishing rod"),
    (0x7E297C516, "Seed bag"),
    (0x7C3D2C8A7, "Barrel"),
    (0x96A79190B, "Sugar crate"),
];
pub const LIGHT: u64 = 0x7FC0F130E;
/// The light's one object. A pickup names it besides the file, and shows it wherever it is loaded.
const LIGHT_ENTITY: u64 = 0x7_E577_DE90;
/// Class of those files.
pub const LOOK_CLASS: u32 = 0xF291_57B2;

const ITEM_CLASS: u32 = 0xC690_75AB; // InventoryItemSettings
const MONEY: u64 = 0x6_0BFE_24BC;
const FRAGMENT_ITEM: u64 = 0x3_11B4_032E;
const RULES_ADDON: u64 = 0x9_BD31_90AF;
const ITEMS_ADDON: u64 = 0xB_0FD2_0646;
const PACK: u64 = 0xE_A8B7_68F5;

fn get64(b: &[u8], o: usize) -> Option<u64> {
    Some(u64::from_le_bytes(b.get(o..o + 8)?.try_into().unwrap()))
}
fn get32(b: &[u8], o: usize) -> Option<u32> {
    Some(u32::from_le_bytes(b.get(o..o + 4)?.try_into().unwrap()))
}
fn ensure(ok: bool, what: &str) -> Result<(), String> {
    if ok { Ok(()) } else { Err(format!("{what} of this game version is not what I know")) }
}

/// Ids of one map's pack: its space, the map's tag, then a number.
pub(crate) fn base(tag: u16) -> u64 {
    crate::ids::base(crate::ids::Space::Quests, tag)
}
pub fn item_id(tag: u16, uid: u16) -> u64 {
    base(tag) | (0x1000 + 4 * (uid as u64 & 0x1FFF))
}

/// New ids for the delivery spot of a goal (one at most).
pub fn spot_ids(tag: u16, goal: u16) -> u64 {
    base(tag) | (0xF000 + 4 * (goal as u64 & 0xFF))
}

/// Give a copied fragment pickup its own item. Retail wraps its condition as "not (owns <item>)", asked once. A finish
/// asks all the time, without the "not": "owns all of `after`" and "owns 0 of <item>".
/// Layout: `sub_7603F0` (group), `sub_159B2F0` (condition); the modes: `sub_6B4E60`; evaluation: `sub_7587A0`, `sub_1595F70`.
pub fn fit_pickup(body: &mut Vec<u8>, item: u64, after: &[u64], ids: u64) -> Result<(), String> {
    let h = crc32("InventoryCondition").to_le_bytes();
    let at: Vec<usize> = (0..body.len().saturating_sub(4)).filter(|&o| body[o..o + 4] == h).collect();
    let [o] = at[..] else { return Err("this pickup has no simple condition".into()) };
    let known = o >= 49 && body.len() >= o + 94 && body[o - 49..o - 45] == crc32("CoordinatorCondition").to_le_bytes()
        && body[o - 15..o - 8] == [1, 1, 0, 0, 0, 4, 0] && body[o + 4..o + 8] == [1, 0, 1, 0] && body[o + 33..o + 42] == [1, 0, 0, 0, 1, 0, 0, 0, 0]
        && body[o + 50..o + 58] == [1, 0, 0, 0, 0, 0, 0, 0] && body[o + 86..o + 94] == [3, 0, 0, 0, 0, 0, 0, 0];
    ensure(known, "the pickup")?;
    let old = get64(body, o + 42).unwrap();
    if crate::datafile::count_u64(body, old) != 2 {
        return Err("this pickup names its item in an unknown way".into());
    }
    crate::datafile::replace_u64(body, old, item);
    if after.is_empty() {
        return Ok(());
    }
    // One entry of the group's list: type, id, then the condition (`C` into the entry).
    const C: usize = 10;
    let mut all = body[o - C..o + 94].to_vec();
    all[C + 50..C + 58].copy_from_slice(&[0, 0, 0, 0, 1, 0, 0, 0]);
    let mut none = all.clone();
    none[C + 6] = 0; // compare the count instead of wanting every item
    none[C + 86] = 0; // equal to 0
    for (k, at) in [C - 8, C + 12, C + 58].into_iter().enumerate() {
        none[at..at + 8].copy_from_slice(&(ids + k as u64).to_le_bytes());
    }
    all[C + 37..C + 41].copy_from_slice(&(after.len() as u32).to_le_bytes());
    all.splice(C + 41..C + 50, after.iter().flat_map(|i| std::iter::once(0).chain(i.to_le_bytes())));
    body.splice(o - C..o + 94, all.into_iter().chain(none));
    body[o - 14] = 2;
    body[o - 15] = 0;
    body[o - 45] = 1;
    Ok(())
}

/// Show another object: exchange the light's file and its object for that of `look`.
pub fn looks(look: u64, file: &Datafile) -> Result<Vec<(u64, u64)>, String> {
    let r = file.root();
    if r.class != LOOK_CLASS || get32(&r.body, 13) != Some(1) || r.body.get(17..19) != Some(&[1, 0]) {
        return Err(format!("{look:#x} is not an object of one piece"));
    }
    Ok(vec![(LIGHT, look), (LIGHT_ENTITY, get64(&r.body, 19).ok_or("short record")?)])
}

/// One `InventoryItemSettings`, cut from the fragment's: its four ids, name, description, type.
fn item(t: &Record, id: u64, q: &QuestItem) -> Result<Record, String> {
    let b = &t.body;
    let u = FRAGMENT_ITEM;
    ensure(t.class == ITEM_CLASS && b.len() == 91 && [(1, u), (0x1A, u + 1), (0x2E, u + 2), (0x42, u + 3)].iter().all(|&(o, v)| get64(b, o) == Some(v)), "the item record")?;
    let kind = WORDS.iter().find(|w| w.0 == q.word).ok_or_else(|| format!("no message \"{}\"", q.word))?.1;
    let text = |s: &str| {
        let w: Vec<u16> = s.encode_utf16().collect();
        let mut o = vec![0xFF; 4];
        o.extend((w.len() as u32).to_le_bytes());
        if !w.is_empty() {
            w.iter().chain(&[0]).for_each(|c| o.extend(c.to_le_bytes()));
        }
        o
    };
    let mut n = b[..1].to_vec();
    n.extend(id.to_le_bytes());
    n.extend(&b[9..0x1A]);
    n.extend((id + 1).to_le_bytes());
    n.extend(&b[0x22..0x26]);
    n.extend(text(&q.name));
    n.extend((id + 2).to_le_bytes());
    n.extend(&b[0x36..0x3A]);
    n.extend(text(&q.note));
    n.extend((id + 3).to_le_bytes());
    n.extend(&b[0x4A..0x4E]);
    n.extend(kind[0].to_le_bytes());
    n.extend(kind[1].to_le_bytes());
    n.extend(&b[0x56..]);
    let mut r = t.clone();
    (r.id, r.name, r.body) = (id, format!("MapItem_{:04X}", q.uid), n);
    Ok(r)
}

/// "Own all of `items`: gain `reales`, once", cut from the game's own money rule.
fn rule(progress: &[u8], items: &[u64], reales: u32, first: u64) -> Result<Vec<u8>, String> {
    let h = crc32("WorldUpgradeInventorySettings").to_le_bytes();
    let at: Vec<usize> = (10..progress.len().saturating_sub(400)).filter(|&o| progress[o..o + 4] == h).map(|o| o - 10).collect();
    let o = *at.windows(2).find(|w| w[1] - w[0] == 347 && get64(progress, w[0] + 0x127) == Some(MONEY)).ok_or("no money rule in this game version").map(|w| &w[0])?;
    let mut s = progress[o..o + 347].to_vec();
    for (k, o) in [0x2, 0x13, 0x25, 0x32, 0x3F, 0x4C, 0x60, 0x8E, 0xB2, 0xCC, 0xE4, 0x109, 0x11A, 0x139].into_iter().enumerate() {
        ensure(get64(&s, o).unwrap() >> 8 == 0xAF82EBA, "the money rule")?;
        s[o..o + 8].copy_from_slice(&(first + k as u64).to_le_bytes());
    }
    ensure(s[0x75..0x7E] == [1, 0, 0, 0, 1, 0, 0, 0, 0], "the money rule")?;
    s[0x12F..0x133].copy_from_slice(&reales.to_le_bytes());
    s[0x79..0x7D].copy_from_slice(&(items.len() as u32).to_le_bytes());
    s.splice(0x7D..0x86, items.iter().flat_map(|i| std::iter::once(0).chain(i.to_le_bytes())).collect::<Vec<_>>());
    Ok(s)
}

/// The pack's files, and the GlobalMetaFile that names it.
pub fn pack(game: &Path, tag: u16, name: &str, items: &[&QuestItem], goals: &[Goal]) -> Result<(Vec<OutEntry>, Vec<(u64, u64, u64)>), String> {
    let mut seen = BTreeSet::new();
    if let Some(q) = items.iter().find(|q| q.uid > 0x1FFF || !seen.insert(q.uid)) {
        return Err(format!("{}: item number {} is used twice", q.name, q.uid));
    }
    let dlc = dlc_forge(game)?;
    let boot = Datafile::parse(&read(&game.join("DataPC.forge"), 0x800)?.1)?;
    let template = boot.find(FRAGMENT_ITEM).ok_or("no fragment item")?;
    let progress = &boot.find(0x869C_DD37).ok_or("no progression record")?.body;
    let b = base(tag);
    let (rules_id, items_id, rules_slot, items_slot) = (b | 2, b | 3, b | 4, b | 5);
    let ser = |d: &Datafile| d.serialize();
    let mut out = Vec::new();

    let (class, raw) = read(&dlc, ITEMS_ADDON)?;
    let mut d = Datafile::parse(&raw)?;
    let mut r = d.records[0].clone();
    ensure(r.body[0x0D] == 0 && get32(&r.body, 0x16) == Some(204), "the item list")?;
    let mut n = r.body[..1].to_vec();
    n.extend(items_id.to_le_bytes());
    n.extend(&r.body[9..0x0E]);
    n.extend(items_slot.to_le_bytes());
    n.extend((items.len() as u32).to_le_bytes());
    items.iter().for_each(|q| { n.extend([1, 0]); n.extend(item_id(tag, q.uid).to_le_bytes()) });
    n.extend([0; 25]);
    (r.id, r.name, r.body) = (items_id, format!("{name} - Items"), n);
    d.records = vec![r];
    for q in items {
        d.records.push(item(template, item_id(tag, q.uid), q)?);
    }
    out.push(OutEntry { file_id: items_id, type_hash: class, name: format!("{name} - Items"), stored: ser(&d) });

    let mut by_goal: BTreeMap<u16, Vec<u64>> = BTreeMap::new();
    items.iter().for_each(|q| by_goal.entry(q.goal).or_default().push(item_id(tag, q.uid)));
    let paid: Vec<(&Goal, &Vec<u64>)> = goals.iter().filter(|g| g.reward > 0).filter_map(|g| Some((g, by_goal.get(&g.id)?))).collect();
    let (class, raw) = read(&dlc, RULES_ADDON)?;
    let mut d = Datafile::parse(&raw)?;
    let mut r = d.records[0].clone();
    ensure(r.body[0x0D] == 0 && get32(&r.body, 0x1E) == Some(0xC91A_350D) && get32(&r.body, 0x22) == Some(16), "the rule list")?;
    let mut n = r.body[..1].to_vec();
    n.extend(rules_id.to_le_bytes());
    n.extend(&r.body[9..0x0E]);
    n.extend(rules_slot.to_le_bytes());
    n.extend((b | 6).to_le_bytes());
    n.extend(&r.body[0x1E..0x22]);
    n.extend((paid.len() as u32).to_le_bytes());
    for (g, ids) in &paid {
        if g.id >= 0x100 {
            return Err("too many goals".into());
        }
        n.extend(rule(progress, ids, g.reward, b | (0xA000 + 32 * g.id as u64))?);
    }
    n.extend([0; 29]);
    n.extend((b | 7).to_le_bytes());
    n.extend(crc32("BuildTags").to_le_bytes());
    n.extend([0; 4]);
    (r.id, r.name, r.body) = (rules_id, format!("{name} - Goals"), n);
    d.records = vec![r];
    out.push(OutEntry { file_id: rules_id, type_hash: class, name: format!("{name} - Goals"), stored: ser(&d) });

    Ok((out, vec![(ITEMS_ADDON, items_slot, items_id), (RULES_ADDON, rules_slot, rules_id)]))
}

/// A content pack with these parts, and the GlobalMetaFile that names it. A part: the Freedom Cry addon it is like, the
/// id of its slot, its own id.
pub fn content_pack(game: &Path, tag: u16, name: &str, parts: &[(u64, u64, u64)]) -> Result<(OutEntry, Vec<u8>), String> {
    let dlc = dlc_forge(game)?;
    let pack_id = base(tag) | 1;
    let (class, raw) = read(&dlc, PACK)?;
    let mut d = Datafile::parse(&raw)?;
    let r = &mut d.records[0];
    let count = get32(&r.body, 21).unwrap_or(0) as usize;
    ensure(r.body.len() == 25 + 40 * count + 11, "the content pack")?;
    let mut n = r.body[..1].to_vec();
    n.extend(pack_id.to_le_bytes());
    n.extend(&r.body[9..13]);
    // The pack's number: well above the game's own (10 is Freedom Cry), one per map.
    n.extend((0x1_0000 + tag as u32).to_le_bytes());
    n.extend(0u32.to_le_bytes());
    n.extend((parts.len() as u32).to_le_bytes());
    for &(like, slot, addon) in parts {
        let h = r.body[25..25 + 40 * count].chunks(40).find(|h| get64(h, 19) == Some(like)).ok_or("the content pack has no such part")?;
        let mut h = h.to_vec();
        h[2..10].copy_from_slice(&slot.to_le_bytes());
        h[19..27].copy_from_slice(&addon.to_le_bytes());
        h[32..40].copy_from_slice(&pack_id.to_le_bytes());
        n.extend(h);
    }
    n.extend(&r.body[25 + 40 * count..]);
    r.body = n;
    r.id = pack_id;
    d.records.truncate(1);
    let entry = OutEntry { file_id: pack_id, type_hash: class, name: format!("{name} - Pack"), stored: d.serialize() };
    let mut meta = read(&dlc, 16)?.1;
    ensure(get64(&meta, 191) == Some(PACK), "the pack's registration")?;
    meta[191..199].copy_from_slice(&pack_id.to_le_bytes());
    Ok((entry, meta))
}

/// One file of a forge: class and stored bytes.
pub(crate) fn read(forge: &Path, id: u64) -> Result<(u32, Vec<u8>), String> {
    let es = query::load_entries(forge).map_err(|e| format!("{}: {e}", forge.display()))?.entries;
    let e = es.iter().find(|e| e.file_id == id).ok_or_else(|| format!("{}: no file {id:#x}", forge.display()))?;
    Ok((e.info.type_hash, query::read_entry_bytes(forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?))
}

pub(crate) fn dlc_forge(game: &Path) -> Result<PathBuf, String> {
    let dlc = game.join("dlc_10").join("DataPC_10_dlc.forge");
    if dlc.exists() { Ok(dlc) } else { Err("this needs the game's Freedom Cry files, and this install doesn't have them".into()) }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::datafile::count_u64;

    #[test]
    fn a_finish_waits_for_the_others() {
        let (me, old) = (0xAC4F_0000_1000u64, 0x31_1B40_32E0u64);
        let mut b = old.to_le_bytes().to_vec();
        b.extend(crc32("CoordinatorCondition").to_le_bytes());
        b.extend([0; 30]);
        b.extend([1, 1, 0, 0, 0, 4, 0]);
        b.extend([7; 8]);
        b.extend(crc32("InventoryCondition").to_le_bytes());
        b.extend([1, 0, 1, 0, 0, 0, 0, 0]);
        b.extend([7; 21]);
        b.extend([1, 0, 0, 0, 1, 0, 0, 0, 0]);
        b.extend(old.to_le_bytes());
        b.extend([1, 0, 0, 0, 0, 0, 0, 0]);
        b.extend([6; 28]);
        b.extend([3, 0, 0, 0, 0, 0, 0, 0, 0x55]);
        let mut one = b.clone();
        fit_pickup(&mut one, me, &[], 0).unwrap();
        assert_eq!((one.len(), count_u64(&one, me)), (b.len(), 2));
        fit_pickup(&mut b, me, &[5, 6], 0x99_0000_0000).unwrap();
        assert_eq!((b.len(), count_u64(&b, me), count_u64(&b, 5), b.last()), (one.len() + 104 + 9, 2, 1, Some(&0x55)));
        let o = 8 + 49;
        assert_eq!((b[o - 45], b[o - 15], b[o - 14], b[o + 37]), (1, 0, 2, 2));
    }
}
