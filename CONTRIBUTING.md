# Contributing

Fixes and new ideas are welcome, whether you wrote them yourself or had an AI write them.

## Sending a change

1. Fork, make your change on a new branch, build it with `release.ps1`.
2. Try it in the game. Say which Titan and which mission.
3. Open a pull request and fill in the short form. One problem per pull request.

If you only compiled it and could not try it, say so. That is fine. Claiming something works when you have not seen it
work is not.

## Never put these in the repository

- Game files or anything taken out of the game: models, textures, sounds, animations, the game's program, decompiled
  code, or saves.
- Built files (`.dll`, `.exe`, `.asi`, zips). Only source code.
- Anything personal. Logs and paths often contain your Windows user name: remove it first.

## Changes that will be refused

- Anything that connects to the internet, downloads something, starts other programs, or reads or writes files outside
  the mod's own `TitanShift` folder. The mod never touches the save.
- Code nobody can read: packed blobs, encoded strings, unexplained byte patches.
- Anything meant for cheating online.
- Sexual content.

## How the mod should feel

- Effects are the game's own 3D effects, placed in the world. Nothing is painted over the picture.
- On-screen text is plain white, a simple list, no coloured boxes or bars.
- No forced movement and no sliding feet: the Titan's own root motion moves it.
- Every form uses its own animations and attacks. No stand-ins borrowed to fill a gap.

## For the maintainer: before you approve

- Read every changed line. You are about to hand it to other people's PCs.
- Check the green tick: the build ran and the code compiles. It does not show that the change works or is safe.
- Be extra careful with changes to `.github/`, `release.ps1`, `vcvars.cmd`, `src/release.inc`, and any change that adds
  an `#include`, a `LoadLibrary`, a network or file function.
- Build the release yourself from the merged code. Never publish a DLL that someone else sent you.
