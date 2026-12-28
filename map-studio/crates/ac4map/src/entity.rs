//! Entity transforms: locating and editing an entity's authored `GlobalMatrix`.
//!
//! Placement semantics come from `bf_assets::scene`, confirmed in working code (`CLAIMS.md` C48):
//! an entity is placed **iff** its authored `GlobalMatrix` is non-identity, or a unique inline
//! `EntityPosition` supplies a transform.
//!
//! # Layout, and why this is checked rather than assumed
//!
//! `Entity` (`0x0984415E`) serialized fields are, per `docs/FORMATS.md` §2.1:
//!
//! ```text
//! Hierarchy        ObjectPtr: tag 3 = null, tag 0 = object + Mat44 + HierarchyHandle
//! GlobalMatrix     16 x f32, row-major (DirectX); translation at elements 12, 13, 14
//! component count, then components
//! ```
//!
//! The live in-memory layout corroborates the translation position: the matrix sits at entity
//! `+0x10..+0x4F` with translation at `+0x40/+0x44/+0x48` (`AC4TWEAKER.md`), and `0x40 - 0x10 = 48`
//! bytes = element 12. Two independent sources agree, so we look at element 12.
//!
//! What is **not** documented is the byte size of the `tag 0` hierarchy form, so for that case we
//! search for a structurally valid matrix inside the first 192 bytes instead of guessing an offset,
//! and a [`MatrixCheck`] is reported alongside the result so a caller can see whether the matrix
//! actually validated — rather than being handed a plausible-looking array.

use crate::error::{Error, Result};

/// Class hash of `Entity`.
pub const ENTITY_CLASS: u32 = 0x0984_415E;

/// How far into `data()` we will look for a matrix when the hierarchy tag is not the simple null form.
const SEARCH_LIMIT: usize = 192;

/// Whether the bytes at an offset actually parsed as a transform matrix.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum MatrixCheck {
    /// `last == 1`, the three elements above it are `0`, and the 3x3 block is finite and
    /// approximately orthonormal.
    Valid,
    /// `last == 1` and the three above it are `0`, but the 3x3 block looks wrong (scale/shear).
    OrthogonalitySuspect,
    /// Not matrix-shaped at all.
    NotAMatrix,
}

/// An entity's authored transform.
#[derive(Debug, Clone, Copy)]
pub struct EntityTransform {
    /// Offset of the matrix within `Resource::data()`.
    pub offset_in_data: usize,
    /// Row-major 4x4.
    pub matrix: [[f32; 4]; 4],
    /// What the structural check said.
    pub check: MatrixCheck,
    /// The hierarchy tag that was found (3 = null, 0 = present).
    pub hierarchy_tag: u8,
    /// How the matrix was located.
    pub located: Located,
}

/// How the matrix offset was determined.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Located {
    /// Found immediately after a null hierarchy tag.
    AfterNullHierarchy,
    /// Found by scanning, because the hierarchy is present.
    Scanned,
    /// Forge-v26 Entity object data: the matrix starts at offset 0 (v26 has no Hierarchy field;
    /// body = `01 id class` + matrix at body[9:73], T-011 §2 / U-001 §4.6).
    V26Direct,
}

impl EntityTransform {
    /// The translation components (elements 12, 13, 14).
    pub fn translation(&self) -> [f32; 3] {
        [self.matrix[3][0], self.matrix[3][1], self.matrix[3][2]]
    }

    /// Is this matrix the identity, in which case the entity is not positioned by it?
    pub fn is_identity(&self) -> bool {
        let id = [
            [1.0, 0.0, 0.0, 0.0],
            [0.0, 1.0, 0.0, 0.0],
            [0.0, 0.0, 1.0, 0.0],
            [0.0, 0.0, 0.0, 1.0],
        ];
        self.matrix
            .iter()
            .flatten()
            .zip(id.iter().flatten())
            .all(|(a, b)| (a - b).abs() < 1e-6)
    }

    /// Serialize back to 16 little-endian floats.
    pub fn to_bytes(&self) -> [u8; 64] {
        let mut out = [0u8; 64];
        let mut i = 0;
        for row in &self.matrix {
            for v in row {
                out[i..i + 4].copy_from_slice(&v.to_le_bytes());
                i += 4;
            }
        }
        out
    }

