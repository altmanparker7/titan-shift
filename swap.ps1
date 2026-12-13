# Build src\dllmain.cpp as out\aot3titan<N>.dll, inject it, and hand over from the running copy (fault guard first, no gap).
param([Parameter(Mandatory=$true)][int]$N, [switch]$NoBuild, [switch]$BuildOnly)
$ErrorActionPreference = "Continue"
$root = $PSScriptRoot
$dll = "$root\out\aot3titan$N.dll"
if (-not $NoBuild) {
  New-Item -ItemType Directory -Force "$root\out" | Out-Null
  $cmd = 'call "{0}\vcvars.cmd" && cl /nologo /EHsc /O2 /LD /W3 /Fe:"{0}\out\aot3titan{2}.dll" "{1}" /Fo:"{0}\out\\" /link user32.lib gdi32.lib psapi.lib' -f $root, "$root\src\dllmain.cpp", $N
  $o = cmd /c $cmd 2>&1 | Out-String
  $o
  if (-not (Test-Path $dll)) { "BUILD FAILED"; return }
  if ($o -match "error C") { "BUILD HAS ERRORS"; return }
}
if ($BuildOnly) { "built $dll"; return }
$log = "$root\aot3titan.log"
$p = Get-Process -Name AOT3 -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $p) { "GAME GONE"; return }
$mark = (Get-Content $log).Count
Set-Location $root
.\inject.ps1 -Dll $dll 2>&1 | Select-Object -First 1
$ok = $false
for ($i = 0; $i -lt 25; $i++) { Start-Sleep -Seconds 1; $new = (Get-Content $log | Select-Object -Skip $mark) -join "`n"; if ($new -match 'waiting for the previous copy') { $ok = $true; break } }
"waiting=$ok"
if ($ok) { $ev = [System.Threading.EventWaitHandle]::OpenExisting("Local\aot3titan_unhook"); [void]$ev.Set(); $ev.Dispose(); Start-Sleep -Seconds 5 }
Get-Content $log | Select-Object -Skip $mark | ForEach-Object { $_.Substring(0, [Math]::Min(150, $_.Length)) }
$p = Get-Process -Name AOT3 -ErrorAction SilentlyContinue; if ($p) { "responding=$($p.Responding)" } else { "GAME GONE" }
