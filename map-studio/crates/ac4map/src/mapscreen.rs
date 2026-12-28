//! The map screen (Back) for a map of its own.
//!
//! Without this the map screen of an own map stayed on its loading picture for good (in game 2026-12-17, two runs; the
//! game's own worlds open it). The screen's data is `MapContext` (0xB39EE3B6, 0x2C0A868A6 in DataPC "Game Bootstrap
//! Settings", file 0x800): a list of `UIMapTileTable`s (0x842B79C7) and of `UIWorldInfo`s (0x3DB5EC93: world file id,
//! `<World>_MapWorldInfo`). The own world is in neither (docs/evidence/map-screen-own-map-2026-12-17.md).
//!
//! The fix is the settings file itself, re-sent with one more table and one more world info. Freedom Cry's way, a
//! `MapContextDLCAddon` (0xCF0A965D; install 0x1AD7F40 replaces MapContext's table list), was tried first and dropped:
//! any such addon in a mod, even one that only repeats the retail 12 tables, left the main game's map screen on its
//! loading picture (7 runs in game, 2026-12-17), while the settings file route opens both (2 runs).
//!
//! In MapContext: table count u32 at +0xCEC, 12 entries (u16, u64 id) from +0xCF0; world info count u32 at +0x6B71 (20),
//! inline entries from +0x6B75. A world info is 49 bytes as in Freedom Cry's addon (0xBF902C833 +0x28): u8 0, u64 id,
//! class, u64 world, 18 zero bytes, u16, u64 MapWorldInfo.
//!
//! Our table is a copy of `UIMapTileTable_LGS_MayanTemple` (1057 B: one region, levels of 2 x 2 and 4 x 4 tiles,
//! bounds -256..256, the island size of the own maps) with the place's tiles (Cozumel: `Cozumel_6_*`, `Cozumel_7_*`),
//! entry index y * side + x (MayanTemple_2_x_1 at 4..7).
//!
//! Only one own map at a time can have it: every map sends the whole settings file, and the last one loaded wins.

use crate::datafile::{replace_u64, Datafile};
use crate::forgeout::OutEntry;
use crate::{ids, quest, query};
use std::collections::HashMap;
use std::path::Path;

const ADDON: u64 = 0xB_F902_C833;
const TABLE_CLASS: u32 = 0x842B_79C7;
const WORLD_INFO_CLASS: u32 = 0x3DB5_EC93;
const MAP_WORLD_INFO_CLASS: u32 = 0x8F7E_BC62;
/// MayanTemple's table and world, and the retail tables in MapContext (+0xCEC, 12).
const TEMPLATE_TABLE: u64 = 0x8_0847_50D4;
const TEMPLATE_WORLD: u64 = 0x6_DF01_D3C5;
const MAP_CONTEXT: u64 = 0x2_C0A8_68A6;
const EMPTY_TILE: u64 = 0x8_3BE0_8AFD;
const SETTINGS_FILE: u64 = 0x800;

fn get64(b: &[u8], o: usize) -> Option<u64> {
    Some(u64::from_le_bytes(b.get(o..o + 8)?.try_into().ok()?))
}
fn get32(b: &[u8], o: usize) -> Option<u32> {
    Some(u32::from_le_bytes(b.get(o..o + 4)?.try_into().ok()?))
}

/// The tiles of `place` in DataPC_extra: (level, x, y) -> file id.
fn place_tiles(game: &Path, place: &str) -> Result<HashMap<(u32, u32, u32), u64>, String> {
    let extra = game.join("DataPC_extra.forge");
    let mut m = HashMap::new();
    for e in query::load_entries(&extra).map_err(|e| e.to_string())?.entries {
        let Some(rest) = e.info.name.strip_prefix(&format!("{place}_")).and_then(|r| r.strip_suffix("_MapDesc")) else { continue };
        let n: Vec<u32> = rest.split('_').filter_map(|s| s.parse().ok()).collect();
        if n.len() == 3 {
            m.insert((n[0], n[1], n[2]), e.file_id);
        }
    }
    Ok(m)
}

