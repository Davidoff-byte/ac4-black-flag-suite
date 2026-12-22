//! A season of a map's own: the one weather it always has, how far away its fog is, the colour of its haze.
//!
//! Every world uses `GEN_Default_Season` (file 0x3683240DA). It holds five `WeatherPreset`s, each with a
//! `PropertyControllerData` of curves over the day, and one `WorldAmbiance` with the `WorldFog` block. Where the values
//! are was read from the files and the game's code 2026-12-22 (docs/evidence/map-weather-as-data-2026-12-22.md):
//! - the season's ambiance is copied into the live one when the season changes, the fog's distance multiplier with it. No
//!   weather has a curve for the multiplier, so what stands there stays;
//! - the two haze colours come from the weather's curves, never from the fog block.
//!
//! What is changed gets ids of its own, and so does whatever leads there: under the game's ids the game could keep using
//! records it already has loaded.

use crate::datafile::Datafile;
use crate::mission::{self, Sky};
use crate::ids;
use std::collections::BTreeMap;

const WORLD_FOG: u32 = 0xACF7_3D89;
/// From the fog block's class number: near, far and the distance multiplier.
const FOG_NEAR: usize = 30;
const FOG_FAR: usize = 34;
const FOG_MULTIPLIER: usize = 38;
/// `FogSunBackTint` and `FogSunFrontTint`.
const HAZE: [u32; 2] = [0xF190_C29C, 0x3275_6A20];
/// From a colour curve's property number to its count of points.
const CURVE: usize = 106;
/// The day in a curve's times: 120 an hour.
const DAY: u16 = 2880;

/// The id a map's own copy of the season's weather `i` has.
pub fn preset(tag: u16, i: usize) -> u64 {
    ids::base(ids::Space::World, tag) | (0xF010 + i as u64)
}

fn u16_at(b: &[u8], o: usize) -> Option<u16> {
    Some(u16::from_le_bytes(b.get(o..o + 2)?.try_into().ok()?))
}
fn f32_at(b: &[u8], o: usize) -> Option<f32> {
    Some(f32::from_le_bytes(b.get(o..o + 4)?.try_into().ok()?))
}
fn find(b: &[u8], n: u32) -> Vec<usize> {
    b.windows(4).enumerate().filter(|w| w.1 == n.to_le_bytes()).map(|w| w.0).collect()
}

/// Where the colours of a curve stand, and how many: u16 count, as many u16 times going up, then as many rgba.
fn colours(b: &[u8], property: u32) -> Option<(usize, usize)> {
    let [at] = find(b, property)[..] else { return None };
    // counted from the property number's first byte or from its end
    [CURVE, CURVE + 4].into_iter().find_map(|o| {
        let n = u16_at(b, at + o)? as usize;
        let times: Vec<u16> = (0..n).map(|k| u16_at(b, at + o + 2 + 2 * k)).collect::<Option<_>>()?;
        let first = at + o + 2 + 2 * n;
        let sane = (1..=200).contains(&n)
            && times.windows(2).all(|t| t[0] < t[1])
            && *times.last()? <= DAY
            && (0..4 * n).all(|k| f32_at(b, first + 4 * k).is_some_and(|v| (0.0..=16.0).contains(&v)));
        sane.then_some((first, n))
    })
}

/// How far away the fog of an ambiance is.
fn set_fog(b: &mut [u8], far: f32) -> Result<(), String> {
    let unknown = || "the season's fog is not where I know it".to_string();
    let [at] = find(b, WORLD_FOG)[..] else { return Err(unknown()) };
    let v = |o| f32_at(b, at + o).ok_or_else(unknown);
    if v(FOG_NEAR)? != 0.0 || v(FOG_FAR)? != 2000.0 || v(FOG_MULTIPLIER)? != 1.0 {
        return Err(unknown());
    }
    b[at + FOG_MULTIPLIER..at + FOG_MULTIPLIER + 4].copy_from_slice(&far.clamp(0.01, 10.0).to_le_bytes());
    Ok(())
}

