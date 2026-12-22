//! Quests of the map's own: missions the game runs itself, with its objective panel, markers, rewards and quest log.
//!
//! The game has one file with every mission of the story and the side activities. The map's forge carries its own copy
//! of that file with one more group of missions in it, so two mods that both change missions don't go together.
//! The records are written from the class layouts the game registers; how they look on disk and what was seen in the
//! running game: `docs/evidence/own-missions-2026-12-16.md`.

use std::path::Path;

use serde::{Deserialize, Serialize};

use crate::datafile::{replace_u64, Datafile, Record};
use crate::forgeout::OutEntry;
use crate::hashes::crc32;
use crate::{ids, newmap, quest};

/// The file with all missions, and its first record.
const ROOT: u64 = 0x6_69E0_9D86;
/// The map and place files goals are taken from.
pub const FROM: &str = "Havana";
const GO: (&str, u64) = ("DataBlock_SQ02M10_Havana_Body", 0x7_1583_59B5);
/// The goal of an assassin contract, and the coordinator, entity and component of the man it is about.
const KILL: (&str, u64) = ("DataBlock_ASC11_HAV_C3_T1_Body", 0x8_7C5C_D2C4);
const VICTIM: [u64; 3] = [0xD_658C_84A0, 0xD_658C_849E, 0xD_658C_849F];

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Mission {
    /// Stays with the quest for good: a save remembers by it that the quest is done.
    pub uid: u16,
    pub name: String,
    #[serde(default)]
    pub about: String,
    #[serde(default)]
    pub steps: Vec<Step>,
    /// Reales at the end.
    #[serde(default)]
    pub reward: u32,
    /// Starts when this quest is done; none starts on arrival.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub after: Option<u16>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Step {
    /// What the objective panel says.
    pub text: String,
    #[serde(flatten)]
    pub what: What,
    /// Seconds to do it in, shown on the screen; too late ends the quest.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub limit: Option<f32>,
    /// Being noticed ends the quest.
    #[serde(default, skip_serializing_if = "std::ops::Not::not")]
    pub unseen: bool,
    /// What the sky and the sea do when it starts.
    #[serde(default, skip_serializing_if = "Sky::is_empty")]
    pub sky: Sky,
}

/// Weather, hour and waves. What isn't given stays as it is.
#[derive(Debug, Clone, Default, PartialEq, Serialize, Deserialize)]
pub struct Sky {
    /// A name from [`WEATHERS`].
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub weather: Option<String>,
    /// 0 to 24.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub hour: Option<f32>,
    /// The clock stands still.
    #[serde(default, skip_serializing_if = "std::ops::Not::not")]
    pub still: bool,
    /// How rough the sea is, 0 to 12.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub sea: Option<f32>,
    /// A map of its own only, for as long as one is on it: how far away the fog is (1 is the game's, 0.1 thick).
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub fog: Option<f32>,
    /// A map of its own only: the colour of the haze, 0xRRGGBB, at every hour and in every weather.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub haze: Option<u32>,
}

impl Sky {
    pub fn is_empty(&self) -> bool {
        *self == Sky::default()
    }
    /// What a mission sets; fog and haze are in the season's own file instead ([`crate::season`]).
    pub fn by_mission(&self) -> Sky {
        Sky { fog: None, haze: None, ..self.clone() }
    }
}

/// The weathers of the game's own season (file 0x3683240DA), which every world uses. First the dry ones, then the wet, then the one after rain; the order is the season's own.
pub const WEATHERS: &[(&str, u64)] = &[("sunny", 0x3_6832_40DE), ("fog", 0x6_A96F_8141), ("rain", 0x5_F282_14CD), ("storm", 0x6_065B_965A), ("after rain", 0x8_0466_0F94)];

/// `own`: the map brings weathers with a haze of its own, under these numbers ([`crate::season::preset`]).
fn preset(name: &str, own: Option<u16>) -> Result<u64, String> {
    let id = weather(name)?;
    Ok(own.map_or(id, |tag| crate::season::preset(tag, WEATHERS.iter().position(|w| w.1 == id).unwrap())))
}