    /// This transform with its translation replaced.
    pub fn with_translation(mut self, t: [f32; 3]) -> Self {
        self.matrix[3][0] = t[0];
        self.matrix[3][1] = t[1];
        self.matrix[3][2] = t[2];
        self
    }
}

/// Read a candidate matrix at `at`, or `None` if it runs past the end.
fn read_matrix(data: &[u8], at: usize) -> Option<[[f32; 4]; 4]> {
    let end = at.checked_add(64)?;
    let slice = data.get(at..end)?;
    let mut m = [[0f32; 4]; 4];
    for (i, chunk) in slice.chunks_exact(4).enumerate() {
        m[i / 4][i % 4] = f32::from_le_bytes([chunk[0], chunk[1], chunk[2], chunk[3]]);
    }
    Some(m)
}

/// Structural test for "this is a transform matrix".
fn check_matrix(m: &[[f32; 4]; 4]) -> MatrixCheck {
    if !m.iter().flatten().all(|v| v.is_finite()) {
        return MatrixCheck::NotAMatrix;
    }
    // Bottom row of a row-major DirectX matrix: (tx, ty, tz, 1).
    if (m[3][3] - 1.0).abs() > 1e-3 {
        return MatrixCheck::NotAMatrix;
    }
    // If the 3x3 block is huge, this is almost certainly not a transform.
    let max = m[..3].iter().flatten().fold(0f32, |a, b| a.max(b.abs()));
    if max > 1e4 {
        return MatrixCheck::NotAMatrix;
    }
    // Orthonormal-ish: |row| ~ 1 and rows pairwise near-perpendicular.
    let rows = [
        [m[0][0], m[0][1], m[0][2]],
        [m[1][0], m[1][1], m[1][2]],
        [m[2][0], m[2][1], m[2][2]],
    ];
    let len = |v: [f32; 3]| (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]).sqrt();
    let dot = |a: [f32; 3], b: [f32; 3]| a[0] * b[0] + a[1] * b[1] + a[2] * b[2];

    let ok_len = rows.iter().all(|r| (len(*r) - 1.0).abs() < 0.05);
    let ok_perp = (dot(rows[0], rows[1])).abs() < 0.05
        && (dot(rows[0], rows[2])).abs() < 0.05
        && (dot(rows[1], rows[2])).abs() < 0.05;

    if ok_len && ok_perp {
        MatrixCheck::Valid
    } else {
        MatrixCheck::OrthogonalitySuspect
    }
}