/// One haze colour at every hour.
fn set_haze(b: &mut [u8], rgb: u32) -> Result<(), String> {
    let c: Vec<u8> = [16, 8, 0].iter().flat_map(|s| (((rgb >> s) & 255) as f32 / 255.0).to_le_bytes()).collect();
    for p in HAZE {
        let (first, n) = colours(b, p).ok_or("a weather's haze is not where I know it")?;
        for k in 0..n {
            b[first + 16 * k..first + 16 * k + 12].copy_from_slice(&c);
        }
    }
    Ok(())
}

/// The season's list of weathers: where its chances stand, and the five ids.
fn weathers(b: &[u8]) -> Result<(usize, usize, [u64; 5]), String> {
    let unknown = "the weathers are not what I know";
    let known = [15u32, 100, 100, 5, 80, 19, 30, 70, 100, 5].map(u32::to_le_bytes).concat();
    let at = b.windows(known.len()).position(|w| w == known).ok_or(unknown)?;
    let list = at + known.len();
    if b.len() <= list + 59 {
        return Err(unknown.into());
    }
    let ids = [0, 1, 2, 3, 4].map(|i| u64::from_le_bytes(b[list + 2 + 10 * i..list + 10 + 10 * i].try_into().unwrap()));
    Ok((at, list, ids))
}

/// Give the season file what `sky` asks for. `renumbered` gets the ids of the records that are the map's own now; the
/// caller puts them in everywhere.
pub fn change(d: &mut Datafile, sky: &Sky, tag: u16, renumbered: &mut BTreeMap<u64, u64>, log: &mut Vec<String>) -> Result<(), String> {
    let (at, list, presets) = weathers(&d.records[0].body)?;
    if let Some(weather) = &sky.weather {
        // The game's has three kinds of weather, one after the other: dry (sun, fog), wet (rain, storm), after the rain.
        // Each has a chance in 100 to go on to the next kind, each weather a chance within its kind. The others stay in,
        // because a quest can ask for them.
        let one = mission::weather(weather)?;
        let i = presets.iter().position(|p| *p == one).ok_or("the weathers are not what I know")?;
        let b = &mut d.records[0].body;
        let kinds = [0..2, 2..4, 4..5];
        let kind = kinds.iter().position(|k| k.contains(&i)).unwrap();
        b[at + 4 * kind..at + 4 * kind + 4].copy_from_slice(&0u32.to_le_bytes());
        for j in kinds[kind].clone() {
            b[at + 16 + 4 * j..at + 20 + 4 * j].copy_from_slice(&(if i == j { 100u32 } else { 0 }).to_le_bytes());
        }
        // What it starts with.
        b[list + 51..list + 59].copy_from_slice(&one.to_le_bytes());
        log.push(format!("the weather is always \"{weather}\""));
    }
    let season = d.records[0].id;
    let mut own: Vec<u64> = Vec::new();
    if let Some(far) = sky.fog {
        let mut n = 0;
        for r in d.records.iter_mut().filter(|r| r.id != season && !find(&r.body, WORLD_FOG).is_empty()) {
            set_fog(&mut r.body, far)?;
            own.push(r.id);
            n += 1;
        }
        if n != 1 {
            return Err(format!("the season has {n} fogs, not one"));
        }
        log.push(format!("the fog is at {far} of the game's distance"));
    }
    if let Some(rgb) = sky.haze {
        let mut n = 0;
        for r in d.records.iter_mut().filter(|r| r.id != season && HAZE.iter().all(|p| colours(&r.body, *p).is_some())) {
            set_haze(&mut r.body, rgb)?;
            own.push(r.id);
            n += 1;
        }
        if n != presets.len() {
            return Err(format!("{n} of the season's {} weathers have a haze where I know it", presets.len()));
        }
        log.push(format!("the haze is {rgb:06X} in all {n} weathers"));
    }
    // Whatever leads to a changed record, up to the season.
    loop {
        let more: Vec<u64> = d.records.iter()
            .filter(|r| r.id != season && !own.contains(&r.id) && r.body.windows(8).any(|w| own.contains(&u64::from_le_bytes(w.try_into().unwrap()))))
            .map(|r| r.id).collect();
        if more.is_empty() {
            break;
        }
        own.extend(more);
    }
    if sky.haze.is_some() && !presets.iter().all(|p| own.contains(p)) {
        return Err("a weather does not lead to its own haze".into());
    }
    let mut next = 0xF020;
    for id in own {
        let new = match presets.iter().position(|p| *p == id) {
            Some(i) => preset(tag, i),
            None => {
                next += 1;
                if next > 0xF0FF {
                    return Err("too much of the season hangs together".into());
                }
                ids::base(ids::Space::World, tag) | (next - 1)
            }
        };
        renumbered.insert(id, new);
    }
    Ok(())
}

