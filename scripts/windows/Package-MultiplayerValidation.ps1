[CmdletBinding()]
param(
    [string]$Destination,
    [Parameter(Mandatory=$true)][string]$BaselineDirectory,
    [Parameter(Mandatory=$true)][string]$EvidencePath,
    [string]$BinaryDirectory,
    [string]$LicenseDirectory
)
$ErrorActionPreference = 'Stop'
$projectDirectory = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$baselineDirectory = (Resolve-Path -LiteralPath $BaselineDirectory).Path
if (-not $Destination) { $Destination = Join-Path $projectDirectory 'out\multiplayer-validation-update20' }
$packageDirectory = [IO.Path]::GetFullPath($Destination)
if (Test-Path -LiteralPath $packageDirectory) { throw 'Destination already exists; preserve previous package and logs.' }
if (!$LicenseDirectory) { $LicenseDirectory = Join-Path $projectDirectory 'out\experimental\licenses' }
$licenseNames = @('SafetyHook-LICENSE','Zydis-LICENSE','Zycore-LICENSE')
foreach ($name in $licenseNames) {
    if (!(Test-Path -LiteralPath (Join-Path $LicenseDirectory $name) -PathType Leaf)) { throw 'Run cmake --install or pass -LicenseDirectory.' }
}
$baseline = Get-Content -LiteralPath (Join-Path $baselineDirectory 'manifest.json') -Raw | ConvertFrom-Json
foreach ($entry in $baseline.files) {
    if ($entry.name -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]*$') { throw 'Invalid filename in baseline manifest.' }
    if ((Get-FileHash -LiteralPath (Join-Path $baselineDirectory $entry.name) -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.sha256) {
        throw "Baseline package changed: $($entry.name)"
    }
}
if (!$BinaryDirectory) { $BinaryDirectory = Join-Path $projectDirectory 'build\windows-x86\bin\RelWithDebInfo' }
$evidencePath = (Resolve-Path -LiteralPath $EvidencePath).Path
$evidence = Get-Content -LiteralPath $evidencePath -Raw | ConvertFrom-Json
foreach ($name in @('RoNFixes.dll','RoNFixes.pdb','RoNFixesLauncher.exe')) {
    $actualHash = (Get-FileHash -LiteralPath (Join-Path $binaryDirectory $name) -Algorithm SHA256).Hash.ToLowerInvariant()
    $key = 'RoNFixes/build/windows-x86/bin/RelWithDebInfo/' + $name
    if ($actualHash -ne $evidence.sha256.$key) { throw "Binary differs from tested Update20 build: $name" }
}
[IO.Directory]::CreateDirectory($packageDirectory) | Out-Null
foreach ($name in @('RoNFixes.dll','RoNFixesLauncher.exe')) {
    Copy-Item -LiteralPath (Join-Path $binaryDirectory $name) -Destination (Join-Path $packageDirectory $name)
}
$licenseTarget = Join-Path $packageDirectory 'licenses'
[void][IO.Directory]::CreateDirectory($licenseTarget)
foreach ($name in $licenseNames) {
    Copy-Item -LiteralPath (Join-Path $LicenseDirectory $name) -Destination $licenseTarget
}
Copy-Item -LiteralPath (Join-Path $projectDirectory 'LICENSE') -Destination $packageDirectory
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'Start-MultiplayerValidation.ps1') -Destination $packageDirectory
$driver = "@echo off`r`nsetlocal DisableDelayedExpansion`r`npowershell.exe -NoProfile -ExecutionPolicy Bypass -File `"%~dp0Start-MultiplayerValidation.ps1`" %*`r`nexit /b %errorlevel%`r`n"
[IO.File]::WriteAllText((Join-Path $packageDirectory 'Start-Test.cmd'), $driver, [Text.UTF8Encoding]::new($false))
$utf8 = [Text.UTF8Encoding]::new($false)
$config = [IO.File]::ReadAllText((Join-Path $baselineDirectory 'Validation.ini'))
if ($config -notmatch '(?m)^setupwin_save_load=false\r?$') { throw 'Save fix must stay disabled.' }
if ($config -notmatch '(?m)^multiplayer_lock_order=true\r?$') { throw 'Baseline must include lock-order fix.' }
$config += "`r`nmultiplayer_receiver_array=true`r`n"
[IO.File]::WriteAllText((Join-Path $packageDirectory 'Validation.ini'),$config,$utf8)
$flowPath = Join-Path $packageDirectory 'TESTABLAUF.txt'
$intro = @'
Multiplayer-Testpaket EE2024 - update20

Neu: Speicherbereinigung beim Empfang von Lobbydaten, wenn das Decodieren oder
Uebernehmen eine C++-Ausnahme ausloest. Alle bisherigen Update19-Fixes enthalten.
Der verwendete Entwicklungsbuild bestand 104/104 Offline-Tests.
Der Spieltest prueft die Aktivierung und das Zusammenspiel mit den anderen Fixes.
Der allgemeine Semikolonfehler ist noch nicht korrigiert.
Save-Ladefix AUS. Neue Module noch nicht ingame bestaetigt.

Start erst nach Absprache. Gib den Pfad zur eigenen EE-2024-EXE an.
Keine Mods aktivieren, keine Spielstaende laden.
Fuer einen anderen PC: Start-Test.cmd -Game "<Pfad zur 2024-Spiel-EXE>"
Steam muss mit eigenem Konto laufen. Beide PCs verwenden dasselbe Paket.

A. Kurzer Ein-PC-Test, falls der zweite PC nicht verfuegbar ist:
Lobby mit Host und KI erstellen; ohne vorheriges Bereit starten;
rasch Zurueck, verlassen und neu erstellen. Danach normal bis zur Karte starten,
ins Menue zurueck und nochmals eine Lobby erstellen. Spiel beenden.

B. Bevorzugter Zweispielertest (etwa 10-15 Minuten):
1. Host erstellt Lobby, Client tritt bei. Beide muessen beide Spielernamen sehen.
   Falls ein Lobbyname frei eingegeben werden kann: einmal exakt EOP verwenden
   und pruefen, ob Name und weitere Einstellungen auf beiden PCs ankommen.
2. Host aendert Karte/Spielgeschwindigkeit und klickt Aenderungen uebernehmen.
   Beide vergleichen die Werte; Client wechselt Bereit aus/ein.
3. Start ausloesen und Countdown abbrechen. Client verlaesst die Lobby und
   tritt erneut bei. Namen, Einstellungen und Bereitstatus erneut pruefen.
4. Beide Bereit; Countdown vollstaendig ablaufen lassen und Karte erreichen.
5. Ins Menue zurueck, Host erstellt erneut. Danach Rollen tauschen und die
   Schritte 1-4 wiederholen. Beide Spiele beenden.

Nur falls die Lobby beim Austritt des Hosts offen bleibt: pruefen, ob der
verbleibende Spieler Host wird und Einstellungen/Bereit bedienbar sind.
Wenn die Lobby geschlossen wird, dieses Verhalten melden.

Protokolle beider PCs aus logs sichern; bei Fehlern Schritt und Uhrzeit notieren.
Zusatzmodule muessen als active erscheinen: multiplayer_host_roles,
multiplayer_join_lifetime, multiplayer_callback_lifetime, multiplayer_event_batch,
multiplayer_rejected_update, multiplayer_reserved_sentinel,
multiplayer_rejected_create, multiplayer_rejected_leave, multiplayer_rejected_join,
multiplayer_rejected_lock, multiplayer_rejected_kick, multiplayer_rejected_clear_self
multiplayer_rejected_find und multiplayer_receiver_array.
Erwartet: 34 EXE-, 102 Proxy-, 25 NetLib-Hooks;
die tatsaechliche Laufzeitaktivierung wird anhand der Logs kontrolliert.
Der Ausnahmespeicher-Fix wird offline geprueft; kein Speichermangel-Test im Spiel.
'@
$intro = $intro.Replace("`r`n","`n").Replace("`n","`r`n")
[IO.File]::WriteAllText($flowPath,$intro+"`r`n",$utf8)
$rows = @(foreach ($file in (Get-ChildItem -LiteralPath $packageDirectory -File | Sort-Object Name)) {
    [ordered]@{ name=$file.Name; sha256=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant(); bytes=$file.Length }
})
$manifest = [ordered]@{ version='mp-validation-2026-10-21-update20'; integration_evidence='update20-package-inputs.json'; game_sha256=$baseline.game_sha256; ingame_validation='pending'; files=$rows }
$json = ($manifest | ConvertTo-Json -Depth 5).Replace("`r`n","`n").Replace("`n","`r`n") + "`r`n"
[IO.File]::WriteAllText((Join-Path $packageDirectory 'manifest.json'),$json,$utf8)
Write-Host "Testpaket erstellt: $packageDirectory"
