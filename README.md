# Titan Shift: play as the shifters

A mod for A.O.T. 3 / Attack on Titan 3 that lets you transform into the Titan shifters, with their own moves,
animations, camera scene and lightning. It is now open source.

**Just want to play?** Get the ready-made download here:
https://www.nexusmods.com/attackontitan3/mods/24

## Change it yourself

Make every change you could ever want. If something bothers you, tell your AI coding assistant what the problem is,
let it fix it, try it in your game, and send the fix back. When it is approved, everyone gets it in the next release.

1. Press **Fork** at the top of this page (this makes your own copy).
2. Open your copy in an AI coding tool, for example Claude Code. The file [AGENTS.md](AGENTS.md) tells it how the
   project works.
3. Say what is wrong or what you want. For example: *"The Armored Titan's punch reaches too far."*
4. Build it and try it in your game.
5. Open a **pull request**. The maintainer looks at it and approves it, asks for changes or says no.

You can't code and don't want to? Open an **Issue** and describe the problem. Someone else can pick it up.
What is already known to be broken: [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

## Build

You need:
- Windows, and your own copy of the game (no game files are included here)
- [Visual Studio 2022 Build Tools](https://visualstudio.microsoft.com/downloads/) (free) with
  **Desktop development with C++**

```powershell
powershell -ExecutionPolicy Bypass -File release.ps1
```

This makes `release\dinput8.dll`. To try it: close the game, put `dinput8.dll` next to `AOT3.exe`, make a folder
`TitanShift` next to it and copy `pace.bin` into that folder. Then start the game.

**Back up your save first.** If you already have a `dinput8.dll` there from another mod, do not overwrite it: rename
the new file to `TitanShift.asi` and use a mod loader.

For quicker work without restarting the game, see "Development build" in [AGENTS.md](AGENTS.md).

## Stay safe

- Download finished builds only from the Nexus page above. A DLL can do anything on your PC, so don't run one that
  someone else sends you. Build it yourself from code you can read.
- Single player only. Do not use it online.

## Licence and credits

The code of this mod is under the [MIT licence](LICENSE): use it, change it, share it, keep the licence notice.

This is free, unofficial fan work. It is not connected to or approved by Koei Tecmo, Kodansha or anyone else who owns
rights in the game or the series. It contains no game files, and the licence covers only this code.

The code was written by an AI (Claude) to the ideas, wishes and play tests of vantastepping.
