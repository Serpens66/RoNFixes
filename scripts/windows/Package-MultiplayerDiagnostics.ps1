[CmdletBinding()]
param(
    [string]$Destination,
    [string]$InstallDirectory
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Get-BuiltInPluginFiles.ps1')
$projectDirectory = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
if (!$Destination) { $Destination = Join-Path $projectDirectory 'out\multiplayer-diagnostics' }
if (!$InstallDirectory) { $InstallDirectory = Join-Path $projectDirectory 'out\experimental' }
$packageDirectory = [IO.Path]::GetFullPath($Destination)
$install = (Resolve-Path -LiteralPath $InstallDirectory).Path
if (Test-Path -LiteralPath $packageDirectory) { throw 'Choose a new diagnostics package directory.' }

$files = [ordered]@{
    'RoNFixes.dll' = Join-Path $install 'RoNFixes.dll'
    'RoNFixesLauncher.exe' = Join-Path $install 'RoNFixesLauncher.exe'
    'MultiplayerDiagnostics.ini' = Join-Path $projectDirectory 'config\MultiplayerDiagnostics.ini'
    'Start-MultiplayerDiagnostics.ps1' = Join-Path $PSScriptRoot 'Start-MultiplayerDiagnostics.ps1'
    'LICENSE' = Join-Path $install 'LICENSE'
    'licenses/SafetyHook-LICENSE' = Join-Path $install 'licenses\SafetyHook-LICENSE'
    'licenses/Zydis-LICENSE' = Join-Path $install 'licenses\Zydis-LICENSE'
    'licenses/Zycore-LICENSE' = Join-Path $install 'licenses\Zycore-LICENSE'
}
foreach ($name in (Get-BuiltInPluginFiles -Directory $install)) {
    $files[$name] = Join-Path $install $name
}
foreach ($path in $files.Values) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Package source is missing: $path. Run cmake --install before packaging."
    }
}

$utf8 = [Text.UTF8Encoding]::new($false)
[void][IO.Directory]::CreateDirectory((Join-Path $packageDirectory 'licenses'))
[void][IO.Directory]::CreateDirectory((Join-Path $packageDirectory 'plugins'))
foreach ($name in $files.Keys) {
    Copy-Item -LiteralPath $files[$name] -Destination (Join-Path $packageDirectory $name)
}
$driver = "@echo off`r`nsetlocal DisableDelayedExpansion`r`npowershell.exe -NoProfile -ExecutionPolicy Bypass -File `"%~dp0Start-MultiplayerDiagnostics.ps1`" %*`r`nexit /b %errorlevel%`r`n"
[IO.File]::WriteAllText((Join-Path $packageDirectory 'Start-Diagnostics.cmd'), $driver, $utf8)
$readme = @(
    '# RoNFixes multiplayer diagnostics',
    '',
    'Start Steam and run `Start-Diagnostics.cmd`. Select `riseofnations.exe` from Steam build 14787288, or pass `-Game "C:\path to\riseofnations.exe"`. Use `-CheckOnly` with `-Game` to check the executable without starting it.',
    '',
    'This profile enables multiplayer diagnostics. Logs in the `logs` folder may contain network and session metadata, so review them before sharing.',
    ''
)
[IO.File]::WriteAllText((Join-Path $packageDirectory 'README.md'), ($readme -join "`r`n"), $utf8)
& (Join-Path $PSScriptRoot 'Package-Manifest.ps1') -Package $packageDirectory -Channel 'multiplayer-diagnostics'
Write-Host "Diagnostics package: $packageDirectory"
