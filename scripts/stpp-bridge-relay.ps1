# SPDX-License-Identifier: GPL-3.0-or-later
# Windows half of the STPP bridge fallback (PowerShell 5.1). Only needed if the PS5 cannot listen (direct stpp://192.168.10.238:12000 works today). The PS5 app dials Listen:Port (it was told to by
# /download0/movian-stpp-bridge.request); each connection is relayed to the WSL script stpp-bridge-wsl.py.
# usage: powershell -NoProfile -File stpp-bridge-relay.ps1 [-Listen 192.168.10.115] [-Port 42111] [-Peer 192.168.10.238] [-Seconds 600]
param([string]$Listen = '192.168.10.115', [int]$Port = 42111, [string]$Peer = '192.168.10.238', [int]$WslPort = 48644, [int]$Seconds = 600)
$ErrorActionPreference = 'Stop'
$wsl = ((wsl.exe -d Ubuntu-24.04 -u brinza -- hostname -I) -split '\s+' | Where-Object { $_ -match '^\d+\.\d+\.\d+\.\d+$' } | Select-Object -First 1)
$l = [Net.Sockets.TcpListener]::new([ipaddress]$Listen, $Port)
$l.Start()
Write-Output "relay $($Listen):$Port -> $($wsl):$WslPort for $Seconds s (peer $Peer)"
$deadline = (Get-Date).AddSeconds($Seconds)
try {
  while ((Get-Date) -lt $deadline) {
    $pending = $l.AcceptTcpClientAsync()
    while (-not $pending.Wait(1000)) { if ((Get-Date) -ge $deadline) { return } }
    $a = $pending.Result
    if ($a.Client.RemoteEndPoint.Address.ToString() -ne $Peer) { Write-Output "refused $($a.Client.RemoteEndPoint)"; $a.Dispose(); continue }
    try { $b = [Net.Sockets.TcpClient]::new($wsl, $WslPort) } catch { Write-Output "wsl not ready: $_"; $a.Dispose(); continue }
    Write-Output "connected $(Get-Date -Format HH:mm:ss)"
    $x = $a.GetStream().CopyToAsync($b.GetStream())
    $y = $b.GetStream().CopyToAsync($a.GetStream())
    [void][Threading.Tasks.Task]::WaitAny([Threading.Tasks.Task[]]@($x, $y))
    Write-Output "closed $(Get-Date -Format HH:mm:ss)"
    $a.Dispose(); $b.Dispose()
  }
} finally { $l.Stop() }