pub fn weather(name: &str) -> Result<u64, String> {
    WEATHERS.iter().find(|w| w.0 == name).map(|w| w.1).ok_or(format!("\"{name}\" is not a weather"))
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(tag = "do", rename_all = "lowercase")]
pub enum What {
    /// Be within `radius` metres of a place.
    Go {
        /// Not given while the quest is still being made.
        #[serde(default, skip_serializing_if = "Option::is_none")]
        at: Option<[f32; 3]>,
        radius: f32,
    },
    /// Let some time pass.
    Wait { seconds: f32 },
    /// Own these quest items.
    Collect { items: Vec<u16> },
    /// Kill everyone these placed guards stand for ([`crate::modmap::Add::mark`]).
    Kill {
        marks: Vec<u16>,
        /// The name over their heads.
        #[serde(default)]
        who: String,
    },
}

/// An object a step watches: which retail one it is a copy of, and where it stands.
pub struct Piece {
    pub mission: usize,
    pub step: usize,
    pub file: &'static str,
    pub like: u64,
    pub at: [f32; 3],
    /// Whose fate it is about.
    pub mark: Option<u16>,
}

/// The parts of a placed goal that its step names.
#[derive(Clone, Copy, Debug)]
pub struct Parts {
    coordinator: u64,
    entity: u64,
    component: u64,
    good: u64,
    bad: u64,
}

/// A goal, and whoever it is about.
pub type Goal = (Parts, Option<Parts>);

/// `places`: where each marked guard stands.
pub fn pieces(missions: &[Mission], places: &dyn Fn(u16) -> Option<[f32; 3]>) -> Result<Vec<Piece>, String> {
    let mut out = Vec::new();
    for (mission, q) in missions.iter().enumerate() {
        for (step, x) in q.steps.iter().enumerate() {
            match &x.what {
                What::Go { at, .. } => {
                    let at = at.ok_or_else(|| format!("\"{}\": no place is picked for \"{}\"", q.name, x.text))?;
                    out.push(Piece { mission, step, file: GO.0, like: GO.1, at, mark: None });
                }
                What::Collect { items } if items.is_empty() => return Err(format!("\"{}\": nothing is picked for \"{}\"", q.name, x.text)),
                What::Kill { marks, .. } => {
                    if marks.is_empty() {
                        return Err(format!("\"{}\": nobody is picked for \"{}\"", q.name, x.text));
                    }
                    for m in marks {
                        let at = places(*m).ok_or_else(|| format!("\"{}\": someone picked for \"{}\" is no longer on the map", q.name, x.text))?;
                        out.push(Piece { mission, step, file: KILL.0, like: KILL.1, at, mark: Some(*m) });
                    }
                }
                _ => {}
            }
        }
    }
    Ok(out)
}

fn find(body: &[u8], class: &str) -> Vec<usize> {
    let h = crc32(class).to_le_bytes();
    (13..body.len().saturating_sub(4)).filter(|&o| body[o..o + 4] == h).collect()
}
fn id_at(b: &[u8], o: usize) -> u64 {
    u64::from_le_bytes(b[o..o + 8].try_into().unwrap())
}

/// Make the parts of a copied coordinator ones that others can name, and say which they are. The game only files a part
/// under its id when the byte before the id is 1; in retail that is so for exactly the parts that something names, and
/// a goal without it was never switched on (read in the running game, 2026-12-16).
pub fn name(body: &mut [u8], entity: u64) -> Result<Parts, String> {
    let (component, coordinator, outputs) = (find(body, "GameplayCoordinatorComponent"), find(body, "GameplayCoordinator"), find(body, "GameplayCoordinatorOutput"));
    let ([c], [k], [_, _, _, good, bad, ..]) = (&component[..], &coordinator[..], &outputs[..]) else { return Err("not a goal I know".into()) };
    for o in [c, k] {
        if ![[4, 0], [0, 1]].contains(&[body[o - 10], body[o - 9]]) {
            return Err("not a goal I know".into());
        }
        body[o - 10..o - 8].copy_from_slice(&[0, 1]);
    }
    // Not there before a quest asks for them: the component's first byte, 0 on the targets of the game's own contracts.
    body[c + 4] = 0;
    body[good - 9] = 1;
    body[bad - 9] = 1;
    Ok(Parts { coordinator: id_at(body, k - 8), entity, component: id_at(body, c - 8), good: id_at(body, good - 8), bad: id_at(body, bad - 8) })
}

