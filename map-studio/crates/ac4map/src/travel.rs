//! A rowboat that takes the player to another map.
//!
//! Kingston's boats to Port Royal run a script that is told its arrival point (a `WorldTransitionPortal` argument) and
//! holds the world as a constant; `ActionTeleportPlayer` (0x1B08C80) changes world when that is not the current one.
//! A copy with another portal and another world leads anywhere. The models and the rest are those of the boats that
//! every town has (`examples/boatneeds.rs`).

use std::path::Path;

use crate::datafile::{replace_u64, Datafile, Record};
use crate::ids;
use crate::newmap::FREE_WORLDS;
use crate::{query, quest};

const HOME: (&str, &str) = ("DataPC_Kingston.forge", "Cell00269_DataBlock");
const BOAT: u64 = 0xD_3D8B_C1E6;
const SCRIPT: u64 = 0xD_3CF0_3F90;
const PORTAL: u64 = 0x9_792A_44BB;
const KINGSTON: u64 = 0x6_0B30_9406;
/// The script's own ids lie in these two blocks; every other id in it belongs to something shared.
const SCRIPT_IDS: [std::ops::Range<u64>; 2] = [SCRIPT..0xD_3CF0_4000, 0xD_3D8B_C000..0xD_3D8B_C200];
/// In the script's menu: "cross the harbour" and "travel to Kingston?".
const MENU: [u32; 2] = [547_232, 547_234];
const UI_STRING: u32 = 0x81A7_045D;
const FAST_TRAVEL_ENTRY: u32 = 0x9FF4_770F;

/// A place the game can take the player to.
#[derive(Debug, Clone, PartialEq, Eq, serde::Serialize)]
pub struct Arrival {
    /// What [`crate::modmap::Add::travel`] holds.
    pub key: String,
    pub name: String,
    pub world: u64,
    pub portal: u64,
}

/// The towns' own boats, whose place (models, collision, sounds) a travel boat can take.
pub fn is_boat(name: &str) -> bool {
    name.starts_with("GEN_Rowboat_FastTravelTo")
}

/// The main arrival point of each map, and what to call it.
const PLACES: &[(u64, &str)] = &[
    (0xB_1FC9_45E6, "Havana"),
    (0xB_1FC9_45E7, "Kingston"),
    (0xB_1FC9_45E8, "Nassau"),
    (0xB_1FC9_4703, "Great Inagua"),
    (0xB_1FC9_45EA, "Tulum"),
    (0xB_1FC9_45E9, "Providencia"),
    (0xB_1FC9_4702, "Principe"),
];

/// The places a boat can be sent to: key and name.
pub fn places() -> Vec<(String, &'static str)> {
    PLACES.iter().map(|p| (format!("{:x}", p.0), p.1)).collect()
}

/// A map made here, by its mod name.
pub fn own(map: &str) -> Arrival {
    let tag = map.bytes().fold(0x811c_9dc5u32, |h, b| (h ^ b as u32).wrapping_mul(0x0100_0193)) as u16;
    Arrival { key: format!("own:{map}"), name: map.into(), world: FREE_WORLDS[0].1, portal: ids::base(ids::Space::World, tag) | 0xF002 }
}

/// The game's own fast travel points.
pub fn arrivals(game: &Path) -> Result<Vec<Arrival>, String> {
    let boot = Datafile::parse(&quest::read(&game.join("DataPC.forge"), 0x800)?.1)?;
    let mut out = Vec::new();
    for r in boot.records.iter().filter(|r| r.class == FAST_TRAVEL_ENTRY && r.body.len() > 48) {
        let at = |back: usize| u64::from_le_bytes(r.body[r.body.len() - back..r.body.len() - back + 8].try_into().unwrap());
        let (world, portal) = (at(35), at(17));
        if [world, at(26), portal].iter().all(|v| (1u64 << 32..1 << 36).contains(v)) {
            out.push(Arrival { key: format!("{:x}", r.id), name: r.name.clone(), world, portal });
        }
    }
    Ok(out)
}

