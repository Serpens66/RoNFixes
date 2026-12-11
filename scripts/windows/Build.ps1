[CmdletBinding()]
param(
    [string]$GameDirectory,
    [string]$NativeFixtureDirectory
)

$ErrorActionPreference = 'Stop'
$projectDirectory = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$cmakeCommand = Get-Command cmake.exe -ErrorAction SilentlyContinue
if ($cmakeCommand) {
    $cmakePath = $cmakeCommand.Source
} else {
    $vswherePath = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $toolchainDirectory = & $vswherePath -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $cmakePath = Join-Path $toolchainDirectory 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
}
if ($GameDirectory) { $GameDirectory = (Resolve-Path -LiteralPath $GameDirectory).Path }
if ($NativeFixtureDirectory) { $NativeFixtureDirectory = (Resolve-Path -LiteralPath $NativeFixtureDirectory).Path }
Push-Location -LiteralPath $projectDirectory
try {
    $configure = @('--preset', 'windows-x86')
    if ($PSBoundParameters.ContainsKey('GameDirectory')) {
        $configure += "-DRONFIXES_GAME_DIR:PATH=$GameDirectory"
    }
    if ($PSBoundParameters.ContainsKey('NativeFixtureDirectory')) {
        $configure += "-DRONFIXES_NATIVE_FIXTURE_DIR:PATH=$NativeFixtureDirectory"
    }
    & $cmakePath @configure
    if ($LASTEXITCODE) { throw 'CMake configure failed' }
    & $cmakePath --build --preset windows-x86 --parallel 4
    if ($LASTEXITCODE) { throw 'Build failed' }
    $ctestPath = Join-Path (Split-Path $cmakePath) 'ctest.exe'
    & $ctestPath --preset windows-x86
    if ($LASTEXITCODE) { throw 'Tests failed' }
} finally { Pop-Location }