/// Make the copy of a goal fit `step`. `victim`: who it is about, `who`: the number of their name's text.
pub fn fit(body: &mut Vec<u8>, entity: u64, step: &Step, victim: Option<Parts>, who: u32) -> Result<Parts, String> {
    let unknown = "not a goal I know";
    // It belongs to a layer of its retail mission (`DataLayerAction`: class, handle); here it is simply there.
    for o in find(body, "DataLayerAction") {
        body[o + 5..o + 13].fill(0);
    }
    if let What::Go { radius, .. } = step.what {
        // `TriggerZone`: class, owner handle, u32 type (1: ball), center, radius.
        let z = *find(body, "TriggerZone").first().ok_or(unknown)?;
        if body[z + 13..z + 17] != [1, 0, 0, 0] {
            return Err(unknown.into());
        }
        body[z + 33..z + 37].copy_from_slice(&radius.clamp(1.0, 200.0).to_le_bytes());
    }
    if let Some(v) = victim {
        for (old, new) in VICTIM.into_iter().zip([v.coordinator, v.entity, v.component]) {
            if replace_u64(body, old, new) != 1 {
                return Err(unknown.into());
            }
        }
        // The icon's data: class, 3, the mission it belongs to, ..., then the name as a text.
        let m = *find(body, "MapIconMetaDataMission").first().ok_or(unknown)?;
        let t = find(body, "UIString").into_iter().find(|t| *t > m).ok_or(unknown)?;
        body[m + 6..m + 14].fill(0);
        body[t + 4..t + 8].copy_from_slice(&int(who));
        // Losing sight of them fails the contract: class, 1, distance to warn at, distance to fail at.
        let d = *find(body, "GcLSrvDistanceMonitor").first().ok_or(unknown)?;
        body[d + 8..d + 12].copy_from_slice(&1e6f32.to_le_bytes());
        body[d + 12..d + 16].copy_from_slice(&2e6f32.to_le_bytes());
        // The marker waits for another goal of the contract (`CoordinatorOutputCondition`, a reference in place); here nothing.
        let c = *find(body, "CoordinatorOutputCondition").first().ok_or(unknown)?;
        let w = *find(body, "GameplayCoordinatorOutputWrapper").first().ok_or(unknown)?;
        if body[c - 10..c - 8] != [4, 0] || w != c + 12 || body[w + 4] != 0 || body[w + 13] != 3 {
            return Err(unknown.into());
        }
        body.splice(c - 10..w + 13, [3]);
    }
    name(body, entity)
}

/// Writes objects the way the game's files hold them.
struct Out<'a> {
    next: u64,
    end: u64,
    say: &'a mut dyn FnMut(&str) -> u32,
    /// The map's tag when its weathers are its own.
    weathers: Option<u16>,
}
type Bytes = Vec<u8>;

fn cat(parts: &[&[u8]]) -> Bytes {
    parts.concat()
}
fn int(v: u32) -> [u8; 4] {
    v.to_le_bytes()
}
/// A reference to something that may not be loaded.
fn handle(id: u64) -> Bytes {
    cat(&[&[0], &id.to_le_bytes()])
}
/// An object written in place of a reference to it.
fn inside(object: Bytes) -> Bytes {
    cat(&[&[0], &object])
}
fn list(items: &[Bytes]) -> Bytes {
    cat(&[&int(items.len() as u32), &items.concat()])
}

const NONE: &[u8] = &[3];

