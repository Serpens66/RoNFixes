param([string]$Game, [switch]$CheckOnly)
$ErrorActionPreference = 'Stop'
$packageDirectory = $PSScriptRoot
if (-not $Game) { $Game = $env:RONFIXES_GAME_EXE }
if (-not $Game) { throw 'Pass -Game with the full path to riseofnations.exe from Steam build 14787288.' }
$gamePath = (Resolve-Path -LiteralPath $Game).Path
$manifest = Get-Content -LiteralPath (Join-Path $packageDirectory 'manifest.json') -Raw | ConvertFrom-Json
$records = @{}
foreach ($entry in $manifest.files) {
    $name = [string]$entry.name
    if ($name -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]*$' -or $records.ContainsKey($name)) {
        throw 'Invalid or duplicate filename in validation package manifest.'
    }
    $records[$name] = $entry
    $path = Join-Path $packageDirectory $name
    $actual = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -ne $entry.sha256) { throw "Changed validation package file: $name" }
}
foreach ($name in @('RoNFixesLauncher.exe', 'RoNFixes.dll', 'Validation.ini')) {
    if (!$records.ContainsKey($name)) { throw "Missing validation package manifest entry: $name" }
}
$expected = '30478a44b577cb11ebcbbbf53d3e93ba02fd2aacf3bdefa6552c9b6449625079'
if ($manifest.game_sha256 -ne $expected) { throw 'Unexpected EE 2024 hash in validation package manifest.' }
if ((Get-FileHash -LiteralPath $gamePath -Algorithm SHA256).Hash.ToLowerInvariant() -ne $manifest.game_sha256) {
    throw 'Die EXE entspricht nicht dem geprueften EE-2024-Build. Kein Spiel gestartet.'
}
if ($CheckOnly) { Write-Host 'Testpaket und 2024-EXE geprueft; kein Spiel gestartet.'; exit 0 }
$logDirectory = Join-Path $packageDirectory 'logs'
[IO.Directory]::CreateDirectory($logDirectory) | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$logPath = Join-Path $logDirectory ("Validation-$stamp.log")
$bootstrapLog = Join-Path $logDirectory ("Validation-$stamp-bootstrap.txt")
Write-Host 'Steam muss gestartet und angemeldet sein.'
Write-Host 'Multiplayer-Testfixes aktiv; Save-Ladefix ausgeschaltet.'
Write-Host 'Bitte TESTABLAUF.txt beachten: neue Partie ohne Mods, keine Spielstaende laden.'
Write-Host "Protokolle: $logDirectory"
& (Join-Path $packageDirectory 'RoNFixesLauncher.exe') --game $gamePath --config (Join-Path $packageDirectory 'Validation.ini') --log $logPath 2>&1 | Tee-Object -FilePath $bootstrapLog
$result = $LASTEXITCODE
Write-Host "Spiel/Starter beendet (Code $result). Protokolle bleiben unter $logDirectory"
exit $result
