# Builds the public file (dinput8.dll) into release\. No test keys, no named events.
$ErrorActionPreference = "Continue"; $root = $PSScriptRoot; $out = "$root\release"; New-Item -ItemType Directory -Force $out | Out-Null
Remove-Item "$out\dinput8.dll" -ErrorAction SilentlyContinue
$cmd = 'call "{0}\vcvars.cmd" && cd /d "{0}" && rc /nologo /fo release\version.res src\version.rc && cl /nologo /EHsc /O2 /MT /LD /W3 /DTITAN_RELEASE /Fe:release\dinput8.dll src\dllmain.cpp release\version.res /Fo:release\ /link user32.lib gdi32.lib psapi.lib' -f $root
cmd /c $cmd 2>&1 | Out-String
if ($LASTEXITCODE -ne 0 -or -not (Test-Path "$out\dinput8.dll")) { "BUILD FAILED"; exit 1 }
"built release\dinput8.dll"
