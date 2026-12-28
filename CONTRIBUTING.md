# Contributing

Start with [docs/GETTING-STARTED.md](docs/GETTING-STARTED.md), then pick something from
[docs/STATUS-AND-ROADMAP.md](docs/STATUS-AND-ROADMAP.md).

## Never commit

- game files: executables, DLLs, `.forge`, `.data`, textures, sounds, videos, menu SWFs and scripts
- built mod forges, because they contain the game's data. Share the edit list or the spec instead.
- IDA databases, decompiler output, memory dumps
- saves, tokens, keys, real IP addresses, or screenshots that show a name, an account or a chat

`.gitignore` blocks most of these by file type. Look at `git status` anyway. If something slips in, tell the owner at once,
because deleting it in a later commit does not remove it from the history.

## Scope

- Offline single player and our own co-op only. Never the official multiplayer.
- No bypass of copy protection, ownership checks or online services.

## Workflow

1. Say what you are taking, so two people do not do the same thing. Use an issue, or tell the owner.
2. Make a branch: `feat/<area>-<what>`, `fix/<area>-<what>` or `re/<topic>`.
3. Keep one topic per pull request.
4. In the pull request, say what changed, how you checked it, and **what you did not check**.
5. The owner merges.

## Code

- Match the file you are in.
- Plugins are x86 with the static runtime (`/MT`), and the C++ version set in their build script. Check the game build and the bytes before you hook.
- A new feature is off by default in the `.ini`, and has a log line that shows whether it is active.
- Call the engine on the game thread only.
- Name an address by what it does and where the proof is. A bare number is not reviewable.
- No new absolute paths. Use a parameter, an environment variable or a path relative to the script.

## Findings

Give an address or offset and a tag: `VERIFIED-BINARY`, `VERIFIED-LIVE` or `UNVERIFIED`. For "it does not exist", add
METHOD, COVERED and NAMES. [docs/RE-GUIDE.md](docs/RE-GUIDE.md#how-to-write-down-a-finding) explains this.

Describe what a function does in your own words. Do not paste decompiler output beyond a line or two.

## Live tests

We decide what counts as a pass **before** the run, so a result cannot be argued into a pass afterwards.

1. Write a card: the build and its hash, the steps, and numbered PASS/FAIL criteria. Copy
   [TEMPLATE.md](living-caribbean/oracles/TEMPLATE.md).
2. Commit the card before the run. Do not edit it afterwards. If it was wrong, write v2.
3. Back up the saves. Use a test copy of the game, offline, one instance at a time (co-op rigs excepted).
4. Record the result even when it fails. A FAIL with a log is useful.

## Frozen files

These files are test evidence, and their hashes are recorded in `living-caribbean/oracles/FREEZE-v*.json`:

- `living-caribbean/oracles/` (cards and results)
- `living-caribbean/work/phase6/tools/` and `living-caribbean/work/phase6/ui/` (checkers and builders)

Do not edit or reformat them, not even line endings. `.gitattributes` turns off line-ending conversion for the whole
repo. To change a checker, make a new version beside it. The freeze lists also name builds, forges and scripts that are
not in this repo, so a full freeze check will report those as missing.

## Co-op repo

`coop/` is a separate repo with its own rules (`AGENTS.md` there). Before a commit:

```powershell
py tools\spine_gate.py
py tools\verify_signatures.py
py tools\v2_ini_check.py
py tools\sdk_layer_gate.py          # on feat/coop-sdk
py tools\sdk_curate.py --check      # on feat/coop-sdk
```

Then move the submodule pointer here in its own commit.

## Credit and licence

Keep the credits in [README.md](README.md) up to date when you use someone's work. There is no licence on our own code
yet, so ask the owner before you reuse it elsewhere.
