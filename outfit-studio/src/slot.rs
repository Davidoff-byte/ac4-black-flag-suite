//! New outfit slot: wrap an exported outfit builder in a Community Patches ModPackage
//! with an OutfitDLCAddon, so the outfit gets its own entry in the outfit menu instead of
//! replacing a retail one.
//!
//! Formats (all read 2026-12-14; nothing here is guessed from names alone):
//! - ModPackage (class crc32("ModPackage") = 0xD30C8525, parent ContentPackage): Kamzik's
//!   `ModPackageFastLoad` (ModPackages.cpp): string Name, u16 Priority, strings Author,
//!   Version, Description, Changelog, u32 InstallMode, AddonHolders, World, u8 CompleteWorld,
//!   u8 AffectsSaveGames. The holders / World encodings are the retail ContentPackage ones
//!   (game FastLoad sub_73E030 uses the same serializer calls); bytes copied from the
//!   retail Aveline package 0xc189b2109 (dlc_1): holder = `00 01, u64 id, u32 class
//!   0xB072B45C, u32 addon class, 00 u64 addon, u32 package id, 00 u64 package`, World null
//!   as in dlc_8's package (`00` + u64 0).
//! - Strings: u32 length, bytes, NUL when length > 0 (ModPackages.cpp `ReadString`).
//! - OutfitDLCAddon (crc32("OutfitDLCAddon") = 0x0F0B4C7A): ContentAddon base (sub_4F0760,
//!   `00 u64 holder`, as retail WorldDataDLCAddon 0xfac2b773d), then OutfitMappings as the
//!   PlayerProgressionManager writes them (sub_12D4CA0: u32 n, n x `00 u64 id, u32 class
//!   0x644BD16F, 00 u64 item, 00 u64 builder`), then PageItems as UIInventoryPage writes
//!   them (sub_1A0A040: u32 n, n x `01 00 u64`).
//! - The forge's GlobalMetaFile names the package: retail DLC forges add a 20-byte entry
//!   `u32 0x15, u32 6, u32 8, u64 package id` to the TitleScreen one (dlc_8 vs TitleScreen).

use std::collections::HashSet;

use crate::datafile::{replace_u64, Datafile, Record};
use crate::forgeout::OutEntry;

pub const MOD_PACKAGE: u32 = 0xD30C_8525;
pub const OUTFIT_DLC_ADDON: u32 = 0x0F0B_4C7A;
/// Retail addon that registers new InventoryItemSettings with the economic system
/// (descriptor 0x2960580, FastLoad sub_1400E60, OnInstall sub_141C270 appends each item
/// to the economic system's item list). Items missing from it are not shown in the
/// outfit menu (seen in game 2026-12-14 with only the OutfitDLCAddon).
pub const ECONOMY_DLC_ADDON: u32 = 0xD904_9CF5;
const CONTENT_ADDON_HOLDER: u32 = 0xB072_B45C;
const OUTFIT_ITEM_DATA_MAPPING: u32 = 0x644B_D16F;
const INVENTORY_ITEM_SETTINGS: u32 = 0xC690_75AB;
const UI_INVENTORY_ITEM: u32 = 0xB200_A026;
const UI_STRING: u32 = 0x81A7_045D;
const ITEM_CATEGORIZATION: u32 = 0x09A2_3DA0;
const SKELETON: u32 = 0x24AE_CB7C;
/// GameBootstrap "Game Bootstrap Settings" (DataPC), holds the outfit items and mappings.
pub const BOOTSTRAP: u64 = 0x800;
const PPM: u64 = 0x869C_DD37;
/// ACGA_UI_Page_Shop_Outfits: the page OutfitDLCAddon adds its items to (ModPackages.cpp OutfitPageID).
const OUTFIT_PAGE: u64 = 38_314_853_229;

pub fn crc32(s: &[u8]) -> u32 {
    let mut c: u32 = 0xFFFF_FFFF;
    for &b in s {
        c ^= b as u32;
        for _ in 0..8 {
            c = (c >> 1) ^ (0xEDB8_8320 & (0u32.wrapping_sub(c & 1)));
        }
    }
    !c
}

