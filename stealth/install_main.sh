#!/bin/bash
# Installs the staged stealth packs into AC4-MAIN with a backup. Stops if the game runs or main's files changed since staging.
set -e
G=/d/AC4-MAIN/game; M=/d/AC4-MAIN/game/Mods; S=/d/AC4-STEALTH/stage-main; B=/d/AC4-MAIN/backup/$(date +%Y%m%d-%H%M%S)-pre-stealth
closed(){ [ "$(powershell -NoProfile -Command "@(Get-Process | ? {\$_.Name -like 'AC4BF*'}).Count" | tr -d '\r')" = 0 ] || { echo RUNNING; exit 1; }; }
hashes(){ (cd $G; find Mods CommunityPatches/modules -type f -print0 | xargs -0 -P4 -n4 sha256sum | sort -k2); }
closed
[ ! -e $M/NoTailFail ]
for m in FcWheel MapCreatorMap; do cmp $S/orig/$m/DataPC_$m.forge $M/$m/DataPC_$m.forge; done
mkdir -p $B/Mods/FcWheel $B/Mods/MapCreatorMap
hashes > $B/before.sha256
for m in FcWheel MapCreatorMap; do cp -p $S/orig/$m/DataPC_$m.forge $B/Mods/$m/; cmp $S/orig/$m/DataPC_$m.forge $B/Mods/$m/DataPC_$m.forge; done
printf 'Stealth changes. Undo with the game closed: copy Mods\\FcWheel and Mods\\MapCreatorMap from here over game\\Mods, and delete game\\Mods\\NoTailFail.\r\n' > $B/README.txt
closed
for m in FcWheel MapCreatorMap; do mv -f $S/new/$m/DataPC_$m.forge $M/$m/DataPC_$m.forge; done
mkdir $M/NoTailFail; cp /d/AC4-STEALTH/game/Mods/NoTailFail/DataPC_NoTailFail.forge $M/NoTailFail/
hashes > $S/after.sha256
diff $B/before.sha256 $S/after.sha256 || true
echo "INSTALLED, backup $B"
