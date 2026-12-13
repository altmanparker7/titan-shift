@echo off
call "%~dp0..\vcvars.cmd" || exit /b 1
cd /d "%~dp0"
cl /nologo /EHsc /O2 /W3 uitest.cpp /Fe:uitest.exe /link user32.lib gdi32.lib