fn put_str(b: &mut Vec<u8>, s: &str) {
    b.extend_from_slice(&(s.len() as u32).to_le_bytes());
    if !s.is_empty() {
        b.extend_from_slice(s.as_bytes());
        b.push(0);
    }
}

fn rec(id: u64, class: u32, body: Vec<u8>) -> Record {
    Record { id, class, name: String::new(), name_len_raw: 0, prefix: vec![0], body, table_extra: vec![] }
}

fn head(id: u64, class: u32) -> Vec<u8> {
    let mut b = vec![1u8];
    b.extend_from_slice(&id.to_le_bytes());
    b.extend_from_slice(&class.to_le_bytes());
    b
}

/// Item (InventoryItemSettings) and UI item (UIInventoryItem) of the outfit that uses
/// `builder`, from the PlayerProgressionManager mappings and the outfit page.
pub fn find_item(boot: &Datafile, builder: u64) -> Result<(u64, u64), String> {
    let ppm = boot.find(PPM).ok_or("PlayerProgressionManager_ACGA not in the bootstrap")?;
    let b = &ppm.body;
    let cls = OUTFIT_ITEM_DATA_MAPPING.to_le_bytes();
    let mut item = None;
    let mut i = 9;
    while i + 31 <= b.len() {
        if b[i] == 0 && b[i + 9..i + 13] == cls && b[i + 13] == 0 && b[i + 22] == 0 {
            let it = u64::from_le_bytes(b[i + 14..i + 22].try_into().unwrap());
            let bu = u64::from_le_bytes(b[i + 23..i + 31].try_into().unwrap());
            if bu == builder {
                item = Some(it);
                break;
            }
            i += 31;
        } else {
            i += 1;
        }
    }
    let item = item.ok_or_else(|| format!("no outfit item maps to builder {builder:#x} (it is not a selectable outfit)"))?;
    let page = boot.find(OUTFIT_PAGE).ok_or("outfit page not in the bootstrap")?;
    let ui = boot
        .records
        .iter()
        .filter(|r| r.class == UI_INVENTORY_ITEM && r.body.len() > 22 && u64::from_le_bytes(r.body[14..22].try_into().unwrap()) == item)
        .map(|r| r.id)
        .find(|id| crate::datafile::count_u64(&page.body, *id) > 0)
        .ok_or_else(|| format!("no outfit-page entry for item {item:#x}"))?;
    Ok((item, ui))
}

/// Clone a record under `new_id`; embedded objects (`u64 id` followed by one of `classes`)
/// get ids from `fresh`.
fn clone_with(r: &Record, new_id: u64, classes: &[u32], fresh: &mut dyn FnMut(u64) -> u64) -> Record {
    let mut c = r.clone();
    let mut map = vec![(r.id, new_id)];
    let b = &r.body;
    let mut seen = HashSet::new();
    for i in 1..b.len().saturating_sub(12) {
        let cls = u32::from_le_bytes(b[i + 8..i + 12].try_into().unwrap());
        if classes.contains(&cls) {
            let v = u64::from_le_bytes(b[i..i + 8].try_into().unwrap());
            if v != r.id && v > 0xFFFF && seen.insert(v) {
                map.push((v, fresh(v)));
            }
        }
    }
    for (a, z) in &map {
        replace_u64(&mut c.prefix, *a, *z);
        replace_u64(&mut c.body, *a, *z);
    }
    c.id = new_id;
    c.name = format!("{}_AC4OS", r.name);
    c
}

pub struct Slot {
    pub entries: Vec<OutEntry>,
    pub meta: Vec<u8>,
    pub notes: Vec<String>,
    pub builder_id: u64,
    pub item_id: u64,
    /// Custom menu texts: (localization id, text). AC4Outfits.asi serves them from the game's
    /// string lookup sub_6B1270.
    pub texts: Vec<(u32, String)>,
}

