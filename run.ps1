# Run a script: run.ps1 "<script text>" [-Wait seconds]  -> writes mod\script.txt, sets the event, waits, prints the new log lines (without cmd lines)
param([Parameter(Mandatory=$true)][string]$Text, [int]$Wait = 10, [switch]$ShowCmd)
$root = $PSScriptRoot
$log = "$root\aot3titan.log"
$mark = (Get-Content $log).Count
$Text | Set-Content -Path "$root\script.txt" -Encoding ascii
$ev = [System.Threading.EventWaitHandle]::OpenExisting("Local\aot3titan_script"); [void]$ev.Set(); $ev.Dispose()
Start-Sleep -Seconds $Wait
$lines = Get-Content $log | Select-Object -Skip $mark
if (-not $ShowCmd) { $lines = $lines | Where-Object { $_ -notmatch "cmd t=" } }
$lines | ForEach-Object { $_.Substring(0, [Math]::Min(330, $_.Length)) }