/// The game's settings file with this map's table and world info (named by text `title`) in it, and the map's own picture tiles (copies of the
/// place's; `paint(level 0 = 2 x 2 / 1 = 4 x 4, x, y, side)` gives each one's 64 x 64 BC1 blocks), or None when the place has no tiles in the
/// 2 x 2 + 4 x 4 shape (then the map screen keeps the old behaviour; said in the log).
pub fn settings_file(game: &Path, tag: u16, name: &str, place: &str, world: u64, title: u32, half: f32, paint: &dyn Fn(u32, u32, u32, u32) -> Vec<u8>, log: &mut Vec<String>) -> Result<Option<Vec<OutEntry>>, String> {
    let tiles = place_tiles(game, place)?;
    let mut levels: Vec<u32> = tiles.keys().map(|k| k.0).collect();
    levels.sort();
    levels.dedup();
    let sides: Vec<u32> = levels.iter().map(|l| tiles.keys().filter(|k| k.0 == *l).map(|k| k.1.max(k.2) + 1).max().unwrap_or(0)).collect();
    let Some(i) = sides.windows(2).position(|w| w == [2, 4]) else {
        log.push(format!("map screen: {place} has no 2x2 + 4x4 map pictures, left as it was"));
        return Ok(None);
    };
    let (small, big) = (levels[i], levels[i + 1]);
    let own = |n: u64| ids::base(ids::Space::Quests, tag) | n;
    // Own tiles: the place's files under ids of our own, so the place itself keeps its pictures. A table lists a tile
    // as its file id and again as id - 1 (MayanTemple's 4 + Cozumel_7_0_0 in CaribbeanSea's, 2026-12-17), so ids
    // go in steps of 4 with id - 1 free.
    let mut files = Vec::new();
    let mut tiles2 = HashMap::new();
    let extra = game.join("DataPC_extra.forge");
    let mut k = 0u64;
    for mut t in crate::minimap::tiles(&extra, place)? {
        let side = if t.level == small { 2 } else if t.level == big { 4 } else { continue };
        let old = t.file.file_id;
        let new = own(0xE201 + 4 * k);
        k += 1;
        let mut d = Datafile::parse(&t.file.stored)?;
        let pic = d.records.iter().find(|r| r.class != 0x989D_C6B2).map(|r| r.id).ok_or("a map tile has no picture")?;
        let npic = new + 2;
        for r in d.records.iter_mut() {
            replace_u64(&mut r.body, old, new);
            replace_u64(&mut r.body, pic, npic);
            if r.id == old { r.id = new; } else if r.id == pic { r.id = npic; }
        }
        t.file.stored = d.serialize();
        t.file.file_id = new;
        t.file.name = format!("{name}_{}_{}_{}_MapDesc", t.level, t.x, t.y);
        let pic = paint(if side == 2 { 0 } else { 1 }, t.x, t.y, side);
        crate::minimap::set_blocks(&mut t, &pic)?;
        tiles2.insert((t.level, t.x, t.y), new);
        files.push(t.file);
    }
    let tiles = tiles2;
    let (table_id, info_id, wi_id) = (own(0xE012), own(0xE013), own(0xE014));

    // Retail: the settings file has MapContext, the template table and Cozumel's world info.
    let (settings_class, raw) = quest::read(&game.join("DataPC.forge"), SETTINGS_FILE)?;
    let settings = Datafile::parse(&raw)?;
    let rec = |id: u64| settings.records.iter().find(|r| r.id == id).ok_or_else(|| format!("the game's map settings have no {id:#x}"));
    let ctx = rec(MAP_CONTEXT)?;
    let n = get32(&ctx.body, 0xCEC).ok_or("MapContext too short")? as usize;
    let retail: Vec<u64> = (0..n).map(|k| get64(&ctx.body, 0xCF0 + 10 * k + 2)).collect::<Option<_>>().ok_or("MapContext too short")?;
    if n != 12 || !retail.contains(&TEMPLATE_TABLE) {
        return Err("the game's map list is not what I know".into());
    }

    // The table.
    let mut table = rec(TEMPLATE_TABLE)?.clone();
    if table.class != TABLE_CLASS || table.body.len() != 1057 {
        return Err("MayanTemple's map table is not what I know".into());
    }
    let mut b = table.body.clone();
    let fix = |b: &mut Vec<u8>, from: u64, to: u64, want: usize, what: &str| -> Result<(), String> {
        let k = replace_u64(b, from, to);
        if k != want { Err(format!("map table: {what} found {k} times, not {want}")) } else { Ok(()) }
    };
    fix(&mut b, TEMPLATE_TABLE, table_id, 2, "its id")?;
    fix(&mut b, TEMPLATE_WORLD, world, 1, "its world")?;
    // inner objects (an id followed by a class of the table's parts) get ids of our own
    let mut inner = 0u64;
    for cls in [0x95AF_4036u32, 0x7747_F01B, 0x1E84_F218] {
        let k = cls.to_le_bytes();
        let at: Vec<usize> = (8..b.len() - 3).filter(|&o| b[o..o + 4] == k).collect();
        for o in at {
            let old = get64(&b, o - 8).unwrap();
            if old >> 32 != 0 && old != table_id && old != world {
                inner += 1;
                replace_u64(&mut b, old, own(0xE100 + inner));
            }
        }
    }
    // The levels: at +0xC1 (4) and +0x131 (16) a u32 count, that many (u8 0, u64 tile file or MapTile_Empty), then
    // u32 count and as many u64 (file id - 1, or 0). Read off MayanTemple's table 2026-12-17.
    for (lv, side, at) in [(small, 2u32, 0xC1usize), (big, 4, 0x131)] {
        let n = (side * side) as usize;
        let raw = at + 4 + 9 * n;
        if get32(&b, at) != Some(n as u32) || get32(&b, raw) != Some(n as u32) || (0..n).any(|k| b[at + 4 + 9 * k] != 0) {
            return Err("MayanTemple's map table levels are not where I know them".into());
        }
        for y in 0..side {
            for x in 0..side {
                let k = (y * side + x) as usize;
                let t = tiles.get(&(lv, x, y)).copied();
                let o = at + 5 + 9 * k;
                b[o..o + 8].copy_from_slice(&t.unwrap_or(EMPTY_TILE).to_le_bytes());
                let o = raw + 4 + 8 * k;
                b[o..o + 8].copy_from_slice(&t.map_or(0, |v| v - 1).to_le_bytes());
            }
        }
    }
    // the box the pictures cover: -256..256 in MayanTemple's (4 floats at +0x249); a sea map's is as wide as its islands
    if (0..4).map(|k| f32::from_le_bytes(b[0x249 + 4 * k..0x24D + 4 * k].try_into().unwrap())).collect::<Vec<_>>() != [-256.0, -256.0, 256.0, 256.0] {
        return Err("MayanTemple's map box is not where I know it".into());
    }
    for (k, v) in [-half, -half, half, half].into_iter().enumerate() {
        b[0x249 + 4 * k..0x24D + 4 * k].copy_from_slice(&v.to_le_bytes());
    }
    table.id = table_id;
    table.name = format!("UIMapTileTable_{name}");
    table.body = b;

    // The world's name on the map: a copy of the place's MapWorldInfo (or Cozumel's), under our id.
    let mwi_name = format!("{place}_MapWorldInfo");
    let mut wi = settings.records.iter().find(|r| r.name == mwi_name && r.class == MAP_WORLD_INFO_CLASS).cloned().ok_or_else(|| format!("no {mwi_name}"))?;
    let old_wi = wi.id;
    let inner_wi = get64(&wi.body, 13).ok_or("world info too short")?;
    if replace_u64(&mut wi.body, old_wi, wi_id) != 1 || replace_u64(&mut wi.body, inner_wi, own(0xE015)) != 1 {
        return Err("the place's map name is not what I know".into());
    }
    // its name: a text number at +0x19 (Cozumel's 523975 "Tulum", the name the map screen showed on own maps)
    if get32(&wi.body, 0x15) != Some(0x81A7_045D) {
        return Err("the place's map name is not what I know".into());
    }
    wi.body[0x19..0x1D].copy_from_slice(&title.to_le_bytes());
    wi.id = wi_id;
    wi.name = format!("{name}_MapWorldInfo");

    let mut d = settings.clone();
    let w = {
        let dlc = quest::dlc_forge(game)?;
        let fc = Datafile::parse(&quest::read(&dlc, ADDON)?.1)?;
        let mut w = fc.records[0].body[0x28..0x28 + 49].to_vec();
        if get32(&w, 9) != Some(WORLD_INFO_CLASS) { return Err("Freedom Cry's world info is not what I know".into()); }
        w[1..9].copy_from_slice(&info_id.to_le_bytes());
        w[13..21].copy_from_slice(&world.to_le_bytes());
        w[41..49].copy_from_slice(&wi_id.to_le_bytes());
        w
    };
    let c = d.records.iter_mut().find(|r| r.id == MAP_CONTEXT).unwrap();
    // world infos first (later in the body): count at +0x6B71, entries from +0x6B75
    if get32(&c.body, 0x6B71) != Some(20) || get32(&c.body, 0x6B76 + 8) != Some(WORLD_INFO_CLASS) { return Err("the game's world list is not where I know it".into()); }
    c.body.splice(0x6B75..0x6B75, w);
    c.body[0x6B71..0x6B75].copy_from_slice(&21u32.to_le_bytes());
    // tables: count at +0xCEC, 12 entries of 10 bytes from +0xCF0
    let mut e = c.body[0xCF0..0xCF2].to_vec();
    e.extend(table_id.to_le_bytes());
    c.body.splice(0xCF0 + 120..0xCF0 + 120, e);
    c.body[0xCEC..0xCF0].copy_from_slice(&13u32.to_le_bytes());
    d.records.push(table);
    d.records.push(wi);
    log.push(format!("map screen: table of 4 + 16 pictures of {place} for world {world:#x}, in the game's settings file"));
    files.push(OutEntry { file_id: SETTINGS_FILE, type_hash: settings_class, name: "Game Bootstrap Settings".into(), stored: d.serialize() });
    Ok(Some(files))
}