impl Out<'_> {
    fn id(&mut self) -> Result<u64, String> {
        self.next += 1;
        if self.next > self.end { Err("a quest has too many parts".into()) } else { Ok(self.next - 1) }
    }
    /// An object without an owner of its own.
    fn plain(&mut self, class: &str, body: &[u8]) -> Result<Bytes, String> {
        Ok(cat(&[&self.id()?.to_le_bytes(), &int(crc32(class)), body]))
    }
    fn managed(&mut self, class: &str, body: &[u8]) -> Result<Bytes, String> {
        Ok(cat(&[&[1], &self.plain(class, body)?]))
    }
    /// A line of text, by its number in the map's own text file.
    fn text(&mut self, t: &str) -> Result<Bytes, String> {
        let n = if t.trim().is_empty() { u32::MAX } else { (self.say)(t.trim()) };
        self.plain("UIString", &cat(&[&int(n), &int(0)]))
    }
    /// `again`: also when the quest starts again from a checkpoint.
    fn action(&mut self, class: &str, again: bool, inner: &[u8]) -> Result<Bytes, String> {
        Ok(inside(self.plain(class, &cat(&[&[0], &int(0), &[1, again as u8, 0], inner]))?))
    }
    fn change(&mut self, class: &str, body: &[&[u8]]) -> Result<Bytes, String> {
        let a = self.managed(&format!("Action{class}"), &cat(&[&int(1), &cat(body)]))?;
        self.action(&format!("MissionAction{class}"), true, &a)
    }
    fn sky(&mut self, s: &Sky) -> Result<Vec<Bytes>, String> {
        let mut out = Vec::new();
        if let Some(w) = &s.weather {
            // Smooth, at once, and no other weather by chance.
            out.push(self.change("WeatherPreset", &[&handle(preset(w, self.weathers)?), &[0, 1, 1]])?);
        }
        if s.hour.is_some() || s.still {
            // Set the hour, the hour, set whether it stands still, does it; no latest hour; normal speed.
            out.push(self.change("TimeOfDay", &[&[s.hour.is_some() as u8], &s.hour.unwrap_or(0.0).rem_euclid(24.0).to_le_bytes(), &[1, s.still as u8, 0, 0], &int(0), &[0], &1f32.to_le_bytes()])?);
        }
        if let Some(b) = s.sea {
            out.push(self.change("SetBeaufortLevel", &[&b.clamp(0.0, 12.0).to_le_bytes()])?);
        }
        Ok(out)
    }
    /// What ends the quest badly while one of its steps is going on.
    fn fails(&mut self, me: u64, step: u64, limit: Option<f32>, unseen: bool) -> Result<Vec<Bytes>, String> {
        let owner = cat(&[&[1], &me.to_le_bytes()]);
        let mut out = Vec::new();
        for (class, more, why) in [
            limit.map(|s| ("MissionDisplayedTimerCondition", cat(&[&s.max(1.0).to_le_bytes(), &int(0), &[1, 0, 1]]), "Time is up")),
            unseen.then(|| ("MissionPlayerStealthCondition", vec![], "You were seen")),
        ].into_iter().flatten() {
            let (me, one, two) = (self.id()?, self.id()?, self.id()?);
            let c = self.plain(class, &cat(&[&owner, &[0], &one.to_le_bytes(), &more]))?;
            let all = self.plain("MissionConditionOperatorAll", &cat(&[&[2], &me.to_le_bytes(), &list(&[inside(c)])]))?;
            let when = cat(&[&me.to_le_bytes(), &int(crc32("MissionConstraintConditionGroup")), &owner, &[0], &two.to_le_bytes(), &int(1), &inside(all)]);
            let (say, why, three) = (self.text("")?, self.text(why)?, self.id()?);
            out.push(inside(self.plain("MissionConstraint", &cat(&[
                &owner, &three.to_le_bytes(), &say, &int(0), &int(0), &int(0), &int(1), &3f32.to_le_bytes(), &[0],
                &[1], &step.to_le_bytes(), NONE, &[1], &step.to_le_bytes(), NONE, &[0], &inside(when), &[1], &why, &[0], &int(0), &[0],
            ]))?));
        }
        Ok(out)
    }
    /// A line in the objective panel.
    fn objective(&mut self, line: &str, done: bool) -> Result<Bytes, String> {
        let texts = [self.text("")?, self.text(line)?, self.text(line)?, self.text("")?].concat();
        // Type 1, where 1, no date, then kind, variables, container, update, status; no mission, 7 s, two variables.
        let body = cat(&[&int(1), &int(1), &handle(0), &int(0), &int(0), &int(0), &int(0), &int(done as u32), &handle(0), &7f32.to_le_bytes(), &int(0), &int(0), &texts, &int(12), NONE, &[0], &handle(0), &handle(0), &int(0)]);
        let a = self.managed("ActionAFSMessage", &body)?;
        self.action("MissionActionAFSMessage", !done, &a)
    }
    fn money(&mut self, n: u32) -> Result<Bytes, String> {
        let body = cat(&[&int(1), &int(1), &[0; 9], &int(2), &int(1), &[0], &int(n), &int(0)]);
        let a = self.managed("ActionMoney", &body)?;
        self.action("MissionActionPlayerMoney", false, &a)
    }
    /// What every step starts with: its name, and what happens when it starts and when it is done.
    fn step(&mut self, name: &str, going: &[Bytes], done: &[Bytes]) -> Result<Bytes, String> {
        let pack = self.managed("MissionStepActionPack", &cat(&[&int(0), &list(going), &list(done)]))?;
        Ok(cat(&[&int(name.len() as u32), name.as_bytes(), &[0], &[0, 0], NONE, &inside(pack), &handle(0)]))
    }
    /// Steps one after the other.
    fn steps(&mut self, name: &str, steps: Vec<Bytes>) -> Result<Bytes, String> {
        let me = self.id()?;
        let head = self.step(name, &[], &[])?;
        let order = self.plain("MissionStepSequenceScheduler", &cat(&[&[1], &me.to_le_bytes()]))?;
        let steps: Vec<Bytes> = steps.into_iter().map(inside).collect();
        Ok(cat(&[&[1], &me.to_le_bytes(), &int(crc32("MissionStepGroup")), &head, &int(1), &[0], &inside(order), &list(&steps)]))
    }
    /// The one to kill is only there while this step goes on, so nobody can kill them before it: the step
    /// that puts them there has no outputs to wait for, and the one that watches them ends both.
    fn hunt(&mut self, goal: &Parts, them: &Parts, going: &[Bytes], done: &[Bytes]) -> Result<Bytes, String> {
        let head = self.step("Target", &[], &[])?;
        let come = self.managed("MissionStepCoordinator", &cat(&[&head, &list(&[handle(them.coordinator)]), &int(3), &int(3), &handle(them.entity), &handle(them.component), &handle(0), &handle(0)]))?;
        let watch = self.watch(goal, &[], &[])?;
        self.group("Kill", "MissionStepGroupOperatorAny", vec![come, watch], going, done)
    }
    /// Steps side by side, done when all are.
    fn together(&mut self, name: &str, steps: Vec<Bytes>, going: &[Bytes], done: &[Bytes]) -> Result<Bytes, String> {
        self.group(name, "MissionStepGroupOperatorAll", steps, going, done)
    }
    fn group(&mut self, name: &str, until: &str, steps: Vec<Bytes>, going: &[Bytes], done: &[Bytes]) -> Result<Bytes, String> {
        let me = self.id()?;
        let head = self.step(name, going, done)?;
        let owner = cat(&[&[1], &me.to_le_bytes()]);
        let all = self.plain(until, &owner)?;
        let order = self.plain("MissionStepConcurrentScheduler", &cat(&[&owner, &int(1), &inside(all)]))?;
        let steps: Vec<Bytes> = steps.into_iter().map(inside).collect();
        Ok(cat(&[&owner, &int(crc32("MissionStepGroup")), &head, &int(1), &[0], &inside(order), &list(&steps)]))
    }
    fn wait(&mut self, seconds: f32, going: &[Bytes], done: &[Bytes]) -> Result<Bytes, String> {
        let head = self.step("Wait", going, done)?;
        self.managed("MissionStepDelay", &cat(&[&head, &int(0), &seconds.max(0.1).to_le_bytes()]))
    }
    fn watch(&mut self, p: &Parts, going: &[Bytes], done: &[Bytes]) -> Result<Bytes, String> {
        let head = self.step("Goal", going, done)?;
        self.managed("MissionStepCoordinator", &cat(&[&head, &list(&[handle(p.coordinator)]), &int(4), &int(4), &handle(p.entity), &handle(p.component), &handle(p.good), &handle(p.bad)]))
    }
    fn goal(&mut self, (goal, them): &Goal, going: &[Bytes], done: &[Bytes]) -> Result<Bytes, String> {
        match them {
            Some(t) => self.hunt(goal, t, going, done),
            None => self.watch(goal, going, done),
        }
    }
    fn collect(&mut self, items: &[u64], going: &[Bytes], done: &[Bytes]) -> Result<Bytes, String> {
        let head = self.step("Collect", going, done)?;
        let items: Vec<Bytes> = items.iter().map(|i| handle(*i)).collect();
        self.managed("MissionStepCollectible", &cat(&[&head, &list(&items)]))
    }
    /// "These missions are done", for `owner` (a mission, or nobody).
    fn all_done(&mut self, owner: Option<u64>, missions: &[u64]) -> Result<Bytes, String> {
        let owner = owner.map_or(NONE.to_vec(), |o| cat(&[&[1], &o.to_le_bytes()]));
        let me = self.id()?;
        let mut each = Vec::new();
        for m in missions {
            each.push(inside(self.plain("MissionStateCondition", &cat(&[&owner, &[0], &handle(*m), &int(6)]))?));
        }
        let all = self.plain("MissionConditionOperatorAll", &cat(&[&[2], &me.to_le_bytes(), &list(&each)]))?;
        Ok(inside(cat(&[&me.to_le_bytes(), &int(crc32("MissionConditionGroup")), &owner, &[0], &int(1), &inside(all)])))
    }
    fn mission(&mut self, q: &Mission, me: u64, group: u64, parts: &dyn Fn(usize) -> Vec<Goal>, after: &[u64], item: &dyn Fn(u16) -> u64) -> Result<Bytes, String> {
        let mut steps = Vec::new();
        for (i, s) in q.steps.iter().enumerate() {
            let mut going = if s.text.trim().is_empty() { vec![] } else { vec![self.objective(&s.text, false)?] };
            going.extend(self.sky(&s.sky)?);
            let mut done = if s.text.trim().is_empty() { vec![] } else { vec![self.objective(&s.text, true)?] };
            if i + 1 == q.steps.len() && q.reward > 0 {
                done.push(self.money(q.reward)?);
            }
            if i + 1 == q.steps.len() && q.steps.iter().any(|s| !s.sky.is_empty()) {
                // Weather and clock go their own way again.
                done.push(self.change("FreezeRandomWeather", &[&[0]])?);
                done.push(self.change("TimeOfDay", &[&[0], &int(0), &[1, 0, 0, 0], &int(0), &[0], &1f32.to_le_bytes()])?);
            }
            steps.push(match &s.what {
                What::Wait { seconds } => self.wait(*seconds, &going, &done)?,
                What::Go { .. } | What::Kill { .. } => match &parts(i)[..] {
                    [] => return Err("a goal is missing".into()),
                    [one] => self.goal(one, &going, &done)?,
                    many => {
                        let each = many.iter().map(|p| self.goal(p, &[], &[])).collect::<Result<Vec<_>, _>>()?;
                        self.together("All", each, &going, &done)?
                    }
                },
                What::Collect { items } => self.collect(&items.iter().map(|i| item(*i)).collect::<Vec<_>>(), &going, &done)?,
            });
        }
        let mut fails = Vec::new();
        for (i, s) in q.steps.iter().enumerate() {
            fails.extend(self.fails(me, id_at(&steps[i], 1), s.limit, s.unseen)?);
        }
        let world = newmap::FREE_WORLDS[0].1;
        let (name, about) = (self.text(&q.name)?, self.text(&q.about)?);
        let unlock = self.all_done(Some(me), after)?;
        // Nothing may be shown before the map is there.
        let wait = self.wait(6.0, &[], &[])?;
        let (intro, body) = (self.steps("Intro", vec![wait])?, self.steps("Body", steps)?);
        let pack = self.managed("MissionActionPack", &[0; 20])?;
        let context = self.plain("WorldContext", &cat(&[&int(0), &handle(world), &int(0)]))?;
        Ok(cat(&[
            &[1], &me.to_le_bytes(), &int(crc32("Mission")), &[1], &group.to_le_bytes(), &name, &about, &unlock,
            &inside(intro), &handle(0), &inside(body), &handle(0), &handle(0), &list(&fails), &inside(pack), &handle(world), &context,
            // Saves when done, starts over when the player leaves; no "memory sync" screen, which is for the story.
            &[0, 0, 1, 1, 0, 0, 0, 1, 0], &handle(0),
        ]))
    }
}

