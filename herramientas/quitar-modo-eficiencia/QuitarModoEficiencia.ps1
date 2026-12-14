<#
  Findekae Studios · Quitar Modo Eficiencia (Windows 11)
  Desactiva EcoQoS (la "hojita" del Administrador de tareas) y restaura la prioridad Normal.

  Uso:
    .\QuitarModoEficiencia.ps1                         # todos los procesos, una vez
    .\QuitarModoEficiencia.ps1 -Name Photoshop,Opera   # solo esas apps (y sus subprocesos WebView2)
    .\QuitarModoEficiencia.ps1 -Name Photoshop -Watch  # vigila y lo vuelve a quitar cada 5 s
    .\QuitarModoEficiencia.ps1 -Global                 # apaga Power Throttling en todo el sistema (admin + reinicio)
    .\QuitarModoEficiencia.ps1 -Global -Undo           # revierte el cambio global
#>
param(
  [string[]]$Name,
  [switch]$Watch,
  [int]$Interval = 5,
  [switch]$Global,
  [switch]$Undo
)

$ErrorActionPreference = 'SilentlyContinue'

function Test-Admin {
  ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)
}

# ---------- Modo global (política del sistema) ----------
if ($Global) {
  if (-not (Test-Admin)) {
    Write-Host "Se requiere administrador. Reabriendo elevado..." -ForegroundColor Yellow
    $a = "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -Global"
    if ($Undo) { $a += " -Undo" }
    Start-Process powershell -Verb RunAs -ArgumentList $a
    return
  }
  $key = 'HKLM:\SYSTEM\CurrentControlSet\Control\Power\PowerThrottling'
  if ($Undo) {
    Remove-ItemProperty -Path $key -Name PowerThrottlingOff
    Write-Host "Power Throttling restaurado (valor por defecto de Windows)." -ForegroundColor Green
  } else {
    New-Item -Path $key -Force | Out-Null
    New-ItemProperty -Path $key -Name PowerThrottlingOff -PropertyType DWord -Value 1 -Force | Out-Null
    Write-Host "Power Throttling DESACTIVADO en todo el sistema." -ForegroundColor Green
  }
  Write-Host "Reinicia Windows para aplicar el cambio." -ForegroundColor Cyan
  Read-Host "Pulsa Enter para salir"
  return
}

# ---------- API nativa ----------
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class FkEco {
  [StructLayout(LayoutKind.Sequential)]
  struct PPTS { public uint Version; public uint ControlMask; public uint StateMask; }

  [DllImport("kernel32.dll", SetLastError=true)] static extern IntPtr OpenProcess(uint a, bool i, int pid);
  [DllImport("kernel32.dll", SetLastError=true)] static extern bool SetProcessInformation(IntPtr h, int c, ref PPTS s, int n);
  [DllImport("kernel32.dll")] static extern uint GetPriorityClass(IntPtr h);
  [DllImport("kernel32.dll")] static extern bool SetPriorityClass(IntPtr h, uint p);
  [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);

  const uint PROCESS_SET_INFORMATION = 0x0200, PROCESS_QUERY_LIMITED_INFORMATION = 0x1000;
  const int  ProcessPowerThrottling = 4;
  const uint EXECUTION_SPEED = 0x1, IDLE = 0x40, NORMAL = 0x20;

  // 1 = estaba en eficiencia y se quitó, 0 = aplicado (no estaba en idle), -1 = sin acceso
  public static int Disable(int pid) {
    IntPtr h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, false, pid);
    if (h == IntPtr.Zero) return -1;
    try {
      // ControlMask=EXECUTION_SPEED + StateMask=0  => EcoQoS apagado explícitamente
      PPTS s = new PPTS { Version = 1, ControlMask = EXECUTION_SPEED, StateMask = 0 };
      if (!SetProcessInformation(h, ProcessPowerThrottling, ref s, Marshal.SizeOf(typeof(PPTS)))) return -1;
      if (GetPriorityClass(h) == IDLE) { SetPriorityClass(h, NORMAL); return 1; }
      return 0;
    } finally { CloseHandle(h); }
  }
}
"@

function Get-Targets {
  $all = Get-CimInstance Win32_Process | Select-Object ProcessId, ParentProcessId, Name, ExecutablePath
  if (-not $Name) { return $all | Where-Object { $_.ProcessId -gt 4 } }

  # Raíces: coincidencia por nombre de proceso o ruta (p.ej. "Photoshop" atrapa "Photoshop.exe")
  $ids = New-Object 'System.Collections.Generic.HashSet[int]'
  foreach ($p in $all) {
    foreach ($n in $Name) {
      if ($p.Name -like "*$n*" -or $p.ExecutablePath -like "*$n*") { [void]$ids.Add([int]$p.ProcessId) }
    }
  }
  # Descendientes (WebView2, Crashpad, GPU, etc.)
  do {
    $added = 0
    foreach ($p in $all) {
      if ($ids.Contains([int]$p.ParentProcessId) -and $ids.Add([int]$p.ProcessId)) { $added++ }
    }
  } while ($added -gt 0)
  $all | Where-Object { $ids.Contains([int]$_.ProcessId) }
}

function Invoke-Pass([switch]$Quiet) {
  $fixed = 0; $ok = 0; $denied = 0
  foreach ($p in Get-Targets) {
    switch ([FkEco]::Disable([int]$p.ProcessId)) {
      1  { $fixed++; Write-Host ("  [hoja quitada] {0} (PID {1})" -f $p.Name, $p.ProcessId) -ForegroundColor Green }
      0  { $ok++ }
      -1 { $denied++ }
    }
  }
  if (-not $Quiet -or $fixed) {
    Write-Host ("{0:HH:mm:ss}  Quitados: {1}  |  Aplicados: {2}  |  Sin acceso: {3}" -f (Get-Date), $fixed, $ok, $denied) -ForegroundColor Cyan
  }
  if ($denied -and -not (Test-Admin) -and -not $Quiet) {
    Write-Host "  Tip: ejecútalo como administrador para incluir procesos del sistema." -ForegroundColor DarkGray
  }
}

Write-Host "`n  FINDEKAE STUDIOS · Quitar Modo Eficiencia`n" -ForegroundColor Magenta
if ($Name) { Write-Host "  Objetivo: $($Name -join ', ') + subprocesos`n" } else { Write-Host "  Objetivo: todos los procesos`n" }

Invoke-Pass
if ($Watch) {
  Write-Host "  Vigilando cada $Interval s (Ctrl+C para salir)...`n" -ForegroundColor DarkGray
  while ($true) { Start-Sleep -Seconds $Interval; Invoke-Pass -Quiet }
}