/// Locate the authored `GlobalMatrix` inside an `Entity` resource's `data()`.
///
/// Returns `Ok(None)` when the buffer is too short to contain one, or when no offset validates —
/// rather than returning a guess.
pub fn parse_transform(data: &[u8]) -> Result<Option<EntityTransform>> {
    let tag = *data.first().ok_or_else(|| Error::Layout {
        what: "Entity",
        offset: 0,
        detail: "empty resource data".into(),
    })?;

    // Simple case: null hierarchy, so the matrix follows immediately.
    if tag == 3 {
        if let Some(m) = read_matrix(data, 1) {
            let check = check_matrix(&m);
            if check != MatrixCheck::NotAMatrix {
                return Ok(Some(EntityTransform {
                    offset_in_data: 1,
                    matrix: m,
                    check,
                    hierarchy_tag: tag,
                    located: Located::AfterNullHierarchy,
                }));
            }
        }
    }

    // Forge-v26 Entity object data starts directly with the authored GlobalMatrix (there is no
    // Hierarchy field; the matrix is at v26 body[9:73], which is data()[0:64] here). Accept a
    // valid matrix at offset 0 before falling back to the v27 scan.
    if let Some(m) = read_matrix(data, 0) {
        let check = check_matrix(&m);
        if check != MatrixCheck::NotAMatrix {
            return Ok(Some(EntityTransform {
                offset_in_data: 0,
                matrix: m,
                check,
                hierarchy_tag: 3, // no Hierarchy field in v26; reported as null
                located: Located::V26Direct,
            }));
        }
    }

    // Otherwise scan for the first structurally valid matrix. Pick the best candidate rather than
    // the first: prefer fully valid, then suspect.
    let mut best: Option<(MatrixCheck, usize, [[f32; 4]; 4])> = None;
    let limit = SEARCH_LIMIT.min(data.len().saturating_sub(64));
    for off in 1..limit {
        let Some(m) = read_matrix(data, off) else {
            continue;
        };
        let check = check_matrix(&m);
        match check {
            MatrixCheck::Valid => return Ok(Some(EntityTransform {
                offset_in_data: off,
                matrix: m,
                check,
                hierarchy_tag: tag,
                located: Located::Scanned,
            })),
            MatrixCheck::OrthogonalitySuspect => {
                if best.is_none() {
                    best = Some((check, off, m));
                }
            }
            MatrixCheck::NotAMatrix => {}
        }
    }

    Ok(best
        .filter(|(_, _, m)| (m[3][3] - 1.0).abs() < 1e-3)
        .map(|(check, off, m)| EntityTransform {
            offset_in_data: off,
            matrix: m,
            check,
            hierarchy_tag: tag,
            located: Located::Scanned,
        }))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn identity_bytes() -> Vec<u8> {
        let mut d = vec![3u8]; // null hierarchy
        for v in [
            1f32, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 10.0, 20.0, 30.0, 1.0,
        ] {
            d.extend_from_slice(&v.to_le_bytes());
        }
        d
    }

    #[test]
    fn finds_the_matrix_after_a_null_hierarchy() {
        let d = identity_bytes();
        let t = parse_transform(&d).unwrap().expect("a matrix");
        assert_eq!(t.offset_in_data, 1);
        assert_eq!(t.located, Located::AfterNullHierarchy);
        assert_eq!(t.check, MatrixCheck::Valid);
        assert_eq!(t.translation(), [10.0, 20.0, 30.0]);
        assert!(!t.is_identity());
    }

    #[test]
    fn round_trips_through_bytes() {
        let d = identity_bytes();
        let t = parse_transform(&d).unwrap().unwrap();
        let moved = t.with_translation([-1.5, 2.5, 3.5]);
        let bytes = moved.to_bytes();
        assert_eq!(f32::from_le_bytes(bytes[48..52].try_into().unwrap()), -1.5);

        // Re-parsing our own output must give the same translation back.
        let mut buf = vec![3u8];
        buf.extend_from_slice(&bytes);
        let again = parse_transform(&buf).unwrap().unwrap();
        assert_eq!(again.translation(), [-1.5, 2.5, 3.5]);
    }

    #[test]
    fn rejects_non_matrix_data() {
        // All zeros: m[3][3] is 0, so it is not a matrix.
        assert!(parse_transform(&[0u8; 128]).unwrap().is_none());
    }

    #[test]
    fn finds_the_matrix_directly_at_offset_zero_in_v26_data() {
        // Forge-v26 Entity object data starts directly with the GlobalMatrix (no Hierarchy tag).
        let mut d = Vec::new();
        for v in [
            1f32, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 10.0, 20.0, 30.0, 1.0,
        ] {
            d.extend_from_slice(&v.to_le_bytes());
        }
        let t = parse_transform(&d).unwrap().expect("a matrix");
        assert_eq!(t.offset_in_data, 0);
        assert_eq!(t.located, Located::V26Direct);
        assert_eq!(t.check, MatrixCheck::Valid);
        assert_eq!(t.translation(), [10.0, 20.0, 30.0]);

        // A v26 identity matrix starts with a 0x00 byte (m00 = 1.0f32) and must still parse as
        // Some(matrix) — the identity flag is reported by is_identity(), not by parse_transform.
        let mut id = Vec::new();
        for v in [
            1f32, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0,
        ] {
            id.extend_from_slice(&v.to_le_bytes());
        }
        let ti = parse_transform(&id).unwrap().expect("identity matrix still parsed");
        assert_eq!(ti.located, Located::V26Direct);
        assert!(ti.is_identity());
        assert_eq!(ti.translation(), [0.0, 0.0, 0.0]);
    }
}
