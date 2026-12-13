@echo off
call "%~dp0..\vcvars.cmd" || exit /b 1
cd /d "%~dp0"
cl /nologo /EHsc /O2 /W3 vfxtest.cpp /Fe:vfxtest.exe /link d3d12.lib dxgi.lib user32.lib