/// The quest that sets the hour when the player arrives. It never ends, so it starts again on every visit.
pub fn arrival(sky: &Sky) -> Mission {
    let step = |seconds, sky: Sky| Step { text: String::new(), what: What::Wait { seconds }, limit: None, unseen: false, sky };
    Mission { uid: ARRIVAL, name: String::new(), about: String::new(), steps: vec![step(1.0, sky.clone()), step(1e7, Sky::default())], reward: 0, after: None }
}
pub const ARRIVAL: u16 = 14;

/// The game's mission file with these missions in it. `say` files a line of text and gives its number.
pub fn file(game: &Path, tag: u16, missions: &[Mission], parts: &dyn Fn(usize, usize) -> Vec<Goal>, item: &dyn Fn(u16) -> u64, own_weathers: bool, say: &mut dyn FnMut(&str) -> u32) -> Result<OutEntry, String> {
    let weathers = own_weathers.then_some(tag);
    let unknown = "the missions of this game version are not what I know";
    let base = ids::base(ids::Space::Missions, tag);
    let id_of = |uid: u16| base | ((uid as u64 + 1) << 12);
    for (i, q) in missions.iter().enumerate() {
        if q.uid > ARRIVAL || missions[..i].iter().any(|o| o.uid == q.uid) {
            return Err("a map can have 14 quests".into());
        }
        if q.steps.is_empty() {
            return Err(format!("the quest \"{}\" has no steps yet", q.name));
        }
        if q.after.is_some_and(|a| a == q.uid || !missions.iter().any(|o| o.uid == a)) {
            return Err(format!("the quest \"{}\" waits for a quest that isn't there", q.name));
        }
    }
    let (class, raw) = quest::read(&game.join("DataPC.forge"), ROOT)?;
    let mut d = Datafile::parse(&raw)?;
    let like = |d: &Datafile, c: &str| d.records.iter().find(|r| r.class == crc32(c)).cloned().ok_or(unknown.to_string());
    let (like_mission, like_group) = (like(&d, "Mission")?, like(&d, "MissionGroup")?);
    // The root's list: u32 count, then `01 00 id` each; further on the context all groups share.
    let root = &mut d.records[0];
    let n = u32::from_le_bytes(root.body.get(13..17).ok_or(unknown)?.try_into().unwrap()) as usize;
    let end = 17 + 10 * n;
    if root.id != ROOT || root.body.len() < end + 18 || root.body[end + 14..end + 18] != int(crc32("MissionContext")) {
        return Err(unknown.into());
    }
    let context = id_at(&root.body, end + 6);
    let group = base | 1;
    root.body[13..17].copy_from_slice(&int(n as u32 + 1));
    root.body.splice(end..end, cat(&[&[1, 0], &group.to_le_bytes()]));
    let mut o = Out { next: base | 2, end: base | 0xFFF, say, weathers };
    let (unlock, complete) = (o.all_done(None, &[])?, o.all_done(None, &missions.iter().map(|q| id_of(q.uid)).collect::<Vec<_>>())?);
    let pack = o.managed("MissionGroupActionPack", &[0; 12])?;
    let all: Vec<Bytes> = missions.iter().map(|q| cat(&[&[1, 0], &id_of(q.uid).to_le_bytes()])).collect();
    // History track 1: beside the story, not part of it.
    let body = cat(&[&[1], &group.to_le_bytes(), &int(crc32("MissionGroup")), &[1], &ROOT.to_le_bytes(), &[2], &context.to_le_bytes(), &int(1), &unlock, &complete, &inside(pack), &list(&all)]);
    d.records.push(Record { id: group, name: format!("AC4Map_{tag:04X}"), body, table_extra: vec![], ..like_group });
    for (m, q) in missions.iter().enumerate() {
        let me = id_of(q.uid);
        let mut o = Out { next: me + 1, end: me | 0xFFF, say: o.say, weathers };
        let after: Vec<u64> = q.after.iter().map(|a| id_of(*a)).collect();
        let body = o.mission(q, me, group, &|s| parts(m, s), &after, item)?;
        d.records.push(Record { id: me, name: format!("AC4Map_{tag:04X}_{}", q.uid), body, table_extra: vec![], ..like_mission.clone() });
    }
    Ok(OutEntry { file_id: ROOT, type_hash: class, name: "AssassinsCreed_BlackFlag".into(), stored: d.serialize() })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_quest_reads_as_people_write_it() {
        let q: Mission = serde_json::from_str(r#"{"uid":0,"name":"Home","reward":500,"steps":[{"text":"Go to the beach","do":"go","at":[1,2,3],"radius":10},{"text":"","do":"wait","seconds":4}]}"#).unwrap();
        assert!(matches!(q.steps[0].what, What::Go { radius, .. } if radius == 10.0));
        assert_eq!(pieces(&[q], &|_| None).unwrap().len(), 1);
    }
}
