//! Errors that name the field, the offset, and the file.
//!
//! A tolerant reader that guesses is worse than one that stops: a silently shifted offset produces
//! plausible garbage, which is the one failure mode a map editor cannot afford
//! (`docs/ARCHITECTURE.md`).

use std::path::PathBuf;

/// Everything that can go wrong while reading a retail forge.
#[derive(Debug)]
pub enum Error {
    /// The file could not be opened or read.
    Io {
        path: PathBuf,
        source: std::io::Error,
    },
    /// A read ran past the end of the data.
    Truncated {
        what: &'static str,
        offset: u64,
        need: usize,
        have: usize,
    },
    /// The forge magic was not `scimitar\0`.
    BadForgeMagic { offset: u64, found: [u8; 9] },
    /// The forge version is not one we handle.
    UnsupportedVersion { found: u32, expected: u32 },
    /// A container did not begin with `0x1004FA9957FBAA33`.
    BadContainerMagic { offset: u64, found: u64 },
    /// A structure was well-formed at the byte level but disagreed with the spec.
    Layout {
        what: &'static str,
        offset: u64,
        detail: String,
    },
    /// The dictionary did not match its documented layout.
    Dictionary { detail: String },
}

impl std::fmt::Display for Error {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            Error::Io { path, source } => write!(f, "io error on {}: {source}", path.display()),
            Error::Truncated {
                what,
                offset,
                need,
                have,
            } => write!(
                f,
                "truncated at 0x{offset:X}: reading {what} needed {need} bytes, {have} available"
            ),
            Error::BadForgeMagic { offset, found } => write!(
                f,
                "bad forge magic at 0x{offset:X}: found {found:?}, expected b\"scimitar\\0\""
            ),
            Error::UnsupportedVersion { found, expected } => write!(
                f,
                "forge version {found}: its header does not fit the version {expected} layout this reader knows"
            ),
            Error::BadContainerMagic { offset, found } => write!(
                f,
                "bad container magic at 0x{offset:X}: found 0x{found:016X}, expected 0x1004FA9957FBAA33"
            ),
            Error::Layout {
                what,
                offset,
                detail,
            } => write!(f, "layout error in {what} at 0x{offset:X}: {detail}"),
            Error::Dictionary { detail } => write!(f, "dictionary error: {detail}"),
        }
    }
}

impl std::error::Error for Error {
    fn source(&self) -> Option<&(dyn std::error::Error + 'static)> {
        match self {
            Error::Io { source, .. } => Some(source),
            _ => None,
        }
    }
}

/// Convenience alias.
pub type Result<T> = std::result::Result<T, Error>;
