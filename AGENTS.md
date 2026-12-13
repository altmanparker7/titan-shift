# Notes for AI coding assistants

You are helping someone change **Titan Shift**, a C++ mod that is loaded into the single-player game A.O.T. 3
(`AOT3.exe`, 64-bit, Windows). Read [CONTRIBUTING.md](CONTRIBUTING.md) (rules) and [ARCHITECTURE.md](ARCHITECTURE.md)
(where things are) before changing code. [KNOWN_ISSUES.md](KNOWN_ISSUES.md) lists open problems.

## Build

- Release: `powershell -ExecutionPolicy Bypass -File release.ps1` gives `release\dinput8.dll`.
- Development: `powershell -ExecutionPolicy Bypass -File build.ps1` gives `out\aot3titan.dll`.
- After editing `src\vfx.hlsl`, run `shaders.cmd` first.

## Development build

The development build is loaded into the running game and has extra test keys and script commands. It only works with
no release `dinput8.dll` in the game folder.

- Start the game, then `powershell -ExecutionPolicy Bypass -File inject.ps1`.
- `swap.ps1 -N 2` builds `out\aot3titan2.dll` and hands over from the running copy, without restarting the game.
- `run.ps1 -Text "<command>" -Wait 5` sends a script command and prints the new log lines. The commands are in the
  "test script" section of `src\dllmain.cpp`.
- The log is `aot3titan.log` in this folder. In a release install it is `TitanShift\TitanShift.log`.

## Hard rules, learned the hard way

- All addresses are offsets into one version of `AOT3.exe`. Check the bytes at an address before patching it, and do
  nothing if they differ.
- Game objects are only touched on the game's own threads. Never wait for the disk on the game's thread.
- Do not use a blocking resource load: it froze the game for minutes. Use the request-and-poll preload.
- Do not leave hardware breakpoints armed in the game: it crashes.
- Keep the fault guard. Wrap calls into the game in `__try` where the file already does.
- Do not add network, download, process-starting or save-file code.

## When you report back

- Say plainly what you changed and whether it was tried in the game or only compiled. Do not call a bug fixed until it
  has been seen fixed.
- Before the person posts a log or opens a pull request, remove their user name and any personal paths.
- Do not commit built files or anything taken from the game.
