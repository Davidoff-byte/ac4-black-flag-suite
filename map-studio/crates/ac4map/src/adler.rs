//! Adler-32, in the variant AC4's containers actually use.
//!
//! **This is not the zlib default.** Each `CompressedFileData` block carries
//! `lzo_adler32(0, stored_bytes, len)` — Adler-32 with **a = 0, b = 0** initial state, not the
//! standard `a = 1`.
//!
//! The distinction is not cosmetic. Measured:
//!
//! ```
//! # use ac4map::adler::adler32;
//! assert_eq!(adler32(b"hello"), 0x0627_0214); // AC4 / LZO variant (a = 0, b = 0)
//! // Python's zlib.adler32(b"hello") — the default init — gives 0x062C0215, which is different.
//! ```
//!
//! Getting the init wrong makes **every** block mismatch, which reads like "the container model is
//! wrong" rather than "the checksum init is wrong". Hence the test vectors below, taken from a
//! reference implementation (`zlib.adler32(data, 0)` under Python 3.14) rather than from our own
//! arithmetic.

/// Largest prime below 65536.
const BASE: u32 = 65521;

/// Largest `n` such that `255 * n * (n + 1) / 2 + (n + 1) * (BASE - 1)` fits in `u32`,
/// so the running sums can be deferred without overflowing.
const NMAX: usize = 5552;

/// Adler-32 with LZO's initial state (`a = 0, b = 0`).
///
/// This is the checksum stored in AC4's container blocks: `lzo_adler32(0, bytes, len)`, which is
/// what Python expresses as `zlib.adler32(bytes, 0)`.
pub fn adler32(data: &[u8]) -> u32 {
    let mut s1: u32 = 0;
    let mut s2: u32 = 0;

    let mut rest = data;
    while !rest.is_empty() {
        let n = rest.len().min(NMAX);
        let (chunk, tail) = rest.split_at(n);
        rest = tail;

        for &b in chunk {
            s1 += b as u32;
            s2 += s1;
        }

        s1 %= BASE;
        s2 %= BASE;
    }

    (s2 << 16) | s1
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Reference values from `zlib.adler32(data, 0)` (Python 3.14). Do not "fix" these to match our
    /// own output — they are the oracle.
    #[test]
    fn matches_reference_vectors() {
        assert_eq!(adler32(b""), 0x0000_0000, "empty");
        assert_eq!(adler32(b"a"), 0x0061_0061, "single byte");
        assert_eq!(adler32(b"hello"), 0x0627_0214, "hello");
        assert_eq!(adler32(b"123456789"), 0x0915_01DD, "123456789");
        assert_eq!(adler32(&[0u8; 100]), 0x0000_0000, "100 zero bytes");

        let all_bytes: Vec<u8> = (0u16..=255).map(|b| b as u8).collect();
        assert_eq!(adler32(&all_bytes), 0xACF6_7F80, "bytes 0..=255");
    }

    /// The whole point of this module: we must NOT produce the zlib default.
    #[test]
    fn differs_from_the_default_initial_state() {
        assert_ne!(
            adler32(b"hello"),
            0x062C_0215,
            "adler32(b\"hello\") with the default a=1 init is 0x062C0215; if we match it, \
             every AC4 block will mismatch"
        );
    }

    /// The deferred-modulo path must agree with the naive path across a chunk boundary.
    #[test]
    fn chunked_accumulation_is_consistent() {
        let big: Vec<u8> = (0..(NMAX * 3 + 7)).map(|i| (i % 251) as u8).collect();

        let mut naive_s1: u64 = 0;
        let mut naive_s2: u64 = 0;
        for &b in &big {
            naive_s1 = (naive_s1 + b as u64) % BASE as u64;
            naive_s2 = (naive_s2 + naive_s1) % BASE as u64;
        }
        let expected = ((naive_s2 as u32) << 16) | naive_s1 as u32;

        assert_eq!(adler32(&big), expected);
    }
}