/// Localization ids for custom texts: above every retail id (retail UIStrings hold ids like
/// 0x7EDF9) and stable per outfit name.
fn text_id(mod_name: &str, what: &str) -> u32 {
    0x7E00_0000 | (crc32(format!("ac4os-text-{mod_name}-{what}").as_bytes()) & 0x00FF_FFFF)
}

/// The localization ids of the UIStrings in a body, in order (`u64 id, u32 0x81A7045D, u32 loc id`).
fn ui_string_ids(b: &[u8]) -> Vec<u32> {
    let cls = UI_STRING.to_le_bytes();
    (8..b.len().saturating_sub(8)).filter(|&i| b[i..i + 4] == cls).map(|i| u32::from_le_bytes(b[i + 4..i + 8].try_into().unwrap())).collect()
}
fn replace_ui_string_id(b: &mut [u8], from: u32, to: u32) -> usize {
    let cls = UI_STRING.to_le_bytes();
    let mut n = 0;
    for i in 8..b.len().saturating_sub(8) {
        if b[i..i + 4] == cls && b[i + 4..i + 8] == from.to_le_bytes() {
            b[i + 4..i + 8].copy_from_slice(&to.to_le_bytes());
            n += 1;
        }
    }
    n
}

/// Build the package forge contents for a new outfit slot.
/// `builder` is the exported (override) builder datafile; `orig_builder` its retail id.
/// `fresh` hands out unused object ids. `dlc_meta` is a retail DLC GlobalMetaFile.
#[allow(clippy::too_many_arguments)]
pub fn build(
    mod_name: &str,
    boot: &Datafile,
    builder: &Datafile,
    orig_builder: u64,
    builder_type: u32,
    builder_name: &str,
    dlc_meta: &[u8],
    title: &str,
    description: &str,
    fresh: &mut dyn FnMut(u64) -> u64,
) -> Result<Slot, String> {
    let mut notes = Vec::new();
    let (item, ui) = find_item(boot, orig_builder)?;
    let item_rec = boot.find(item).ok_or("item record missing")?;
    let ui_rec = boot.find(ui).ok_or("UI item record missing")?;
    if item_rec.class != INVENTORY_ITEM_SETTINGS {
        return Err(format!("item {item:#x} class {:08x}", item_rec.class));
    }

    // builder: new ids for every record but skeletons (retail shares skeleton ids
    // between outfit datafiles; a re-id'd skeleton crashed in game).
    let mut nb = builder.clone();
    let mut map = Vec::new();
    for r in &builder.records {
        if r.class != SKELETON {
            map.push((r.id, fresh(r.id)));
        }
    }
    nb.remap_ids(&map);
    let new_builder = map.iter().find(|(a, _)| *a == orig_builder).map(|p| p.1).ok_or("builder root not in its datafile")?;
    notes.push(format!("new slot: builder {orig_builder:#x} -> {new_builder:#x}, {} records re-id'd ({} skeletons kept)", map.len(), builder.records.len() - map.len()));

    // item + UI item clones
    let new_item = fresh(item);
    let mut it = clone_with(item_rec, new_item, &[UI_STRING, ITEM_CATEGORIZATION], fresh);
    let new_ui = fresh(ui);
    let mut u = clone_with(ui_rec, new_ui, &[UI_STRING], fresh);
    replace_u64(&mut u.body, item, new_item);
    replace_u64(&mut it.body, ui, new_ui);
    if crate::datafile::count_u64(&u.body, new_item) != 1 {
        return Err("UI item does not reference its item exactly once".into());
    }
    // Menu texts. The UI item's UIStrings are name then description (retail Templar armour
    // 0x91C1F6D7E: 0x7EDF9 "Templar Armor Outfit", 0x7F379); the item carries the same two.
    // A custom text gets a new localization id in every UIString that had the base one.
    let mut texts = Vec::new();
    let base_ids = ui_string_ids(&u.body);
    for (k, (what, text)) in [("name", title.trim()), ("description", description.trim())].into_iter().enumerate() {
        if text.is_empty() {
            continue;
        }
        let Some(&old) = base_ids.get(k) else { return Err(format!("UI item has no {what} string")) };
        let id = text_id(mod_name, what);
        let n = replace_ui_string_id(&mut u.body, old, id) + replace_ui_string_id(&mut it.body, old, id);
        notes.push(format!("new slot: {what} text {old:#x} -> {id:#x} in {n} strings: {text}"));
        texts.push((id, text.to_string()));
    }
    // Price: InventoryItemSettings body +21 (Regular1 5000, retail values read from the bootstrap).
    // InventoryItemSettings FastLoad (sub_19CD650): body+13..16 -> +0x38..+0x3B bytes,
    // +17 u32 -> +8, +21 u32 -> +12 (price). +0x38 stays as retail (1 for every outfit).
    // Ownership is runtime state, not data: economy manager (*0x4DEEDDC)+0x214 holds one
    // entry per item (sub_116CB60), +16 = locked, default 1. Retail rewards clear it with
    // ActionItemSettingsLock mode 1 (sub_1B31260); for a new item AC4Outfits.asi clears it
    // (item ids in AC4Outfit.txt beside the forge).
    let price = u32::from_le_bytes(it.body[21..25].try_into().unwrap());
    notes.push(format!("new slot: item {item:#x} -> {new_item:#x} (price {price}), menu entry {ui:#x} -> {new_ui:#x}"));

    // addon
    let pkg = fresh(0x5041_434B);
    let holder = fresh(0x484F_4C44);
    let addon = fresh(0x4144_444E);
    let mapping = fresh(0x4D41_5050);
    let mut ab = head(addon, OUTFIT_DLC_ADDON);
    ab.push(0);
    ab.extend_from_slice(&holder.to_le_bytes());
    ab.extend_from_slice(&1u32.to_le_bytes());
    ab.push(0);
    ab.extend_from_slice(&mapping.to_le_bytes());
    ab.extend_from_slice(&OUTFIT_ITEM_DATA_MAPPING.to_le_bytes());
    ab.push(0);
    ab.extend_from_slice(&new_item.to_le_bytes());
    ab.push(0);
    ab.extend_from_slice(&new_builder.to_le_bytes());
    ab.extend_from_slice(&1u32.to_le_bytes());
    ab.extend_from_slice(&[1, 0]);
    ab.extend_from_slice(&new_ui.to_le_bytes());
    // economy addon: ContentAddon base, then sub_1400E60's arrays: items (u32 n, n x
    // `01 00 u64`), then six empty arrays (u32 0 each, a u8 0 flag before the 5th).
    let eco = fresh(0x4543_4F4E);
    let holder2 = fresh(0x484F_4C32);
    let mut eb = head(eco, ECONOMY_DLC_ADDON);
    eb.push(0);
    eb.extend_from_slice(&holder2.to_le_bytes());
    eb.extend_from_slice(&1u32.to_le_bytes());
    eb.extend_from_slice(&[1, 0]);
    eb.extend_from_slice(&new_item.to_le_bytes());
    for _ in 0..4 {
        eb.extend_from_slice(&0u32.to_le_bytes());
    }
    eb.push(0);
    eb.extend_from_slice(&0u32.to_le_bytes());
    eb.extend_from_slice(&0u32.to_le_bytes());
    let addon_df = Datafile { prefetch: vec![0, 0, 0, 0], records: vec![rec(addon, OUTFIT_DLC_ADDON, ab)] };
    // Each addon is its own datafile root, as retail's (holders name forge entries). The
    // item and menu entry ride with the economy addon, which installs first.
    let eco_df = Datafile { prefetch: vec![0, 0, 0, 0], records: vec![rec(eco, ECONOMY_DLC_ADDON, eb), it, u] };

    // package
    let package_id = crc32(mod_name.as_bytes());
    if package_id < 20 {
        return Err("the outfit name's CRC32 is a retail DLC id: rename it".into());
    }
    let mut pb = head(pkg, MOD_PACKAGE);
    put_str(&mut pb, mod_name);
    pb.extend_from_slice(&0u16.to_le_bytes());
    put_str(&mut pb, "AC4 Outfit Studio");
    put_str(&mut pb, "1");
    put_str(&mut pb, &format!("Custom outfit {mod_name}"));
    put_str(&mut pb, "");
    pb.extend_from_slice(&0u32.to_le_bytes()); // InstallMode, Aveline's value
    // economy first, so the item is registered before the outfit addon puts it on the page
    pb.extend_from_slice(&2u32.to_le_bytes());
    for (h, cls, a) in [(holder2, ECONOMY_DLC_ADDON, eco), (holder, OUTFIT_DLC_ADDON, addon)] {
        pb.extend_from_slice(&[0, 1]);
        pb.extend_from_slice(&h.to_le_bytes());
        pb.extend_from_slice(&CONTENT_ADDON_HOLDER.to_le_bytes());
        pb.extend_from_slice(&cls.to_le_bytes());
        pb.push(0);
        pb.extend_from_slice(&a.to_le_bytes());
        pb.extend_from_slice(&package_id.to_le_bytes());
        pb.push(0);
        pb.extend_from_slice(&pkg.to_le_bytes());
    }
    pb.push(0);
    pb.extend_from_slice(&0u64.to_le_bytes()); // World: none
    pb.extend_from_slice(&[0, 0]); // CompleteWorld, AffectsSaveGames
    let pkg_df = Datafile { prefetch: vec![0, 0, 0, 0], records: vec![rec(pkg, MOD_PACKAGE, pb)] };

    // GlobalMetaFile: the retail DLC one, package id and GUID replaced.
    let mut meta = dlc_meta.to_vec();
    let key = [0x15u8, 0, 0, 0, 6, 0, 0, 0, 8, 0, 0, 0];
    let at = meta.windows(12).position(|w| w == key).ok_or("DLC GlobalMetaFile has no package entry")? + 12;
    meta[at..at + 8].copy_from_slice(&pkg.to_le_bytes());
    let g = crc32(format!("ac4os-guid-{mod_name}").as_bytes());
    let h = crc32(format!("ac4os-guid2-{mod_name}").as_bytes());
    let guid = format!("{:08x}-{:04x}-4{:03x}-8{:03x}-{:08x}{:04x}", g, h >> 16, h & 0xFFF, (g >> 20) & 0xFFF, g ^ h, (h >> 4) & 0xFFFF);
    let gpos = meta.windows(4).position(|w| w == [0x24, 0, 0, 0]).ok_or("no GUID in the GlobalMetaFile")? + 4;
    if meta.get(gpos + 8) != Some(&b'-') {
        return Err("GlobalMetaFile GUID not where expected".into());
    }
    meta[gpos..gpos + 36].copy_from_slice(guid.as_bytes());

    for (df, what) in [(&pkg_df, "package"), (&eco_df, "economy addon"), (&addon_df, "addon"), (&nb, "builder")] {
        let s = df.serialize();
        let back = Datafile::parse(&s).map_err(|e| format!("{what}: {e}"))?;
        if back.records.len() != df.records.len() || back.records.iter().zip(&df.records).any(|(a, b)| a.id != b.id || a.body != b.body) {
            return Err(format!("{what} datafile round trip mismatch"));
        }
    }
    let entries = vec![
        OutEntry { file_id: pkg, type_hash: MOD_PACKAGE, name: format!("{mod_name}_ModPackage"), stored: pkg_df.serialize() },
        OutEntry { file_id: eco, type_hash: ECONOMY_DLC_ADDON, name: format!("{mod_name}_EconomyAddon"), stored: eco_df.serialize() },
        OutEntry { file_id: addon, type_hash: OUTFIT_DLC_ADDON, name: format!("{mod_name}_OutfitAddon"), stored: addon_df.serialize() },
        OutEntry { file_id: new_builder, type_hash: builder_type, name: format!("{builder_name}_{mod_name}"), stored: nb.serialize() },
    ];
    Ok(Slot { entries, meta, notes, builder_id: new_builder, item_id: new_item, texts })
}
