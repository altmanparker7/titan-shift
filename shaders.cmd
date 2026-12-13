@echo off
rem Compiles src\vfx.hlsl into the headers that vfx.inc includes. Run it after changing vfx.hlsl, before building the DLL.
setlocal
call "%~dp0vcvars.cmd" || exit /b 1
cd /d "%~dp0src"
for %%s in (vsG vsP) do fxc /nologo /O3 /T vs_5_1 /E %%s /Vn g_%%s /Fh vfx_%%s.h vfx.hlsl || exit /b 1
for %%s in (psG psP psN) do fxc /nologo /O3 /T ps_5_1 /E %%s /Vn g_%%s /Fh vfx_%%s.h vfx.hlsl || exit /b 1
echo shaders ok
