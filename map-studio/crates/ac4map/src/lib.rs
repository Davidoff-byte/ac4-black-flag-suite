//! AC4MAP — an offline map editor for Assassin's Creed IV Black Flag (retail 2013, PC, AnvilNext).
//!
//! **Target:** this edits the **retail game** (`AC4BFSP.exe`, 45,056,040 B, and its `.forge` files
//! in `D:\SteamLibrary\...`). It is not an editor for any rewrite.
//!
//! # Layering (see `docs/ARCHITECTURE.md`)
//!
//! ```text
//!   ui / viewport    interactive editing (chosen later — see D-013)
//!   ac4map::world    DOCUMENT MODEL: edits, undo/redo, validity, authored-vs-generated
//!   ac4map::write    LZO1X compressor + container/forge serializer   <-- the only new format work
//!   bf_assets        retail-install reader: forge v27, containers, entities, cells, collision
//!   ac4map::layout   INDEPENDENT byte-level parser, for the checks bf_assets does not perform
//!   ac4map::oracle   the phase gates, as data
//! ```
//!
//! # Why there are two parsers, deliberately
//!
//! [`layout`] exists because `bf_assets::container::decode_container` **skips the Adler-32 without
//! verifying it** and exposes no block table or container offsets (`CLAIMS.md` C52). The phase-0
//! oracles check exactly that gap, so they are additive rather than a re-run of the same arithmetic.
//! It also gives us a second implementation to disagree with — which is how a shared bug gets caught.
//!
//! # Hard rules
//!
//! * **Read-only until the read model round-trips** (`docs/DECISIONS.md` D-003). Nothing here may
//!   write to a forge, a game directory, or a game file before the oracles pass.
//! * **The reading and editing core must be drivable headlessly** — no UI dependency in this crate
//!   (D-002 as amended by D-013). This crate has no UI dependencies at all.
//! * **No absolute paths outside [`paths`]** (D-008).
//! * **The game install is read-only. Always.** See [`paths::is_game_path`].

pub mod chart;
pub mod adler;
/// Datafile record editing and the mod-forge writer, shared with AC4 Outfit Studio (one source, two users).
#[path = "../../../../outfit-studio/src/datafile.rs"]
pub mod datafile;
pub mod edit;
pub mod entity;
pub mod error;
#[path = "../../../../outfit-studio/src/forgeout.rs"]
pub mod forgeout;
pub mod hashes;
pub mod layout;
pub mod mapscreen;
pub mod minimap;
pub mod mission;
pub mod modmap;
pub mod mopp;
pub mod navmesh;
pub mod oracle;
pub mod paths;
pub mod query;
pub mod guests;
pub mod newmap;
pub mod halves;
pub mod ids;
pub mod quest;
pub mod season;
pub mod stamps;
pub mod terrain;
pub mod tiles;
pub mod ground;
pub mod paint;
pub mod text;
pub mod travel;
pub mod verify;
pub mod v26;
pub mod walkland;
pub mod write;

/// Re-export the reader so downstream crates depend on one name, not two.
pub use bf_assets;

/// The version of this crate, for evidence headers.
pub const VERSION: &str = env!("CARGO_PKG_VERSION");
