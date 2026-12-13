# Loads a development DLL into the running game (the process AOT3 only).
param([string]$Dll = "")
$ProcName = "AOT3"
$ErrorActionPreference = "Stop"
Add-Type @"
using System; using System.Text; using System.Runtime.InteropServices;
public static class Inj {
  [DllImport("kernel32.dll", SetLastError=true)] public static extern IntPtr OpenProcess(uint a, bool b, int pid);
  [DllImport("kernel32.dll", SetLastError=true)] public static extern IntPtr VirtualAllocEx(IntPtr h, IntPtr a, uint s, uint t, uint p);
  [DllImport("kernel32.dll", SetLastError=true)] public static extern bool WriteProcessMemory(IntPtr h, IntPtr a, byte[] b, uint s, out UIntPtr w);
  [DllImport("kernel32.dll", SetLastError=true)] public static extern IntPtr GetProcAddress(IntPtr m, string n);
  [DllImport("kernel32.dll")] public static extern IntPtr GetModuleHandle(string n);
  [DllImport("kernel32.dll", SetLastError=true)] public static extern IntPtr CreateRemoteThread(IntPtr h, IntPtr a, uint st, IntPtr f, IntPtr p, uint c, out uint id);
  [DllImport("kernel32.dll")] public static extern uint WaitForSingleObject(IntPtr h, uint ms);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
if (-not $Dll) { $Dll = Join-Path $PSScriptRoot "out\aot3titan.dll" }
$Dll = (Resolve-Path $Dll).Path
$p = Get-Process -Name $ProcName -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $p) { throw "process $ProcName not running" }
$h = [Inj]::OpenProcess(0x1F0FFF, $false, $p.Id)
if ($h -eq [IntPtr]::Zero) { throw "OpenProcess failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())" }
$bytes = [Text.Encoding]::ASCII.GetBytes($Dll + [char]0)
$mem = [Inj]::VirtualAllocEx($h, [IntPtr]::Zero, [uint32]$bytes.Length, 0x3000, 0x04)
if ($mem -eq [IntPtr]::Zero) { throw "VirtualAllocEx failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())" }
$w = [UIntPtr]::Zero
if (-not [Inj]::WriteProcessMemory($h, $mem, $bytes, [uint32]$bytes.Length, [ref]$w)) {
  throw "WriteProcessMemory failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"
}
$load = [Inj]::GetProcAddress([Inj]::GetModuleHandle("kernel32.dll"), "LoadLibraryA")
$tid = 0
$th = [Inj]::CreateRemoteThread($h, [IntPtr]::Zero, 0, $load, $mem, 0, [ref]$tid)
if ($th -eq [IntPtr]::Zero) { throw "CreateRemoteThread failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())" }
[void][Inj]::WaitForSingleObject($th, 5000)
[void][Inj]::CloseHandle($th); [void][Inj]::CloseHandle($h)
"injected $Dll into $($p.ProcessName) pid=$($p.Id)"
$log = Join-Path $env:TEMP "aot3titan.log"
if (Test-Path $log) { "--- log tail ---"; Get-Content $log -Tail 20 }
