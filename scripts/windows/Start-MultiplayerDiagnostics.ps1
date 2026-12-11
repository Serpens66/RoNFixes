param([string]$Game, [switch]$CheckOnly)
$ErrorActionPreference = 'Stop'
$packageDirectory = $PSScriptRoot
if (-not $Game) { $Game = $env:RONFIXES_GAME_EXE }
if (-not $Game) {
    if ($CheckOnly) { throw 'Pass -Game with the full path to the game executable.' }
    Add-Type -AssemblyName System.Windows.Forms
    $dialog = New-Object System.Windows.Forms.OpenFileDialog
    $dialog.Title = 'Rise of Nations EE 2024: riseofnations.exe zum Testen auswaehlen'
    $dialog.Filter = 'Rise of Nations EE 2024 (riseofnations.exe)|riseofnations.exe'
    try {
        if ($dialog.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { exit 0 }
        $Game = $dialog.FileName
    } finally { $dialog.Dispose() }
}
$gamePath = (Resolve-Path -LiteralPath $Game).Path
$expected = '30478a44b577cb11ebcbbbf53d3e93ba02fd2aacf3bdefa6552c9b6449625079'
if ((Get-FileHash -LiteralPath $gamePath -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) {
    throw 'Diese EXE entspricht nicht dem geprueften EE-2024-Build. Es wurde kein Spiel gestartet.'
}
if ($CheckOnly) { Write-Host '2024-EXE geprueft. '; exit 0 }
$logDirectory = Join-Path $packageDirectory 'logs'
[IO.Directory]::CreateDirectory($logDirectory) | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$logPath = Join-Path $logDirectory ("Multiplayer-$stamp.log")
$bootstrapLog = Join-Path $logDirectory ("Multiplayer-$stamp-bootstrap.txt")
Write-Host 'Steam muss angemeldet und gestartet sein.'
Write-Host 'Bitte den Fehler reproduzieren und im selben Spielprozess nochmals eine Lobby erstellen.'
Write-Host "Diagnoseprotokoll: $logPath"
& (Join-Path $packageDirectory 'RoNFixesLauncher.exe') --game $gamePath --config (Join-Path $packageDirectory 'MultiplayerDiagnostics.ini') --log $logPath 2>&1 | Tee-Object -FilePath $bootstrapLog
$result = $LASTEXITCODE
Write-Host "Spiel/Starter beendet (Code $result). Beide Protokolle liegen unter $logDirectory"
exit $result
