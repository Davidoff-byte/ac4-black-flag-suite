//! A map as one small file to give away: the edit lists of the map and of the own maps its boats lead to. No game data.
use crate::{mod_name, world, Project};
use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::path::Path;

const VERSION: u32 = 1;
const MOST_MAPS: usize = 16;
pub const MOST_BYTES: usize = 8 << 20;

/// The first map is the one that was shared.
#[derive(Serialize, Deserialize)]
pub struct Shared {
    ac4map: u32,
    maps: Vec<Project>,
}

fn file(dir: &Path, key: &str) -> std::path::PathBuf {
    dir.join(format!("{key}.ac4map.json"))
}

fn load(dir: &Path, key: &str) -> Result<Project, String> {
    serde_json::from_slice(&std::fs::read(file(dir, key)).map_err(|_| format!("No saved map called “{}”.", key.trim_start_matches("Map")))?).map_err(|e| e.to_string())
}

fn leads_to(p: &Project) -> impl Iterator<Item = &str> {
    p.edits.adds.iter().filter_map(|a| a.travel.as_deref()?.strip_prefix("own:"))
}

pub fn pack(dir: &Path, name: &str) -> Result<Shared, String> {
    let mut keys = vec![mod_name(name)?];
    let mut maps = Vec::new();
    while let Some(k) = keys.get(maps.len()).cloned() {
        let p = load(dir, &k)?;
        for to in leads_to(&p) {
            let to = mod_name(to.trim_start_matches("Map"))?;
            if !keys.contains(&to) {
                keys.push(to);
            }
        }
        maps.push(p);
    }
    if maps.len() > MOST_MAPS {
        return Err("That is too many maps for one file.".into());
    }
    Ok(Shared { ac4map: VERSION, maps })
}

/// Save what is in the file. A map whose name is taken by a different one gets a number, and the boats follow.
/// Returns the saved keys, the shared map first.
pub fn unpack(dir: &Path, bytes: &[u8]) -> Result<Vec<String>, String> {
    const NOT_OURS: &str = "That isn’t a map from Map Studio.";
    if bytes.len() > MOST_BYTES {
        return Err(NOT_OURS.into());
    }
    let v: serde_json::Value = serde_json::from_slice(bytes).map_err(|_| NOT_OURS)?;
    match v.get("ac4map").and_then(|v| v.as_u64()) {
        None => return Err(NOT_OURS.into()),
        Some(n) if n > VERSION as u64 => return Err("That map was made with a newer Map Studio. Update yours first.".into()),
        _ => {}
    }
    let mut s: Shared = serde_json::from_value(v).map_err(|e| format!("That map file is damaged: {e}"))?;
    if s.maps.is_empty() || s.maps.len() > MOST_MAPS {
        return Err(NOT_OURS.into());
    }
    std::fs::create_dir_all(dir).map_err(|e| e.to_string())?;
    let mut renamed: HashMap<String, String> = HashMap::new();
    for p in &mut s.maps {
        if !world::MAPS.iter().any(|m| m.0 == p.map) {
            return Err(NOT_OURS.into());
        }
        p.name = p.name.trim().chars().filter(|c| !c.is_control()).take(40).collect();
        let old = mod_name(&p.name)?;
        let same = |k: &str| load(dir, k).is_ok_and(|o| serde_json::to_value(&o).ok() == serde_json::to_value(&*p).ok());
        let (mut name, mut n) = (p.name.clone(), 1);
        while { let k = mod_name(&name)?; renamed.values().any(|v| *v == k) || file(dir, &k).exists() && !same(&k) } {
            n += 1;
            name = format!("{} {n}", p.name);
        }
        if renamed.insert(old, mod_name(&name)?).is_some() {
            return Err(NOT_OURS.into());
        }
        p.name = name;
    }
    for p in &mut s.maps {
        for t in p.edits.adds.iter_mut().filter_map(|a| a.travel.as_mut()) {
            if let Some(new) = t.strip_prefix("own:").and_then(|k| renamed.get(k)) {
                *t = format!("own:{new}");
            }
        }
    }
    let mut keys = Vec::new();
    for p in &s.maps {
        let k = mod_name(&p.name)?;
        std::fs::write(file(dir, &k), serde_json::to_vec_pretty(p).unwrap()).map_err(|e| e.to_string())?;
        keys.push(k);
    }
    Ok(keys)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn dir(n: &str) -> std::path::PathBuf {
        let d = std::env::temp_dir().join(format!("ac4map-share-{}-{n}", std::process::id()));
        let _ = std::fs::remove_dir_all(&d);
        std::fs::create_dir_all(&d).unwrap();
        d
    }
    fn put(d: &Path, name: &str, to: Option<&str>, x: f32) {
        let add = serde_json::json!({"datafile": "Cell1", "source_id": "0x1", "x": x, "y": 0.0, "z": 0.0, "travel": to});
        let p = serde_json::json!({"name": name, "map": "Havana", "edits": {"adds": [add]}});
        std::fs::write(file(d, &mod_name(name).unwrap()), p.to_string()).unwrap();
    }
    fn bytes(d: &Path, n: &str) -> Vec<u8> {
        serde_json::to_vec(&pack(d, n).unwrap()).unwrap()
    }

    #[test]
    fn brings_the_maps_its_boats_lead_to() {
        let (a, b) = (dir("a1"), dir("b1"));
        put(&a, "Dock", Some("own:MapIsle"), 1.0);
        put(&a, "Isle", Some("own:MapDock"), 2.0);
        put(&a, "Other", None, 3.0);
        assert_eq!(unpack(&b, &bytes(&a, "Dock")).unwrap(), ["MapDock", "MapIsle"]);
        assert_eq!(bytes(&a, "Dock"), bytes(&b, "Dock"));
        // Once more: the same maps are not doubled.
        assert_eq!(unpack(&b, &bytes(&a, "Dock")).unwrap(), ["MapDock", "MapIsle"]);
    }

    #[test]
    fn keeps_a_different_map_of_the_same_name() {
        let (a, b) = (dir("a2"), dir("b2"));
        put(&a, "Dock", Some("own:MapIsle"), 1.0);
        put(&a, "Isle", None, 2.0);
        put(&b, "Isle", None, 9.0);
        let before = std::fs::read(file(&b, "MapIsle")).unwrap();
        assert_eq!(unpack(&b, &bytes(&a, "Dock")).unwrap(), ["MapDock", "MapIsle2"]);
        assert_eq!(std::fs::read(file(&b, "MapIsle")).unwrap(), before);
        assert_eq!(leads_to(&load(&b, "MapDock").unwrap()).collect::<Vec<_>>(), ["MapIsle2"]);
    }

    #[test]
    fn refuses_other_files() {
        let d = dir("c");
        for b in ["", "{}", "[1]", r#"{"ac4map":1,"maps":[]}"#, r#"{"ac4map":2,"maps":[]}"#, r#"{"ac4map":1,"maps":[{"name":"X","map":"Nowhere","edits":{}}]}"#, r#"{"ac4map":1,"maps":[{"name":"../..","map":"Havana","edits":{}}]}"#] {
            assert!(unpack(&d, b.as_bytes()).is_err(), "{b}");
        }
        assert_eq!(std::fs::read_dir(&d).unwrap().count(), 0);
    }
}
