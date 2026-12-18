//! Every hash of `Hashes.hl`, sorted, without the names: what the map builder needs of it. args: out
fn main() {
    let b = std::fs::read(ac4map::paths::hashes_hl()).unwrap();
    let n = u32::from_le_bytes(b[..4].try_into().unwrap());
    let (mut o, mut v) = (4, std::collections::BTreeSet::new());
    for _ in 0..n { v.insert(u32::from_le_bytes(b[o..o + 4].try_into().unwrap())); o += 6 + u16::from_le_bytes([b[o + 4], b[o + 5]]) as usize; }
    assert_eq!(o, b.len());
    std::fs::write(std::env::args().nth(1).unwrap(), v.iter().flat_map(|h| h.to_le_bytes()).collect::<Vec<_>>()).unwrap();
    println!("{} hashes", v.len());
}
