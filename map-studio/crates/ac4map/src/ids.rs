//! Ids for what a mod adds.
//!
//! The game keeps the upper half of a registered object's id in 6 bits of the object (`0xA1DCF0`: `hi << 18` into
//! bits 18..24, the flags sit above). A larger one spills into the flags, the object can't be found again when it is
//! deleted, and the next visit gets a pointer to freed memory (crash at 0x9FBEE5 on the second visit to a quest light,
//! in game 2026-12-16 with ids 0xAC4D_xxxx_xxxx). Every id in the game's forges is below 0x10_0000_0000, except two
//! kinds of file that are never unloaded (`examples/idhi.rs`).

/// What an id is for. The number is its upper half.
#[derive(Clone, Copy)]
pub enum Space {
    /// Objects added to a place, and their parts.
    Adds = 0x2A,
    /// Copies of files from other forges.
    Files = 0x2B,
    /// Quest items and goals.
    Quests = 0x2C,
    /// A world of its own.
    World = 0x2D,
    /// Missions and their parts.
    Missions = 0x2E,
    /// The parts of the chart ships steer by.
    Chart = 0x2F,
}

/// The first id of one mod in one space; 65535 follow.
pub const fn base(space: Space, tag: u16) -> u64 {
    ((space as u64) << 32) | ((tag as u64) << 16)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ids_fit_what_the_game_keeps() {
        for s in [Space::Adds, Space::Files, Space::Quests, Space::World, Space::Missions, Space::Chart] {
            let last = base(s, u16::MAX) | 0xFFFF;
            assert!(last >> 32 < 64 && last >> 32 > 0xF, "{last:#x}");
        }
    }
}
