# Rules for Living Caribbean

## Data first (krys, 2026-12-22)
krys, 19:38:43Z: "and make them DATA only, no hooks or exes etc. Make this a rule". 19:40:20Z: "go ahead", to this reading:
**use game data wherever it works, and code only where a feature cannot exist without it.**

1. A new feature is first tried as game data (a mod pack in `Mods\<name>`). Code only after the data route was read and found missing.
2. New code for a feature: tell krys which feature and why BEFORE writing it.
3. Every hook that stays has one line in the current data audit: what it does, why data cannot do it, what the player would lose.
4. Hooks, options and log lines that only watch or test do not go into a release.
5. No .cmd, .exe, .bat or .py in a release zip.
6. A data pack needs Community Patches (its ModPackages module), and only one pack can replace the same game file. Say so in the readme.
7. A data route counts as working only after it was seen in the game. Until then it is "read in data" or "not proven".

## Kept from before
- Game files, saves and other people's mods are never changed. No game data in a public file.
- Never loosen a check to get a pass. Record every FAIL.
