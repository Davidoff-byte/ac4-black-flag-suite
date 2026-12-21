#!/usr/bin/env bash
# alc_drive.sh <run name> <sequence: boot|control|lbtest|menu|combo|contracts|shot NAME|tap BTN|down N>
# Pilot actions for the CORE-V5 runs (cards N1, N4) on the copy whose pid alc_run.ps1 wrote. Every action is appended to
# the run's actions.txt with its UTC time; frames go to the run's screens\ folder. Pilot = AC4Coop.asi [Pilot] PadIndex=3.
# ALC_DOWN = DOWN presses from the pause root's first item to "living caribbean" (read from pause_root.png before the run).
set -u
RUN=$1; SEQ=$2; shift 2
RD="/d/Default Project/projects/ac4-living-caribbean/work/phase6/runs/$RUN"
P=$(tr -d '\r' < "$RD/pid.txt")
PL() { (cd /d/AC4-SDK && timeout 60 py -3.14 tools/pilot.py --pid "$P" "$@"); }
act() { echo "$(date -u +%Y-%m-%dT%H:%M:%S.%3NZ) $*" >> "$RD/actions.txt"; }
alive() { tasklist //FI "PID eq $P" | grep -q AC4BFSP; }
shot() { act "frame $1"; PL frame --out "$(cygpath -w "$RD/screens/$1")" | tail -1; }
tap() { act "tap $1 ${2:-0.15}"; PL tap "$1" --sec "${2:-0.15}" > /dev/null; }
down() { for _ in $(seq 1 "$1"); do tap DOWN; sleep 0.6; done; }
guard() { alive || { act "crash (process gone)"; echo "process gone"; exit 3; }; }

case "$SEQ" in
  boot)  act "boot"; PL boot | tail -1; sleep 20; guard; act "in world" ;;
  control) guard; tap START; sleep 2; shot control_pause.png; tap START; sleep 2 ;;
  lbtest)
    guard; act "idle 20"; sleep 20
    shot lb_on_a.png
    for i in 1 2 3; do act "lb tap"; PL tap LB --sec 0.15 > /dev/null; sleep 1.5; done
    for i in 1 2; do act "lb hold"; PL tap LB --sec 1.2 > /dev/null; sleep 2; done
    shot lb_on_b.png; guard ;;
  menu)
    guard; tap START; sleep 2; down "${ALC_DOWN:?set ALC_DOWN}"; shot pause_root.png
    tap A; sleep 2; shot page_open.png
    tap A; sleep 1                       # "status" (first item)
    tap B; sleep 2; shot page_closed.png
    tap START; sleep 5; guard ;;
  combo)
    guard; tap START; sleep 2; shot combo_root.png
    down "${ALC_DOWN:?set ALC_DOWN}"; tap A; sleep 2; tap B; sleep 2
    down "${ALC_MC_DOWN:?set ALC_MC_DOWN}"; tap A; sleep 3; guard ;;
  contracts)
    # page items: status, nemesis captains, contracts, accept, refuse, abandon, empire
    guard; tap START; sleep 2; down "${ALC_DOWN:?set ALC_DOWN}"; tap A; sleep 2
    down 4; act "menu alc_contract_reject"; tap A; sleep 2; shot refuse.png
    tap UP; sleep 0.6; act "menu alc_contract_accept"; tap A; sleep 2; shot accept.png
    down 2; act "menu alc_contract_abandon"; tap A; sleep 2; shot abandon.png
    tap B; sleep 2; tap START; sleep 3; guard ;;
  shot) shot "$1" ;;
  tap) tap "$1" "${2:-0.15}" ;;
  down) down "$1" ;;
  *) echo "unknown sequence $SEQ"; exit 2 ;;
esac