pub fn find(game: &Path, key: &str) -> Result<Arrival, String> {
    match key.strip_prefix("own:") {
        Some(m) => Ok(own(m)),
        None => arrivals(game)?.into_iter().find(|a| a.key == key).ok_or_else(|| format!("no arrival point {key}")),
    }
}

/// Where the one `name` block of a body starts.
fn block(body: &[u8], name: &str) -> Result<usize, String> {
    let h = crate::hashes::crc32(name).to_le_bytes();
    let at: Vec<usize> = (0..body.len().saturating_sub(64)).filter(|&o| body[o..o + 4] == h).collect();
    match at[..] {
        [o] => Ok(o),
        _ => Err(format!("a boat with {} {name} blocks", at.len())),
    }
}

/// The boat and its script, leading to `to`, for the map that `like` (one of its own boats) stands in. The script takes
/// new ids from `next`. `menu`: the numbers of the two texts it shows.
pub fn boat(game: &Path, like: &Record, to: &Arrival, menu: [u32; 2], mut next: impl FnMut() -> Result<u64, String>) -> Result<(Record, Record), String> {
    let forge = game.join(HOME.0);
    let entries = query::load_entries(&forge).map_err(|e| e.to_string())?.entries;
    let e = entries.iter().find(|e| e.info.name == HOME.1).ok_or("Kingston's boat is gone")?;
    let d = Datafile::parse(&query::read_entry_bytes(&forge, e.offset, e.size_on_disk as u32).map_err(|e| e.to_string())?)?;
    let (mut b, mut s) = (d.find(BOAT).ok_or("no boat")?.clone(), d.find(SCRIPT).ok_or("no boat script")?.clone());
    if replace_u64(&mut b.body, PORTAL, to.portal) != 1 || replace_u64(&mut s.body, KINGSTON, to.world) != 1 {
        return Err("Kingston's boat is not what I know".into());
    }
    for (old, new) in MENU.into_iter().zip(menu) {
        let was: Vec<u8> = UI_STRING.to_le_bytes().into_iter().chain(old.to_le_bytes()).collect();
        let at = s.body.windows(8).position(|w| w == was).ok_or("the boat's menu is not what I know")?;
        s.body[at + 4..at + 8].copy_from_slice(&new.to_le_bytes());
    }
    // Kingston's boats offer their button only to somebody who looks at them (`FOVCondition` 0.0), the others at any angle.
    let (x, y) = (block(&b.body, "FOVCondition")?, block(&like.body, "FOVCondition")?);
    b.body[x..x + 26].copy_from_slice(&like.body[y..y + 26]);
    // The map its icon is on.
    let (x, y) = (block(&b.body, "MapIconActivator")? + 0x24, block(&like.body, "MapIconActivator")? + 0x24);
    if b.body[x..x + 8] != KINGSTON.to_le_bytes() {
        return Err("Kingston's boat has another map icon than I know".into());
    }
    b.body[x..x + 8].copy_from_slice(&like.body[y..y + 8]);
    let mut own = std::collections::BTreeSet::new();
    for o in 0..s.body.len() - 7 {
        let v = u64::from_le_bytes(s.body[o..o + 8].try_into().unwrap());
        if SCRIPT_IDS.iter().any(|r| r.contains(&v)) {
            own.insert(v);
        }
    }
    for old in own {
        let new = next()?;
        for x in [&mut s.body, &mut s.prefix] {
            replace_u64(x, old, new);
        }
        // Of the boat's ids only the script and its two arguments are the script's.
        if old < 0xD_3CF0_4000 {
            replace_u64(&mut b.body, old, new);
        }
        if old == SCRIPT {
            s.id = new;
        }
    }
    s.name = format!("{}_{}", s.name, to.name);
    Ok((b, s))
}
