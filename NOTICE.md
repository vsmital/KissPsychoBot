# Licensing

kpcbot's own code and documentation are MIT ([LICENSE](LICENSE)), the reverse-engineered engine descriptions included.

## Not in this repository

- **KISS Psycho Circus: The Nightmare Child** (Third Law Interactive, 2000; LithTech engine by Monolith) is a commercial game; you must own it. None of its files are distributed here. `tools/vendor.py` copies files from your own install into the gitignored `vendor/` for local analysis.
- **The Blood 2 SDK headers** (Monolith) are used as a reference only; nothing is copied from them.
- **OpenBlood2** (`D:\Blood2-src`, Apache License 2.0, by Vojtech Smital): `src/nav/` (`collision`, `navigation`, `sha256`, `body_placement.h`, the `world.h` subset) is ported from its `src/engine/`; each file says so in its first line. Changes: include paths, the reduced world types. `src/dll/brain.cpp` takes its skill table and angle helpers from OpenBlood2's `src/server/bot_brain.cpp`.
- **Third-party code** added later is listed here with its licence. GPL code is not accepted.
