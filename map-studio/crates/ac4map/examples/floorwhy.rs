//! Which component names and shapes a placed entity carries. args: forge name-substring
use ac4map::{datafile::Datafile, query, hashes::crc32};
fn main() { let a: Vec<String> = std::env::args().collect(); let f = std::path::Path::new(&a[1]);
    let names = ["Visual","RigidBody","RigidBodyComponent","MeshShape","BoxShape","CapsuleShape","ConvexVerticesShape","ListShape","MultiMeshShape","TransformShape","WaterComponent","WaterBody","WaterVolume","WaterPlane","RealtimeWater","WaterObjectComponent","OceanComponent","GameplaySurfaceNavType","CollisionFilterInfo","InertComponent","PhantomShape","TriggerComponent","Ladder","NavMeshExcluder","NavMeshModifier","CollisionMaterial","PhysicMaterial","Material","SoundMaterial"];
    for e in query::load_entries(f).unwrap().entries.iter().filter(|e| e.info.type_hash == 0xAC2BBF68) {
        let Ok(d) = Datafile::parse(&query::read_entry_bytes(f, e.offset, e.size_on_disk as u32).unwrap()) else { continue };
        for r in d.records.iter().filter(|r| r.name.contains(&a[2])) {
            let has: Vec<&str> = names.iter().filter(|n| r.body.windows(4).any(|w| w == crc32(n).to_le_bytes())).copied().collect();
            let cf = crc32("CollisionFilterInfo").to_le_bytes();
            let at: Vec<String> = r.body.windows(4).enumerate().filter(|(_, w)| *w == cf).map(|(i, _)| r.body[i.saturating_sub(12)..(i + 20).min(r.body.len())].iter().map(|x| format!("{x:02x}")).collect::<Vec<_>>().join(" ")).collect();
            println!("{} class {:08X} {} B: {:?}\n   CFI: {:?}", r.name, r.class, r.body.len(), has, at);
        } } }
