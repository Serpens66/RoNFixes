[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Package,
    [string]$Channel = 'development'
)

$ErrorActionPreference = 'Stop'
$packageDirectory = (Resolve-Path -LiteralPath $Package).Path
if (!(Test-Path -LiteralPath (Join-Path $packageDirectory 'RoNFixes.dll') -PathType Leaf)) {
    throw 'Not a RoNFixes package.'
}
$publicFiles = @(
    'RoNFixes.dll', 'RoNFixesLauncher.exe', 'RoNFixesMods.exe', 'RoNFixes.ini', 'AllesAus.ini', 'Modding.ini', 'MultiplayerDiagnostics.ini',
    'include/RoNFixes/feature_status.h', 'include/RoNFixes/camera_zoom.h', 'include/RoNFixes/mod_events.h', 'include/RoNFixes/plugins.h',
    'plugins/farther_zoom.dll',
    'examples/query_feature.c',
    'Validation.ini', 'README.md', 'LICENSE', 'LICENSE.md', 'Start-Diagnostics.cmd',
    'Start-MultiplayerDiagnostics.ps1', 'Start-MultiplayerValidation.ps1', 'Start-Test.cmd', 'TESTABLAUF.txt',
    'scripts/proton/start.py', 'scripts/windows/Start-RoNFixes.ps1',
    'scripts/windows/Start-RoNFixesRelease.ps1', 'scripts/windows/Start-RoNFixes.cmd', 'third_party/Versions.md'
)
$rows = @(foreach ($file in (Get-ChildItem -LiteralPath $packageDirectory -Recurse -File | Sort-Object FullName)) {
    $relative = $file.FullName.Substring($packageDirectory.TrimEnd('\').Length + 1).Replace('\', '/')
    if ($relative -in $publicFiles -or $relative -match '^(examples/mod-packages/.*|docs/[^/]+\.md|licenses/(SafetyHook|Zydis|Zycore)-LICENSE)$') {
        [ordered]@{
            path = $relative
            bytes = $file.Length
            sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        }
    }
})
$manifest = [ordered]@{ schema = 1; version = '0.2.0'; platform = 'windows-x86'; channel = $Channel; files = $rows }
$json = ($manifest | ConvertTo-Json -Depth 5) -replace '\r?\n',"`r`n"
[IO.File]::WriteAllText((Join-Path $packageDirectory 'manifest.json'), $json+"`r`n", [Text.UTF8Encoding]::new($false))