/// Other files can hold a copy of a changed record (the world file has the sunny weather's curves). They get the same
/// number, so they must get the same values: which copy the game keeps is not known.
pub fn change_copy(d: &mut Datafile, sky: &Sky, renumbered: &BTreeMap<u64, u64>) -> Result<usize, String> {
    let mut n = 0;
    for r in d.records.iter_mut().filter(|r| renumbered.contains_key(&r.id)) {
        if let Some(far) = sky.fog.filter(|_| !find(&r.body, WORLD_FOG).is_empty()) {
            set_fog(&mut r.body, far)?;
            n += 1;
        }
        if let Some(rgb) = sky.haze.filter(|_| HAZE.iter().all(|p| colours(&r.body, *p).is_some())) {
            set_haze(&mut r.body, rgb)?;
            n += 1;
        }
    }
    Ok(n)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn curve(property: u32, times: &[u16]) -> Vec<u8> {
        let mut b = property.to_le_bytes().to_vec();
        b.resize(CURVE, 0xEE);
        b.extend((times.len() as u16).to_le_bytes());
        b.extend(times.iter().flat_map(|t| t.to_le_bytes()));
        b.extend(times.iter().flat_map(|_| [0.5f32, 0.25, 0.75, 1.0]).flat_map(f32::to_le_bytes));
        b
    }

    #[test]
    fn a_haze_goes_into_every_point_of_both_curves() {
        let mut b = [vec![7; 13], curve(HAZE[0], &[0, 720, 2880]), curve(HAZE[1], &[0, 1440])].concat();
        let was = b.clone();
        set_haze(&mut b, 0xFF8000).unwrap();
        for (p, n) in [(HAZE[0], 3), (HAZE[1], 2)] {
            let (first, m) = colours(&b, p).unwrap();
            assert_eq!(m, n);
            for k in 0..n {
                let v: Vec<f32> = (0..4).map(|c| f32_at(&b, first + 16 * k + 4 * c).unwrap()).collect();
                assert_eq!(v, [1.0, 128.0 / 255.0, 0.0, 1.0]);
            }
        }
        assert_eq!(b.len(), was.len());
        assert_eq!(b.iter().zip(&was).filter(|(a, b)| a != b).count() <= 5 * 12, true);
    }

    #[test]
    fn a_copy_elsewhere_gets_the_same_haze() {
        let rec = |id| crate::datafile::Record { id, body: [curve(HAZE[0], &[0]), curve(HAZE[1], &[0, 1440])].concat(), class: 0, name: String::new(), name_len_raw: 0, prefix: vec![], table_extra: vec![] };
        let mut d = Datafile { records: vec![rec(5), rec(6)], prefetch: vec![] };
        let sky = Sky { haze: Some(0xFF0000), ..Default::default() };
        assert_eq!(change_copy(&mut d, &sky, &BTreeMap::from([(5, 50)])).unwrap(), 1);
        assert_ne!(d.records[0].body, d.records[1].body);
        let mut same = rec(5).body;
        set_haze(&mut same, 0xFF0000).unwrap();
        assert_eq!(d.records[0].body, same);
    }

    #[test]
    fn a_curve_that_looks_wrong_is_refused() {
        let mut b = curve(HAZE[0], &[0, 720, 700]);
        assert!(colours(&b, HAZE[0]).is_none());
        assert!(set_haze(&mut b, 0).is_err());
    }

    #[test]
    fn the_fog_block_as_read_from_the_file() {
        let mut b = vec![0u8; 5];
        b.extend(WORLD_FOG.to_le_bytes());
        b.resize(5 + FOG_NEAR, 9);
        b.extend([0.0f32, 2000.0, 1.0, 5.0].iter().flat_map(|v| v.to_le_bytes()));
        set_fog(&mut b, 0.1).unwrap();
        assert_eq!(f32_at(&b, 5 + FOG_MULTIPLIER), Some(0.1));
        assert!(set_fog(&mut b, 0.1).is_err());
    }
}