/// One picture tile of the map screen from ground heights: 64 x 64 BC1 blocks, each one colour for its 4 x 4 pixels.
/// The table's box is -half..half both ways. Tile (0, 0) and each tile's first block row are at -y: drawn with +y first,
/// the island came out upside down on the map screen against the player's mark (in game 2026-12-17).
pub fn picture(tx: u32, ty: u32, side: u32, half: f32, height: &dyn Fn(f32, f32) -> Option<f32>) -> Vec<u8> {
    let span = 2.0 * half / side as f32;
    let mut out = Vec::with_capacity(64 * 64 * 8);
    for by in 0..64 {
        for bx in 0..64 {
            let x = -half + span * (tx as f32 + (bx as f32 + 0.5) / 64.0);
            let y = -half + span * (ty as f32 + (by as f32 + 0.5) / 64.0);
            // the ground has thin gaps on some square edges: a miss looks 1 m to each side
            let h = height(x, y).or_else(|| [(1.0, 0.0), (-1.0, 0.0), (0.0, 1.0), (0.0, -1.0)].iter().find_map(|(dx, dy)| height(x + dx, y + dy)));
            let c = match h {
                Some(z) if z > 0.3 => Some(if z < 2.0 {
                    [196, 184, 140]
                } else {
                    let t = ((z - 2.0) / 40.0).clamp(0.0, 1.0);
                    [(70.0 - 30.0 * t) as u8, (130.0 - 50.0 * t) as u8, (70.0 - 25.0 * t) as u8]
                }),
                _ => None,
            };
            out.extend_from_slice(&crate::minimap::solid(c));
        }
    }
    out
}
