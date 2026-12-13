# Known issues and wishes

Version 1.1.4. Pick one and send a fix.

## Bugs

- **Sound jumps from ear to ear and cuts in and out** when running as a big Titan. Cause found: the game keeps its
  "ears" at the player's feet, so the Titan's footsteps play right beside them. A fix is written but has never run in
  the game: section "the ears" in `src/dllmain.cpp` (development builds only, script command `ears 45`). Someone needs
  to try it, then switch it on for release builds.
- **Armored Titan**: a rock-fall sound can keep going while he stands still. Cause not found.
- **Freeze or crash when transforming** for some players. A player traced a freeze to one white flash effect (312);
  1.1.4 no longer uses it. Not reproduced by the author, so reports after 1.1.4 are wanted: `TitanShift.log` records
  where the game stopped (`src/hang.inc`). `PlainTransform=1` skips the bite, camera scene and lightning.
- **War Hammer Predecessor**: players confirm the weapons show in his hands since 1.1.3. There is also a report about
  his feet.
- **Fight with Zeke, Reiner and Bertolt**: a report of enemies that cannot be killed, and "Cut Reiner's Legs" not
  progressing. Not looked into.
- **Chapter 7, the fight with Reiner**: the Attack Titan's AI breaks with the mod loaded.
- **A story mission with a wall breach** says the Titan cannot be loaded there (reported on an older version).
- **Colossal Titan**: one report of dying when changing back. Not looked into.
- Not every move of every Titan has been checked one by one.

## Wishes from players

- More forms, for example the Founding Titan
- Leaving the Titan by the nape, with scar marks and steam afterwards
- Better lock-on and a stronger Colossal blast
- Other looks. New models or textures must be your own work, never taken from a game or the show.
