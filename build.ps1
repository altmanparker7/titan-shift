# Builds a development DLL into out\ (with the test keys and script commands). Load it with inject.ps1.
param([string]$Name = "aot3titan")
$ErrorActionPreference = "Continue"; $root = $PSScriptRoot; $out = "$root\out"; New-Item -ItemType Directory -Force $out | Out-Null
$cmd = 'call "{0}\vcvars.cmd" && cl /nologo /EHsc /O2 /LD /W3 /Fe:"{0}\out\{1}.dll" "{0}\src\dllmain.cpp" /Fo:"{0}\out\\" /link user32.lib gdi32.lib psapi.lib' -f $root, $Name
cmd /c $cmd 2>&1 | Out-String
if ($LASTEXITCODE -ne 0 -or -not (Test-Path "$out\$Name.dll")) { "BUILD FAILED"; exit 1 }
"built out\$Name.dll"
