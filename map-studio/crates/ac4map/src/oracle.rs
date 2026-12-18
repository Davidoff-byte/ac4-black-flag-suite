//! The phase gates, as data.
//!
//! Every oracle in `docs/ROADMAP.md` is a check that **can fail**. Encoding them here as a list keeps
//! the plan and the code in step: the CLI can print the contract, and `verify` implements it against
//! one oracle at a time.
//!
//! An oracle that cannot fail is not an oracle. When one becomes unfalsifiable, replace it — do not
//! weaken it (`docs/AGENTS.md`).

/// Which phase an oracle gates.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Phase {
    /// Phase 0 — the forge container model is correct.
    Container,
    /// Phase 1 — typed records round-trip byte-for-byte.
    RoundTrip,
    /// Phase 2 — the decisive AC4 terrain test.
    Terrain,
    /// Phase 3 — a no-change repack byte-matches the original.
    Repack,
    /// Phase 4 — one object moved, with collision following it.
    MoveObject,
}

impl Phase {
    /// Short label for output.
    pub fn label(self) -> &'static str {
        match self {
            Phase::Container => "0 container-truth",
            Phase::RoundTrip => "1 byte-exact round-trip",
            Phase::Terrain => "2 terrain-truth",
            Phase::Repack => "3 no-change repack",
            Phase::MoveObject => "4 move one object",
        }
    }
}

/// A single falsifiable check.
#[derive(Debug, Clone, Copy)]
pub struct Oracle {
    /// Internet-style id, stable across edits (`P0.1`).
    pub id: &'static str,
    /// The phase it gates.
    pub phase: Phase,
    /// What it checks, in one line.
    pub what: &'static str,
    /// The concrete signal that constitutes PASS.
    pub passes_when: &'static str,
    /// Whether this can run today without anything being written.
    pub read_only: bool,
}

/// Every oracle, in phase order.
///
/// Phase 0's set is the one that matters first: if the container model is wrong, everything
/// downstream is built on sand. Note from `docs/CLAIMS.md` C40 that these have *already* been run and
/// passed by the prior art — so our job is an **independent re-run**, not a first derivation, which is
/// exactly the check the rules require on someone else's claim about our target bytes.
pub const ORACLES: &[Oracle] = &[
    Oracle {
        id: "P0.1",
        phase: Phase::Container,
        what: "the two containers end exactly at size_on_disk, for every resource",
        passes_when: "0 resources with trailing bytes or overrun, on every forge tested",
        read_only: true,
    },
    Oracle {
        id: "P0.2",
        phase: Phase::Container,
        what: "Adler-32 over the stored bytes matches the stored checksum, for every block",
        passes_when: "0 checksum mismatches across all blocks of all forges",
        read_only: true,
    },
    Oracle {
        id: "P0.3",
        phase: Phase::Container,
        what: "each forge's file size is a multiple of 32 KiB",
        passes_when: "size % 32768 == 0 for every retail forge",
        read_only: true,
    },
    Oracle {
        id: "P0.4",
        phase: Phase::Container,
        what: "the entry count in DataHeader1 equals the records traversed via the FileSet chain",
        passes_when: "the two counts are equal for every forge",
        read_only: true,
    },
    Oracle {
        id: "P0.5",
        phase: Phase::Container,
        what: "every entry's type_hash resolves to a class name",
        passes_when: "the unresolved remainder is listed explicitly, not counted as success",
        read_only: true,
    },
    Oracle {
        id: "P1.1",
        phase: Phase::RoundTrip,
        what: "serialize(parse(x)) == x byte-for-byte, for every Entity in DataPC_CaribbeanSea",
        passes_when: "0 differing bytes; on failure the FIRST differing offset is reported",
        read_only: true,
    },
    Oracle {
        id: "P1.2",
        phase: Phase::RoundTrip,
        what: "classes that fail to parse are listed, never silently skipped",
        passes_when: "an explicit unsupported-class list accompanies every run",
        read_only: true,
    },
    Oracle {
        id: "P2.1",
        phase: Phase::Terrain,
        what: "a FloorHeightDataChunk trailer reads cell side 2.0, origin (-8192,-8192), dims 8192x8192",
        passes_when: "exact match on all four values",
        read_only: true,
    },
    Oracle {
        id: "P2.2",
        phase: Phase::Terrain,
        what: "every floor block satisfies lo <= hi",
        passes_when: "0 violations across all blocks",
        read_only: true,
    },
    Oracle {
        id: "P2.3",
        phase: Phase::Terrain,
        what: "decoded terrain height at a known object's XY agrees with that object's Y",
        passes_when: "agreement within a stated tolerance for a stated number of objects",
        read_only: true,
    },
    Oracle {
        id: "P3.1",
        phase: Phase::Repack,
        what: "a no-change repack differs from the original only by an enumerated delta list",
        passes_when: "the diff contains nothing outside {MetaData.EndMagic, timestamps}",
        read_only: false,
    },
    Oracle {
        id: "P3.2",
        phase: Phase::Repack,
        what: "repacking a repack is byte-identical (idempotence)",
        passes_when: "second-generation output == first-generation output",
        read_only: false,
    },
    Oracle {
        id: "P4.1",
        phase: Phase::MoveObject,
        what: "a moved object renders at the new position AND its collision follows",
        passes_when: "walking into it collides at the new place, not the old",
        read_only: false,
    },
];

/// Every oracle for a phase.
pub fn for_phase(phase: Phase) -> impl Iterator<Item = &'static Oracle> {
    ORACLES.iter().filter(move |o| o.phase == phase)
}

/// The phases, in order.
pub const PHASES: &[Phase] = &[
    Phase::Container,
    Phase::RoundTrip,
    Phase::Terrain,
    Phase::Repack,
    Phase::MoveObject,
];
