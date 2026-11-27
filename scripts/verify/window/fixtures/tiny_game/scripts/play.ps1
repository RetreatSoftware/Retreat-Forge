$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
cargo build --locked
if ($LASTEXITCODE -ne 0) { throw "play: 'cargo build' failed; see the errors above." }
$exe = Join-Path $root 'target\debug\tiny_game.exe'
$processes = foreach ($role in 'server', 'client1', 'client2') {
    Start-Process $exe -ArgumentList $role -WorkingDirectory $root -NoNewWindow -PassThru
}
Write-Host 'play: server and two clients started'
$processes | Wait-Process
