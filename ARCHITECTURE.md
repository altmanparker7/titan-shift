# Where things are

The whole mod is one translation unit: `src/dllmain.cpp` includes the `.inc` files. Comments that say "NOTES 55" refer
to research notes that are not part of this repository; the comment around them says what you need.

## How it gets into the game

- Release: a `dinput8.dll` next to `AOT3.exe` (or `TitanShift.asi` for a mod loader). It passes the one function the
  game wants on to Windows' own `dinput8.dll` (`release.inc`).
- Development: injected with `inject.ps1`.

It hooks a step of the game's character update, so its own work runs on the game's thread every frame. It creates the
Titan as a real game character and drives it with the game's controller, motion, camera and effect systems.

## Files

| File | What it does |
|---|---|
| `dllmain.cpp` | Hooks, spawning and loading a Titan, controls, camera, movement, jumping, transformation, settings |
| `paths.inc` | Where the mod keeps its files |
| `release.inc` | The `dinput8.dll` pass-through |
| `attacks.inc` | Per form: keys, move names and which of the Titan's own animations each plays |
| `hits.inc` | Per move: when and how far it hits |
| `loco.inc` | Per form: idle, walk and run animations |
| `variants.inc` | The extra forms (predecessors and other shifters of a Titan) |
| `scene.inc`, `strike.inc`, `pose.inc` | Camera scene, lightning strike, hand bite |
| `vfx.inc`, `vfx.hlsl`, `vfx_*.h` | The light of the transformation (the `.h` files are compiled shaders) |
| `eff.inc`, `snd.inc` | Starting the game's own effects and sounds |
| `blood.inc` | Damage numbers |
| `corpse.inc` | The Titan body left behind |
| `pad.inc` | Controllers |
| `fx.inc` | Name card and move list |
| `blackwatch.inc` | Changes back if a cutscene or mission change leaves the screen black |
| `hang.inc` | Records where the game froze; falls back to a plain transformation |
| `blur.inc`, `queue.inc`, `play.inc` | Speed blur, frame clock, playing a single animation |

## Sections of `dllmain.cpp`

Search for `// ----` to jump between them: camera, the ears (sound listener), HUD, spawning, preload, native load,
hooking, gates, kill credit, fault guard, virtual controller, attacks, locomotion, models, jumping, frame step,
transformation, panel, test script, screenshots, worker, settings.

## Test programs (outside the game)

- `test/uitest.cmd`, then `uitest.exe <picture height> <out folder>`: draws the name card and move list.
- `test/build.cmd` builds `vfxtest.exe`: draws the transformation light on a picture.
- `test/build_sound.cmd` builds `gamesound.exe <pid> <seconds> <out.wav>`: records the sound of one process.

## Research

`research/` has a read-only inspector of the running game and Ghidra scripts. Use them on your own copy of the game,
and do not add their output (decompiled code) to the repository.
