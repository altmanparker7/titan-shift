@echo off
call "%~dp0..\vcvars.cmd" || exit /b 1
cd /d "%~dp0"
cl /nologo /EHsc /std:c++17 /O1 gamesound.cpp /Fe:gamesound.exe /link mmdevapi.lib ole32.lib
